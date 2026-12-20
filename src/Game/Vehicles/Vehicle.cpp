#include "../Objects/Object.h"
// ahead of Vehicle.h, which brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
// (c1cc5c)
#include "VehicleAnimGroupData.h"
#include "../Task/TaskCar.h"
#include <new>
#include "../Core/Camera.h"
#if defined(PLATFORM_PSP)
#include "../Animation/CutsceneMgr.h"
#include "../../../port/psp/platform/psptune.h"
#endif
#include "Vehicle.h"
#include "Automobile.h"
#include "Heli.h"
#include "../Control/carctrl.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/garages.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/ropes.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Collision/ColModel.h"
#include "../Audio/AudioEngine.h"
#include "../Core/ModelIndices.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Collision/ColTriangle.h"
#include "Planes.h"
#include "train.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Collision/Collision.h"
#include "../Core/Clock.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Peds/PopCycle.h"
#include "../Peds/PedType.h"
#include "../Core/General.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Core/Stats.h"
#include "../Clothes/clothes.h"
#include "../Peds/population.h"
#include "../Task/TaskCarUtils.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Core/Pad.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/HierarchyIds.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/WeaponEffects.h"
#include "../Effects/fx.h"
#include "../Effects/fxUtils.h"
#include "../Renderer/pointlights.h"
#include "../Maths/Vector2D.h"
#include "../Weapons/Weapon.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/replay.h"
#include "../FrontEnd/Radar.h"
#include "../Core/ropes.h"
#include "../Renderer/Coronas.h"
#include "../Peds/PedIntelligence.h"
#include "../Event/Events.h"
#include "../Peds/copped.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/Crime.h"
#include "../Core/localisation.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Core/PtrList.h"
#include "../Renderer/Sprite.h"
#include "../Core/ModelIds.h"
#include "Boat.h"
#include "Floater.h"
#include "WaterLevel.h"
#include "Bike.h"
#include "../Renderer/skidmarks.h"
#include "../Core/TimeCycle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "Trailer.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimBlendNode.h"
#include "../Animation/AnimBlendSequence.h"

// The file's own .rdata (871d88-871e30): its constants in the order the original defines them, after the header
// constants (MAX_HORIZ_MOUSE_ACCEL, HEADER_CONST_3_6, HEADER_CONST_50). cl writes them in definition order; that
// order is mostly Android's order of their functions (FlyingControl, BladeColSectorList, ProcessBoatControl,
// ApplyBoatWaterResistance, DoBoatSplashes, UpdateTrailerLink, UpdateTractorLink, GetPlaneGunsAutoAimAngle,
// DoVehicleLights) but for VEHICLE_BILLS_EXTENSION_LIMIT (871d94), and this file keeps the exe's function order, so
// they're one block here. Each one's notes are at its function
// PC only: AddSingleWheelParticles' suspension ratio of a wheel off the ground, read from this constant and not
// from the literal the function's other 1.0f come from. No name known.
// real name unknown: this file's own 1.0f, a suspension ratio as Automobile.h's BILLS_EXTENSION_LIMIT (was unk_871d94)
static const float VEHICLE_BILLS_EXTENSION_LIMIT = 1.0f;
static const float PLANE_STALL_ANGLE = 20.0f * PI / 180.0f;  // PC's (871d98): Android's is 42 degrees
static const float ROTOR_TURN_SPEED = 0.2f;
static const float ROTOR_DISGUARD_MULT = 0.3f;
static const float ROTOR_COL_ELASTICITY = 1.0f;
static const float ROTOR_COL_TURNMULT = -0.0005f;
static const float ROTOR_DEFAULT_DAMAGE = 100.0f;
static const float ROTOR_AUDIO_IMPACT_MAG = 0.15f;
static const float ROTOR_AUDIO_IMPACT_MAG_REMOTE = 0.15f;
static const float ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET = 4.0f;
// the seaplane's tweaks (ProcessBoatControl), 871dbc-871dd8
static const float SEAPLANE_UDOWN_MULT = 0.03f;
static const float SEAPLANE_H_BUOY_LIMIT = 0.4f;
static const float SEAPLANE_H_ANGLE_LIMIT = -0.5f;
static const float SEAPLANE_H_SPEED_LIMIT = -0.15f;
static const float SEAPLANE_H_TURN_MULT = -0.00017f;
static const float SEAPLANE_H_FWD_MULT = -0.5f;
static const float SEAPLANE_ENDO_TIME = 300.0f;
#define SEAPLANE_ENDO_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)
// the forward speed the nose-over keeps a time step: PC's 1 + SEAPLANE_H_FWD_MULT (0.5) a 25 fps frame, its root
#define SEAPLANE_H_FWD_KEEP_PER_TIME_STEP 0.7071068f
// the time step FlyingControl's speed-dependent turn damping raises the turn resistance to inside its bracket (#4956):
// PC's 25 fps frame in time steps
#define FLYING_SPEED_RES_TIME_STEP 2.0f
// the time step of gravity a plane's wings and tail always see in its speed (#4956): PC's 30 fps frame in time steps
#define FLYING_AIRSPEED_GRAVITY_TIME_STEP (5.0f / 3.0f)
static const float BOAT_COLLISION_TURFORCEMULT = 0.4f;
static const float fSeaPlaneWaterResistance = 30.0f;
static const float BOAT_SPLASH_FORCE_MULT = 0.075f;
static const float BOAT_SPLASH_FORCE_CAP = 1.0f;
static const float SEAPLANE_SPLASH_FORCE_MULT = 3.0f;
static const float SEAPLANE_SPLASH_FORCE_CAP = 0.5f;
static const float TOW_TRAILER_MAX_POS_DIFF = 1.0f;
static const float TOW_TRAILER_APPLY_DIST_TO_VEL = 0.3f;
static const float TOW_TRACTOR_APPLY_VEL_RATIO = 0.5f;
static const float TOW_TRACTOR_APPLY_DIST_TO_VEL = 0.1f;
static const float s_HunterAutoAimAngle = 25.0f;
static const float s_SeaSparrowAutoAimAngle = 10.0f;
static const float s_MustangAutoAimAngle = 15.0f;
static const float s_HarrierAutoAimAngle = 15.0f;
static const float s_TornadoAutoAimAngle = 15.0f;
static const float s_MaverickAutoAimAngle = 15.0f;
static const float s_PoliceMaverickAutoAimAngle = 15.0f;
static const float s_CargoBobAutoAimAngle = 15.0f;
static const float s_RcTigerAutoAimAngle = 20.0f;
static const float s_RcBaronAutoAimAngle = 30.0f;
static const float HEADLIGHT_ZR350_ANGLE = 40.0f * PI / 180.0f;
static const float HEADLIGHT_ZR350_RATE = 0.01f;

CColModel CVehicle::m_aSpecialColModel[NUM_SPECIAL_COL_MODELS];
// The file's .bss, defined last to first of the original's (c1cb58-c1cc5b), as the precompiled header lays out the
// last defined first; the CVectors are Android's zero ones, which cl puts in .bss after the plain globals and in
// definition order
static const CVector s_TornadoGunPos(0.0f, 0.0f, 0.0f);
static const CVector s_SeaSparrowOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_TornadoOrdnancePos(0.0f, 0.0f, 0.0f);
static const CVector s_RCBaronOrdnancePos(0.0f, 0.0f, 0.0f);
// real name unknown: nothing in the original refers to c1cc20-c1cc2b, between ROTOR_LAST_COL_TIME and s_TornadoGunPos
// (was the end of unk_c1cc1c)
int32 vehicleUnreferencedWords[3];
static uint32 ROTOR_LAST_COL_TIME;
bool CVehicle::s_bPlaneGunsEjectShellCasings;
bool8 CVehicle::ms_forceVehicleLightsOff;
CVehicle *CVehicle::m_aSpecialColVehicle[NUM_SPECIAL_COL_MODELS];
int CVehicle::m_nLastControlInput;
bool CVehicle::m_bEnableMouseFlying;
bool CVehicle::m_bEnableMouseSteering;
bool CVehicle::bDisableRemoteDetonationOnContact;
bool CVehicle::bDisableRemoteDetonation;
tHydraulicData CVehicle::m_aSpecialHydraulicData[NUM_SPECIAL_COL_MODELS];
// real name unknown: nothing in the original refers to c1cb5c-c1cb5f, between gpClumpToAddTo and
// m_aSpecialHydraulicData (was the end of unk_c1cb58)
int32 vehicleUnreferencedWord;
static RpClump *gpClumpToAddTo;

// The file's .data (8d3498-8d3670) is in Android's line order (libGTASA's DWARF): CVehicle's tweak values, the wheels'
// burst and spin values, the bike's, the autogyro's and the rotor's, the damage speeds, the driving animations and the
// differential's springs, then the guns' positions (by GetPlaneGunsPosition). PC adds ROTOR_AUDIO_IMPACT_TIME_MIN/MAX
// with the rotor's. A global whose value is 0 goes to .bss, so DIFF_DAMP_MULT_X/Z and ROT_DAMP_MULT_Y aren't here.
float CVehicle::WHEELSPIN_TARGET_RATE = 1.0f;
float CVehicle::WHEELSPIN_INAIR_TARGET_RATE = 10.0f;
float CVehicle::WHEELSPIN_RISE_RATE = 0.95f;
float CVehicle::WHEELSPIN_FALL_RATE = 0.7f;
float CVehicle::m_fAirResistanceMult = 2.5f;
float CVehicle::ms_fRailTrackResistance = 0.003f;
float CVehicle::ms_fRailTrackResistanceDefault = 0.003f;

float fBurstTyreMod = 0.13f;
float fBurstSpeedMax = 0.3f;
float CAR_NOS_EXTRA_SKID_LOSS = 0.9f;  // Android's: nothing on PC reads it
float WS_TRAC_FRAC_LIMIT = 0.3f;
float WS_ALREADY_SPINNING_LOSS = 0.2f;

float fBurstBikeTyreMod = 0.05f;
float fBurstBikeSpeedMax = 0.12f;
float fTweakBikeWheelTurnForce = 2.0f;

float AUTOGYRO_ROTORSPIN_MULT = 0.006f;
float AUTOGYRO_ROTORSPIN_MULTLIMIT = 0.25f;
float AUTOGYRO_ROTORSPIN_DAMP = 0.997f;
float AUTOGYRO_ROTORLIFT_MULT = 4.5f;
float AUTOGYRO_ROTORLIFT_FALLOFF = 0.75f;
float AUTOGYRO_ROTORTILT_ANGLE = 0.25f;

float ROTOR_SEMI_THICKNESS = 0.05f;
// PC reads the sound delay's range from these (Android has the literals 150 and 250); the names are libGTASA's DWARF
// globals of Vehicle.cpp:4297-4298, between ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET and ROTOR_LAST_COL_TIME
int32 ROTOR_AUDIO_IMPACT_TIME_MIN = 150;
int32 ROTOR_AUDIO_IMPACT_TIME_MAX = 250;

// Android's: nothing on PC reads them
float fSpeedMult[6] = {0.8f, 0.75f, 0.85f, 0.9f, 0.85f, 0.85f};
float fDamagePosSpeedShift = 0.4f;


AnimationId aDriveAnimIdsLow[4] = {ANIM_STD_CAR_SIT_LO, ANIM_STD_CAR_DRIVE_LEFT_LO, ANIM_STD_CAR_DRIVE_RIGHT_LO,
                                   ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsBoat[4] = {ANIM_STD_BOAT_DRIVE, ANIM_STD_BOAT_DRIVE_LEFT, ANIM_STD_BOAT_DRIVE_RIGHT,
                                    ANIM_STD_BOAT_LOOKBEHIND};
AnimationId aDriveAnimIdsBad[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD, ANIM_STD_CAR_DRIVE_RIGHT_BAD,
                                   ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsBadSlow[4] = {ANIM_STD_CAR_SIT_BAD, ANIM_STD_CAR_DRIVE_LEFT_BAD_SLOW,
                                       ANIM_STD_CAR_DRIVE_RIGHT_BAD_SLOW, ANIM_STD_CAR_LOOKBEHIND_BAD};
AnimationId aDriveAnimIdsStd[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT, ANIM_STD_CAR_DRIVE_RIGHT,
                                   ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsStdSlow[4] = {ANIM_STD_CAR_SIT, ANIM_STD_CAR_DRIVE_LEFT_SLOW, ANIM_STD_CAR_DRIVE_RIGHT_SLOW,
                                       ANIM_STD_CAR_LOOKBEHIND};
AnimationId aDriveAnimIdsPro[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO, ANIM_STD_CAR_DRIVE_RIGHT_PRO,
                                   ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsProSlow[4] = {ANIM_STD_CAR_SIT_PRO, ANIM_STD_CAR_DRIVE_LEFT_PRO_SLOW,
                                       ANIM_STD_CAR_DRIVE_RIGHT_PRO_SLOW, ANIM_STD_CAR_LOOKBEHIND_PRO};
AnimationId aDriveAnimIdsTruck[4] = {ANIM_STD_CAR_SIT_TRUCK, ANIM_STD_CAR_DRIVE_LEFT_TRUCK,
                                     ANIM_STD_CAR_DRIVE_RIGHT_TRUCK, ANIM_STD_CAR_LOOKBEHIND_TRUCK};
AnimationId aDriveAnimIdsKart[4] = {ANIM_STD_CAR_SIT_KART, ANIM_STD_CAR_DRIVE_LEFT_KART, ANIM_STD_CAR_DRIVE_RIGHT_KART,
                                    ANIM_STD_CAR_LOOKBEHIND_KART};

// Android's: nothing on PC reads them
float DIFF_LIMIT = 0.8f;
float DIFF_SPRING_MULT_X = 0.05f;
float DIFF_SPRING_MULT_Y = 0.05f;
float DIFF_SPRING_MULT_Z = 0.1f;
float DIFF_SPRING_COMPRESS_MULT = 2.0f;
float DIFF_DAMP_MULT_Y = -0.1f;
float ROT_DAMP_MULT_X = -0.02f;
float ROT_DAMP_MULT_Z = -0.03f;

bool IsVehiclePointerValid_NotInWorld(CVehicle *pVehicle);

static const CVector s_HunterGunPos(0.0f, 4.41f, -1.27f);
static const CVector s_MaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_PoliceMaverickGunPos(0.0f, 2.85f, -0.5f);
static const CVector s_SeaSparrowGunPos(-0.5f, 2.4f, -0.785f);
static const CVector s_CargoBobGunPos(0.0f, 6.87f, -1.65f);
static const CVector s_MustangGunPos1(2.19f, 1.5f, -0.58f);
static const CVector s_MustangGunOffset(0.2f, 0.0f, 0.0f);
static const CVector s_HarrierGunPos(1.48f, 0.44f, -0.52f);
static const CVector s_RCBaronGunPos(0.0f, 0.45f, 0.0f);

static const CVector s_HunterOrdnancePos(2.17f, 1.0f, -0.8f);
static const CVector s_MustangOrdnancePos(2.19f, 1.5f, -0.58f);
static const CVector s_HarrierOrdnancePos1(3.7f, 0.98f, -1.02f);
static const CVector s_HarrierOrdnancePos2(3.92f, 0.98f, -1.02f);

static CColModel TestBladeCol;
static CCollisionData TestBladeColData;
static CColSphere TestBladeColSphere;

// a random value from lo to hi in steps of 1/10000, lo added last (placeholder name). libGTASA's rows put all of
// vel.z's right-hand side (Vehicle.cpp:6994, the rand, the modulo, both multiplies and the add of 0) at its first
// column, 15, a macro's (docs/decompiling.md, macros in the columns); Android has it expanded, `(rand() % 10000) *
// 0.0001f * 0.8f + 0.0f`. Its own brackets are the two pairs the WS_SPINNING case's stores need (below), as fx.cpp's
// FxRandomRange's are there
#define UNK_MACRO_6DE880(lo, hi) (((rand() % 10000) * 0.0001f) * ((hi) - (lo)) + (lo))

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Vehicle.cpp has 422 of their 422 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

CRideAnimData::CRideAnimData()
{
    m_animGroup = ANIM_STD_PED;
    m_fBarSteerAngle = 0.0f;
    m_fLeanAngle = 0.0f;
    m_fDesiredLeanAngle = 0.0f;
    m_fLeanFwd = 0.0f;
    m_fAnimLeanLeft = 0.0f;
    m_fAnimLeanFwd = 0.0f;
}

CRideAnimData::~CRideAnimData()
{
}

CVehicle::CVehicle(UInt8 CreatedBy)
    : CPhysical()
{
    int32 i;

    fSteer = 0.0f;

    m_fSteerAngle = 0.0f;
    m_f2ndSteerAngle = 0.0f;

    m_nCurrentGear = 1;
    m_fGearChangeCount = 0.0f;
    m_fWheelSpinForAudio = 0.0f;

    SetTypeVehicle();
    m_nFlags.bHasPreRenderEffects = true;

    VehicleCreatedBy = CreatedBy;
    ForcedRandomSeed = 0;

    m_nVehicleFlags.bIsLawEnforcer = false;
    m_nVehicleFlags.bIsAmbulanceOnDuty = false;
    m_nVehicleFlags.bIsFireTruckOnDuty = false;
    m_nVehicleFlags.bIsLocked = false;
    m_nVehicleFlags.bEngineOn = true;
    m_nVehicleFlags.bIsHandbrakeOn = true;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bFreebies = true;
    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;
    m_nVehicleFlags.bComedyControls = false;
    m_nVehicleFlags.bWarnedPeds = false;
    m_nVehicleFlags.bCraneMessageDone = false;
    m_nVehicleFlags.bTakeLessDamage = false;
    m_nVehicleFlags.bIsDamaged = false;
    m_nVehicleFlags.bHasBeenOwnedByPlayer = false;
    m_nVehicleFlags.bFadeOut = false;
    m_nVehicleFlags.bIsBeingCarJacked = false;
    m_nVehicleFlags.bCreateRoadBlockPeds = false;
    m_nVehicleFlags.bCanBeDamaged = true;
    m_nVehicleFlags.bOccupantsHaveBeenGenerated = false;
    m_nVehicleFlags.bGunSwitchedOff = false;
    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bIsCarParkVehicle = false;
    m_nVehicleFlags.bHasAlreadyBeenRecorded = false;
    m_nVehicleFlags.bPartOfConvoy = false;
    m_nVehicleFlags.bHeliMinimumTilt = false;
    m_nVehicleFlags.bAudioChangingGear = false;
    m_nVehicleFlags.bIsDrowning = false;
    m_nVehicleFlags.bTyresDontBurst = false;
    m_nVehicleFlags.bCreatedAsPoliceVehicle = false;
    m_nVehicleFlags.bRestingOnPhysical = false;
    m_nVehicleFlags.bParking = false;
    // an int, not a bool: the original sets all of eax (mov eax, 1 / xor eax, eax) before keeping its low bit
    m_nVehicleFlags.bCanPark = CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < 0.0f ? 1 : 0;
    m_nVehicleFlags.bFireGun = false;
    m_nVehicleFlags.bDriverLastFrame = false;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;
    m_nVehicleFlags.bIsRCVehicle = false;
    m_nVehicleFlags.bAlwaysSkidMarks = false;
    m_nVehicleFlags.bEngineBroken = false;
    m_nVehicleFlags.bVehicleCanBeTargetted = false;
    m_nVehicleFlags.bPartOfAttackWave = false;
    m_nVehicleFlags.bWinchCanPickMeUp = true;
    m_nVehicleFlags.bImpounded = false;
    m_nVehicleFlags.bVehicleCanBeTargettedByHS = true;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nVehicleFlags.bHasGangLeaningOn = false;
    m_nVehicleFlags.bGangMembersForRoadBlock = false;
    m_nVehicleFlags.bDoesProvideCover = true;
    m_nVehicleFlags.bMadDriver = false;
    m_nVehicleFlags.bUpgradedStereo = false;
    m_nVehicleFlags.bConsideredByPlayer = true;
    m_nVehicleFlags.bPetrolTankIsWeakPoint = true;
    m_nVehicleFlags.bDisableParticles = false;
    m_nVehicleFlags.bHasBeenResprayed = false;
    m_nVehicleFlags.bUseCarCheats = false;
    m_nVehicleFlags.bDontSetColourWhenRemapping = false;
    m_nVehicleFlags.bUnknown59 = false;

    CCarCtrl::UpdateCarCount(this, false);

    ExtendedRemovalRange = 0;
    m_nHealth = VEHICLE_HEALTH_FULL;
    pDriver = NULL;
    m_nNumPassengers = 0;
    m_nNumGettingIn = 0;
    m_nGettingInFlags = 0;
    m_nGettingOutFlags = 0;
    m_nMaxPassengers = MAX_PASSENGERS;
    for (i = 0; i < m_nMaxPassengers; i++)
        pPassengers[i] = NULL;

    DelayedExplosion = 0;
    pDelayedExplosionInflictor = NULL;
    PacMansCollected = 0;
    m_nTimeOfDeath = 0;
    m_pFire = NULL;
    TimeOfLastShotFired = 0;
    GetOutOfCarTimer = 0;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    nUsedForCover = 0;
    m_cHorn = 0;
    m_nHornPattern = 0;
    m_NoHornCount = 0;

    m_GunsCycleIndex = 0;
    m_OrdnanceCycleIndex = 0;

    NumOilSpillsToDo = 0;

    m_pTowingVehicle = NULL;
    m_pVehicleBeingTowed = NULL;

    m_nVehicleFlags.bDriverLastFrame = false;

    BombOnBoard = CARBOMB_NONE;
    pBombOwner = NULL;

    DontUseSmallerRemovalRange = 0;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = false;

    CarAlarmState = 0;

    m_eDoorLockState = CARLOCK_UNLOCKED;

    m_LastTimePrimaryFired = 0;
    m_LastTimeSecondaryFired = 0;

    m_LastTimeGunFired = 0;
    LastDamagedWeaponType = -1;
    pLastDamageEntity = NULL;

    SetUsesCollisionRecords(true);

    LastFrontHeight = LastRearHeight = 0.0f;

    m_nSpecialColModel = -1;
    pEntityWeAreOnForVisibilityCheck = NULL;

    m_nRainHitCount = 0;
    m_nSoundIndex = 0;

    ComedyControlsState = 0;

    StoredCollPolys[0].bValidPolyStored = false;
    StoredCollPolys[1].bValidPolyStored = false;

    pHandling = NULL;
    hFlagsLocal = 0;

    AutoPilot.Mission = 0;
    AutoPilot.TempAction = 0;
    AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
    AutoPilot.AvoidLevelTransitions = false;

    m_newRemapTxdIndex = -1;
    m_remapTxdIndex = -1;
    m_pRemapTexture = NULL;

    m_fxSysEngOverheat = NULL;
    m_fxSysEngFire = NULL;
    m_fxSysHeliDust = NULL;

    pCustomPlateTexture = NULL;

    for (i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        m_upgrades[i] = -1;
    m_wheelScale = 1.0f;
    m_windowsOpenFlags = 0;
    m_nNitroBoosts = 0;

    m_hassleStatus = 0;
    m_SelectedWeapon = SELECTEDWEAPON_NONE;

    WinchType = WINCHTYPE_NONE;

    SetBodyDirtLevel((float)(CGeneral::GetRandomNumber() % 15));
    m_TimeOfCreation = CTimer::GetTimeInMilliseconds();

    SetCollisionLighting(COL_LIGHTING_DEFAULT);
}

// libGTASA's order (its Vehicle.cpp:185, 414, 516, 529): the constructor, the destructor, Shutdown, then operator new.
// The destructor calls functions defined later, so it waits for them and inlines them as the original does (#22), and
// it comes out after CPool's New, Delete and IsValidPtr copies, as the original's 6e2b40 does (#3751)
CVehicle::~CVehicle()
{
    UInt16 passenger_loop;

    CReplay::RecordVehicleDeleted(this);
    // Fix from SilentPatch (MIT, by Silent): a deleted vehicle leaves the list of vehicles of interest. The player's
    // last vehicles stay in CCarCtrl's apCarsToKeep for a while (RegisterVehicleOfInterest, from CPlayerPed), and PC
    // takes a vehicle out of it only where CWorld::ClearExcitingStuffFromArea and the scripts delete one; deleted any
    // other way (the streamer, a wreck's clean-up), its pointer stays, a new vehicle made in its pool slot is
    // "interesting" too, and the next mission's ClearExcitingStuffFromArea stores that random car in an impound garage
    // over the player's
    CCarCtrl::RemoveFromInterestingVehicleList(this);

    CarAlarmState = 0;

    CVehicle::DeleteRwObject();

    CRadar::ClearBlipForEntity(BLIPTYPE_CAR, CPools::GetVehiclePool().GetIndex(this));

    if (pDriver)
    {
        pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (passenger_loop = 0; passenger_loop < m_nMaxPassengers; passenger_loop++)
    {
        if (pPassengers[passenger_loop])
        {
            pPassengers[passenger_loop]->FlagToDestroyWhenNextProcessed();
        }
    }

    if (m_pFire)
    {
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    CCarCtrl::UpdateCarCount(this, true);

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        CCarCtrl::NumAmbulancesOnDuty--;
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
    }
    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        CCarCtrl::NumFireTrucksOnDuty--;
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
    }

    if (m_nSpecialColModel > -1)
    {
        m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
        m_nSpecialColModel = -1;
    }

    if (m_fxSysEngOverheat)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngOverheat);
        m_fxSysEngOverheat = NULL;
    }

    if (m_fxSysEngFire)
    {
        g_fxMan.DestroyFxSystem(m_fxSysEngFire);
        m_fxSysEngFire = NULL;
    }

    if (m_fxSysHeliDust)
    {
        g_fxMan.DestroyFxSystem(m_fxSysHeliDust);
        m_fxSysHeliDust = NULL;
    }

    CustomCarPlate_TextureDestroy();

    Int32 RopeIndex = CRopes::FindRope((uintptr_t)this + VEHICLE_ROPE_ID_OFFSET);
    if (RopeIndex >= 0)
    {
        CRopes::aRopes[RopeIndex].Remove();
    }

    if (!m_nPhysicalFlags.bRenderScorched && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        CDarkel::RegisterCarBlownUpByPlayer(this, 0);
    }
}

void CVehicle::Shutdown()
{
    int32 i;
    for (i = 0; i < NUM_SPECIAL_COL_MODELS; i++)
    {
        if (m_aSpecialColModel[i].GetCollisionData())
            m_aSpecialColModel[i].RemoveCollisionVolumes();
    }
}

void *CVehicle::operator new(size_t nSize)
{
    return CPools::GetVehiclePool().New();
}
void *CVehicle::operator new(size_t nSize, int32 index)
{
    return CPools::GetVehiclePool().New(index);
}

void CVehicle::operator delete(void *pVoid)
{
    CPools::GetVehiclePool().Delete((CVehicle *)pVoid);
}

void CVehicle::operator delete(void *pVoid, int32 index)
{
    CPools::GetVehiclePool().Delete((CVehicle *)pVoid);
}

void CVehicle::DeleteRwObject()
{
    SetRemapTexDictionary(-1);
    RemoveAllUpgrades();
    CEntity::DeleteRwObject();
}

int32 CVehicle::GetRemapIndex()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    // Fix from SilentPatch (MIT, by Silent): SetRemap only asks for the paint job's texture dictionary
    // (m_newRemapTxdIndex); m_remapTxdIndex takes it once the car is drawn. A car stored in a garage before it was
    // ever drawn with its paint job (put in with the camera away from it) had -1 there, so CStoredCar::StoreCar saved
    // no paint job and it came out plain. As SilentPatch has it, the requested one counts when none is set yet
    int32 remapTxdIndex = m_remapTxdIndex;
    if (remapTxdIndex == -1)
        remapTxdIndex = m_newRemapTxdIndex;
    if (remapTxdIndex == -1)
        return -1;

    for (int32 i = 0; i < pModelInfo->GetNumRemaps(); i++)
    {
        if (pModelInfo->GetRemapTxdIndex(i) == remapTxdIndex)
            return i;
    }

    return -1;
}

void CVehicle::SetRemapTexDictionary(int32 index)
{
    if (index != m_remapTxdIndex)
    {
        if (index == -1)
        {
            m_pRemapTexture = NULL;
            CTxdStore::RemoveRef(m_remapTxdIndex);
            m_remapTxdIndex = index;
        }
        m_newRemapTxdIndex = index;
    }
}

void CVehicle::SetRemap(int32 index)
{
    int32 txdName;

    if (index == -1)
        SetRemapTexDictionary(-1);
    else
    {
        txdName = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetRemapTxdIndex(index);
        SetRemapTexDictionary(txdName);
    }
}

// m_storedCollisionLighting holds four lightings, the first two from StoredCollPolys[0] and the last two from [1]
void CVehicle::SetCollisionLighting(uint8 light)
{
    for (int32 i = 0; i < NUM_STORED_COLLISION_LIGHTINGS; i++)
        m_storedCollisionLighting[i] = light;
}

void CVehicle::UpdateLightingFromStoredPolys()
{
    m_storedCollisionLighting[0] = StoredCollPolys[0].lighting;
    m_storedCollisionLighting[1] = StoredCollPolys[0].lighting;
    m_storedCollisionLighting[2] = StoredCollPolys[1].lighting;
    m_storedCollisionLighting[3] = StoredCollPolys[1].lighting;
}

void CVehicle::CalculateLightingFromCollision()
{
    float lighting = 0.0f;
    float wheelLighting;
    for (int32 i = 0; i < NUM_STORED_COLLISION_LIGHTINGS; i++)
    {
        wheelLighting = CColTriangle::CalculateLighting(m_storedCollisionLighting[i], 0.5f);
        lighting += wheelLighting;
    }
    m_lightingFromCollision = lighting * 0.25f;
}

void CVehicle::PreRender()
{
    if (m_baseVehicleType != VEHICLE_TYPE_TRAIN)
        CalculateLightingFromCollision();

    PreRenderDriverAndPassengers();

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pBaseModel->GetNum2dEffects() != 0)
        ProcessLightsForEntity();

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    float envMapCoeff = GetLightingFromCol(false) * 0.4f;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    pModelInfo->SetEnvMapCoeff(envMapCoeff);
}

// Fix from SilentPatch (MIT, by Silent): the plate materials SetupRender gave a vehicle's own plate and plate back,
// with the textures ResetAfterRender gives back
#define MAX_PLATE_MATERIALS_SWAPPED 16
static struct
{
    RpMaterial *pMaterial;
    RwTexture *pTexture;
} aPlateMaterialsSwapped[MAX_PLATE_MATERIALS_SWAPPED];
static int32 nPlateMaterialsSwapped;

static RpMaterial *SetVehiclePlateMaterialCB(RpMaterial *pMaterial, void *pData)
{
    CVehicle *pVehicle = (CVehicle *)pData;
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    char *pName;

    if (pTexture == NULL || (pName = RwTextureGetName(pTexture)) == NULL ||
        nPlateMaterialsSwapped >= MAX_PLATE_MATERIALS_SWAPPED)
        return pMaterial;

    if (!_stricmp("carplate", pName) && pVehicle->GetCustomPlateTexture())
    {
        aPlateMaterialsSwapped[nPlateMaterialsSwapped].pMaterial = pMaterial;
        aPlateMaterialsSwapped[nPlateMaterialsSwapped++].pTexture = pTexture;
        RwTextureAddRef(pTexture);
        RpMaterialSetTexture(pMaterial, pVehicle->GetCustomPlateTexture());
    }
    else if (!_stricmp("carpback", pName))
    {
        aPlateMaterialsSwapped[nPlateMaterialsSwapped].pMaterial = pMaterial;
        aPlateMaterialsSwapped[nPlateMaterialsSwapped++].pTexture = pTexture;
        RwTextureAddRef(pTexture);
        CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, pVehicle->m_nCustomPlateDesign);
    }

    return pMaterial;
}

static RpAtomic *SetVehiclePlateAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetVehiclePlateMaterialCB, pData);
    return pAtomic;
}

void CVehicle::SetupRender()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    // Fix from SilentPatch (MIT, by Silent): every vehicle, bikes included, shows its own plate on all of its "carplate"
    // materials (an upgrade's too) and its design on the "carpback" ones. PC put the vehicle's plate on the one plate
    // material SetCarCustomPlate found in the model, and on cars only
    nPlateMaterialsSwapped = 0;
    RpClumpForAllAtomics((RpClump *)m_pRwObject, SetVehiclePlateAtomicCB, this);

    // PC keeps txd indices where Android has names, and streams the new remap in first
    if (m_newRemapTxdIndex >= 0)
    {
        if (CStreaming::HasModelLoaded(m_newRemapTxdIndex + RESOURCE_ID_TXD))
        {
            if (m_pRemapTexture)
            {
                m_pRemapTexture = NULL;
                CTxdStore::RemoveRef(m_remapTxdIndex);
            }
            m_remapTxdIndex = m_newRemapTxdIndex;
            m_newRemapTxdIndex = -1;
            CTxdStore::AddRef(m_remapTxdIndex);
            m_pRemapTexture = GetFirstTexture(CTxdStore::GetTxd(m_remapTxdIndex));
            if (!m_nVehicleFlags.bDontSetColourWhenRemapping)
                m_colour1 = 1;
        }
        else
            CStreaming::RequestModel(m_newRemapTxdIndex + RESOURCE_ID_TXD, STRFLAG_FORCE_LOAD);
    }
    else
    {
        m_nVehicleFlags.bDontSetColourWhenRemapping = false;
    }

    pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);
    CVehicleModelInfo::SetupLightFlags(this);
    CVehicleModelInfo::SetRemapTexture(m_pRemapTexture);
    CVehicleModelInfo::SetEditableMaterials((RpClump *)GetRwObject());
}

void CVehicle::ResetAfterRender()
{
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    CVehicleModelInfo::ResetEditableMaterials((RpClump *)GetRwObject());

    // Fix from SilentPatch (MIT, by Silent): the model's plate materials get their own textures back (SetupRender), the
    // last one swapped first
    while (nPlateMaterialsSwapped > 0)
    {
        nPlateMaterialsSwapped--;
        RpMaterialSetTexture(aPlateMaterialsSwapped[nPlateMaterialsSwapped].pMaterial,
                             aPlateMaterialsSwapped[nPlateMaterialsSwapped].pTexture);
        RwTextureDestroy(aPlateMaterialsSwapped[nPlateMaterialsSwapped].pTexture);
    }
}

// Render masks GetBodyDirtLevelUInt8's value again, as Android's text does (Vehicle.h says why)
void CVehicle::Render()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    CCarFXRenderer::RemapDirt(pModelInfo, GetBodyDirtLevelUInt8() & 0xf);
    CEntity::Render();
}

void CVehicle::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                              bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (pPhysical->GetIsTypePed() && ((CPed *)pPhysical)->m_nPedFlags.bKnockedOffBike &&
        ((CPed *)pPhysical)->m_pMyVehicle == this)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bFlyer && GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
             pPhysical->DoesNotCollideWithFlyers())
    {
        bSkipTestEntirely = true;
    }
    else if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_pAttachToEntity == pPhysical)
    {
        bSkipCol = true;
    }
    else if (pPhysical->m_pAttachToEntity == this)
    {
        bSkipTestEntirely = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (m_nPhysicalFlags.bInfiniteMass && pPhysical->m_nPhysicalFlags.bInfiniteMass)
    {
        bSkipTestEntirely = true;
    }
    else if (GetIsStuck() && pPhysical->GetIsTypeVehicle() && pPhysical->m_nPhysicalFlags.bInfiniteMass &&
             !pPhysical->m_nPhysicalFlags.bInfiniteMassFixed)
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical->m_nPhysicalFlags.bDoorPhysics || pPhysical->m_nPhysicalFlags.bHangingPhysics ||
             pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipCol = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pObject = (CObject *)pPhysical;

        if (pObject->m_nObjectFlags.bLampPostCollision && pObject->GetMatrix().GetUp().z < 0.66f)
        {
            bSkipTestEntirely = true;
            pObject->m_pNOCollisionVehicle = this;
        }
        else if (pObject->GetModelIndex() >= MODELID_CAR_DOOR && pObject->GetModelIndex() <= MODELID_BODYPART_2)
        {
            bSkipTestEntirely = true;
        }
        else if (pObject->ObjectCreatedBy == TEMP_OBJECT || pObject->m_nObjectFlags.bHasExploded ||
                 !pObject->GetIsStatic())
        {
            if (GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_FORKLIFT)
            {
                if (GetIsStuck() || pObject->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (pObject->m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY &&
                     GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
            {
                CColModel &objCol = pObject->GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f &&
                    objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = pObject->GetMatrix() * vecCentre;
                    if (GetPosition().z > vecCentre.z)
                        bSkipCol = true;
                    else
                    {
                        matInv = Invert(GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                            bSkipCol = true;
                    }
                }
            }
        }

        if (!bSkipCol && !bSkipTestEntirely && !bForceSoftCol && pObject->GetIsStuck())
            bForceBuildingCol = true;
    }
    else if (pPhysical->GetModelIndex() == MODEL_RCBANDIT || pPhysical->GetModelIndex() == MODEL_RCTIGER ||
             pPhysical->GetModelIndex() == MODEL_RCCAM ||
             ((GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCTIGER || GetModelIndex() == MODEL_RCCAM) &&
              (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed())))
    {
        bSkipCol = true;
        m_nPhysicalFlags.bSkipLineCol = true;
    }
    else if (pPhysical == m_pTowingVehicle || pPhysical == m_pVehicleBeingTowed)
    {
        m_nPhysicalFlags.bSkipLineCol = true;
        bForceSoftCol = true;
    }
    else if (pPhysical->GetIsStuck())
    {
        bForceBuildingCol = true;
    }
}

uint8 CVehicle::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    if (m_nPhysicalFlags.bInfiniteMass)
        return nNumChecks;

    // the product is worked out in the test, as libGTASA has it: the declaration's line has no code (DWARF 1118), and
    // 1119 holds MagnitudeSqr's inlined call, both time-step multiplies (:50, :72) and the `>=` (:96); fStepDistSqr's
    // location starts at the second product
    float fStepDistSqr;
    if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= 0.4f * 0.4f)
    {
        float fStepDist = CMaths::Sqrt(fStepDistSqr);
        if (TreatAsPlayerForCollisions())
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                nNumChecks = CMaths::Ceil(fStepDist / 0.15f);
            else
                nNumChecks = CMaths::Ceil(fStepDist / 0.2f);
        }
        else if (fStepDistSqr > 2.0f * 0.4f * 0.4f)
            nNumChecks = CMaths::Ceil(fStepDist / 0.3f);
        else
            nNumChecks = CMaths::Ceil(fStepDist / 0.4f);

        {
            CColModel &CarCol = GetColModel();
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1162).
            // m_pMat, not GetMatrix(): with GetMatrix() cl loads two of the x products the other way round
            float fDivisor = CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetForward())) /
                             (CarCol.GetBoundBoxMax().y - CarCol.GetBoundBoxMin().y);
            fDivisor =
                MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetRight())) /
                                  (CarCol.GetBoundBoxMax().x - CarCol.GetBoundBoxMin().x));
            fDivisor =
                MAX(fDivisor, CTimer::GetTimeStep() * CMaths::Abs(DotProduct(m_vecMoveSpeed, m_pMat->GetUp())) /
                                  (CarCol.GetBoundBoxMax().z - CarCol.GetBoundBoxMin().z));

            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDivisor *= 1.5f;

            if (fDivisor < 1.0f)
                bDoPreCheckAtFullSpeed = true;
            else if (fDivisor < 2.0f)
                bDoPreCheckAtHalfSpeed = true;
        }
    }
    return nNumChecks;
}

eVehicleAppearance CVehicle::GetVehicleAppearance() const
{
    switch (pHandling->mFlags & (MF_IS_BIKE | MF_IS_HELI | MF_IS_PLANE | MF_IS_BOAT))
    {
    case 0:
        return APR_CAR;
    case MF_IS_BIKE:
        return APR_BIKE;
    case MF_IS_HELI:
        return APR_HELI;
    case MF_IS_PLANE:
        return APR_PLANE;
    case MF_IS_BOAT:
        return APR_BOAT;
    }
    return APR_UNKNOWN;
}

void CVehicle::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(index);

    CustomCarPlate_TextureCreate(pModelInfo);
    CVehicleModelInfo::GetComponentsUsed(m_comp1, m_comp2);

    m_nMaxPassengers = CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(index);

    // the RC vehicles (rcbandit, rcbaron, rcraider, rcgoblin, rctiger): a switch here, from its jump table
    switch (GetModelIndex())
    {
    case MODEL_RCBANDIT:
    case MODEL_RCBARON:
    case MODEL_RCRAIDER:
    case MODEL_RCGOBLIN:
    case MODEL_RCTIGER:
        m_nVehicleFlags.bIsRCVehicle = true;
        break;
    default:
        m_nVehicleFlags.bIsRCVehicle = false;
        break;
    }

    switch (GetModelIndex())
    {
    case MODEL_RUSTLER:
    case MODEL_STUNT:
        m_SelectedWeapon = SELECTEDWEAPON_GUNS;
        break;
    case MODEL_BEAGLE:
        m_SelectedWeapon = SELECTEDWEAPON_BOMBS;
        break;
    case MODEL_HYDRA:
    case MODEL_TORNADO:
        m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
        break;
    }
}

bool8 CVehicle::CustomCarPlate_TextureCreate(CVehicleModelInfo *pModelInfo)
{
    // Fix from SilentPatch (MIT, by Silent): each vehicle gets a plate of its own, its custom plate's text and design
    // when it has one, otherwise a random text in the map region's design. PC gave every vehicle of a model without a custom
    // plate the model's plate texture, one text for all of them, and took a custom plate only once the model was
    // loaded (CVehicleModelInfo::CustomCarPlatingAvailable)
    char plateText[CARPLATE_NUM_CHARS + 1];
    char *pCustomText = pModelInfo->GetCustomCarPlateText();

    if (pCustomText)
        strncpy(plateText, pCustomText, CARPLATE_NUM_CHARS);
    else
        CCustomCarPlateMgr::GeneratePlateText(plateText, CARPLATE_NUM_CHARS);
    plateText[CARPLATE_NUM_CHARS] = '\0';

    m_nCustomPlateDesign = pModelInfo->GetCustomCarPlateDesign();  // CARPLATE_DESIGN_DEFAULT: the map region's
    pCustomPlateTexture = CCustomCarPlateMgr::CreatePlateTexture(plateText, m_nCustomPlateDesign);
    pModelInfo->SetCustomCarPlateText(NULL);
    pModelInfo->SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);
    return true;
}

void CVehicle::CustomCarPlate_TextureDestroy()
{
    if (pCustomPlateTexture)
    {
        RwTextureDestroy(pCustomPlateTexture);
        pCustomPlateTexture = NULL;
    }
}

Bool8 CVehicle::CanBeDeleted() const
{
    UInt16 passenger_loop;

    if (m_nNumGettingIn != 0)
        return false;
    if (m_nGettingOutFlags != 0)
        return false;

    if (pDriver && (pDriver->GetCharCreatedBy() == MISSION_CHAR ||
                    (pDriver->GetPedState() != PED_DRIVING && pDriver->GetPedState() != PED_DEAD)))
        return false;

    for (passenger_loop = 0; passenger_loop < MAX_PASSENGERS; passenger_loop++)
    {
        if (pPassengers[passenger_loop] &&
            (pPassengers[passenger_loop]->GetCharCreatedBy() == MISSION_CHAR ||
             (pPassengers[passenger_loop]->GetPedState() != PED_DRIVING &&
              pPassengers[passenger_loop]->GetPedState() != PED_DEAD)))
            return false;
        if (pPassengers[passenger_loop] && pPassengers[passenger_loop]->GetPedState() != PED_DRIVING &&
            pPassengers[passenger_loop]->GetPedState() != PED_DEAD)
            return false;
    }

    switch (VehicleCreatedBy)
    {
    case RANDOM_VEHICLE:
        return true;
    case MISSION_VEHICLE:
        return false;
    case PARKED_VEHICLE:
        return true;
    case PERMANENT_VEHICLE:
        return false;
    }
    return true;
}

float CVehicle::ProcessWheelRotation(tWheelState WheelState, const CVector &vecForward, const CVector &WheelSpeed,
                                     float fRadius)
{
    float WheelPitchIncrement;

    switch (WheelState)
    {
    case WS_SPINNING:
        WheelPitchIncrement = -1.1f;
        break;
    case WS_LOCKED:
        WheelPitchIncrement = 0.0f;
        break;
    default:
        WheelPitchIncrement = -DotProduct(WheelSpeed, vecForward) / fRadius;
        break;
    }

    return WheelPitchIncrement;
}

// fMassRot's second quotient and the traction loss's factor are in parentheses (as in ProcessBikeWheel, they decide
// the x87 scheduling round ApplyMoveForce's argument and the order of the second DotProduct's products). PC differs
// from Android in: both stop speeds start at 0.0f with no else arms setting them; bDriving is set by an if/else on
// bBraking (Android's `!bBraking && ...` puts this in ebp and pWheelState in ebx, the other way round); -fBurstTyreMod
// is fBurstTyreMod * -1.0f; the stop speed test takes the forward one first; the normalising test is <= 0.0f with the
// 1.0f arm first; fMassRot divides by m_fMass itself.
// A fix of PC's own frame-rate dependence (#4952, GTA_FIXES: docs/decompiling.md). Off the gas and off the brake,
// ProcessWheel and ProcessBikeWheel slow each wheel by a rolling friction (m_fWheelFriction over the mass) that PC
// takes once a frame, not once a time step as the brakes' fBrakeDeceleration and the tyres' fAdhesiveLimit are. So the
// faster the frame rate, the harder a coasting vehicle slows: an NRG-500's rolling friction alone takes 2.25 m/s off
// it each second at 25 fps, 5.4 at 60 and 27 at 300. A frame shorter than some 1.2 ms (860 fps) on tarmac makes the
// per-frame friction more than the time step's grip: the wheel is taken as locked and slows the bike by all the grip
// it has. Here the friction is per time step, PC's a frame at its 25 fps (a frame of 2.0 of time step) times
// ROLLING_FRICTION_PER_TIME_STEP, then times the time step, so at 25 fps nothing changes
#define ROLLING_FRICTION_PER_TIME_STEP 0.5f  // PC's rolling friction is a frame's at 25 fps: half of it a time step
// A fix of PC's own frame-rate dependence (#4956). Under its grip, a tyre stops a share of its contact point's speed (1
// over the wheels on the ground) each frame. With all four tyres gripping, the shares add up to the whole speed each
// frame, which holds at any frame rate; but in a burnout (CAutomobile::nBrakesOn) the rear tyres have no grip, the
// front ones alone hold the car against the burnout's turn (CAutomobile::ProcessCarWheelPair), and a share a frame
// against a turn a time step lets the car spin slower the higher the frame rate: with the turn alone made per time
// step, an Infernus turned 176 degrees in 4 s at 25 fps, 91 at 60 and 39 at 140. There the share is per time step, PC's
// a 25 fps frame times BURNOUT_GRIP_SHARE_PER_TIME_STEP, then times the time step, so at 25 fps nothing changes
#define BURNOUT_GRIP_SHARE_PER_TIME_STEP 0.5f
// A fix of PC's own frame-rate dependence (#4956). A burst tyre adds a random sideways kick to the speed its tyre stops
// (up to fBurstTyreMod of the forward speed, a bike's fBurstBikeTyreMod), a new one each frame, and the next frame the
// tyres stop that sideways speed again: at 25 fps each kick moves the vehicle for a frame's 40 ms, so it wobbles and
// drifts off its line. The tyres stop their whole share each frame however short it is, and their grip caps a frame's
// push at a time step's, so the higher the frame rate the shorter each kick lasts and the less of it gets through: a
// car on a burst front tyre at 20 m/s yawed 2.3 degrees a second on average at 25 fps, 0.45 at 140 and 0.02 uncapped,
// and drifted 5 m off its line in 8 s at 25 fps (root mean square), 0.6 m at 140 and none uncapped; a bike 5.7, 2.7 and
// 0.7 degrees a second. On a vehicle with a burst tyre the sideways share and the kick are per time step here (as in a
// burnout, above), PC's a 25 fps frame times BURST_TYRE_SIDE_SHARE_PER_TIME_STEP, then times the time step, and each
// wheel's kick is drawn once every BURST_TYRE_KICK_FRAME_MS of the game clock (PC's frame at its 25 fps) and kept in
// between: drawn every frame, the kicks still average out. At 25 fps nothing changes
#define BURST_TYRE_SIDE_SHARE_PER_TIME_STEP 0.5f
#define BURST_TYRE_KICK_FRAME_MS 40

// whether a car's or a bike's tyre is burst (the share above)
static bool HasBurstTyre(CVehicle *pVehicle)
{
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        for (int32 i = 0; i < MAX_WHEELS; i++)
            if (((CAutomobile *)pVehicle)->Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
                return true;
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        for (int32 i = 0; i < NUM_BIKE_WHEELS; i++)
            if (((CBike *)pVehicle)->m_nWheelStatus[i] == DT_WHEEL_BURST)
                return true;
    }
    return false;
}

// a burst tyre's kick (above), drawn once every BURST_TYRE_KICK_FRAME_MS and kept for the vehicle's wheel, by its pool
// slot; at 25 fps every frame draws a new one, as PC does
static float BurstTyreKick(CVehicle *pVehicle, int32 nWheel, float fMod)
{
    static float s_afKick[NUM_VEHICLES][MAX_WHEELS];
    static uint32 s_anKickStep[NUM_VEHICLES][MAX_WHEELS];  // the step the kick was drawn in, plus 1 (0: none yet)
    int32 nSlot = CPools::GetVehiclePool().GetJustIndex(pVehicle);
    uint32 nStep = CTimer::GetTimeInMilliseconds() / BURST_TYRE_KICK_FRAME_MS + 1;
    if (s_anKickStep[nSlot][nWheel] != nStep)
    {
        s_afKick[nSlot][nWheel] = CGeneral::GetRandomNumberInRange(fMod * -1.0f, fMod);
        s_anKickStep[nSlot][nWheel] = nStep;
    }
    return s_afKick[nSlot][nWheel];
}

// A fix of PC's own frame-rate dependence (#4956). A car or a bike driven or coasting along a wall, pointing a little
// into it, scrapes it every frame. Each frame the wall (CPhysical::ApplyCollisionAlt) bounces the body off it, and the
// tyres, which stop their whole share of their sideways speed each frame, then turn the vehicle's speed back along its
// heading, into the wall. So every frame brings a new hit (at 300 fps half as hard as at 25, twelve times as often),
// and the wall's friction, a share of each hit (CPhysical::ProcessCollisionSectorList), takes more speed a second the
// more frames there are: an Admiral coasting along a wall from 15 m/s at 4 degrees was down to 8.2 m/s after 2 s at 25
// fps, 7.3 at 60, 6.1 at 140 and 5.5 at 300, and an NRG-500 to 8.0 at 25 fps and 3.5 at 300. While the body has been
// against a wall or anything fixed (bHasHitWall) within WALL_CONTACT_FRAME_MS of the game clock (PC's frame at its 25
// fps; the hits come and go from frame to frame), the sideways share is per time step here, PC's a 25 fps frame times
// WALL_GRIP_SIDE_SHARE_PER_TIME_STEP, then times the time step, at most all of it, so at 25 fps (and below) nothing
// changes
#define WALL_GRIP_SIDE_SHARE_PER_TIME_STEP 0.5f
#define WALL_CONTACT_FRAME_MS 40

// the game time a vehicle's body was last against a wall, plus 1 (0: not yet), by its pool slot
static uint32 s_anWallContactTime[NUM_VEHICLES];

// CAutomobile::ProcessControl and CBike::ProcessControl call this before CPhysical::ProcessControl clears the last
// frame's bHasHitWall
void CVehicle::NoteBodyAgainstWall()
{
    if (GetHasHitWall())
        s_anWallContactTime[CPools::GetVehiclePool().GetJustIndex(this)] = CTimer::GetPreviousTimeInMilliseconds() + 1;
}

// the share of a tyre's sideways speed it stops a frame (1: PC's), per time step while the body is against a wall
static float WallGripSideShare(CVehicle *pVehicle)
{
    uint32 nContactTime = s_anWallContactTime[CPools::GetVehiclePool().GetJustIndex(pVehicle)];
    if (nContactTime == 0 || CTimer::GetTimeInMilliseconds() + 1 - nContactTime > WALL_CONTACT_FRAME_MS)
        return 1.0f;
    return MIN(1.0f, CTimer::GetTimeStep() * WALL_GRIP_SIDE_SHARE_PER_TIME_STEP);
}

void CVehicle::ProcessWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                            int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                            float fAdhesiveLimit, char WheelNum, float *pWheelPitchIncrement, tWheelState *pWheelState,
                            uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    if (bBraking)
        bDriving = false;
    else
        bDriving = fDriveAcceleration != 0.0f;

    fAdhesiveLimit *= CTimer::GetTimeStep();

    if (*pWheelState != WS_ROLLING)
    {
        bAlreadySkidding = true;
        fAdhesiveLimit *= pHandling->fTractionLoss;
        if (*pWheelState == WS_SPINNING && (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE))
        {
            fAdhesiveLimit *= (1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS);
        }
    }

    *pWheelState = WS_ROLLING;

    // the share of the contact speed the tyre stops, a frame's, per time step in a burnout (above)
    float fStopShareScale = 1.0f;
    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile *)this)->nBrakesOn)
        fStopShareScale = CTimer::GetTimeStep() * BURNOUT_GRIP_SHARE_PER_TIME_STEP;
    // and sideways, per time step against a wall or with a burst tyre (above)
    float fSideShareScale = MIN(fStopShareScale, WallGripSideShare(this));
    if (HasBurstTyre(this))
        fSideShareScale = CTimer::GetTimeStep() * BURST_TYRE_SIDE_SHARE_PER_TIME_STEP;

    float fSpeedAlongRight = DotProduct(vecSpeed, vecRight);
    if (fSpeedAlongRight != 0.0f)
    {
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels * fSideShareScale;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstSpeedMax) *
                                    BurstTyreKick(this, WheelNum, fBurstTyreMod) * fSideShareScale;
    }

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels * fStopShareScale;

        if (!bBraking && CMaths::Abs(GetGasPedal()) < 0.01f)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
                fDriveDeceleration = 0.0f;
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.1f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
            fDriveDeceleration *= CTimer::GetTimeStep() * ROLLING_FRICTION_PER_TIME_STEP;
        }

        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            float fSpinupLimit = WS_TRAC_FRAC_LIMIT;
            if (fSpeedAlongForward > 0.15f && (WheelNum == FRONT_LEFT_WHEEL || WheelNum == FRONT_RIGHT_WHEEL))
                fSpinupLimit *= 2.0f;

            if (bDriving && CMaths::Abs(fStopSpeedAlongForward) > fAdhesiveLimit * fSpinupLimit)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;
        else if (*pWheelState == WS_SPINNING && (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE))
            fPercentageUsed *= 1.0f - CMaths::Abs(m_fGasPedal) * WS_ALREADY_SPINNING_LOSS;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward *= fMagnitude;
        fStopSpeedAlongRight *= fMagnitude;
    }

    if (fStopSpeedAlongForward != 0.0f || fStopSpeedAlongRight != 0.0f)
    {
        CVector vecSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecRotSpeed = vecSpeed;
        bool bUseAltRotSpeed = false;

        if (pHandling->fSuspensionAntiDive > 0.0f)
        {
            if (bBraking)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * pHandling->fSuspensionAntiDive);
            }
            else if (bDriving)
            {
                bUseAltRotSpeed = true;
                vecRotSpeed -= fStopSpeedAlongForward * (vecForward * (pHandling->fSuspensionAntiDive * 0.5f));
            }
        }

        CVector vecNormalisedSpeed = vecSpeed;
        CVector vecNormalisedRotSpeed = vecRotSpeed;

        float fSpeedAlongNormal = vecSpeed.Magnitude();
        float fRotSpeedAlongNormal = fSpeedAlongNormal;
        if (bUseAltRotSpeed)
            fRotSpeedAlongNormal = vecRotSpeed.Magnitude();

        if (fSpeedAlongNormal <= 0.0f)
            vecNormalisedSpeed.x = 1.0f;
        else
            vecNormalisedSpeed = vecNormalisedSpeed / fSpeedAlongNormal;

        if (!bUseAltRotSpeed)
            vecNormalisedRotSpeed = vecNormalisedSpeed;
        else if (fRotSpeedAlongNormal <= 0.0f)
            vecNormalisedRotSpeed.x = 1.0f;
        else
            vecNormalisedRotSpeed = vecNormalisedRotSpeed / fRotSpeedAlongNormal;

        float fMass = m_fMass;
        float fMassRot =
            1.0f / (1.0f / m_fMass + CrossProduct(vecOffset, vecNormalisedRotSpeed).MagnitudeSqr() / m_fTurnMass);

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fRotSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedRotSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);
        ApplyTurnForce(vecForceRot, vecOffset);
    }
}

// fMassRot's two quotients are in parentheses: without them, before ApplyMoveForce the original schedules `mov edx,
// esp` (the argument's address) ahead of the three `fstp`s that drop CrossProduct's components, and cl puts it after
// them (docs/symptoms/2026-11-11-1525-*). PC differs from Android in: both stop speeds start at 0.0f with no else
// arms setting them (declared forward, right in one line: the other order sums fMagnitudeSqr's squares the other way round); -fBurstBikeTyreMod
// is fBurstBikeTyreMod * -1.0f; the BMX test comes first, on its own, with no pDriver or GetAccelerate check; the
// stop speed test takes the forward one first; fMassRot divides by m_fMass itself.
void CVehicle::ProcessBikeWheel(CVector &vecForward, CVector &vecRight, CVector &vecSpeed, CVector &vecOffset,
                                int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                                float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum,
                                float *pWheelPitchIncrement, tWheelState *pWheelState, eBikeWheelSpecial WheelSp,
                                uint16 nWheelDamage)
{
    static bool bAlreadySkidding = false;
    static bool bBraking = false;
    static bool bDriving = false;
    static bool bReversing = false;
    float fStopSpeedAlongForward = 0.0f, fStopSpeedAlongRight = 0.0f;

    float fSpeedAlongForward = DotProduct(vecSpeed, vecForward);

    bBraking = fDriveDeceleration != 0.0f;

    if (bBraking)
    {
        bDriving = false;
        bReversing = false;
    }
    else
    {
        bDriving = fDriveAcceleration != 0.0f;
        bReversing = fDriveAcceleration < 0.0f;
    }

    if (*pWheelState != WS_ROLLING)
        bAlreadySkidding = true;

    *pWheelState = WS_ROLLING;

    fAdhesiveLimit *= CTimer::GetTimeStep();
    if (bAlreadySkidding)
        fAdhesiveLimit *= pHandling->fTractionLoss;

    float fSpeedAlongRight;
    if (WheelSp == BIKE_WHEEL_F_SLIP || WheelSp == BIKE_WHEEL_R_SLIP)
        fSpeedAlongRight = 0.0f;
    else
        fSpeedAlongRight = DotProduct(vecSpeed, vecRight);

    if (fSpeedAlongRight != 0.0f)
    {
        // the sideways share and a burst tyre's kick, per time step against a wall or on a burst tyre (ProcessWheel's)
        float fSideShareScale = WallGripSideShare(this);
        if (HasBurstTyre(this))
            fSideShareScale = CTimer::GetTimeStep() * BURST_TYRE_SIDE_SHARE_PER_TIME_STEP;
        fStopSpeedAlongRight = -fSpeedAlongRight / nNoOfContactWheels * fSideShareScale;

        if (nWheelDamage == 1)
            fStopSpeedAlongRight += MIN(fSpeedAlongForward, fBurstBikeSpeedMax) *
                                    BurstTyreKick(this, WheelNum, fBurstBikeTyreMod) * fSideShareScale;
    }

    if (bDriving)
    {
        fStopSpeedAlongForward = fDriveAcceleration;

        if (fStopSpeedAlongRight > 0.0f)
        {
            if (fStopSpeedAlongRight > fAdhesiveLimit)
                fStopSpeedAlongRight = fAdhesiveLimit;
        }
        else
        {
            if (fStopSpeedAlongRight < -fAdhesiveLimit)
                fStopSpeedAlongRight = -fAdhesiveLimit;
        }
    }
    else if (fSpeedAlongForward != 0.0f)
    {
        fStopSpeedAlongForward = -fSpeedAlongForward / nNoOfContactWheels;

        if (!bBraking && ABS(GetGasPedal()) < 0.01f)
        {
            if (GetVehicleType() == VEHICLE_TYPE_BMX)
            {
                if (fStopSpeedAlongForward > -0.05f && fStopSpeedAlongForward < 0.05f)
                    fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.5f / (pHandling->fMass + 200.0f);
            }
            else if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.6f / (pHandling->fMass + 200.0f);
            else if (pHandling->fMass < 500.0f)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else if (GetModelIndex() == MODEL_RCBANDIT)
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction * 0.2f / pHandling->fMass;
            else
                fDriveDeceleration = mod_HandlingManager.m_fWheelFriction / pHandling->fMass;
            fDriveDeceleration *= CTimer::GetTimeStep() * ROLLING_FRICTION_PER_TIME_STEP;
        }

        if (fDriveDeceleration <= fAdhesiveLimit)
        {
            if (fStopSpeedAlongForward > 0.0f)
            {
                if (fStopSpeedAlongForward > fDriveDeceleration)
                    fStopSpeedAlongForward = fDriveDeceleration;
            }
            else
            {
                if (fStopSpeedAlongForward < -fDriveDeceleration)
                    fStopSpeedAlongForward = -fDriveDeceleration;
            }
        }
        else
        {
            if (CMaths::Abs(fSpeedAlongForward) > 0.005f)
                *pWheelState = WS_LOCKED;
        }
    }

    float fAdhesiveLimitSqr = CMaths::Sqr(fAdhesiveLimit);
    float fMagnitudeSqr = CMaths::Sqr(fStopSpeedAlongRight) + CMaths::Sqr(fStopSpeedAlongForward);

    if (fMagnitudeSqr > fAdhesiveLimitSqr)
    {
        if (*pWheelState != WS_LOCKED)
        {
            if (bDriving && fSpeedAlongForward < 0.1f)
                *pWheelState = WS_SPINNING;
            else
                *pWheelState = WS_SKIDDING;
        }

        float fPercentageUsed = pHandling->fTractionLoss;
        if (bAlreadySkidding)
            fPercentageUsed = 1.0f;

        float fMagnitude = fAdhesiveLimit / CMaths::Sqrt(fMagnitudeSqr) * fPercentageUsed;
        fStopSpeedAlongForward *= fMagnitude;
        fStopSpeedAlongRight *= fMagnitude;

        if (fSideAdhesiveMult < 1.0f)
            fStopSpeedAlongRight *= fSideAdhesiveMult;
    }
    else if (fSideAdhesiveMult < 1.0f)
    {
        if (!bAlreadySkidding)
            fSideAdhesiveMult *= pHandling->fTractionLoss;

        if (fMagnitudeSqr > fAdhesiveLimitSqr * fSideAdhesiveMult * fSideAdhesiveMult)
        {
            float fMagnitude = fAdhesiveLimit * fSideAdhesiveMult / CMaths::Sqrt(fMagnitudeSqr);
            fStopSpeedAlongRight *= fMagnitude;
        }
    }

    if (fStopSpeedAlongForward != 0.0f || fStopSpeedAlongRight != 0.0f)
    {
        CVector vecSpeed = vecRight * fStopSpeedAlongRight + vecForward * fStopSpeedAlongForward;
        CVector vecNormalisedSpeed = vecSpeed;
        vecNormalisedSpeed.Normalise();

        float fSpeedAlongNormal = vecSpeed.Magnitude();

        float fMass = m_fMass;
        float fMassRot =
            1.0f / (1.0f / m_fMass + (CrossProduct(vecOffset, vecNormalisedSpeed).MagnitudeSqr() / m_fTurnMass));

        float fImpulseMagnitude = fSpeedAlongNormal * fMass;
        float fImpulseMagnitudeRot = fSpeedAlongNormal * fMassRot;

        CVector vecForce = vecNormalisedSpeed * fImpulseMagnitude;
        CVector vecForceRot = vecNormalisedSpeed * fImpulseMagnitudeRot;

        ApplyMoveForce(vecForce);

        float fRightForce = DotProduct(vecForceRot, GetMatrix().GetRight());
        float fRightOffset = DotProduct(GetMatrix().GetRight(), vecOffset);
        float fForwardOffset = DotProduct(vecOffset, GetMatrix().GetForward());

        if (WheelNum != 1 || (!bBraking && !bReversing))
            ApplyTurnForce(fTweakBikeWheelTurnForce * (vecForceRot - fRightForce * GetMatrix().GetRight()),
                           vecOffset - fRightOffset * GetMatrix().GetRight());

        ApplyTurnForce(fRightForce * GetMatrix().GetRight(), fForwardOffset * GetMatrix().GetForward());
    }
}

// PC's keeps the tyre's piece type and returns its offset from the front left wheel's, where Android returns the
// offset in each branch
UInt32 CVehicle::FindTyreNearestPoint(float PointX, float PointY)
{
    UInt32 ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
    CVector Diff;
    float DotFront, DotRight;
    Diff.x = PointX - GetPosition().x;
    Diff.y = PointY - GetPosition().y;
    Diff.z = 0.0f;

    DotFront = DotProduct(Diff, GetMatrix().GetForward());
    DotRight = DotProduct(Diff, GetMatrix().GetRight());

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (DotFront > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_REARLEFTWHEEL;
    }
    else if (DotFront > 0.0f)
    {
        if (DotRight > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_FRONTRIGHTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
    }
    else
    {
        if (DotRight > 0.0f)
            ReturnVal = COLPOINT_PIECETYPE_REARRIGHTWHEEL;
        else
            ReturnVal = COLPOINT_PIECETYPE_REARLEFTWHEEL;
    }
    return ReturnVal - COLPOINT_PIECETYPE_FRONTLEFTWHEEL;
}

Bool8 CVehicle::CanVehicleBeDamaged(CEntity *pInflictor, eWeaponType WeaponUsed, Bool8 *pBeingShotAt)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return false;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer && pInflictor != FindPlayerPed() &&
        pInflictor != FindPlayerVehicle())
        return false;

    if (FindPlayerPed() && pInflictor == FindPlayerPed() && FindPlayerPed()->m_pAttachToEntity == this)
        return false;

    *pBeingShotAt = false;
    if (!CanPhysicalBeDamaged(WeaponUsed, pBeingShotAt))
        return false;

    if (*pBeingShotAt && GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
        return false;

    return true;
}

void CVehicle::InflictDamage(CEntity *pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos)
{
    Bool8 bBeingShotAt = false;
    float OldHealth;

    if (!CanVehicleBeDamaged(pInflictor, WeaponUsed, &bBeingShotAt))
        return;

    // the player's damage halved once the game is all done, as boat.cpp and Bike.cpp write it, where Android's calls
    // ReduceVehicleDamage: the original has no copy of an inline of that name (#3901)
    if (GetStatus() == STATUS_PLAYER && CStats::GetPercentageProgress() >= 100.0f)
        damage *= 0.5f;

    if (damage > 10.0f && (pInflictor == FindPlayerPed() || pInflictor == FindPlayerVehicle()))
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            CWorld::Players[CWorld::PlayerInFocus].HavocCaused += DAMAGED_VEHICLE_HAVOC;
            CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 1.0f;
            CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % DAMAGED_VEHICLE_PROPERTY_SPREAD +
                                                          DAMAGED_VEHICLE_PROPERTY_MIN);
        }
    }

    if (pInflictor && pInflictor->GetIsTypePed() &&
        (GetBaseVehicleType() == VEHICLE_TYPE_CAR || GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
    {
        int32 nHitTyreChance = 0;
        switch (WeaponUsed)
        {
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
        case WEAPONTYPE_UZI_DRIVEBY:
            nHitTyreChance = 5;
            break;
        case WEAPONTYPE_DESERT_EAGLE:
            nHitTyreChance = 64;
            break;
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
            nHitTyreChance = 10;
            break;
        }

        if (((CPed *)pInflictor)->IsPlayer())
            nHitTyreChance = 0;

        if (((CPed *)pInflictor)->m_pMyVehicle &&
            ((CPed *)pInflictor)->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (nHitTyreChance > 1)
                nHitTyreChance = 1;
        }
        else if (GetModelIndex() == MODEL_COPBIKE && pDriver && pDriver->GetPedType() == PEDTYPE_COP)
        {
            nHitTyreChance = 0;
        }

        if (nHitTyreChance != 0 && !m_nVehicleFlags.bTyresDontBurst &&
            (CGeneral::GetRandomNumber() & 127) < nHitTyreChance)
        {
            if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, false);
            }
            else if (GetVehicleAppearance() == APR_CAR)
            {
                BurstTyre(FindTyreNearestPoint(Pos.x, Pos.y) + COLPOINT_PIECETYPE_FRONTLEFTWHEEL, true);
            }
        }
    }

    if (m_nVehicleFlags.bPetrolTankIsWeakPoint)
    {
        if (bBeingShotAt && pInflictor && pInflictor->GetIsTypePed() && ((CPed *)pInflictor)->IsPlayer())
        {
            CVector petrolCapPosL = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                                        ->GetPosnOnVehicle(VEHICLE_PETROLCAP_POSN);

            if (petrolCapPosL != CVector(0.0f, 0.0f, 0.0f))
            {
                CVector petrolCapPosW;
                petrolCapPosW = GetMatrix() * petrolCapPosL;
                CVector diff;
                diff = Pos - petrolCapPosW;

                if (diff.Magnitude() < 0.25f)
                    damage = CMaths::Min(m_nHealth, 1100.0f);
            }
        }
    }

    if ((GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE) &&
        !m_nVehicleFlags.bIsRCVehicle)
    {
        if (WeaponUsed != WEAPONTYPE_EXPLOSION && WeaponUsed != WEAPONTYPE_GRENADE && WeaponUsed != WEAPONTYPE_ROCKET &&
            WeaponUsed != WEAPONTYPE_ROCKET_HS)
            damage *= 0.4f;
    }

    if (m_nHealth > 0.0f)
    {
        LastDamagedWeaponType = WeaponUsed;
        if (pInflictor)
        {
            pLastDamageEntity = pInflictor;
            REGREF(pInflictor, &pLastDamageEntity);
        }

        if (m_nHealth > damage)
        {
            OldHealth = m_nHealth;
            m_nHealth -= damage;

            switch (GetStatus())
            {
            case STATUS_PLAYER:
            case STATUS_SIMPLE:
            case STATUS_PHYSICS:
                if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
                {
                    if (pDriver)
                    {
                        CEventVehicleDamageWeapon event(this, pInflictor, WeaponUsed);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }

                    for (int loop = 0; loop < m_nMaxPassengers; loop++)
                    {
                        if (pPassengers[loop])
                        {
                            CEventVehicleDamageWeapon event(this, pInflictor, WeaponUsed);
                            pPassengers[loop]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
                break;
            }

            if (OldHealth >= VEHICLE_HEALTH_ON_FIRE && m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile *)this)->Damage.SetEngineStatus(DT_ENGINE_ON_FIRE);
                    ((CAutomobile *)this)->pEntityThatSetUsOnFire = pInflictor;
                    if (pInflictor)
                        REGREF(pInflictor, &((CAutomobile *)this)->pEntityThatSetUsOnFire);
                }
            }
        }
        else
        {
            m_nHealth = 0.0f;

            if (pInflictor == FindPlayerPed())
            {
                if (GetVehicleType() == VEHICLE_TYPE_HELI && !m_nVehicleFlags.bIsRCVehicle)
                    CCrime::ReportCrime(CRIME_DESTROY_HELI, this, (CPed *)pInflictor);
                else if (GetVehicleType() == VEHICLE_TYPE_PLANE && !m_nVehicleFlags.bIsRCVehicle)
                    CCrime::ReportCrime(CRIME_DESTROY_PLANE, this, (CPed *)pInflictor);
                else
                    CCrime::ReportCrime(CRIME_DESTROY_VEHICLE, this, (CPed *)pInflictor);
            }

            if (WeaponUsed == WEAPONTYPE_EXPLOSION)
            {
                // 1 to about 3 seconds
                DelayedExplosion = 1000 + (CGeneral::GetRandomNumber() & 2047);
                pDelayedExplosionInflictor = pInflictor;
                if (pInflictor)
                    REGREF(pInflictor, &pDelayedExplosionInflictor);
            }
            else
            {
                BlowUpCar(pInflictor, false);
            }
        }
    }

    if (GetIsLawEnforcer() && pInflictor == FindPlayerPed())
    {
        FindPlayerPed()->SetWantedLevelNoDrop(1);
    }
}

// DelayedExplosion's count at a time of the game clock, at PC's DELAYED_EXPLOSION_FRAME_COUNT a 40 ms frame (#4956):
// worked out whole, so the difference between two frames' counts loses no fraction
static UInt32 DelayedExplosionCountAt(UInt32 Milliseconds)
{
    return Milliseconds / DELAYED_EXPLOSION_FRAME_MS * DELAYED_EXPLOSION_FRAME_COUNT +
           Milliseconds % DELAYED_EXPLOSION_FRAME_MS * DELAYED_EXPLOSION_FRAME_COUNT / DELAYED_EXPLOSION_FRAME_MS;
}

void CVehicle::ProcessDelayedExplosion()
{
    if (DelayedExplosion)
    {
        UInt32 OldDelayedExplosion = DelayedExplosion;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC takes the time step's
        // 1000/60 a frame, cut to a whole number, so the faster the frame rate, the more each frame loses: a timed car
        // bomb's 7000 went off after 8.5 s at 25 fps, 11.7 s at 300 and 14 s at 500, and from about 830 fps a frame's
        // count is 0: a car bomb never went off, and a car wrecked by a blast blew up only at its burn's 5 s, not 1-3 s
        // after. Here the count goes with the game clock at PC's 33 a 40 ms frame, its 25 fps
        UInt32 TimeExpired = 0;
        if (CTimer::GetTimeInMilliseconds() > CTimer::GetPreviousTimeInMilliseconds())  // not a clock set back
            TimeExpired = DelayedExplosionCountAt(CTimer::GetTimeInMilliseconds()) -
                          DelayedExplosionCountAt(CTimer::GetPreviousTimeInMilliseconds());

        if (DelayedExplosion <= TimeExpired)
        {
            DelayedExplosion = 0;
        }
        else
        {
            DelayedExplosion -= TimeExpired;
        }

        // PC's test is `<= 0` (a ja; Android's `== 0` gives a jne)
        if (DelayedExplosion <= 0)
        {
            BlowUpCar(pDelayedExplosionInflictor, false);
        }
    }
}

bool CVehicle::AddPassenger(CPed *pPed)
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    for (int i = 0; i < m_nMaxPassengers; i++)
    {
        if (pPassengers[i] == NULL)
        {
            pPassengers[i] = pPed;
            REGREF(pPassengers[i], (CEntity **)&pPassengers[i]);
            m_nNumPassengers++;
            return true;
        }
    }
    return false;
}

bool CVehicle::AddPassenger(CPed *pPed, uint8 nSeat)
{
    if (m_nVehicleFlags.bIsBus)
        return AddPassenger(pPed);

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyTurnForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp(), -0.1f * GetMatrix().GetForward());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.2f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);

    if (nSeat < m_nMaxPassengers && pPassengers[nSeat] == NULL)
    {
        pPassengers[nSeat] = pPed;
        REGREF(pPassengers[nSeat], (CEntity **)&pPassengers[nSeat]);
        m_nNumPassengers++;
        return true;
    }
    return false;
}

void CVehicle::RemovePassenger(CPed *pPed)
{
    if (pPed == NULL)
        return;

    if (GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
    {
        for (int i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i] == pPed)
            {
                TIDYREF(pPassengers[i], (CEntity **)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
    else
    {
        for (int i = 0; i < m_nMaxPassengers; i++)
        {
            if (pPassengers[i] == pPed)
            {
                TIDYREF(pPassengers[i], (CEntity **)&pPassengers[i]);
                pPassengers[i] = NULL;
                m_nNumPassengers--;
                return;
            }
        }
    }
}

void CVehicle::SetDriver(CPed *pPed)
{
    TIDYREF(pDriver, (CEntity **)&pDriver);
    pDriver = pPed;
    REGREF(pDriver, (CEntity **)&pDriver);

    if (m_nVehicleFlags.bFreebies && pPed == FindPlayerPed())
    {
        m_nVehicleFlags.bFreebies = false;
        switch (GetModelIndex())
        {
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            CStreaming::RequestModel(MODEL_CHROMEGUN, STRFLAG_DONTDELETE);
            m_nVehicleFlags.bFreebies = true;
            break;
        case MODEL_TAXI:
        case MODEL_CABBIE:
            CWorld::Players[CWorld::PlayerInFocus].Score += 12;
            break;
        case MODEL_AMBULAN:  // ambulance
            CWorld::Players[0].AddHealth(20);
            break;
        case MODEL_ENFORCER:
            pPed->m_nArmour = MAX((float)CWorld::Players[0].MaxArmour, pPed->m_nArmour);
            break;
        case MODEL_CADDY:
            if (!pPed->IsPlayer() || ((CPlayerPed *)pPed)->DoesPlayerWantNewWeapon(WEAPONTYPE_GOLFCLUB, true))
                CStreaming::RequestModel(MODEL_GOLFCLUB, STRFLAG_DONTDELETE);
            break;
        case MODEL_HOTDOG:
            CStats::IncrementStat(CALORIES, 40.0f);
            break;
        }
    }

    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ApplyMoveForce(-0.02f * pPed->m_fMass * GetMatrix().GetUp());
    else
        ApplyTurnForce(0.0f, 0.0f, -0.02f * pPed->m_fMass,
                       pPed->GetMatrix().GetTranslate().x - GetMatrix().GetTranslate().x,
                       pPed->GetMatrix().GetTranslate().y - GetMatrix().GetTranslate().y, 0.0f);
}

void CVehicle::RemoveDriver(bool bDontTurnOffEngine)
{
    // Fix from SilentPatch (MIT, by Silent): a wrecked vehicle stays wrecked when its driver leaves. PC sets it
    // abandoned whatever its status, so a driver getting out of a car that's blowing up (or dragged out of a wreck)
    // brought it back from STATUS_WRECKED with no health, and it blew up a second time. The callers that set
    // STATUS_ABANDONED again after this, and CTaskComplexCarSlowBeDraggedOut's status change, are fixed with it
    if (GetStatus() != STATUS_WRECKED)
        SetStatus(STATUS_ABANDONED);
    if (!bDontTurnOffEngine)
    {
        if (pDriver == NULL || !pDriver->IsPlayer())
            m_nVehicleFlags.bEngineOn = false;
    }

    if (pDriver == FindPlayerPed())
    {
        switch (GetModelIndex())
        {
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            if (CStreaming::HasModelLoaded(MODEL_CHROMEGUN))
            {
                if (m_nVehicleFlags.bFreebies)
                {
                    if (((CPlayerPed *)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_SHOTGUN, true))
                        pDriver->GiveWeapon(WEAPONTYPE_SHOTGUN, 5, true);
                    else
                        pDriver->GrantAmmo(WEAPONTYPE_SHOTGUN, 5);
                    m_nVehicleFlags.bFreebies = false;
                }
                CStreaming::SetModelIsDeletable(MODEL_CHROMEGUN);
            }
            break;
        case MODEL_CADDY:
            if (CStreaming::HasModelLoaded(MODEL_GOLFCLUB))
            {
                if (((CPlayerPed *)pDriver)->DoesPlayerWantNewWeapon(WEAPONTYPE_GOLFCLUB, true))
                    pDriver->GiveWeapon(WEAPONTYPE_GOLFCLUB, 1, true);
                CStreaming::SetModelIsDeletable(MODEL_GOLFCLUB);
            }
            break;
        }
    }

    TIDYREF(pDriver, (CEntity **)&pDriver);
    pDriver = NULL;
}

CPed *CVehicle::SetUpDriver(Int32 CarRating, bool bMustBeMale, bool bCriminal)
{
    if (pDriver)
        return pDriver;
    if (VehicleCreatedBy == RANDOM_VEHICLE)
    {
        CPopulation::AddPedInCar(this, true, CarRating, 0, bMustBeMale, bCriminal);
        return pDriver;
    }
    return NULL;
}

CPed *CVehicle::SetupPassenger(int32 seat_num, Int32 CarRating, bool bMustBeMale, bool bCriminal)
{
    CPed *pNewPassenger = NULL;

    if (pPassengers[seat_num])
        return pPassengers[seat_num];

    bool bIsTaxi = false;
    if (GetModelIndex() == MODEL_TAXI || GetModelIndex() == MODEL_CABBIE)  // taxi, cabbie
        bIsTaxi = true;

    bool bIsLimo = false;
    if (GetModelIndex() == MODEL_STRETCH)
        bIsLimo = true;

    if ((bIsTaxi || bIsLimo) && seat_num == 0)
    {
        RemovePassenger(pPassengers[seat_num]);
    }
    else
    {
        pNewPassenger = CPopulation::AddPedInCar(this, false, CarRating, seat_num, bMustBeMale, bCriminal);

        const int iModelIndex = pNewPassenger->GetModelIndex();

        if (pNewPassenger->GetPedType() != PEDTYPE_MEDIC && pNewPassenger->GetPedType() != PEDTYPE_FIRE &&
            pNewPassenger->GetPedType() != PEDTYPE_COP &&
            !(pNewPassenger->GetPedType() >= PEDTYPE_GANG1 && pNewPassenger->GetPedType() <= PEDTYPE_GANG10) &&
            !(pNewPassenger->GetPedType() == PEDTYPE_CRIMINAL && CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10))
        {
            if (pDriver && pDriver->GetModelIndex() == iModelIndex)
            {
                RemovePassenger(pNewPassenger);
                CPopulation::RemovePed(pNewPassenger);
                pNewPassenger = NULL;
            }
            else
            {
                int k;
                for (k = 0; k < seat_num; k++)
                {
                    CPed *pk = pPassengers[k];
                    if (pk && pNewPassenger && pk != pNewPassenger && pk->GetModelIndex() == iModelIndex)
                    {
                        RemovePassenger(pNewPassenger);
                        CPopulation::RemovePed(pNewPassenger);
                        pNewPassenger = NULL;
                    }
                }
            }
        }
    }

    return pNewPassenger;
}

bool CVehicle::IsPassenger(const CPed *pPed) const
{
    int i;

    if (pPed == NULL)
        return false;

    for (i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] == pPed)
            return true;
    }
    return false;
}

bool CVehicle::IsPassenger(int iModelIndex) const
{
    int i;

    for (i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->GetModelIndex() == iModelIndex)
            return true;
    }
    return false;
}

bool CVehicle::IsDriver(const CPed *pPed) const
{
    if (pPed == NULL)
        return false;
    return pPed == pDriver ? true : false;
}

bool CVehicle::IsDriver(int iModelIndex) const
{
    if (pDriver && pDriver->GetModelIndex() == iModelIndex)
        return true;
    return false;
}

void CVehicle::KillPedsInVehicle()
{
    if (pDriver)
    {
        if (!CGameLogic::IsCoopGameGoingOn())
            CDarkel::RegisterKillByPlayer(pDriver, WEAPONTYPE_EXPLOSION, false, 0);
        CEventVehicleDied event(this);
        pDriver->GetPedIntelligence()->AddEvent(event, false);
    }

    for (Int32 Pass = 0; Pass < m_nMaxPassengers; Pass++)
    {
        if (pPassengers[Pass])
        {
            if (!CGameLogic::IsCoopGameGoingOn())
                CDarkel::RegisterKillByPlayer(pPassengers[Pass], WEAPONTYPE_EXPLOSION, false, 0);
            CEventVehicleDied event(this);
            pPassengers[Pass]->GetPedIntelligence()->AddEvent(event, false);
        }
    }
}

void CVehicle::KillPedsGettingInVehicle()
{
    CPedPool &pool = CPools::GetPedPool();
    int i = pool.GetSize();

    while (i--)
    {
        CPed *pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (!pPed->m_nPedFlags.bInVehicle && !pPed->GetUsesCollision())
            {
                CVehicle *pVehicle = NULL;
                // the driver's task has its own arm and cast: libGTASA's unit has an unreferenced
                // CTaskComplexEnterCarAsDriver * DIE, and its rows put the passenger arm's test one level deeper
                CTask *pTask =
                    pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
                if (pTask)
                {
                    CTaskComplexEnterCarAsDriver *pTaskEnterCar = (CTaskComplexEnterCarAsDriver *)pTask;
                    pVehicle = pTaskEnterCar->GetTargetVehicle();
                }
                else
                {
                    pTask = pPed->GetPedIntelligence()->FindTaskActiveByType(
                        CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pTask)
                    {
                        CTaskComplexEnterCarAsPassenger *pTaskEnterCar = (CTaskComplexEnterCarAsPassenger *)pTask;
                        pVehicle = pTaskEnterCar->GetTargetVehicle();
                    }
                }

                if (pVehicle == this)
                {
                    CPedDamageResponseCalculator damageResponseCalculator(pPed, 1000.0f, WEAPONTYPE_EXPLOSION,
                                                                          PED_SPHERE_CHEST, false);
                    CEventDamage event(pPed, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_EXPLOSION, PED_SPHERE_CHEST, 0,
                                       false, pPed->m_nPedFlags.bInVehicle);
                    if (event.AffectsPed(pPed))
                        damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                    else
                        event.m_pedDamageResponse.SetDamageCalculated();
                    pPed->GetPedIntelligence()->AddEvent(event, false);
                }
            }
        }
    }
}

bool CVehicle::UsesSiren() const
{
    switch (GetModelIndex())
    {
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_MRWHOOP:
        return true;
    case MODEL_RHINO:
        return false;
    }
    return IsLawEnforcementVehicle();
}

Bool8 CVehicle::IsUpsideDown() const
{
    CVector vCarUp;

    vCarUp = GetMatrix().GetUp();
    if (vCarUp.z <= -0.9f)
        return true;
    return false;
}

Bool8 CVehicle::IsOnItsSide() const
{
    CVector vCarUp;
    CVector vCarRight;

    // through m_pMat: the original has no copy of CMatrix's const GetRight, which GetMatrix() would call here (#3901)
    vCarRight = m_pMat->GetRight();
    if (vCarRight.z >= 0.8f || vCarRight.z <= -0.8f)
        return true;
    return false;
}

Bool8 CVehicle::CanPedOpenLocks(const CPed *pEnteringPed) const
{
    // LOCKED_INITIALLY before LOCKED_PLAYER_INSIDE on PC, where Android has them the other way round
    if (m_eDoorLockState == CARLOCK_LOCKED || m_eDoorLockState == CARLOCK_LOCKED_INITIALLY ||
        m_eDoorLockState == CARLOCK_LOCKED_PLAYER_INSIDE || m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return false;
    if (pEnteringPed->IsPlayer() && m_eDoorLockState == CARLOCK_LOCKOUT_PLAYER_ONLY)
        return false;
    return true;
}

Bool8 CVehicle::CanDoorsBeDamaged() const
{
    if (m_eDoorLockState == CARLOCK_NONE || m_eDoorLockState == CARLOCK_UNLOCKED ||
        m_eDoorLockState == CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED)
        return true;
    return false;
}

bool CVehicle::CanPedEnterCar() const
{
    CVector vecCarUp = GetMatrix().GetUp();
    if (GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
    {
        if (vecCarUp.z <= 0.1f && vecCarUp.z >= -0.1f)
            return false;
    }
    if (m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
        return false;
    if (m_vecTurnSpeed.MagnitudeSqr() > 0.2f * 0.2f)
        return false;
    return true;
}

bool CVehicle::CanPedStepOutCar(bool bIgnoreSpeedCheck) const
{
    CVector vecCarUp = GetMatrix().GetUp();
    if (vecCarUp.z <= 0.1f && vecCarUp.z >= -0.1f)
    {
        if (CMaths::Abs(m_vecMoveSpeed.z) > 0.05f || m_vecMoveSpeed.Magnitude2D() > 0.01f ||
            m_vecTurnSpeed.MagnitudeSqr() > 0.02f * 0.02f)
            return false;
        return true;
    }
    if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return true;
    if (!bIgnoreSpeedCheck && (m_vecMoveSpeed.Magnitude2D() > 0.01f || CMaths::Abs(m_vecMoveSpeed.z) > 0.05f))
        return false;
    if (m_vecTurnSpeed.MagnitudeSqr() > 0.02f * 0.02f)
        return false;
    return true;
}

// the turn and move speed a plane, a heli or an upturned car keeps a time step while a ped waits to jump out (#4956):
// PC's 0.9 a 25 fps frame, its root
#define JUMP_OUT_SPEED_KEEP_PER_TIME_STEP 0.9486833f
// the time step whose gravity (times 10) the move speed is damped down to before it's slowed linearly (#4956): PC's
// 25 fps frame in time steps; PC took the frame's own
#define JUMP_OUT_DAMP_TIME_STEP 2.0f

// PC's has no damping on the bike's or the ordinary car's way out (Android slows them down by 0.9 before saying no)
bool CVehicle::CanPedJumpOutCar(CPed *pPed) const
{
    if (GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (pPassengers[0] && pPed != pPassengers[0])
            return false;

        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (!(fSpeedSqr < 0.07f))
            return true;
        return false;
    }
    else
    {
        float fSpeedSqr = m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI ||
            (GetBaseVehicleType() == VEHICLE_TYPE_CAR && GetMatrix().GetUp().z < 0.3f &&
             // PC: `m_LastCollisionTime > GetTimeInMilliseconds() - 1000`, which after the clock's wrap at 2^32 ms
             // held for a collision from before it until the clock came back round (#4427, wrapA): the time since is
             // now the unsigned difference (the stamp is only ever the clock's time)
             CTimer::GetTimeInMilliseconds() - m_LastCollisionTime < 1000))
        {
            if (fSpeedSqr < 0.1f)
            {
                if (!CanPedStepOutCar(false))
                {
                    // A fix of PC's own frame-rate dependence (#4956, the wiki's Fixes page). Each ped waiting to get
                    // out (the player holding the exit key, CTaskSimpleCarWaitToSlowDown) calls this once a frame, and
                    // PC took 0.9 off the turn and move speed a call, down to a speed of 10 frames' gravity: a taxiing
                    // Dodo at 10 m/s stopped in 1.69 m and 0.33 s at 25 fps, and 0.30 m and 0.01-0.09 s from 300 fps
                    // on. The damping is now 0.9 per 25 fps frame of time step and the threshold 10 of 25 fps's frames
                    // of gravity, so at 25 fps nothing changes
                    const float fDamp = CMaths::Pow(JUMP_OUT_SPEED_KEEP_PER_TIME_STEP, CTimer::GetTimeStep());
                    ((CVehicle *)this)->m_vecTurnSpeed *= fDamp;
                    float fTempVelMagSqr = m_vecMoveSpeed.MagnitudeSqr();
                    if (0.01f * fTempVelMagSqr > PHYSICAL_GRAVITY * PHYSICAL_GRAVITY * JUMP_OUT_DAMP_TIME_STEP *
                                                     JUMP_OUT_DAMP_TIME_STEP)
                    {
                        ((CVehicle *)this)->m_vecMoveSpeed *= fDamp;
                        return false;
                    }
                    float fTempVelMag = CMaths::Sqrt(fTempVelMagSqr);
                    ((CVehicle *)this)->m_vecMoveSpeed *=
                        CMaths::Max(0.0f, 1.0f - 0.016f * CTimer::GetTimeStep() / fTempVelMag);
                }
                return false;
            }
            return true;
        }

        if (!(fSpeedSqr < 0.1f || fSpeedSqr > 0.5f))
            return true;
    }
    return false;
}

void CVehicle::ProcessCarAlarm()
{
    if (CarAlarmState == 0 || CarAlarmState == CAR_ALARM_FITTED)
        return;

    if (CarAlarmState < CTimer::GetTimeElapsedInMilliseconds())
    {
        CarAlarmState = 0;
        m_cHorn = 0;
    }
    else
        CarAlarmState -= CTimer::GetTimeElapsedInMilliseconds();
}

bool CVehicle::IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius)
{
    CVector Delta;
    float RelCoor;

    Delta.x = CenterX - GetPosition().x;
    Delta.y = CenterY - GetPosition().y;
    Delta.z = CenterZ - GetPosition().z;

    CColModel &colModel = GetColModel();

    RelCoor = DotProduct(Delta, GetMatrix().GetRight());
    if (RelCoor < colModel.GetBoundBoxMin().x - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.x + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetForward());
    if (RelCoor < colModel.GetBoundBoxMin().y - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.y + Radius)
        return false;

    RelCoor = DotProduct(Delta, GetMatrix().GetUp());
    if (RelCoor < colModel.GetBoundBoxMin().z - Radius)
        return false;
    if (RelCoor > colModel.GetBoundBox().m_vecMax.z + Radius)
        return false;

    return true;
}

void DestroyVehicleAndDriverAndPassengers(CVehicle *pVehicle)
{
    Int32 Passenger;

    if (pVehicle->pDriver)
    {
        if (!CGameLogic::IsCoopGameGoingOn())
            CDarkel::RegisterKillByPlayer(pVehicle->pDriver, WEAPONTYPE_UNIDENTIFIED, false, 0);
        pVehicle->pDriver->FlagToDestroyWhenNextProcessed();
    }

    for (Passenger = 0; Passenger < pVehicle->m_nMaxPassengers; Passenger++)
    {
        if (pVehicle->pPassengers[Passenger])
        {
            if (!CGameLogic::IsCoopGameGoingOn())
                CDarkel::RegisterKillByPlayer(pVehicle->pPassengers[Passenger], WEAPONTYPE_UNIDENTIFIED, false, 0);
            pVehicle->pPassengers[Passenger]->FlagToDestroyWhenNextProcessed();
        }
    }

    CWorld::Remove(pVehicle);
    delete pVehicle;
}

bool IsVehiclePointerValid(CVehicle *pVeh)
{
    if (!IsVehiclePointerValid_NotInWorld(pVeh))
        return false;
    return pVeh->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE || pVeh->m_listEntryInfo.GetHeadPtr() != NULL;
}

bool IsVehiclePointerValid_NotInWorld(CVehicle *pVeh)
{
    return CPools::GetVehiclePool().IsValidPtr(pVeh);
}

bool CVehicle::IsVehicleNormal() const
{
    CVehicleModelInfo *pModelInfo;
    bool bResult = false;

    if (pDriver && m_nNumPassengers == 0 && GetStatus() != STATUS_WRECKED)
    {
        pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        if (pModelInfo->GetVehicleList() != -1)
            bResult = true;
    }
    return bResult;
}

void CVehicle::ChangeLawEnforcerState(Bool8 NewState)
{
    if (NewState)
    {
        if (!m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = true;
            CCarCtrl::NumLawEnforcerCars++;
        }
    }
    else
    {
        if (m_nVehicleFlags.bIsLawEnforcer)
        {
            m_nVehicleFlags.bIsLawEnforcer = false;
            CCarCtrl::NumLawEnforcerCars--;
        }
    }
}

Bool8 CVehicle::IsLawEnforcementVehicle() const
{
    switch (GetModelIndex())
    {
    case MODEL_ENFORCER:
    case MODEL_PREDATOR:
    case MODEL_RHINO:
    case MODEL_BARRACKS:
    case MODEL_FBIRANCH:
    case MODEL_COPBIKE:
    case MODEL_FBITRUCK:
    case MODEL_COPCARLA:
    case MODEL_COPCARSF:
    case MODEL_COPCARVG:
    case MODEL_COPCARRU:
    case MODEL_SWATVAN:
        return true;
    default:
        return false;
    }
}

bool CVehicle::ShufflePassengersToMakeSpace()
{
    return true;
}

void CVehicle::ExtinguishCarFire()
{
    if (GetStatus() != STATUS_WRECKED)
        m_nHealth = MAX(m_nHealth, VEHICLE_HEALTH_EXTINGUISHED);

    if (m_pFire)
    {
        m_pFire->m_bCreatedByScript = false;
        m_pFire->Extinguish();
        m_pFire = NULL;
    }

    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (((CAutomobile *)this)->Damage.GetEngineStatus() >= DT_ENGINE_ON_FIRE)
            ((CAutomobile *)this)->Damage.SetEngineStatus(DT_ENGINE_FIRE_OUT);
        ((CAutomobile *)this)->m_BlowUpTimer = 0.0f;
    }
}

void CVehicle::ActivateBomb()
{
    if (BombOnBoard == CARBOMB_TIMED)
    {
        BombOnBoard = CARBOMB_TIMED_ACTIVE;
        DelayedExplosion = CARBOMB_TIMED_FUSE;
        pDelayedExplosionInflictor = FindPlayerPed();
        CGarages::TriggerMessage("GA_12", -1, 3000, -1);
    }
    else if (BombOnBoard == CARBOMB_ONIGNITION)
    {
        BombOnBoard = CARBOMB_ONIGNITION_ACTIVE;
        CGarages::TriggerMessage("GA_12", -1, 3000, -1);
    }
}

void CVehicle::ActivateBombWhenEntered()
{
    if (pDriver)
    {
        if (!m_nVehicleFlags.bDriverLastFrame && BombOnBoard == CARBOMB_ONIGNITION_ACTIVE)
        {
            DelayedExplosion = CARBOMB_ONIGNITION_FUSE;
            pDelayedExplosionInflictor = pBombOwner;
            if (pDelayedExplosionInflictor)
                REGREF(pDelayedExplosionInflictor, &pDelayedExplosionInflictor);
        }
        m_nVehicleFlags.bDriverLastFrame = true;
    }
    else
        m_nVehicleFlags.bDriverLastFrame = false;
}

bool8 CVehicle::CarHasRoof() const
{
    if (pHandling->mFlags & MF_CONVERTIBLE)
    {
        return m_comp1 == 0 || m_comp2 == 0;
    }
    return true;
}

float CVehicle::HeightAboveCeiling(float Height, eFlightModel nType)
{
    if (nType == FLIGHTMODEL_RCPLANE || nType == FLIGHTMODEL_RCHELI)
    {
        if (Height < 500.0f)
            return -1.0f;
        else if (Height < 950.0f)
            return Height - 500.0f;
        else if (Height < 1500.0f)
            return -1.0f;
        else
            return Height - 1000.0f + 500.0f;
    }
    else
    {
        if (Height < 800.0f)
            return -1.0f;
        return Height - 800.0f;
    }
}

// PC's differs from Android's in many statements, read off the asm (ch11, free3, asm20, mA, f6d and earlier notes in
// git history): the Dodo's fRudderForceMag is DotProduct(vecRudderArm, vecAirSpeed) on the copy just made, and its lift
// is kept in fRudderForceMag; the plane tests the throttle once (`bInAir || fThrottleControl > 0.0f`), its reverse
// thrust and fall-off are PC's, and the Harrier's thrust and lift read the matrix again through the float-first
// operator* (40fe90); the side slip angles are `-1.0f * DotProduct(...)`; the autogyro's reverse thrust, rotor speed and
// clamp, the helicopter's hover force (the vector first, 40fec0) and its yaw (GetCarGunLeftRight() twice) are PC's; the
// wind tilt arms store `fForceOffset = -MIN(...)` (libGTASA's 4001/4002); the damping denominators are left-associated
// (libGTASA's columns); and each turn force in the tail is `axis * -1.0f * damp * m_fTurnMass`. The three dot products'
// x87 orders and the Dodo region's scheduling are matched with invented parts: a bracket (accepted as readable,
// 2026-11-24) and a dead statement, FAKEMATCH (#2881) below (the stall section's `add esp, 4` comes with the dead
// statement's fifth product, jnt 2026-11-19).
void CVehicle::FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl,
                             float fThrottleControl)
{
    CVehicleModelInfo *pModelInfo;

    if (pFlyingHandling == NULL || CTimer::GetTimeStep() <= 0.0f)
        return;

    CPad *pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

    CVector vecAirSpeed(0.0f, 0.0f, 0.0f);
    if (VehicleCreatedBy != MISSION_VEHICLE)
        vecAirSpeed -= pFlyingHandling->fWindMult * CWeather::WindDir;

    vecAirSpeed += m_vecMoveSpeed;

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);

    switch (nType)
    {
    case FLIGHTMODEL_DODO:
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2881).
        // the bracket round `-1.0f * DotProduct(...)` is invented (libGTASA's 3617 has the '*' at 32
        // and the '/' at 80, no room for one); its #615 node and two temporaries stand in for the ones the product
        // below no longer has, keeping this scheduler region's 82-node cap and the later tv numbers where they were
        float fAngleOfAttack = (-1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight())) / vecAirSpeed.Magnitude();

        CVector vecRudderArm = GetMatrix().GetForward();
        float fRudderForceMag = DotProduct(vecRudderArm, vecAirSpeed);
        // libGTASA's 3622 has the inner '*' at 49 and the outer one at 66, i.e. MagnitudeSqr() * f first and the second
        // f after it, where Android brackets `f * (MagnitudeSqr() * f)`; with no bracket there's no #615 node between
        // the two fmuls, so the second one issues ahead of `mov eax, [edi+8]` as in the original
        fRudderForceMag = vecAirSpeed.MagnitudeSqr() * fRudderForceMag * fRudderForceMag;
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *=
            (fAngleOfAttack * 0.003 + m_fSteerAngle * 0.001) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
        vecRudderArm *= -4.0f;
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= fAngleOfAttack * 0.2f * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
        ApplyMoveForce(vecRudderForce);
        ApplyTurnForce(vecRudderForce, 2.0f * GetMatrix().GetUp());

        fAngleOfAttack = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetUp()) / vecAirSpeed.Magnitude();

        float fTailPlane = 0.0f;
        if (pPad)
            fTailPlane = pPad->GetSteeringUpDown() * -(1.0f / PAD_STICK_RANGE);
        vecRudderForce = GetMatrix().GetUp();
        vecRudderForce *=
            (fAngleOfAttack * 0.002f + fTailPlane * 0.001f) * fRudderForceMag * m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        fRudderForceMag = (fAngleOfAttack * 3.5 + 0.5) * 0.05 * fRudderForceMag * m_fMass * CTimer::GetTimeStep();
        if ((GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE) &&
            fRudderForceMag > CTimer::GetTimeStep() * PHYSICAL_GRAVITY * m_fMass &&
            HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            // Capped at 90% of gravity: the original multiplies the double-converted time step by 0.9 * 0.008f folded
            // in double (0.0072000003) and the mass.
            fRudderForceMag = 0.9 * PHYSICAL_GRAVITY * CTimer::GetTimeStep() * m_fMass;
        vecRudderForce = fRudderForceMag * GetMatrix().GetUp();
        vecRudderArm = 2.0f * GetMatrix().GetUp() + vecCOM;
        ApplyMoveForce(vecRudderForce);
        ApplyTurnForce(vecRudderForce, vecRudderArm);

        float fPow = CMaths::Pow(0.9f, CTimer::GetTimeStep());
        m_vecTurnSpeed.y *= fPow;
        break;
    }
    case FLIGHTMODEL_RCPLANE:
    case FLIGHTMODEL_PLANE:
    case FLIGHTMODEL_PLANE_LOWPOWER:
    case FLIGHTMODEL_PLANE_GLIDER:
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). CAutomobile::ProcessControl
        // applies this frame's gravity before FlyingControl, so the wings and the tail work out their angles of attack
        // from a speed that has already sunk by a whole frame of gravity (0.67 m/s at 30 fps). At 25 and 30 fps that
        // gives a plane an angle of attack it doesn't have (4 degrees at 10 m/s), and lift; the shorter the frame, the
        // less of it there is, so at high frame rates a plane flies nose higher, slower and lower: an RC Baron at
        // ZERO1's throttle (-0.8) held 11.2 m/s level at 30 fps, 10.2 at 60 and 8.2 from 144 fps while sinking, and
        // ZERO1's Barons covered 99-102 m in their first 10 s at 240 fps where they covered 105-109 at 30. Here a frame
        // shorter than 30 fps's adds the rest of 30 fps's frame of gravity to the speed the forces are worked out from,
        // so every rate sees what 30 fps sees; frames of 30 fps's length or longer (PC's 25 and 30 fps) are unchanged
        CVector vecGravityNotSeen(0.0f, 0.0f, 0.0f);
        if (CTimer::GetTimeStep() < FLYING_AIRSPEED_GRAVITY_TIME_STEP)
            vecGravityNotSeen.z = -PHYSICAL_GRAVITY * (FLYING_AIRSPEED_GRAVITY_TIME_STEP - CTimer::GetTimeStep());
        vecAirSpeed += vecGravityNotSeen;
        if (fYawControl == FLYING_CONTROL_FROM_PAD)
        {
            fYawControl = 0.0f;
            if (pPad)
                fYawControl = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
        }
        if (fPitchControl == FLYING_CONTROL_FROM_PAD)
        {
            fPitchControl = 0.0f;
            if (pPad)
            {
                fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
                if (CMaths::Abs(pPad->GetCarGunUpDown()) > 1.0f)
                    fPitchControl = -pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
            }
        }

        float fJoyTheta = CMaths::ATan2(fPitchControl, fYawControl);
        float fMaxMag = 1.0f;
        if (fJoyTheta > -(PI / 4.0f) && fJoyTheta <= (PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta);
        else if (fJoyTheta > (PI / 4.0f) && fJoyTheta <= (3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - HALFPI);
        else if (fJoyTheta > (3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta - PI);
        else if (fJoyTheta <= -(3.0f * PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + PI);
        else if (fJoyTheta > -(3.0f * PI / 4.0f) && fJoyTheta < -(PI / 4.0f))
            fMaxMag = 1.0f / CMaths::Cos(fJoyTheta + HALFPI);
        fYawControl = fYawControl * fMaxMag;
        fPitchControl = -fPitchControl * fMaxMag;

        CVector vecRudderArm = GetMatrix().GetForward();
        CVector vecTailOffset = vecRudderArm * GetColModel().GetBoundBoxMin().y;
        float fForwardSpd = DotProduct(vecAirSpeed, vecRudderArm);
        float fForwardSpdSqr = fForwardSpd * fForwardSpd;

        if (nType == FLIGHTMODEL_RCPLANE)
            ApplyMoveForce(CVector(0.0f, 0.0f, 0.004f) * m_fMass * CTimer::GetTimeStep());

        if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
        {
            fThrottleControl = 0.0f;
            if (pPad)
                fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
        }

        bool bInAir = false;
        if (GetBaseVehicleType() != VEHICLE_TYPE_CAR ||
            (GetModelIndex() != MODEL_VORTEX && ((CAutomobile *)this)->m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f &&
             ((CAutomobile *)this)->m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f &&
             ((CAutomobile *)this)->m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f &&
             ((CAutomobile *)this)->m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f &&
             (GetModelIndex() != MODEL_SKIMMER || !m_nPhysicalFlags.bIsInWater || fForwardSpd > 0.2f)))
            bInAir = true;

        if (bInAir || fThrottleControl > 0.0f)
        {
            if (GetModelIndex() == MODEL_VORTEX)
                fThrottleControl = pFlyingHandling->fThrust * fThrottleControl;
            else
                fThrottleControl = pFlyingHandling->fThrust * 0.5f * (fThrottleControl + 1.0f);
            if (fForwardSpd > 0.0f && pFlyingHandling->fThrustFallOff < 1.0f)
            {
                if (pFlyingHandling->fThrustFallOff >= 0.0f)
                    fThrottleControl *= MAX(0.0f, 1.0f - (fForwardSpd - pFlyingHandling->fThrustFallOff) *
                                                             (fForwardSpd - pFlyingHandling->fThrustFallOff) * 0.65f);
                else
                    fThrottleControl *= MAX(0.0f, 1.0f - (fForwardSpd + pFlyingHandling->fThrustFallOff) *
                                                             (fForwardSpd + pFlyingHandling->fThrustFallOff) * 3.0f);
            }
        }
        else if (fThrottleControl < 0.0f && DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed) < 0.02f)
            fThrottleControl = pFlyingHandling->fThrust * MIN(0.0f, fThrottleControl - 7.76f * fForwardSpd);
        else
            fThrottleControl = 0.0f;
        if (nType == FLIGHTMODEL_PLANE_LOWPOWER)
            fThrottleControl *= 0.3f;
        else if (nType == FLIGHTMODEL_PLANE_GLIDER)
            fThrottleControl *= 0.1f;

        CVector vecThrust = GetMatrix().GetForward();
        if (GetModelIndex() == MODEL_HYDRA)
        {
            float fNozzleAngle =
                ((CAutomobile *)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
            vecThrust = CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() + CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp();
        }
        // Android's operand order: libGTASA's columns for this line (3771) are its text's, not the vector-first order
        ApplyMoveForce(fThrottleControl * (vecThrust * PHYSICAL_GRAVITY) * m_fMass * CTimer::GetTimeStep());

        float fSideSlipAngle = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight());
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
        ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

        vecRudderForce = GetMatrix().GetRight();
        fSideSlipAngle = -1.0f * DotProduct(GetSpeed(vecTailOffset) + vecGravityNotSeen, GetMatrix().GetRight());
        if (GetModelIndex() == MODEL_VORTEX)
        {
            float fTempFwdSpd = MAX(fForwardSpd, fThrottleControl);
            if (fForwardSpd <= 0.0f)
                fTempFwdSpd = MIN(fForwardSpd, fThrottleControl);
            vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fTempFwdSpd +
                               pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                              m_fTurnMass * CTimer::GetTimeStep();
        }
        else
            vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl * fForwardSpd +
                               pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                              m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

        vecRudderForce = GetMatrix().GetRight();
        // two statements SimplifyCFG sinks into one: the products have no line rows in either DWARF (their merged
        // locations are empty) and the ApplyTurnForce call is five lines after the test
        if (fRollControl == FLYING_CONTROL_FROM_PAD)
            vecRudderForce *=
                fYawControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
        else
            vecRudderForce *=
                fRollControl * pFlyingHandling->fRollMult * fForwardSpd * m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, GetMatrix().GetUp() + vecCOM);

        vecRudderForce = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        float fRollOffset = 1.0f;
        if (GetMatrix().GetUp().z > 0.0f)
        {
            if (GetMatrix().GetRight().z > 0.0f)
                fRollOffset = -1.0f;
        }
        else
        {
            vecRudderForce *= -1.0f;
            if (GetMatrix().GetRight().z > 0.0f)
                fRollOffset = -1.0f;
        }
        fRollOffset *= 1.0f - DotProduct(GetMatrix().GetRight(), vecRudderForce);
        fRollOffset *= 1.0f - CMaths::Abs(GetMatrix().GetForward().z);
        ApplyTurnForce(pFlyingHandling->fRollStabilise * fRollOffset * m_fTurnMass * 0.5f * CTimer::GetTimeStep() *
                           GetMatrix().GetRight(),
                       GetMatrix().GetUp() + vecCOM);

        vecRudderForce = GetMatrix().GetUp();
        // Android's one statement: libGTASA's columns for 3839 are its text's (a separate `*= -1.0f`, same code)
        float fAngleOfAttack = -1.0f * DotProduct(GetSpeed(vecTailOffset) + vecGravityNotSeen, GetMatrix().GetUp());
        // A unary minus on the pitch term: the line table has fPitchMult's load (col 40) and its multiplies before the
        // operator (col 77, folded into the vsub) and fPitchStabilise (col 96) after it, and the original computes
        // stabilise minus pitch.
        vecRudderForce *= (pFlyingHandling->fPitchMult * fPitchControl * fForwardSpd +
                           pFlyingHandling->fPitchStabilise * fAngleOfAttack * CMaths::Abs(fAngleOfAttack)) *
                          m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, vecTailOffset + vecCOM);

        // PC's angle has the other sign (times -1 after the arcsine), so the stall test and the lift's term turn round
        fAngleOfAttack = DotProduct(vecAirSpeed, GetMatrix().GetUp()) / CMaths::Max(0.01f, vecAirSpeed.Magnitude());
        // libGTASA's 3847 is one expression with no bracket round the Min call
        fAngleOfAttack = CMaths::ASin(CMaths::Max(-1.0f, CMaths::Min(1.0f, fAngleOfAttack)));
        fAngleOfAttack *= -1.0f;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE && fAngleOfAttack > PLANE_STALL_ANGLE)
            ((CPlane *)this)->m_nStallCounter += CTimer::GetTimeElapsedInMilliseconds();

        float fFormLift = pFlyingHandling->fFormLiftMult;
        if (nType == FLIGHTMODEL_RCPLANE)
        {
            // PC's static is 0.5 (8d3670), scaled by the 0.008 of gravity where Android's is 0.004
            static float LIMIT_RC_PLANE_FORM_LIFT = 0.5f;
            // Android's text (no local: libGTASA's DWARF has only the static, at 3856), with PC's scaling at both uses;
            // it matches with the dead statement at the end at nine products (pad4, 2026-11-19)
            if (fFormLift * fForwardSpdSqr > LIMIT_RC_PLANE_FORM_LIFT * PHYSICAL_GRAVITY)
                fFormLift = LIMIT_RC_PLANE_FORM_LIFT * PHYSICAL_GRAVITY / fForwardSpdSqr;
        }
        else if (GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane *)this)->m_fLGearAngle < 1.0f)
            fFormLift *= pFlyingHandling->fGearDownLiftMult;

        float fWingForce = (fFormLift + fAngleOfAttack * pFlyingHandling->fAttackLiftMult) * fForwardSpdSqr * m_fMass *
                           CTimer::GetTimeStep();
        if (fWingForce > CTimer::GetTimeStep() * PHYSICAL_GRAVITY * m_fMass &&
            HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            fWingForce = MAX(0.0f, HeightAboveCeiling(GetPosition().z, nType) / -50.0f + 1.0f) * PHYSICAL_GRAVITY *
                         CTimer::GetTimeStep() * m_fMass;
        vecRudderForce = fWingForce * GetMatrix().GetUp();
        ApplyMoveForce(vecRudderForce);
        break;
    }
    case FLIGHTMODEL_RCHELI:
    case FLIGHTMODEL_HELI:
    case FLIGHTMODEL_AUTOGYRO:
    {
        float fMoveResistance = CMaths::Pow(pFlyingHandling->fMoveRes, CTimer::GetTimeStep());
        m_vecMoveSpeed.x *= fMoveResistance;
        m_vecMoveSpeed.y *= fMoveResistance;
        m_vecMoveSpeed.z *= fMoveResistance;

        float fSpeedThroRotor, fThrottleMult;
        if (nType == FLIGHTMODEL_AUTOGYRO)
        {
            fSpeedThroRotor = DotProduct(vecAirSpeed, GetMatrix().GetForward());
            if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
            {
                fThrottleControl = 0.0f;
                if (pPad)
                    fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
            }
            if (fSpeedThroRotor > 0.0f || fThrottleControl > 0.0f)
                fThrottleMult =
                    pFlyingHandling->fThrust * (fThrottleControl - pFlyingHandling->fThrustFallOff * fSpeedThroRotor);
            else
                fThrottleMult =
                    pFlyingHandling->fThrust *
                    MIN(0.0f, fThrottleControl - fSpeedThroRotor * pFlyingHandling->fThrustFallOff * 8.0f);
            ApplyMoveForce(GetMatrix().GetForward() * fThrottleMult * m_fMass * CTimer::GetTimeStep());

            CVector vecRotorUp = GetMatrix().GetUp() - AUTOGYRO_ROTORTILT_ANGLE * GetMatrix().GetForward();
            vecRotorUp.Normalise();
            fSpeedThroRotor = DotProduct(vecAirSpeed, vecRotorUp);
            float fRotorRotationSpeed = 0.22f;
            if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            {
                CAutomobile *pThisCar = (CAutomobile *)this;
                // macros: the DWARF has no inlined CMaths::Min/Max on this line
                fSpeedThroRotor = MIN(0.0f, MAX(-AUTOGYRO_ROTORSPIN_MULTLIMIT, fSpeedThroRotor));
                // the arm64 line table's columns: the GOT load at 46, the product at 69 (no spaces)
                pThisCar->m_aWheelAngularVelocity[1] -=
                    AUTOGYRO_ROTORSPIN_MULT * fSpeedThroRotor * CTimer::GetTimeStep();
                pThisCar->m_aWheelAngularVelocity[1] *= CMaths::Pow(AUTOGYRO_ROTORSPIN_DAMP, CTimer::GetTimeStep());
                if (pThisCar->m_aWheelAngularVelocity[1] > 0.4f)
                    pThisCar->m_aWheelAngularVelocity[1] = 0.4f;
                else if (pThisCar->m_aWheelAngularVelocity[1] < 0.08f)
                    pThisCar->m_aWheelAngularVelocity[1] = 0.08f;
                fRotorRotationSpeed = pThisCar->m_aWheelAngularVelocity[1];
            }
            fRotorRotationSpeed *= AUTOGYRO_ROTORLIFT_MULT;
            fRotorRotationSpeed -= AUTOGYRO_ROTORLIFT_FALLOFF * fSpeedThroRotor;
            ApplyMoveForce(vecRotorUp * PHYSICAL_GRAVITY * fRotorRotationSpeed * m_fMass * CTimer::GetTimeStep());
        }
        else
        {
            CVector vecLift = GetMatrix().GetUp();
            if (m_nVehicleFlags.bHeliMinimumTilt)
            {
                float fTempModLift = 4.0f;
                vecLift.x = CMaths::Sin(CMaths::ASin(vecLift.x) * fTempModLift);
                vecLift.y = CMaths::Sin(CMaths::ASin(vecLift.y) * fTempModLift);
                vecLift.z = CMaths::Cos(CMaths::ACos(vecLift.z) * fTempModLift);
            }
            else if (GetModelIndex() == MODEL_HYDRA)
            {
                float fNozzleAngle =
                    ((CAutomobile *)this)->m_nSuspensionHydraulics * HALFPI / CPlane::HARRIER_NOZZLE_ROTATE_LIMIT;
                // PC's reads the matrix's up again (`lea ecx, [edi+20h]`) where Android multiplies vecLift, through the
                // float-first operator* (40fe90) as libGTASA's two _ZmlfRK7CVector entries on 3950 have it
                vecLift = CMaths::Cos(fNozzleAngle) * GetMatrix().GetForward() +
                          CMaths::Sin(fNozzleAngle) * GetMatrix().GetUp();
            }

            fSpeedThroRotor = DotProduct(vecAirSpeed, vecLift);
            if (fSpeedThroRotor > 0.0f)
                fSpeedThroRotor *= 2.0f;

            if (fThrottleControl == FLYING_CONTROL_FROM_PAD)
            {
                fThrottleControl = 0.0f;
                if (pPad)
                {
                    fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;
                    if (CMaths::Abs(pPad->GetCarGunUpDown()) > 1.0f)
                        fThrottleControl = pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
                }
            }

            fThrottleMult = fThrottleControl * pFlyingHandling->fThrust + 0.45f;
            // one product, the mass and time step last (arm64 loads m_fMass after the subtraction); the columns (the
            // subtraction at 51, m_fMass at 93) suggest more text before it: unconfirmed
            ApplyMoveForce(CVector(0.0f, 0.0f, 1.0f) * (0.5f - m_vecMoveSpeed.z) * PHYSICAL_GRAVITY * m_fMass *
                           CTimer::GetTimeStep());
            fThrottleMult -= fSpeedThroRotor * pFlyingHandling->fThrustFallOff;
            if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
                fThrottleMult *= 10.0f / (HeightAboveCeiling(GetPosition().z, nType) + 10.0f);
            ApplyMoveForce(vecLift * PHYSICAL_GRAVITY * fThrottleMult * m_fMass * CTimer::GetTimeStep());
        }

        float fForceOffset = 0.0f;
        if (GetMatrix().GetUp().z > 0.0f)
        {
            CVector vecTempUp(0.0f, 0.0f, 1.0f);
            vecTempUp += pFlyingHandling->fWindMult * CWeather::WindDir;
            vecTempUp.Normalise();
            fForceOffset = -MIN(pFlyingHandling->fFormLiftMult,
                                MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetRight(), vecTempUp)));
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetRight() + vecCOM);
            fForceOffset = -MIN(pFlyingHandling->fFormLiftMult,
                                MAX(-pFlyingHandling->fFormLiftMult, DotProduct(GetMatrix().GetForward(), vecTempUp)));
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetForward() + vecCOM);
        }
        else
        {
            fForceOffset =
                GetMatrix().GetRight().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetRight() + vecCOM);
            fForceOffset =
                GetMatrix().GetForward().z < 0.0f ? pFlyingHandling->fFormLiftMult : -pFlyingHandling->fFormLiftMult;
            ApplyTurnForce(pFlyingHandling->fAttackLiftMult * fForceOffset * m_fTurnMass * CTimer::GetTimeStep() *
                               GetMatrix().GetUp(),
                           GetMatrix().GetForward() + vecCOM);
        }

        if (!CHeli::bHeliControlsCheat)
        {
            if (fPitchControl == FLYING_CONTROL_FROM_PAD)
            {
                fPitchControl = 0.0f;
                if (pPad)
                    fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
            }
            if (fRollControl == FLYING_CONTROL_FROM_PAD)
            {
                fRollControl = 0.0f;
                if (pPad)
                    fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
            }
            if (fYawControl == FLYING_CONTROL_FROM_PAD)
            {
                fYawControl = 0.0f;
                if (pPad)
                {
                    fYawControl = pPad->GetLookRight();
                    if (pPad->GetLookLeft())
                        fYawControl = -1.0f;
                    // the DWARF's fCarGun (4045; libGTASA's rows 4045-4047 are Android's), but PC calls the getter
                    // again for the division where Android divides fCarGun
                    float fCarGun = pPad->GetCarGunLeftRight();
                    if (CMaths::Abs(fCarGun) > 1.0f)
                        fYawControl = pPad->GetCarGunLeftRight() / PAD_STICK_RANGE;
                }
            }
        }
        else
        {
            if (fPitchControl == FLYING_CONTROL_FROM_PAD)
            {
                fPitchControl = 0.0f;
                if (pPad)
                    fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
            }
            if (fRollControl == FLYING_CONTROL_FROM_PAD)
            {
                fRollControl = 0.0f;
                if (pPad)
                    fRollControl = pPad->GetLookLeft();
            }
            if (fYawControl == FLYING_CONTROL_FROM_PAD)
            {
                fYawControl = 0.0f;
                if (pPad)
                {
                    if (pPad->GetLookRight())
                        fRollControl = -1.0f;
                    fYawControl = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
                }
            }
        }

        if (m_nVehicleFlags.bHeliMinimumTilt)
        {
            float fTempAngle =
                CMaths::Sin(CMaths::ASin(pFlyingHandling->fPitchMult / pFlyingHandling->fAttackLiftMult) * 0.25f);
            float fControlRatio = pFlyingHandling->fAttackLiftMult * fTempAngle / pFlyingHandling->fPitchMult;
            fPitchControl *= fControlRatio;
            fRollControl *= fControlRatio;
        }

        ApplyTurnForce(fPitchControl * GetMatrix().GetUp() * pFlyingHandling->fPitchMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetForward() + vecCOM);
        ApplyTurnForce(fRollControl * GetMatrix().GetUp() * pFlyingHandling->fRollMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetRight() + vecCOM);

        float fSideSlipAngle = -1.0f * DotProduct(vecAirSpeed, GetMatrix().GetRight());
        CVector vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= pFlyingHandling->fSideSlipMult * fSideSlipAngle * CMaths::Abs(fSideSlipAngle);
        ApplyMoveForce(vecRudderForce * m_fMass * CTimer::GetTimeStep());

        vecRudderForce = GetMatrix().GetRight();
        vecRudderForce *= (pFlyingHandling->fYawMult * fYawControl +
                           pFlyingHandling->fYawStabilise * fSideSlipAngle * CMaths::Abs(fSideSlipAngle)) *
                          m_fTurnMass * CTimer::GetTimeStep();
        ApplyTurnForce(vecRudderForce, -GetMatrix().GetForward() + vecCOM);
        ApplyTurnForce(fYawControl * GetMatrix().GetForward() * pFlyingHandling->fYawMult * m_fTurnMass *
                           CTimer::GetTimeStep(),
                       GetMatrix().GetRight() + vecCOM);
        break;
    }
    }

    CVector vecSpeedDampForce(0.0f, 0.0f, 0.0f);
    CVector vecResistance;
    vecResistance.x = CMaths::Pow(pFlyingHandling->vecTurnRes.x, CTimer::GetTimeStep());
    vecResistance.y = CMaths::Pow(pFlyingHandling->vecTurnRes.y, CTimer::GetTimeStep());
    vecResistance.z = CMaths::Pow(pFlyingHandling->vecTurnRes.z, CTimer::GetTimeStep());

    CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

    float fSpeedDampingScale = 1.0f;
    if (nType == FLIGHTMODEL_PLANE || nType == FLIGHTMODEL_PLANE_LOWPOWER || nType == FLIGHTMODEL_PLANE_GLIDER)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 2.0f;
    else if (nType == FLIGHTMODEL_RCPLANE)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() * 6.0f;
    else if (nType == FLIGHTMODEL_HELI || nType == FLIGHTMODEL_AUTOGYRO)
        fSpeedDampingScale = m_vecMoveSpeed.Magnitude() + 1.0f;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). With a speed resistance (every
    // plane's and heli's handling has one), PC damps the turn speed by the bracket below raised to the time step, but
    // the turn resistance inside it is vecResistance, already raised to the time step: the turn resistance is raised to
    // the time step's square a frame, so the shorter the frame, the less it damps (a turn resistance of 0.998 is 0.992
    // a 25 fps frame, 0.82 a second, and 0.965 a second at 140 fps). A Dodo flying level climbed with its nose 10.4
    // degrees up 9 s later at 25 fps, 12.7 at 60, 14.0 at 140 and 14.7 at 300, and a Skimmer pulled out of a dive 6.6
    // degrees nose up at 140 fps where it was still 2.3 down at 25. Here the resistance in the bracket is raised to 25
    // fps's time step, PC's at 25 fps, so at 25 fps nothing changes
    CVector vecSpeedResistance;
    vecSpeedResistance.x = CMaths::Pow(pFlyingHandling->vecTurnRes.x, FLYING_SPEED_RES_TIME_STEP);
    vecSpeedResistance.y = CMaths::Pow(pFlyingHandling->vecTurnRes.y, FLYING_SPEED_RES_TIME_STEP);
    vecSpeedResistance.z = CMaths::Pow(pFlyingHandling->vecTurnRes.z, FLYING_SPEED_RES_TIME_STEP);
    if (pFlyingHandling->vecSpeedRes.x > 0.0f)
        vecSpeedDampForce.x =
            m_vecTurnSpeedTemp.x *
                CMaths::Pow(vecSpeedResistance.x /
                                (1.0f + pFlyingHandling->vecSpeedRes.x * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.x;
    else
        m_vecTurnSpeedTemp.x *= CMaths::Pow(vecResistance.x, fSpeedDampingScale);
    if (pFlyingHandling->vecSpeedRes.y > 0.0f)
        vecSpeedDampForce.y =
            m_vecTurnSpeedTemp.y *
                CMaths::Pow(vecSpeedResistance.y /
                                (1.0f + pFlyingHandling->vecSpeedRes.y * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.y;
    else
        m_vecTurnSpeedTemp.y *= CMaths::Pow(vecResistance.y, fSpeedDampingScale);
    if (pFlyingHandling->vecSpeedRes.z > 0.0f)
        vecSpeedDampForce.z =
            m_vecTurnSpeedTemp.z *
                CMaths::Pow(vecSpeedResistance.z /
                                (1.0f + pFlyingHandling->vecSpeedRes.z * m_vecTurnSpeedTemp.z * m_vecTurnSpeedTemp.z),
                            CTimer::GetTimeStep()) -
            m_vecTurnSpeedTemp.z;
    else
        m_vecTurnSpeedTemp.z *= CMaths::Pow(vecResistance.z, fSpeedDampingScale);

    m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeedTemp);
    // One compound assignment, as libGTASA has it: its DWARF inlines CVector::operator*=(float) at line 4162, whose three
    // multiplies are the only code there, and 4160/4161 have no rows (Android's text writes the three members out)
    vecSpeedDampForce *= fSpeedDampingScale;

    CVector TurnForce, TurnOffset;
    if (vecSpeedDampForce.x != 0.0f)
    {
        TurnForce = GetMatrix().GetForward() * -1.0f * vecSpeedDampForce.x * m_fTurnMass;
        TurnOffset = GetMatrix().GetUp() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.y != 0.0f)
    {
        TurnForce = GetMatrix().GetUp() * -1.0f * vecSpeedDampForce.y * m_fTurnMass;
        TurnOffset = GetMatrix().GetRight() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }
    if (vecSpeedDampForce.z != 0.0f)
    {
        TurnForce = GetMatrix().GetRight() * -1.0f * vecSpeedDampForce.z * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + vecCOM;
        ApplyTurnForce(TurnForce, TurnOffset);
    }

    float fLimitSpeedVals = 0.0f;
    if ((fLimitSpeedVals = m_vecMoveSpeed.MagnitudeSqr()) > 2.25f)
        m_vecMoveSpeed = 1.5f * m_vecMoveSpeed / CMaths::Sqrt(fLimitSpeedVals);
    if ((fLimitSpeedVals = m_vecTurnSpeed.MagnitudeSqr()) > 0.04f)
        m_vecTurnSpeed = 0.2f * m_vecTurnSpeed / CMaths::Sqrt(fLimitSpeedVals);

    // FAKEMATCH (#2881): an invented dead statement (bDebug and its m_vecMoveSpeed.x products), folded away
    // with no code. It stands in for the early temporaries the original had and this text lacks (one more pool of 32
    // ahead of the late split): with it vecAirSpeed's, both vecRudderArms' and vecRotorUp's y and z are numbered 33
    // higher, which puts the Dodo's and the plane's dot products in the original's y, x, z order (and the Dodo copy's
    // stores with them) and the autogyro's in x, z, y. (dead, 2026-11-18) Still needed: without it 24 bytes at
    // +163, also with Android's column-backed forms above (thrust order, -1.0f * DotProduct, fCarGun) and with
    // Android's else-arm zeroes (which change the code). (pads3, 2026-11-19) Four products were the fewest with the
    // Min call's invented bracket (none and one to three differ). (jnt, 2026-11-19) With the Min call unbracketed, as
    // libGTASA's 3847 has it, five are the fewest (5 to 8 match; none and one to four differ), and the bracket goes.
    // (pad4, 2026-11-19) With the RC plane's fLimit local gone (Android's two-use form), nine are the fewest (9 to 16
    // match; none and one to eight are 6 bytes at +1427 or 24 at +163). (mem, 2026-11-26) With the damping scale
    // applied by operator*= as libGTASA's line 4162 has it, eight are the fewest (8 to 12 match; one is 24 bytes at +163,
    // three to seven 6 bytes at +1427, the autogyro's DotProduct(vecAirSpeed, vecRotorUp) order; 16 and more 18
    // at +163)
    bool bDebug = false;
    if (bDebug)
        fLimitSpeedVals = m_vecMoveSpeed.x * 0.0f + m_vecMoveSpeed.x * 1.0f + m_vecMoveSpeed.x * 2.0f +
                          m_vecMoveSpeed.x * 3.0f + m_vecMoveSpeed.x * 4.0f + m_vecMoveSpeed.x * 5.0f +
                          m_vecMoveSpeed.x * 6.0f + m_vecMoveSpeed.x * 7.0f;
}

bool CVehicle::DoBladeCollision(CVector vecPos, CMatrix &mat, int16 nAxisDirn, float fRadius, float fImpactMult)
{
    CVector vecMin(-fRadius, -fRadius, -fRadius);
    CVector vecMax(fRadius, fRadius, fRadius);

    switch (nAxisDirn)
    {
    case 1:
    case -1:
        vecMin.x = -ROTOR_SEMI_THICKNESS;
        vecMax.x = ROTOR_SEMI_THICKNESS;
        break;
    case 2:
    case -2:
        vecMin.y = -ROTOR_SEMI_THICKNESS;
        vecMax.y = ROTOR_SEMI_THICKNESS;
        break;
    case 3:
    case -3:
        vecMin.z = -ROTOR_SEMI_THICKNESS;
        vecMax.z = ROTOR_SEMI_THICKNESS;
        break;
    }

    vecMin += vecPos;
    vecMax += vecPos;

    TestBladeCol.GetBoundBox().Set(vecMin, vecMax);
    TestBladeCol.GetBoundSphere().Set(fRadius, vecPos);
    TestBladeCol.m_pColData = &TestBladeColData;

    TestBladeColSphere.Set(fRadius, vecPos, 0, 0, COL_LIGHTING_FULL);
    TestBladeColData.m_pSphereArray = &TestBladeColSphere;
    TestBladeColData.m_nNoOfSpheres = 1;

    CVector vecCenterPos = mat * vecPos;

    bool bHitSomething = false;
    int32 nLeft = MAX((Int32)CMaths::Floor((vecCenterPos.x - fRadius) / 50.0f + 60.0f), 0);
    int32 nBottom = MAX((Int32)CMaths::Floor((vecCenterPos.y - fRadius) / 50.0f + 60.0f), 0);
    int32 nRight = MIN((Int32)CMaths::Floor((vecCenterPos.x + fRadius) / 50.0f + 60.0f), NUM_SECTORS_X);
    int32 nTop = MIN((Int32)CMaths::Floor((vecCenterPos.y + fRadius) / 50.0f + 60.0f), NUM_SECTORS_Y);

    CWorld::AdvanceCurrentScanCode();

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            CSector &sector = CWorld::GetSector(x, y);
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);

            if (BladeColSectorList(sector.GetOverlapBuildingPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapVehiclePtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapPedPtrList(), TestBladeCol, mat, nAxisDirn, 0.0f))
                bHitSomething = true;

            if (BladeColSectorList(rsector.GetOverlapObjectPtrList(), TestBladeCol, mat, nAxisDirn, fImpactMult))
                bHitSomething = true;
        }
    }

    TestBladeColData.m_pSphereArray = NULL;
    TestBladeColData.m_nNoOfSpheres = 0;
    TestBladeCol.m_pColData = NULL;

    return bHitSomething;
}

// PC differs from Android in: bPlayCollisionSound is set as soon as a collision passes the offset test; the wheel's
// angular velocity is negated with *= -1.0f.
bool CVehicle::BladeColSectorList(CPtrList &list, CColModel &TestColModel, CMatrix &mat, int16 nAxis, float fImpactMult)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CColPoint TempColPoint;
    CColModel *pColModel;
    int32 nNoOfCollisions;
    CVector vecRotorTurnSpeed(0.0f, 0.0f, 0.0f);
    CVector vecHubPos, vecAxis;

    switch (nAxis)
    {
    case 1:
        vecRotorTurnSpeed.x = ROTOR_TURN_SPEED;
        vecAxis = mat.GetRight();
        break;
    case -1:
        vecRotorTurnSpeed.x = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetRight();
        break;
    case 2:
        vecRotorTurnSpeed.y = ROTOR_TURN_SPEED;
        vecAxis = mat.GetForward();
        break;
    case -2:
        vecRotorTurnSpeed.y = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetForward();
        break;
    case 3:
        vecRotorTurnSpeed.z = ROTOR_TURN_SPEED;
        vecAxis = mat.GetUp();
        break;
    case -3:
        vecRotorTurnSpeed.z = -ROTOR_TURN_SPEED;
        vecAxis = -mat.GetUp();
        break;
    }

    vecRotorTurnSpeed = Multiply3x3(mat, vecRotorTurnSpeed);
    vecHubPos = TestColModel.GetBoundOffset();
    vecHubPos = mat * vecHubPos;

    while (pNode)
    {
        CEntity *pEntity8 = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity8 != this && pEntity8->GetUsesCollision() && pEntity8->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity8->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity8->GetIsTypePed())
                pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pEntity8->m_nModelIndex))
                                ->AnimatePedColModelSkinned((RpClump *)pEntity8->m_pRwObject);
            else
                pColModel = &pEntity8->GetColModel();

            if (pEntity8->GetIsTypeObject() && ((CObject *)pEntity8)->ObjectCreatedBy == TEMP_OBJECT)
                pColModel = NULL;

            if (pColModel)
            {
                nNoOfCollisions = CCollision::ProcessColModels(mat, TestColModel, pEntity8->GetMatrix(), *pColModel,
                                                               CWorld::m_aTempColPts, NULL, NULL, false);

                if (nNoOfCollisions > 0 && pEntity8->GetIsTypePed())
                {
                    CPed *pPed = (CPed *)pEntity8;
                    CVector2D vec2DPedDist = GetPosition() - pPed->GetPosition();
                    vec2DPedDist.Normalise();
                    int32 dir = pPed->GetLocalDirection(vec2DPedDist);

                    if (pPed->m_pAttachToEntity == NULL)
                    {
                        pPed->SetIsStanding(false);
                        pPed->ApplyMoveForce(CVector(vec2DPedDist.x * -5.0f, vec2DPedDist.y * -5.0f, 5.0f));
                    }

                    CPedDamageResponseCalculator damageResponseCalculator(this, 1000.0f, WEAPONTYPE_RUNOVERBYCAR,
                                                                          PED_SPHERE_CHEST, false);
                    CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RUNOVERBYCAR, PED_SPHERE_CHEST,
                                       dir, false, false);
                    if (event.AffectsPed(pPed))
                        damageResponseCalculator.ComputeDamageResponse(pPed, event.m_pedDamageResponse, true);
                    else
                        event.m_pedDamageResponse.SetDamageCalculated();
                    pPed->GetPedIntelligence()->AddEvent(event, false);

                    if (CLocalisation::Blood())
                    {
                        uint8 magBlood = 16;
                        CVector vecBloodVel;
                        vecBloodVel.x = vec2DPedDist.x * 0.01f;
                        vecBloodVel.y = vec2DPedDist.y * 0.01f;
                        vecBloodVel.z = 0.01f;

                        CVector vecBloodPos = pPed->GetPosition();
                        vecBloodPos.x += vec2DPedDist.x * 0.35f;
                        vecBloodPos.y += vec2DPedDist.y * 0.35f;
                        vecBloodPos.z += 0.6f;

                        if (pPed->GetIsOnScreen())
                            g_fx.AddBlood(vecBloodPos, vecBloodVel, magBlood, pPed->m_lightingFromCollision);
                    }
                }
                else if (nNoOfCollisions > 0 && pEntity8->GetModelIndex() != MODEL_MISSILE)
                {
                    float fUnwantedVertOffset, fUnwantedHorizOffset;
                    float fImpulseMag = 0.0f;
                    float fOrigElasticity = m_fElasticity;
                    bool8 bPlayCollisionSound = false;

                    m_fElasticity = ROTOR_COL_ELASTICITY;

                    CVector vecRotorTipVel, vecRotorColPos;
                    for (int16 i = 0; i < nNoOfCollisions; i++)
                    {
                        vecRotorColPos = CWorld::m_aTempColPts[i].GetPosition();

                        fUnwantedVertOffset = DotProduct(vecRotorColPos - vecHubPos, vecAxis);
                        fUnwantedHorizOffset =
                            DotProduct(vecRotorColPos - vecHubPos, CWorld::m_aTempColPts[i].GetNormal());
                        if (CMaths::Abs(fUnwantedVertOffset) > 2.0f * ROTOR_SEMI_THICKNESS &&
                            CMaths::Abs(fUnwantedVertOffset) > CMaths::Abs(fUnwantedHorizOffset) * ROTOR_DISGUARD_MULT)
                            continue;

                        bPlayCollisionSound = true;
                        vecRotorColPos -= fUnwantedVertOffset * vecAxis;
                        vecRotorTipVel = vecRotorColPos - vecHubPos;
                        vecRotorTipVel = CrossProduct(vecRotorTurnSpeed, vecRotorTipVel);

                        CVector sparkDir = vecRotorTipVel + m_vecMoveSpeed;
                        float sparkSpeed = sparkDir.NormaliseAndMag() * 15.0f;
                        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
                        g_fx.AddSparks(vecRotorColPos, sparkDir, sparkSpeed, 16, vecMoveSpeed, true, 0.2f, 1.0f);

                        if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                        {
                            CAutomobile *pCar = (CAutomobile *)this;
                            if (pCar->m_aWheelAngularVelocity[1] > 0.15f)
                            {
                                ApplySoftCollision(pEntity8, CWorld::m_aTempColPts[i], fImpulseMag);
                                ApplyTurnForce(vecRotorTipVel * (m_fTurnMass * ROTOR_COL_TURNMULT),
                                               vecRotorColPos - vecHubPos);
                                pCar->m_aWheelAngularVelocity[1] = 0.15f;
                            }
                            else if (pCar->m_aWheelAngularVelocity[1] < 0.075f &&
                                     pCar->m_aWheelAngularVelocity[1] > 0.0f)
                            {
                                pCar->m_aWheelAngularVelocity[1] *= -1.0f;
                            }
                        }

                        SetDamagedPieceRecord(MAX(m_fMass * ROTOR_DEFAULT_DAMAGE / 3000.0f, fImpulseMag) * fImpactMult,
                                              pEntity8, CWorld::m_aTempColPts[i], 1.0f);
                    }

                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1691).
                    // the original inlines the operators of the player's sound position below,
                    // which cl only does with the test in a local (or compared `== true`). The DWARF has no such
                    // local: libGTASA's 4481 is `if((bPlayCollisionSound) && !pEntity8->GetIsTypePed())` (only the
                    // bracket gives its columns), and that test here calls the operators (283 bytes off)
                    bool8 bDoSound = bPlayCollisionSound && !pEntity8->GetIsTypePed();
                    if (bDoSound)
                    {
                        if (CTimer::GetTimeInMilliseconds() > ROTOR_LAST_COL_TIME ||
                            CTimer::GetTimeInMilliseconds() < ROTOR_LAST_COL_TIME - 2000)
                        {
                            if (GetStatus() == STATUS_PLAYER)
                            {
                                vecRotorColPos = vecRotorColPos - *TheCamera.GetGameCamPosition();
                                vecRotorColPos.Normalise();
                                vecRotorColPos = *TheCamera.GetGameCamPosition() +
                                                 vecRotorColPos * ROTOR_AUDIO_IMPACT_PLAYER_POS_OFFSET;
                                AudioEngine.ReportCollision(this, pEntity8, SURFACE_TYPE_CAR_PANEL, SURFACE_TYPE_CAR,
                                                            vecRotorColPos, NULL, ROTOR_AUDIO_IMPACT_MAG, 1.0f, false,
                                                            false);
                            }
                            else if (GetStatus() == STATUS_PLAYER_REMOTE)
                                AudioEngine.ReportCollision(this, pEntity8, SURFACE_TYPE_CAR_PANEL, SURFACE_TYPE_CAR,
                                                            vecRotorColPos, NULL, ROTOR_AUDIO_IMPACT_MAG_REMOTE, 1.0f,
                                                            false, false);

                            ROTOR_LAST_COL_TIME =
                                CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(ROTOR_AUDIO_IMPACT_TIME_MIN, ROTOR_AUDIO_IMPACT_TIME_MAX);
                        }
                    }

                    m_fElasticity = fOrigElasticity;
                }
            }
        }
    }

    return false;
}

RwObject *SetVehicleAtomicVisibilityCB(RwObject *pObject, void *data)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) & VEHICLE_ATOMIC_MASK)
    {
        if ((CVisibilityPlugins::GetAtomicId((RpAtomic *)pObject) & VEHICLE_ATOMIC_MASK) == (int32)(u_native)data)
            RpAtomicSetFlags(pObject, rpATOMICRENDER);
        else
            RpAtomicSetFlags(pObject, 0);
    }

    return pObject;
}

RwFrame *SetVehicleAtomicVisibilityCB(RwFrame *pFrame, void *data)
{
    RwFrameForAllObjects(pFrame, SetVehicleAtomicVisibilityCB, data);
    RwFrameForAllChildren(pFrame, SetVehicleAtomicVisibilityCB, data);
    return pFrame;
}

void CVehicle::SetComponentVisibility(RwFrame *pFrame, uint32 flag)
{
    if (pFrame == NULL)
        return;

    if (flag == VEHICLE_ATOMIC_DAMAGED)
        m_nVehicleFlags.bIsDamaged = true;

    RwFrameForAllObjects(pFrame, SetVehicleAtomicVisibilityCB, (void *)flag);
    RwFrameForAllChildren(pFrame, SetVehicleAtomicVisibilityCB, (void *)flag);
}

void CVehicle::SetComponentRotation(RwFrame *pFrame, int32 nAxis, float fAngle, bool bSetRotate)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach(RwFrameGetMatrix(pFrame), false);
    posn = matrix.GetTranslate();

    if (bSetRotate)
    {
        if (nAxis == ROT_AXIS_Z)
            matrix.SetRotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.SetRotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.SetRotateX(fAngle);
    }
    else
    {
        matrix.Translate(-posn);
        if (nAxis == ROT_AXIS_Z)
            matrix.RotateZ(fAngle);
        else if (nAxis == ROT_AXIS_Y)
            matrix.RotateY(fAngle);
        else if (nAxis == ROT_AXIS_X)
            matrix.RotateX(fAngle);
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

// PC negates the angle and adds PI for a front axle, where Android takes it from PI there and negates it otherwise
void CVehicle::SetTransmissionRotation(RwFrame *pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos,
                                       bool bFrontAxle)
{
    if (pFrame == NULL)
        return;

    CMatrix matrix;
    CVector posn;
    matrix.Attach(RwFrameGetMatrix(pFrame), false);
    posn = matrix.GetTranslate();

    float fAveWheelZ = (fHeightLeft + fHeightRight) * 0.5f;
    float fDiffWheelZ = fHeightLeft - fHeightRight;

    float fAngX = -CMaths::ATan2(fAveWheelZ - vecWheelPos.z, posn.y - vecWheelPos.y);
    float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(vecWheelPos.x));

    if (bFrontAxle)
        fAngX += PI;

    matrix.SetRotateX(fAngX);
    matrix.RotateY(fAngY);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

#define AQUAPLANE_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)
#define WAVE_HIT_TIME_STEP 2.0f   // PC's 25 fps frame in time steps (#4956)

// PC differs from Android in: the cosine is of the negated angle; MIN(...) is an if; bDoRudderSteering starts false;
// the rudder's sign is flipped with *= -1.0f; the wave's DotProduct takes the speed first, and the Skimmer's forward
// speed the forward (the second argument's terms load first); m_nModelIndex is read directly. The handbrake drag's
// factors are in the original's order (speed, limit, time step, volume, mass, -0.1).
// One workaround, about counts and not changing what the code does: the turn resistance's brackets (the scheduler's
// regions, #1766). C2's symbol count ahead of the Skimmer's forward speed (whose x term's order follows it mod 8) comes
// from four unused locals the original's DWARF declares in the thrust block and Android's text dropped (dconst,
// 2026-11-14; they used to be four `(float)fabs` for CMaths::Abs, #2189).
void CVehicle::ProcessBoatControl(tBoatHandlingData *pBoatHandling, float &fPrevVolume, bool bBoatHasHitWall,
                                  bool bBoatGrounded)
{
    CVector CentreOfBuoyancy(0.0f, 0.0f, 0.0f);
    CVector BuoyancyForce(0.0f, 0.0f, 0.0f);
    bool bBoatInWater = false;

    CBoat *pBoat = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_BOAT)
        pBoat = (CBoat *)this;

    if (mod_Buoyancy.ProcessBuoyancyBoat(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce, bBoatHasHitWall))
    {
        if (BuoyancyForce.z > m_fMass * 0.1f * PHYSICAL_GRAVITY * CTimer::GetTimeStep())
        {
            m_nPhysicalFlags.bIsInWater = true;
            bBoatInWater = true;

            if (GetMatrix().GetUp().z < -0.6f && CMaths::Abs(m_vecMoveSpeed.x) < 0.05 &&
                CMaths::Abs(m_vecMoveSpeed.y) < 0.05)
            {
                m_nVehicleFlags.bIsDrowning = true;
                if (pDriver)
                {
                    pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;

                    if (pDriver->IsPlayer())
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                    else
                    {
                        CPedDamageResponseCalculator damageResponseCalculator(
                            this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                        CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST,
                                           0, false, true);
                        if (event.AffectsPed(pDriver))
                            damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(),
                                                                           true);
                        else
                            event.GetDamageResponseData().SetDamageCalculated();
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                    }
                }
            }
            else
                m_nVehicleFlags.bIsDrowning = false;
        }
        else
        {
            bBoatInWater = false;
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }

        float fVolumeUnderWater = mod_Buoyancy.VolumeUnderWater;
        CVector vecCentreOfBuoyancy = CentreOfBuoyancy;

        if (GetModelIndex() == MODEL_SKIMMER && GetMatrix().GetUp().z < -0.5f && CMaths::Abs(m_vecMoveSpeed.x) < 0.2f &&
            CMaths::Abs(m_vecMoveSpeed.y) < 0.2f)
            ApplyMoveForce(SEAPLANE_UDOWN_MULT * BuoyancyForce);
        else
            ApplyMoveForce(BuoyancyForce);

        if (bBoatHasHitWall)
            ApplyTurnForce(BOAT_COLLISION_TURFORCEMULT * BuoyancyForce, vecCentreOfBuoyancy);

        if (GetModelIndex() == MODEL_SKIMMER &&
            (m_f2ndSteerAngle != 0.0f ||
             (GetMatrix().GetForward().z < SEAPLANE_H_ANGLE_LIMIT && GetMatrix().GetUp().z > -0.5f &&
              m_vecMoveSpeed.z < SEAPLANE_H_SPEED_LIMIT &&
              BuoyancyForce.z > m_fMass * 0.01f * PHYSICAL_GRAVITY * CTimer::GetTimeStep() &&
              BuoyancyForce.z < m_fMass * SEAPLANE_H_BUOY_LIMIT * PHYSICAL_GRAVITY * CTimer::GetTimeStep())))
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The Skimmer diving
            // into the water noses over: a turn of the buoyancy's impulse, which is already so much a time step, times
            // the time step again, and the forward speed halved every frame. So the faster the frame rate, the smaller
            // the turn and the sooner the speed is gone: dived in at 50 degrees and 25 m/s, it goes over onto its nose
            // (86 degrees) in 0.3 s at 25 fps, and from 60 fps it stops dead at 50 degrees. Here the turn takes 25 fps's
            // time step (SEAPLANE_ENDO_TIME_STEP) and the speed keeps SEAPLANE_H_FWD_KEEP_PER_TIME_STEP a time step;
            // at 25 fps nothing changes
            ApplyTurnForce(GetMatrix().GetForward() * (GetMatrix().GetForward().z * SEAPLANE_H_TURN_MULT *
                                                       BuoyancyForce.z * m_fTurnMass * SEAPLANE_ENDO_TIME_STEP),
                           GetMatrix().GetUp());
            bBoatInWater = false;
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3487).
            // libGTASA's DWARF has DotProduct's v1 = m_vecMoveSpeed (this + 0x48, inlined at 4732)
            // and v2 the forward vector, as Android's text has it; that order puts the x term's loads the other way
            // round under cl (25 bytes at +43e)
            float fHitForwardSpeed = DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed);
            ApplyMoveForce(m_fMass *
                           (fHitForwardSpeed * -(1.0f - CMaths::Pow(SEAPLANE_H_FWD_KEEP_PER_TIME_STEP, CTimer::GetTimeStep()))) *
                           GetMatrix().GetForward());

            // the Skimmer keeps the time its nose-over ends in m_f2ndSteerAngle
            if (m_f2ndSteerAngle == 0.0f)
                m_f2ndSteerAngle = CTimer::GetTimeInMilliseconds() + SEAPLANE_ENDO_TIME;
            else if (m_f2ndSteerAngle < CTimer::GetTimeInMilliseconds())
                m_f2ndSteerAngle = 0.0f;
        }

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The lift a planing
            // hull gets is so much of the buoyancy's impulse, which is already so much a time step, and PC takes half
            // the time step of it again, so the faster the frame rate, the less a boat or the Skimmer planes and the
            // more of its hull drags in the water: a Speeder's top speed is 53 m/s at 30 fps, 32 at 140 and 24
            // uncapped, and the Skimmer, which takes off in 8 s at 30 fps, never does from 60 fps (it crawls at
            // 5-7 m/s). Here it is half 25 fps's time step (AQUAPLANE_TIME_STEP), so at 25 fps nothing changes
            float fAquaplaneForce = pBoatHandling->fAquaplaneForce * BuoyancyForce.z * m_vecMoveSpeed.MagnitudeSqr() *
                                    AQUAPLANE_TIME_STEP * 0.5f;

            if (GetModelIndex() == MODEL_SKIMMER)
                fAquaplaneForce *= m_fGasPedal + 1.0f;
            else if (GetGasPedal() > 0.05f)
                fAquaplaneForce *= GetGasPedal();
            else
                fAquaplaneForce = 0.0f;

            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
            // libGTASA's DWARF has no fAquaplaneLimit; Android's
            // `fAquaplaneForce = MIN(fAquaplaneForce, ...)` turns the forward-speed DotProduct's x product round above
            // (10 bytes at +458), with either operand order there
            float fAquaplaneLimit = pBoatHandling->fAquaplaneLimit * PHYSICAL_GRAVITY * m_fMass * CTimer::GetTimeStep();
            if (fAquaplaneForce > fAquaplaneLimit)
                fAquaplaneForce = fAquaplaneLimit;

            CVector vecAquaplaneForce = fAquaplaneForce * GetMatrix().GetUp();

            ApplyMoveForce(vecAquaplaneForce);
            ApplyTurnForce(vecAquaplaneForce,
                           CentreOfBuoyancy - pBoatHandling->fAquaplaneOffsetY * GetMatrix().GetForward());
        }

        CPad *pPad = NULL;
        if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
            pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

        float vec2DSpeed = 1.0f;
        if (GetMatrix().GetUp().z > -0.6f &&
            (CMaths::Abs(GetGasPedal()) > 0.05f || (vec2DSpeed = m_vecMoveSpeed.Magnitude2D()) > 0.01f))
        {
            if (pBoat && bBoatInWater && vec2DSpeed > 0.05)
            {
                CVector boatPos = GetPosition();
                CVector boatForward = GetMatrix().GetForward();
                float maxY = GetColModel().GetBoundBoxMax().y;
                CVector wakePos = boatPos + maxY * boatForward;
                pBoat->AddWakePoint(boatPos);
            }

            float fSpeedSteerMod = 1.0f;
            if (GetStatus() == STATUS_PLAYER)
            {
                fSpeedSteerMod = pHandling->fTractionBias * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                if (pPad->GetHandBrake())
                    fSpeedSteerMod *= 0.5f;
                fSpeedSteerMod = 1.0f - fSpeedSteerMod;

                if (fSpeedSteerMod < 0.0f)
                    fSpeedSteerMod = 0.0f;
                else if (fSpeedSteerMod > 1.0f)
                    fSpeedSteerMod = 1.0f;
            }

            CVector vecThrustPos = GetColModel().GetBoundBoxMin();
            vecThrustPos.x = 0.0f;
            vecThrustPos.y *= pBoatHandling->fThrustOffsetY;
            vecThrustPos.z *= pBoatHandling->fThrustOffsetZ;

            vecThrustPos = Multiply3x3(GetMatrix(), vecThrustPos);

            CVector globalThrustPos = GetPosition() + vecThrustPos;

            // the original takes the cosine of the negated angle too
            const float fSin = CMaths::Sin(-(m_fSteerAngle * fSpeedSteerMod));
            const float fCos = CMaths::Cos(-(m_fSteerAngle * fSpeedSteerMod));

            float fTempHeight;
            CWaterLevel::GetWaterLevel(globalThrustPos.x, globalThrustPos.y, globalThrustPos.z, &fTempHeight, true,
                                       NULL);

            CVector vecForward;

            if (fTempHeight > globalThrustPos.z - 0.5f)
            {
                fTempHeight = fTempHeight - globalThrustPos.z + 0.5f;
                if (fTempHeight > 1.0f)
                    fTempHeight = 1.0f;
                else
                    fTempHeight *= fTempHeight;

                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = true;

                bool bDoRudderSteering = false;
                if (CMaths::Abs(m_fGasPedal) > 0.01f && GetModelIndex() != MODEL_SKIMMER)
                {
                    if (CMaths::Abs(GetGasPedal()) < 0.5f)
                        bDoRudderSteering = true;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, fCos, -1.0f * ABS(m_fSteerAngle))) *
                                 m_fGasPedal * 40.0f * pHandling->Transmission.m_fEngineAcceleration * m_fMass;

                    if (vecForward.z > 0.2f)
                        vecForward.z = (1.2f - vecForward.z) * (1.2f - vecForward.z) + 0.2f;

                    if (!bBoatGrounded)
                    {
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                        ApplyTurnForce(vecForward * CTimer::GetTimeStep(),
                                       vecThrustPos - pBoatHandling->fThrustAppOffsetZ * GetMatrix().GetUp());
                        float fRollHeight =
                            DotProduct(GetMatrix().GetRight(), vecForward) * pHandling->fTractionMultiplier;
                        ApplyTurnForce(-fRollHeight * GetMatrix().GetRight() * CTimer::GetTimeStep(),
                                       GetMatrix().GetUp());
                    }
                    else
                    {
                        if (GetGasPedal() < 0.0f)
                        {
                            vecForward.x *= 5.0f;
                            vecForward.y *= 5.0f;
                        }
                        if (vecForward.z < 0.0f)
                            vecForward.z = 0.0f;
                        ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    }
                    // The original's DWARF (Android's libGTASA.so) declares vecWaterJet here and bSpecialCameraMode
                    // (const 1), posWake and speedWake around the thrust jet's wake below, none with a location: they
                    // compile to nothing, but each one with a value counts in C2's symbol numbers (declared bare, or
                    // without one of them, the Skimmer's forward speed is 4 bytes off). Their initialisers are a guess
                    CVector vecWaterJet = vecForward;

                    if (m_fGasPedal > 0.0f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                        {
                            bool8 bSpecialCameraMode = true;
                            CVector vecWakeOffset = GetColModel().GetBoundBoxMin();
                            vecWakeOffset.x = 0.0f;
                            vecWakeOffset.z = 0.0f;
                            CVector posThrustJet = Multiply3x3(GetMatrix(), vecWakeOffset);
                            CVector posWake = GetPosition() + posThrustJet;
                            CVector speedWake = m_vecMoveSpeed;
                        }
                    }
                }
                else
                    bDoRudderSteering = true;

                if (!bBoatGrounded && bDoRudderSteering)
                {
                    float fRudderForce =
                        pHandling->fTractionLoss * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                    if (fRudderForce > m_fTurnMass * 0.01f)
                        fRudderForce = m_fTurnMass * 0.01f;

                    if (CMaths::Abs(GetGasPedal()) > 0.01f)
                    {
                        if (GetStatus() == STATUS_PLAYER)
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 2.6f;
                        else
                            fRudderForce *= (0.55f - CMaths::Abs(GetGasPedal())) * 5.0f;
                    }

                    if ((GetGasPedal() < 0.0f && fRudderForce > 0.0f) || (GetGasPedal() > 0.0f && fRudderForce < 0.0f))
                        fRudderForce *= -1.0f;

                    vecForward = fTempHeight * Multiply3x3(GetMatrix(), CVector(-fSin, 0.0f, 0.0f) * fRudderForce);
                    ApplyMoveForce(vecForward * CTimer::GetTimeStep());
                    ApplyTurnForce(vecForward * CTimer::GetTimeStep(), vecThrustPos);

                    fTempHeight = fSin * fRudderForce * -0.75f / fSpeedSteerMod * MAX(0.01f, CTimer::GetTimeStep());
                    ApplyTurnForce(fTempHeight * GetMatrix().GetRight(), GetMatrix().GetUp());
                }
            }
            else
            {
                if (pBoat)
                    pBoat->m_nBoatFlags.bBoatEngineInWater = false;
            }
        }

        if (pHandling->fSuspensionBias != 0.0f)
        {
            CVector vecFlatSide = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
            float fSideSpeed = DotProduct(m_vecMoveSpeed, vecFlatSide);
            float fSideForce =
                pHandling->fSuspensionBias * 0.1f * fVolumeUnderWater * m_fMass * fSideSpeed * CTimer::GetTimeStep();
            vecFlatSide += 0.3f * CVector(-vecFlatSide.y, vecFlatSide.x, 0.0f);
            ApplyMoveForce(-fSideForce * vecFlatSide);
        }

        if (GetStatus() == STATUS_PLAYER && pPad->GetHandBrake())
        {
            float fForwardSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
            if (fForwardSpeed > 0.0f)
                ApplyMoveForce(
                    GetMatrix().GetForward() *
                    (fForwardSpeed * pHandling->fSuspensionLowerLimit * CTimer::GetTimeStep() * fVolumeUnderWater * m_fMass * -0.1f));
        }

        if (bBoatInWater && !bBoatGrounded && !bBoatHasHitWall)
            ApplyBoatWaterResistance(pBoatHandling, fVolumeUnderWater);

        if ((GetModelIndex() != MODEL_SKIMMER || m_f2ndSteerAngle == 0.0f) && !bBoatHasHitWall)
        {
            CVector TurnResistance;
            TurnResistance.x = CMaths::Pow(pBoatHandling->vecTurnResistance.x, CTimer::GetTimeStep());
            TurnResistance.y = CMaths::Pow(pBoatHandling->vecTurnResistance.y, CTimer::GetTimeStep());
            TurnResistance.z = CMaths::Pow(pBoatHandling->vecTurnResistance.z, CTimer::GetTimeStep());

            m_vecTurnSpeed = Multiply3x3(m_vecTurnSpeed, GetMatrix());

            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1766).
            // the brackets round the product, and round the next line's, are pseudo-instructions
            // that end the scheduler's first 80-instruction region where the original's ends
            TurnResistance.x *= 1 / (1 + (1000 * m_vecTurnSpeed.x * m_vecTurnSpeed.x));
            float fTempTurnForce = ((m_vecTurnSpeed.x * TurnResistance.x) - m_vecTurnSpeed.x);

            m_vecTurnSpeed.y *= TurnResistance.y;
            m_vecTurnSpeed.z *= TurnResistance.z;
            m_vecTurnSpeed = Multiply3x3(GetMatrix(), m_vecTurnSpeed);

            TurnResistance = fTempTurnForce * m_fTurnMass * GetMatrix().GetUp();

            CVector TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
            ApplyTurnForce(TurnResistance, TurnOffset);
        }

        // A wave hit (a slam) is the volume under water rising by over 0.02 since fPrevVolume
        // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a fall of the volume
        // by more than 3.2768 (-70000 seen) wraps
        int16 nWaveHit = (int16)ClFtol((fVolumeUnderWater - fPrevVolume) * 10000.0f);
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC compares the volume
        // with the last frame's, and each frame of a slam pushes the hull up and brakes it. Over a short frame the
        // volume rises less, so the faster the frame rate, the fewer slams: a Speeder dropped 3 m onto calm water
        // slams on 12 frames at 25 fps and on none uncapped, where it goes 0.36 m deeper and bounces back 0.19 m
        // higher, and in waves it no longer slams at all. Here fPrevVolume follows the volume as 25 fps's frames
        // would (below: WAVE_HIT_TIME_STEP's share of the way a time step), so the rise is about a 25 fps frame's at
        // any rate, and the push and the braking are this time step's share of a frame's; at 25 fps nothing changes
        float fWaveHitShare = CTimer::GetTimeStep() / WAVE_HIT_TIME_STEP;

        if (!bBoatGrounded && bBoatInWater && GetMatrix().GetUp().z > 0.0f)
        {
            if (nWaveHit * pBoatHandling->fWaveAudioMult > 200.0f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BOAT_HIT_WAVE, pBoatHandling->fWaveAudioMult * nWaveHit);

            if (nWaveHit > 200)
            {
                CVector vecTemp(0.0f, 0.0f, nWaveHit * 0.001f * m_vecMoveSpeed.MagnitudeSqr() * fWaveHitShare);
                if (m_vecMoveSpeed.z + vecTemp.z > pHandling->fBrakeDeceleration)
                    vecTemp.z = pHandling->fBrakeDeceleration - m_vecMoveSpeed.z;
                if (vecTemp.z < 0.0f)
                    vecTemp.z = 0.0f;
                vecTemp += nWaveHit * -0.01f * fWaveHitShare * pHandling->fBrakeBias * GetMatrix().GetForward() *
                           DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
                vecTemp *= m_fMass;

                ApplyMoveForce(vecTemp);
                ApplyTurnForce(vecTemp, CentreOfBuoyancy);
            }
        }

        if (pBoat)
            pBoat->m_fxBuoyancyForce = BuoyancyForce;
        else if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            ((CAutomobile *)this)->GunElevation = BuoyancyForce.Magnitude();  // the Vortex keeps it in GunElevation

        fPrevVolume += (fVolumeUnderWater - fPrevVolume) * CMaths::Min(1.0f, fWaveHitShare);
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        bBoatInWater = false;
    }

    if (pBoat)
        pBoat->m_nBoatFlags.bBoatInWater = bBoatInWater;
}

void CVehicle::ApplyBoatWaterResistance(tBoatHandlingData *pBoatHandling, float fVolumeUnderWater)
{
    CVector vecDeltaV;

    float fWaterResistance = pHandling->fSuspensionForce * 0.001f * fVolumeUnderWater * fVolumeUnderWater * m_fMass;

    if (m_nModelIndex == MODEL_SKIMMER)
        fWaterResistance *= fSeaPlaneWaterResistance;

    float fDragDv = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    fDragDv = (fDragDv * fDragDv + 0.05f) * fWaterResistance;

    fDragDv = 1.0f / ABS(1.0f + fDragDv);

    vecDeltaV.x = CMaths::Pow(pBoatHandling->vecMoveResistance.x * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.y = CMaths::Pow(pBoatHandling->vecMoveResistance.y * fDragDv, 0.5f * CTimer::GetTimeStep());
    vecDeltaV.z = CMaths::Pow(pBoatHandling->vecMoveResistance.z * fDragDv, 0.5f * CTimer::GetTimeStep());

    m_vecMoveSpeed = Multiply3x3(m_vecMoveSpeed, GetMatrix());
    m_vecMoveSpeed.x *= vecDeltaV.x;
    m_vecMoveSpeed.y *= vecDeltaV.y;
    m_vecMoveSpeed.z *= vecDeltaV.z;
    fDragDv = m_vecMoveSpeed.y * (vecDeltaV.y - 1.0f);
    m_vecMoveSpeed = Multiply3x3(GetMatrix(), m_vecMoveSpeed);

    ApplyTurnForce(fDragDv * m_fMass * GetMatrix().GetForward(), -1.0f * GetMatrix().GetUp());

    if (m_vecMoveSpeed.z > 0.0f)
        m_vecMoveSpeed.z *= vecDeltaV.z;
    else
    {
        float fTemp = 1.0f - vecDeltaV.z;
        m_vecMoveSpeed.z *= vecDeltaV.z + fTemp * 0.5;
    }
}

// a boat's bow splashes, a 25 fps frame (#4956): PC's one pair a frame
#define BOAT_SPLASHES_PER_FRAME 1

// PC differs from Android in: no CTimer::m_FrameCounter % 3 test; alpha is mult * 128.0f; velL and velR are assigned
// after their declarations.
void CVehicle::DoBoatSplashes(float fForceMag)
{
    // A fix of PC's own frame-rate dependence (#4956): fForceMag is the buoyancy's push this frame (cBuoyancy's volume
    // times the time step), so at high frame rates it stayed under the 0.15 below and a boat made no splashes (a
    // Speeder at 32 m/s: 48 particles a second at 25 fps, 64 at 120, none from 300), and their size and life, which
    // come from it, shrank. Here it's the push of a 25 fps frame, and the splashes below come at 25 fps's rate
    if (CTimer::GetTimeStep() > 0.0f)
        fForceMag *= FX_FRAME_TIME_STEP / CTimer::GetTimeStep();
    float fMoveSpeed = m_vecMoveSpeed.MagnitudeSqr();

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1691).
    // the cruise test compared `== true` weighs operator- and Magnitude for camToBoat at 92 against
    // inlT 74, so they're called out of line as in the original; Android's plain test weighs them at 66
    if (fMoveSpeed > 0.05f * 0.05f && GetMatrix().GetUp().z > 0.0f && !TheCamera.GetLookingForwardFirstPerson() &&
        IsVisible() && (AutoPilot.Mission != CAutoPilot::MISSION_CRUISE || !(FX_FRAME_COUNTER & 2)) == true)
    {
        CVector camToBoat = GetPosition() - TheCamera.GetPosition();
        camToBoat.z = 0.0f;
        float distToBoat = camToBoat.Magnitude();

        if (distToBoat < 80.0f)
        {
            fForceMag *= CMaths::Sqrt(fMoveSpeed) * BOAT_SPLASH_FORCE_MULT;

            if (GetModelIndex() == MODEL_SKIMMER)
            {
                fForceMag *= SEAPLANE_SPLASH_FORCE_MULT;
                if (fForceMag > SEAPLANE_SPLASH_FORCE_CAP)
                    fForceMag = SEAPLANE_SPLASH_FORCE_CAP;
            }
            else
            {
                if (fForceMag > BOAT_SPLASH_FORCE_CAP)
                    fForceMag = BOAT_SPLASH_FORCE_CAP;
            }

            if (fForceMag > 0.15f)
                // two particles a frame in PC, as many a second as there are frames
                for (int32 splashes = FxParticlesThisFrame(BOAT_SPLASHES_PER_FRAME, RandomSeed); splashes > 0;
                     splashes--)
            {
                float mult = fForceMag * 0.75f;

                if (AutoPilot.Mission == CAutoPilot::MISSION_CRUISE)
                    mult = MIN(mult * 2.0f, 1.0f);

                uint8 alpha = mult * 128.0f;
                alpha = MIN(alpha, 64);
                float size = 0.75f + mult * 10.0f;
                float life = 0.3f + mult * 2.0f;
                life *= CGeneral::GetRandomNumberInRange(0.8f, 1.2f);

                if (distToBoat > 50.0f)
                {
                    float fade = (80.0f - distToBoat) / 30.0f;
                    alpha = alpha * fade;
                }

                FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f);
                fxMults.m_alpha = MIN(alpha / 255.0f, 1.0f);
                fxMults.m_size = MIN(size * 0.1f, 1.0f);
                fxMults.m_life = MIN(life * 0.2f, 1.0f);

                CVector bbMin = GetColModel().GetBoundBoxMin();
                CVector bbMax = GetColModel().GetBoundBoxMax();
                float fSidePosMultX = 0.7f;
                float fSidePosMultZ = 0.0f;
                if (GetModelIndex() == MODEL_SKIMMER)
                {
                    static float SEAPLANE_SPLASH_SIDE_POS_MULT_X = 0.25f;
                    static float SEAPLANE_SPLASH_SIDE_POS_MULT_Z = 0.85f;
                    fSidePosMultX = SEAPLANE_SPLASH_SIDE_POS_MULT_X;
                    fSidePosMultZ = SEAPLANE_SPLASH_SIDE_POS_MULT_Z;
                }

                CVector splashPosL(bbMin.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosL = GetMatrix() * splashPosL;

                CVector velL;
                velL = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL -= GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velL += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velL *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosL, &velL, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                    FX_LIGHT_MULT_LIMIT, false);

                CVector splashPosR(bbMax.x * fSidePosMultX, bbMax.y * 0.5f, bbMin.z * fSidePosMultZ);
                splashPosR = GetMatrix() * splashPosR;

                CVector velR;
                velR = -GetMatrix().GetForward() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR += GetMatrix().GetRight() * CGeneral::GetRandomNumberInRange(0.3f, 0.7f);
                velR += GetMatrix().GetUp() * CGeneral::GetRandomNumberInRange(0.8f, 1.2f);
                velR *= mult * 10.0f;

                g_fx.m_fxSysBoatSplash->AddParticle(&splashPosR, &velR, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                    FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}

RpMaterial *SetCompAlphaCB(RpMaterial *pMaterial, void *pData)
{
    pMaterial->color.alpha = (RwUInt8)(s_native)pData;
    return pMaterial;
}

void CVehicle::SetComponentAtomicAlpha(RpAtomic *pAtomic, int32 nAlpha)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    uint32 flags = RpGeometryGetFlags(pGeom);
    RpGeometrySetFlags(pGeom, flags | rpGEOMETRYMODULATEMATERIALCOLOR);
    RpGeometryForAllMaterials(pGeom, SetCompAlphaCB, (void *)nAlpha);
}

void CVehicle::UpdateClumpAlpha()
{
    int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());

    // fades out by 8 a frame and in by 16, to fully opaque
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC steps the alpha of a
    // vehicle fading out by 8 and in by 16 each frame, so the fades take 1.28 s and 0.64 s at 25 fps, 0.11 s and
    // 0.05 s at 300 fps, and new cars pop in. Here the step is taken once for every 40 ms of the game clock the frame
    // starts (PC's 25 fps frame), so at 25 fps, where every frame starts one, nothing changes
    // (#4427, wrapA) None when the quotients' difference is negative, as CEntity's model fade does: on the frame the
    // clock wraps at 2^32 ms (49.7 days) it was about -107 million, a fading-out vehicle's alpha went up by about 860
    // million and never got back to 0, so the vehicle was never removed (and a fading-in one stayed invisible)
    // Written out, not CTimer::GetStepsElapsed: across the clock's wrap (and when it goes back) this difference is
    // negative and the frame takes no step, where GetStepsElapsed counts the wrap's steps (docs/timers.md)
    int32 FadeSteps = MAX(0, (int32)(CTimer::GetTimeInMilliseconds() / CLUMP_FADE_FRAME_MS -
                                     CTimer::GetPreviousTimeInMilliseconds() / CLUMP_FADE_FRAME_MS));
    if (m_nVehicleFlags.bFadeOut)
    {
        alpha -= 8 * FadeSteps;
        if (alpha < 0)
            alpha = 0;
    }
    else if (alpha < 255)
    {
        alpha += 16 * FadeSteps;
        if (alpha > 255)
            alpha = 255;
    }

    CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);
}

// The vertex decompressions' quotients are in parentheses, as DecompressTranslationVector's are: without them two of
// them load their second short before copying the first float out and one `inc ebp` sits a line earlier (44 bytes).
// Android's `Length * ToSunVector` is called out of line here (the logging compiler weighs it and the `+` at 103,
// against inlT 74), where the original inlines both: the product written out per component inlines them and gives the
// original's frame. TranglesDone is 0 from its declaration, as the original clears edi before the vectors' first use
// and pushes edi only after the early returns. Both 2D vectors are filled before either is normalised (the original
// copies ToCamVector's y and x ahead of the first Normalise call). PC differs from Android in: the collision vertices
// are compressed (1/128 to a unit) and each is decompressed into a temporary that's copied; CenterCoors is declared
// where it's built.
void CVehicle::DoSunGlare()
{
    if (m_nPhysicalFlags.bRenderScorched)
        return;
    if (GetMatrix().GetUp().z < 0.0f)
        return;
    if (GetVehicleAppearance() != APR_CAR)
        return;

    if (CWeather::SunGlare > 0.0f)
    {
        CVector Coors;
        CVector SunCoors, ToSunVector, ToCamVector;
        CVector TriangleCoors[4];
        Int32 TriangleIndices[4], TestIndex;
        Int32 TranglesDone = 0, PointsNotShared;
        float DistToCar;
        float Length;
        UInt8 ColourR, ColourG, ColourB;

        ToCamVector = TheCamera.GetPosition() - GetPosition();
        DistToCar = ToCamVector.Magnitude();
        ToCamVector *= (2.0f / DistToCar);
        SunCoors = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue] + ToCamVector;
        ToSunVector.x = DotProduct(GetMatrix().GetRight(), SunCoors);
        ToSunVector.y = DotProduct(GetMatrix().GetForward(), SunCoors);
        ToSunVector.z = 0.0f;
        ToSunVector.Normalise();

        CVector2D Vec1, Vec2;
        Vec1.x = GetMatrix().GetForward().x;
        Vec1.y = GetMatrix().GetForward().y;
        Vec2.x = ToCamVector.x;
        Vec2.y = ToCamVector.y;
        Vec1.Normalise();
        Vec2.Normalise();
        float Strength = ABS(Vec1.x * Vec2.x + Vec1.y * Vec2.y);
        if (Strength > 0.995f)
            Strength = 1.0f;
        else if (Strength > 0.99f)
            Strength = (Strength - 0.99f) * 200.0f;
        else
            return;

        if (DistToCar > 30.0f)
        {
        }
        else if (DistToCar > 13.0f)
            Strength *= (DistToCar - 13.0f) / 17.0f;
        else
            return;

        Strength *= 0.8f;

        ColourR = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreRed() + 2 * 255) / 3.0f;
        ColourG = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreGreen() + 2 * 255) / 3.0f;
        ColourB = Strength * CWeather::SunGlare * (CTimeCycle::GetSunCoreBlue() + 2 * 255) / 3.0f;

        CColModel *pColModel = &GetColModel();
        CCollisionData *pColData = pColModel->GetCollisionData();

        CCollision::CalculateTrianglePlanes(pColData);

        for (; TranglesDone <= pColData->m_nNoOfTriangles - 2; TranglesDone += 2)
        {
            TriangleIndices[0] = pColData->m_pTriangleArray[TranglesDone].m_nIndex1;
            TriangleCoors[0] =
                CVector((pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].x / COMPRESSED_TRANSLATION_SCALE),
                        (pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].y / COMPRESSED_TRANSLATION_SCALE),
                        (pColData->m_pTriCompressedVectorArray[TriangleIndices[0]].z / COMPRESSED_TRANSLATION_SCALE));

            if (TriangleCoors[0].z > 0.0f)
            {
                TriangleIndices[1] = pColData->m_pTriangleArray[TranglesDone].m_nIndex2;
                TriangleCoors[1] = CVector(
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].x / COMPRESSED_TRANSLATION_SCALE),
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].y / COMPRESSED_TRANSLATION_SCALE),
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[1]].z / COMPRESSED_TRANSLATION_SCALE));
                TriangleIndices[2] = pColData->m_pTriangleArray[TranglesDone].m_nIndex3;
                TriangleCoors[2] = CVector(
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].x / COMPRESSED_TRANSLATION_SCALE),
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].y / COMPRESSED_TRANSLATION_SCALE),
                    (pColData->m_pTriCompressedVectorArray[TriangleIndices[2]].z / COMPRESSED_TRANSLATION_SCALE));

                PointsNotShared = 0;
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex1;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3] =
                        CVector((pColData->m_pTriCompressedVectorArray[TestIndex].x / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].y / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].z / COMPRESSED_TRANSLATION_SCALE));
                    PointsNotShared++;
                }
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex2;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3] =
                        CVector((pColData->m_pTriCompressedVectorArray[TestIndex].x / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].y / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].z / COMPRESSED_TRANSLATION_SCALE));
                    PointsNotShared++;
                }
                TestIndex = pColData->m_pTriangleArray[TranglesDone + 1].m_nIndex3;
                if (TestIndex != TriangleIndices[0] && TestIndex != TriangleIndices[1] &&
                    TestIndex != TriangleIndices[2])
                {
                    TriangleCoors[3] =
                        CVector((pColData->m_pTriCompressedVectorArray[TestIndex].x / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].y / COMPRESSED_TRANSLATION_SCALE),
                                (pColData->m_pTriCompressedVectorArray[TestIndex].z / COMPRESSED_TRANSLATION_SCALE));
                    PointsNotShared++;
                }

                if (PointsNotShared == 1)
                {
                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2933).
                    // declared here; libGTASA's DWARF has CenterCoors with Coors (5570), and
                    // declared there it's 242 bytes off
                    CVector CenterCoors =
                        (TriangleCoors[0] + TriangleCoors[1] + TriangleCoors[2] + TriangleCoors[3]) * 0.25f;
                    Length =
                        1.4f * MIN(ABS(CenterCoors.x - TriangleCoors[0].x), ABS(CenterCoors.y - TriangleCoors[0].y));
                    if (Length > 0.6f)
                    {
                        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2524).
                        // the DWARF inlines operator*(float, CVector) here (5696), Android's
                        // CenterCoors + Length * ToSunVector, which is 1736 bytes off
                        Coors = GetMatrix() * (CenterCoors + CVector(Length * ToSunVector.x, Length * ToSunVector.y,
                                                                     Length * ToSunVector.z));
                        Coors += ToCamVector;
                        CCoronas::RegisterCorona(
                            (u_native)this + VEHICLE_SUN_GLARE_CORONA_ID_OFFSET + TranglesDone, NULL, ColourR, ColourG,
                            ColourB, 255, Coors,
                            CWeather::SunGlare * 0.9f, 90.0f, CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                            CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                            CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                    }
                }
            }
        }
    }
}

void CVehicle::UpdatePassengerList()
{
    bool bHasPassenger = false;
    if (m_nNumPassengers > 0)
    {
        for (int i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i])
            {
                bHasPassenger = true;
                break;
            }
        }
    }
    if (!bHasPassenger)
        m_nNumPassengers = 0;
}

CPed *CVehicle::PickRandomPassenger()
{
    Int32 Random = CGeneral::GetRandomNumberInRange(0, MAX_PASSENGERS);
    for (Int32 C = 0; C < MAX_PASSENGERS; C++)
    {
        Int32 TestPassenger = (Random + C) % MAX_PASSENGERS;
        if (pPassengers[TestPassenger])
            return pPassengers[TestPassenger];
    }
    return NULL;
}

// PC multiplies by 1/400 where Android divides by -400, tests the effect before the matrix, and its 250 test is a
// `<` turned round (`test ah, 5; jnp`), where `>=` gives `test ah, 1`
void CVehicle::AddDamagedVehicleParticles()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return;

    if (m_nHealth < VEHICLE_HEALTH_SMOKING)
    {
        bool bElectric = false;
        if (pHandling->Transmission.m_nEngineType == 'E')
            bElectric = true;

        if (!(m_nHealth < VEHICLE_HEALTH_ON_FIRE) && !m_nPhysicalFlags.bIsInWater)
        {
            RwMatrix *pParentMat = GetRwMatrix();
            if (m_fxSysEngOverheat == NULL)
            {
                if (pParentMat)
                {
                    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                    CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
                    if (bElectric)
                        m_fxSysEngOverheat =
                            g_fxMan.CreateFxSystem("overheat_car_electric", (RwV3d *)&engineOffset, pParentMat, false);
                    else
                        m_fxSysEngOverheat =
                            g_fxMan.CreateFxSystem("overheat_car", (RwV3d *)&engineOffset, pParentMat, false);
                    if (m_fxSysEngOverheat)
                        m_fxSysEngOverheat->Play();
                }
            }
            if (m_fxSysEngOverheat)
            {
                float ratio = 1.0f - (m_nHealth - VEHICLE_HEALTH_ON_FIRE) * (1.0f / 400.0f);
                m_fxSysEngOverheat->SetConstTime(true, ratio);
                RwV3d velAdd = m_vecMoveSpeed * 50.0f;
                m_fxSysEngOverheat->SetVelAdd(&velAdd);
            }
            return;
        }
    }
    if (m_fxSysEngOverheat)
    {
        m_fxSysEngOverheat->Kill();
        m_fxSysEngOverheat = NULL;
    }
}

// PC subtracts the cleaning rates where Android adds negative ones, and has the limits first in MIN and MAX
void CVehicle::MakeDirty(CColPoint &WheelColPoint)
{
    if (g_surfaceInfos.IsWater(WheelColPoint.GetSurfaceTypeB()) || CWeather::IsRaining())
    {
        if (nBodyDirtLevel > 1.0f)
            nBodyDirtLevel -= CTimer::GetTimeStep() * 0.01f;
    }
    else if (g_surfaceInfos.MakesCarDirty(WheelColPoint.GetSurfaceTypeB()))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.06f)
            nBodyDirtLevel = MIN(15.0f, nBodyDirtLevel + CTimer::GetTimeStep() * 0.003f);
    }
    else if (g_surfaceInfos.MakesCarClean(WheelColPoint.GetSurfaceTypeB()))
    {
        if (m_vecMoveSpeed.Magnitude2D() > 0.04f)
        {
            if (nBodyDirtLevel > 4.0f)
                nBodyDirtLevel = MAX(4.0f, nBodyDirtLevel - CTimer::GetTimeStep() * 0.02f);
        }
    }
}

// The first spray returns at once (Android lets it fall through to the final return): with Android's fall-through cl sets
// ecx to g_fx before pushing `this` at both AddWheelSpray calls (the order it gives a call shared between branches),
// where the original pushes `this` first
bool32 CVehicle::AddWheelDirtAndWater(CColPoint &WheelColPoint, bool32 bProduceWheelDrops, bool8 bWheelsSpinning,
                                      bool8 bWheelInWater)
{
    // what the caller does next: burning rubber smoke where this added no particles (or gravel's)
    enum
    {
        ADD_BURNING_RUBBER = 1,
        NO_BURNING_RUBBER = 0
    };

    if (bProduceWheelDrops || g_surfaceInfos.IsSand(WheelColPoint.GetSurfaceTypeB()))
    {
        if (bWheelInWater)
        {
            g_fx.AddWheelSpray(this, WheelColPoint.GetPosition(), bWheelsSpinning, true, m_lightingFromCollision);
            return NO_BURNING_RUBBER;
        }
        else if (g_surfaceInfos.CreatesWheelGrass(WheelColPoint.GetSurfaceTypeB()))
            g_fx.AddWheelGrass(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelGravel(WheelColPoint.GetSurfaceTypeB()))
        {
            g_fx.AddWheelGravel(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
            return ADD_BURNING_RUBBER;
        }
        else if (g_surfaceInfos.CreatesWheelMud(WheelColPoint.GetSurfaceTypeB()))
            g_fx.AddWheelMud(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        else if (g_surfaceInfos.CreatesWheelDust(WheelColPoint.GetSurfaceTypeB()))
        {
            if (!(CWeather::WetRoads > 0.0f) || !(CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) > 0.5f))
                g_fx.AddWheelDust(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSand(WheelColPoint.GetSurfaceTypeB()))
        {
            if (!(CWeather::WetRoads > 0.0f) || !(CGeneral::GetRandomNumberInRange(CWeather::WetRoads, 1.01f) > 0.5f))
                g_fx.AddWheelSand(this, WheelColPoint.GetPosition(), bWheelsSpinning, m_lightingFromCollision);
        }
        else if (g_surfaceInfos.CreatesWheelSpray(WheelColPoint.GetSurfaceTypeB()) && CWeather::WetRoads > 0.4f &&
                 !CCullZones::CamNoRain())
            g_fx.AddWheelSpray(this, WheelColPoint.GetPosition(), bWheelsSpinning, false, m_lightingFromCollision);
        else
            return ADD_BURNING_RUBBER;
    }
    return NO_BURNING_RUBBER;
}

void CVehicle::AddWaterSplashParticles()
{
    CVector vec = TheCamera.GetPosition() - GetPosition();
    if (vec.MagnitudeSqr() > 100.0)
        return;

    CVehicleModelInfo *pModelInfo;
    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    int32 numTr = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < numTr; i++)
    {
        CVector v1, v2, v3;
        pColData->GetTrianglePoint(v1, pColData->m_pTriangleArray[i].m_nIndex1);
        CVector p1 = GetMatrix() * v1;
        pColData->GetTrianglePoint(v2, pColData->m_pTriangleArray[i].m_nIndex2);
        CVector p2 = GetMatrix() * v2;
        pColData->GetTrianglePoint(v3, pColData->m_pTriangleArray[i].m_nIndex3);
        CVector p3 = GetMatrix() * v3;

        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.35f, 0.02f, 0.0f, 0.03f);

        CVector p12 = p2 - p1;
        CVector p23 = p3 - p2;
        // The count includes the 1 (cl 13 turns `1 + ftol(Rain * 2)` into the original's `1 - ftol(Rain * -2)`), where
        // Android tests j <= splashCount. libGTASA's row for this line has the conversion 30 characters in and the
        // multiply at 45, as `1 + int32(` puts them (clang folds the add into the loop test, so it has no column).
        int32 splashCount = 1 + int32(CWeather::Rain * 2.0f);
        // A fix of PC's own frame-rate dependence (#4956): the rain's splashes on a car, so many a triangle a frame in
        // PC, so many a 25 fps frame here, shared out by the game clock (the rain's own drops: #4799)
        splashCount = FxParticlesThisFrame(splashCount, RandomSeed);
        for (int32 j = 0; j < splashCount; j++)
        {
            float alpha = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            float beta = CGeneral::GetRandomNumberInRange(0.0f, alpha);
            CVector pos = p1 + alpha * p12 + beta * p23;
            RwV3d zeroVec = {0.0f, 0.0f, 0.0f};
            g_fx.m_fxSysSplash->AddParticle(&pos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                            FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

// the exhaust's puffs a 25 fps frame (#4956): PC tries one a frame (two particles a pipe by a chance that grows with
// the throttle, two more below third gear)
#define EXHAUST_PUFFS_PER_FRAME 1

void CVehicle::AddExhaustParticles()
{
    // statics of this function (Android's fDoExtraGasCar is a local): the original has them among the functions'
    // statics, between DoBoatSplashes' and DoHeadLightEffect's (8d367c, 8d3680), not in the file's own .data
    static float fDoExtraGasCar = 0.5f;
    static float fDoExhaustLimitCar = 2.5f;

    if (m_nFlags.bOffscreen)
        return;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 256.0f)
        return;
    if (distSqr > 64.0f && !((FX_FRAME_COUNTER + GetModelIndex()) & 1))
        return;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2 = exhaustPos;
    exhaustPos2.x *= -1.0f;
    CMatrix matrix(GetMatrix());

    bool bDoubleExhausts = (pHandling->mFlags & MF_DOUBLE_EXHAUST) != 0;

    if (GetVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)this)->CalculateLeanMatrix();
        matrix = ((CBike *)this)->m_LeanMatrix;

        if (GetModelIndex() == MODEL_FCR900)  // FCR-900
        {
            if (m_comp1 == 1 || m_comp1 == 2)
                bDoubleExhausts = true;
        }
        else if (GetModelIndex() == MODEL_NRG500)  // NRG-500
        {
            if (m_comp1 == 0 || m_comp1 == 1)
                exhaustPos2 = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
        }
        else if (GetModelIndex() == MODEL_BF400)  // BF-400
        {
            if (m_comp1 == 2)
                bDoubleExhausts = true;
        }
    }

    if (exhaustPos != CVector(0.0f, 0.0f, 0.0f))
    {
        CVector prtVel;
        prtVel.z = 0.0f;

        if (DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) < 0.05f)
        {
            static float speed = CGeneral::GetRandomNumberInRange(-1.8f, -0.9f);
            prtVel.x = GetMatrix().GetForward().x * speed;
            prtVel.y = GetMatrix().GetForward().y * speed;
        }
        else
        {
            prtVel.x = m_vecMoveSpeed.x * 30.0f;
            prtVel.y = m_vecMoveSpeed.y * 30.0f;
        }

        CVector pos1 = matrix * exhaustPos;
        CVector pos2;

        bool8 inWater1 = false;
        bool8 inWater2 = false;
        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(pos1.x, pos1.y, pos1.z, &waterLevel, true, NULL))
            {
                if (waterLevel >= pos1.z)
                    inWater1 = true;
            }
        }

        if (bDoubleExhausts)
        {
            pos2 = matrix * exhaustPos2;
            if (m_nPhysicalFlags.bForceFullWaterCheck)
            {
                float waterLevel;
                if (CWaterLevel::GetWaterLevel(pos2.x, pos2.y, pos2.z, &waterLevel, true, NULL))
                {
                    if (waterLevel >= pos2.z)
                        inWater2 = true;
                }
            }
        }

        // A fix of PC's own frame-rate dependence (#4956): PC tries a puff once a frame, so an idling PCJ-600 gave 40
        // particles a second at 25 fps, 165 at 120 and 480 at 300, and uncapped the 1,000 particles every effect shares
        // were all exhaust. Here it tries as often as PC does at 25 fps, once every 40 ms of the game clock
        for (int32 puffs = FxParticlesThisFrame(EXHAUST_PUFFS_PER_FRAME, RandomSeed); puffs > 0; puffs--)
        if ((GetGasPedal() + 1.1f) * CGeneral::GetRandomNumberInRange(1.0f, 3.0f) > fDoExhaustLimitCar)
        {
            float fSpeed = m_vecMoveSpeed.Magnitude();
            float alpha = MAX(0.0f, 0.25f - fSpeed * 0.5f);
            float life = MAX(0.0f, 0.2f - fSpeed * 0.5f);

            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, alpha, 0.2f, 1.0f, life);

            for (int i = 0; i < 2; i++)
            {
                if (inWater1)
                {
                    fxMults.m_alpha = alpha * 0.5f;
                    fxMults.m_size = 0.6f;
                    g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision,
                                                    FX_LIGHT_MULT_LIMIT, false);
                }
                else
                    g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision,
                                                    FX_LIGHT_MULT_LIMIT, false);

                if (bDoubleExhausts)
                {
                    if (inWater2)
                    {
                        fxMults.m_alpha = alpha * 0.5f;
                        fxMults.m_size = 0.6f;
                        g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                        m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                    else
                        g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                        m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                }

                if (GetGasPedal() > fDoExtraGasCar && m_nCurrentGear < 3)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                    {
                        if (inWater1)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                            m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos1, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                            m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                    else if (bDoubleExhausts)
                    {
                        if (inWater2)
                        {
                            fxMults.m_alpha = alpha * 0.5f;
                            fxMults.m_size = 0.6f;
                            g_fx.m_fxSysBubble->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                            m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                        }
                        else
                            g_fx.m_fxSysSmoke2->AddParticle(&pos2, &prtVel, 0.0f, &fxMults, FX_NO_ZROT,
                                                            m_lightingFromCollision, FX_LIGHT_MULT_LIMIT, false);
                    }
                }
            }
        }
    }
}

// a spinning wheel's smoke, a 25 fps frame (#4956): PC's one particle a frame
#define TYRE_SMOKE_PUFFS_PER_FRAME 1

// Matched (ch15, 2026-11-13) from the 24-byte draft. Two things:
// - The three colour stores of the WS_SPINNING case were each one place late (ch13's and tri's notes). The scheduler
//   issues two nodes a cycle at most, and here `fstp vel.z` shared its cycle with the GetRandomNumberInRange call, so
//   `fst m_blue` came a cycle later, behind `mov edx, m_lightingFromCollision`. One more pseudo-instruction ahead of
//   the fstp fills that cycle, the call moves to the next and takes the fst with it: brackets round vel.z's whole
//   right-hand side leave it (docs/symptoms/2026-11-13-0932-stores-after-a-call-*). Android's `+ 0.0f` is back in, as it
//   adds nothing either way.
// - `fSusRatio >= 1.0f` reads its 1.0f from 871d94, a constant of this file between HEADER_CONST_50 and
//   PLANE_STALL_ANGLE, where the function's other 1.0f come from the shared literal: VEHICLE_BILLS_EXTENSION_LIMIT above.
// SecuROM patched its first six bytes (tools/securom/rewritten.csv), and cl's bytes are the compact exe's there too.
// PC differs from Android in: the distance test is `distSqr > 64.0f || !pPlayerVehicle`; the spark test is
// `fSpeed > 0.1f || nWheelState == WS_SPINNING`; 2.5f is added to the spark velocity's z in each arm and sparkDir is a
// plain copy of it; the slow spark velocity is GetForward() * GetGasPedal() * -12.0f (the out-of-line vector-by-float
// twice); the type tests take BIKE before QUADBIKE; the particle count is MAX(1, ...).
// The type tests are an (RV) form: libGTASA's columns put QUADBIKE first, as Android's text has it, but cl 13 emits an
// `||` of two tests in the order they're written, and PC's code compares BIKE first at all three (QUADBIKE first is 2
// bytes off at each: +999, +704, +4ce), so PC's text had BIKE first (fmv, #3403)
uint32 CVehicle::AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed,
                                         CColPoint *pColPoint, CVector *pVecPos, float fOutsideVec, int32 nWheelIndex,
                                         uint32 nSkidmarkType, bool *pBloody, uint32 nOptionFlags)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    if (m_nFlags.bOffscreen)
        return 0;

    CVector vec = TheCamera.GetPosition() - GetPosition();
    float distSqr = vec.MagnitudeSqr();
    if (distSqr > 625.0f && !m_nVehicleFlags.bAlwaysSkidMarks)
        return 0;

    bool8 doRubberParticles = true;
    if (distSqr > 400.0f)
    {
        if ((FX_FRAME_COUNTER + GetModelIndex()) & 3)
            doRubberParticles = false;
    }
    else if (distSqr > 64.0f || !pPlayerVehicle)
    {
        if ((FX_FRAME_COUNTER + GetModelIndex()) & 1)
            doRubberParticles = false;
    }

    if (fSusRatio >= VEHICLE_BILLS_EXTENSION_LIMIT)
        return 0;

    bool8 wheelInWater = false;
    if (g_surfaceInfos.IsWater(pColPoint->GetSurfaceTypeB()))
        wheelInWater = true;
    else if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(pVecPos->x, pVecPos->y, pVecPos->z, &waterLevel, true, NULL))
        {
            if (waterLevel >= pVecPos->z)
                wheelInWater = true;
        }
    }

    bool bProduceWheelDrops = fSpeed < 1.0f;

    if (nWheelStatus == DT_WHEEL_BURST && (fSpeed > 0.1f || nWheelState == WS_SPINNING) &&
        g_surfaceInfos.GetFrictionEffect(pColPoint->GetSurfaceTypeB()) == FRICTION_FX_SPARKS)
    {
        CVector sparkVel = m_vecMoveSpeed * -50.0f;
        sparkVel.z += 2.5f;
        float numParticles = fSpeed * 32.0f;
        if (nWheelState == WS_SPINNING && fSpeed < 0.2f)
        {
            sparkVel = GetMatrix().GetForward() * GetGasPedal() * -12.0f;
            sparkVel.z += 2.5f;
            numParticles = 10.0f;
        }
        CVector sparkDir = sparkVel;
        float sparkSpeed = sparkDir.NormaliseAndMag();
        g_fx.AddSparks(*pVecPos, sparkDir, sparkSpeed, (int32)numParticles, m_vecMoveSpeed, true, 0.1f, 0.3f);
        AudioEngine.ReportCollision(this, FindPlayerPed(0), pColPoint->GetSurfaceTypeA(),
                                    pColPoint->GetSurfaceTypeB(), *pVecPos, NULL, 1.0f, 1.0f, false, true);
    }

    MakeDirty(*pColPoint);

    switch (nWheelState)
    {
    case WS_SPINNING:
        if (AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, true, wheelInWater) && doRubberParticles)
            // A fix of PC's own frame-rate dependence (#4956): a spinning wheel's smoke, one particle a frame in PC
            // (a burnout's Infernus gave 50 a second at 25 fps, 240 at 120), as many a second as at 25 fps here
            for (int32 puffs = FxParticlesThisFrame(TYRE_SMOKE_PUFFS_PER_FRAME, RandomSeed); puffs > 0; puffs--)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 1.0f, 1.0f, 0.5f);
            if (m_vecMoveSpeed.Magnitude() > 0.15f)
            {
                fxMults.m_alpha = 0.3f;
                fxMults.m_size = 0.5f;
            }
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
                fxMults.m_size *= 0.5f;
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
            }
            float absGasPedal = CMaths::Abs(m_fGasPedal);
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, m_vecMoveSpeed.x * absGasPedal * -30.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, m_vecMoveSpeed.y * absGasPedal * -30.0f);
            // the macro's inner pair of brackets keeps the two factors apart, and its outer pair leaves the
            // pseudo-instruction that puts the three colour stores below a cycle ahead of the integer instructions they
            // share cycles with
            vel.z = UNK_MACRO_6DE880(0.0f, 0.8f);
            fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
            fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
            g_fx.m_fxSysSmoke2->AddParticle(pVecPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, m_lightingFromCollision,
                                            FX_LIGHT_MULT_LIMIT, false);
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    case WS_SKIDDING:
        if (nOptionFlags & WHEEL_PARTICLES_NO_SKID)
            break;
        if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) &&
            doRubberParticles)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
            RwV3d vel = {0.0f, 0.0f, 0.5f};
            float particlesPerMeter = 2.0f;
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
            {
                fxMults.m_size *= 0.5f;
                particlesPerMeter = 3.0f;
            }
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
                particlesPerMeter = 3.0f;
            }
            CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
            // A fix of PC's own frame-rate dependence (#4956): PC adds particlesPerMeter of this frame's travel, at
            // least one a frame, so a skid below 12-25 m/s gave as many a second as there were frames. Here it's
            // PC's count for a 25 fps frame's travel, shared out by the game clock (fx.cpp)
            int32 numParticles = FxParticlesThisFrameAlong(particlesPerMeter, m_vecMoveSpeed, RandomSeed);
            for (int32 i = 0; i < numParticles; i++)
            {
                fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, FX_NO_ZROT, m_lightingFromCollision,
                                                FX_LIGHT_MULT_LIMIT, false);
            }
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    case WS_LOCKED:
        if (fSpeed > 0.03f && AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater) &&
            doRubberParticles)
        {
            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, 0.5f, 0.7f, 1.0f, 0.3f);
            RwV3d vel = {0.0f, 0.0f, 0.5f};
            float particlesPerMeter = 2.0f;
            int32 vehicleType = GetVehicleType();
            if (vehicleType == VEHICLE_TYPE_BIKE || vehicleType == VEHICLE_TYPE_QUADBIKE)
            {
                fxMults.m_size *= 0.5f;
                particlesPerMeter = 3.0f;
            }
            else if (vehicleType == VEHICLE_TYPE_BMX)
            {
                fxMults.m_size *= 0.2f;
                fxMults.m_life *= 0.3f;
                particlesPerMeter = 3.0f;
            }
            CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
            // A fix of PC's own frame-rate dependence (#4956): PC adds particlesPerMeter of this frame's travel, at
            // least one a frame, so a skid below 12-25 m/s gave as many a second as there were frames. Here it's
            // PC's count for a 25 fps frame's travel, shared out by the game clock (fx.cpp)
            int32 numParticles = FxParticlesThisFrameAlong(particlesPerMeter, m_vecMoveSpeed, RandomSeed);
            for (int32 i = 0; i < numParticles; i++)
            {
                fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.5f, 1.0f);
                fxMults.m_red = fxMults.m_green = fxMults.m_blue * 0.9f;
                CVector pos = *pVecPos - moveVec * (1.0f - (float)i / (float)numParticles);
                g_fx.m_fxSysSmoke2->AddParticle(&pos, &vel, 0.3f, &fxMults, FX_NO_ZROT, m_lightingFromCollision,
                                                FX_LIGHT_MULT_LIMIT, false);
            }
        }
        if (nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    default:
        if (fSpeed > 0.03f)
            AddWheelDirtAndWater(*pColPoint, bProduceWheelDrops, false, wheelInWater);
        if (((m_nVehicleFlags.bAlwaysSkidMarks && (nWheelIndex & 1) && m_vecMoveSpeed.Magnitude2D() > 0.04f) ||
             *pBloody || (nOptionFlags & WHEEL_PARTICLES_MORE_SKIDMARKS)) &&
            nWheelStatus != DT_WHEEL_BURST)
        {
            CVector wheelPos = *pVecPos;
            if (GetModelIndex() == MODEL_QUAD)
            {
                if (nWheelIndex < 2)
                    wheelPos += GetMatrix().GetRight() * 0.15f;
                else
                    wheelPos -= GetMatrix().GetRight() * 0.15f;
            }
            if (!wheelInWater)
                CSkidmarks::RegisterOne((u_native)this + nWheelIndex, wheelPos, GetMatrix().GetForward().x,
                                        GetMatrix().GetForward().y, (eSkidmarkType)nSkidmarkType, pBloody,
                                        FindWheelWidth(nWheelIndex & 1));
        }
        break;
    }
    return 0;
}

bool CVehicle::GetSpecialColModel()
{
    int32 i;

    if (m_nSpecialColModel > -1 && m_aSpecialColVehicle[m_nSpecialColModel] == this)
        return true;

    for (i = 0; i < NUM_SPECIAL_COL_MODELS; i++)
    {
        if (m_aSpecialColVehicle[i] == NULL)
        {
            m_nSpecialColModel = i;
            m_nPhysicalFlags.bUsingSpecialColModel = true;
            m_aSpecialColVehicle[i] = this;
            RegisterReference((CEntity **)&m_aSpecialColVehicle[i]);
            CCollision::RemoveTrianglePlanes(&m_aSpecialColModel[i]);
            if (m_aSpecialColModel[i].GetCollisionData() == NULL)
                m_aSpecialColModel[i].AllocateData();
            m_aSpecialColModel[i] = CModelInfo::GetColModel(m_nModelIndex);
            m_aSpecialHydraulicData[i].fJackedUpper = 100.0f;
            m_aSpecialHydraulicData[i].aScriptControl[FRONT_LEFT_WHEEL] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[REAR_LEFT_WHEEL] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[FRONT_RIGHT_WHEEL] = 0.0f;
            m_aSpecialHydraulicData[i].aScriptControl[REAR_RIGHT_WHEEL] = 0.0f;
            return true;
        }
    }
    return false;
}

// Fix from SilentPatch (MIT, by Silent, contributed by Wesser, improved by B1ack_Wh1te), for ProcessDrivingAnims's
// radio animation: it keeps only the head and the right arm and hand, so the rest of the driver stays in his driving
// animation (low cars, trucks, the pro driving animations), and on a boat that's driven standing it isn't partial
// (added to the standing animation), so the hand doesn't reach as far for the knob
static void KeepRadioAnimRightHandOnly(RpClump *pClump, CAnimBlendAssociation *pAnimRadio, bool bNotPartial)
{
    for (int32 i = 0; i < RPANIMBLENDCLUMPDATAPTR(pClump)->GetNumberOfBones(); i++)
    {
        CAnimBlendNode *pNode = pAnimRadio->GetNode(i);
        CAnimBlendSequence *pSequence = pNode->GetSequence();
        if (pSequence == NULL || !pSequence->HasBoneTag())
            continue;

        switch (pSequence->GetBoneTag())
        {
        case BONETAG_HEAD:
        case BONETAG_R_CLAVICLE:
        case BONETAG_R_UPPERARM:
        case BONETAG_R_FOREARM:
        case BONETAG_R_HAND:
        case BONETAG_R_FINGERS:
        case BONETAG_R_FINGER01:
        case BONETAG_R_BREAST:
            break;
        default:
            pNode->SetSequence(NULL);
            break;
        }
    }

    if (bNotPartial)
        pAnimRadio->ClearFlag(ABA_FLAG_ISPARTIAL);
}

// PC's has three driving skill levels (bad below 50, standard below 100, pro), where Android's has two
void CVehicle::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (m_nFlags.bOffscreen)
        return;

    if (!pPed->IsPlayer())
        return;

    CAnimBlendAssociation *pAnimRadio =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_RADIO);
    // Fix from SilentPatch (MIT, by Silent, contributed by Wesser, improved by B1ack_Wh1te): no radio animation in the
    // Kart, where the driver has no radio to reach for, and elsewhere it moves only the right arm and the head
    // (KeepRadioAnimRightHandOnly). PC played the whole body's animation, made for an ordinary car's seat, in any
    if (playRadioAnim)
    {
        if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_SIT_KART))
        {
            pAnimRadio = NULL;
        }
        else
        {
            pAnimRadio =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CAR_RADIO, 4.0f);
            if (pAnimRadio)
                KeepRadioAnimRightHandOnly(
                    (RpClump *)pPed->m_pRwObject, pAnimRadio,
                    RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_BOAT_DRIVE) != NULL);
        }
    }

    if (pAnimRadio)
        return;

    float vehSpeed = m_vecMoveSpeed.Magnitude();

    AnimationId *pAnimIds;
    if (m_nVehicleFlags.bLowVehicle)
        pAnimIds = aDriveAnimIdsLow;
    else if (GetBaseVehicleType() == VEHICLE_TYPE_BOAT && !(pHandling->mFlags & MF_SIT_IN_BOAT))
        pAnimIds = aDriveAnimIdsBoat;
    else if (CVehicleAnimGroupData::UseKartDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsKart;
    else if (CVehicleAnimGroupData::UseTruckDriveAnims(pHandling->AnimGroup))
        pAnimIds = aDriveAnimIdsTruck;
    else if (CStats::GetStatValue(DRIVING_SKILL) >= 100.0f)
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsPro;
        else
            pAnimIds = aDriveAnimIdsProSlow;
    }
    else if (CStats::GetStatValue(DRIVING_SKILL) >= 50.0f)
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsStd;
        else
            pAnimIds = aDriveAnimIdsStdSlow;
    }
    else
    {
        if (vehSpeed > 0.4f)
            pAnimIds = aDriveAnimIdsBad;
        else
            pAnimIds = aDriveAnimIdsBadSlow;
    }

    CAnimBlendAssociation *pAnimDrive;
    CAnimBlendAssociation *pAnimLeft;
    CAnimBlendAssociation *pAnimRight;
    CAnimBlendAssociation *pAnimRev;
    CAnimBlendAssociation *pAnimDriveBy;
    float fBlendAmount;

    pAnimDrive = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[0]);
    pAnimLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[1]);
    pAnimRight = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[2]);
    pAnimRev = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnimIds[3]);

    if (pAnimDrive == NULL)
    {
        if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_SIT))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[0], 4.0f);
        return;
    }

    if (pAnimDrive->GetBlendAmount() < 1.0f)
        return;

    if (pAnimRev && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
        TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
        pAnimRev->SetBlendDelta(-1000.0f);

    pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_LEFT_LO);
    if (pAnimDriveBy == NULL)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CAR_DRIVEBY_RIGHT_LO);

    if (!m_nVehicleFlags.bLowVehicle && m_fGasPedal < 0.0f && !pAnimDriveBy && GetVehicleAppearance() != APR_HELI &&
        GetVehicleAppearance() != APR_PLANE)
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
            TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking == LOOKING_LEFT)
            return;

        if (pAnimRev == NULL || (pAnimRev->GetBlendAmount() < 1.0f && pAnimRev->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[3], 4.0f);
    }
    else
    {
        if (m_fSteerAngle == 0.0f || pAnimDriveBy)
        {
            if (pAnimLeft)
                pAnimLeft->SetBlendDelta(-4.0f);
            if (pAnimRight)
                pAnimRight->SetBlendDelta(-4.0f);
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else if (m_fSteerAngle > 0.0f)
        {
            fBlendAmount = m_fSteerAngle / 0.61f;
            if (fBlendAmount < 0.0f)
                fBlendAmount = 0.0f;
            else if (fBlendAmount > 1.0f)
                fBlendAmount = 1.0f;
            if (pAnimRight)
            {
                pAnimRight->SetBlendAmount(0.0f);
                pAnimRight->SetBlendDelta(0.0f);
            }
            if (pAnimLeft == NULL)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[1], 4.0f);
            else
            {
                pAnimLeft->SetBlendAmount(fBlendAmount);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
        else
        {
            fBlendAmount = m_fSteerAngle / -0.61f;
            if (fBlendAmount < 0.0f)
                fBlendAmount = 0.0f;
            else if (fBlendAmount > 1.0f)
                fBlendAmount = 1.0f;
            if (pAnimLeft)
            {
                pAnimLeft->SetBlendAmount(0.0f);
                pAnimLeft->SetBlendDelta(0.0f);
            }
            if (pAnimRight == NULL)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, pAnimIds[2], 4.0f);
            else
            {
                pAnimRight->SetBlendAmount(fBlendAmount);
                pAnimRight->SetBlendDelta(0.0f);
            }
            if (pAnimRev)
                pAnimRev->SetBlendDelta(-4.0f);
        }
    }
}

void CVehicle::SetGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags |= nGettingIn;
}

void CVehicle::SetGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags |= nGettingOut;
}

void CVehicle::ClearGettingInFlags(uint8 nGettingIn)
{
    m_nGettingInFlags &= ~nGettingIn;
}

void CVehicle::ClearGettingOutFlags(uint8 nGettingOut)
{
    m_nGettingOutFlags &= ~nGettingOut;
}


void CVehicle::SetWindowOpenFlag(uint8 nDoor)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nDoor);
    if (pFrame)
        RwFrameForAllObjects(pFrame, CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTRENDERALPHA);
}

void CVehicle::ClearWindowOpenFlag(uint8 nDoor)
{
    RwFrame *pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nDoor);
    if (pFrame)
        RwFrameForAllObjects(pFrame, CVehicleModelInfo::ClearAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTRENDERALPHA);
}

int32 CVehicle::AddVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);
    int32 replacing = -1;

    if (!SetVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId(), replacing))
    {
        int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
        int32 id = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
        {
            replacing = GetReplacementUpgrade(id);
            AddReplacementUpgrade(modelId, id);
            if (id == 2)
            {
                CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                m_wheelScale = pVehicleModelInfo->m_wheelScale;
                AddReplacementUpgrade(modelId, CAR_WHEEL_LF);
                AddReplacementUpgrade(modelId, CAR_WHEEL_RR);
                AddReplacementUpgrade(modelId, CAR_WHEEL_LR);
                if (GetVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CAutomobile *pCar = (CAutomobile *)this;
                    if (modelId == MI_OFFROAD_WHEEL)
                        pCar->hFlagsLocal |= HF_OFFROAD_ABILITIES;
                    else if (!(pCar->pHandling->hFlags & HF_OFFROAD_ABILITIES))
                        pCar->hFlagsLocal &= ~HF_OFFROAD_ABILITIES;
                }
            }
        }
        else
        {
            replacing = GetUpgrade(id);
            AddUpgrade(modelId, id);
        }
        if (modelId2 != -1)
        {
            pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId2);
            id = pUpgradeInfo->GetUpgradeId();
            if (pUpgradeInfo->GetIsReplacementUpgrade())
                AddReplacementUpgrade(modelId2, id);
            else
                AddUpgrade(modelId2, id);
        }
    }

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        if (m_upgrades[i] == replacing)
            m_upgrades[i] = -1;
        if (m_upgrades[i] == -1)
        {
            m_upgrades[i] = modelId;
            modelId = -1;
        }
    }
    return replacing;
}

void CVehicle::RemoveVehicleUpgrade(int32 modelId)
{
    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId);

    if (ClearVehicleUpgradeFlags(modelId, pUpgradeInfo->GetUpgradeId()))
        return;

    int32 modelId2 = CVehicleModelInfo::ms_linkedUpgrades.FindOtherUpgrade(modelId);
    int32 id = pUpgradeInfo->GetUpgradeId();
    if (pUpgradeInfo->GetIsReplacementUpgrade())
    {
        RemoveReplacementUpgrade(id);
        if (id == CAR_WHEEL_RF)
        {
            m_wheelScale = 1.0f;
            RemoveReplacementUpgrade(CAR_WHEEL_LF);
            RemoveReplacementUpgrade(CAR_WHEEL_RR);
            RemoveReplacementUpgrade(CAR_WHEEL_LR);
        }
    }
    else
        RemoveUpgrade(id);
    if (modelId2 != -1)
    {
        pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(modelId2);
        id = pUpgradeInfo->GetUpgradeId();
        if (pUpgradeInfo->GetIsReplacementUpgrade())
            RemoveReplacementUpgrade(id);
        else
            RemoveUpgrade(id);
    }

    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        if (m_upgrades[i] == modelId)
            m_upgrades[i] = -1;
    }
}

bool CVehicle::SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32 &replacing)
{
    if (upgrade == VEH_UPGRADE_HYDRAULICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            replacing = modelId;
        hFlagsLocal |= HF_HYDRAULICS_INSTALLED;
        m_nNoOfStaticFrames = 0;
        m_vecMoveSpeed.z = 0.0f;
        return true;
    }
    if (upgrade == VEH_UPGRADE_STEREO)
    {
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == 0 && !m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 1)
                return true;
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 0)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 1;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 2)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 0;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = true;
        }
        else
            replacing = modelId;
        return true;
    }
    if (upgrade == VEH_UPGRADE_NITRO && GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        int8 nBoosts = NITRO_BOOSTS_SMALL;
        if (modelId == MI_NITRO_BOTTLE_LARGE)
            nBoosts = NITRO_BOOSTS_LARGE;
        else if (modelId == MI_NITRO_BOTTLE_DOUBLE)
            nBoosts = NITRO_BOOSTS_DOUBLE;
        if (hFlagsLocal & HF_NOS_INSTALLED)
            replacing = MI_NITRO_BOTTLE_SMALL;
        ((CAutomobile *)this)->NitrousControl(nBoosts);
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
        if (pUpgradeDesc->parentCompId < 0)
            return true;
    }
    return false;
}

bool CVehicle::ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade)
{
    if (upgrade == VEH_UPGRADE_HYDRAULICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED && m_nSpecialColModel > -1)
        {
            m_aSpecialColVehicle[m_nSpecialColModel] = NULL;
            m_nSpecialColModel = -1;
            SetupSuspensionLines();
            m_nNoOfStaticFrames = 0;
            m_vecMoveSpeed.z = 0.02f;
        }
        hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
        return true;
    }
    if (upgrade == VEH_UPGRADE_STEREO)
    {
        if (m_VehicleAudioEntity.m_VehicleAudioSetting.RadioType == 0 && m_nVehicleFlags.bUpgradedStereo)
        {
            if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 0)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 2;
            else if (m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting == 1)
                m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting = 0;

            AudioEngine.SetRadioBassSetting(m_VehicleAudioEntity.m_VehicleAudioSetting.BassSetting);
            m_nVehicleFlags.bUpgradedStereo = false;
        }
        return true;
    }
    if (upgrade == VEH_UPGRADE_NITRO && GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        ((CAutomobile *)this)->NitrousControl(-1);
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_NITRO);
        if (pUpgradeDesc->parentCompId < 0)
            return true;
    }
    return false;
}

RpAtomic *RemoveUpgradeCB(RpAtomic *pAtomic, void *data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if ((uint32)(u_native)data == upgrade && !pUpgradeInfo->GetIsReplacementUpgrade())
        {
            CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
            RpAtomicDestroy(pAtomic);
            RwFrameDestroy(pFrame);
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pAtomic;
}

RpAtomic *FindUpgradeCB(RpAtomic *pAtomic, void *data)
{
    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE)
    {
        RwObjectIdAssoc *pAssoc = (RwObjectIdAssoc *)data;
        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CVisibilityPlugins::GetModelInfo(pAtomic);
        int32 upgrade = pUpgradeInfo->GetUpgradeId();
        if (pAssoc->id == upgrade)
        {
            pAssoc->pObject = (RwObject *)pAtomic;
            return NULL;
        }
    }
    return pAtomic;
}

RwObject *RemoveObjectsCB(RwObject *pObject, void *pData)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pObject;
        *(int32 *)pData = CVisibilityPlugins::GetAtomicId(pAtomic);
        if (!(*(int32 *)pData & VEHICLE_ATOMIC_UPGRADE))
        {
            CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
            RpAtomicDestroy(pAtomic);
            if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0)
                RwFrameDestroy(pFrame);
            if (pModel)
                pModel->RemoveRef();
        }
    }
    return pObject;
}

RwFrame *RemoveObjectsCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllObjects(pFrame, RemoveObjectsCB, pData);
    RwFrameForAllChildren(pFrame, RemoveObjectsCB, pData);
    return pFrame;
}

RwObject *CopyObjectsCB(RwObject *pObject, void *pData)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = RpAtomicClone((RpAtomic *)pObject);
        RwFrame *pFrame = (RwFrame *)pData;
        RpClumpAddAtomic(gpClumpToAddTo, pAtomic);
        RpAtomicSetFrame(pAtomic, pFrame);
    }
    return pObject;
}

RwObject *FindReplacementUpgradeCB(RwObject *pObject, void *data)
{
    if (RwObjectGetType(pObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pObject;
        if (!(CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UPGRADE))
        {
            RwObjectIdAssoc *pAssoc = (RwObjectIdAssoc *)data;

            if (CVisibilityPlugins::GetModelInfoIndex(pAtomic) != -1)
            {
                pAssoc->pObject = pObject;
                return NULL;
            }
        }
    }
    return pObject;
}

RpAtomic *RemoveAllUpgradesCB(RpAtomic *pAtomic, void *pData)
{
    CBaseModelInfo *pModel = CVisibilityPlugins::GetModelInfo(pAtomic);
    if (pModel)
    {
        RpClumpRemoveAtomic(RpAtomicGetClump(pAtomic), pAtomic);
        RpAtomicDestroy(pAtomic);
        pModel->RemoveRef();
    }
    return pAtomic;
}

RpAtomic *CVehicle::CreateUpgradeAtomic(CBaseModelInfo *pUpgradeModel, const UpgradePosnDesc *pUpgradeDesc,
                                        RwFrame *pParentFrame, bool bDamaged)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    RpAtomic *pAtomic = (RpAtomic *)pUpgradeModel->CreateInstance();
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    pUpgradeDesc->quat.Get(pMatrix);
    pMatrix->pos = *(const RwV3d *)&pUpgradeDesc->posn;
    RwMatrixUpdate(pMatrix);
    RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
    RwFrameAddChild(pParentFrame, pFrame);
    pUpgradeModel->AddRef();
    if (!bDamaged)
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_OK);
    else
        CVisibilityPlugins::SetAtomicId(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_UPGRADE);
    CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DONTCULL);
    bool hasAlpha = false;
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), CVehicleModelInfo::HasAlphaMaterialCB, &hasAlpha);
    if (hasAlpha)
    {
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_ALPHA);
    }
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddUpgrade(int32 modelId, int32 upgrade)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CBaseModelInfo *pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    UpgradePosnDesc *pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor((VehicleUpgradePosn)upgrade);
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, pUpgradeDesc->parentCompId);

    RemoveUpgrade(upgrade);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, false);

    if (pUpgradeDesc->parentCompId == 1)
        return;

    if (upgrade == VEH_UPGRADE_BONNET &&
        pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_LEFT &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_LEFT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_BONNET_RIGHT &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_BONNET_RIGHT_DAMAGED);
    else if (upgrade == VEH_UPGRADE_SPOILER &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_SPOILER_DAMAGED);
    else if (upgrade == VEH_UPGRADE_FRONTLIGHTS &&
             pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED).parentCompId != -1)
        pUpgradeDesc = &pModelInfo->GetUpgradeDescriptor(VEH_UPGRADE_FRONTLIGHTS_DAMAGED);
    CreateUpgradeAtomic(pUpgradeModel, pUpgradeDesc, pParentFrame, true);

    if (pParentFrame)
        SetComponentVisibility(pParentFrame, 1);

    CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(
        (RpClump *)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->nCarplateDesign);
}

void CVehicle::RemoveUpgrade(int32 upgrade)
{
    RpClumpForAllAtomics((RpClump *)m_pRwObject, RemoveUpgradeCB, (void *)upgrade);
}

int32 CVehicle::GetUpgrade(int32 upgrade)
{
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = upgrade;
    upgradeAssoc.pObject = NULL;
    RpClumpForAllAtomics((RpClump *)m_pRwObject, FindUpgradeCB, &upgradeAssoc);
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((RpAtomic *)upgradeAssoc.pObject);
    switch (upgrade)
    {
    case VEH_UPGRADE_HYDRAULICS:
        if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
            return MI_HYDRAULICS;
        break;
    case VEH_UPGRADE_STEREO:
        if (m_nVehicleFlags.bUpgradedStereo)
            return MI_STEREO_UPGRADE;
        break;
    case VEH_UPGRADE_NITRO:
        if (hFlagsLocal & HF_NOS_INSTALLED)
            return MI_NITRO_BOTTLE_SMALL;
        break;
    }
    return -1;
}

RpAtomic *CVehicle::CreateReplacementAtomic(CBaseModelInfo *pUpgradeModel, RwFrame *pParentFrame, int32 flags,
                                            bool bDamaged, bool bCreateFrame)
{
    if (bDamaged)
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
    RpAtomic *pAtomic = (RpAtomic *)pUpgradeModel->CreateInstance();
    pUpgradeModel->AddRef();
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
    if (bCreateFrame)
    {
        RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
        RwMatrixSetIdentityMacro(pMatrix);
        RwMatrixUpdate(pMatrix);
        CVisibilityPlugins::SetFrameHierarchyId(pFrame, 0);
        RwFrameAddChild(pParentFrame, pFrame);
    }
    else
    {
        RpAtomicSetFrame(pAtomic, pParentFrame);
        RwFrameDestroy(pFrame);
    }
    CVisibilityPlugins::SetAtomicId(pAtomic, flags & ~VEHICLE_ATOMIC_MASK);
    if (bDamaged)
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    else
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);
    bool hasAlpha = false;
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), CVehicleModelInfo::HasAlphaMaterialCB, &hasAlpha);
    if (hasAlpha)
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    CVehicleModelInfo::SetRenderPipelinesCB(pAtomic, NULL);
    CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    return pAtomic;
}

void CVehicle::AddReplacementUpgrade(int32 modelId, int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CBaseModelInfo *pUpgradeModel = CModelInfo::GetModelInfo(modelId);
    CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, false);
    if (component == CAR_EXHAUST)
    {
        if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
        {
            RpAtomic *pExtraAtomic = CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, false, true);
            RwFrame *pFrame = RpAtomicGetFrame(pExtraAtomic);
            RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
            float xOffset = RwFrameGetMatrix(pParentFrame)->pos.x;
            pMatrix->pos.x = xOffset * -2.0f;
            RwMatrixUpdate(pMatrix);
        }
    }
    else if (component == CAR_BUMPFRONT || component == CAR_BUMPREAR)  // the number plates
    {
        CVehicleModelInfo *pVehicleModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
        CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(
            (RpClump *)m_pRwObject, pVehicleModelInfo->GetCustomPlateMaterial(), pVehicleModelInfo->nCarplateDesign);
    }
    if (pUpgradeModel->AsDamageAtomicModelInfoPtr())
    {
        CreateReplacementAtomic(pUpgradeModel, pParentFrame, flags, true, false);
        if (pParentFrame)
            SetComponentVisibility(pParentFrame, VEHICLE_ATOMIC_OK);
    }
}

void CVehicle::RemoveReplacementUpgrade(int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    int32 flags = 0;
    RemoveObjectsCB(pParentFrame, &flags);
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    RwFrame *pOrigFrame = CClumpModelInfo::GetFrameFromId(pModelInfo->GetClump(), component);
    gpClumpToAddTo = (RpClump *)m_pRwObject;
    RwFrameForAllObjects(pOrigFrame, CopyObjectsCB, pParentFrame);
}

int32 CVehicle::GetReplacementUpgrade(int32 component)
{
    RwFrame *pParentFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, component);
    RwObjectIdAssoc upgradeAssoc;
    upgradeAssoc.id = component;
    upgradeAssoc.pObject = NULL;
    RwFrameForAllObjects(pParentFrame, FindReplacementUpgradeCB, &upgradeAssoc);
    if (upgradeAssoc.pObject)
        return CVisibilityPlugins::GetModelInfoIndex((RpAtomic *)upgradeAssoc.pObject);
    return -1;
}

void CVehicle::RemoveAllUpgrades()
{
    RpClumpForAllAtomics((RpClump *)m_pRwObject, RemoveAllUpgradesCB, NULL);
    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
        m_upgrades[i] = -1;
}

void CVehicle::SetupUpgradesAfterLoad()
{
    for (int32 i = 0; i < NUM_VEHICLE_UPGRADES; i++)
    {
        int16 upgrade = m_upgrades[i];
        if (upgrade != -1)
        {
            m_upgrades[i] = -1;
            AddVehicleUpgrade(upgrade);
        }
    }
}

int32 CVehicle::GetSpareHasslePosId()
{
    int32 maxSlots = 0;
    if (GetVehicleType() == VEHICLE_TYPE_CAR)
        maxSlots = 6;
    else if (GetVehicleType() == VEHICLE_TYPE_BIKE || GetVehicleType() == VEHICLE_TYPE_BMX ||
             GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        maxSlots = 2;
    for (int32 i = 0; i < maxSlots; i++)
    {
        uint8 testBits = 1 << i;
        uint8 res = m_hassleStatus & testBits;
        if (!res)
            return i;
    }
    return -1;
}

void CVehicle::SetHasslePosId(int32 posId, bool used)
{
    if (used)
        m_hassleStatus |= 1 << posId;
    else
        m_hassleStatus ^= 1 << posId;
}

void CVehicle::InitWinch(Int32 ArgWinchType)
{
    WinchType = ArgWinchType;
}

void CVehicle::UpdateWinch()
{
    if (WinchType == WINCHTYPE_NONE)
        return;

    u_native RopeID = (u_native)this + VEHICLE_ROPE_ID_OFFSET;
    UInt32 FixedAtNode = 0;

    float RopeZOffset;
    if (WinchType == WINCHTYPE_RCHELI)
        RopeZOffset = -0.2f;
    else
        RopeZOffset = -0.6f;

    Int32 RopeIndex = CRopes::FindRope(RopeID);
    if (RopeIndex >= 0)
    {
        RopeZOffset += CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                       (float)((Int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f)) *
                           CRopes::aRopes[RopeIndex].m_SegmentLength;
        FixedAtNode = (UInt32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f);
    }
    CVector RopeBase = GetMatrix() * CVector(0.0f, 0.0f, RopeZOffset);
    CRopes::RegisterRope(RopeID, WinchType, RopeBase, false, FixedAtNode, true, this, 20000);
}

void CVehicle::RemoveWinch()
{
    // the original passes this + 29 vehicles, not the winch's rope ID
    Int32 RopeIndex = CRopes::FindRope((u_native)(this + VEHICLE_ROPE_ID_OFFSET));
    if (RopeIndex >= 0)
        CRopes::aRopes[RopeIndex].Remove();
    WinchType = WINCHTYPE_NONE;
}

void CVehicle::ReleasePickedUpEntityWithWinch()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + VEHICLE_ROPE_ID_OFFSET);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;
    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}

// Android's, between ReleasePickedUpEntityWithWinch and QueryPickedUpEntityWithWinch: with the index in a local, cl
// jumps to CRope::PickUpObject with the caller's argument left in place
void CVehicle::PickUpEntityWithWinch(CEntity *pToBePickedUp)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + VEHICLE_ROPE_ID_OFFSET);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;
    CRopes::aRopes[RopeIndex].PickUpObject(pToBePickedUp);
}

CPhysical *CVehicle::QueryPickedUpEntityWithWinch()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + VEHICLE_ROPE_ID_OFFSET);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return NULL;
    return CRopes::aRopes[RopeIndex].m_pWinchCarriedObject;
}

float CVehicle::GetRopeHeightForHeli()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + VEHICLE_ROPE_ID_OFFSET);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return 0.0f;
    return CRopes::aRopes[RopeIndex].m_fWinchHeight;
}

void CVehicle::SetRopeHeightForHeli(float RopeHeight)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this + VEHICLE_ROPE_ID_OFFSET);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;
    CRopes::aRopes[RopeIndex].m_fWinchHeight = RopeHeight;
}

bool CVehicle::GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y + 1.0f;
        vecResult.z = 0.0f;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    return false;
}

bool CVehicle::GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y - 1.0f;
        vecResult.z = 0.0f;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    return false;
}

// Android's UpdateTrailerLink (sub_6dfc50, called where Android calls it). The squared length and the time step's Max
// are taken into locals ahead of the test: only then does cl keep the Max on the x87 stack and multiply
// TOW_TRAILER_MAX_POS_DIFF into it there, as the original does (Android's single test leaves it nowhere to keep it).
// PC's forward test is against -0.3f (Android's -0.4f)
void CVehicle::UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

    if (m_pTowingVehicle == NULL || (GetStatus() != STATUS_TRAILER && GetStatus() != STATUS_SIMPLE_TRAILER) ||
        !GetTowHitchPos(vecTowHitchPos, true, m_pTowingVehicle) ||
        !m_pTowingVehicle->GetTowBarPos(vecTowBarPos, true, this))
    {
        BreakTowLink();
        return;
    }

    CVector vecDelta = vecTowBarPos - vecTowHitchPos;

    if (vecDelta.Magnitude() > TOW_TRAILER_MAX_POS_DIFF * CMaths::Max(CTimer::GetTimeStep(), 0.7f) ||
        DotProduct(m_pTowingVehicle->GetMatrix().GetForward(), GetMatrix().GetForward()) < -0.3f ||
        DotProduct(m_pTowingVehicle->GetMatrix().GetUp(), GetMatrix().GetUp()) < 0.0f)
    {
        BreakTowLink();
        return;
    }

    if ((m_pTowingVehicle->GetModelIndex() == MODEL_TOWTRUCK || m_pTowingVehicle->GetModelIndex() == MODEL_TRACTOR) &&
        ((CAutomobile *)m_pTowingVehicle)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= GetPosition();
    vecTowBarPos -= m_pTowingVehicle->GetPosition();

    CVector vecTowHitchVel = GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = m_pTowingVehicle->GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowBarVel - vecTowHitchVel;
    if (!bApplyFullVelocityAtHookUp && bApplyDistToSpeed)
        vecDeltaV = TOW_TRAILER_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());

    if (GetVehicleType() == VEHICLE_TYPE_TRAILER && ((CTrailer *)this)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, GetMatrix().GetUp()) * GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecTowHitchPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowHitchPos, true);
}

// Android's UpdateTractorLink (sub_6e0050, called where Android calls it). fMass's right-hand side is in parentheses:
// without them, building the force for ApplyForce, cl loads its y back from the temporary right after the z's fld,
// where the original loads it after it stores the z and pops fMass (docs/symptoms/2026-11-11-1525-*).
// NoSupportRequired inlines here and not in UpdateTrailerLink, as in the original, only with its body written as an
// if (Android's `return x == -1000.0f` weighs 81 against inlT 74 here).
void CVehicle::UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed)
{
    if (m_pVehicleBeingTowed == NULL)
        return;

    CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);
    if (!m_pVehicleBeingTowed->GetTowHitchPos(vecTowHitchPos, true, this))
        return;
    if (!GetTowBarPos(vecTowBarPos, true, m_pVehicleBeingTowed))
        return;

    CVector vecDelta = vecTowHitchPos - vecTowBarPos;

    if ((GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR) &&
        ((CAutomobile *)this)->m_nSuspensionHydraulics > TOWTRUCK_HOIST_DOWN_LIMIT - 100)
        return;

    vecTowHitchPos -= m_pVehicleBeingTowed->GetPosition();
    vecTowBarPos -= GetPosition();

    CVector vecTowHitchVel = m_pVehicleBeingTowed->GetSpeed(vecTowHitchPos);
    CVector vecTowBarVel = GetSpeed(vecTowBarPos);

    CVector vecDeltaV = vecTowHitchVel - vecTowBarVel;
    if (!bApplyFullVelocityAtHookUp)
    {
        vecDeltaV *= TOW_TRACTOR_APPLY_VEL_RATIO * (1.0f - m_fMass / (m_fMass + m_pVehicleBeingTowed->m_fMass));
        if (bApplyDistToSpeed)
            vecDeltaV = TOW_TRACTOR_APPLY_DIST_TO_VEL * vecDelta / CMaths::Max(1.0f, CTimer::GetTimeStep());
    }

    if (m_pVehicleBeingTowed->GetVehicleType() == VEHICLE_TYPE_TRAILER &&
        ((CTrailer *)m_pVehicleBeingTowed)->NoSupportRequired())
        vecDeltaV -= DotProduct(vecDeltaV, m_pVehicleBeingTowed->GetMatrix().GetUp()) *
                     m_pVehicleBeingTowed->GetMatrix().GetUp();

    CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
    CVector vecDeltaVDirn = vecDeltaV;
    vecDeltaVDirn.Normalise();
    float fMass =
        1.0f / (1.0f / m_fMass + CrossProduct(vecTowBarPos - vecCOM, vecDeltaVDirn).MagnitudeSqr() / m_fTurnMass);
    ApplyForce(vecDeltaV * fMass, vecTowBarPos, true);

    m_nNoOfStaticFrames = 0;
}

float CVehicle::FindWheelWidth(bool bRear)
{
    return 0.25f;
}

#if defined(PLATFORM_PSP)
// car_occupants (after RESA-3DS's occupant budget): the people inside a closed car past car_occupants m (times the
// camera's LOD multiplier, which a scope's zoom raises) aren't drawn, fading out over the last 6 m: through the
// windows they're a few pixels, and each is a skinned model the GE draws in several batches. Not in an open car or a
// convertible (the PSP's own list of SA's), not what the player is in, not in a cutscene
static bool PspCarIsOpen(int32 model)
{
    switch (model)
    {
    case 424: case 429: case 434: case 439: case 457: case 480: case 485: case 486: case 500: case 530: case 531:
    case 533: case 536: case 539: case 555: case 568: case 571: case 572: case 575: case 583:
        return true;  // (BF Injection, Banshee, Hotknife, Stallion, Caddy, Comet, Baggage, Dozer, Mesa, Forklift,
                      // Tractor, Feltzer, Blade, Vortex, Windsor, Bandito, Kart, Mower, Broadway, Tug)
    default:
        return false;
    }
}
unsigned int gPspOccupantsHidden;  // (the heartbeat's)

static float PspOccupantOpacity(CVehicle *pVehicle)
{
    if (pspTune.carOccupants <= 0 || CCutsceneMgr::IsCutsceneRunning() || pVehicle == FindPlayerVehicle() ||
        (pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR && pVehicle->GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK) ||
        PspCarIsOpen(pVehicle->GetModelIndex()))
        return 1.0f;
    float range = pspTune.carOccupants * TheCamera.LODDistMultiplier;
    float dist = (pVehicle->GetPosition() - TheCamera.GetPosition()).Magnitude();
    if (dist <= range - 6.0f)
        return 1.0f;
    return dist >= range ? 0.0f : (range - dist) / 6.0f;
}

static void PspRenderOccupant(CPed *pPed, float opacity)
{
    if (opacity >= 1.0f || pPed->GetRwObject() == NULL || RwObjectGetType(pPed->GetRwObject()) != rpCLUMP)
    {
        pPed->Render();
        return;
    }
    if (opacity <= 0.0f)
    {
        gPspOccupantsHidden++;
        return;
    }
    RpClump *pClump = (RpClump *)pPed->GetRwObject();
    int32 alpha = CVisibilityPlugins::GetClumpAlpha(pClump);
    CVisibilityPlugins::SetClumpAlpha(pClump, (int32)(alpha * opacity));
    pPed->Render();
    CVisibilityPlugins::SetClumpAlpha(pClump, alpha);
}
#endif

void CVehicle::RenderDriverAndPassengers()
{
#if defined(PLATFORM_PSP)
    float opacity = PspOccupantOpacity(this);
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        PspRenderOccupant(pDriver, opacity);

    for (int32 i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            PspRenderOccupant(pPassengers[i], opacity);
    }
    return;
#endif
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->Render();

    for (int32 i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->Render();
    }
}

void CVehicle::PreRenderDriverAndPassengers()
{
    if (pDriver && pDriver->DoesRenderAndPreRenderThroughVehicle())
        pDriver->PreRenderAfterTest();

    for (int32 i = 0; i < MAX_PASSENGERS; i++)
    {
        if (pPassengers[i] && pPassengers[i]->DoesRenderAndPreRenderThroughVehicle())
            pPassengers[i]->PreRenderAfterTest();
    }
}

void CVehicle::ProcessWeapons()
{
    CEntity *pTarget = NULL;

    if (m_vehicleType == VEHICLE_TYPE_PLANE && this == FindPlayerVehicle())
    {
        if (((CPlane *)this)->m_FireMissilePressedTime == 0)
            CWeaponEffects::ClearCrossHairImmediately(0);
    }

    if (m_nPhysicalFlags.bRenderScorched)
        return;

    bool bFireGun = false;
    eOrdnanceType iFireOrdnance = ORDNANCE_TYPE_NONE;

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
    {
        pTarget = GetPlaneWeaponFiringStatus(bFireGun, iFireOrdnance);
        SelectPlaneWeapon(bFireGun, iFireOrdnance);
    }
    else if (m_nVehicleFlags.bFireGun)
    {
        bFireGun = true;
        iFireOrdnance = ORDNANCE_TYPE_PRIMARY;

        if (GetModelIndex() == MODEL_HYDRA && m_SelectedWeapon == SELECTEDWEAPON_HSMISSILES)
        {
            iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
        }
    }

    switch (m_SelectedWeapon)
    {
    case SELECTEDWEAPON_GUNS:
        if (bFireGun)
        {
            FirePlaneGuns();
        }
        break;
    case SELECTEDWEAPON_BOMBS:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            PossiblyDropFreeFallBombForPlayer(iFireOrdnance, true);
        }
        break;
    case SELECTEDWEAPON_HSMISSILES:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            if (GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE)
            {
                switch (AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
                case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
                case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
                    pTarget = FindPlayerVehicle();
                    break;
                default:
                    pTarget = AutoPilot.pTargetEntity;
                    break;
                }
            }
            if (pTarget)
            {
                FireHeatSeakingMissile(pTarget, iFireOrdnance, true);
            }
        }
        break;
    case SELECTEDWEAPON_MISSILES:
        if (iFireOrdnance != ORDNANCE_TYPE_NONE)
        {
            FireUnguidedMissile(iFireOrdnance, true);
        }
        break;
    }

    FxSystem_c **pGunflashFxPtrs = NULL;
    if (m_vehicleType == VEHICLE_TYPE_HELI)
        pGunflashFxPtrs = ((CHeli *)this)->m_GunflashFxPtrs;
    else if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        pGunflashFxPtrs = ((CPlane *)this)->m_GunflashFxPtrs;

    if (pGunflashFxPtrs)
    {
        int numGuns = GetPlaneNumGuns();
        for (int i = 0; i < numGuns; i++)
        {
            if (pGunflashFxPtrs[i])
                pGunflashFxPtrs[i]->SetMatrix(GetRwMatrix());
        }
    }
}

float CVehicle::GetPlaneGunsAutoAimAngle()
{
    switch (GetModelIndex())
    {
    // the cases in the order of the angles' definitions, Hunter first (Android has it second to last)
    case MODEL_HUNTER:
        return s_HunterAutoAimAngle;
    case MODEL_SEASPAR:
        return s_SeaSparrowAutoAimAngle;
    case MODEL_RUSTLER:
        return s_MustangAutoAimAngle;
    case MODEL_HYDRA:
        return s_HarrierAutoAimAngle;
    case MODEL_TORNADO:
        return s_TornadoAutoAimAngle;
    case MODEL_MAVERICK:
        return s_MaverickAutoAimAngle;
    case MODEL_POLMAV:
        return s_PoliceMaverickAutoAimAngle;
    case MODEL_CARGOBOB:
        return s_CargoBobAutoAimAngle;
    case MODEL_RCTIGER:
        return s_RcTigerAutoAimAngle;
    case MODEL_RCBARON:
        return s_RcBaronAutoAimAngle;
    default:
        return 0.0f;
    }
}

int CVehicle::GetPlaneNumGuns()
{
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
    case MODEL_SEASPAR:
    case MODEL_RCBARON:
    case MODEL_MAVERICK:
    case MODEL_POLMAV:
    case MODEL_CARGOBOB:
        return 1;
    case MODEL_RUSTLER:
        return 6;
    case MODEL_HYDRA:
    case MODEL_TORNADO:
        return 2;
    default:
        return 0;
    }
}

void CVehicle::SetFiringRateMultiplier(float val)
{
    if (val < 0.0f)
        val = 0.0f;
    else if (val > 15.9375f)
        val = 15.9375f;

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        ((CPlane *)this)->m_FiringRateMultiplier = (uint8)(val * 16.0f);
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
        ((CHeli *)this)->m_FiringRateMultiplier = (uint8)(val * 16.0f);
}

float CVehicle::GetFiringRateMultiplier()
{
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        return ((CPlane *)this)->m_FiringRateMultiplier / 16.0f;
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
        return ((CHeli *)this)->m_FiringRateMultiplier / 16.0f;
    return 1.0f;
}

uint32 CVehicle::GetPlaneGunsRateOfFire()
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    // the ms between two shots, per model: tuning, as Android writes it
    switch (GetModelIndex())
    {
    default:
        iMillisecs = 60;
        break;
    case MODEL_HUNTER:
        iMillisecs = 60;
        break;
    case MODEL_SEASPAR:
        iMillisecs = 40;
        break;
    case MODEL_RUSTLER:
        iMillisecs = 80;
        break;
    case MODEL_HYDRA:
        iMillisecs = 17;
        break;
    case MODEL_RCBARON:
        iMillisecs = 40;
        break;
    case MODEL_TORNADO:
        iMillisecs = 45;
        break;
    case MODEL_MAVERICK:
        iMillisecs = 60;
        break;
    case MODEL_POLMAV:
        iMillisecs = 60;
        break;
    case MODEL_CARGOBOB:
        iMillisecs = 100;
        break;
    }
    iMillisecs = (int32)(iMillisecs / fMultiplier);
    return iMillisecs;
}

CVector CVehicle::GetPlaneGunsPosition(int num)
{
    CVehicleModelInfo *mi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
            pos = s_HunterGunPos;
            break;
        case MODEL_MAVERICK:
            pos = s_MaverickGunPos;
            break;
        case MODEL_POLMAV:
            pos = s_PoliceMaverickGunPos;
            break;
        case MODEL_CARGOBOB:
            pos = s_CargoBobGunPos;
            break;
        case MODEL_SEASPAR:
            pos = s_SeaSparrowGunPos;
            break;
        case MODEL_RUSTLER:
            pos = s_MustangGunPos1;
            break;
        case MODEL_HYDRA:
            pos = s_HarrierGunPos;
            break;
        case MODEL_TORNADO:
            pos = s_TornadoGunPos;
            break;
        case MODEL_RCBARON:
            pos = s_RCBaronGunPos;
            break;
        default:
            pos = CVector(0.0f, 0.0f, 0.0f);
            break;
        }
    }

    if (GetModelIndex() == MODEL_RUSTLER)
        pos += s_MustangGunOffset * (float)(num - 1);
    return pos;
}

uint32 CVehicle::GetPlaneOrdnanceRateOfFire(eOrdnanceType iType)
{
    float fMultiplier = GetFiringRateMultiplier();
    int iMillisecs;
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
        iMillisecs = 500;
        break;
    case MODEL_SEASPAR:
    case MODEL_RUSTLER:
        iMillisecs = 1000;
        break;
    case MODEL_HYDRA:
        iMillisecs = iType == ORDNANCE_TYPE_PRIMARY ? 500 : 1000;
        break;
    default:
        iMillisecs = 350;
        break;
    }
    return (int32)(iMillisecs / fMultiplier);
}

CVector CVehicle::GetPlaneOrdnancePosition(eOrdnanceType iType)
{
    CVehicleModelInfo *mi = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector pos = mi->GetPosnOnVehicle(VEHICLE_MISC_A_POSN);
    if (pos.x == 0.0f && pos.y == 0.0f && pos.z == 0.0f)
    {
        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
            pos = s_HunterOrdnancePos;
            break;
        case MODEL_SEASPAR:
            pos = s_SeaSparrowOrdnancePos;
            break;
        case MODEL_RUSTLER:
            pos = s_MustangOrdnancePos;
            break;
        case MODEL_HYDRA:
            if (iType == ORDNANCE_TYPE_PRIMARY)
                pos = s_HarrierOrdnancePos1;
            else if (iType == ORDNANCE_TYPE_SECONDARY)
                pos = s_HarrierOrdnancePos2;
            break;
        case MODEL_TORNADO:
            pos = s_TornadoOrdnancePos;
            break;
        case MODEL_RCBARON:
            pos = s_RCBaronOrdnancePos;
            break;
        default:
            pos = CVector(0.0f, 0.0f, 0.0f);
            break;
        }
    }
    return pos;
}

void CVehicle::SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance)
{
    switch (GetModelIndex())
    {
    case MODEL_HUNTER:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
        break;
    case MODEL_RUSTLER:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_BOMBS : m_SelectedWeapon;
        break;
    case MODEL_HYDRA:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        switch (iFireOrdnance)
        {
        case ORDNANCE_TYPE_PRIMARY:
            m_SelectedWeapon = SELECTEDWEAPON_MISSILES;
            break;
        case ORDNANCE_TYPE_SECONDARY:
            m_SelectedWeapon = SELECTEDWEAPON_HSMISSILES;
            break;
        }
        break;
    case MODEL_TORNADO:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        m_SelectedWeapon = iFireOrdnance == ORDNANCE_TYPE_PRIMARY ? SELECTEDWEAPON_MISSILES : m_SelectedWeapon;
        break;
    case MODEL_SEASPAR:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        break;
    case MODEL_RCBARON:
        m_SelectedWeapon = bFireGun ? SELECTEDWEAPON_GUNS : m_SelectedWeapon;
        break;
    }
}

// PC's: the Hunter and the Tornado fire rockets on the gun's just-down state 1, the Hydra its flares on 1 and its
// missiles on 2, and the remote detonation goes by the mouse camera (Android's goes by a keyboard, and has haptics)
CEntity *CVehicle::GetPlaneWeaponFiringStatus(bool &bFireGun, eOrdnanceType &iFireOrdnance)
{
    int32 playerindex = CWorld::FindPlayerSlotWithVehiclePointer(this);
    CPad *pad = CPad::GetPad(playerindex);

    switch (GetModelIndex())
    {
    case MODEL_RUSTLER:
        if (pad->GetCarGunFired() == 2)
            bFireGun = true;
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    case MODEL_HUNTER:
    case MODEL_TORNADO:
        if (pad->GetCarGunFired() == 2)
        {
            bFireGun = true;
            return NULL;
        }
        if (pad->CarGunJustDown() == 1)
        {
            iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
            return NULL;
        }
        bFireGun = false;
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    case MODEL_HYDRA:
    {
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        uint32 time_ms = CTimer::GetTimeInMilliseconds();
        CPlane *plane = (CPlane *)this;

        // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > TimeOfLastShotFired + 2000`, so after
        // the clock wrapped at 2^32 ms (49.7 days, which a save carries on) a Hydra that had fired before it dropped no
        // flares until the clock came back round. The time since is now the signed difference (FireFixedMachineGuns'
        // reload stores a time ahead of the clock); 0, a new vehicle's, keeps PC's own test
        if (pad->CarGunJustDown() == 1 &&
            (TimeOfLastShotFired == 0 ? CTimer::GetTimeInMilliseconds() > 2000
                                      : CTimer::GetTimeSince(TimeOfLastShotFired) > 2000))
        {
            CVector vecFirePos = GetPosition();
            CVector vecOffset;
            vecOffset = GetMatrix().GetForward() * -2.5f;
            vecOffset += GetMatrix().GetUp() * -1.0f;
            vecFirePos += vecOffset;
            CProjectileInfo::AddProjectile(this, WEAPONTYPE_FLARE, vecFirePos, 0.0f, &GetMatrix().GetForward(), NULL);
            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
        }

        if (pad->CarGunJustDown() == 2)
        {
            if (CWeaponEffects::IsLockedOn(0) && plane->m_FireMissilePressedTime)
            {
                CEntity *pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
                uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
                if (pTarget && pTarget == plane->m_pLastMissileTarget && delta_ms > PLANE_MISSILE_LOCK_ON_TIME)
                {
                    iFireOrdnance = ORDNANCE_TYPE_SECONDARY;
                    gCrossHair[0].m_red = 255;
                    gCrossHair[0].m_green = 0;
                    gCrossHair[0].m_blue = 0;
                    gCrossHair[0].m_bLockedOn = 1.0f;
                    gCrossHair[0].clearTargetTimer = 0;
                    return pTarget;
                }
            }
            iFireOrdnance = ORDNANCE_TYPE_PRIMARY;
            return NULL;
        }

        if (pad->TargetJustDown())
        {
            plane->m_FireMissilePressedTime = time_ms;
            plane->m_pLastMissileTarget = NULL;
        }
        else if (pad->GetTarget())
        {
            if (plane->m_FireMissilePressedTime == 0)
                plane->m_FireMissilePressedTime = time_ms;

            CEntity *pTarget = ScanAndMarkTargetForHeatSeekingMissile(plane->m_pLastMissileTarget);
            if (pTarget == NULL || pTarget != plane->m_pLastMissileTarget)
                plane->m_FireMissilePressedTime = time_ms;

            uint32 delta_ms = time_ms - plane->m_FireMissilePressedTime;
            if (delta_ms > PLANE_MISSILE_LOCK_ON_TIME)
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 0;
                gCrossHair[0].m_blue = 0;
                gCrossHair[0].m_bLockedOn = 1.0f;
                gCrossHair[0].clearTargetTimer = 0;
            }
            else
            {
                gCrossHair[0].m_red = 255;
                gCrossHair[0].m_green = 255;
                gCrossHair[0].m_blue = 255;
                gCrossHair[0].m_bLockedOn = 0.0f;
                gCrossHair[0].clearTargetTimer = 0;
            }
            plane->m_pLastMissileTarget = pTarget;
        }
        else
        {
            plane->m_FireMissilePressedTime = 0;
            plane->m_pLastMissileTarget = NULL;
        }
        break;
    }
    case MODEL_SEASPAR:
    case MODEL_RCBARON:
    case MODEL_MAVERICK:
    case MODEL_POLMAV:
    case MODEL_CARGOBOB:
        if (pad->GetCarGunFired() == 2)
            bFireGun = true;

        if (GetModelIndex() == MODEL_RCBARON && bDisableRemoteDetonation && CCamera::m_bUseMouse3rdPerson &&
            pad->GetCarGunFired() == 1)
            bFireGun = true;
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    default:
        bFireGun = false;
        iFireOrdnance = ORDNANCE_TYPE_NONE;
        break;
    }
    return NULL;
}

void CVehicle::DoPlaneGunFireFX(CWeapon *weapon, CVector &gunOffset, CVector &wsFirePos, int fxIndex)
{
    CVector offset(0.0f, 0.0f, 0.0f);

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        CPlane *plane = (CPlane *)this;
        if (!plane->m_GunflashFxPtrs)
        {
            plane->m_GunflashFxPtrs = new FxSystem_c *[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                plane->m_GunflashFxPtrs[i] = NULL;
        }
        if (plane->m_GunflashFxPtrs)
        {
            if (!plane->m_GunflashFxPtrs[fxIndex])
                plane->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (plane->m_GunflashFxPtrs[fxIndex])
            {
                plane->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                plane->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else if (GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        CHeli *heli = (CHeli *)this;
        if (!heli->m_GunflashFxPtrs)
        {
            heli->m_GunflashFxPtrs = new FxSystem_c *[GetPlaneNumGuns()];
            for (int i = 0; i < GetPlaneNumGuns(); i++)
                heli->m_GunflashFxPtrs[i] = NULL;
        }
        if (heli->m_GunflashFxPtrs)
        {
            if (!heli->m_GunflashFxPtrs[fxIndex])
                heli->m_GunflashFxPtrs[fxIndex] = g_fxMan.CreateFxSystem("gunflash", &offset, GetRwMatrix(), false);

            if (heli->m_GunflashFxPtrs[fxIndex])
            {
                heli->m_GunflashFxPtrs[fxIndex]->SetOffsetPos(&gunOffset);
                heli->m_GunflashFxPtrs[fxIndex]->Play();
            }
        }
    }
    else
        return;

    if (s_bPlaneGunsEjectShellCasings)
        weapon->AddGunshell(this, wsFirePos, CVector2D(0.0f, 0.1f), 0.5f);

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, wsFirePos, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.5f, 0.4f,
                           0.0f, CPointLights::FOGEFF_OFF, false, NULL);
}

// the step an aircraft's guns' time between rounds is counted in (#4956): PC's 25 fps frame, 40 ms
#define PLANE_GUNS_FRAME_MS 40

// The pad shakes below last 240 ms at a frequency per gun, and the guns' weapon gets 5000 rounds:
// tuning, as Android writes it
void CVehicle::FirePlaneGuns()
{
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC fires a round on the first
    // frame past the model's time between rounds (GetPlaneGunsRateOfFire: the Hydra's 17 ms, the Sea Sparrow's 40, the
    // Hunter's 60, the Rustler's 80), at most one a frame, so the gap is rounded up to whole frames: at 25 fps the
    // Hydra fires 25 rounds a second, the Sea Sparrow and the Hunter 12.5, the Rustler 8.4, and uncapped 56, 24.5, 16.5
    // and 12.4. Here the gap is counted in 40 ms steps of the game clock (PC's frame at its 25 fps): a round once the
    // steps started since the last one outnumber the whole steps in the time between rounds, as at 25 fps (signed, as
    // the Hydra's flares and FireFixedMachineGuns' reload set TimeOfLastShotFired too)
    // (#4427, wrapA) The steps are counted from the start of the last round's step as a signed difference, the same
    // count (now's step less the last round's step is more than n when the time from the last round's step start
    // reaches (n + 1) steps), so it stays right when the clock wraps at 2^32 ms (49.7 days, which a save carries on),
    // where the two quotients' difference went negative and a plane that fired before it couldn't fire its guns
    // until the clock came back round; 0, a new vehicle's, keeps the steps since 0 (right past 2^31 too)
    if (GetPlaneNumGuns() != 0 &&
        (TimeOfLastShotFired == 0
             ? CTimer::GetTimeInMilliseconds() / PLANE_GUNS_FRAME_MS > GetPlaneGunsRateOfFire() / PLANE_GUNS_FRAME_MS
             : CTimer::GetTimeSince(TimeOfLastShotFired - TimeOfLastShotFired % PLANE_GUNS_FRAME_MS) >=
                   (Int32)(GetPlaneGunsRateOfFire() / PLANE_GUNS_FRAME_MS + 1) * PLANE_GUNS_FRAME_MS))
    {
        eWeaponType iWeaponType;
        bool bDualCannons;
        bool bSimultaneousFire = true;  // unused: libGTASA's DWARF (9781, const 1)
        int iShakeFreq;

        // each case sets all three here (the original has no defaults set before the switch)
        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
        case MODEL_CARGOBOB:
            bDualCannons = false;
            iShakeFreq = 160;
            iWeaponType = WEAPONTYPE_MINIGUN;
            break;
        case MODEL_SEASPAR:  // Sea Sparrow
        case MODEL_RCBARON:  // RC Baron
        case MODEL_MAVERICK:
        case MODEL_POLMAV:  // Police Maverick
            iWeaponType = WEAPONTYPE_M4;
            bDualCannons = false;
            iShakeFreq = 92;
            break;
        case MODEL_RUSTLER:
            iWeaponType = WEAPONTYPE_M4;
            bDualCannons = true;
            iShakeFreq = 224;
            m_GunsCycleIndex++;
            if (m_GunsCycleIndex > 2)
                m_GunsCycleIndex = 0;
            break;
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            bDualCannons = true;
            iShakeFreq = 128;
            iWeaponType = WEAPONTYPE_MINIGUN;
            break;
        default:
            return;
        }

        CMatrix &mat = GetMatrix();
        CWeapon tempWeapon(iWeaponType, 5000);
        CVector gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
        CVector vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
        tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

        if (bDualCannons)
        {
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2);

            gunOffset = GetPlaneGunsPosition(m_GunsCycleIndex);
            gunOffset.x = -gunOffset.x;

            vecFirePos = mat * gunOffset + m_vecMoveSpeed * CTimer::GetTimeStep();
            tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, false);

            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex * 2 + 1);
        }
        else
            DoPlaneGunFireFX(&tempWeapon, gunOffset, vecFirePos, m_GunsCycleIndex);

        if (GetStatus() == STATUS_PLAYER_REMOTE)
            CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
        else if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }

        if (iWeaponType == WEAPONTYPE_MINIGUN)
            iWeaponType = WEAPONTYPE_M4;

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, iWeaponType, this);

        TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;

    // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > iLastTime + rate` here, in
    // FireHeatSeakingMissile and in PossiblyDropFreeFallBombForPlayer, so after the clock wrapped at 2^32 ms (49.7
    // days, which a save carries on) a vehicle that had fired that ordnance before it couldn't fire it again until the
    // clock came back round. The time since the last one (only ever stored as the clock's time) is now the unsigned
    // difference, the same below the wrap
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() - iLastTime > GetPlaneOrdnanceRateOfFire(iType))
    {
        eWeaponType iWeaponType = WEAPONTYPE_ROCKETLAUNCHER;
        // bDualCannons doesn't start false: libGTASA's DWARF has it const 1, which r15c gives without the initialiser
        // (the switch's store is then its one value) and not with `= false` (a 0-then-1 list)
        bool bDualCannons;
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
        // libGTASA's DWARF gives this unused flag no location, which r15c gives only uninitialised
        // (`= false` gives const 0); uninitialised, cl 13 turns the DotProduct's z product round at +86 (6d5196)
        bool bSimultaneousFire = false;
        int iShakeFreq = 160;

        switch (GetModelIndex())
        {
        case MODEL_HUNTER:
        case MODEL_HYDRA:
        case MODEL_TORNADO:
            bDualCannons = true;
            break;
        default:
            return;
        }

        CWeapon tempWeapon(iWeaponType, 5000);
        CVector vecFirePos = GetPlaneOrdnancePosition(iType);

        vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) *
                                                    GetMatrix().GetForward() * CTimer::GetTimeStep();
        tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);

        if (bDualCannons)
        {
            vecFirePos = GetPlaneOrdnancePosition(iType);
            vecFirePos.x = -vecFirePos.x;

            vecFirePos = GetMatrix() * vecFirePos + MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) *
                                                        GetMatrix().GetForward() * CTimer::GetTimeStep();
            tempWeapon.FireProjectile(this, &vecFirePos, NULL, NULL, 0.0f);
        }

        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }

        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

// The original reads CPlane's 31-bit LOS time as a flag and stores `now > 1` into it, as Android has it: the read is a
// `< 1` (cmp 1 / sbb / neg; `== 0` gives neg / sbb / inc) with the 0 set in an else
CEntity *CVehicle::ScanAndMarkTargetForHeatSeekingMissile(CEntity *pPreferredExistingTarget)
{
    CEntity *pTarget = CWeapon::PickTargetForHeatSeekingMissile(GetPosition(), GetMatrix().GetForward(), 1.2f, this,
                                                                true, pPreferredExistingTarget);
    uint32 iLastLosTime;
    CPlane *plane = NULL;
    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        plane = (CPlane *)this;
        iLastLosTime = plane->m_LastHSMissileLOSTime < 1;
    }
    else
        iLastLosTime = 0;
    bool bLOS = true;
    if (pTarget && CTimer::GetTimeInMilliseconds() - iLastLosTime > 1000)
    {
        bool bThisUsesCollision = m_nFlags.bUsesCollision;
        bool bTargetUsesCollision = pTarget->m_nFlags.bUsesCollision;
        m_nFlags.bUsesCollision = false;
        pTarget->m_nFlags.bUsesCollision = false;
        bLOS = CWorld::GetIsLineOfSightClear(GetPosition(), pTarget->GetPosition(), true, true, false, true, false,
                                             true, false);
        m_nFlags.bUsesCollision = bThisUsesCollision;
        pTarget->m_nFlags.bUsesCollision = bTargetUsesCollision;
        if (plane)
        {
            plane->m_LastHSMissileLOSTime = CTimer::GetTimeInMilliseconds() > 1;
            plane->m_bLastHSMissileLOS = bLOS;
        }
    }
    else
    {
        if (plane)
            bLOS = plane->m_bLastHSMissileLOS;
    }

    if (!bLOS)
        pTarget = NULL;

    if (pTarget && GetStatus() == STATUS_PLAYER)
    {
        CWeaponEffects::MarkTarget(0, pTarget->GetPosition(), 255, 255, 255, 100, 1.3f, TARGET_FLIGHT);
    }
    else
    {
        CWeaponEffects::ClearCrossHairImmediately(0);
    }
    return pTarget;
}

void CVehicle::FireHeatSeakingMissile(CEntity *pTarget, eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    // PC: `GetTimeInMilliseconds() > iLastTime + rate` (FireUnguidedMissile's note, #4427)
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() - iLastTime > GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecOffset += MAX(0.0f, DotProduct(m_vecMoveSpeed, GetMatrix().GetForward())) * GetMatrix().GetForward() *
                     CTimer::GetTimeStep();
        vecFirePos += vecOffset;
        CVector fireDir = GetMatrix().GetForward();
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_ROCKET_HS, vecFirePos, 0.0f, &fireDir, pTarget);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

void CVehicle::PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate)
{
    uint32 iLastTime = iType == ORDNANCE_TYPE_PRIMARY ? m_LastTimePrimaryFired : m_LastTimeSecondaryFired;
    // PC: `GetTimeInMilliseconds() > iLastTime + rate` (FireUnguidedMissile's note, #4427)
    if (!bUseFiringRate || CTimer::GetTimeInMilliseconds() - iLastTime > GetPlaneOrdnanceRateOfFire(iType))
    {
        CVector vecFirePos = GetPosition();
        CVector vecOffset = GetPlaneOrdnancePosition(iType);
        if (m_OrdnanceCycleIndex)
            vecOffset.x = -vecOffset.x;
        m_OrdnanceCycleIndex = m_OrdnanceCycleIndex == 0;
        vecFirePos += vecOffset;
        CProjectileInfo::AddProjectile(this, WEAPONTYPE_FREEFALL_BOMB, vecFirePos, 0.0f, &GetMatrix().GetForward(),
                                       NULL);
        int iShakeFreq = 160;
        if (pDriver && pDriver->IsPlayer())
        {
            if (pDriver->GetPedType() == PEDTYPE_PLAYER1)
                CPad::GetPad(0)->StartShake(240, iShakeFreq, 0);
            else if (pDriver->GetPedType() == PEDTYPE_PLAYER2)
                CPad::GetPad(1)->StartShake(240, iShakeFreq, 0);
        }
        if (iType == ORDNANCE_TYPE_PRIMARY)
            m_LastTimePrimaryFired = CTimer::GetTimeInMilliseconds();
        else
            m_LastTimeSecondaryFired = CTimer::GetTimeInMilliseconds();
    }
}

bool CVehicle::CanBeDriven() const
{
    if (GetVehicleType() == VEHICLE_TYPE_TRAILER)
        return false;
    if (GetVehicleType() == VEHICLE_TYPE_TRAIN && ((CTrain *)this)->TrainType != TTYPE_MAIN)
        return false;
    if (m_nVehicleFlags.bIsRCVehicle)
        return false;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    const CVector vecLocalSeatPosition = pModelInfo->GetFrontSeatPosn();
    return vecLocalSeatPosition.MagnitudeSqr() > 0.0f;
}

void CVehicle::ReactToVehicleDamage(CPed *pInflictor)
{
    int32 time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pDriver)
    {
        if (pPassengers[0])
        {
            if (CGeneral::GetRandomTrueFalse())
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pPassengers[0], time, BONETAG_HEAD, NULL, false,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
            else
                g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false,
                                    LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pDriver, pInflictor, time, BONETAG_HEAD, NULL, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
    time = CGeneral::GetRandomNumberInRange(2000, 5000);
    if (pPassengers[0])
    {
        if (CGeneral::GetRandomTrueFalse())
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pDriver, time, BONETAG_HEAD, NULL, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        else
            g_ikChainMan.LookAt("ReactToVhclDam", pPassengers[0], pInflictor, time, BONETAG_HEAD, NULL, false,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
    }
}

// PC's siren toggles on a tap of the horn, read from the pad's horn history (field_111, the frame's slot in
// field_116): released this frame, held the frame before and not five frames ago. Held for three frames, it's the horn.
// Android reads the touch interface's horn widget instead
void CVehicle::ProcessSirenAndHorn(bool bHornAvailable)
{
    if (UsesSiren())
    {
        // ME (#3296): libGTASA's pWidgetHorn is mobile's horn widget, whose tap-hold time switches the siren (Android's
        // text); PC reads pad 0's horn history (rvn2, 2026-11-21)
        if (!Pads[0].field_111[Pads[0].field_116])
        {
            // the horn history's slots are 40 ms each (CPad::Update, #4956): the tap is taken on the frame its slot
            // starts, once
            if (CTimer::IsNewStep(PAD_HORN_HISTORY_SLOT_MS) &&
                Pads[0].field_111[(Pads[0].field_116 + PAD_HORN_HISTORY_SIZE - 1) % PAD_HORN_HISTORY_SIZE] &&
                !Pads[0].field_111[(Pads[0].field_116 + 1) % PAD_HORN_HISTORY_SIZE])
            {
                m_cHorn = 0;
                if (m_nVehicleFlags.bSirenOrAlarm)
                    m_nVehicleFlags.bSirenOrAlarm = false;
                else
                    m_nVehicleFlags.bSirenOrAlarm = true;
                return;
            }
        }
        else if (Pads[0].field_111[(Pads[0].field_116 + PAD_HORN_HISTORY_SIZE - 1) % PAD_HORN_HISTORY_SIZE] &&
                 Pads[0].field_111[(Pads[0].field_116 + PAD_HORN_HISTORY_SIZE - 2) % PAD_HORN_HISTORY_SIZE])
        {
            m_cHorn = 1;
            return;
        }
        m_cHorn = 0;
    }
    else if (bHornAvailable)
    {
        if (!IsAlarmActivated())
            m_cHorn = Pads[0].GetHorn() != false;
    }
}

// PC's turns the lights on for the gang drivers' test, then returns the flag: Android returns true or false in each
// branch, with a switch over the gang types
bool8 CVehicle::GetVehicleLightsStatus()
{
    bool8 lightsOn = false;
    // on from between 20:00 and 21:00 to between 6:00 and 7:00 (each car's minute from its RandomSeed), or in fog and
    // rain, each car at its own strength
    // Fix from SilentPatch (MIT, by Silent): the fog and rain tests were written for the PS2's RandomSeed of 0 to
    // 65535 against 50000, so some cars stayed dark even in the thickest fog. PC's RandomSeed (rand()) stops at 32767,
    // under 0.66 of 50000, and every car had its lights on from 0.66 fog or wet roads up. As SilentPatch has it, the
    // seed is scaled against 25000, the same share of PC's range
    if (CClock::GetGameClockHours() > 20 ||
        (CClock::GetGameClockHours() > 19 && CClock::GetGameClockMinutes() > (RandomSeed & 63)) ||
        CClock::GetGameClockHours() < 6 ||
        (CClock::GetGameClockHours() < 7 && CClock::GetGameClockMinutes() < (RandomSeed & 63)) || CWeather::Foggyness > RandomSeed / 25000.0f ||
        CWeather::WetRoads > RandomSeed / 25000.0f)
        lightsOn = true;
    if (m_lightingFromCollision < 0.05f && CCullZones::CamNoRain())
        lightsOn = true;
    if (lightsOn && pDriver && CPedType::IsGangType(pDriver->GetPedType()) && (pDriver->RandomSeed & 1) &&
        CPopCycle::m_bCurrentZoneIsGangArea)
        return false;
    return lightsOn;
}

bool8 CVehicle::DoHeadLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff)
{
    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;

    CVector lightPos = lightPosLcl + GetForward() * 0.05f;
    if (!isRight)
        lightPos.x -= lightPosLcl.x * 2.0f;

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    uintptr_t lightFxId1 = (uintptr_t)this + lightId * 2 + isRight + VEHICLE_HEADLIGHT_FLARE_ID_OFFSET;
    uintptr_t lightFxId2 = (uintptr_t)this + lightId * 2 + isRight;

    if (!forcedOff && dotProd > 0.0f &&
        !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && this == FindPlayerVehicle()))
    {
        int32 colR, colG, colB;
        dotProd = CMaths::Sqrt(dotProd);

        float dotProdTest = 0.9f;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
            dotProdTest = 0.85f;

        if (dotProd > dotProdTest && lightToCamDist < 40.0f)
        {
            // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3027).
            // Chained like the colours below, where Android has two statements in each arm; written
            // as Android's, 6e0a50 is 2 bytes off and 6e1a60 4 (the RegisterCorona's colour pushes)
            if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
            {
                colR = colG = 150;
                colB = 195;
            }
            else
            {
                colR = colG = 160;
                colB = 140;
            }
            float lightSize = 0.075f;
            if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
                lightSize = 0.3f;
            CCoronas::RegisterCorona(lightFxId1, this, colR, colG, colB, 255, lightPos, lightSize,
                                     150.0f * TheCamera.LODDistMultiplier, CCoronas::CORONATYPE_HEADLIGHTLINE,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, dotProd, false, 0.3f, false,
                                     CORONA_DEFAULT_FADE_SPEED, false, false);
        }

        float lightIntensity = 0.3f + dotProd * 0.5f;
        static float lightSizeMult = 0.4f;
        float lightSize = (1.0f - lightToCamDist / 150.0f) * lightSizeMult * dotProd;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(1.0f, lightIntensity * 2.0f);
            lightSize *= 4.0f;
        }
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3027).
        // Android has colR and colG as two statements in each arm. Chained, they're one range
        // that takes ebp in DoVehicleLights's inlined copies before colG's piece can hand dotProd back, which matches
        // 6e1a60. libGTASA's rows give each colour block's arms 10 lines (halogen test 10409, RegisterCorona 10420;
        // above, 10375 and lightSize's declaration at 10386). That rules out Android's statements only with `else` on
        // a line of its own, and no row in this function shows how the original writes `else`. DoTailLightEffect's
        // `} else if (lightsOn)` (10803:14, two tabs in) has it on the brace's line, and with that style Android's
        // statements fill both blocks' 10 lines exactly
        if (pHandling->hFlags & HF_HALOGEN_LIGHTS)
        {
            colR = colG = lightIntensity * 190.0f;
            colB = lightIntensity * 255.0f;
        }
        else
        {
            colR = colG = lightIntensity * 210.0f;
            colB = lightIntensity * 195.0f;
        }
        CCoronas::RegisterCorona(lightFxId2, this, colR, colG, colB, 128, lightPos, lightSize,
                                 150.0f * TheCamera.LODDistMultiplier, CCoronas::CORONATYPE_HEADLIGHT,
                                 CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                 CCoronas::TRAIL_OFF, dotProd, false, 0.5f, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);
    }
    return !forcedOff;
}

void CVehicle::DoHeadLightBeam(int32 lightId, CMatrix &matVehicle, bool8 isRight)
{
    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_HEADLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return;

    CVector lightPos = matVehicle * lightPosLcl;
    if (!isRight)
        lightPos -= 2.0f * lightPosLcl.x * matVehicle.GetRight();

    CVector lightToCam = TheCamera.GetPosition() - lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();

    float dotProd = DotProduct(lightToCam, matVehicle.GetForward());

    // Fix from SilentPatch (MIT, by Silent): car lights no longer make the windows invisible from inside. The beam is
    // drawn from CAutomobile::Render (and CBike::Render), before RenderOneNonRoad draws the car's alpha atomics, and
    // the original ends it by setting fixed states, the cull mode back to rwCULLMODECULLBACK among them: the windows
    // drawn next lost their back faces. The states the beam changes are kept and put back as they were.
    void *savedZWrite, *savedZTest, *savedVertexAlpha, *savedSrcBlend, *savedDestBlend, *savedShadeMode, *savedCullMode,
        *savedAlphaFunction, *savedAlphaRef;
    RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, &savedZWrite);
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &savedZTest);
    RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &savedVertexAlpha);
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &savedSrcBlend);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &savedDestBlend);
    RwRenderStateGet(rwRENDERSTATESHADEMODE, &savedShadeMode);
    RwRenderStateGet(rwRENDERSTATECULLMODE, &savedCullMode);
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTION, &savedAlphaFunction);
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &savedAlphaRef);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);

    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a dot product past 1
    // makes it negative, which wraps
    uint8 col = (uint8)ClFtol(32.0f * (1.0f - CMaths::Abs(dotProd)));

    float tilt = 0.15f;
    if (GetModelIndex() == MODEL_FORKLIFT)
        tilt = 0.5f;

    CVector lightForward = matVehicle.GetForward() - tilt * matVehicle.GetUp();
    lightForward.Normalise();
    CVector lightUpVec = CrossProduct(lightForward, lightToCam);
    lightUpVec.Normalise();

    lightPos -= matVehicle.GetForward() * 0.1f;

    // the beam: four triangles fanned around the fifth vertex, the two far ones fully transparent
    CVector verts[HEADLIGHT_BEAM_NUM_VERTICES];
    verts[0] = lightPos - lightUpVec * 0.05f;
    verts[1] = lightPos + lightUpVec * 0.05f;
    verts[2] = lightPos + lightForward * 3.0f - lightUpVec * 0.5f;
    verts[3] = lightPos + lightForward * 3.0f + lightUpVec * 0.5f;
    verts[4] = lightPos + lightForward * 0.2f;

    TempBufferRenderIndexList[0] = 0;
    TempBufferRenderIndexList[1] = 1;
    TempBufferRenderIndexList[2] = 4;

    TempBufferRenderIndexList[3] = 1;
    TempBufferRenderIndexList[4] = 3;
    TempBufferRenderIndexList[5] = 4;

    TempBufferRenderIndexList[6] = 2;
    TempBufferRenderIndexList[7] = 3;
    TempBufferRenderIndexList[8] = 4;

    TempBufferRenderIndexList[9] = 0;
    TempBufferRenderIndexList[10] = 2;
    TempBufferRenderIndexList[11] = 4;

    TempBufferIndicesStored = HEADLIGHT_BEAM_NUM_INDICES;

    for (int32 i = 0; i < HEADLIGHT_BEAM_NUM_VERTICES; i++)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2165).
        // Android has (i == 2 || i == 3) ? 0 : col in the macro's argument, with which cl works
        // the colour out three times; the original does once. The five vertices written out with no loop match too.
        uint8 alpha = col;
        if (i == 2 || i == 3)
            alpha = 0;
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[i], verts[i].x, verts[i].y, verts[i].z);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[i], 255, 255, 255, alpha);
    }

    TempBufferVerticesStored = HEADLIGHT_BEAM_NUM_VERTICES;

    if (RwIm3DTransform(TempVertexBuffer.m_3d, HEADLIGHT_BEAM_NUM_VERTICES, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
    {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
        RwIm3DEnd();
    }

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, savedZWrite);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, savedZTest);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, savedSrcBlend);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, savedDestBlend);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, savedVertexAlpha);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, savedShadeMode);
    RwRenderStateSet(rwRENDERSTATECULLMODE, savedCullMode);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, savedAlphaFunction);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, savedAlphaRef);
}

void CVehicle::DoHeadLightReflectionSingle(CMatrix &matVehicle, bool8 isRight)
{
    CVector lightPos =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    if (!isRight)
        lightPos.x = -lightPos.x;

    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float rightX = matVehicle.GetRight().x;
    float rightY = matVehicle.GetRight().y;
    lengthR = rightX * rightX + rightY * rightY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    rightX *= lengthR;
    rightY *= lengthR;

    float lightWidth, lightDepth, lightShift;
    RwTexture *pTexture = gpShadowHeadLightsTex2;
    lightWidth = CMaths::Abs(lightPos.x) * 4.0f;
    if (GetVehicleType() == VEHICLE_TYPE_BIKE || GetModelIndex() == MODEL_QUAD)
        lightWidth = 1.25f;
    lightDepth = lightWidth * 2.0f;
    lightShift = lightDepth + 1.0f;

    groundPos.x += (lightPos.y + lightShift) * frontX;
    groundPos.y += (lightPos.y + lightShift) * frontY;
    groundPos.z += 2.0f;
    groundPos.x += lightPos.x * rightX;
    groundPos.y += lightPos.x * rightY;

    CShadows::StoreCarLightShadow(this, (uintptr_t)this + VEHICLE_HEADLIGHT_SHADOW_ID_OFFSET, pTexture, &groundPos,
                                  frontX * lightDepth,
                                  frontY * lightDepth, frontY * lightWidth, -lightWidth * frontX, 45, 45, 45, 7.0f);
}

void CVehicle::DoHeadLightReflectionTwin(CMatrix &matVehicle)
{
    CVector lightPosFront =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_HEADLIGHTS_POSN);
    CVector groundPos = GetPosition();
    float frontX = matVehicle.GetForward().x;
    float frontY = matVehicle.GetForward().y;
    float lengthR = frontX * frontX + frontY * frontY;
    if (lengthR != 0.0f)
        lengthR = CMaths::RecipSqrt(lengthR);
    frontX *= lengthR;
    frontY *= lengthR;

    float lightWidth = lightPosFront.x * 4.0f, lightDepth = lightWidth * 2.0f, lightShift = lightDepth + 1.0f;
    RwTexture *pTexture = gpShadowHeadLightsTex;

    groundPos.x += (lightPosFront.y + lightShift) * frontX;
    groundPos.y += (lightPosFront.y + lightShift) * frontY;
    groundPos.z += 2.0f;

    CShadows::StoreCarLightShadow(this, (uintptr_t)this + VEHICLE_HEADLIGHT_SHADOW_ID_OFFSET, pTexture, &groundPos,
                                  frontX * lightDepth,
                                  frontY * lightDepth, lightWidth * frontY, -lightWidth * frontX, 45, 45, 45, 7.0f);
}

void CVehicle::DoHeadLightReflection(CMatrix &matVehicle, uint32 nLightFlags, bool8 doLeft, bool8 doRight)
{
    if (nLightFlags & VEHICLE_LIGHTS_TWIN)
    {
        if (doLeft && doRight)
            DoHeadLightReflectionTwin(matVehicle);
        else if (doLeft)
            DoHeadLightReflectionSingle(matVehicle, false);
        else if (doRight)
            DoHeadLightReflectionSingle(matVehicle, true);
    }
    else
    {
        if (GetModelIndex() == MODEL_COMBINE)
            DoHeadLightReflectionTwin(matVehicle);
        else
            DoHeadLightReflectionSingle(matVehicle, true);
    }
}

bool8 CVehicle::DoTailLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff,
                                  uint32 nLightFlags, bool8 lightsOn)
{
    bool8 isLightOn = false;
    if (GetModelIndex() == MODEL_STALLION || GetModelIndex() == MODEL_SABRE)
    {
        CAutomobile *pAuto = (CAutomobile *)this;
        if (pAuto->Damage.GetPanelStatus(REAR_BUMPER) != DT_PANEL_INTACT)
            return false;
    }

    CVector lightPosLcl = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                              ->GetPosnOnVehicle((VehiclePartPosn)(VEHICLE_TAILLIGHTS_POSN + lightId * 2));
    if (lightId == 1 && lightPosLcl.x == 0.0f && lightPosLcl.y == 0.0f && lightPosLcl.z == 0.0f)
        return false;

    CVector lightPos = lightPosLcl;
    if (!isRight)
        lightPos.x -= lightPos.x * 2.0f;

    CVector lightToCam = TheCamera.GetPosition() - matVehicle * lightPos;
    float lightToCamDist = lightToCam.NormaliseAndMag();
    float dotProd = DotProduct(lightToCam, -matVehicle.GetForward());
    uintptr_t lightFxId = (uintptr_t)this + lightId * 2 + isRight + VEHICLE_TAILLIGHT_CORONA_ID_OFFSET;
    if (!forcedOff && dotProd > 0.0f &&
        !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON && this == FindPlayerVehicle()))
    {
        int32 colR, colG, colB;
        float lightIntensity = 0.2f + dotProd * 0.5f;
        static float lightSizeMult = 0.2f;
        float lightSize = (1.0f - lightToCamDist / 150.0f) * lightSizeMult * dotProd;
        if (GetVehicleType() == VEHICLE_TYPE_TRAIN && GetModelIndex() != MODEL_TRAM)
        {
            lightIntensity = MIN(1.0f, lightIntensity * 3.0f);
            lightSize *= 4.0f;
        }
        dotProd = CMaths::Sqrt(dotProd);
        // declared at 10777, zeroed here: libGTASA's colR constant-0 range starts at +0x1f2, right after the inlined
        // Sqrt (10788), and colG/colB are const 0. An r15c splice gives that offset and libGTASA's DIE order (colR,
        // colG, colB ahead of lightIntensity) only with this chain after the Sqrt; initialisers at 10777 start at
        // +0x194, before the Sqrt at +0x1f8, and a chain the other way round or three statements list colB first. The
        // arms' `colG = 0; colB = 0;` are Android's: without them the splice is two movs off at +0x236 (the fall-through
        // zeroes swap), and Android's else would put lines between 10806 (colR = 96 ...) and the call at 10811 (aud34)
        colR = colG = colB = 0;
        if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
        {
            colR = 128 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        else if (lightsOn)
        {
            colR = 96 * lightIntensity;
            colG = 0;
            colB = 0;
            isLightOn = true;
        }
        CCoronas::RegisterCorona(lightFxId, this, colR, colG, colB, 128, lightPos, lightSize,
                                 150.0f * TheCamera.LODDistMultiplier, CCoronas::CORONATYPE_HEADLIGHT,
                                 CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                 CCoronas::TRAIL_OFF, dotProd, false, 0.5f, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);
    }
    return isLightOn && !forcedOff;
}

// empty, as Android's; nothing calls it (6d56a0)
void CVehicle::DoReverseLightEffect(int32 lightId, CMatrix &matVehicle, bool8 isRight, bool8 forcedOff,
                                    uint32 nLightFlags, bool8 lightsOn)
{
}

// (hb, 2026-11-17) MATCHES (DoHeadLightEffect's chained colours above, #3027). Read with a logging C2 that also prints
// the free registers of each dropped range: dotProd's integer range still had ebx when it was dropped. It went in a
// hand-back when the second corona's colG piece (prio 34, colG's copy of colR) took ebp, together with lightFxId2 and
// the function-wide byte ranges. So the note below that ebx had already left its free set was wrong. Written
// `colR = colG = lightIntensity * 190.0f;` (and 210.0f), colR and colG are one range (prio 48) that takes ebp first.
// Nothing is handed back there, dotProd keeps ebx and the type gets ebp, and lightFxId1 is dropped and worked out again
// at its push (74 -> 0). DoHeadLightEffect (6e0a50) still matches. `colG = colR;` gives the same code.
// (fm3027, 2026-11-18) Android's two statements, in each of the six orders of the three colour statements: only colB
// first (BRG or BGR) gets the original's registers in 6e1a60, which is then off only by the order of the two
// conversions (255.0f's ahead of 190.0f's, 6 bytes; 6e0a50 3 bytes); RGB, GRB 1585 bytes and RBG, GBR 1451 (6e0a50
// 57). No change (1585): the colour locals declared in another order or one per declaration, integer constants
// (`lightIntensity * 190`), `(int32)` casts, `190.0f * lightIntensity`. libGTASA.so isn't on this machine either.
// (fm8, 2026-11-18) libGTASA's rows (above) rule out Android's two statements: chaining one arm only would fill the
// 10 lines exactly, but in the second block either arm alone leaves 6e1a60 off, and in the first 6e0a50 too. So the
// original's arms are chained in both and hold one line more (a blank or a comment) in each block.
// (aud18, 2026-11-18) Not so: those 10 lines rule out Android's statements only if `else` is on a line of its own.
// DoTailLightEffect's lightsOn test (10803:14, two tabs in) is `} else if (lightsOn)`, and with that style Android's
// statements fill each block's 10 lines exactly. The rows can't choose, so both chains are tagged again. The first
// block written as Android's (the second as it is) leaves 6e0a50 2 bytes off and 6e1a60 4.
// (c8e, 2026-11-17) Still 74 (27 masked). #3012's form in DoHeadLightEffect: lightSize's train test (call-free)
// written in both halogen arms, the first RegisterCorona after the join: 70 (23 masked). The type's $T then takes ebp
// as in the original and the early `lea ebp, [esi + 7]` goes, but 449 gets a register (`mov R, 1C1h`: its
// memory-operand compares doubled) and the identical 0.075f stores are hoisted above the halogen test, which puts
// DoHeadLightEffect (6e0a50) 1 off (that store's place), so it isn't kept. The store in each arm after the colours is
// hoisted the same way (70); ahead of them 106; an if/else in each arm 72; only the type test copied, the 449 test
// shared through a label: 128; the corona test copied into the dotProdTest arms: 101 (x87 copies don't merge); the lightIntensity
// block copied after the first corona's join: 98-113.
// (s2, 2026-11-17) Still 74 (27 masked). Constant-first or flipped compares in DoHeadLightEffect, one at a time (the
// two train tests' halves, the camera mode, the halogen flag tests): the same code; `0.0f < dotProd`, `dotProdTest <
// dotProd` or `40.0f > lightToCamDist` change the x87 order (81-82, and 6e0a50 stops matching). The second corona's
// block written in both arms of the first's test (for cross-jumping, as 4dfe30 matched): not merged back (572).
// (x2, 2026-11-16) Still 74 (27 with registers and slots masked). Read again for a wrong statement: every masked
// hunk is in the two inlined DoHeadLightEffect(1, ...) bodies and is a register or a slot; the callees (no
// operator overloads there), the condition codes and the immediates all agree. Colour log of the first pass: dotProd's
// integer range (prio 16) is dropped the moment colG (34) takes ebp, so ebx had already left its free set, though no
// range in that pass is coloured ebx before then; every pick in it scores ebx at 100 times a reserved weight
// (10700-12200), i.e. ranges with ebx as their only free register hold it. So the first link of the
// requirement below is that dotProd's range must still have ebx when colG takes ebp, before lightFxId1's turn matters.
// (asm27, 2026-11-16) With registers AND esp slots masked it's 24 lines, 12 in each inlined DoHeadLightEffect(1, ...),
// and none is a statement: lightFxId1's `lea [esi + 7]` (6 for the other side) early here and at its push in the
// original, dotProd's bits loaded before the fcomp in the original and at each push here, and the pushes scheduled
// round those. The constants, flags, calls and arguments all agree, so x6e's exact requirement stands as the whole gap.
// (x6e, 2026-11-16) Still 74. libGTASA's DWARF declares lightFxId1 and lightFxId2 at function scope (10357/10358,
// outside the lexical block of the colour locals), and the standalone copy (6e0a50) works lightFxId1 out early
// (`lea edi, [eax + ebx*2 + 4]`), so lightFxId1 declared in a block is invented and breaks 6e0a50. The location lists
// add nothing for the inlined copies: lightFxId1 is in r0 from `adds r0, r6, #4` (lightFxId2 + 4) to the call, dotProd
// in d8 from the dot product to the end. CORRECTION to the notes below: a DROPPED range of `this + k` is not given a
// stack slot. Its def is done again at its use: ours drops lightFxId2 (prio -11), and its piece (prio 68, weight 4)
// takes eax at the call, which is `lea eax, [esi + 3]`. So the original's `lea eax, [esi + 7]` is lightFxId1 dropped,
// not lightFxId1 with no range. EXACT REQUIREMENT: lightFxId1 (prio 12, order 906/581, free ebx ebp) must lose both
// registers before its turn, ebx to dotProd's integer range and ebp to the type's $T (`mov ebp, [esi + 594h]`). Ours has
// the type at prio 10 (below lightFxId1), and dotProd's range already without ebx when colG (prio 34) takes ebp, so it
// is dropped and its pieces start at each push. Probe (lightFxId1 removed, 6e0a50 75 masked off): the type falls to prio
// 8 and loses ebp to TheCamera's global range (prio 8, order 870 > 803), and 449's piece takes ebp (84 masked).
// Volatile bUseFR/FL/RR/RL (probe, 242) still leave `lea ebp, [esi + 7]`, so the byte ranges aren't what holds ebx.
// (wl13b, 2026-11-16) Still 74. Dead flag blocks (DD4.3) reading plain members m_vehicleType, pHandling->hFlags,
// matVehicle.xy/yy or TheCamera.LODDistMultiplier, singly or both orders, at the function's top or just ahead of the
// first DoHeadLightEffect(1, ...): byte for byte the same code, so numbering isn't the lever. lightFxId1 declared in
// the block of its one use (the first RegisterCorona) does give the original's `lea eax, [esi + 7]` at the call, but
// then the constant 449 takes ebp (`mov ebp, 1C1h`) and the type ebx (84 masked), and DoHeadLightEffect (6e0a50)
// stops matching alone. So the original folds lightFxId1 into its use while keeping 449 an immediate.
// (colgap, 2026-11-15) Not a plain priority gap either. dotProd's integer ranges (ids 144/143, prio 16, free esi edi
// ebx ebp) are unlinked right after colG (prio 34) takes ebp, but no range is coloured into ebx before that point
// (the first ebx pick comes ~120 lines later), so ebx left their free set for a reason the colour lines don't show,
// and a higher dotProd alone wouldn't give it ebx. To come ahead of colG for ebp it would need 35 (+19; colG wins
// the tie on order 1085/670 > 976/651), and that is still not the original (dotProd in ebx, the type in ebp).
// lightFxId1 (12) would have to have no range at all (the original's `lea eax, [esi+7]` at the call), which no
// priority gives: a dropped range gets a stack slot.
// (fresh, 2026-11-15) Still 74 masked. Colour log (#2451) of each inlined DoHeadLightEffect(1, ...): dotProd's integer
// range (prio 16) is dropped (`dropped id=144/143`), lightFxId1 (prio 12, orders 906/581) takes ebp and the type's
// $T (prio 10) ebx. The original has dotProd in ebx, the type in ebp and no register for lightFxId1, so its lightFxId1
// isn't a range there at all (a coloured-then-dropped range would get a stack slot, not `lea eax, [esi+7]`). Measured
// with DoHeadLightEffect kept matching: lightFxId1/lightFxId2 declared in the other order, `this + isRight + lightId *
// 2`, the sums bracketed, `this + 4 + ...`: all 74; Android's forms there - `FindPlayerVehicle(-1, false) == this`
// (76, 6e0a50 1 byte off), separate colR/colG stores (76, 2 bytes off), `lightPos.x += lightPosLcl.x * -2.0f` (74,
// matches), the dotProd/distance test in Android's order (88, 212 bytes off).
// (ch11, 2026-11-13) 2531 -> 1585 bytes off, 223 -> 108 aligned lines. Read off
// the asm: the tail lights of the lights-off arm take `bForcedOff || !bUseRR` like the lights-on arm's (Android has
// `!bUseRR` there). cl knows bForcedOff is false in that arm and drops the test, but the `!` is then worked out again at
// each call (`mov al, [bUseRR] / test al, al / sete al` twice, where the bare `!bUseRR` is kept in ebx across the first
// call), which leaves ebx to nLightFlags and gives the original's three byte slots; and the 16 and 32 flags clear the
// left light before the right one (`mov [bUseFL], 0 / mov [bUseFR], 0`).
// What's left is all inside the two inlined DoHeadLightEffect(1, ...) and has one cause. The original keeps the bits
// of dotProd in ebx from the dotProdTest comparison on (`fld [dotProd] / mov ebx, [dotProd] / fcomp st(1)`) and pushes
// ebx for both RegisterCorona calls, has the vehicle type in ebp, and works out lightFxId1 at its call
// (`lea eax, [esi+7]`); so dotProd is dead after the second lightSize and that lightSize takes its slot ([esp+50h],
// matVehicle's home). Ours keeps lightFxId1 in ebp from its declaration on, the type in ebx, and loads dotProd again at
// each call, so its lightSize needs a slot of its own (0x1c) and `nLightFlags & 1` moves from 0x1c to 0x20. In the
// logging compiler ours has no integer range for dotProd at all, and lightFxId1's whole range has priority 12
// (the type's 1, the forcedOff temporary's 10). Taking the `if (m_bLightOnFR)` away from the first call (not the
// original's code) gives `_dotProd$ prio=16 -> ebx` and lightFxId1 at both calls, with matVehicle and the type in each
// other's registers, so the range comes from the optimiser and depends on what's around the inlined body. No change
// from: the main `if` negated with its arms swapped, the lights-off arm ending in a return, bool8 for the six flags,
// the two forced flags declared apart, `!bForcedOff` nested under the train test, lightFxId1 and 2 in the other
// order or with brackets (DoHeadLightEffect itself still matching). Worse: pCar set by ?: (122 lines), bForcedOff
// declared first, the alarm's off arm in Android's order, lightFxId1 as lightFxId2 + 4 or with no locals
// (DoHeadLightEffect stops matching).
// PC differs from Android in: the light status is compared as lightsShouldBeOn != bLightsOn; the alarm's on arm only sets
// bForcedOn, and its off arm sets bForcedOff first; pCar is set by an if; the lights-off arm's `bForcedOff ||`; the
// order of the 16 and 32 flags' clears.
// (nvh2) A parentheses search and HEADLIGHT_ZR350_ANGLE as DEGTORAD(40.0f) changed nothing (185 instructions).
// (solo60, 2026-11-14) line-diff.py has one hunk Android's text lacks: the light status test, a `col` hunk of the
// same count (rows at 6 and 48 against ours at 9 and 45), where Android has `bLightsOn != lightsShouldBeOn`. The asm
// has `cmp al, cl` with the status in al, which only this order gives (Android's: `cmp cl, al`, 1586 bytes), so the
// rows don't outweigh it. The rest are spacing (the
// lights-off arm's rows sit at its `bForcedOff || !bUseRR`, one character off), so the line table has nothing left
// for the inlined DoHeadLightEffect(1, ...) register ranges above.
// (arms, 2026-11-17) Still 74 (27 masked). Statements after a join written into each arm (#3004's lever), 25
// generated sites in this function and in DoHeadLightEffect (6e0a50): none below 74/27. Among them, the first corona
// block or only its RegisterCorona in both halogen arms 127/88 and 323/87, the second's RegisterCorona in both arms
// 126/89 (6e0a50 stops matching in each), dotProdTest and lightSize set in an else arm 78/31 and 77/31. The corona
// calls' copies aren't merged: their colR/colG/colB registers differ per arm.
void CVehicle::DoVehicleLights(CMatrix &matVehicle, uint32 nLightFlags)
{
    if (ms_forceVehicleLightsOff)
        return;

    bool8 lightsShouldBeOn = GetVehicleLightsStatus();

    if (lightsShouldBeOn != m_nVehicleFlags.bLightsOn)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            if (GetStatus() != STATUS_ABANDONED || GetVehicleType() == VEHICLE_TYPE_TRAIN)
            {
                m_nVehicleFlags.bLightsOn = lightsShouldBeOn;
            }
            else if (m_nVehicleFlags.bLightsOn && ABS(TheCamera.GetPosition().x - GetPosition().x) +
                                                          ABS(TheCamera.GetPosition().y - GetPosition().y) >
                                                      100.0f)
            {
                m_nVehicleFlags.bLightsOn = false;
            }
        }
    }

    bool bForcedOn = false, bForcedOff = false;
    if (OverrideLights != NO_CAR_LIGHT_OVERRIDE)
    {
        if (OverrideLights == FORCE_CAR_LIGHTS_OFF)
            m_nVehicleFlags.bLightsOn = false;
        if (OverrideLights == FORCE_CAR_LIGHTS_ON)
            bForcedOn = true;
    }

    if (IsAlarmActivated())
    {
        if (CTimer::GetTimeInMilliseconds() & 256)  // flashing, 256 ms on and 256 off
            bForcedOn = true;
        else
        {
            bForcedOff = true;
            bForcedOn = false;
        }
    }

    if (GetModelIndex() == MODEL_ZR350 && GetStatus() != STATUS_WRECKED && m_nVehicleFlags.bEngineOn)
    {
        if (m_nVehicleFlags.bLightsOn || bForcedOn || IsAlarmActivated())
        {
            ((CAutomobile *)this)->PropRotate = CMaths::Min(
                HEADLIGHT_ZR350_ANGLE, ((CAutomobile *)this)->PropRotate + HEADLIGHT_ZR350_RATE * CTimer::GetTimeStep());
            if (((CAutomobile *)this)->PropRotate < HEADLIGHT_ZR350_ANGLE)
                return;
        }
        else if (((CAutomobile *)this)->PropRotate > 0.0f)
        {
            ((CAutomobile *)this)->PropRotate =
                CMaths::Max(0.0f, ((CAutomobile *)this)->PropRotate - HEADLIGHT_ZR350_RATE * CTimer::GetTimeStep());
        }
    }

    m_bLightOnFR = false;
    m_bLightOnFL = false;
    m_bLightOnRR = false;
    m_bLightOnRL = false;

    CAutomobile *pCar = NULL;
    if (GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        pCar = (CAutomobile *)this;

    bool bUseFR = (nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) ||
                  (pCar && pCar->Damage.GetLightStatus(RIGHT_HEADLIGHT) == DT_LIGHT_OK);
    bool bUseFL = (nLightFlags & VEHICLE_LIGHTS_TWIN) &&
                  ((nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) ||
                   (pCar && pCar->Damage.GetLightStatus(LEFT_HEADLIGHT) == DT_LIGHT_OK));
    bool bUseRR = (nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) ||
                  (pCar && pCar->Damage.GetLightStatus(RIGHT_TAIL_LIGHT) == DT_LIGHT_OK);
    // Fix from SilentPatch (MIT, by Silent): the rear left light tests the left tail light's damage. PC tested the
    // right one's, so a broken left tail light still lit and a broken right one put out both
    bool bUseRL = (nLightFlags & VEHICLE_LIGHTS_TWIN) &&
                  ((nLightFlags & VEHICLE_LIGHTS_IGNORE_DAMAGE) ||
                   (pCar && pCar->Damage.GetLightStatus(LEFT_TAIL_LIGHT) == DT_LIGHT_OK));

    if (nLightFlags & VEHICLE_LIGHTS_DISABLE_FRONT)
    {
        bUseFL = false;
        bUseFR = false;
    }

    if (nLightFlags & VEHICLE_LIGHTS_DISABLE_REAR)
    {
        bUseRL = false;
        bUseRR = false;
    }

    if (!m_nVehicleFlags.bEngineOn)
        return;

    if (m_nVehicleFlags.bLightsOn || bForcedOn || bForcedOff)
    {
        m_bLightOnFR = DoHeadLightEffect(0, matVehicle, true, bForcedOff || !bUseFR);
        m_bLightOnFL = DoHeadLightEffect(0, matVehicle, false, bForcedOff || !bUseFL);

        if (m_bLightOnFR)
            DoHeadLightEffect(1, matVehicle, true, bForcedOff || !bUseFR);

        if (m_bLightOnFL)
            DoHeadLightEffect(1, matVehicle, false, bForcedOff || !bUseFL);

        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, true);

        if (nLightFlags & VEHICLE_LIGHTS_TWIN)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, true);
        }

        if (GetVehicleType() != VEHICLE_TYPE_TRAIN && !bForcedOff)
            DoHeadLightReflection(matVehicle, nLightFlags, bUseFL, bUseFR);

        if (!bForcedOff)
        {
            if (bUseFR || bUseFL)
            {
                if (m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y < 0.45f * 0.45f)
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(),
                                           20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_ON, false, NULL);
                else
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, GetPosition(), matVehicle.GetForward(),
                                           20.0f, 1.0f, 1.0f, 1.0f, CPointLights::FOGEFF_OFF, false, NULL);
            }

            CVector lightPos = GetPosition() - 4.0f * matVehicle.GetForward();
            if (bUseRR || bUseRL)
            {
                if (m_fBrakePedal > 0.0f && !m_nVehicleFlags.bIsHandbrakeOn && pDriver)
                {
                    static float redLight = 0.1f;
                    static float greenLight = 0.02f;
                    static float blueLight = 0.02f;
                    CPointLights::AddLight(CPointLights::PLTYPE_DIRECTIONAL, lightPos, -matVehicle.GetForward(), 10.0f,
                                           redLight, greenLight, blueLight, CPointLights::FOGEFF_OFF, false, this);
                }
            }
        }
    }
    else
    {
        m_bLightOnRR = DoTailLightEffect(0, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, false);
        if (m_bLightOnRR)
            DoTailLightEffect(1, matVehicle, true, bForcedOff || !bUseRR, nLightFlags, false);

        if (nLightFlags & VEHICLE_LIGHTS_TWIN)
        {
            m_bLightOnRL = DoTailLightEffect(0, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, false);
            if (m_bLightOnRL)
                DoTailLightEffect(1, matVehicle, false, bForcedOff || !bUseRL, nLightFlags, false);
        }
    }
}

// PC sets the model to 0 before the big ped's clothes and tests for the model not being loaded first
void CVehicle::FillVehicleWithPeds(bool bBigPeds)
{
    CPed *pNewPed;
    int32 i;
    bool bAddOne;
    int32 MI;
    CPlayerPed *pPlayer = CWorld::Players[0].pPed;
    if (bBigPeds)
    {
        MI = 0;
        CStats::SetStatValue(FAT, 1000.0f);
        pPlayer->GetPlayerData()->m_pClothes->SetModel("afro", CLOTHES_HEAD);
        CClothes::RebuildPlayer(pPlayer, false);
    }
    else
        MI = MODEL_WMOST;
    for (i = -1; i < m_nMaxPassengers; i++)
    {
        // starts false, as libGTASA's DWARF has it (const 0; Android's `= true` then `= false` gives const 1), with
        // libGTASA's rows: the slot test alone (11113), the driver test two lines on with `!(` ahead of its pDriver
        // (11115:10, the `&&` at 18), and the else's store before the next test (11123, eight lines on)
        bAddOne = false;
        if (i == -1)
        {
            if (!(pDriver && pDriver == pPlayer))
                bAddOne = true;
        }
        else
            bAddOne = true;

        if (bAddOne)
        {
            if (!CStreaming::HasModelLoaded(MI))
                CStreaming::RequestModel(MI, STRFLAG_FORCE_LOAD);
            else
            {
                pNewPed = CPopulation::AddPed(PEDTYPE_CIVFEMALE, MI, GetPosition(), false);
                if (i == -1)
                {
                    if (pDriver)
                        delete pDriver;
                    CCarEnterExit::SetPedInCarDirect(pNewPed, this, 0, true);
                }
                else
                {
                    if (pPassengers[i])
                        delete pPassengers[i];
                    int door = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*this, i);
                    CCarEnterExit::SetPedInCarDirect(pNewPed, this, door, false);
                }
            }
        }
    }
}

float CVehicle::GetDooorAngleOpenRatio(const eDoors doorId) const
{
    return 0.0f;
}

void CVehicle::ProcessOpenDoor(CPed *pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId, float fCurrTime)
{
    eDoors DoorId;
    // no default: DoorId is left as it is for any other door
    switch (nDoor)
    {
    case CAR_DOOR_LF:
        DoorId = FRONT_LEFT_DOOR;
        break;
    case CAR_DOOR_LR:
        DoorId = REAR_LEFT_DOOR;
        break;
    case CAR_DOOR_RF:
        DoorId = FRONT_RIGHT_DOOR;
        break;
    case CAR_DOOR_RR:
        DoorId = REAR_RIGHT_DOOR;
        break;
    }

    if (IsDoorMissing(DoorId))
        return;

    float fTimeToBeginOpenDoor;
    float fTimeToEndOpenDoor;
    float fTimeToBeginCloseDoor;
    float fTimeToEndCloseDoor;
    float fDurationCloseDoor;
    float fTimeRatio;

    switch (nAnimId)
    {
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_OUTSIDE,
                                                       fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
        if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
        {
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < fTimeToBeginOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, false);
        break;
    case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_INSIDE,
                                                       fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
        if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
        {
            fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
            fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
            if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        else if (fCurrTime < fTimeToBeginCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        break;
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_OPEN_INSIDE,
                                                       fTimeToBeginOpenDoor, fTimeToEndOpenDoor);
        if (fCurrTime > fTimeToBeginOpenDoor && fCurrTime < fTimeToEndOpenDoor)
        {
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < fTimeToBeginOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        if (fCurrTime > 0.1f && fCurrTime < 0.4f)
        {
            fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.4f)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < 0.1f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
        CVehicleAnimGroupData::ComputeProcessDoorTimes(pHandling->AnimGroup, CVehicleAnimGroup::DOOR_TIME_CLOSE_OUTSIDE,
                                                       fTimeToBeginCloseDoor, fTimeToEndCloseDoor);
        if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
        {
            fDurationCloseDoor = fTimeToEndCloseDoor - fTimeToBeginCloseDoor;
            fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / fDurationCloseDoor;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        else if (fCurrTime < fTimeToBeginCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        break;
    case ANIM_VEH_PULLOUT_LHS:
    case ANIM_VEH_PULLOUT_RHS:
    case ANIM_VEH_PULLOUT_WINDOW:
        switch (nAnimGroupId)
        {
        case ANIM_VEH_STD:
        case ANIM_VEH_LOW:
        case ANIM_VEH_TRK:
        case ANIM_VEH_COACH:
        case ANIM_VEH_BUS:
        case ANIM_VEH_CONVERTIBLE:
        case ANIM_VEH_MTRUCK:
        case ANIM_VEH_STD_HIGH:
        case ANIM_VEH_BFINJ:
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
            break;
        }
        break;
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        switch (nAnimGroupId)
        {
        case ANIM_VEH_STD:
        case ANIM_VEH_LOW:
        case ANIM_VEH_TRK:
        case ANIM_VEH_RUSTLER:
        case ANIM_VEH_COACH:
        case ANIM_VEH_CONVERTIBLE:
        case ANIM_VEH_MTRUCK:
        case ANIM_VEH_STD_HIGH:
        case ANIM_VEH_BFINJ:
            fTimeToBeginOpenDoor = 0.01f;
            fTimeToEndOpenDoor = 0.1f;
            break;
        }
        // The brackets round the first tests (here and below) are libGTASA's (rows 11358/11402: the first test's
        // column one, the `&&`'s two after the bare form's)
        if ((fCurrTime > fTimeToBeginOpenDoor) && fCurrTime < fTimeToEndOpenDoor)
        {
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < fTimeToBeginOpenDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_CLOSE_DOOR_ROLLING:
        switch (nAnimGroupId)
        {
        case ANIM_VEH_STD:
        case ANIM_VEH_LOW:
        case ANIM_VEH_TRK:
        case ANIM_VEH_RUSTLER:
        case ANIM_VEH_COACH:
        case ANIM_VEH_CONVERTIBLE:
        case ANIM_VEH_MTRUCK:
        case ANIM_VEH_STD_HIGH:
        case ANIM_VEH_BFINJ:
            fTimeToBeginOpenDoor = 0.05f;
            fTimeToEndOpenDoor = 0.2f;
            fTimeToBeginCloseDoor = 0.3f;
            fTimeToEndCloseDoor = 0.475f;
            break;
        }
        if ((fCurrTime < fTimeToBeginCloseDoor) && fCurrTime > fTimeToBeginOpenDoor)
        {
            fTimeRatio = (fCurrTime - fTimeToBeginOpenDoor) / (fTimeToEndOpenDoor - fTimeToBeginOpenDoor);
            if (GetDooorAngleOpenRatio(DoorId) < fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToBeginCloseDoor && fCurrTime < fTimeToEndCloseDoor)
        {
            fTimeRatio = 1.0f - (fCurrTime - fTimeToBeginCloseDoor) / (fTimeToEndCloseDoor - fTimeToBeginCloseDoor);
            if (GetDooorAngleOpenRatio(DoorId) > fTimeRatio)
                OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > fTimeToEndCloseDoor)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        if (fCurrTime > 0.1f && fCurrTime < 0.4f)
        {
            fTimeRatio = (fCurrTime - 0.1f) / 0.3f;
            OpenDoor(pPed, nDoor, DoorId, fTimeRatio, true);
        }
        else if (fCurrTime > 0.4f)
            OpenDoor(pPed, nDoor, DoorId, 1.0f, true);
        else if (fCurrTime < 0.1f)
            OpenDoor(pPed, nDoor, DoorId, 0.0f, true);
        break;
    }
}

bool CVehicle::CanPedLeanOut(CPed *pPed) const
{
    // the group as an animation group id here, as elsewhere on PC (`pHandling->AnimGroup + ANIM_VEH_STD`), and tests
    // where Android has a switch
    const int AnimGroup = pHandling->AnimGroup + ANIM_VEH_STD;
    if (AnimGroup == ANIM_VEH_VAN)
        return pPed == pPassengers[0] || pPed == pDriver;
    if (AnimGroup == ANIM_VEH_RUSTLER || AnimGroup == ANIM_VEH_COACH || AnimGroup == ANIM_VEH_BUS ||
        AnimGroup == ANIM_VEH_DOZER || AnimGroup == ANIM_VEH_KART)
        return false;
    if (GetVehicleType() == VEHICLE_TYPE_HELI || GetVehicleType() == VEHICLE_TYPE_PLANE ||
        GetVehicleType() == VEHICLE_TYPE_TRAIN || GetVehicleType() == VEHICLE_TYPE_BOAT)
        return false;
    return true;
}

void CVehicle::SetVehicleCreatedBy(Int32 NewVehicleCreatedBy)
{
    if (VehicleCreatedBy != NewVehicleCreatedBy)
    {
        CCarCtrl::UpdateCarCount(this, true);
        VehicleCreatedBy = NewVehicleCreatedBy;
        CCarCtrl::UpdateCarCount(this, false);
    }
}
