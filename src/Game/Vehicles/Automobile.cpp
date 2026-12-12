// ahead of Automobile.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (853480)
#include "../Core/Camera.h"
#include "../Peds/Ped.h"
#include "Bike.h"
#include "Automobile.h"
#include "Floater.h"
#include "Heli.h"
#include "MonsterTruck.h"
#include "Planes.h"
#include "WaterLevel.h"
#include "handlingMgr.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColData.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Control/carctrl.h"
#include "../Control/remote.h"
#include "../Control/record.h"
#include "../Control/carai.h"
#include "../Control/cheat.h"
#include "../Core/Crime.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/PtrList.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Stats.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/PedIntelligence.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/color.h"
#include "../Renderer/weather.h"
#include "../Renderer/glass.h"
#include <rpmatfx.h>
#include "../Collision/ColLine.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/garages.h"
#include "../Core/Fire.h"
#include "../Core/Wanted.h"
#include "../Core/localisation.h"
#include "../Core/Pools.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/DummyObject.h"
#include "../Peds/copped.h"
#include "../Core/ModelIndices.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/zonecull.h"
#include "../Effects/fx.h"
#include "../Effects/fxUtils.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Weapons/explosion.h"
#include "../Core/ModelIds.h"
#include "../Control/replay.h"

// The file's own .rdata (870fd4-8710d0), after the header constants: cl writes it in definition order, and the
// original's is Android's order of these definitions (Automobile.cpp:87-88, 500-513, 861-868, 2418, 2815-2819,
// 3645-3648, 4328-4330, 4587-4588, 5655, 6863-6869, 7167-7168, 7246-7249, 7308-7312, 7751-7757, 8315), with PC's
// mouse steering after CAR_STEER_SMOOTH_RATE, one block from when this file kept the exe's function order (libGTASA's
// order since #4266; docs/symptoms/2026-11-21-0118). Android's TweakFloats: PC keeps and reads them in its .rdata
static const float BRAKE_TO_REVERSE_DURATION = 20.0f;
static const float DAMAGED_DOOR_MAX_ANGLE = 0.15f;
static const float MAX_RESTING_SPEED = 0.02f;
static const float MAX_LOWER_SPEED = 0.01f;
static const int32 CRAWL_COUNTER = 20;
static const int32 ACTIVE_COUNTER = 60;
static const int32 JACKED_COUNTER = 500;
static const float HYDRAULIC_CRAWL_LENGTH_MULT = 0.7f;
static const float HYDRAULIC_MIN_OVERLAP = 0.1f;
static const float HYDRAULIC_MIN_JACKED_OVERLAP = 0.0f;
static const float HYDRAULIC_STICK_CONTROL_MULT = 1.5f;
static const float HYDRAULIC_DAMPING = 0.1f;
static const float HYDRAULIC_FORCE_MULT = 1.0f;
static const float HYDRAULIC_JACKED_MOVE_DIFF = 0.2f;
static const float LOWRIDER_HYDRAULIC_FORCE_MULT = 1.5f;
static const float LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF = 0.4f;
static const float DEFAULT_COLLISION_MOVERATE = 10.0f;
static const float PACKER_COL_ANGLEMULT = -0.0001f;
static const float DOZER_COL_ANGLEMULT = 0.0002f;
static const float FORKLIFT_MOVE_MULT = 0.0006f;
static const float FORKLIFT_COLLISION_MOVERATE = -10.0f;
static const float FORKLIFT_COLLISION_RETURNRATE = -20.0f;
// CAutomobile::MovingPartStep (#4956): PC's 25 fps frame in time steps, over which PC moves a moving part by a whole
// count, and m_nMovingPartFraction's units in a count
static const float MOVING_PART_FRAME_TIME_STEP = 2.0f;
static const float MOVING_PART_FRACTION_RANGE = 65536.0f;
static const float CAR_DEBRIS_TOWARDCAM_MULT = 5.0f;
static const float BURNOUT_STEER_MULT = -0.002f;
static const float GEARCHANGE_MULT = -0.008f;
static const uint32 GEARCHANGE_INTERVAL = 1000;
static const float SAND_WHEEL_MOVERES_MULT = 0.005f;
static const float SAND_WHEEL_BOGDOWN_LIMIT = 0.3f;
static const float CAR_INAIR_ROTF = 0.0007f;
static const float MTRUCK_INAIR_ROTF = 0.0025f;
static const float CAR_INAIR_ROTLIM = 0.02f;
static const float CAR_INAIR_MOUSE_MULT = 0.02f;
// the time step of PC's 25 fps frame, the frame the mouse's movement is scaled to in the air (#4956)
static const float CAR_INAIR_MOUSE_TIME_STEP = 2.0f;
static const float PLAYERCAR_WHEELTILT_MULT = -1.0f;
static const float PLAYERCAR_WHEELSTEER_MULT = 0.6f;
static const float KART_WHEEL_WIDTH_MULT = 3.0f;
static const float CEMENT_TILT_ANGLE = -0.17453294f;
static const float CEMENT_ROT_SPEED_MULT = 0.02f;
static const float CAR_STEER_SMOOTH_RATE = 0.2f;
// PC's mouse steering (Android has none of it, so no names), as Bike.cpp's and QuadBike.cpp's
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was fConst_87105c)
static const float CAR_MOUSE_STEER_MULT = -0.0035f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was fConst_871060)
static const float CAR_MOUSE_STEER_RETURN_LIMIT = 0.7f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was fConst_871064)
static const float CAR_MOUSE_STEER_RETURN_RATE = 0.975f;
static const float TANK_GUN_ELEVATION = 0.2617994f;
static const float TANK_ROTATE_RATE = 0.015f;
static const float TANK_ELEVATE_RATE = 0.005f;
// DEGTORAD(35.0f) and DEGTORAD(-7.0f) written out, as the macro is defined further down: Android's literals
// (Automobile.cpp:6866-6867, 0.6108653f and -0.122173056f) are one bit off in the last place
static const float TANK_ELEVATE_MAX = 35.0f * PI / 180.0f;
static const float TANK_ELEVATE_MIN = -7.0f * PI / 180.0f;
static const float TANK_ELEVATE_MIN_REVERSE = -0.05235988f;
static const float TANK_RECOIL_FORCE_MULT = -0.1f;
static const float NOS_USE_RATE = 0.001f;
static const float NOS_COOL_RATE = 0.001f;
static const float TOWTRUCK_HOIST_SPEED_DOWN = 6.0f;
static const float TOWTRUCK_HOIST_SPEED_UP = 2.0f;
// ProcessAI's on-rails wheel turn (#4956): the share of ProcessWheelRotation's turn a time step added a time step
// (all of it once a frame at PC's 25 fps)
static const float ON_RAILS_WHEEL_TURN_PER_TIME_STEP = 0.5f;
static const float TOWTRUCK_PICKUP_LIMIT_XY = 0.5f;
static const float TOWTRUCK_PICKUP_LIMIT_Z = 1.0f;
static const float CAR_TOWBAR_OFFSET_Y = -0.5f;
static const float TOWTRUCK_OFFSET_Y = -1.05f;
// Android's (Automobile.cpp:7310). K: nothing on PC reads it, and cl drops an unread static const float, where the
// original has it (8710a4), so it has external linkage
extern const float TOWTRUCK_OFFSET_Z;
const float TOWTRUCK_OFFSET_Z = 1.0f;
static const float TRACTOR_OFFSET_Y = -0.6f;
static const float TRACTOR_OFFSET_Z = 0.5f;
static const float WHEEL_RATIO_BURST_MULT = 0.25f;
static const float WHEEL_RATIO_SINK_IN_SAND = 0.3f;
static const float WHEEL_RATIO_SINK_IN_SAND_OA1 = 0.2f;
static const float WHEEL_RATIO_SINK_IN_SAND_OA2 = 0.15f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_MULT = 0.3f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_DIST = 1.5f;
static const float WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED = 0.3f;
static const float KART_WHEEL_SKID_MULT = 1.5f;

// The file's .data (8d3138-8d31b0), in the original's order: the scalars, Android's line order but for the tow truck's
// rotation and wire length ahead of DEFAULT_COLLISION_EXTENDLIMIT, then the CVectors (PACKER_COL_PIVOT on), which cl
// lays out after them wherever they're defined. Android's MOVE_UNDERWATER_*, nTestRotateAxis and DOZER_COL_PIVOT have
// no reader on PC, but the original's .data has them.
float CAR_BALANCE_MULT = 0.08f;
uint16 TOWTRUCK_HOIST_DOWN_LIMIT = 20000;
uint32 TOWTRUCK_HOIST_UP_LIMIT = 10000;
float TOWTRUCK_ROT_ANGLE = 0.4f;
float TOWTRUCK_WIRE_LENGTH = 1.0f;
int16 DEFAULT_COLLISION_EXTENDLIMIT = 2500;
float FRONT_DAMAGE_MAG_MIN_BONNET = 0.3f;
float FRONT_DAMAGE_MAG_MIN_WSCREEN = 0.2f;
float FRONT_DAMAGE_MAG_MIN_WING = 0.35f;
float MOVE_UNDERWATER_CAR_COB = -0.3f;
float MOVE_UNDERWATER_BUBBLE_MOVESPDSQR = 0.02f;
int16 nTestRotateAxis = 1;
float fBurstForceMult = 0.03f;
uint32 TIGER_GUNFIRE_RATE = 60;
float ROLL_ONTO_WHEELS_FORCE = 0.0025f;

// The file's plain .bss, defined last to first as the original has it (c1bfd0-c1bfdc). Android's fTestRotateAngle has
// no reader on PC or Android; the original has an unread dword between the other two, which fits it. Android's
// bHeliControl, a bool, has no reader either, so whether PC has it in the padding there isn't known.
static RwTexture *pOldMatTexture;
float fTestRotateAngle;
Bool8 CAutomobile::m_sAllTaxiLights;

CVector PACKER_COL_PIVOT(0.0f, 0.0f, 2.0f);
// Android's, after PACKER_COL_PIVOT (8d3180): nothing on PC reads it
CVector DOZER_COL_PIVOT(0.0f, 1.0f, -0.5f);

CColPoint aAutomobileColPoints[RHINO_NUM_SUSPENSION_LINES];

static const CVector vecTURRET_CENTRE(0.0f, -1.394f, 2.296f);
static const CVector vecBARREL_END(0.0f, 2.95f, 2.97f);
static const CVector vecTURBAR = vecBARREL_END - vecTURRET_CENTRE;
CVector TIGER_GUN_POS(0.0f, 0.5f, 0.2f);

// in the original's DWARF (Android's handlingMgr.h)
static const uint8 nNumWheels = 4;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Automobile.cpp has 458 of their 460 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

RwObject *GetCurrentAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags(pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

CAutomobile::CAutomobile(int nModelIndex, UInt8 CreatedBy, UInt8 DoSuspensionLines)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_CAR;
    m_BlowUpTimer = 0.0f;
    nBrakesOn = 0;

    // PC tests the flag with an if/else, where Android converts it to a bool
    if (m_sAllTaxiLights)
        m_nAutomobileFlags.bTaxiLight = true;
    else
        m_nAutomobileFlags.bTaxiLight = false;
    m_nAutomobileFlags.bShouldNotChangeColour = false;
    m_nAutomobileFlags.bWaterTight = false;
    m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown = false;
    m_nAutomobileFlags.bCanBeVisiblyDamaged = true;
    m_nAutomobileFlags.bTankExplodesCars = true;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nAutomobileFlags.bIsMonsterTruck = false;

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    if ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (CGeneral::GetRandomNumber() & 3) == 0)
    {
        AddVehicleUpgrade(MI_HYDRAULICS);
    }

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    fBrakeCount = BRAKE_TO_REVERSE_DURATION;
    m_fGasPedalAudioRevs = 0.0f;
    m_fEngineRevs = 0.0f;
    m_fEngineForce = 0.0f;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;

    if (pHandling->mFlags & MF_IS_VAN)
        m_nVehicleFlags.bIsVan = true;
    if (pHandling->mFlags & MF_IS_BIG)
        m_nVehicleFlags.bIsBig = true;
    if (pHandling->mFlags & MF_IS_BUS)
        m_nVehicleFlags.bIsBus = true;
    if (pHandling->mFlags & MF_IS_LOW)
        m_nVehicleFlags.bLowVehicle = true;

    if (m_nVehicleFlags.bIsBus)
    {
        Door[FRONT_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);

        RwObject *pRwObject;

        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]);
        rwObjectSetFlags(pRwObject, 0);
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]);
        rwObjectSetFlags(pRwObject, 0);
    }
    else if (m_nVehicleFlags.bIsVan)
    {
        Door[REAR_LEFT_DOOR].Init(-HALFPI, 0.0f, DOOR_DIRN_POS_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(HALFPI, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[REAR_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[REAR_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    if (pHandling->mFlags & MF_REVERSE_BONNET)
        Door[BONNET].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);
    else
        Door[BONNET].Init(PI * 0.3f, 0.0f, DOOR_DIRN_POS_Y, DOOR_AXIS_X, DOOR_FLAG_BONNET);

    if (pHandling->mFlags & MF_HANGING_BOOT)
        Door[BOOT].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else if (pHandling->mFlags & MF_TAILGATE_BOOT)
        Door[BOOT].Init(HALFPI, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_X, DOOR_FLAG_LATCHES);
    else
        Door[BOOT].Init(-PI * 0.3f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_X, DOOR_FLAG_LATCHES);

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    for (int i = 0; i < MAX_DOORS; i++)
        DoorRotation[i] = CGeneral::GetRandomNumberInRange(-DAMAGED_DOOR_MAX_ANGLE, DAMAGED_DOOR_MAX_ANGLE);

    if (GetModelIndex() == MODEL_TOWTRUCK && m_aCarNodes[CAR_MISC_B])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_MISC_B, 2, 1.0f);
    }
    else if (GetModelIndex() == MODEL_TRACTOR && m_aCarNodes[CAR_BOOT])
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(CAR_BOOT, 1, 1.0f);
    }

    if (hFlagsLocal & HF_SWINGING_CHASSIS)
    {
        ChassisDoor.m_nDoorState = 1;

        float fMaxAngle = 0.02f;
        if (GetModelIndex() == MODEL_COPCARVG || GetModelIndex() == MODEL_ESPERANT)
            fMaxAngle = 0.03f;
        else if (GetModelIndex() == MODEL_STRETCH)
            fMaxAngle = 0.01f;

        ChassisDoor.Init(fMaxAngle * PI, fMaxAngle * -PI, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z,
                         DOOR_FLAG_SPRING | DOOR_FLAG_KEEP_STATE);
    }
    else if (GetModelIndex() == MODEL_FIRELA)
    {
        ChassisDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_KEEP_STATE | DOOR_FLAG_SLOW);
        ChassisDoor.m_nDoorState = 1;
    }

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    ZRot = ZRotSpeed = 0.0f;

    m_nBusDoorTimer = 0;
    m_nBusDoorStart = 0;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    pEntityThatSetUsOnFire = NULL;

    m_fGasPedalAudioRevs = 0.0f;

    fPrevSpeed = 0.0f;
    m_nSuspensionHydraulics = 0;
    m_nOldSuspensionHydraulics = 0;
    m_nMovingPartFraction = 0;

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aGroundPhysicalPtrs[i] = NULL;
        m_aGroundOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        m_aWheelRatios[i] = 1.0f;
        m_aRatioHistory[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelAngularVelocity[i] = 0.0f;
        m_aWheelLongitudinalSlip[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;

        aWheelSkidmarkType[i] = SKIDMARKTYPE_DEFAULT;
        bWheelBloody[i] = false;
        // A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): PC (and Android) leave bMoreSkidMarks
        // as the pool's slot held it (the last car's, or a byte of another vehicle type), and PreRender reads it for
        // every wheel, also before ProcessControl has set it, which is undefined for a bool that isn't 0 or 1. It
        // starts false, as bWheelBloody does and as a new pool slot holds it on PC
        bMoreSkidMarks[i] = false;
    }

    nNoOfContactWheels = 0;
    m_nDriveWheelsOnGround = 0;
    m_nDriveWheelsOnGroundLastFrame = 0;
    m_fHeightAboveRoad = 0.0f;
    m_fRearHeightAboveRoad = 0.0f;
    m_fExtraTractionMult = 1.0f;
    m_fTyreTemp = 1.0f;

    if (DoSuspensionLines)
        SetupSuspensionLines();

    SetStatus(STATUS_SIMPLE);
    m_nNumPassengers = 0;

    if (m_eDoorLockState == CARLOCK_UNLOCKED)
    {
        if (IsLawEnforcementVehicle())
            m_eDoorLockState = CARLOCK_LOCKED_INITIALLY;
    }

    GunOrientation = 0.0f;
    GunElevation = 0.05f;
    PropRotate = 0.0f;
    HeliRequestedOrientation = -1.0f;
    m_HarvesterTimer = 0;
    RightDoorOpenForDriveBys = 0.0f;
    LeftDoorOpenForDriveBys = 0.0f;

    // Model -2 isn't a real model, so this test is dead code in the original
    if (m_nModelIndex == -2)
    {
        RwObject *pWheel = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        rwObjectSetFlags(pWheel, 0);

        if (m_nModelIndex == -2)
        {
            CMatrix matrix;
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
            CMatrix mat2(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
            CVector vecFLeft = mat2.GetTranslate();
            vecFLeft.y = 0.0f;
            vecFLeft.x += 0.1f;
            matrix.SetTranslate(vecFLeft);
            matrix.UpdateRW();
        }
    }
    else if (m_nModelIndex == MODEL_RHINO)
    {
        m_nPhysicalFlags.bNotDamagedByBullets = true;
        m_nPhysicalFlags.bIgnoresExplosions = true;
    }

    m_pFxSysNitro1 = NULL;
    m_pFxSysNitro2 = NULL;

    m_VehicleAudioEntity.Initialise(this);

    m_heliDustRatio = 0.0f;
    m_statusWhenEngineBlown = 0;
}

CAutomobile::~CAutomobile()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    StopNitroEffect();

    m_VehicleAudioEntity.Terminate();
}

// GetCarRoll's conversion has its operations at one column (11795), Maths.h's RADTODEG. Its DWARF has one local,
// fRoll, declared at 11791 with the inlined Magnitude2D call, so fRoll holds the magnitude first. ProcessControlInputs'
// and ProcessControl's steering lock conversions have both operations at one column (8538, 5622), Maths.h's DEGTORAD

void CAutomobile::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CAutomobile::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    for (int32 i = 0; i < MAX_CAR_NODES; i++)
        m_aCarNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aCarNodes);
}

void CAutomobile::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    bool bFirstTime = false;
    if (pColData->m_pLineArray == NULL)
    {
        if (GetModelIndex() == MODEL_RHINO)
            pColData->m_nNoOfLines = RHINO_NUM_SUSPENSION_LINES;
        else
            pColData->m_nNoOfLines = MAX_WHEELS;

        pColData->m_pLineArray = (CColLine *)CMemoryMgr::Malloc(pColData->m_nNoOfLines * sizeof(CColLine), 0);
        bFirstTime = true;
    }

    int16 i;
    bool bFrontWheel = true;  // unused
    for (i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn;

        pModelInfo->GetWheelPosn(i, posn, false);

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            if (posn.x > 0.0f) posn.x += 0.15f;
            else posn.x -= 0.15f;
        }

        m_aWheelSuspensionHeights[i] = posn.z;

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;
        // the operand orders here and in the heights below are libGTASA's columns: 656 has the unary minus at 13 and
        // the upper limit's load at 25; 678, 682 and 690 start with the negated term too, and 677/681 put 4.0f first
        posn.z += -pHandling->fSuspensionUpperLimit + pHandling->fSuspensionLowerLimit -
                  pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    if (GetVehicleAppearance() == APR_PLANE || GetVehicleAppearance() == APR_HELI)
    {
    }

    float fStart = pColData->m_pLineArray[FRONT_LEFT_WHEEL].m_vecStart.z;
    float fLength = m_fSuspensionLength[FRONT_LEFT_WHEEL];
    fLength *= 1.0f - 1.0f / (4.0f * pHandling->fSuspensionForce);
    m_fHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(true) * 0.5f;
    fStart = pColData->m_pLineArray[REAR_RIGHT_WHEEL].m_vecStart.z;
    fLength = m_fSuspensionLength[REAR_RIGHT_WHEEL];
    fLength *= 1.0f - 1.0f / (4.0f * pHandling->fSuspensionForce);
    m_fRearHeightAboveRoad = -fStart + fLength + pModelInfo->GetWheelScale(false) * 0.5f;

    for (i = 0; i < MAX_WHEELS; i++)
        m_aWheelSuspensionHeights[i] =
            -m_fHeightAboveRoad + pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f;

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;

    float fMaxDist = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fMaxDist)
        colModel.GetBoundSphere().m_fRadius = fMaxDist;

    if (m_nModelIndex == MODEL_RCBANDIT)
    {
        colModel.GetBoundSphere().m_fRadius = 2.0f;
        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
            pColData->m_pSphereArray[i].m_fRadius = 0.3f;
    }

    if ((pHandling->mFlags & MF_FORCE_GRND_CLEARANCE) && bFirstTime)
    {
        float MIN_CLEARANCE_ON_MODEL = 0.25f;
        if (GetModelIndex() == MODEL_KART)
            MIN_CLEARANCE_ON_MODEL = 0.12f;

        float fMinPos = MIN_CLEARANCE_ON_MODEL - m_fHeightAboveRoad;
        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fMinPos)
            {
                if (pColData->m_pSphereArray[i].m_fRadius > 0.4f)
                    pColData->m_pSphereArray[i].m_fRadius =
                        CMaths::Max(0.4f, pColData->m_pSphereArray[i].m_vecCentre.z - fMinPos);

                pColData->m_pSphereArray[i].m_vecCentre.z = fMinPos + pColData->m_pSphereArray[i].m_fRadius;
            }
        }
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        for (int nSide = 0; nSide < 2; nSide++)
        {
            for (int nLine = 0; nLine < MAX_WHEELS; nLine++)
            {
                // Android has fMinMult first and fMaxMult = 1.0f - fMinMult. The original's fxch after the fsub needs a
                // third value on the x87 stack besides the two multipliers: the product's common-subexpression
                // temporary, which only the product written twice makes (`x87 node ... tv -> stack` ahead of both)
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
                // libGTASA's DWARF declares fMinMult (737, its initialiser's row) before fMaxMult
                // (738); in that order cl 13 is 256 bytes off from +3cd
                float fMaxMult = 1.0f - (nLine + 1) * 0.2f;
                float fMinMult = (nLine + 1) * 0.2f;
                pColData->m_pLineArray[RHINO_LEFT_ROAD_WHEEL_LINE + nSide * RHINO_ROAD_WHEELS_PER_SIDE + nLine]
                    .m_vecStart = fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecStart +
                                  fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecStart;
                pColData->m_pLineArray[RHINO_LEFT_ROAD_WHEEL_LINE + nSide * RHINO_ROAD_WHEELS_PER_SIDE + nLine]
                    .m_vecEnd = fMaxMult * pColData->m_pLineArray[nSide * 2].m_vecEnd +
                                fMinMult * pColData->m_pLineArray[nSide * 2 + 1].m_vecEnd;
            }
        }
    }
}

// the hydraulics' counter's step (#4956): PC's 25 fps frame, 40 ms
#define HYDRAULIC_COUNTER_INTERVAL_MS 40

/* PC's (done): the standard length is multiplied in each arm, (upper - lower) * mult (`*=` in each arm makes cl pick the
   constant and multiply once); the stopped limits are (1.0f - HYDRAULIC_CRAWL_LENGTH_MULT) * fStdLength * 0.5f from the
   standard ones (Android folds it to 0.15f); the lowering test is `< ACTIVE_COUNTER + 1` (`cmp cx, 3Dh; jae`, where
   `<= ACTIVE_COUNTER` gives `cmp cx, 3Ch; ja`); the control array is cleared from [3] down to [0]. The jacked upper limit's
   Max is an `if (fJackedUpper < X)` (`test ah, 5; jp`, where CMaths::Max gives `test ah, 41h; je`) */
void CAutomobile::HydraulicControl()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    float fWheelRad = pModelInfo->m_wheelScale * 0.5f;
    float aWheelColPts[MAX_WHEELS];

    if (GetStatus() != STATUS_PLAYER)
    {
        if (GetStatus() != STATUS_PHYSICS || VehicleCreatedBy != MISSION_VEHICLE || m_nSpecialColModel < 0)
            return;
    }

    if (hFlagsLocal & HF_HYDRAULICS_NOT_AVAILABLE)
        return;

    float fStdUpper, fStdLower, fStdLength;
    float fJackedUpper, fJackedLower, fJackedLength;
    uint16 i;
    uint16 setting = 0;  // unused: libGTASA's DWARF (795, const 0)
    CVector posn;

    CPlayerPed *pPlayerPed = NULL;
    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver && pDriver->IsPlayer())
            pPlayerPed = (CPlayerPed *)pDriver;

        if (CGameLogic::GameState != CGameLogic::GAMESTATE_PLAYING)
            return;
    }

    if (!GetSpecialColModel())
        return;

    CColModel &colModel = CVehicle::m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper >= 100.0f)
    {
        float fLowestSphereZ = 0.0f;
        for (int i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius < fLowestSphereZ)
                fLowestSphereZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
        }

        pModelInfo->GetWheelPosn(0, posn, false);
        fLowestSphereZ -= posn.z;

        fStdUpper = pHandling->fSuspensionUpperLimit;
        fStdLower = pHandling->fSuspensionLowerLimit;
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
            fStdLength = (fStdUpper - fStdLower) * LOWRIDER_HYDRAULIC_FORCE_MULT;
        else
            fStdLength = (fStdUpper - fStdLower) * HYDRAULIC_FORCE_MULT;

        fStdUpper = fStdLower + fStdLength;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper = fStdUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower = fStdLower;

        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            fJackedUpper = fStdUpper - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - LOWRIDER_HYDRAULIC_JACKED_MOVE_DIFF;
        }
        else
        {
            fJackedUpper = fStdUpper - HYDRAULIC_JACKED_MOVE_DIFF;
            fJackedLower = fStdLower - HYDRAULIC_JACKED_MOVE_DIFF;
        }

        {
            float fMinJacked = fLowestSphereZ + HYDRAULIC_MIN_JACKED_OVERLAP;
            if (fJackedUpper < fMinJacked)
                fJackedUpper = fMinJacked;
        }
        fJackedLength = fJackedUpper - fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper = fJackedUpper;
        m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower = fJackedLower;

        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper =
            fStdUpper - (1.0f - HYDRAULIC_CRAWL_LENGTH_MULT) * fStdLength * 0.5f;
        m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower =
            fStdLower + (1.0f - HYDRAULIC_CRAWL_LENGTH_MULT) * fStdLength * 0.5f;

        fLowestSphereZ = fWheelRad + fLowestSphereZ;
        if (m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower > fLowestSphereZ - HYDRAULIC_MIN_OVERLAP)
        {
            float fMoveDown =
                m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower - (fLowestSphereZ - HYDRAULIC_MIN_OVERLAP);
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper -= fMoveDown;
            m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower -= fMoveDown;
        }
    }
    else
    {
        fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStdUpper;
        fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStdLower;
        fStdLength = fStdUpper - fStdLower;
        fJackedUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedUpper;
        fJackedLower = m_aSpecialHydraulicData[m_nSpecialColModel].fJackedLower;
        fJackedLength = fJackedUpper - fJackedLower;
    }

    bool bResetHistory = false;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The counter that keeps the
    // hydraulics up counts frames: once the car is still, it drops by one a frame from ACTIVE_COUNTER (after the stick)
    // or CRAWL_COUNTER (after driving), and at 0 the car sinks to its parked height. So the shorter the frame, the
    // sooner it sinks: a Savanna stayed up 2.4 s after the stick at 25 fps, 0.49 at 140 and 0.06 at 1000, and 0.76 s
    // after stopping at 25 fps, 0.14 at 140 and 0.02 at 1000. Here the counter moves only on a frame that starts a
    // new 40 ms (PC's 25 fps frame) of the game clock, so it counts 40 ms; at 25 fps nothing changes
    bool bHydraulicsTick = CTimer::IsNewStep(HYDRAULIC_COUNTER_INTERVAL_MS);
    if (m_nSuspensionHydraulics < CRAWL_COUNTER && fPrevSpeed > MAX_RESTING_SPEED && GetGasPedal() != 0.0f)
    {
        if (m_nSuspensionHydraulics == 0)
        {
            m_nSuspensionHydraulics = CRAWL_COUNTER;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_ON, 0.0f);
            bResetHistory = true;
        }
        else if (bHydraulicsTick)
            m_nSuspensionHydraulics++;
    }
    else if (m_nSuspensionHydraulics > 0 && m_nSuspensionHydraulics < ACTIVE_COUNTER + 1 &&
             fPrevSpeed < MAX_LOWER_SPEED && bHydraulicsTick)
    {
        m_nSuspensionHydraulics--;
        if (m_nSuspensionHydraulics == 0)
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_OFF, 0.0f);
    }

    if (pPlayerPed && pPlayerPed->GetPadFromPlayer()->HornJustDown())
    {
        if (m_nSuspensionHydraulics < JACKED_COUNTER)
            m_nSuspensionHydraulics = JACKED_COUNTER;
        else
            m_nSuspensionHydraulics = ACTIVE_COUNTER;

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fJackedUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fJackedLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fJackedLength;
                m_fLineLength[i] = fWheelRad + fJackedLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            bResetHistory = true;
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
        }
        else
        {
            for (i = 0; i < MAX_WHEELS; i++)
            {
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fStdUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fStdLength;
                pColData->m_pLineArray[i].m_vecEnd = posn;
                m_fSuspensionLength[i] = fStdLength;
                m_fLineLength[i] = fWheelRad + fStdLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }
    else
    {
        float fControlArray[MAX_WHEELS] = {1.0f, 1.0f, 1.0f, 1.0f};
        float fNewUpper, fNewLength;
        float fOldLowerPos;
        float fMaxLineEndDelta = 0.0f;

        if (GetStatus() == STATUS_PHYSICS)
        {
            fControlArray[FRONT_LEFT_WHEEL] =
                m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_LEFT_WHEEL];
            fControlArray[REAR_LEFT_WHEEL] = m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_LEFT_WHEEL];
            fControlArray[FRONT_RIGHT_WHEEL] =
                m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_RIGHT_WHEEL];
            fControlArray[REAR_RIGHT_WHEEL] =
                m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_RIGHT_WHEEL];
        }
        else if (pPlayerPed && !pPlayerPed->GetPadFromPlayer()->GetHydraulicJump())
        {
            float fGunLR = pPlayerPed->GetPadFromPlayer()->GetCarGunLeftRight();
            float fGunUD = pPlayerPed->GetPadFromPlayer()->GetCarGunUpDown();

            float fStickMag =
                CMaths::Sqrt(fGunLR * fGunLR + fGunUD * fGunUD) * HYDRAULIC_STICK_CONTROL_MULT / PAD_STICK_RANGE;
            static float HYDRAULIC_STICK_ROTATE_ANGLE = -PI / 4.0f;
            float fStickAngle = CMaths::ATan2(fGunLR, fGunUD) + HYDRAULIC_STICK_ROTATE_ANGLE;

            float fControl_3_0 = CMaths::Cos(fStickAngle) * fStickMag;
            float fControl_2_1 = CMaths::Sin(fStickAngle) * fStickMag;

            fControlArray[FRONT_LEFT_WHEEL] = CMaths::Max(0.0f, -fControl_3_0);
            fControlArray[REAR_LEFT_WHEEL] = CMaths::Max(0.0f, -fControl_2_1);
            fControlArray[FRONT_RIGHT_WHEEL] = CMaths::Max(0.0f, fControl_2_1);
            fControlArray[REAR_RIGHT_WHEEL] = CMaths::Max(0.0f, fControl_3_0);
        }

        if (m_nSuspensionHydraulics >= JACKED_COUNTER)
        {
            // the jacked count's 4 steps, 40 ms each, as above
            if (m_nSuspensionHydraulics < JACKED_COUNTER + HYDRAULIC_JACKED_STEPS && bHydraulicsTick)
                m_nSuspensionHydraulics++;

            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fJackedUpper + (fStdUpper - fJackedUpper) * fControlArray[i];
                fNewLength = fJackedLength + (fStdLength - fJackedLength) * fControlArray[i];

                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - m_aWheelRatios[i] * m_fLineLength[i];

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }
        else
        {
            if (fControlArray[FRONT_LEFT_WHEEL] != 0.0f || fControlArray[REAR_LEFT_WHEEL] != 0.0f ||
                fControlArray[FRONT_RIGHT_WHEEL] != 0.0f || fControlArray[REAR_RIGHT_WHEEL] != 0.0f)
            {
                if (m_nSuspensionHydraulics == 0)
                {
                    fControlArray[REAR_RIGHT_WHEEL] = 0.0f;
                    fControlArray[FRONT_RIGHT_WHEEL] = 0.0f;
                    fControlArray[REAR_LEFT_WHEEL] = 0.0f;
                    fControlArray[FRONT_LEFT_WHEEL] = 0.0f;
                }
                m_nSuspensionHydraulics = ACTIVE_COUNTER;
            }
            else if (m_nSuspensionHydraulics == 0)
            {
                fStdUpper = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedUpper;
                fStdLower = m_aSpecialHydraulicData[m_nSpecialColModel].fStoppedLower;
                fStdLength = fStdUpper - fStdLower;
            }

            for (i = 0; i < MAX_WHEELS; i++)
            {
                if (fControlArray[i] > 1.0f)
                    fControlArray[i] = 1.0f;

                fNewUpper = fStdUpper + (fJackedUpper - fStdUpper) * fControlArray[i];
                fNewLength = fStdLength + (fJackedLength - fStdLength) * fControlArray[i];

                // the bracketed product is one more paren node, which renumbers C2's pointer temporaries: the four
                // loops' products order their two member reads by those numbers mod 4 (the commute log)
                aWheelColPts[i] = pColData->m_pLineArray[i].m_vecStart.z - (m_aWheelRatios[i] * m_fLineLength[i]);

                pModelInfo->GetWheelPosn(i, posn, false);

                posn.z += fNewUpper;
                pColData->m_pLineArray[i].m_vecStart = posn;
                posn.z -= fWheelRad + fNewLength;

                if (CMaths::Abs(posn.z - pColData->m_pLineArray[i].m_vecEnd.z) > CMaths::Abs(fMaxLineEndDelta))
                    fMaxLineEndDelta = posn.z - pColData->m_pLineArray[i].m_vecEnd.z;

                pColData->m_pLineArray[i].m_vecEnd = posn;

                m_fSuspensionLength[i] = fNewLength;
                m_fLineLength[i] = fWheelRad + fNewLength;

                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                {
                    m_aWheelRatios[i] = (pColData->m_pLineArray[i].m_vecStart.z - aWheelColPts[i]) / m_fLineLength[i];
                    if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
                }
            }
        }

        if (fJackedLower - fStdLower != 0.0f && CMaths::Abs(fMaxLineEndDelta / (fJackedLower - fStdLower)) > 0.01)
        {
            fOldLowerPos = (fMaxLineEndDelta + (fJackedLower - fStdLower)) * 0.5f / (fJackedLower - fStdLower);
            if (fOldLowerPos < 0.0f)
                fOldLowerPos = 0.0f;
            else if (fOldLowerPos > 1.0f)
                fOldLowerPos = 1.0f;

            if (fOldLowerPos < 0.4f || fOldLowerPos > 0.6f)
                bResetHistory = true;

            static float TRIGGER_MOVEMENT_DOWN = 0.05f;
            static float TRIGGER_MOVEMENT_UP = 0.05f;
            static float TRIGGER_MOVEMENT_UP_SLOW = 0.025f;
            if (fOldLowerPos < 0.5f - CTimer::GetTimeStep() * TRIGGER_MOVEMENT_DOWN)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_TRIGGER, 0.0f);
            else if (fOldLowerPos > CTimer::GetTimeStep() * TRIGGER_MOVEMENT_UP_SLOW + 0.5f)
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_SUSPENSION_HYDRAULIC, 0.0f);
        }
    }

    if (bResetHistory)
    {
        for (i = 0; i < MAX_WHEELS; i++)
        {
            float tempRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            m_aRatioHistory[i] = (m_aWheelRatios[i] - tempRatio) / (1.0f - tempRatio);
        }
    }

    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_LEFT_WHEEL] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_LEFT_WHEEL] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_RIGHT_WHEEL] = 0.0f;
    m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_RIGHT_WHEEL] = 0.0f;
}

// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The moving parts (the forklift's
// forks, the Dozer's blade, the Dumper's bed, the Packer's ramp, the Andromada's ramp, the cement truck's chute and the
// firela's ladder, the tow truck's hoist, the Hydra's nozzles) keep their position in m_nSuspensionHydraulics, a whole
// number, and PC adds its move a frame (a speed times the time step) truncated to a whole number: the higher the
// frame rate, the more of each frame's move is lost. The forks took 5.0 s to rise at 25 fps, 5.2 at 60 and 120, 8.3 at
// 300 and never moved from about 500 fps up. Here the move a time step is PC's whole move in a 25 fps frame (2.0 of
// time step, truncated as PC truncates it) shared out over the time step, with the fraction of a count carried to the
// next frame: at 25 fps the move is PC's to the count
int16 CAutomobile::MovingPartStep(float fMovePerTimeStep)
{
    float fMovePerFrame = (float)(int16)(fMovePerTimeStep * MOVING_PART_FRAME_TIME_STEP);
    float fMove = fMovePerFrame * CTimer::GetTimeStep() / MOVING_PART_FRAME_TIME_STEP +
                  m_nMovingPartFraction / MOVING_PART_FRACTION_RANGE;
    float fWhole = CMaths::Floor(fMove);
    m_nMovingPartFraction =
        (uint16)CMaths::Min(MOVING_PART_FRACTION_RANGE - 1.0f, (fMove - fWhole) * MOVING_PART_FRACTION_RANGE);
    return (int16)fWhole;
}

/* PC's, written from the asm (6a1460): Android caches the pad's up and down in fCarGunUpDown, and PC asks the pad each
   time, and its moves are int16s. The 524 and 544 code comes first and returns, as libGTASA's rows show (1255-1264,
   then the rest one level out) */
bool CAutomobile::UpdateMovingCollision(float fScriptControl)
{
    CPad *pPad = NULL;

    if (GetModelIndex() == MODEL_PACKER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_CEMENT ||
        GetModelIndex() == MODEL_ANDROM || GetModelIndex() == MODEL_FORKLIFT)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    if (GetStatus() != STATUS_PLAYER)
    {
        if (VehicleCreatedBy != MISSION_VEHICLE || fScriptControl < 0.0f)
            return false;

        if (GetModelIndex() != MODEL_PACKER && GetModelIndex() != MODEL_DOZER && GetModelIndex() != MODEL_DUMPER && GetModelIndex() != MODEL_CEMENT &&
            GetModelIndex() != MODEL_ANDROM && GetModelIndex() != MODEL_FIRELA && GetModelIndex() != MODEL_FORKLIFT)
            return false;
    }
    else
    {
        if (pDriver == NULL || !pDriver->IsPlayer() || CGameLogic::GameState != CGameLogic::GAMESTATE_PLAYING)
            return false;

        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
    }

    if (GetModelIndex() == MODEL_CEMENT || GetModelIndex() == MODEL_FIRELA)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else if (pPad)
        {
            // the move's fraction carried (MovingPartStep)
            if (pPad->GetCarGunUpDown() < -10.0f)
            {
                m_nSuspensionHydraulics = CMaths::Min(
                    (float)DEFAULT_COLLISION_EXTENDLIMIT,
                    (float)(m_nSuspensionHydraulics -
                            MovingPartStep((2 * pPad->GetCarGunUpDown()) * DEFAULT_COLLISION_MOVERATE / PAD_STICK_RANGE)));
            }
            else if (m_nSuspensionHydraulics > 0)
            {
                m_nSuspensionHydraulics = CMaths::Max(
                    0.0f, (float)(m_nSuspensionHydraulics -
                                  MovingPartStep((pPad->GetCarGunUpDown() + 100) * DEFAULT_COLLISION_MOVERATE / PAD_STICK_RANGE)));
            }
        }
        return false;
    }

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel &colModelDefault = pModelInfo->GetColModel();
    CCollisionData *pColDataDefault = colModelDefault.GetCollisionData();

    if (!GetSpecialColModel())
        return false;

    CColModel &colModel = m_aSpecialColModel[m_nSpecialColModel];
    CCollisionData *pColData = colModel.GetCollisionData();

    int32 i;
    bool bMovedStuff = false;
    CVector vecTempVertex;
    CVector vecPivot;

    if (fScriptControl >= 0.0f || (pPad && CMaths::Abs(pPad->GetCarGunUpDown()) > 10.0f))
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        if (fScriptControl >= 0.0f)
        {
            m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT * fScriptControl;
        }
        else
        {
            float fMoveRate = DEFAULT_COLLISION_MOVERATE;
            float fHydraulics;  // unused: the DWARF has it with no location
            // PC's rates are negative, and it tests the other way round
            if (GetModelIndex() == MODEL_FORKLIFT)
                fMoveRate = pPad->GetCarGunUpDown() < 0.0f ? FORKLIFT_COLLISION_MOVERATE : FORKLIFT_COLLISION_RETURNRATE;

            // the move's fraction carried (MovingPartStep; once, out of MAX, which reads its arguments twice)
            int16 nMove = MovingPartStep(pPad->GetCarGunUpDown() * fMoveRate / PAD_STICK_RANGE);
            m_nSuspensionHydraulics = MAX(0, m_nSuspensionHydraulics + nMove);
            if (m_nSuspensionHydraulics > DEFAULT_COLLISION_EXTENDLIMIT)
                m_nSuspensionHydraulics = DEFAULT_COLLISION_EXTENDLIMIT;
        }

        CMatrix matRot;

        if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_A]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_DUMPER && GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK && m_aCarNodes[CAR_MISC_C])
        {
            matRot.SetRotateX(CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_C]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            matRot.SetRotateX(CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_E]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_PACKER && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetRotateX(PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics);
            vecPivot = m_aCarNodes[CAR_MISC_A]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
        {
            matRot.SetTranslate(0.0f, 0.0f, FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics);
            vecPivot = CVector(0.0f, 0.0f, 0.0f);
        }

        float fMaxMovedColZ = -1000.0f;
        float fMinMovedColZ = 1000.0f;

        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            if (pColData->m_pTriangleArray[i].m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex1]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex1], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex2]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex2], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }

                DecompressTranslationVector(
                    vecTempVertex,
                    pColDataDefault->m_pTriCompressedVectorArray[pColDataDefault->m_pTriangleArray[i].m_nIndex3]);
                vecTempVertex = matRot * (vecTempVertex - vecPivot) + vecPivot;
                CompressTranslationVector(
                    pColData->m_pTriCompressedVectorArray[pColData->m_pTriangleArray[i].m_nIndex3], vecTempVertex);
                if (vecTempVertex.z > fMaxMovedColZ)
                {
                    fMaxMovedColZ = vecTempVertex.z;
                }
                else if (vecTempVertex.z < fMinMovedColZ)
                {
                    fMinMovedColZ = vecTempVertex.z;
                }
            }
        }

        if (pColData->m_pTrianglePlaneArray)
        {
            for (i = 0; i < pColData->m_nNoOfTriangles; i++)
            {
                pColData->m_pTrianglePlaneArray[i].Set(pColData->m_pTriCompressedVectorArray,
                                                       pColData->m_pTriangleArray[i]);
            }
        }

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            if (pColData->m_pSphereArray[i].m_data.m_nSurfaceType == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
            {
                pColData->m_pSphereArray[i].m_vecCentre =
                    matRot * (pColDataDefault->m_pSphereArray[i].m_vecCentre - vecPivot) + vecPivot;
                if (pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius > fMaxMovedColZ)
                {
                    fMaxMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z + pColData->m_pSphereArray[i].m_fRadius;
                }
                else if (pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius <
                         fMinMovedColZ)
                {
                    fMinMovedColZ = pColData->m_pSphereArray[i].m_vecCentre.z - pColData->m_pSphereArray[i].m_fRadius;
                }
            }
        }

        if (fMaxMovedColZ > colModelDefault.GetBoundBoxMax().z)
        {
            colModel.SetBoundBoxMax(CVector(colModel.GetBoundBoxMax().x, colModel.GetBoundBoxMax().y, fMaxMovedColZ));
        }
        if (fMinMovedColZ < colModelDefault.GetBoundBoxMin().z)
        {
            colModel.SetBoundBoxMin(CVector(colModel.GetBoundBoxMin().x, colModel.GetBoundBoxMin().y, fMinMovedColZ));
        }
        bMovedStuff = true;
    }
    else
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
    }

    return bMovedStuff;
}

CVector CAutomobile::AddMovingCollisionSpeed(CVector &vecOffset)
{
    CVector vecResult(0.0f, 0.0f, 0.0f);
    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_DISABLED ||
        (VehicleCreatedBy == MISSION_VEHICLE && (m_nSuspensionHydraulics != 0 || m_nOldSuspensionHydraulics != 0)))
    {
        float fAngleMult = 0.0f;
        float fAngleSpeed;
        CVector vecPivot(0.0f, 0.0f, 0.0f);

        if (m_nSuspensionHydraulics - m_nOldSuspensionHydraulics > 100 ||
            m_nSuspensionHydraulics - m_nOldSuspensionHydraulics < -100)
        {
            return vecResult;
        }

        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
        {
            fAngleMult = CMonsterTruck::DUMPER_COL_ANGLEMULT;
            vecPivot = m_aCarNodes[CAR_MISC_C]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_PACKER)
        {
            fAngleMult = PACKER_COL_ANGLEMULT;
            vecPivot = PACKER_COL_PIVOT;
        }
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            fAngleMult = DOZER_COL_ANGLEMULT;
            vecPivot = m_aCarNodes[CAR_MISC_A]->modelling.pos;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            fAngleMult = CPlane::ANDROM_COL_ANGLE_MULT;
            vecPivot = m_aCarNodes[CAR_MISC_E]->modelling.pos;
        }

        if (GetModelIndex() == MODEL_FORKLIFT)
        {
            static float TEST_FORKLIFT_VEL_MULT = 2.0f;
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed = fAngleSpeed / CTimer::GetTimeStep() * TEST_FORKLIFT_VEL_MULT * FORKLIFT_MOVE_MULT;
            vecResult = fAngleSpeed * GetMatrix().GetUp();
        }
        else if (fAngleMult != 0.0f)
        {
            fAngleSpeed = (float)m_nSuspensionHydraulics - (float)m_nOldSuspensionHydraulics;
            fAngleSpeed *= fAngleMult / CTimer::GetTimeStep();

            vecResult.x = fAngleSpeed;
            vecResult = Multiply3x3(GetMatrix(), vecResult);
            vecResult = CrossProduct(vecResult, vecOffset - Multiply3x3(GetMatrix(), vecPivot));
        }
    }
    return vecResult;
}

// CVehicle__GetExtraPartsAngle (6a2150): filed under Vehicle.cpp (#22), but it's CAutomobile's and sits among its
// moving-collision functions
float CAutomobile::GetMovingCollisionOffset()
{
    if (m_nSuspensionHydraulics > 0)
    {
        if (GetModelIndex() == MODEL_DUMPER && m_aCarNodes[CAR_MISC_C])
        {
            return CMonsterTruck::DUMPER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_PACKER)
        {
            return PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_DOZER && m_aCarNodes[CAR_MISC_A])
        {
            return DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_ANDROM && m_aCarNodes[CAR_MISC_E])
        {
            return CPlane::ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics;
        }
        else if (GetModelIndex() == MODEL_FORKLIFT)
        {
            return FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics;
        }
    }
    return 0.0f;
}

void CAutomobile::GetComponentWorldPosition(int32 component, CVector &posn)
{
    RwMatrix *pMatrix;
    if (m_aCarNodes[component])
    {
        pMatrix = RwFrameGetLTM(m_aCarNodes[component]);
        posn = pMatrix->pos;
    }
}

bool CAutomobile::IsComponentPresent(int32 component) const
{
    return m_aCarNodes[component];
}

void CAutomobile::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::ClearAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);

            if (bPlaySoundSample)
            {
                m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_OPEN), 0.0f);

                if (pPed)
                {
                    CEventSoundQuiet eventFootstepNoise(pPed, 60.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                    GetEventGlobalGroup()->Add(eventFootstepNoise, false);
                }
            }
        }
    }
    else if (timeRatio == 0.0f)
    {
        if (Damage.GetDoorStatus(DoorID) == DT_DOOR_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_INTACT);
        }
        else if (Damage.GetDoorStatus(DoorID) == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        }

        if (bPlaySoundSample)
        {
            m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_CLOSE), 0.0f);

            if (pPed)
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 120.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
    }

    orien[Door[DoorID].RetAxes()] = Door[DoorID].RetDoorAngle();
    matrix.SetRotate(orien[0], orien[1], orien[2]);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

float CAutomobile::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

bool CAutomobile::IsDoorReady(eDoors DoorID) const
{
    if (Door[DoorID].IsClosed() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorFullyOpen(eDoors DoorID) const
{
    if (Door[DoorID].IsFullyOpen() || IsDoorMissing(DoorID))
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsDoorClosed(eDoors DoorID) const
{
    return Door[DoorID].IsClosed() ? true : false;
}

bool CAutomobile::IsDoorMissing(eDoors DoorID) const
{
    uint8 Status = Damage.GetDoorStatus(DoorID);
    if (Status == DT_DOOR_MISSING)
    {
        return true;
    }
    return false;
}

bool CAutomobile::IsOpenTopCar() const
{
    if (GetModelIndex() == MODEL_COMET && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    if (GetModelIndex() == MODEL_STALLION && m_comp1 != 0 && m_comp2 != 0)
    {
        return true;
    }
    return false;
}

void CAutomobile::dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType)
{
    if (GetIsOnScreen())
    {
        int32 iImpulse = (int32)fImpulse;

        if (weaponType != WEAPONTYPE_UNARMED && weaponType != WEAPONTYPE_FLOWERS)
        {
            CVector sparkDir = m_vecMoveSpeed;
            float sparkSpeed = sparkDir.NormaliseAndMag();
            sparkSpeed *= -10.0f;
            CVector pos = DamagePosition;
            g_fx.AddSparks(pos, sparkDir, sparkSpeed, (iImpulse / 10 + 4) & 63, m_vecMoveSpeed, true, 0.3f, 1.0f);
        }

        FxPrtMult_c fxMults(0.4f, 0.4f, 0.4f, 0.6f, 0.4f, 1.0f, 0.1f);

        CVector vel(0.0f, 0.0f, 0.0f);

        CVector carToDamage = DamagePosition - GetPosition();
        CVector pos = GetPosition() + carToDamage * 0.7f;

        CVector moveVec = m_vecMoveSpeed * CTimer::GetTimeStep();
        float vehSpeed = moveVec.Magnitude();
        int32 numParticles = (int32)(vehSpeed * 4.0f);
        if (numParticles < 1)
        {
            numParticles = 1;
        }

        for (int32 i = 0; i < numParticles; i++)
        {
            CVector pos2;  // unused: the DWARF has it with no location
            g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                               FX_LIGHT_MULT_LIMIT, 0);
        }

        if (m_vecMoveSpeed.MagnitudeSqr() > 0.25f * 0.25f)
        {
            RwRGBA col = CVehicleModelInfo::GetVehicleColour(m_colour1);
            col.red = m_lightingFromCollision * col.red;
            col.green = m_lightingFromCollision * col.green;
            col.blue = m_lightingFromCollision * col.blue;
            g_fx.AddDebris(pos, col, 0.06f, iImpulse / 100 + 1);
        }
    }
}

// a burning heli's or plane's smoke, a 25 fps frame (#4956): PC's one particle a frame, on every other frame
#define BURNING_SMOKE_PUFFS_PER_FRAME 1

void CAutomobile::ProcessCarOnFireAndExplode(bool8 forceExplode)
{
    uint8 EngineDamage = Damage.GetEngineStatus();

    // ... 2482-2524

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() != STATUS_WRECKED && !m_nVehicleFlags.bIsDrowning)
    {
        int32 triggerFire = 0;  // 1: start the small "fire_car" effect, 2: the bigger "fire_large"

        if (m_fxSysEngFire == NULL && GetVehicleType() != VEHICLE_TYPE_PLANE && GetVehicleType() != VEHICLE_TYPE_HELI)
            triggerFire = 1;

        if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI)
        {
            // 1: blown on the ground (it burns out at full speed), 2: in the air (five times slower)
            if (m_statusWhenEngineBlown == 0)
            {
                if (IsInAir())
                    m_statusWhenEngineBlown = 2;
                else
                    m_statusWhenEngineBlown = 1;
            }

            if (forceExplode)
            {
                BlowUpCar(pEntityThatSetUsOnFire, false);
            }
            else
            {
                bool8 isRC = false;
                if (GetModelIndex() == MODEL_RCBARON || GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN ||
                    GetModelIndex() == MODEL_RCBANDIT || GetModelIndex() == MODEL_RCTIGER)
                    isRC = true;

                if (m_statusWhenEngineBlown == 1 || isRC)
                {
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                }
                else
                {
                    // a plane or helicopter blown up by its burning engine burns five times as long
                    m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds() * 0.2f;
                }

                if (!(m_BlowUpTimer > AUTOMOBILE_BURN_TIME_TO_BLOW_UP))
                {
                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);

                    if (isRC)
                    {
                        if (GetStatus() == STATUS_PLAYER_REMOTE)
                        {
                            fxMults.m_alpha = 0.5f;
                            fxMults.m_size = 0.1f;
                            fxMults.m_life = 0.1f;
                        }
                        else
                        {
                            fxMults.m_alpha = 0.15f;
                            fxMults.m_size = 0.3f;
                            fxMults.m_life = 0.3f;
                        }
                    }

                    // A fix of PC's own frame-rate dependence (#4956): a burning heli's or plane's smoke, one particle
                    // every other frame in PC, every other 25 fps frame of the game clock here (fx.h)
                    if (FxParticlesThisFrame(BURNING_SMOKE_PUFFS_PER_FRAME, RandomSeed) > 0 &&
                        (FX_FRAME_COUNTER % 2) == 0)
                    {
                        CVector pos = GetPosition();
                        CVector vel;

                        if (isRC)
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 0.4f);
                            pos.x += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                            pos.y += CGeneral::GetRandomNumberInRange(-0.7f, 0.7f);
                        }
                        else
                        {
                            vel.x = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.y = CGeneral::GetRandomNumberInRange(-1.5f, 1.5f);
                            vel.z = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                            pos.x += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                            pos.y += CGeneral::GetRandomNumberInRange(-2.0f, 2.0f);
                        }

                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                           FX_LIGHT_MULT_LIMIT, false);
                    }
                }
                else
                {
                    BlowUpCar(pEntityThatSetUsOnFire, false);
                }

                if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
                {
                    if (m_fxSysEngFire == NULL && m_BlowUpTimer > AUTOMOBILE_BURN_TIME_TO_ENGINE_FIRE)
                        triggerFire = 2;
                }
                else if (GetModelIndex() != MODEL_RCBARON && GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN &&
                         GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RCTIGER)
                {
                    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A burning
                    // plane or helicopter that isn't the player's throws out an explosion on 3 frames in 250, so the
                    // faster the frame rate, the more: 11 in 40 s at 25 fps, 92 at 140, 672 uncapped. Here the chance
                    // is drawn every 40 ms of the game clock, PC's frame at its 25 fps
                    if (CTimer::IsNewStep(BURNING_AIRCRAFT_EXPLOSION_FRAME_MS) &&
                        CGeneral::GetRandomNumberInRange(0, 250) < 3)
                    {
                        CExplosion::AddExplosion(this, pEntityThatSetUsOnFire, EXP_TYPE_ROCKET, GetPosition(), 0, true,
                                                 -1.0f, false);
                    }
                }
            }
        }
        else
        {
            m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
            if (m_BlowUpTimer > AUTOMOBILE_BURN_TIME_TO_BLOW_UP)
                BlowUpCar(pEntityThatSetUsOnFire, false);
        }

        if (triggerFire)
        {
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
            RwMatrix *pParentMat = GetRwMatrix();

            if (pParentMat)
            {
                if (triggerFire == 1)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &engineOffset, pParentMat, false);
                else if (triggerFire == 2)
                    m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_large", &engineOffset, pParentMat, false);
            }

            if (m_fxSysEngFire)
            {
                m_fxSysEngFire->Play();
                CEventVehicleOnFire event(this);
                GetEventGlobalGroup()->Add(event, false);
            }
        }

        if (m_fxSysEngFire)
        {
            RwV3d velAdd = GetMoveSpeed() * 50.0f;
            m_fxSysEngFire->SetVelAdd(&velAdd);
        }
    }
    else
    {
        m_BlowUpTimer = 0.0f;

        if (m_fxSysEngFire)
        {
            m_fxSysEngFire->Kill();
            m_fxSysEngFire = NULL;
        }
    }

    if (EngineDamage > DT_ENGINE_ON_FIRE && m_nHealth > VEHICLE_HEALTH_ON_FIRE)
    {
        m_nHealth -= 2.0f;
    }

    ProcessDelayedExplosion();
}

/* fDamageFwd is DotProduct(*pVecDamageNormal, GetMatrix().GetForward()): the pointer (the same address as
   m_vecDamageNormal on this path) gives the original's operand order in all three products. The police test reads the
   player vehicle's speed through GetMoveSpeed() (`m_vecMoveSpeed.Magnitude() <= FindPlayerVehicle(-1,
   false)->GetMoveSpeed().Magnitude()`, and in the `> 0.1f` test after it): with the member read directly, cl takes this
   car's speed before calling FindPlayerVehicle, where the original calls it first and keeps it in ebp. The health
   loss is Android's if/else, with the player's arm an if/else too (`?:` there gives it its own subtraction), which
   matches the original's shared `fsubr [m_nHealth]`.
   Everything else is PC's: it tests fImpulse == 0.0f first, halves the player's damage once the game is done (no
   ReduceVehicleDamage, and no strap3 test), swaps the arguments of its MIN and MAX and doesn't make the rc vehicles' test an else */
void CAutomobile::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                                CVector *pVecDamageNormal, eWeaponType weaponType)
{
    float fPanelDamageMultiplier = 4.0f;
    bool bDamageDone = false;
    float fAffectHealthMult = 0.333f;
    float fDamageThreshhold = 25.0f;

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (fImpulse == 0.0f)
    {
        fImpulse = GetDamageImpulseMagnitude();
        nPieceType = GetDamagedPieceType();

        fDamageThreshhold = (m_fMass / 1500.0f) * 25.0f;

        pDamageEntity = GetDamageEntity();

        fAffectHealthMult = 1.0f;

        pVecDamagePos = &m_vecDamagePos;
        pVecDamageNormal = &m_vecDamageNormal;

        if (GetMatrix().GetUp().z < 0.0f && this != FindPlayerVehicle())
        {
            if (m_nAutomobileFlags.bDoesNotGetDamagedUpsideDown || GetStatus() == STATUS_PLAYER_REMOTE ||
                m_nPhysicalFlags.bIsInWater)
                return;

            if (GetStatus() != STATUS_WRECKED)
                m_nHealth = MAX(0.0f, m_nHealth - 4.0f * CTimer::GetTimeStep());
        }

        if (fImpulse == 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            if (CBike::DamageKnockOffRider(this, GetDamageImpulseMagnitude(), GetDamagedPieceType(), GetDamageEntity(),
                                           *pVecDamagePos, *pVecDamageNormal))
                return;
        }

        static float VEH_DAMAGE_TEMPACT_DOTLIM = 0.4f;
        static float VEH_DAMAGE_TEMPACT_IMPLIM = 0.1f;
        float fDamageFwd = DotProduct(*pVecDamageNormal, GetMatrix().GetForward());

        if (GetStatus() == STATUS_PHYSICS && VehicleCreatedBy != MISSION_VEHICLE &&
            fDamageFwd < -VEH_DAMAGE_TEMPACT_DOTLIM && fImpulse / m_fMass > VEH_DAMAGE_TEMPACT_IMPLIM)
        {
            AutoPilot.TempAction = CAutoPilot::TEMPACT_HEADON_COLLISION;
            AutoPilot.TempActionFinish = CTimer::GetTimeInMilliseconds() + 4000;
        }

        if (CGame::currArea != AREA_MAIN_MAP && CMaths::Abs(fDamageFwd) > VEH_DAMAGE_TEMPACT_DOTLIM && pDamageEntity &&
            pDamageEntity->GetIsTypeVehicle())
            fImpulse *= 0.333f;

        if (pDamageEntity && pDamageEntity->GetIsTypePed() && ((CPed *)pDamageEntity)->GetIsStanding())
        {
            CPed *pHitPed = (CPed *)pDamageEntity;
            float fPedVelAlongCol =
                DotProduct(pHitPed->m_extractedVelocity.y * pHitPed->GetMatrix().GetForward(), m_vecDamageNormal);
            if (fPedVelAlongCol < 0.0f)
                fImpulse = MAX(0.0f, fImpulse + fPedVelAlongCol * pHitPed->m_fMass);
        }
    }
    else
    {
        bool8 bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;
    }

    if (pDamageEntity && pDamageEntity->GetIsTypeBuilding() &&
        DotProduct(*pVecDamageNormal, GetMatrix().GetUp()) > 0.6f)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pDamageEntity && pDamageEntity != FindPlayerPed() &&
            pDamageEntity != FindPlayerVehicle())
            return;
    }

    // the player's damage halved once the game is all done, as boat.cpp and Bike.cpp write it, where Android's calls
    // ReduceVehicleDamage: the original has no copy of an inline of that name (#3901)
    if (GetStatus() == STATUS_PLAYER && CStats::GetPercentageProgress() >= 100.0f)
        fImpulse *= 0.5f;

    CVector DamagePosition;
    UInt32 LightDamage[MAX_LIGHTS];

    if (pDamageEntity && (pDamageEntity == m_pTowingVehicle || pDamageEntity == m_pVehicleBeingTowed))
        return;

    if (fImpulse > fDamageThreshhold && GetStatus() != STATUS_WRECKED)
    {
        if (GetIsLawEnforcer() && FindPlayerVehicle() && pDamageEntity == FindPlayerVehicle() &&
            GetStatus() != STATUS_ABANDONED &&
            m_vecMoveSpeed.Magnitude() <= FindPlayerVehicle()->GetMoveSpeed().Magnitude() &&
            FindPlayerVehicle()->GetMoveSpeed().Magnitude() > 0.1f)
        {
            FindPlayerPed()->SetWantedLevelNoDrop(WANTED_LEVEL1);
        }

        if (GetStatus() == STATUS_PLAYER && fImpulse > 50.0f)
        {
            uint8 nFreq = MIN(250.0f, fImpulse / m_fMass * 800.0f + 100.0f);
            uint16 nLength = 40000 / nFreq;

            CPad::GetPad(0)->StartShake(nLength, nFreq, 2000);
        }

        if (pDamageEntity)
        {
            if (pDamageEntity->GetIsTypeVehicle())
            {
                LastDamagedWeaponType = WEAPONTYPE_RAMMEDBYCAR;
                pLastDamageEntity = pDamageEntity;

                REGREF(pLastDamageEntity, &pLastDamageEntity);
            }
        }

        for (int32 iLight = 0; iLight < MAX_LIGHTS; iLight++)
        {
            LightDamage[iLight] = Damage.GetLightStatus((eLights)iLight);
        }

        if (GetStatus() == STATUS_PLAYER)
        {
            CWorld::Players[CWorld::PlayerInFocus].vehicle_time_counter = CTimer::GetTimeInMilliseconds();
        }

        float speedSqr = m_vecMoveSpeed.MagnitudeSqr();

        if (speedSqr > 0.0004f)
        {
            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);
        }

        if (GetMatrix().GetUp().z > 0.0f || speedSqr > 0.3f)
        {
            // the front bumper's hit spreads to what's behind it, one DAMAGE_CHOICE_* bit each (none set: only the
            // piece hit takes damage)
            uint32 nDamageChoices = 0;
            float fSideForce = 0.0f;
            float fSideOffset = 0.0f;

            switch (nPieceType)
            {
            case COLPOINT_PIECETYPE_FRONTBUMPER:
                Damage.ApplyDamage(this, CT_PANEL_FRONT_BUMPER, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);

                fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight());
                fSideOffset /= GetColModel().GetBoundBox().m_vecMax.x;

                if (fSideOffset > 0.7f ||
                    (fSideOffset > 0.5f && fSideForce < -0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                    nDamageChoices = DAMAGE_CHOICE_FRONT_RIGHT_WING;
                else if (fSideOffset < -0.7f ||
                         (fSideOffset < -0.5f && fSideForce > 0.5f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass))
                    nDamageChoices = DAMAGE_CHOICE_FRONT_LEFT_WING;

                if (Damage.GetPanelStatus(FRONT_BUMPER) >= DT_PANEL_BASHED &&
                    (fImpulse > FRONT_DAMAGE_MAG_MIN_BONNET * m_fMass ||
                     // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #1689).
                     // Constant-first, where Android has `(... & 3) == 0`: libGTASA's compare has no column of its own
                     // (the `tst r0, #3` is at 2943:9, the condition's start), so its rows can't tell the two orders
                     // apart. Android's order folds the mask into `test al, 3` (1570 bytes off), and the original masks
                     // the int and tests the byte (`and eax, 3; test al, al`); `!(0 != (...))` gives the same bytes
                     (weaponType < WEAPONTYPE_LAST_WEAPONTYPE && 0 == (CGeneral::GetRandomNumber() & 3))))
                    nDamageChoices |= DAMAGE_CHOICE_BONNET;
                if (Damage.GetPanelStatus(FRONT_BUMPER) >= DT_PANEL_BASHED2 &&
                    fImpulse > FRONT_DAMAGE_MAG_MIN_WSCREEN * m_fMass)
                    nDamageChoices |= DAMAGE_CHOICE_WINDSCREEN;

                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_BONNET:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_BONNET))
                {
                    Damage.ApplyDamage(this, CT_DOOR_BONNET, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_FRONTLEFTWING:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_FRONT_LEFT_WING))
                {
                    Damage.ApplyDamage(this, CT_PANEL_FRONT_LEFT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_FRONTRIGHTWING:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_FRONT_RIGHT_WING))
                {
                    Damage.ApplyDamage(this, CT_PANEL_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_WINDSCREEN:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_WINDSCREEN))
                {
                    Damage.ApplyDamage(this, CT_PANEL_WINDSCREEN, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                break;

            case COLPOINT_PIECETYPE_REARBUMPER:
                Damage.ApplyDamage(this, CT_PANEL_REAR_BUMPER, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);
                // fSideForce isn't read here: libGTASA's DWARF has this DotProduct inlined (line 3002), as in the front
                // bumper's case
                fSideForce = DotProduct(*pVecDamageNormal, GetMatrix().GetRight());
                fSideOffset = DotProduct(*pVecDamagePos - GetPosition(), GetMatrix().GetRight());
                fSideOffset /= GetColModel().GetBoundBox().m_vecMax.x;

                // the rear bumper's spread: the boot, and a van's rear doors
                if (m_nVehicleFlags.bIsVan && fSideOffset > 0.1f && fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                    nDamageChoices = DAMAGE_CHOICE_REAR_RIGHT_DOOR;
                else if (m_nVehicleFlags.bIsVan && fSideOffset < -0.1f &&
                         fImpulse > FRONT_DAMAGE_MAG_MIN_WING * m_fMass)
                    nDamageChoices = DAMAGE_CHOICE_REAR_LEFT_DOOR;

                if (Damage.GetPanelStatus(REAR_BUMPER) < DT_PANEL_BASHED2)
                    nDamageChoices |= DAMAGE_CHOICE_BOOT;

                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_TRUNK:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_BOOT))
                {
                    Damage.ApplyDamage(this, CT_DOOR_BOOT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_REARLEFTDOOR:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_REAR_LEFT_DOOR))
                {
                    Damage.ApplyDamage(this, CT_DOOR_REAR_LEFT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                if (nDamageChoices == 0)
                    break;

            case COLPOINT_PIECETYPE_REARRIGHTDOOR:
                if (nDamageChoices == 0 || (nDamageChoices & DAMAGE_CHOICE_REAR_RIGHT_DOOR))
                {
                    Damage.ApplyDamage(this, CT_DOOR_REAR_RIGHT, fImpulse * fPanelDamageMultiplier,
                                       pHandling->fCollisionDamageMultiplier);
                }
                break;

            case COLPOINT_PIECETYPE_FRONTLEFTDOOR:
                Damage.ApplyDamage(this, CT_DOOR_FRONT_LEFT, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);
                break;

            case COLPOINT_PIECETYPE_FRONTRIGHTDOOR:
                Damage.ApplyDamage(this, CT_DOOR_FRONT_RIGHT, fImpulse * fPanelDamageMultiplier,
                                   pHandling->fCollisionDamageMultiplier);
                break;
            }
        }

        fImpulse -= fDamageThreshhold;
        fImpulse *= pHandling->fCollisionDamageMultiplier;
        fImpulse *= 0.6f;

        fImpulse = fAffectHealthMult * fImpulse;

        // Fix from SilentPatch (MIT, by Silent): Securicars were very fragile against the player. Code left from GTA
        // III (the #else) made a Securicar lose 7 times the health to a collision with the player's car
        // (STATUS_PLAYER); it takes the same damage as any other car now

        if (m_nModelIndex == MODEL_RCRAIDER || m_nModelIndex == MODEL_RCGOBLIN || m_nModelIndex == MODEL_RCTIGER)  // rcraider, rcgoblin, rctiger
        {
            fImpulse *= 30.0f;
        }

        if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO)
            fImpulse *= 15.0f;

        if (fImpulse > 0.0f)
        {
            if (GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle() &&
                ((CVehicle *)GetDamageEntity())->pDriver && pDriver && fImpulse > 5.0f)
            {
                CVehicle *pVehicle = (CVehicle *)GetDamageEntity();
                CVehicle *pOtherVehicle = this;
                CVector v;
                v.FromSubtract(pVehicle->m_vecMoveSpeed, m_vecMoveSpeed);

                if (DotProduct(m_vecDamageNormal, v) < 0.0f)
                {
                    pVehicle = this;
                    pOtherVehicle = (CVehicle *)GetDamageEntity();
                }

                CEventVehicleDamageCollision event(pVehicle, pOtherVehicle, WEAPONTYPE_RAMMEDBYCAR);
                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
                ReactToVehicleDamage(pVehicle->pDriver);
            }

            if (fImpulse > 5.0f)
            {
                CEntity *pEnt = GetDamageEntity();
                if (this->pDriver)
                {
                    if (pEnt && pEnt->GetIsTypeVehicle())
                    {
                        if (!(FindPlayerVehicle() == this &&
                              ((CVehicle *)pEnt)->GetVehicleCreatedBy() == MISSION_VEHICLE))
                        {
                            if (((CVehicle *)pEnt)->pDriver)
                            {
                                // Fix from SilentPatch (MIT, by Silent): the generic crash lines when the driver has
                                // none for the vehicle's kind. Not every voice has CRASH_CAR and CRASH_BIKE lines (CJ
                                // has no CRASH_BIKE ones), and those drivers said nothing
                                Int16 nCrashSound;
                                switch (m_VehicleAudioEntity.GetVehicleTypeForAudio())
                                {
                                case AE_VEHICLE_AUDIO_TYPE_CAR:
                                    nCrashSound =
                                        pDriver->Say(CONTEXT_GLOBAL_CRASH_CAR, 0, 0.66f, false, false, false);
                                    break;
                                case AE_VEHICLE_AUDIO_TYPE_BIKE:
                                    nCrashSound =
                                        pDriver->Say(CONTEXT_GLOBAL_CRASH_BIKE, 0, 0.66f, false, false, false);
                                    break;
                                default:
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 0.66f, false, false, false);
                                    nCrashSound = 0;  // the generic lines already: no fallback
                                    break;
                                }
                                if (nCrashSound < 0)
                                    pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 0.66f, false, false, false);
                            }
                        }
                    }
                }

                if (this == FindPlayerVehicle() && pEnt)
                {
                    CPed *pPassenger = PickRandomPassenger();
                    if (pPassenger)
                    {
                        // Fix from SilentPatch (MIT, by Silent): the passengers' comment on hitting a ped is said
                        // when the player knocks a ped down (CPed::KillPedWithCar), not here, where a ped only
                        // gently pushed against a wall made it as soon as the car took damage
                        if (!pEnt->GetIsTypePed())
                            pPassenger->Say(CONTEXT_GLOBAL_CAR_CRASH, 0, 1.0f, false, false, false);
                    }
                }

                g_InterestingEvents.Add(CInterestingEvents::ECarCrash, this);
            }

            Int16 OldHealth;
            OldHealth = m_nHealth;

            if (this == FindPlayerVehicle())
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                    m_nHealth -= fImpulse / 2.0f;
                else
                    m_nHealth -= fImpulse / 6.0f;
            }
            else
            {
                if (!m_nVehicleFlags.bTakeLessDamage)
                {
                    if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle())
                        m_nHealth -= fImpulse / 1.5f;
                    else
                        m_nHealth -= fImpulse * 0.25f;
                }
                else
                {
                    m_nHealth -= fImpulse / 12.0f;
                }
            }

            if (CCheat::IsCheatActive(CCheat::VEHICLEOFDEATH_CHEAT) && GetDamageEntity() &&
                GetDamageEntity() == FindPlayerVehicle())
            {
                BlowUpCar(GetDamageEntity(), false);
            }
            else if (m_nHealth <= 0 && OldHealth > 0)
            {
                m_nHealth = 1.0f;

                if (GetDamageEntity() && GetDamageEntity()->m_nModelIndex == MODEL_RHINO &&
                    FindPlayerVehicle() != this)
                    BlowUpCar(GetDamageEntity(), false);
            }
        }

        for (int32 iLight = 0; iLight < MAX_LIGHTS; iLight++)
        {
            if (LightDamage[iLight] != DT_LIGHT_SMASHED && Damage.GetLightStatus((eLights)iLight) == DT_LIGHT_SMASHED)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_LIGHT_SMASH, 0.0f);
                break;
            }
        }
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        if (Damage.GetEngineStatus() < DT_ENGINE_ON_FIRE)
        {
            Damage.SetEngineStatus(DT_ENGINE_ON_FIRE);
            m_BlowUpTimer = 0.0f;

            pEntityThatSetUsOnFire = GetDamageEntity();
            if (pEntityThatSetUsOnFire)
                REGREF(pEntityThatSetUsOnFire, &pEntityThatSetUsOnFire);

            CPed *pPassenger = PickRandomPassenger();
            if (pPassenger)
                pPassenger->Say(CONTEXT_GLOBAL_CAR_FIRE, 1500, 1.0f, false, false, false);
        }
    }
    else if (m_nModelIndex == MODEL_BFINJECT)
    {
        if (m_nHealth < 400.0f)
            Damage.SetEngineStatus(DT_ENGINE_HEAVY_SMOKE);
        else if (m_nHealth < 600.0f)
            Damage.SetEngineStatus(DT_ENGINE_SMOKING);
    }
}

void CAutomobile::TellHeliToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                                      float LowestFlightHeight)
{
    AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLYTOCOORS;
    AutoPilot.TargetCoors.x = TargetX;
    AutoPilot.TargetCoors.y = TargetY;
    AutoPilot.TargetCoors.z = TargetZ;
    AutoPilot.CruiseSpeed = 100;
    ((CHeli *)this)->m_MinHeightAboveTerrain = MinHeightAboveTerrain;
    ((CHeli *)this)->m_LowestFlightHeight = LowestFlightHeight;
    SetStatus(STATUS_PHYSICS);

    if (ZRot == 0.0f)
    {
        ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y) + PI;
        while (ZRot > TWOPI)
            ZRot -= TWOPI;
    }
}

void CAutomobile::SetHeliOrientation(float Orientation)
{
    HeliRequestedOrientation = Orientation;
}

void CAutomobile::ClearHeliOrientation()
{
    HeliRequestedOrientation = -1.0f;
}

void CAutomobile::TellPlaneToGoToCoors(float TargetX, float TargetY, float TargetZ, float MinHeightAboveTerrain,
                                       float LowestFlightHeight)
{
    AutoPilot.Mission = CAutoPilot::MISSION_PLANE_FLYTOCOORS;
    AutoPilot.TargetCoors.x = TargetX;
    AutoPilot.TargetCoors.y = TargetY;
    AutoPilot.TargetCoors.z = TargetZ;
    AutoPilot.CruiseSpeed = 0;
    ((CPlane *)this)->m_MinHeightAboveTerrain = MinHeightAboveTerrain;
    ((CPlane *)this)->m_LowestFlightHeight = MAX(LowestFlightHeight, TargetZ);
    SetStatus(STATUS_PHYSICS);

    if (ZRot == 0.0f)
    {
        ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    }

    m_nVehicleFlags.bEngineOn = true;
}

void CAutomobile::ProcessFlyingCarStuff()
{
    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE || GetStatus() == STATUS_PHYSICS)
    {
        if (CCheat::IsCheatActive(CCheat::FLYINGCARS_CHEAT) && GetMoveSpeed().Magnitude() > 0.0f &&
            CTimer::GetTimeStep() > 0.0f)
        {
            FlyingControl(FLIGHTMODEL_PLANE, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                          FLYING_CONTROL_FROM_PAD);
        }
    }
}

void CAutomobile::HideAllComps()
{
}

void CAutomobile::ShowAllComps()
{
}

void CAutomobile::SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);
    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    if (Status == DT_PANEL_BASHED2)
    {
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            return;
        }
        // 4, as in FixPanel
        for (int i = 0; i <= 3; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                BouncingPanels[i].SetPanel(index, 0, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                return;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                return;
            }
        }
    }
    else if (Status == DT_PANEL_BASHED)
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
    }
    else if (Status == DT_PANEL_MISSING)
    {
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, CG_BUMPER);
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
    }
}

void CAutomobile::SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(PanelID);

    int32 index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
    {
        return;
    }

    if (Status == DT_PANEL_BASHED2)
    {
        if (pHandling->mFlags & MF_NO_PANEL_BOUNCING)
        {
            return;
        }
        // 4, as in FixPanel
        for (int i = 0; i <= 3; i++)
        {
            if (BouncingPanels[i].GetCompIndex() == -1)
            {
                if (index != CAR_WINDSCREEN && index != CAR_WING_LF && index != CAR_WING_RF)
                {
                    BouncingPanels[i].SetPanel(index, 1, CGeneral::GetRandomNumberInRange(-0.2f, -0.5f));
                }
                break;
            }
            if (BouncingPanels[i].GetCompIndex() == index)
            {
                break;
            }
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
    }
    else if (Status == DT_PANEL_BASHED)
    {
        if (PanelID == WINDSCREEN_PANEL)
        {
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_WINDSCREEN_SHATTER, 0.0f);
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
    }
    else if (Status == DT_PANEL_MISSING)
    {
        if (!bDontSpawnStuff)
            SpawnFlyingComponent(index, CG_PANEL);
        else if (PanelID == WINDSCREEN_PANEL)
            CGlass::CarWindscreenShatters(this, false);
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
    }
}

void CAutomobile::SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(DoorID);

    int32 index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);

    if (m_aCarNodes[index] == NULL)
    {
        return;
    }

    if (!CanDoorsBeDamaged() && Status > DT_DOOR_BASHED && DoorID != BONNET && DoorID != BOOT)
    {
        Door[DoorID].Open(0.0f);
        Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
        return;
    }

    if (DoorID == BOOT && pHandling->bNoswingBoot)
    {
        if (Status == DT_DOOR_SWINGING_FREE)
        {
            if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
                Status = DT_DOOR_BASHED;
            else
                Status = DT_DOOR_MISSING;
        }
        else if (Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
            Status = DT_DOOR_MISSING;

        Damage.SetDoorStatus(BOOT, Status);
    }

    if (Status == DT_DOOR_BASHED)
    {
        if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }

        if (Door[DoorID].m_fPrevAngle != 0.0f)
        {
            Door[DoorID].m_fAngle = 0.0f;
            Door[DoorID].m_fPrevAngle = 0.0f;
            Door[DoorID].m_fAngVel = 0.0f;

            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
            CVector posn = matrix.GetTranslate();
            matrix.SetRotate(0.0f, 0.0f, 0.0f);
            matrix.Translate(posn);
            matrix.UpdateRW();

            m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(AUDIO_EVENT_CAR_BONNET_CLOSE + DoorID), 0.0f);
        }
    }
    else if (Status == DT_DOOR_MISSING)
    {
        if (!bDontSpawnStuff)
        {
            if (DoorID == BONNET)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER,
                                                   SpawnFlyingComponent(index, CG_BONNET));
            }
            else if (DoorID == BOOT)
                SpawnFlyingComponent(index, CG_BOOT);
            else
                SpawnFlyingComponent(index, CG_DOOR);
        }
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
    }
    else if (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
    {
        RwFrameForAllObjects(m_aCarNodes[index], CVehicleModelInfo::SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);
        if (DoorID == BONNET)
            Door[DoorID].m_fAngVel = 0.2f;
    }
}

void CAutomobile::SetRandomDamage(bool bLotsOfDamage)
{
    int32 i, numDamagedDoors, nonDamaged, numDamagedPanels, rand, door, index, panel;
    bool DamagedDoors[MAX_DOORS];
    bool DamagedPanels[MAX_PANELS];
    eDoors DoorID;
    ePanels PanelID;

    for (i = 0; i < MAX_DOORS; i++)
    {
        DamagedDoors[i] = false;
    }

    for (i = 0; i < MAX_PANELS; i++)
    {
        if (i == REAR_LEFT_PANEL || i == REAR_RIGHT_PANEL || i == WINDSCREEN_PANEL)
            DamagedPanels[i] = true;
        else
            DamagedPanels[i] = false;
    }

    if (bLotsOfDamage)
    {
        numDamagedDoors = CGeneral::GetRandomNumberInRange(0, 6);
        if (numDamagedDoors == 0)
            numDamagedPanels = CGeneral::GetRandomNumberInRange(1, 4);
        else
            numDamagedPanels = CGeneral::GetRandomNumberInRange(0, 4);
    }
    else
    {
        numDamagedDoors = CGeneral::GetRandomNumberInRange(0, 1);
        if (numDamagedDoors == 0)
            numDamagedPanels = 1;
        else
            numDamagedPanels = CGeneral::GetRandomNumberInRange(0, 1);
    }

    for (i = 0; i < numDamagedDoors; i++)
    {
        rand = CGeneral::GetRandomNumberInRange(0, MAX_DOORS - i);

        if (i == 0)
        {
            door = rand;
        }
        else
        {
            nonDamaged = -1;
            door = -1;
            while (nonDamaged < rand && door < MAX_DOORS)
            {
                if (!DamagedDoors[++door])
                    nonDamaged++;
            }
        }

        DoorID = (eDoors)door;
        index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);
        if (Damage.GetDoorStatus(DoorID) == DT_DOOR_INTACT &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }
        DamagedDoors[door] = true;
    }

    for (i = 0; i < numDamagedPanels; i++)
    {
        rand = CGeneral::GetRandomNumberInRange(0, 4 - i);

        nonDamaged = -1;
        panel = -1;
        while (nonDamaged < rand && panel < MAX_PANELS)
        {
            if (!DamagedPanels[++panel])
                nonDamaged++;
        }

        PanelID = (ePanels)panel;
        index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);
        if (Damage.GetPanelStatus(PanelID) == DT_PANEL_INTACT &&
            ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->IsCompDamageModelAvailable(index))
        {
            Damage.SetPanelStatus(PanelID, DT_PANEL_BASHED);
            SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
        }
        DamagedPanels[panel] = true;
    }
}

void CAutomobile::SetTotalDamage(bool bRemoveStuff)
{
    int32 door, index, panel;
    eDoors DoorID;
    ePanels PanelID;

    for (door = 0; door < MAX_DOORS; door++)
    {
        DoorID = (eDoors)door;
        index = CDamageManager::GetCarNodeIndexFromDoor(DoorID);

        if (m_aCarNodes[index])
        {
            if (bRemoveStuff && CGeneral::GetRandomNumberInRange(0, 3) == 0)
            {
                Damage.SetDoorStatus(DoorID, DT_DOOR_MISSING);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
            }
            else if (Damage.GetDoorStatus(DoorID) == DT_DOOR_INTACT &&
                     ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                         ->IsCompDamageModelAvailable(index))
            {
                Damage.SetDoorStatus(DoorID, DT_DOOR_BASHED);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
            }
        }
    }

    for (panel = 0; panel < MAX_PANELS; panel++)
    {
        if (panel == REAR_LEFT_PANEL || panel == REAR_RIGHT_PANEL)
            continue;

        PanelID = (ePanels)panel;
        index = CDamageManager::GetCarNodeIndexFromPanel(PanelID);

        if (m_aCarNodes[index])
        {
            if (bRemoveStuff && CGeneral::GetRandomNumberInRange(0, 3) == 0)
            {
                Damage.SetPanelStatus(PanelID, DT_PANEL_MISSING);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
            }
            else if (Damage.GetPanelStatus(PanelID) == DT_PANEL_INTACT &&
                     ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))
                         ->IsCompDamageModelAvailable(index))
            {
                Damage.SetPanelStatus(PanelID, DT_PANEL_BASHED);
                SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_DAMAGED);
            }
        }
    }
}

RpMaterial *DisableMatFx(RpMaterial *pMaterial, void *data)
{
    RpMatFXMaterialSetEffects(pMaterial, rpMATFXEFFECTNULL);
    return pMaterial;
}

CPhysical *CAutomobile::SpawnFlyingComponent(int32 index, uint32 type)
{
    if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS)
        return NULL;

    if (m_aCarNodes[index] == NULL)
        return NULL;

    RpAtomic *pCurrentAtomic = NULL;
    RpAtomic **ppAtomicData = &pCurrentAtomic;

    RwFrameForAllObjects(m_aCarNodes[index], GetCurrentAtomicObjectCB, ppAtomicData);
    if (pCurrentAtomic == NULL)
        return NULL;

    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pComponent = new CObject();
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pComponent == NULL)
        return NULL;

    RwMatrix *pMatrix = RwFrameGetLTM(m_aCarNodes[index]);

    if (index == CAR_WINDSCREEN)
    {
        pComponent->SetModelIndexNoCreate(MODELID_CAR_BONNET);
    }
    else
    {
        switch (type)
        {
        case CG_WHEEL:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_WHEEL);
            break;
        case CG_BONNET:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_BONNET);
            pComponent->SetCentreOfMass(0.0f, 0.4f, 0.0f);
            break;
        case CG_BOOT:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_BOOT);
            pComponent->SetCentreOfMass(0.0f, -0.3f, 0.0f);
            break;
        case CG_DOOR:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_DOOR);
            pComponent->SetCentreOfMass(0.0f, -0.5f, 0.0f);
            pComponent->m_nFlags.bDrawLast = true;
            break;
        case CG_BUMPER:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_BUMPER);
            {
                CMatrix matBumperTemp(pMatrix, false);
                float fSidePos = DotProduct(matBumperTemp.GetTranslate() - GetPosition(), GetMatrix().GetRight());
                pComponent->SetCentreOfMass(-fSidePos, 0.0f, 0.0f);
            }
            break;
        default:
            pComponent->SetModelIndexNoCreate(MODELID_CAR_PANEL);
            break;
        }
    }

    pComponent->RefModelInfo(m_nModelIndex);

    RwFrame *pFrame = RwFrameCreate();

    pCurrentAtomic = RpAtomicClone(pCurrentAtomic);
    *RwFrameGetMatrix(pFrame) = *pMatrix;
    RpAtomicSetFrame(pCurrentAtomic, pFrame);

    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

    pComponent->AttachToRwObject((RwObject *)pCurrentAtomic, true);

    pComponent->m_nFlags.bDontStream = true;
    pComponent->SetMass(10.0f);
    pComponent->SetTurnMass(25.0f);
    pComponent->SetAirResistance(0.97f);
    pComponent->SetElasticity(0.1f);
    // A stand-in for text neither binary can recover (was FAKEMATCH #1075), accepted as class K by the
    // maintainer (#3296, 2026-11-20).
    // Android's 0.008f * 10.0f / 0.75f, which cl folds one bit lower
    pComponent->SetBuoyancyConstant(0.10666668f);

    pComponent->ObjectCreatedBy = TEMP_OBJECT;
    pComponent->SetIsStatic(false);
    pComponent->m_nObjectFlags.bIsPickUp = false;
    pComponent->m_nObjectFlags.bParentIsACar = true;
    pComponent->m_colour1 = m_colour1;
    pComponent->m_colour2 = m_colour2;

    pComponent->SetRemapTexture(m_pRemapTexture, m_remapTxdIndex);

    CObject::nNoTempObjects++;
    if (CObject::nNoTempObjects > FLYING_COMPONENT_MANY_TEMP_OBJECTS)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + FLYING_COMPONENT_LIFE_MANY;
    else if (CObject::nNoTempObjects > FLYING_COMPONENT_SOME_TEMP_OBJECTS)
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + FLYING_COMPONENT_LIFE_SOME;
    else
        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + FLYING_COMPONENT_LIFE_FEW;

    pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
    if (pComponent->m_vecMoveSpeed.z > 0.0f)
        pComponent->m_vecMoveSpeed.z *= 1.5f;
    else if (GetMatrix().GetUp().z > 0.0 && (type == CG_BONNET || type == CG_BOOT || index == CAR_WINDSCREEN))
        pComponent->m_vecMoveSpeed.z = pComponent->m_vecMoveSpeed.z * -1.5f + 0.04f;
    else
        pComponent->m_vecMoveSpeed.z *= 0.25f;
    pComponent->m_vecMoveSpeed.x *= 0.75f;
    pComponent->m_vecMoveSpeed.y *= 0.75f;

    pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;

    CVector vecTemp = pComponent->GetPosition() - GetPosition();
    vecTemp.Normalise();

    if (type == CG_BONNET || type == CG_BOOT || index == CAR_WINDSCREEN)
    {
        vecTemp += GetMatrix().GetUp();
        // zz rather than GetUp().z (both are CMatrix members in the DWARF): through another address, EarlyCSE doesn't
        // merge this load with the Translate's up.z, so Reassociate ranks that one after fTemp and puts fTemp first in
        // its product (vmul s0, s6, s0). arm64 agrees: GetUp().z swaps that product's operands there too (fmadd), zz
        // gives the original's (#811)
        if (GetMatrix().zz > 0.0f)
        {
            float fTemp = CMaths::Sqrt(m_vecMoveSpeed.x * m_vecMoveSpeed.x + m_vecMoveSpeed.y * m_vecMoveSpeed.y);
            pComponent->GetMatrix().Translate(fTemp * GetMatrix().GetUp());
        }
    }

    pComponent->ApplyMoveForce(vecTemp);

    if (type == CG_WHEEL)
    {
        // the order of the inlined setters' call lines (4037, 4039) around the store's line (4038)
        pComponent->SetTurnMass(5.0f);
        pComponent->m_vecTurnSpeed.x = 0.5f;
        pComponent->SetAirResistance(0.99f);
    }

    if (GetStatus() == STATUS_WRECKED && IsVisible() &&
        DotProduct(TheCamera.GetPosition() - GetPosition(), vecTemp) > -0.5f)
    {
        vecTemp = TheCamera.GetPosition() - GetPosition();
        vecTemp.Normalise();
        vecTemp.z += 0.3f;
        pComponent->ApplyMoveForce(CAR_DEBRIS_TOWARDCAM_MULT * vecTemp);
    }

    if (CCollision::ProcessColModels(pComponent->GetMatrix(), CModelInfo::GetColModel(pComponent->GetModelIndex()),
                                     GetMatrix(), GetColModel(), CWorld::m_aTempColPts, NULL, NULL, false) > 0)
    {
        pComponent->m_pNOCollisionVehicle = this;
    }

    if (m_nPhysicalFlags.bRenderScorched)
        pComponent->m_nPhysicalFlags.bRenderScorched = true;

    // Fix from SilentPatch (MIT, by Silent): a detached part is lit like the vehicle it came from. Without
    // bLightObject, CObject::SetupLighting sets up no lights for it (not the directional, nor the point lights), so it
    // was drawn with whatever lights the last entity left
    pComponent->m_nFlags.bLightObject = true;

    CWorld::Add(pComponent);

    return pComponent;
}

// Fix from SilentPatch (MIT, by Silent): a blown-up vehicle loses the wheels its damage manager has as missing (the
// one CDamageManager::FuckCarCompletely picked, which the suspension already drops), not always the front left one.
// A rear wheel takes its middle wheel with it. A wheel that's already hidden isn't spawned or hidden again
void CAutomobile::HideDestroyedWheels(bool bSpawnFlyingComponents)
{
    static const int32 aWheelNodes[MAX_WHEELS][2] = {
        {CAR_WHEEL_LF, CAR_NULL},      // FRONT_LEFT_WHEEL
        {CAR_WHEEL_LM, CAR_WHEEL_LR},  // REAR_LEFT_WHEEL
        {CAR_WHEEL_RF, CAR_NULL},      // FRONT_RIGHT_WHEEL
        {CAR_WHEEL_RM, CAR_WHEEL_RR},  // REAR_RIGHT_WHEEL
    };

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (Damage.GetWheelStatus(i) != DT_WHEEL_MISSING)
            continue;

        for (int32 j = 0; j < 2; j++)
        {
            int32 node = aWheelNodes[i][j];
            if (node == CAR_NULL || m_aCarNodes[node] == NULL)
                continue;

            RpAtomic *pCurrentAtomic = NULL;
            RwFrameForAllObjects(m_aCarNodes[node], GetCurrentAtomicObjectCB, &pCurrentAtomic);
            if (pCurrentAtomic == NULL)
                continue;

            if (bSpawnFlyingComponents)
                SpawnFlyingComponent(node, CG_WHEEL);
            RpAtomicSetFlags(pCurrentAtomic, 0);
        }
    }
}

void CAutomobile::ReduceHornCounter()
{
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). An AI car's horn counter
    // (a honk, or a police car's fast siren while its siren is on) counts frames, and CCarAI::UpdateCarAI starts a cop
    // car's fast siren on 1 frame in 256, so the faster the frame rate, the shorter and the more often: 1.8 s every
    // 10 s or so at 25 fps, a flutter between the two sirens uncapped. Here it counts PC's 25 fps frames, 40 ms of
    // the game clock, as the fast siren's start (CCarAI::UpdateCarAI) and the honks' (PlayCarHorn) do
    if (m_cHorn > 0 && CTimer::IsNewStep(HORN_COUNT_INTERVAL_MS))
    {
        m_cHorn--;
    }
}

#define WATER_DRAG_FRAME_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)

// PC computes the splash colour and throws it away, so only the three CTimeCycle calls and the rand are left. Its frame
// follows the EH alias rule (docs/decompiling.md#exception-handlings-aliases): the last block in source order that
// declares an address-taken local gives every call outside an EH state its alias. With GetSpeed's result ($T) in the
// last such block, $T is live from the first call to the last and gets a slot of its own; in the original it shares
// the damage calculators' slot. Android's line table has nothing for lines 4827-4895 after GetSpeed (the splash code
// clang dropped, fTemp and radius belong to), and a block of its own there with a local built by an inline constructor
// makes the last group and frees $T, with no code: then the function matches (idaframe, 2026-11-15).
void CAutomobile::ProcessBuoyancy()
{
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;
    bool bMessingAboutInWater = false;

    // PC throws the colour away and only the calls are left: the conversions to libGTASA's DWARF's uint8 (Red, Green
    // and Blue, Automobile.cpp 4123-4125) are dead and cl drops them
    const float COLOR_SCALE = 0.45f;
    uint8 Red = (CTimeCycle::GetAmbientRed_Obj() + CTimeCycle::GetDirectionalRed() * 0.5f) * (COLOR_SCALE * 255.0f);
    uint8 Green =
        (CTimeCycle::GetAmbientGreen_Obj() + CTimeCycle::GetDirectionalGreen() * 0.5f) * (COLOR_SCALE * 255.0f);
    uint8 Blue = (CTimeCycle::GetAmbientBlue_Obj() + CTimeCycle::GetDirectionalBlue() * 0.5f) * (COLOR_SCALE * 255.0f);

    uint8 Alpha = CGeneral::GetRandomNumberInRange(128, 160);
    // RV: libGTASA declares CRGBA dummyColor and rgbaSplashWaterColor here (DWARF lines 4121 and 4128); declared, each
    // calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such call, so PC's source
    // didn't have them

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        if (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.z < -1.0f)
        {
            BlowUpCar(this, false);
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;

        float fBuoyancyFraction =
            BuoyancyForce.z / (m_fMass * PHYSICAL_GRAVITY * MAX(0.01f, CTimer::GetTimeStep()));

        if (m_fBuoyancyConstant < m_fMass * PHYSICAL_GRAVITY)
        {
            fBuoyancyFraction *= m_fMass * PHYSICAL_GRAVITY / m_fBuoyancyConstant * 1.05f;
        }

        if (m_nPhysicalFlags.bExtraHeavy)
            fBuoyancyFraction *= 1.5f;

        float fPow = CMaths::Pow(CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction), CTimer::GetTimeStep());

        if (GetModelIndex() == MODEL_VORTEX && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            // the vortex hovercraft keeps its speed on water
        }
        else
        {
            m_vecMoveSpeed *= fPow;
            m_vecTurnSpeed *= fPow;
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The water's drag
            // above is per time step, but it damps a speed that already has this frame's gravity in it and not yet
            // its buoyancy (added below): over a long frame it takes a share of the frame's gravity off, about a
            // tenth at 25 fps, and less the faster the frame rate. So a car in the water floats lower and goes
            // under sooner at high rates (an Infernus is 3 m under at 21.9 s at 25 fps, 18.6 s at 140 and 17.9 s
            // uncapped), and once under it sinks at 0.77 m/s at 25 fps, 1.36 m/s at 140 and 1.47 uncapped. Here the
            // vertical speed is put where 25 fps's frames (WATER_DRAG_FRAME_TIME_STEP of time step each: gravity,
            // this drag, then the buoyancy) would take it over this time step: the change those frames settle
            // towards, to the share of it this step's drag gives, in place of this step's gravity and buoyancy as
            // PC orders them. At 25 fps the correction is 0
            {
                float fDragBase = CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction);
                float fFrameDrag = CMaths::Pow(fDragBase, WATER_DRAG_FRAME_TIME_STEP);
                float fTimeStep = CTimer::GetTimeStep();
                // the buoyancy's speed change a time step, as gravity's is PHYSICAL_GRAVITY
                float fBuoyancyPerTimeStep = BuoyancyForce.z / (m_fMass * MAX(0.01f, fTimeStep));
                float fFrameShare =
                    fFrameDrag < 0.9999f ? (1.0f - fPow) / (1.0f - fFrameDrag) : fTimeStep / WATER_DRAG_FRAME_TIME_STEP;
                m_vecMoveSpeed.z +=
                    WATER_DRAG_FRAME_TIME_STEP * (fBuoyancyPerTimeStep - PHYSICAL_GRAVITY * fFrameDrag) * fFrameShare -
                    (fBuoyancyPerTimeStep - PHYSICAL_GRAVITY * fPow) * fTimeStep;
            }
        }

        bool bDoBigHeliSplash = false;
        // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15f, Heli.cpp)
        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.15f)
        {
            if (GetModelIndex() != MODEL_SEASPAR && GetModelIndex() != MODEL_LEVIATHN)
            {
                float fSuckDownMult = MAX(1.0f, 8.0f * fBuoyancyFraction);
                ApplyMoveForce(-2.0f * BuoyancyForce / fSuckDownMult);
                m_vecTurnSpeed *= fPow;

                if (fBuoyancyFraction > 0.9f)
                {
                    m_aWheelAngularVelocity[1] = 0.0f;
                    bDoBigHeliSplash = true;
                }
                else
                {
                    return;
                }
            }
            else if (fBuoyancyFraction > 3.0f)
            {
                m_aWheelAngularVelocity[1] = 0.0f;
                bDoBigHeliSplash = true;
            }
        }

        m_nPhysicalFlags.bForceFullWaterCheck = true;
        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        CVector vecOldMoveSpeed;  // unused: the DWARF has it with no location

        if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && fBuoyancyFraction < 3.0f &&
            (GetMatrix().GetUp().z > -0.5f || fBuoyancyFraction < 0.6f))
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if ((CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX) &&
                 GetStatus() == STATUS_PLAYER && GetMatrix().GetUp().z > 0.3f && !m_nVehicleFlags.bIsDrowning)
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
        else if (bDoBigHeliSplash || fBuoyancyFraction >= 1.0f ||
                 (fBuoyancyFraction > 0.6f &&
                  (m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT ||
                   m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT ||
                   m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT ||
                   m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)))
        {
            m_nPhysicalFlags.bIsInWater = true;
            m_nVehicleFlags.bIsDrowning = true;
            if (m_vecMoveSpeed.z < -0.1f)
                m_vecMoveSpeed.z = -0.1f;

            if (m_fBuoyancyConstant > m_fMass * PHYSICAL_GRAVITY * 100.0f / 125.0f)
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A car in the
                // water loses its buoyancy by so much a frame, not a time step, until it sinks, so the faster the
                // frame rate, the sooner it goes down: an Infernus dropped in the sea floats about 20 s at 25 fps,
                // 2.6 s at 140 fps and sinks at once at 300 fps and uncapped. Here the loss is per time step: PC's
                // m_fMass * 0.001 * PHYSICAL_GRAVITY a frame at its 25 fps (a frame of 2.0 of time step) is half that,
                // 0.0005, a time step; at 25 fps nothing changes
                m_fBuoyancyConstant -= m_fMass * 0.0005f * PHYSICAL_GRAVITY * CTimer::GetTimeStep();

            if (m_fBuoyancyConstant < m_fMass * PHYSICAL_GRAVITY)
                m_nVehicleFlags.bEngineOn = false;

            if (pDriver)
            {
                pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;
                if (pDriver->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                {
                    if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE &&
                        m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                        m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)
                    {
                        CVector vecNorm = -m_vecMoveSpeed;
                        vecNorm.Normalise();
                        CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm, m_fMass * m_vecMoveSpeed.Magnitude(),
                                                 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, false, false);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                        if (pDriver->IsPlayer())
                            ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                        m_nVehicleFlags.bEngineOn = false;
                    }
                    else if (pDriver->IsPlayer())
                    {
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);
                    }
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

            for (int32 i = 0; i < m_nMaxPassengers; i++)
            {
                if (pPassengers[i])
                {
                    pPassengers[i]->m_nPhysicalFlags.bForceFullWaterCheck = true;
                    if (pPassengers[i]->IsPlayer() || !m_nAutomobileFlags.bWaterTight)
                    {
                        if (GetVehicleType() == VEHICLE_TYPE_QUADBIKE &&
                            m_aWheelRatios[FRONT_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[REAR_LEFT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[FRONT_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT &&
                            m_aWheelRatios[REAR_RIGHT_WHEEL] == BILLS_EXTENSION_LIMIT)
                        {
                            CVector vecNorm = -m_vecMoveSpeed;
                            vecNorm.Normalise();
                            CEventKnockOffBike event(this, m_vecMoveSpeed, vecNorm,
                                                     m_fMass * m_vecMoveSpeed.Magnitude(), 0.0f, WEAPONTYPE_DROWNING, 0,
                                                     0, NULL, false, false);
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                            if (pPassengers[i]->IsPlayer())
                                ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else if (pPassengers[i]->IsPlayer())
                        {
                            ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);
                        }
                        else
                        {
                            CPedDamageResponseCalculator damageResponseCalculator(
                                this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                            CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING,
                                               PED_SPHERE_CHEST, 0, false, true);
                            if (event.AffectsPed(pPassengers[i]))
                                damageResponseCalculator.ComputeDamageResponse(pPassengers[i],
                                                                               event.GetDamageResponseData(), true);
                            else
                                event.GetDamageResponseData().SetDamageCalculated();
                            pPassengers[i]->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }
        }
        else
        {
            m_nPhysicalFlags.bIsInWater = false;
            m_nVehicleFlags.bIsDrowning = false;
        }
    }
    else
    {
        m_nPhysicalFlags.bIsInWater = false;
        m_nVehicleFlags.bIsDrowning = false;
        m_nPhysicalFlags.bForceFullWaterCheck = false;

        m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

        // Android's rgbaSplashWaterColor (155, 155, 185, 196) and rgbaSplashWaterColor2 (white) left no code
        CVector vecWheelSpeed;
        CVector vecWheelPos;
        float fTemp = 0.0f;  // fTemp and radius: the DWARF's constant 0 locations (4815/4816)
        float radius = 0.0f;

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
                g_surfaceInfos.IsWater(m_aWheelColPoints[i].GetSurfaceTypeB()))
            {
                vecWheelPos = m_aWheelColPoints[i].GetPosition() + 0.3f * GetMatrix().GetUp() - GetPosition();
                vecWheelSpeed = GetSpeed(vecWheelPos);
                // the rest of the loop body (splash particles, using fTemp and radius) left no code
                {
                    // A stand-in for code the PC binary proves was there and neither binary's text recovers (was
                    // FAKEMATCH #2552), accepted on class K's footing (#3296, 2026-11-20): a block of its own with an
                    // address-taken local is needed (see above); the local's name and initialiser are guesses
                    CVector vecSplash(0.0f, 0.0f, 0.0f);
                }
            }
        }
    }
}

// the speed under which a car in neutral is held still, a time step (#4956): 0.005 a frame at PC's 25 fps, a frame of
// 2.0 of time step
#define RESTING_SPEED_LIMIT_PER_TIME_STEP 0.0025f

/* PC's: the taxi light, mobile-only, is gone; the model switch is an if-chain (firetruck, tank, the moving collision
   models, tow trucks, then hydraulics and the boost jump); the bomb is
   used on CarGunJustDown; the suspension ratio loop is a do-while (cl unrolls the for); bSkipPhysics is set after the
   ProcessAI return; the plane's speed limits share their turn and distance limits; fDoSpeepSteerFrac is 4.0f, tested
   before the steer limit and multiplied into the adhesive limit (Android's 16.0f); the hydraulics test has no
   m_nSpecialColModel check, and compares m_nSuspensionHydraulics with 0.0f; bForceStatic tests m_aRatioHistory[3]
   == 1.0f four times (integer compares, as CBike's); the taxi boost is `nCarFlags += 0x10` (an `add`); the passenger
   test is `m_nNumPassengers > 0` (`jbe`); fDriveForce is declared at the top, as 0.0f, before fFriction, AND set to
   0.0f again just before the engine test (only at the top it costs a slot and a store; only before the test, or with
   no initialiser at the top, edi and ebp swap between fDriveForce and fFriction for the ProcessCarWheelPair calls);
   fFriction reads m_fBrakePedal directly; the adhesion is divided by nNumWheels and the
   mass in two statements; the throttle and steer angle tests compare with double zeros (`fcomp qword`);
   fSteerLimitNotSkid is set to 1.0f in an else; the two water tests are `GetModelIndex() == 539 || cheat && (...)`
   (no parentheses: the plane skips the wheel tests) against a literal 1.0f, as is the roughness test's ratio. The
   hydraulic damping's first fYRotationDampForce quotient is in parentheses: without them the turn offset's sum copies
   its x right after its store, where the original copies it after the z's; with the next line's difference in
   parentheses too, or instead, the Multiply3x3 pushes move (docs/symptoms/2026-11-11-1525-*) */
void CAutomobile::ProcessControl()
{
    bool8 forceExplode = false;
    static float fThrust;
    float fDriveForce = 0.0f;
    float fFriction = 0.0f;
    // nCarFlags (ProcessAI's nProcContFlags): 1 extra grip and drive force (the car cheats, AI cars chasing a wanted
    // player, the rc bandit), 2 more of both (a chaser far behind), 8 bogged down in soft ground (no bump shakes),
    // 0x10 the taxi boost
    uint32 nCarFlags = 0;

    if (m_nVehicleFlags.bUseCarCheats)
        nCarFlags |= PROCCONT_EXTRA_GRIP;

    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    m_nVehicleFlags.bWarnedPeds = false;
    nBrakesOn = 0;
    m_nAutomobileFlags.bIsBoggedDownInSand = false;
    m_nVehicleFlags.bRestingOnPhysical = false;

    m_VehicleAudioEntity.Service();

    if (GetVehicleType() == VEHICLE_TYPE_PLANE || GetVehicleType() == VEHICLE_TYPE_HELI)
    {
        if (AutoPilot.Mission == CAutoPilot::MISSION_PLANE_CRASH_AND_BURN ||
            AutoPilot.Mission == CAutoPilot::MISSION_HELI_CRASH_AND_BURN ||
            (GetStatus() == STATUS_PLAYER && m_nHealth < VEHICLE_HEALTH_ON_FIRE && m_statusWhenEngineBlown == 2 /* in the air */))
        {
            if (GetStatus() != STATUS_WRECKED)
            {
                if ((GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.0f) || !IsInAir())
                {
                    if (m_vecMoveSpeed.z >= 0.0f || m_nPhysicalFlags.bIsInWater)
                        forceExplode = true;
                }
            }
        }
    }

    if (CCheat::IsCheatActive(CCheat::TAXINITRO_CHEAT) && GetStatus() == STATUS_PLAYER &&
        (GetModelIndex() == MODEL_TAXI || GetModelIndex() == MODEL_CABBIE))
    {
        nCarFlags += PROCCONT_TAXI_BOOST;  // taxi boost: nitro, boost jump (horn) and no horn
    }

    if (CCheat::IsCheatActive(CCheat::NITRO_CHEAT) || (nCarFlags & PROCCONT_TAXI_BOOST))
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_nNitroBoosts = NITRO_INFINITE_BOOSTS;
    }

    if (m_nVehicleFlags.bIsBus)
        ProcessAutoBusDoors();

    ProcessCarAlarm();

    UpdateClumpAlpha();

    UpdatePassengerList();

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
    {
        m_nVehicleFlags.bDriverLastFrame = false;
    }

    if (m_nNumPassengers > 0 && IsUpsideDown() && CanPedEnterCar())
    {
        // the original keeps only the calls: whatever was here compiled to nothing
    }

    if (ProcessAI(nCarFlags))
        return;

    bool bSkipPhysics = false;

    if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
    {
        bool bForceStatic = false;
        if (m_nVehicleFlags.bVehicleColProcessed == false && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
            m_vecMoveSpeed.z == 0.0f &&
            !(m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f && m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f &&
              m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f && m_aRatioHistory[REAR_RIGHT_WHEEL] == 1.0f))
            bForceStatic = true;

        float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
        if (GetVehicleType() == VEHICLE_TYPE_PLANE)
        {
            if (GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypeVehicle())
                fMoveSpeedLimit = 0.003f;
            else
                fMoveSpeedLimit = 0.009f;
            fTurnSpeedLimit = 0.003f;
            fDistanceLimit = 0.1f;
        }
        else if (GetStatus() == STATUS_WRECKED)
        {
            fMoveSpeedLimit = 0.006f;
            fTurnSpeedLimit = 0.0015f;
            fDistanceLimit = 0.015f;
        }
        else
        {
            fMoveSpeedLimit = 0.003f;
            fTurnSpeedLimit = 0.003f * 0.3f;  // the original's constant is 0.003f * 0.3f folded (one ulp above 0.0009f)
            fDistanceLimit = 0.005f;
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A car with no driver goes
        // to sleep (its physics skipped) once it has been still for more than 10 frames, still being its speeds,
        // averaged over about two frames, under limits times the time step and a frame's travel under a fixed
        // distance: 440 ms at 25 fps, 79 ms at 140, with speed limits that tighten and a travel limit that loosens as
        // the frame rate goes up. So a car woken still on the runway and lifted 2 m 200 ms later fell at 25 fps but
        // stayed up in the air from 60 fps. Here the test is 25 fps's whatever the
        // frame: its speed limits at 2.0 of time step, a 25 fps frame's share of its distance, the average's half kept
        // a 25 fps frame, and the count moves only on a frame that starts a new 40 ms of the game clock; at 25 fps
        // nothing changes
        float fAverageKept = CMaths::Pow(STATIC_TEST_AVERAGE_KEPT, CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP);
        m_vecAverageMoveSpeed = m_vecAverageMoveSpeed * fAverageKept + m_vecMoveSpeed * (1.0f - fAverageKept);
        m_vecAverageTurnSpeed = m_vecAverageTurnSpeed * fAverageKept + m_vecTurnSpeed * (1.0f - fAverageKept);
        if (((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
             (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
             GetDistanceTravelled() < fDistanceLimit * CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() && GetDamageEntity()->GetIsTypePed()) &&
             !(m_nPhysicalFlags.bIsInWater && (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr() < 2500.0f)) ||
            bForceStatic)
        {
            if (CTimer::IsNewStep(STATIC_TEST_FRAME_MS))
                m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES || bForceStatic)
            {
                if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                {
                    if (!bForceStatic || m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES)
                        // A fix of the still test's fix above (#5401, GTA_FIXES: the wiki's Fixes page). Its count
                        // moves only on a frame that starts a new 40 ms, so a car put to sleep with its count at the
                        // cap was over it again only on those frames: on the frames between (one in six at 30 fps,
                        // most from 60 fps) it woke and ran its physics for that frame. In Robbing Uncle Sam the van,
                        // its collision off inside the mission's stand-in for it (FAKE_MULE_COL) while the player
                        // sits in the forklift, ran ProcessControlCollisionCheck on such a frame when the last
                        // crate's cutscene unfroze it: its wheel lines met the stand-in's walls and it flew off. Left
                        // one over the cap, a car stays asleep through them; at 25 fps every frame counts, as PC's
                        m_nNoOfStaticFrames = STATIC_TEST_ASLEEP_FRAMES;

                    bSkipPhysics = true;
                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                }
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }

        if ((pHandling->mFlags & MF_IS_HELI) && m_aWheelAngularVelocity[1] > 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if ((GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN) && nNoOfContactWheels == 0 &&
                 GetDamageImpulseMagnitude() <= 0.0f)
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
        else if (GetModelIndex() == MODEL_VORTEX ||
                 CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) &&
                     ((m_aWheelRatios[FRONT_LEFT_WHEEL] < 1.0f &&
                       m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                      (m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f &&
                       m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                      (m_aWheelRatios[FRONT_RIGHT_WHEEL] < 1.0f &&
                       m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                      (m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f &&
                       m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW)))
        {
            bSkipPhysics = false;
            m_nNoOfStaticFrames = 0;
        }
    }

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aGroundPhysicalPtrs[i])
        {
            m_nVehicleFlags.bRestingOnPhysical = true;
            if (!CWorld::bForceProcessControl && m_aGroundPhysicalPtrs[i]->GetIsInSafePosition())
            {
                SetWasPostponed(true);
                return;
            }
        }
    }

    if (m_nVehicleFlags.bRestingOnPhysical)
    {
        bSkipPhysics = false;
        m_nNoOfStaticFrames = 0;
    }

    VehicleDamage(0.0f, 0, NULL, NULL, NULL, WEAPONTYPE_RAMMEDBYCAR);

    // PC's: a chain of ifs where Android has a switch
    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_FIRETRUK || GetModelIndex() == MODEL_SWATVAN))
    {
        FireTruckControl(NULL);
    }
    else if (GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_RCTIGER)
    {
        TankControl();
    }
    else if (GetModelIndex() == MODEL_PACKER || GetModelIndex() == MODEL_DOZER || GetModelIndex() == MODEL_DUMPER || GetModelIndex() == MODEL_CEMENT ||
             GetModelIndex() == MODEL_ANDROM || GetModelIndex() == MODEL_FORKLIFT)
    {
        if (UpdateMovingCollision(-1.0f))
            bSkipPhysics = false;
    }
    else if (GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR)
    {
        TowTruckControl();
    }
    // Fix from SilentPatch (MIT, by Silent): the firela's ladder can be raised (the right stick down, or Num2).
    // UpdateMovingCollision and PreRender both handle MODEL_FIRELA's ladder (CAR_MISC_B, by m_nSuspensionHydraulics),
    // but PC never called UpdateMovingCollision for it
    else if (GetModelIndex() == MODEL_FIRELA)
    {
        if (UpdateMovingCollision(-1.0f))
            bSkipPhysics = false;
    }
    else if (hFlagsLocal & HF_HYDRAULICS_INSTALLED)
    {
        HydraulicControl();
    }
    // PC's: the taxi boost jumps too, and doesn't get hydraulics
    else if ((CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) || (nCarFlags & PROCCONT_TAXI_BOOST)) &&
             GetStatus() == STATUS_PLAYER && m_vecMoveSpeed.MagnitudeSqr() > 0.2f * 0.2f)
    {
        BoostJumpControl();
    }

    if (hFlagsLocal & HF_NOS_INSTALLED)
        NitrousControl(0);
    else
        StopNitroEffect();

    // BombOnBoard: 1 a timed bomb and 2 an ignition bomb, both unarmed (the bomb button arms them: 4 the timed bomb
    // ticking, 5 the ignition bomb, which goes off when a driver gets in, above); 3 is a remote bomb (World.cpp)
    // PC's: the bomb button is read once, before the bomb's type
    if (FindPlayerVehicle() == this && CPad::GetPad(0)->CarGunJustDown())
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

    if (bSkipPhysics)
    {
        SkipPhysics();
        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_fTyreTemp = 1.0f;
    }
    else
    {
        if (!m_nVehicleFlags.bVehicleColProcessed)
            ProcessControlCollisionCheck(true);

        bool bPreviouslyInWater = m_nPhysicalFlags.bIsInWater;
        bool bHasHitWall = GetHasHitWall();
        bool bGrounded = false;
        if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
            bGrounded = true;

        NoteBodyAgainstWall();  // the tyres' sideways share against a wall (CVehicle::ProcessWheel, #4956)
        CPhysical::ProcessControl();

        if (GetModelIndex() == MODEL_SKIMMER)
        {
            CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
            int32 nHandlingIndex = pModelInfo->m_handlingId;
            ProcessBoatControl(mod_HandlingManager.GetBoatPointer(nHandlingIndex), GunOrientation, bHasHitWall,
                               bGrounded);
            if (m_nPhysicalFlags.bIsInWater)
                m_nPhysicalFlags.bForceFullWaterCheck = true;
            else
                m_nPhysicalFlags.bForceFullWaterCheck = false;
        }
        else
        {
            ProcessBuoyancy();
        }

        if (!bPreviouslyInWater && m_nPhysicalFlags.bIsInWater)
        {
            if (pDriver && pDriver->IsPlayer())
            {
                ((CPlayerPed *)pDriver)->ResetPlayerBreath();
            }
            else
            {
                for (int32 i = 0; i < m_nMaxPassengers; i++)
                {
                    if (pPassengers[i] && pPassengers[i]->IsPlayer())
                        ((CPlayerPed *)pPassengers[i])->ResetPlayerBreath();
                }
            }
        }

        if (GetModelIndex() == MODEL_RCBARON)
            ProcessFlyingCarStuff();

        float ratio;
        if (!m_nAutomobileFlags.bIsMonsterTruck)
        {
            int32 i = 0;
            do
            {
                ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                m_aWheelRatios[i] = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);
            } while (++i < MAX_WHEELS);
        }

        CVector aWheelSpeeds[MAX_WHEELS];
        CVector aWheelOffsets[MAX_WHEELS];

        ProcessSuspension();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                bMoreSkidMarks[i] = false;
                aWheelSkidmarkType[i] = (eSkidmarkType)g_surfaceInfos.GetSkidmarkType(m_aWheelColPoints[i].GetSurfaceTypeB());
                if (aWheelSkidmarkType[i] == SKIDMARKTYPE_SANDY)
                    bMoreSkidMarks[i] = true;

                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            }
            else if (pColData->m_useDisksNotLines)
            {
                aWheelOffsets[i] = pColData->GetDisk(i).m_vecCentre;
                aWheelOffsets[i].z -= pColData->GetDisk(i).m_fRadius;
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
            }
            else
            {
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd);
            }
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
                m_aGroundPhysicalPtrs[i] = NULL;
            }
        }

        float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

        // the line table's columns put the brake test before fSpeed; the compiler folds fSpeed > 0.15f into the brake
        // test's block and moves it first, as in the original
        if (m_nVehicleFlags.bAudioChangingGear && GetGasPedal() > 0.4f && GetBrakePedal() < 0.1f && fSpeed > 0.15f &&
            this == FindPlayerVehicle() && TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_1STPERSON)
        {
            bool bOkToChange = false;
            if (GetStatus() == STATUS_PLAYER && !(pHandling->mFlags & MF_IS_BUS))
            {
                if (m_nBusDoorTimer > 0)
                {
                    if (m_nBusDoorTimer > CTimer::GetTimeElapsedInMilliseconds())
                        m_nBusDoorTimer -= CTimer::GetTimeElapsedInMilliseconds();
                    else
                        m_nBusDoorTimer = 0;
                }
                else
                {
                    bOkToChange = true;
                    m_nBusDoorTimer = GEARCHANGE_INTERVAL;  // the bus door timer doubles as the gear change timer
                }
            }

            if ((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                 m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT) &&
                (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                 m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT))
            {
                ApplyTurnForce(GEARCHANGE_MULT * CMaths::Min(m_fTurnMass, 2500.0f) * GetMatrix().GetUp(),
                               -1.0f * GetMatrix().GetForward());
            }
        }

        fFriction = m_fBrakePedal * pHandling->fBrakeDeceleration * CTimer::GetTimeStep();

        nNoOfContactWheels = 0;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 0;

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                m_aWheelCounts[i] = 4.0f;
            else
                // the macro: the original's DWARF has the GetTimeStep inlined on this line (5501) but no CMaths::Max
                m_aWheelCounts[i] = MAX(m_aWheelCounts[i] - CTimer::GetTimeStep(), 0.0f);

            if (m_aWheelCounts[i] > 0.0f)
            {
                nNoOfContactWheels++;
                switch (pHandling->Transmission.m_nDriveType)
                {
                case '4':
                    m_nDriveWheelsOnGround++;
                    break;
                case 'F':
                    if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                        m_nDriveWheelsOnGround++;
                    break;
                case 'R':
                    if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                        m_nDriveWheelsOnGround++;
                    break;
                }
            }
        }

        uint8 nDriveForceCheat = 0;
        if ((hFlagsLocal & HF_NOS_INSTALLED) && m_fTyreTemp < 0.0f)
            nDriveForceCheat = TRANSMISSION_CHEAT_NITROS;
        else if ((nCarFlags & PROCCONT_EXTRA_GRIP) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            nDriveForceCheat = TRANSMISSION_CHEAT_AI;

        fDriveForce = 0.0f;
        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & (MF_IS_HELI | MF_IS_PLANE)))
        {
            // Columns: the call at 5573:42 and the vdiv at 5574:16 (`/=`) with the mass at 19 fit these two
            // statements at three tabs. The static fThrust is only declared (the DWARF lists it, with no location):
            // storing the call's result in it keeps a store to its global in the early passes (until the first
            // GlobalOpt), which changes arm64's wheel loop registers (#2066).
            fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(
                m_fGasPedal, m_nCurrentGear, m_fGearChangeCount, fSpeed, &m_fEngineRevs, &m_fEngineForce,
                m_nDriveWheelsOnGround, nDriveForceCheat);
            fDriveForce /= m_fMassMultiplier;
        }

        float fAdhesiveScalar;
        if (GetStatus() == STATUS_PHYSICS)
            fAdhesiveScalar = m_fExtraTractionMult * G_fGravity * pHandling->fTractionMultiplier;
        else
            fAdhesiveScalar = G_fGravity * pHandling->fTractionMultiplier;
        // G_fGravity (handlingMgr.h, 0x3B83126E: one ulp below 0.004f) and nNumWheels are in the original CU's DWARF,
        // which only lists the constants code uses; G_fGravity is the only use of its value here, the adhesion shared
        // out over the four wheels the likeliest of nNumWheels' (unconfirmed: any 4 compiles the same).
        // m_fMassMultiplier is the DWARF's name for the field at 0x98
        fAdhesiveScalar /= nNumWheels;
        fAdhesiveScalar /= m_fMassMultiplier;

        if (CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            fAdhesiveScalar *= 4.0f;
        else if (GetModelIndex() == MODEL_VORTEX && ((CPlane *)this)->m_fThrottleControl == 0.0)
            fAdhesiveScalar *= 4.0f;

        if (this != FindPlayerVehicle())
        {
            if ((nCarFlags & PROCCONT_EXTRA_GRIP) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
            {
                fAdhesiveScalar *= 1.2f;
                fDriveForce *= 1.4f;
                if ((nCarFlags & PROCCONT_MORE_GRIP) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
                {
                    fAdhesiveScalar *= 1.3f;
                    fDriveForce *= 1.4f;
                }
            }
        }

        static float fDoSpeepSteerFrac = 4.0f;

        if (fDoSpeepSteerFrac > 0.0f)
        {
            float fSteerLimitNotSkid;
            if (fSpeed > 0.01f && (m_aWheelCounts[FRONT_LEFT_WHEEL] > 0.0f || m_aWheelCounts[REAR_LEFT_WHEEL] > 0.0f) &&
                GetStatus() == STATUS_PLAYER)
            {
                float fRightDotProd = DotProduct(m_vecMoveSpeed, GetMatrix().GetRight());

                CColPoint colTempPoint;
                colTempPoint.SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                colTempPoint.SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
                float fAdhesiveLimit = fAdhesiveScalar * fDoSpeepSteerFrac * 4.0f * g_surfaceInfos.GetAdhesiveLimit(colTempPoint);

                // two lines, as the original's DWARF has the Min on one (5621) and the ASin and the divide on the next
                fSteerLimitNotSkid = CMaths::Min(1.0f, fAdhesiveLimit / (fSpeed * fSpeed));
                fSteerLimitNotSkid = CMaths::ASin(fSteerLimitNotSkid) / DEGTORAD(pHandling->fSteeringLock);

                if ((m_fSteerAngle < 0.0 && fRightDotProd > 0.05f) ||
                    (m_fSteerAngle > 0.0f && fRightDotProd < -0.05f) || GetIsHandbrakeOn())
                    fSteerLimitNotSkid = 1.0f;

                fSteerLimitNotSkid = CMaths::Min(1.0f, fSteerLimitNotSkid);
            }
            else
                fSteerLimitNotSkid = 1.0f;
            m_fSteerAngle *= fSteerLimitNotSkid;
        }

        bool bDoRearWheelsFirst = hFlagsLocal & HF_PROCESS_REARWHEEL_1ST;
        float fUseSteerAngle;
        if (!bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                                fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fUseSteerAngle = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fUseSteerAngle = m_f2ndSteerAngle;
        else
            fUseSteerAngle = -999.0f;

        ProcessCarWheelPair(REAR_LEFT_WHEEL, REAR_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                            fAdhesiveScalar, fDriveForce, fFriction, false);

        if (bDoRearWheelsFirst)
        {
            if (hFlagsLocal & HF_STEER_REARWHEELS)
                fUseSteerAngle = -999.0f;
            else
                fUseSteerAngle = m_fSteerAngle;

            ProcessCarWheelPair(FRONT_LEFT_WHEEL, FRONT_RIGHT_WHEEL, fUseSteerAngle, aWheelSpeeds, aWheelOffsets,
                                fAdhesiveScalar, fDriveForce, fFriction, true);
        }

        if (GetStatus() == STATUS_PLAYER)
        {
            ProcessSirenAndHorn(!(hFlagsLocal & HF_HYDRAULICS_INSTALLED) &&
                                !CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) && !(nCarFlags & PROCCONT_TAXI_BOOST));
        }
        else if (!IsAlarmActivated())
        {
            ReduceHornCounter();
        }

        if (GetModelIndex() != MODEL_RCBARON)
            ProcessFlyingCarStuff();
    }

    ProcessCarOnFireAndExplode(forceExplode);

    if (m_nVehicleFlags.bSirenOrAlarm && (CTimer::m_FrameCounter & 7) == 5 && UsesSiren() && GetModelIndex() != MODEL_MRWHOOP &&
        FindPlayerVehicle() == this)
    {
        CCarAI::MakeWayForCarWithSiren(this);
    }

    float fBumpShakePad = 0.0f;
    float fSurfaceShakePad = 0.0f;
    float fVelSqr = m_vecMoveSpeed.MagnitudeSqr();
    float fCountWheelSpin = 0.0f;
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        float fWheelRatioDiff;
        fWheelRatioDiff = m_aRatioHistory[i] - m_aWheelRatios[i];
        // columns: the flags test comes before fVelSqr in the source (the compiler moves fVelSqr first)
        if (fWheelRatioDiff > 0.3f && !(nCarFlags & PROCCONT_SOFT_GROUND) && fVelSqr > 0.2f * 0.2f)
        {
            if (Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
            {
                // the original keeps only the call: whatever was here compiled to nothing
            }

            if (fWheelRatioDiff > fBumpShakePad)
                fBumpShakePad = fWheelRatioDiff;
        }

        if (m_aWheelRatios[i] < 1.0f && GetStatus() == STATUS_PLAYER)
        {
            float fShake = g_surfaceInfos.GetRoughness(m_aWheelColPoints[i].GetSurfaceTypeB()) * 0.1f;
            fSurfaceShakePad = CMaths::Max(fSurfaceShakePad, fShake);
        }

        if (m_aWheelCounts[i] <= 0.0f && (GetGasPedal() > 0.5f || GetGasPedal() < -0.5f) &&
            (((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) &&
              mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID)) ||
             ((i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL) &&
              mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))))
            fCountWheelSpin += CVehicle::WHEELSPIN_INAIR_TARGET_RATE;
        else if (m_aWheelState[i] == WS_SPINNING)
            fCountWheelSpin += CVehicle::WHEELSPIN_TARGET_RATE;

        m_aRatioHistory[i] = m_aWheelRatios[i];
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    if (pHandling->Transmission.m_nDriveType == '4')
        fCountWheelSpin /= 4.0f;
    else
        fCountWheelSpin /= 2.0f;

    float fDampRate = 0.0f;  // the DWARF's location lists start fDampRate and fTempMoveSpeed at 0
    if (fCountWheelSpin < m_fWheelSpinForAudio)
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_FALL_RATE, CTimer::GetTimeStep());
    else
        fDampRate = CMaths::Pow(CVehicle::WHEELSPIN_RISE_RATE, CTimer::GetTimeStep());
    m_fWheelSpinForAudio = m_fWheelSpinForAudio * fDampRate + fCountWheelSpin * (1.0f - fDampRate);

    // the pad's bump and surface shakes are cut for the last 1247 ms of every 2048
    if ((CTimer::GetTimeInMilliseconds() & 2047) > 800)
    {
        if (fSurfaceShakePad >= 0.29f)
            fBumpShakePad = 0.0f;
        fSurfaceShakePad = 0.0f;
    }

    float fTempMoveSpeed = 0.0f;
    if (!(nCarFlags & PROCCONT_SOFT_GROUND) && (fBumpShakePad > 0.0f || fSurfaceShakePad > 0.0f) &&
        GetStatus() == STATUS_PLAYER && (fTempMoveSpeed = m_vecMoveSpeed.MagnitudeSqr()) > 0.1f * 0.1f)
    {
        fTempMoveSpeed = CMaths::Sqrt(fTempMoveSpeed);
        if (fBumpShakePad > 0.0f)
        {
            uint8 nFreq = MIN(250.0f, 100.0f + fBumpShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 20000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
        else
        {
            uint8 nFreq = MIN(150.0f, 40.0f + fSurfaceShakePad * 200.0f * fTempMoveSpeed * 2000.0f / m_fMass);
            uint16 nLength = 5000.0f * CTimer::GetTimeStep() / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
        }
    }

    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bAudioChangingGear = false;

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);

    if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && m_vecMoveSpeed.Magnitude() < 0.2f)
    {
        bool bDoDamping = false;
        // A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): a car with hydraulics and no special
        // col model (m_nSpecialColModel -1, any car that wasn't given a script's hydraulic controls) reads entry -1, the
        // 40 bytes before the table, which is undefined. PC's bytes there are G_fGravity and GAME_VELOCITY_CONST
        // (Transmission.cpp's, 0.004 and 0.0056), gpClumpToAddTo and vehicleUnreferencedWord (0), so neither pair is
        // above 0.5 and the test is false. That's the result here, as Android's test of -1 gives it
        if (GetStatus() == STATUS_PHYSICS && m_nSpecialColModel != -1 &&
            ((CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_LEFT_WHEEL] > 0.5f &&
              CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_LEFT_WHEEL] > 0.5f) ||
             (CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[FRONT_RIGHT_WHEEL] > 0.5f &&
              CVehicle::m_aSpecialHydraulicData[m_nSpecialColModel].aScriptControl[REAR_RIGHT_WHEEL] > 0.5f)))
        {
            bDoDamping = true;
        }
        else if (GetStatus() == STATUS_PLAYER && pDriver && pDriver->IsPlayer())
        {
            CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            if (CMaths::Abs(pPad->GetCarGunLeftRight()) > 50.0f &&
                CMaths::Abs(pPad->GetCarGunUpDown()) < 50.0f)
                bDoDamping = true;
        }

        static float HYDRAULIC_Y_ROTATION_DAMPING = 0.985f;
        static float HYDRAULIC_Y_ROTATION_SPEED_DAMPING = 5.0f;
        if (bDoDamping)
        {
            float fYRotationResistance = CMaths::Pow(HYDRAULIC_Y_ROTATION_DAMPING, CTimer::GetTimeStep());
            float fYRotationSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
            float fYRotationDampForce =
                fYRotationResistance / (1.0f + HYDRAULIC_Y_ROTATION_SPEED_DAMPING * fYRotationSpeed * fYRotationSpeed);
            fYRotationDampForce = CMaths::Pow(fYRotationDampForce, CTimer::GetTimeStep());
            fYRotationDampForce = fYRotationSpeed * fYRotationDampForce - fYRotationSpeed;

            CVector vecTurnForce = -1.0f * GetMatrix().GetUp() * fYRotationDampForce * m_fTurnMass;
            CVector vecTurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);  // a DWARF local
            ApplyTurnForce(vecTurnForce, vecTurnOffset);
        }
    }

    if (m_pTowingVehicle)
    {
        if (GetStatus() == STATUS_TRAILER)
        {
            bool bApplyToTractor = false;
            if (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f ||
                m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f || m_vecMoveSpeed.MagnitudeSqr() > 0.1f * 0.1f)
            {
                bApplyToTractor = true;
                m_pTowingVehicle->UpdateTractorLink(false, false);
            }
            UpdateTrailerLink(false, false);

            if (m_pTowingVehicle && GetStatus() == STATUS_TRAILER)
            {
                if (bApplyToTractor)
                    m_pTowingVehicle->UpdateTractorLink(false, true);
                UpdateTrailerLink(false, true);
            }
        }
        else
        {
            BreakTowLink();
        }
    }
    else if (m_pVehicleBeingTowed)
    {
        if (m_pVehicleBeingTowed->GetStatus() != STATUS_TRAILER)
        {
            m_pVehicleBeingTowed->CleanUpOldReference((CEntity **)&m_pVehicleBeingTowed);
            m_pVehicleBeingTowed = NULL;
        }
        else if (m_pVehicleBeingTowed->m_pTowingVehicle == this)
        {
            RemoveFromMovingList();
            AddToMovingList();
        }
    }

    if (m_nPhysicalFlags.bInfiniteMass && m_nPhysicalFlags.bInfiniteMassFixed)
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). With no throttle, a car is
    // stopped dead on any frame its speed is under 0.005 (0.25 m/s) on all three axes, but what its springs and
    // gravity add to the speed in a frame goes with the time step, so the shorter the frame, the less the speed can
    // grow past the limit before the next stop: at high frame rates a car freezes wherever its bounce slows down, not
    // where the springs hold it. A Savanna dropped onto the runway came to rest 13.40 m up at 25 fps, 13.50 at 60 and
    // 140 and 13.22 from 300 fps, and its hydraulics' jump and tilt start from there (a jump 0.81 m high at 25 fps,
    // 1.54 uncapped). Here the limit is 25 fps's to the time step's share of it, so a car is stopped where one 25 fps
    // frame's forces couldn't move it; at 25 fps nothing changes
    else if (!bSkipPhysics && (GetGasPedal() == 0.0f || GetStatus() == STATUS_WRECKED) &&
             CMaths::Abs(m_vecMoveSpeed.x) < RESTING_SPEED_LIMIT_PER_TIME_STEP * CTimer::GetTimeStep() &&
             CMaths::Abs(m_vecMoveSpeed.y) < RESTING_SPEED_LIMIT_PER_TIME_STEP * CTimer::GetTimeStep() &&
             CMaths::Abs(m_vecMoveSpeed.z) < RESTING_SPEED_LIMIT_PER_TIME_STEP * CTimer::GetTimeStep() &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() == FindPlayerPed()))
    {
        // "!(... && ... != 0.0f)": on arm64 the plane's throttle test branches away on "!=" (b.ne, then b), and the
        // branch frequencies move forceExplode's reload into the wheel count loop as in the original
        if (!(GetVehicleType() == VEHICLE_TYPE_PLANE && ((CPlane *)this)->m_fThrottleControl != 0.0f) &&
            !(GetVehicleType() == VEHICLE_TYPE_HELI && ((CHeli *)this)->m_fThrottleControl != 0.0f))
        {
            if (m_nSuspensionHydraulics == 0.0f || m_nSuspensionHydraulics == m_nOldSuspensionHydraulics)
            {
                if (!m_nPhysicalFlags.bIsInWater)
                {
                    // A moving tractor skips the rest, with an empty then-arm: line 6016's columns have the
                    // m_pTowingVehicle load at the condition's start (no "!"), its branch at the operator one space
                    // after the name, the x load one "(" after the next operator, and each component's branch 8
                    // columns after its load ("x!=0.0f ||"). Written as "!m_pTowingVehicle || (x == 0 && ...)" the
                    // z test is if-converted (other branch weights)
                    if (m_pTowingVehicle &&
                        (m_pTowingVehicle->m_vecMoveSpeed.x != 0.0f || m_pTowingVehicle->m_vecMoveSpeed.y != 0.0f ||
                         m_pTowingVehicle->m_vecMoveSpeed.z != 0.0f))
                    {
                    }
                    else
                    {
                        if (m_aRatioHistory[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                            m_aRatioHistory[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                            m_aRatioHistory[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT ||
                            m_aRatioHistory[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT)
                        {
                            if (GetModelIndex() == MODEL_VORTEX ||
                                CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) &&
                                    ((m_aRatioHistory[FRONT_LEFT_WHEEL] < 1.0f &&
                                      m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                     (m_aRatioHistory[REAR_LEFT_WHEEL] < 1.0f &&
                                      m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                     (m_aRatioHistory[FRONT_RIGHT_WHEEL] < 1.0f &&
                                      m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW) ||
                                     (m_aRatioHistory[REAR_RIGHT_WHEEL] < 1.0f &&
                                      m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_WATER_SHALLOW)))
                            {
                                m_nNoOfStaticFrames = 0;
                            }
                            else
                            {
                                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                                m_vecTurnSpeed.z = 0.0f;
                            }
                        }
                    }
                }
            }
        }
    }

    if (CWeather::Earthquake > 0.0f)
    {
        CVector EPos = GetPosition();
        EPos.z += CGeneral::GetRandomNumberInRange(0.0f, CWeather::Earthquake * 0.5f);
        SetPosition(EPos);
    }

    if (GetModelIndex() == MODEL_COMBINE)
        ProcessHarvester();

    if (GetModelIndex() == MODEL_RHINO && (m_vecMoveSpeed.x != 0.0f || m_vecMoveSpeed.y != 0.0f || m_vecMoveSpeed.z != 0.0f ||
                                   m_vecTurnSpeed.x != 0.0f || m_vecTurnSpeed.y != 0.0f || m_vecTurnSpeed.z != 0.0f))
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
    }
}

/* PC's: the wanted level is > WANTED_LEVEL3, the four ram and block missions are tested one by one (2, 4, 3, 5), the
   mouse is used in the air when it's on for the camera (where Android asks CHID for a keyboard), and two tests of the
   driver's state and the models come in another order; the crime scan's status tests start with ABANDONED and
   WRECKED; the remote's detonation tests CarGunJustDown first; the balance flips on `!(right.z > 0.0f)` (`je`, where
   `<= 0.0f` gives `jp`); fRotForce starts as CAR_INAIR_ROTF and is multiplied by the stat in the else, then by the Min
   and the turn mass in two statements; the in-air tests take the turn speed first (`fRotSpeed < CAR_INAIR_ROTLIM &&
   fStickX < 0.0f`); the soft-ground models are 441, 495, 424. The disabled case returns where the others break (with
   `break`, cl keeps the wrecked case's copy of the shared steer/gas/alarm tail, where the original keeps the disabled
   case's and has the wrecked case jump back into it), and the pitch force is `(fRotForce * fStickY * time step) * up`
   (the roll's `fRotForce * (fStickX * time step)` form schedules its `mov edi, eax` two instructions later) */
bool CAutomobile::ProcessAI(uint32 &nProcContFlags)
{
    CColModel *pColModel = &GetColModel();

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
        return false;

    if (FindPlayerVehicle() && this != FindPlayerVehicle() &&
        FindPlayerPed()->GetWantedLevel() > WANTED_LEVEL3 &&
        (AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_FARAWAY ||
         AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY ||
         AutoPilot.Mission == CAutoPilot::MISSION_RAMPLAYER_CLOSE ||
         AutoPilot.Mission == CAutoPilot::MISSION_BLOCKPLAYER_CLOSE) &&
        FindPlayerSpeed().Magnitude() > 0.3f)
    {
        nProcContFlags |= PROCCONT_EXTRA_GRIP;

        if ((FindPlayerSpeed().Magnitude() > 0.4f && m_vecMoveSpeed.Magnitude() < 0.3f) ||
            (GetPosition() - FindPlayerCoors()).Magnitude() > 50.0f)
        {
            nProcContFlags |= PROCCONT_MORE_GRIP;
        }
    }
    else if (GetModelIndex() == MODEL_RCBANDIT && GetStatus() != STATUS_PLAYER_REMOTE)
    {
        nProcContFlags |= PROCCONT_EXTRA_GRIP;
    }

    if ((nProcContFlags & PROCCONT_EXTRA_GRIP) || CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT))
    {
        m_vecCOM.z = -m_fHeightAboveRoad + 0.3f * m_fSuspensionLength[FRONT_LEFT_WHEEL];
    }
    else if (GetStatus() == STATUS_PHYSICS)
    {
        if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
        {
            if (AutoPilot.Mission != CAutoPilot::MISSION_NONE && pColModel->GetCollisionData() &&
                pColModel->GetCollisionData()->m_nNoOfLines > 0)
            {
                m_vecCOM.y = 0.5f * (pColModel->GetCollisionData()->m_pLineArray[0].m_vecStart.y +
                                     pColModel->GetCollisionData()->m_pLineArray[1].m_vecStart.y);
                hFlagsLocal |= HF_NPC_NEUTRAL_HANDLING;
            }
            else
            {
                m_vecCOM = pHandling->CentreOfMass;
                hFlagsLocal &= ~HF_NPC_NEUTRAL_HANDLING;
            }
        }

        if (hFlagsLocal & HF_NPC_ANTI_ROLL)
            m_vecCOM.z = pHandling->CentreOfMass.z + (pColModel->GetBoundBoxMin().z - pHandling->CentreOfMass.z) * 0.4f;
    }
    else
    {
        m_vecCOM = pHandling->CentreOfMass;
    }

    if (GetStatus() != STATUS_ABANDONED && GetStatus() != STATUS_WRECKED && GetStatus() != STATUS_PLAYER &&
        GetStatus() != STATUS_PLAYER_REMOTE && GetStatus() != STATUS_PLAYER_DISABLED)
    {
        if (GetIsLawEnforcer())
            ScanForCrimes();
    }

    if (m_nVehicleFlags.bCanPark && !m_nVehicleFlags.bParking && VehicleCreatedBy != MISSION_VEHICLE &&
        AutoPilot.Mission == CAutoPilot::MISSION_CRUISE && ((CTimer::m_FrameCounter + RandomSeed) & 15) == 0 &&
        GetModelIndex() != MODEL_TAXI && GetModelIndex() != MODEL_CABBIE)
    {
        const CVector &vPos = GetPosition();
        const CVector &vForward = GetMatrix().GetForward();
        const CVector &vRight = GetMatrix().GetRight();
        const float fForwardDist = 10.0f;
        const float fRightDist = 3.0f;
        CVector vTargetPos = vPos + vForward * fForwardDist + vRight * fRightDist;

        CColPoint colPoint;
        CEntity *pHitEntity = NULL;
        if (CWorld::ProcessLineOfSight(vPos, vTargetPos, colPoint, pHitEntity, true, true, true, false, false, false,
                                       false, false))
        {
            if (pHitEntity == this)
                CCarAI::GetCarToParkAtCoors(this, &vTargetPos);
        }
        else
        {
            // the two calls are tail-merged into one (the line table puts it on the pHitEntity test's line)
            CCarAI::GetCarToParkAtCoors(this, &vTargetPos);
        }
    }

    bool bPlayerRemote = false;
    Int32 IndexOfRemotePlayer = -1;

    switch (GetStatus())
    {
    case STATUS_PLAYER_REMOTE:
        if (CPad::GetPad(0)->CarGunJustDown() && !CVehicle::bDisableRemoteDetonation)
        {
            BlowUpCar(FindPlayerPed(), false);
            CRemote::TakeRemoteControlledCarFromPlayer(true);
        }

        if (GetModelIndex() == MODEL_RCBANDIT && !CVehicle::bDisableRemoteDetonationOnContact)
        {
            CVector Temp, Temp2 = FindPlayerCoors();  // both unused

            if (RcbanditCheckHitWheels() || m_nPhysicalFlags.bIsInWater)
            {
                // blow up the rc bandit
                CRemote::TakeRemoteControlledCarFromPlayer(true);
                BlowUpCar(FindPlayerPed(), false);
            }
        }

        if (CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == this)
            bPlayerRemote = true;
        // fall through
    case STATUS_PLAYER:
    {
        if (!bPlayerRemote && (pDriver == NULL || pDriver->GetPedState() == PED_EXIT_CAR ||
                               pDriver->GetPedState() == PED_DRAGGED_FROM_CAR || pDriver->GetPedState() == PED_ARRESTED))
            break;

        CPad *pPad = NULL;
        if (pDriver)
            pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

        PruneReferences();

        if (bPlayerRemote)
        {
            IndexOfRemotePlayer = CWorld::FindPlayerSlotWithRemoteVehiclePointer(this);
            if (IndexOfRemotePlayer >= 0)
                ProcessControlInputs(IndexOfRemotePlayer);
        }
        else if (pDriver->GetPedType() == PEDTYPE_PLAYER1 || pDriver->GetPedType() == PEDTYPE_PLAYER2)
        {
            ProcessControlInputs(pDriver->GetPedType());
        }

        if (GetStatus() == STATUS_PLAYER && GetVehicleType() != VEHICLE_TYPE_HELI &&
            (GetModelIndex() == MODEL_VORTEX || GetVehicleType() != VEHICLE_TYPE_PLANE) && GetModelIndex() != MODEL_SWATVAN &&
            GetModelIndex() != MODEL_RHINO)
        {
            DoDriveByShootings();
        }

        // the player's air control: after 500 ms on fewer than three wheels, growing over the next 1000 ms
        if (CWorld::Players[CWorld::PlayerInFocus].nCarLess3WheelCounter > 500 &&
            GetVehicleType() != VEHICLE_TYPE_HELI && GetVehicleType() != VEHICLE_TYPE_PLANE)
        {
            float fCountScale = MIN(CWorld::Players[CWorld::PlayerInFocus].nCarLess3WheelCounter - 500, 1000) / 500.0f;
            // the matrix test before pPad: picked from the bytes (the registers of the compare), unconfirmed
            if (GetMatrix().GetUp().z > -0.4f && pPad)
            {
                if (!(GetMatrix().GetRight().z > 0.0f))
                    fCountScale *= -1.0f;

                m_vecCOM.z = pHandling->CentreOfMass.z + fCountScale * CAR_BALANCE_MULT *
                                                             (pPad->GetSteeringLeftRight() / PAD_STICK_RANGE) *
                                                             pColModel->GetBoundBoxMax().z;
            }
            else
            {
                m_vecCOM.z = pHandling->CentreOfMass.z - 0.5f * CAR_BALANCE_MULT * pColModel->GetBoundBoxMax().z;
            }
        }
        else
        {
            m_vecCOM.z = pHandling->CentreOfMass.z;
        }

        // the wheels test first: SimplifyCFG then merges it with the pPad test into one condition, whose two
        // branches share one column in the original (6339:30); the merged branch's probability places the
        // strong-grip else above after the in-air code on arm64
        if (nNoOfContactWheels == 0 && pPad && GetVehicleType() != VEHICLE_TYPE_HELI &&
            GetVehicleType() != VEHICLE_TYPE_PLANE)
        {
            float fRotSpeed;
            float fRotForce = CAR_INAIR_ROTF;
            if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK)
                fRotForce = MTRUCK_INAIR_ROTF;
            else
                fRotForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_CAR_INAIR_BALANCE);

            fRotForce *= CMaths::Min(1.0f, 3000.0f / m_fTurnMass);
            fRotForce *= m_fTurnMass;

            float fStickX = pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
            float fStickY = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;

            // PC's: the mouse when it's on for the camera, where Android asks CHID for a keyboard
            // Fix from SilentPatch (MIT, by Silent): the mouse turns the car in the air only with Steer with Mouse on.
            // PC tested the mouse camera instead, so with the option off a mouse moved to look around in a jump
            // rotated the car
            if (CVehicle::m_bEnableMouseSteering && CMaths::Abs(fStickX) < 0.05f && CMaths::Abs(fStickY) < 0.05f)
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The mouse's
                // movement this frame stands in for the stick, and the torque below is the stick times the time step:
                // a movement of the hand spread over more frames turned the car less, 18% as far at 140 fps as at
                // 25 and 8% at 300. Here the frame's movement is taken as a 25 fps frame's (times 2.0 over the time
                // step), so the same movement turns it as far at every rate; at 25 fps nothing changes
                float fMouseScale = CAR_INAIR_MOUSE_TIME_STEP / CMaths::Max(0.01f, CTimer::GetTimeStep());
                fStickX = CMaths::Min(1.5f,
                                      CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().x * CAR_INAIR_MOUSE_MULT * fMouseScale));
                fStickY = CMaths::Min(1.5f,
                                      CMaths::Max(-1.5f, pPad->GetAmountMouseMoved().y * CAR_INAIR_MOUSE_MULT * fMouseScale));
            }

            if (pPad->GetHandBrake())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetUp());
                if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickX < 0.0f) ||
                    (fRotSpeed > -CAR_INAIR_ROTLIM && fStickX > 0.0f))
                {
                    ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
            else if (!pPad->GetAccelerate())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetForward());
                if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickX < 0.0f) ||
                    (fRotSpeed > -CAR_INAIR_ROTLIM && fStickX > 0.0f))
                {
                    ApplyTurnForce(fRotForce * (fStickX * CTimer::GetTimeStep()) * GetMatrix().GetRight(),
                                   m_vecCOM + GetMatrix().GetUp());
                }
            }

            if (!pPad->GetAccelerate())
            {
                fRotSpeed = DotProduct(m_vecTurnSpeed, GetMatrix().GetRight());
                if ((fRotSpeed < CAR_INAIR_ROTLIM && fStickY < 0.0f) ||
                    (fRotSpeed > -CAR_INAIR_ROTLIM && fStickY > 0.0f))
                {
                    ApplyTurnForce((fRotForce * fStickY * CTimer::GetTimeStep()) * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
        }

        DoSoftGroundResistance(nProcContFlags);
        break;
    }
    case STATUS_SIMPLE:
    {
        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        CCarCtrl::UpdateCarOnRails(this);

        nNoOfContactWheels = MAX_WHEELS;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = MAX_WHEELS;

        pHandling->Transmission.CalculateGearForSimpleCar(AutoPilot.ActualSpeed / 50.0f, m_nCurrentGear);
        float wheelRot = ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed, 0.35f);
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). ProcessWheelRotation gives
        // the wheels' turn a time step, and PC adds it once a frame here (on top of PreRender's turn a time step for
        // the wheels on the ground), so on-rails traffic's wheels turned 1.5 times as fast as the car rolls at 25 fps,
        // 3.4 times at 120, 7 at 300 and 50 uncapped. Here it's half of it a time step (all of it in a 25 fps frame,
        // ON_RAILS_WHEEL_TURN_PER_TIME_STEP): at 25 fps nothing changes
        wheelRot *= ON_RAILS_WHEEL_TURN_PER_TIME_STEP * CTimer::GetTimeStep();
        m_aWheelPitchAngles[FRONT_LEFT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[REAR_LEFT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[FRONT_RIGHT_WHEEL] += wheelRot;
        m_aWheelPitchAngles[REAR_RIGHT_WHEEL] += wheelRot;

        PlayHornIfNecessary();
        ReduceHornCounter();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        return true;
    }
    case STATUS_PHYSICS:
    case STATUS_GHOST:
        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        CCarCtrl::ReconsiderRoute(this);
        PlayHornIfNecessary();

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }

        if ((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
            (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
             g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND))
        {
            if (GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_SANDKING && GetModelIndex() != MODEL_BFINJECT)
            {
                m_nAutomobileFlags.bIsBoggedDownInSand = true;

                if (CWeather::WetRoads > 0.0f)
                    ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * (1.0f - CWeather::WetRoads) * m_fMass *
                                   CTimer::GetTimeStep() * m_vecMoveSpeed);
                else
                    ApplyMoveForce(-SAND_WHEEL_MOVERES_MULT * m_fMass * CTimer::GetTimeStep() * m_vecMoveSpeed);
            }
        }
        break;
    case STATUS_ABANDONED:
        for (int w = 0; w < MAX_WHEELS; w++)
        {
            if (m_aGroundPhysicalPtrs[w])
                m_nVehicleFlags.bRestingOnPhysical = true;
        }

        if (GetVehicleType() == VEHICLE_TYPE_HELI ||
            (GetVehicleType() == VEHICLE_TYPE_PLANE && m_vecMoveSpeed.MagnitudeSqr() < 0.1f))
            SetBrakePedal(1.0f);

        if (m_nVehicleFlags.bRestingOnPhysical)
        {
            SetBrakePedal(0.5f);
        }
        else
        {
            if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
                SetBrakePedal(0.2f);
            else
                SetBrakePedal(0.0f);
        }
        SetIsHandbrakeOn(false);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
        }
        break;
    case STATUS_PLAYER_DISABLED:
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f ||
            (pDriver && pDriver->IsPlayer() &&
             (pDriver->GetPedState() == PED_ARRESTED ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
              pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN))))
        {
            SetIsHandbrakeOn(true);
            SetBrakePedal(1.0f);
            SetGasPedal(0.0f);
        }
        else
        {
            SetBrakePedal(0.0f);
            SetIsHandbrakeOn(false);
        }
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;
        return false;
    case STATUS_WRECKED:  // after STATUS_PLAYER_DISABLED: the inlined calls' lines (6525-6529)
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(true);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (!IsAlarmActivated())
            m_cHorn = 0;
        break;
    case STATUS_TRAILER:
        // the order of the inlined setters' lines in the arm64 DWARF (6537-6540)
        SetBrakePedal(0.0f);
        SetIsHandbrakeOn(false);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);

        if (m_pTowingVehicle == NULL)
            BreakTowLink();
        break;
    }

    return false;
}

void CAutomobile::ProcessControlCollisionCheck(bool bDoMovement)
{
    CMatrix matOld(GetMatrix());

    SetIsStuck(false);

    SkipPhysics();

    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;

    for (int i = 0; i < MAX_WHEELS; i++)
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;

    if (bDoMovement)
    {
        ApplyMoveSpeed();
        ApplyTurnSpeed();

        uint16 nCounter = 0;
        while (CheckCollision() && nCounter++ < 5)  // up to five tries to move clear
        {
            GetMatrix() = matOld;
            ApplyMoveSpeed();
            ApplyTurnSpeed();
        }
    }
    else
    {
        bool bUsesCollision = GetUsesCollision();
        SetUsesCollision(false);
        CheckCollision();
        SetUsesCollision(bUsesCollision);
    }

    SetIsInSafePosition(true);
    SetIsStuck(false);
}

void CAutomobile::ProcessHarvester()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    // make sure the harvester's body parts are streamed in
    CStreaming::m_bStreamHarvesterModelsThisFrame = true;

    // not const, as libGTASA's DWARF has it (6618): the original has no copy of CMatrix's const GetRight, so PC's
    // unit didn't call it (#3901); a const mat with GetMatrix().GetRight() or m_pMat->GetRight() moves the frame
    CMatrix &mat = GetMatrix();
    if (m_vecMoveSpeed.Magnitude2D() > 0.01f)
    {
        if (CTimer::m_FrameCounter & 1)
        {
            CPedPool &pool = CPools::GetPedPool();
            CPed *pPed;
            int32 i = pool.GetSize();

            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed && !pPed->IsPlayer())
                {
                    // is the ped in front of the blades?
                    CVector RelCoors = pPed->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pPed->FlagToDestroyWhenNextProcessed();
                                m_HarvesterTimer = HARVESTER_BODY_PART_FRAMES;
                                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BODY_HARVEST, 0.0f);
                            }
                        }
                    }
                }
            }
        }
        else
        {
            // the flag, not GetIsVisible(): line 6663's columns (129, then the "&&" at 140) fit m_nFlags.bIsVisible
            CObjectPool &pool = CPools::GetObjectPool();
            CObject *pObject;
            int32 i = pool.GetSize();

            while (i--)
            {
                pObject = pool.GetSlot(i);
                if (pObject &&
                    (pObject->GetModelIndex() == MI_GRASSHOUSE || pObject->GetModelIndex() == MI_GRASSPLANT) &&
                    pObject->m_nFlags.bIsVisible && !pObject->m_nFlags.bRenderDamaged)
                {
                    CVector RelCoors = pObject->GetPosition() - GetPosition();
                    float Forward = DotProduct(RelCoors, mat.GetForward());
                    if (Forward > 4.0f && Forward < 5.0f)
                    {
                        float Side = DotProduct(RelCoors, mat.GetRight());
                        if (ABS(Side) < 4.0f)
                        {
                            float Up = DotProduct(RelCoors, mat.GetUp());
                            if (ABS(Up) < 4.0f)
                            {
                                pObject->ObjectDamage(99999.0f, NULL, NULL, this, WEAPONTYPE_RUNOVERBYCAR);
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_HarvesterTimer)
    {
        Int32 MI = -1;

        CVector ObjectCoors = mat * CVector(-1.2f, -3.8f, 1.5f);
        CVector ObjectSpeed = mat.GetForward() * -0.1f;
        ObjectSpeed.x += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);
        ObjectSpeed.y += CGeneral::GetRandomNumberInRange(-0.05f, 0.05f);

        // the body part thrown out on each frame left (none on the others)
        switch (m_HarvesterTimer)
        {
        case 1:
            MI = MI_HARVESTERBODYPART1;
            break;
        case 2:
            MI = MI_HARVESTERBODYPART2;
            break;
        case 3:
            MI = MI_HARVESTERBODYPART3;
            break;
        case 4:
            MI = MI_HARVESTERBODYPART2;
            break;
        case 6:
            MI = MI_HARVESTERBODYPART4;
            break;
        case 7:
            MI = MI_HARVESTERBODYPART1;
            break;
        }

        if (!CLocalisation::ShootLimbs())
            MI = -1;

        if (MI >= 0)
        {
            CObject *pObj = new CObject(MI, true);
            pObj->SetMatrix(mat);
            pObj->SetPosition(ObjectCoors);
            pObj->SetMoveSpeed(ObjectSpeed);
            pObj->SetTurnSpeed(CGeneral::GetRandomNumberInRange(-0.04f, 0.04f),
                               CGeneral::GetRandomNumberInRange(-0.04f, 0.04f),
                               CGeneral::GetRandomNumberInRange(-0.04f, 0.04f));
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->UpdateRwMatrix();
            pObj->UpdateRwFrame();
            pObj->SetIsStatic(false);

            CObject::nNoTempObjects++;

            CWorld::Add(pObj);
        }
        m_HarvesterTimer--;

        if (CLocalisation::Blood())
        {
            if ((m_HarvesterTimer % 3) == 0)
            {
                FxPrtMult_c fxMults;
                fxMults.SetUp(0.15f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f);

                g_fx.m_fxSysSmoke2->AddParticle(&ObjectCoors, &ObjectSpeed, 0.0f, &fxMults, FX_NO_ZROT,
                                                FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}

void CAutomobile::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);

    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    SetTurnSpeed(0.0f, 0.0f, 0.0f);

    ResetSuspension();
    CWorld::Add(this);
}

// the bonnet's drag a time step (#4956): added once a frame at PC's 25 fps, a frame of 2.0 of time step
#define BONNET_DRAG_PER_TIME_STEP 0.5f

void CAutomobile::ProcessSwingingDoor(int32 index, eDoors DoorID)
{
    // this function's static: the original has it among the functions' statics (8d31cc, between VehicleDamage's and
    // UpdateWheelMatrix's), not in the file's own .data
    static float BONNET_DRAG_MULT = 0.05f;

    uint8 Status = Damage.GetDoorStatus(DoorID);

    if (m_aCarNodes[index] && (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE ||
                               (Status < DT_DOOR_BASHED_AND_SWINGING_FREE && GetDamageImpulseMagnitude() > 100.0f && DoorID >= BOOT &&
                                (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS))))
    {
        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        CVector posn(matrix.GetTranslate());

        if ((Status == DT_DOOR_INTACT || Status == DT_DOOR_BASHED) && CanDoorsBeDamaged())
        {
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].ProcessImpact(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset))
            {
                Status++;
                Damage.SetDoorStatus(DoorID, Status);
            }
        }

        if (Status == DT_DOOR_SWINGING_FREE || Status == DT_DOOR_BASHED_AND_SWINGING_FREE)
        {
            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
            CVector posn(matrix.GetTranslate());
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1640).
            // Android's {0.0f, 0.0f, 0.0f} gives the same three stores, but the last DotProduct then
            // loads m_vecMoveSpeed.x after the forward vector's x, where the original loads it first
            float orien[3];
            orien[0] = 0.0f;
            orien[1] = 0.0f;
            orien[2] = 0.0f;

            if (DoorID == BONNET && (Door[BONNET].m_nDirn & DOOR_DIRN_MASK) == DOOR_DIRN_POS_Y)
            {
                // libGTASA's 6816: the multiply at :74 ahead of the add at :80 (`BONNET_DRAG_MULT*(0.1f+...)`), and
                // DotProduct's v1 loads (Vector.h:33:77) are m_vecMoveSpeed's
                // the air's push once a frame, so it goes with the frame rate as CDoor::Process's swing did (#4850):
                // here it's added per time step (half of PC's a frame at its 25 fps) into m_fAngVel, which that fix
                // keeps in radians per 25 fps frame
                float fDrag = DotProduct(
                    m_vecMoveSpeed, BONNET_DRAG_MULT * (0.1f + CMaths::Sin(Door[BONNET].m_fAngle)) * GetMatrix().GetForward());
                Door[BONNET].m_fAngVel += fDrag * BONNET_DRAG_PER_TIME_STEP * CTimer::GetTimeStep();
            }

            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            if (Door[DoorID].Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset))
            {
                Status--;
                Damage.SetDoorStatus(DoorID, Status);

                m_VehicleAudioEntity.AddAudioEvent((tAudioEvent)(DoorID + AUDIO_EVENT_CAR_BONNET_CLOSE), 0.0f);
            }

            orien[Door[DoorID].RetAxes()] = Door[DoorID].RetDoorAngle();
            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();

            if (DoorID == BONNET && Door[BONNET].m_nDoorState == 1 &&
                DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) > 0.4f)
            {
                CPhysical *pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

                SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
                Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);

                if (pBonnet)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed + 0.1f * GetMatrix().GetRight() +
                                              0.5f * GetMatrix().GetUp());
                    else
                        pBonnet->SetMoveSpeed(0.4f * m_vecMoveSpeed - 0.1f * GetMatrix().GetRight() +
                                              0.5f * GetMatrix().GetUp());
                    pBonnet->ApplyTurnForce(10.0f * GetMatrix().GetUp(), GetMatrix().GetForward());
                }
            }
        }
    }
}

CPhysical *CAutomobile::RemoveBonnetInPedCollision()
{
    if (m_aCarNodes[CAR_BONNET] && (Damage.GetDoorStatus(BONNET) == DT_DOOR_SWINGING_FREE ||
                                    Damage.GetDoorStatus(BONNET) == DT_DOOR_BASHED_AND_SWINGING_FREE))
    {
        if (Door[BONNET].RetDoorAngle() > Door[BONNET].RetAngleWhenOpen() * 0.4f)
        {
            CPhysical *pBonnet = SpawnFlyingComponent(CAR_BONNET, CG_DOOR);

            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER, pBonnet);

            SetComponentVisibility(m_aCarNodes[CAR_BONNET], VEHICLE_ATOMIC_NONE);
            Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);
            return pBonnet;
        }
    }

    return NULL;
}

void CAutomobile::ResetSuspension()
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        m_aWheelRatios[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
    }
}

/* PC's (written from the asm): no splash colour, nWheelNumber and fRhsWheel set before the wheel's flag, fAckermanSteer
   tested before the option flag, the solid axles' tilt with a -1.0f of its own (PLAYERCAR_WHEELTILT_MULT is for the
   other axles) in a local, as Android's fTiltAngle (with the ATan2 in the call, the six ASin arms share their push),
   and the frame test as (m_FrameCounter - 1) & 1 (which gives the original's dec, where (m_FrameCounter & 1) == 0, !
   and % 2 don't) */
void CAutomobile::UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags)
{
    if (m_aCarNodes[nWheelIndex] == NULL)
        return;

    bool bFrontWheel = false;
    bool bRearWheel = false;
    bool bSteeringWheel = false;
    int32 nWheelNumber;
    float fRhsWheel;
    float fAckermanSteer = 0.0f;
    CMatrix matrix;
    CVector posn, pos;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    // RV: libGTASA declares unused CRGBA rgbaSplashWaterColor (DWARF line 6917); declared, it calls PC's out-of-line
    // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it

    switch (nWheelIndex)
    {
    case CAR_WHEEL_LF:
        nWheelNumber = FRONT_LEFT_WHEEL;
        fRhsWheel = -1.0f;
        bFrontWheel = true;
        if (!(hFlagsLocal & HF_STEER_REARWHEELS))
            fAckermanSteer = m_fSteerAngle;
        break;
    case CAR_WHEEL_RF:
        nWheelNumber = FRONT_RIGHT_WHEEL;
        fRhsWheel = 1.0f;
        bFrontWheel = true;
        if (!(hFlagsLocal & HF_STEER_REARWHEELS))
            fAckermanSteer = m_fSteerAngle;
        break;
    case CAR_WHEEL_LM:
    case CAR_WHEEL_LR:
        nWheelNumber = REAR_LEFT_WHEEL;
        fRhsWheel = -1.0f;
        bRearWheel = true;
        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fAckermanSteer = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fAckermanSteer = m_f2ndSteerAngle;
        break;
    case CAR_WHEEL_RM:
    case CAR_WHEEL_RR:
        nWheelNumber = REAR_RIGHT_WHEEL;
        fRhsWheel = 1.0f;
        bRearWheel = true;
        if (hFlagsLocal & HF_STEER_REARWHEELS)
            fAckermanSteer = -m_fSteerAngle;
        else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER)
            fAckermanSteer = m_f2ndSteerAngle;
        break;
    default:
        return;
    }

    if (fAckermanSteer != 0.0f && !(nOptionFlags & WHEELMATRIX_NO_STEER))
    {
        if (fRhsWheel < 0.0f)
        {
            if (bRearWheel)
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }

            fAckermanSteer += PI;
        }
        else
        {
            if (bRearWheel)
            {
                if (fAckermanSteer < 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
            else
            {
                if (fAckermanSteer > 0.0f)
                    fAckermanSteer *= PLAYERCAR_WHEELSTEER_MULT;
            }
        }
    }
    else
    {
        if (fRhsWheel < 0.0f)
            fAckermanSteer = PI;
        else
            fAckermanSteer = 0.0f;
    }

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[nWheelIndex]), false);
    posn = matrix.GetTranslate();
    posn.z = m_aWheelSuspensionHeights[nWheelNumber];

    float fScale = m_wheelScale;
    float fWidth = 1.0f;
    if (pModelInfo->GetWheelModelId() == -1)
    {
        if (bRearWheel)
            fScale *= pModelInfo->m_wheelScaleRear / pModelInfo->m_wheelScale;

        fWidth = pModelInfo->m_wheelScale / (m_wheelScale * 0.7f);
    }
    else
    {
        if (bRearWheel)
            fScale = pModelInfo->m_wheelScaleRear;
        else
            fScale = pModelInfo->m_wheelScale;
    }

    if (GetModelIndex() == MODEL_COMBINE && (nWheelIndex == CAR_WHEEL_LM || nWheelIndex == CAR_WHEEL_RM))
    {
        static float COMBINE_MIDDLE_WHEEL_SIZE = 1.7f;
        static float COMBINE_MIDDLE_WHEEL_POS = 0.45f;

        fScale = COMBINE_MIDDLE_WHEEL_SIZE / pModelInfo->m_wheelScale;
        posn.z += (COMBINE_MIDDLE_WHEEL_SIZE - pModelInfo->m_wheelScaleRear) * COMBINE_MIDDLE_WHEEL_POS;
        if (fRhsWheel < 0.0f)
            fAckermanSteer -= PI;
        fAckermanSteer *= 0.5f;
        if (fRhsWheel < 0.0f)
            fAckermanSteer += PI;
    }
    else if (GetModelIndex() == MODEL_STUNT && nWheelIndex == CAR_WHEEL_LF)
        fAckermanSteer = 0.0f;

    if (GetVehicleType() == VEHICLE_TYPE_MONSTERTRUCK || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fWidth = 1.0f;
    else if (bRearWheel &&
             (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (bFrontWheel &&
             (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (GetModelIndex() == MODEL_KART)
        fWidth *= KART_WHEEL_WIDTH_MULT;

    matrix.SetScale(fScale * fWidth, fScale, fScale);

    if (GetVehicleType() == VEHICLE_TYPE_HELI)
        matrix.Rotate(0.0f, 0.0f, fAckermanSteer);
    else if (Damage.GetWheelStatus(nWheelNumber) == DT_WHEEL_BURST)
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f,
                      fAckermanSteer + 0.3f * CMaths::Sin(fRhsWheel * m_aWheelPitchAngles[nWheelNumber]));
    else
        matrix.Rotate(fRhsWheel * m_aWheelPitchAngles[nWheelNumber], 0.0f, fAckermanSteer);

    if (m_nAutomobileFlags.bIsMonsterTruck ||
        ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) || ((pHandling->mFlags & MF_AXLE_F_SOLID) && bFrontWheel) ||
         ((pHandling->mFlags & MF_AXLE_R_SOLID) && bRearWheel)))
    {
        int32 nOppositeWheel;
        // the rows can't tell this from `nOppositeWheel = nWheelNumber;` then `-= 2` / `+= 2` arms (same code, sel2)
        if (nWheelNumber > 1) nOppositeWheel = nWheelNumber - 2;
        else nOppositeWheel = nWheelNumber + 2;

        // PC's: the tilt worked out here, with a -1.0f of its own (PLAYERCAR_WHEELTILT_MULT is for the other axles)
        float fTiltAngle = CMaths::ATan2(
            (m_aWheelSuspensionHeights[nWheelNumber] - m_aWheelSuspensionHeights[nOppositeWheel]) * fRhsWheel * -1.0f,
            2.0f * CMaths::Abs(posn.y));
        matrix.RotateY(fTiltAngle);
    }
    else if ((CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX) &&
             m_aRatioHistory[nWheelNumber] < BILLS_EXTENSION_LIMIT && !m_nVehicleFlags.bIsDrowning)
    {
        if (!(nOptionFlags & WHEELMATRIX_NO_HOVER_TILT))
            matrix.RotateY(fRhsWheel * -HALFPI);

        if (!(nOptionFlags & WHEELMATRIX_NO_HOVER_SPRAY))
        {
            FxPrtMult_c fxMultsWater(1.0f, 1.0f, 1.0f, 0.2f, 0.5f, 0.0f, 0.05f);

            CVector pos = m_aWheelColPoints[nWheelNumber].GetPosition();
            CVector vel = 0.5f * m_vecMoveSpeed + fRhsWheel * GetMatrix().GetRight();

            if (g_surfaceInfos.IsWater(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                if ((CTimer::m_FrameCounter - 1) & 1)
                {
                    vel.z += 2.0f;
                    g_fx.m_fxSysWaterSplash->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, FX_NO_ZROT,
                                                         FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                }
                else
                {
                    g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMultsWater, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                       FX_LIGHT_MULT_LIMIT, false);
                }
            }
            else if (g_surfaceInfos.IsSand(m_aWheelColPoints[nWheelNumber].GetSurfaceTypeB()))
            {
                FxPrtMult_c fxMultsSand(0.81f, 0.67f, 0.57f, 0.35f, 0.5f, 0.0f, 0.05f);

                g_fx.m_fxSysSand->AddParticle(&pos, &vel, 0.0f, &fxMultsSand, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                              FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
    else if (!(nOptionFlags & WHEELMATRIX_NO_TILT) && !(bFrontWheel && (pHandling->mFlags & MF_AXLE_F_NOTILT)) &&
             !(bRearWheel && (pHandling->mFlags & MF_AXLE_R_NOTILT)))
    {
        float fNewOffset = m_fHeightAboveRoad + posn.z - 0.5f * pModelInfo->GetWheelScale(bFrontWheel);

        if ((bFrontWheel && (pHandling->mFlags & MF_AXLE_F_REVERSETILT)) ||
            (bRearWheel && (pHandling->mFlags & MF_AXLE_R_REVERSETILT)))
            matrix.RotateY(-CMaths::ASin(MIN(1.0f, MAX(-1.0f, fNewOffset * PLAYERCAR_WHEELTILT_MULT * fRhsWheel))));
        else
            matrix.RotateY(CMaths::ASin(MIN(1.0f, MAX(-1.0f, fNewOffset * PLAYERCAR_WHEELTILT_MULT * fRhsWheel))));
    }

    matrix.Translate(posn);
    matrix.UpdateRW();
}

/* PC's, where Android's text differs (read off this binary's bytes): no MobileSettings test on the taxi light, no dummy
   case (an arm64 workaround), the siren cases in PC's order (599, 596 to 598, 427, 416, 407) with only the non-zero
   colours set (case 407 sets all six, as Android's: the original's `xor cl, cl` for Blue2), the colours zeroed inside
   the siren block, the siren state masked as it's assigned and the `> 412` fade an else of the `< 100` one; the wheel
   particles' status test is PHYSICS, PLAYER, PLAYBACKFROMBUFFER, SIMPLE one by one, their flags added, flag 4 set when
   bDoFrontSkidSmoke is false; the model tests are -2, 539, 441 and 441, -2, 432; a bouncing panel is tested `> -1`; the
   component switch is an if/else chain in its case order (the original compares `ax` with each, where a switch of
   those cases is a jump table); the buggy's table is PC's {CAR_MISC_B, CAR_NULL, CAR_MISC_C} (8d31f0) with CAR_MISC_D's
   transmission; the hydraulics test takes the two flags one by one and only cars. GAME_VELOCITY_CONST is a global
   (c1bff0). Backed by libGTASA: the colours declared at the top (the DWARF's line 7179); the gas-pedal arms multiply the
   time step (its inlined GetTimeStep on the line after each test, 7794 and 7951); the tow truck's fRotAngle is set from
   the first ASin (its location list is s16 to the vsub, then the vsub's d0) by a compound assignment at column 15 of
   line 7855, `fRotAngle += CMaths::ASin(fTempDist / TOWTRUCK_WIRE_LENGTH)` ('/' at 41, the constant at 43), so it was
   negated before (PC's `fmul -1` stored back, the only row-less line ahead being 7848), with fTempDist the dot product
   (its d0 ranges end at each vdiv and vneg) and line 7859's `-fTempDist / TOWTRUCK_WIRE_LENGTH` ('-' at 30, '/' at 41)
   assigned to fRotAngle (fTempDist there gives 117 instructions off); the forklift's node test is the else-if's `&&`
   (7880: the test at column 10, m_aCarNodes at 51, and its body at the chain's depth; PC's false branch is the next
   model compare); the combine's `-CMaths::ATan2(fAveWheelZ - wheelPosn.z, posn.y - wheelPosn.y)` (7908: fAveWheelZ at
   32 after a 15-character `-CMaths::ATan2(`) and `fAngX + PI` (7911: the add at 66); PACKER_COL_ANGLEMULT and
   FORKLIFT_MOVE_MULT by name, first (7779, 7840, 7885: the product at their name's end, PC's reads of 87100c and
   871014). CEMENT_TILT_ANGLE and CEMENT_ROT_SPEED_MULT are read-only (871050, 871054). */
void CAutomobile::PreRender()
{
    CVector SirenCoors, SirenCoorsL, SirenCoorsR;
    UInt8 SirenNum, SirenState;
    UInt8 Red1, Green1, Blue1, Red2, Green2, Blue2;

    CVehicle::PreRender();

    if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT))
    {
        DoHoverSuspensionRatios();
    }

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed && GetVehicleType() != VEHICLE_TYPE_MONSTERTRUCK)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            float fHeight = pColData->m_pLineArray[i].m_vecStart.z;
            if (ratio > 0.0f)
                fHeight -= m_fSuspensionLength[i] * ratio;

            // a literal 1.0f: the original reads the shared 1.0f (858624), not BILLS_EXTENSION_LIMIT's copy (870fd0)
            if (m_aWheelRatios[i] < 1.0f && fHeight > m_aWheelSuspensionHeights[i])
            {
                m_aWheelSuspensionHeights[i] = fHeight;
            }
            else
            {
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;
            }
        }
    }

    {
        float fAutomobileSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) / GAME_VELOCITY_CONST;
        float fTempSpeed = m_vecMoveSpeed.Magnitude();

        // the original compares the model index with -2 (no model has that index; why is unknown)
        if (GetModelIndex() != -2 && GetModelIndex() != MODEL_VORTEX && GetModelIndex() != MODEL_RCBANDIT)
        {
            if (GetStatus() == STATUS_SIMPLE)
            {
                const float WHEEL_SCALE = 1.5f;
                CMatrix matrix;
                CVector posn, pos;

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[REAR_RIGHT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[REAR_RIGHT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[REAR_LEFT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[REAR_LEFT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[REAR_LEFT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[FRONT_RIGHT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[FRONT_RIGHT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);

                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
                posn = matrix.GetTranslate();
                posn.z = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] * WHEEL_SCALE;
                pos = GetMatrix() * posn;
                m_aWheelColPoints[FRONT_LEFT_WHEEL].SetPosition(pos);
                m_aWheelColPoints[FRONT_LEFT_WHEEL].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);
            }

            bool32 bProduceWheelDrops;  // unused: declared here in the DWARF (line 7326), with no location

            if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER ||
                GetStatus() == STATUS_PLAYER_PLAYBACKFROMBUFFER || GetStatus() == STATUS_SIMPLE)
            {
                // true while a rear wheel skids; otherwise the front wheels get flag 4 (no skid smoke or marks while
                // they skid). The original's location list has `=0` before `=1`, and its line table has a row at the
                // `||` of the test below, which r15c gives for `== false` and Android's `&& bDoFrontSkidSmoke` but not
                // for `&& !bDoFrontSkidSmoke` (solo60: same bytes here, line-diff similarity 0.987 -> 0.998)
                bool8 bDoFrontSkidSmoke = false;
                if (m_aWheelState[REAR_LEFT_WHEEL] == WS_SKIDDING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SKIDDING)
                    bDoFrontSkidSmoke = true;

                // initialised although both branches below set it: its location list starts with `=1f`
                float fOutsideVector = 1.0f;
                uint32 nWheelParticleFlags;

                // AddSingleWheelParticles' flags (Vehicle.h's WHEEL_PARTICLES_*)
                for (int32 i = 0; i < MAX_WHEELS; i++)
                {
                    nWheelParticleFlags = 0;
                    if ((i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) && bDoFrontSkidSmoke == false)
                        nWheelParticleFlags |= WHEEL_PARTICLES_NO_SKID;

                    if (bWheelBloody[i])
                        nWheelParticleFlags += WHEEL_PARTICLES_BLOODY;

                    if (bMoreSkidMarks[i])
                        nWheelParticleFlags += WHEEL_PARTICLES_MORE_SKIDMARKS;

                    if (i == FRONT_LEFT_WHEEL || i == REAR_LEFT_WHEEL)
                        fOutsideVector = -1.0f;
                    else
                        fOutsideVector = 1.0f;

                    AddSingleWheelParticles((tWheelState)m_aWheelState[i], Damage.GetWheelStatus(i), m_aRatioHistory[i], fTempSpeed,
                                            &m_aWheelColPoints[i], &m_aWheelColPoints[i].GetPosition(), fOutsideVector,
                                            i, aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
                }
            }
        }

        if (m_aCarNodes[CAR_WHEEL_RM])
        {
            uint32 nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_LEFT_WHEEL])
                nWheelParticleFlags += WHEEL_PARTICLES_BLOODY;
            if (bMoreSkidMarks[REAR_LEFT_WHEEL])
                nWheelParticleFlags += WHEEL_PARTICLES_MORE_SKIDMARKS;

            CVector vecColPosition = m_aWheelColPoints[REAR_LEFT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_LEFT_WHEEL], Damage.GetWheelStatus(REAR_LEFT_WHEEL),
                                    m_aRatioHistory[REAR_LEFT_WHEEL], fTempSpeed, &m_aWheelColPoints[REAR_LEFT_WHEEL],
                                    &vecColPosition, 1.0f, MIDDLE_LEFT_WHEEL_PARTICLES_INDEX,
                                    aWheelSkidmarkType[REAR_LEFT_WHEEL],
                                    &bWheelBloody[REAR_LEFT_WHEEL], nWheelParticleFlags);

            nWheelParticleFlags = 0;
            if (bWheelBloody[REAR_RIGHT_WHEEL])
                nWheelParticleFlags += WHEEL_PARTICLES_BLOODY;
            if (bMoreSkidMarks[REAR_RIGHT_WHEEL])
                nWheelParticleFlags += WHEEL_PARTICLES_MORE_SKIDMARKS;

            vecColPosition = m_aWheelColPoints[REAR_RIGHT_WHEEL].GetPosition() + GetMatrix().GetForward() * 2.0f;
            AddSingleWheelParticles((tWheelState)m_aWheelState[REAR_RIGHT_WHEEL], Damage.GetWheelStatus(REAR_RIGHT_WHEEL),
                                    m_aRatioHistory[REAR_RIGHT_WHEEL], fTempSpeed, &m_aWheelColPoints[REAR_RIGHT_WHEEL],
                                    &vecColPosition, 1.0f, MIDDLE_RIGHT_WHEEL_PARTICLES_INDEX,
                                    aWheelSkidmarkType[REAR_RIGHT_WHEEL],
                                    &bWheelBloody[REAR_RIGHT_WHEEL], nWheelParticleFlags);
        }

        if (!CCullZones::CamNoRain() && !CCullZones::PlayerNoRain())
        {
            if (CMaths::Abs(fAutomobileSpeed) < 20.0f && CWeather::Rain > 0.02f && CGame::currArea == AREA_MAIN_MAP)
                AddWaterSplashParticles();
        }

        const float SPEED_LIMIT_NO_EXHAUSTS = 130.0f;
        // the line table's columns put the handling flag right after bEngineOn (its && splits bEngineOn from the
        // bIsDrowning | bDisableParticles test the compiler merges)
        if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & MF_NO_EXHAUST) &&
            fAutomobileSpeed < SPEED_LIMIT_NO_EXHAUSTS && !m_nVehicleFlags.bIsDrowning &&
            !m_nVehicleFlags.bDisableParticles)
        {
            AddExhaustParticles();
        }
    }

    AddDamagedVehicleParticles();

    switch (GetModelIndex())
    {
    case MODEL_FIRETRUK:
    case MODEL_AMBULAN:
    case MODEL_ENFORCER:
    case MODEL_COPCARLA:
    case MODEL_COPCARSF:
    case MODEL_COPCARVG:
    case MODEL_COPCARRU:
        if (m_nVehicleFlags.bSirenOrAlarm)
        {
            // one chained assignment: it stores right to left, so Blue2 is zeroed first and Green2's zero is copied
            // from Blue2's register, as in the original (the six statements in declaration order copy it from Red2's)
            Red1 = Green1 = Blue1 = Red2 = Green2 = Blue2 = 0;
            // SirenCoorsL is the one at +x: the order of the products below fixes which is which
            switch (GetModelIndex())
            {
            case MODEL_COPCARRU:
                SirenCoorsL = CVector(0.7f, -0.1f, 1.2f);
                SirenCoorsR = CVector(-0.7f, -0.1f, 1.2f);
                Red1 = 255;
                Blue2 = 255;
                break;
            case MODEL_COPCARLA:
            case MODEL_COPCARSF:
            case MODEL_COPCARVG:
                SirenCoorsL = CVector(0.7f, -0.4f, 1.0f);
                SirenCoorsR = CVector(-0.7f, -0.4f, 1.0f);
                Red1 = 255;
                Blue2 = 255;
                break;
            case MODEL_ENFORCER:
                SirenCoorsL = CVector(0.55f, 1.1f, 1.4f);
                SirenCoorsR = CVector(-0.55f, 1.1f, 1.4f);
                Red1 = 255;
                Blue2 = 255;
                break;
            case MODEL_AMBULAN:
                SirenCoorsL = CVector(0.6f, 0.9f, 1.2f);
                SirenCoorsR = CVector(-0.6f, 0.9f, 1.2f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 255;
                Green2 = 255;
                Blue2 = 255;
                break;
            case MODEL_FIRETRUK:
                SirenCoorsL = CVector(0.9f, 3.2f, 1.3f);
                SirenCoorsR = CVector(-0.9f, 3.2f, 1.3f);
                Red1 = 255;
                Green1 = 0;
                Blue1 = 0;
                Red2 = 255;
                Green2 = 255;
                Blue2 = 0;
                break;
            }

            {
                UInt32 TimeVal;
                UInt8 Red, Green, Blue;

                // the point light: the first colour for 512 ms, then the second, each fading in over its first 100 ms
                // and out over its last 100
                TimeVal = CTimer::GetTimeInMilliseconds() & 1023;
                if (TimeVal < 512)
                {
                    Red = Red1 / 6;
                    Green = Green1 / 6;
                    Blue = Blue1 / 6;
                }
                else
                {
                    Red = Red2 / 6;
                    Green = Green2 / 6;
                    Blue = Blue2 / 6;
                }

                // compound assignments (arm64 converts TimeVal after loading the constant: the right-hand side is
                // evaluated first), as the columns show (`*=` at 10, `TimeVal` at 13, `/` at 21 on line 7489); the
                // second test's compare is at the first's column (9), two lines after the closing brace: an `else`
                // on a line of its own with the `if` under it (Android's separate `if` changes cl's code)
                TimeVal = TimeVal & 511;
                if (TimeVal < 100)
                {
                    Red *= TimeVal / 100.0f;
                    Green *= TimeVal / 100.0f;
                    Blue *= TimeVal / 100.0f;
                }
                // the `else` is for cl's bytes (Android's separate `if` is 4828 bytes off) and gives libGTASA's code
                // too; its line of its own is only layout, which isn't tagged (maintainer, #3296, #3437)
                else
                if (TimeVal > 412)
                {
                    Red *= (512 - TimeVal) / 100.0f;
                    Green *= (512 - TimeVal) / 100.0f;
                    Blue *= (512 - TimeVal) / 100.0f;
                }

                // Temp is the position (GetPosition is inlined on its line); the offset is added in the call (line
                // 7510's inlined operator* and operator+)
                CVector Temp = GetPosition();
                float Angle;
                float Sinus;
                float Cosinus;

                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, Temp + 2.0f * GetMatrix().GetUp(),
                                       CVector(0.0f, 0.0f, 0.0f), 10.0f, Red / 200.0f, Green / 200.0f, Blue / 200.0f,
                                       CPointLights::FOGEFF_OFF, true, NULL);

                Red1 = Red1 * CTimeCycle::GetSpriteBrightness();
                Green1 = Green1 * CTimeCycle::GetSpriteBrightness();
                Blue1 = Blue1 * CTimeCycle::GetSpriteBrightness();
                Red2 = Red2 * CTimeCycle::GetSpriteBrightness();
                Green2 = Green2 * CTimeCycle::GetSpriteBrightness();
                Blue2 = Blue2 * CTimeCycle::GetSpriteBrightness();

                // each corona shows the first colour, nothing, the second colour and nothing for 256 ms each, the next
                // one 64 ms later
                for (SirenNum = 0; SirenNum < AUTOMOBILE_NUM_SIREN_CORONAS; SirenNum++)
                {
                    SirenState = ((CTimer::GetTimeInMilliseconds() + SirenNum * 64) >> 8) & 3;

                    SirenCoors = (SirenCoorsL * SirenNum + SirenCoorsR * (3.0f - SirenNum)) * (1.0f / 3.0f);
                    switch (SirenState)
                    {
                    case 0:
                        CCoronas::RegisterCorona((u_native)this + VEHICLE_SIREN_CORONA_ID_OFFSET + SirenNum, this,
                                                 Red1, Green1, Blue1, 255, SirenCoors, 0.4f,
                                                 TheCamera.LODDistMultiplier * 150.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                                 CORONA_DEFAULT_FADE_SPEED, false, true);
                        break;
                    case 2:
                        CCoronas::RegisterCorona((u_native)this + VEHICLE_SIREN_CORONA_ID_OFFSET + SirenNum, this,
                                                 Red2, Green2, Blue2, 255, SirenCoors, 0.4f,
                                                 TheCamera.LODDistMultiplier * 150.0f,
                                                 CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                                 CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF,
                                                 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                                 CORONA_DEFAULT_FADE_SPEED, false, true);
                        break;
                    }
                }
            }
        }
        break;
    case MODEL_TAXI:
        if (m_nAutomobileFlags.bTaxiLight)
        {
            CVector offset(0.0f, -0.4f, 0.95f);
            CVector posWld = GetMatrix() * offset;
            CCoronas::RegisterCorona((u_native)this + AUTOMOBILE_TAXI_LIGHT_CORONA_ID_OFFSET, this,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                     TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                     CORONA_DEFAULT_FADE_SPEED, false, true);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f,
                                   0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
        }
        break;
    case MODEL_CABBIE:
        if (m_nAutomobileFlags.bTaxiLight)
        {
            CVector offset(0.0f, 0.0f, 0.85f);
            CVector posWld = GetMatrix() * offset;
            CCoronas::RegisterCorona((u_native)this + AUTOMOBILE_TAXI_LIGHT_CORONA_ID_OFFSET, this,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f,
                                     CTimeCycle::GetSpriteBrightness() * 100.0f, 0, 255, offset, 0.8f,
                                     TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_HEADLIGHT,
                                     CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                     CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                     CORONA_DEFAULT_FADE_SPEED, false, true);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, posWld, CVector(0.0f, 0.0f, 0.0f), 10.0f, 0.1f,
                                   0.1f, 0.05f, CPointLights::FOGEFF_OFF, true, NULL);
        }
        break;
    case MODEL_FBIRANCH:
        if (m_nVehicleFlags.bSirenOrAlarm)
        {
            CVector offset(0.0f, 1.2f, 0.5f);
            // flashing, 256 ms on and 256 off, seen from behind
            if ((CTimer::GetTimeInMilliseconds() & 256) &&
                DotProduct(GetMatrix().GetForward(), TheCamera.GetForward()) < 0.0f)
            {
                CCoronas::RegisterCorona((u_native)this + VEHICLE_SIREN_CORONA_ID_OFFSET, this, 0, 0, 255, 255, offset,
                                         0.4f,
                                         TheCamera.LODDistMultiplier * 150.0f, CCoronas::CORONATYPE_SHINYSTAR,
                                         CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF,
                                         CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, true);
            }
        }
        break;
    }

    // the original compares the model index with -2 (no model has that index; why is unknown)
    // Fix from SilentPatch (MIT, by Silent, contributed by rx): the Rhino has lights. PC leaves it out here and in
    // Render (a III and Vice City leftover, as SilentPatch has it), though SA's Rhino model has its headlights and
    // taillights positions: it got no lights, coronas or beams
    if (GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != -2 && !m_nVehicleFlags.bIsRCVehicle &&
        GetVehicleAppearance() != APR_HELI)
    {
        if (GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_QUAD)
            DoVehicleLights(GetMatrix(), 0);
        else
            DoVehicleLights(GetMatrix(), 3);  // VEHICLE_LIGHTS_TWIN and a 2 nothing reads
    }

    if (this != FindPlayerVehicle() || !TheCamera.GetLookingForwardFirstPerson())
    {
        if (m_nVehicleFlags.bIsRCVehicle && GetVehicleType() != VEHICLE_TYPE_CAR)
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_RCBARON);
        else
            CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    }

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    if (GetModelIndex() == MODEL_RHINO)
        SetComponentRotation(m_aCarNodes[CAR_BONNET], ROT_AXIS_Z, GunOrientation, true);

    bool bIgnoreRearWheels = false;
    if (pHandling->mFlags & MF_IS_HELI)
        bIgnoreRearWheels = true;

    CVector vecFrontForward =
        Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (hFlagsLocal & HF_STEER_REARWHEELS)
    {
        vecFrontForward = GetMatrix().GetForward();
        vecRearForward =
            Multiply3x3(GetMatrix(), CVector(CMaths::Sin(m_fSteerAngle), CMaths::Cos(m_fSteerAngle), 0.0f));
    }
    else if (hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER && m_f2ndSteerAngle != 0.0f)
    {
        vecRearForward =
            Multiply3x3(GetMatrix(), CVector(-CMaths::Sin(m_f2ndSteerAngle), CMaths::Cos(m_f2ndSteerAngle), 0.0f));
    }

    for (uint16 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aWheelCounts[i] > 0.0f && (!bIgnoreRearWheels || i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL))
        {
            // through aWheelOffsets, as the line table shows: the difference on its own line (7714), the call on the
            // next with the argument at column 31
            aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL)
                m_aWheelAngularVelocity[i] = ProcessWheelRotation((tWheelState)m_aWheelState[i], vecFrontForward, aWheelSpeeds[i],
                    pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);
            else
                m_aWheelAngularVelocity[i] = ProcessWheelRotation((tWheelState)m_aWheelState[i], vecRearForward, aWheelSpeeds[i],
                    pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);

            m_aWheelPitchAngles[i] += m_aWheelAngularVelocity[i] * CTimer::GetTimeStep();
        }
    }

    int nFlags = 0;
    if (GetModelIndex() == MODEL_RHINO)
        nFlags = WHEELMATRIX_NO_TILT | WHEELMATRIX_NO_STEER | WHEELMATRIX_NO_HOVER_TILT;

    UpdateWheelMatrix(CAR_WHEEL_RF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LF, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_RR, nFlags);

    UpdateWheelMatrix(CAR_WHEEL_LR, nFlags);

    if (m_aCarNodes[CAR_WHEEL_RM])
        UpdateWheelMatrix(CAR_WHEEL_RM, nFlags);

    if (m_aCarNodes[CAR_WHEEL_LM])
        UpdateWheelMatrix(CAR_WHEEL_LM, nFlags);

    if (GetModelIndex() != MODEL_RHINO)
    {
        ProcessSwingingDoor(CAR_DOOR_LF, FRONT_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RF, FRONT_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_LR, REAR_LEFT_DOOR);
        ProcessSwingingDoor(CAR_DOOR_RR, REAR_RIGHT_DOOR);
        ProcessSwingingDoor(CAR_BONNET, BONNET);
        ProcessSwingingDoor(CAR_BOOT, BOOT);

        for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
        {
            if (BouncingPanels[i].GetCompIndex() > -1)
            {
                BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed,
                                               m_vecOldTurnSpeed, -1.0f, -1.0f);
            }
        }

        // the frame that swings (model 544 swings its CAR_MISC_B); a one-armed if, as the original's
        // DW_AT_const_value 21 shows (the speculated store's debug value is the one kept)
        uint32 nChassisComponent = CAR_CHASSIS;
        if (GetModelIndex() == MODEL_FIRELA)
            nChassisComponent = CAR_MISC_B;

        // state 1 is set by the constructor (HF_SWINGING_CHASSIS cars, model 544) and a script command, not by Process
        // (DOOR_FLAG_KEEP_STATE)
        if (ChassisDoor.m_nDoorState == 1 && m_aCarNodes[nChassisComponent])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[nChassisComponent]), false);
            posn = matrix.GetTranslate();

            float orien[3] = {0.0f, 0.0f, 0.0f};
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            ChassisDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
            orien[ChassisDoor.RetAxes()] = ChassisDoor.RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);

            if (GetModelIndex() == MODEL_FIRELA)
                matrix.RotateX(PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics);

            matrix.Translate(posn);
            matrix.UpdateRW();
        }
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    if (GetModelIndex() == MODEL_BFINJECT)
    {
        float fRotSpeed = 0.0f;
        // Fix from SilentPatch (MIT, by Silent): the engine's parts turn only with the engine on. PC turned them at
        // the idle speed with the engine off too
        const float fEngineTimeStep = m_nVehicleFlags.bEngineOn ? CTimer::GetTimeStep() : 0.0f;
        if (CMaths::Abs(GetGasPedal()) > 0.0f)
            fRotSpeed = fEngineTimeStep * 0.5f;
        else
            fRotSpeed = fEngineTimeStep * 0.3f;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fRotSpeed, false);
        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, fRotSpeed * 1.5f, false);

        // PC's: the table (8d31f0) is {CAR_MISC_B, CAR_NULL, CAR_MISC_C}, walked for all three wheels' lines with the
        // empty entry skipped, and the transmission is CAR_MISC_D's (the original reads m_aCarNodes[23] directly), where
        // Android has {CAR_MISC_B, CAR_MISC_C, CAR_MISC_D}, two turns and the lines at i * 2
        static uint32 aBuggySuspensionComponents[3] = {CAR_MISC_B, CAR_NULL, CAR_MISC_C};
        CColModel &colModel = GetColModel();
        for (int i = 0; i < 3; i++)
        {
            if (aBuggySuspensionComponents[i] != CAR_NULL && m_aCarNodes[aBuggySuspensionComponents[i]])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[aBuggySuspensionComponents[i]]), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i].m_vecStart.y - posn.y;
                float fSuspensionHeight =
                    m_aWheelSuspensionHeights[i] -
                    (pColData->m_pLineArray[i].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetForward().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_D], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }
    else if (GetModelIndex() == MODEL_DOZER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, DOZER_COL_ANGLEMULT * m_nSuspensionHydraulics, true);
    }
    else if (GetModelIndex() == MODEL_CEMENT)
    {
        if (GetStatus() != STATUS_WRECKED)
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, CEMENT_TILT_ANGLE, true);

            // the columns: `+` at 24 before the hydraulics at 32, the product with the multiplier at 94
            PropRotate += (0.5f + m_nSuspensionHydraulics / (float)DEFAULT_COLLISION_EXTENDLIMIT) *
                          CEMENT_ROT_SPEED_MULT * CTimer::GetTimeStep();
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, PropRotate, true);
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, CEMENT_TILT_ANGLE, false);
        }
    }
    else if (GetModelIndex() == MODEL_PACKER)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PACKER_COL_ANGLEMULT * m_nSuspensionHydraulics, true);
    }
    else if (GetModelIndex() == MODEL_TOWTRUCK)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
        if (m_pVehicleBeingTowed)
        {
            fRotAngle *= -1.0f;

            CVector vecDelta, vecTemp;
            if (m_pVehicleBeingTowed->GetTowHitchPos(vecDelta, true, this) &&
                GetTowBarPos(vecTemp, true, m_pVehicleBeingTowed))
            {
                vecDelta -= vecTemp;

                float fTempDist = DotProduct(vecDelta, GetMatrix().GetForward());
                fRotAngle += CMaths::ASin(fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotAngle, true);

                fTempDist = DotProduct(vecDelta, GetMatrix().GetRight());
                fRotAngle = CMaths::ASin(-fTempDist / TOWTRUCK_WIRE_LENGTH);
                SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Y, fRotAngle, false);
            }
        }
        else
        {
            SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, -fRotAngle, true);
            if (BouncingPanels[0].GetCompIndex() == CAR_MISC_B)
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_B]), false);
                matrix.GetUp().y += BouncingPanels[0].m_vecBounceAngle.x;
                matrix.GetUp().x += BouncingPanels[0].m_vecBounceAngle.y;
                matrix.UpdateRW();
            }
        }
    }
    else if (GetModelIndex() == MODEL_TRACTOR)
    {
        float fRotAngle = TOWTRUCK_ROT_ANGLE * m_nSuspensionHydraulics / TOWTRUCK_HOIST_DOWN_LIMIT;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fRotAngle, true);
    }
    else if (GetModelIndex() == MODEL_FORKLIFT && m_aCarNodes[CAR_MISC_A])
    {
        // GetModelIndex() (its inlined copy indexes the table with the switch's register)
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
        RwFrame *pTempFrame = CClumpModelInfo::GetFrameFromId((RpClump *)pModelInfo->GetRwObject(), CAR_MISC_A);
        CVector vecMovedPos(RwFrameGetMatrix(pTempFrame)->pos);
        vecMovedPos.z += FORKLIFT_MOVE_MULT * m_nSuspensionHydraulics;

        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]), false);
        matrix.SetTranslateOnly(vecMovedPos);
        matrix.UpdateRW();
    }
    else if (GetModelIndex() == MODEL_COMBINE)
    {
        float fRotCarbAngle = 0.0f;
        if (PropRotate > TWOPI)
            PropRotate -= TWOPI;

        // one line in the original: every compare of the clamp has one column (a macro), the store's column is
        // that of the second '=', and fRotCarbAngle's location is the new PropRotate up to the call
        fRotCarbAngle = PropRotate =
            PropRotate -
            CLAMP(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()), 0.0f, 0.1f) * CTimer::GetTimeStep();
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, fRotCarbAngle, true);

        CVector wheelPosn;
        pModelInfo->GetWheelPosn(0, wheelPosn, false);
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]), false);
        posn = matrix.GetTranslate();

        float fAveWheelZ =
            (m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] + m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL]) * 0.5f;
        float fDiffWheelZ = m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL];

        float fAngX = -CMaths::ATan2(fAveWheelZ - wheelPosn.z, posn.y - wheelPosn.y);
        float fAngY = CMaths::ATan2(fDiffWheelZ, 2.0f * CMaths::Abs(wheelPosn.x));

        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fAngX + PI, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Y, fAngY, false);

        float fChassisRollAngle = 0.0f;
        if (GetMatrix().GetUp().z > 0.0f && !m_nGettingInFlags && !m_nGettingOutFlags)
        {
            fChassisRollAngle = CMaths::ASin(GetMatrix().GetRight().z);
            static float COMBINE_CHASSIS_ROLL_LIMIT = PI / 6.0f;
            if (fChassisRollAngle > COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = COMBINE_CHASSIS_ROLL_LIMIT;
            else if (fChassisRollAngle < -COMBINE_CHASSIS_ROLL_LIMIT)
                fChassisRollAngle = -COMBINE_CHASSIS_ROLL_LIMIT;
        }

        static float COMBINE_CHASSIS_ROLL_SPEED = 0.95f;
        float fRate = CMaths::Pow(COMBINE_CHASSIS_ROLL_SPEED, CTimer::GetTimeStep());
        GunOrientation = fRate * GunOrientation + fChassisRollAngle * (1.0f - fRate);

        SetComponentRotation(m_aCarNodes[CAR_CHASSIS], ROT_AXIS_Y, GunOrientation, true);
    }
    else if (GetModelIndex() == MODEL_BANDITO || GetModelIndex() == MODEL_HOTKNIFE)
    {
        static uint32 aBanditoSuspensionComponents[MAX_WHEELS] = {CAR_MISC_A, CAR_MISC_C, CAR_MISC_B, CAR_MISC_D};
        CColModel &colModel = GetColModel();
        for (int i = 0; i < MAX_WHEELS; i++)
        {
            if (m_aCarNodes[aBanditoSuspensionComponents[i]])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[aBanditoSuspensionComponents[i]]), false);
                posn = matrix.GetTranslate();
                float fSuspensionWidth = pColData->m_pLineArray[i].m_vecStart.x - posn.x;
                float fSuspensionHeight = m_aWheelSuspensionHeights[i] -
                                          (pColData->m_pLineArray[i].m_vecStart.z - pHandling->fSuspensionUpperLimit);

                matrix.GetRight().z = fSuspensionHeight / fSuspensionWidth;
                matrix.UpdateRW();
            }
        }

        float fRotSpeed = 0.0f;
        // Fix from SilentPatch (MIT, by Silent): the engine's parts turn only with the engine on, as BF Injection's
        const float fEngineTimeStep = m_nVehicleFlags.bEngineOn ? CTimer::GetTimeStep() : 0.0f;
        if (CMaths::Abs(GetGasPedal()) > 0.0f)
            fRotSpeed = fEngineTimeStep * 0.5f;
        else
            fRotSpeed = fEngineTimeStep * 0.3f;

        SetComponentRotation(m_aCarNodes[CAR_MISC_E], ROT_AXIS_Y, fRotSpeed, false);
    }
    else if (GetModelIndex() == MODEL_RHINO || GetModelIndex() == MODEL_SWATVAN)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_X, GunElevation, true);
    }
    else if (GetModelIndex() == MODEL_FIRETRUK)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, GunElevation, true);
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, false);
    }
    else if (GetModelIndex() == MODEL_ZR350)
    {
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, PropRotate, true);
    }

    // PC's: the two flags tested one by one, and only cars (the original's `test eax, eax` on the type), where Android
    // masks both at once and excludes monster trucks
    if (GetModelIndex() == MODEL_SANDKING || ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (hFlagsLocal & HF_HYDRAULICS_INSTALLED) &&
                                   GetVehicleType() == VEHICLE_TYPE_CAR))
    {
        pModelInfo->GetWheelPosn(0, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_A], m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL], posn, true);
        pModelInfo->GetWheelPosn(1, posn, false);
        SetTransmissionRotation(m_aCarNodes[CAR_MISC_B], m_aWheelSuspensionHeights[REAR_LEFT_WHEEL],
                                m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL], posn, false);
    }

    // Fix from SilentPatch (MIT, by Silent): parts the models have that PC never moved. The Phoenix's hood scoop
    // (CAR_MISC_A) opens with the throttle and flutters, the Sweeper's brushes (CAR_MISC_A and B, found since the
    // hierarchy typo fix) turn and the Newsvan's dish (CAR_MISC_A) turns round, the first two only with the engine on
    if (GetModelIndex() == MODEL_PHOENIX && m_aCarNodes[CAR_MISC_A] && m_nVehicleFlags.bEngineOn)
    {
        RwFrame *pModelFrame = CClumpModelInfo::GetFrameFromId((RpClump *)pModelInfo->GetRwObject(), CAR_MISC_A);
        if (pModelFrame)
            *RwFrameGetMatrix(m_aCarNodes[CAR_MISC_A]) = *RwFrameGetMatrix(pModelFrame);

        // PropRotate is the scoop's angle: it opens to 1.3 with the throttle and then flutters, and closes without it
        float fScoopAngle = 0.0f;
        if (CMaths::Abs(GetGasPedal()) > 0.0f)
        {
            if (PropRotate < 1.3f)
                fScoopAngle = PropRotate = CMaths::Min(PropRotate + 0.1f * CTimer::GetTimeStep(), 1.3f);
            else
                fScoopAngle = PropRotate + CMaths::Sin((CTimer::GetTimeInMilliseconds() % 10000) / 70.0f) * 0.13f;
        }
        else if (PropRotate > 0.0f)
        {
            fScoopAngle = PropRotate = CMaths::Max(PropRotate - 0.05f * CTimer::GetTimeStep(), 0.0f);
        }
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_X, fScoopAngle, false);
    }
    else if (GetModelIndex() == MODEL_SWEEPER && m_nVehicleFlags.bEngineOn &&
             (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_SIMPLE))
    {
        const float fBrushAngle = CTimer::GetTimeStep() * 0.3f;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, fBrushAngle, false);
        SetComponentRotation(m_aCarNodes[CAR_MISC_B], ROT_AXIS_Z, -fBrushAngle, false);
    }
    else if (GetModelIndex() == MODEL_NEWSVAN &&
             (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_SIMPLE))
    {
        // GunOrientation is the dish's heading
        GunOrientation += CTimer::GetTimeStep() * 0.05f;
        if (GunOrientation > TWOPI)
            GunOrientation -= TWOPI;
        SetComponentRotation(m_aCarNodes[CAR_MISC_A], ROT_AXIS_Z, GunOrientation, true);
    }
}

void CAutomobile::Render()
{
    CVehicleModelInfo *pModelInfo;  // unused: the DWARF has it with no location

    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;  // seen in the last 3 s

    UInt32 alphaTestRef = 1;
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);

    if (CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
    {
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]));
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]));

        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RF]));
        RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]));

        if (m_aCarNodes[CAR_WHEEL_RM])
            RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]));
        if (m_aCarNodes[CAR_WHEEL_LM])
            RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]));
    }
    else
    {
        CVehicle::Render();
    }

    if (GetModelIndex() == MODEL_RHINO)
    {
        CColModel &rhinoCol = GetColModel();
        CCollisionData *pRhinoColData = rhinoCol.GetCollisionData();

        float aLineRatios[RHINO_NUM_SUSPENSION_LINES];
        Door[REAR_LEFT_DOOR].GetExtraWheelPositions(
            aLineRatios[RHINO_LEFT_ROAD_WHEEL_LINE], aLineRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 1],
            aLineRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 2], aLineRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 3]);
        Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(
            aLineRatios[RHINO_RIGHT_ROAD_WHEEL_LINE], aLineRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 1],
            aLineRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 2], aLineRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 3]);

        for (int nExtraWheel = MAX_WHEELS; nExtraWheel < RHINO_NUM_SUSPENSION_LINES; nExtraWheel++)
        {
            float ratio = CMaths::Max(0.0f, aLineRatios[nExtraWheel] -
                                                (m_fLineLength[FRONT_LEFT_WHEEL] - m_fSuspensionLength[FRONT_LEFT_WHEEL]) /
                                                    m_fLineLength[FRONT_LEFT_WHEEL]);
            CVector vecTempWheelOffset = ratio * pRhinoColData->m_pLineArray[nExtraWheel].m_vecEnd +
                                         (1.0f - ratio) * pRhinoColData->m_pLineArray[nExtraWheel].m_vecStart;

            if (nExtraWheel < RHINO_RIGHT_ROAD_WHEEL_LINE)
            {
                vecTempWheelOffset -= CVector(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR])->pos);
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
                RwFrameUpdateObjects(m_aCarNodes[CAR_WHEEL_LR]);
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]));
                vecTempWheelOffset *= -1.0f;
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
            }
            else
            {
                vecTempWheelOffset -= CVector(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR])->pos);
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
                RwFrameUpdateObjects(m_aCarNodes[CAR_WHEEL_RR]);
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]));
                vecTempWheelOffset *= -1.0f;
                RwMatrixTranslate(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), &vecTempWheelOffset,
                                  rwCOMBINEPOSTCONCAT);
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);

    // Fix from SilentPatch (MIT, by Silent, contributed by rx): the Rhino's headlight beams, as in PreRender
    if (GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != -2 && !m_nVehicleFlags.bIsRCVehicle &&
        GetVehicleAppearance() != APR_HELI)
    {
        if (m_bLightOnFR)
        {
            DoHeadLightBeam(0, GetMatrix(), true);
        }

        if (m_bLightOnFL)
        {
            DoHeadLightBeam(0, GetMatrix(), false);
        }
    }
}

void CAutomobile::CustomCarPlate_BeforeRenderingStart(CVehicleModelInfo *pModelInfo)
{
    if (pModelInfo->GetCustomPlateMaterial())
    {
        RpMaterial *pMaterial = pModelInfo->GetCustomPlateMaterial();
        pOldMatTexture = RpMaterialGetTexture(pMaterial);
        RwTextureAddRef(pOldMatTexture);
        RpMaterialSetTexture(pMaterial, pCustomPlateTexture);
    }
}

void CAutomobile::CustomCarPlate_AfterRenderingStop(CVehicleModelInfo *pModelInfo)
{
    if (pModelInfo->GetCustomPlateMaterial())
    {
        RpMaterial *pMaterial = pModelInfo->GetCustomPlateMaterial();
        RpMaterialSetTexture(pMaterial, pOldMatTexture);
        RwTextureDestroy(pOldMatTexture);
        pOldMatTexture = NULL;
    }
}

// PC tests STATUS_GHOST the other way round from Android's
int32 CAutomobile::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
    {
        m_nVehicleFlags.bVehicleColProcessed = true;
    }

    // the DWARF puts everything from here on in a lexical block (from line 8155): a bare one
    {
        CColModel &ColModel = GetColModel();
        CCollisionData *pColData = ColModel.GetCollisionData();

        int32 nNoOfLines = pColData->m_nNoOfLines;
        int32 nNoOfCollisions = 0;
        int32 nNoOfWheelCollisions = 0;

        float aWheelRatios[RHINO_NUM_SUSPENSION_LINES];
        float aOldWheelRatios[RHINO_NUM_SUSPENSION_LINES];
        for (int i = 0; i < MAX_WHEELS; i++)
        {
            aWheelRatios[i] = m_aWheelRatios[i];
            aOldWheelRatios[i] = m_aWheelRatios[i];
        }

        if (GetModelIndex() == MODEL_RHINO)
        {
            Door[REAR_LEFT_DOOR].GetExtraWheelPositions(
                aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE], aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 1],
                aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 2], aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 3]);
            Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(
                aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE], aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 1],
                aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 2], aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 3]);
            for (int e = MAX_WHEELS; e < RHINO_NUM_SUSPENSION_LINES; e++)
            {
                aOldWheelRatios[e] = aWheelRatios[e];
            }
        }

        // bHalfSpeedCollision first: the flags load is at column 43, the first "||" after its 36 characters (and the line's
        // last "||", the branch, at column 103, fits "\tif (" and these names exactly).
        // The model test before the type test on line 8178 is picked by the code: written the other way round the "&&" is
        // folded into the flags test's branch and the compare becomes "(flags & 0x9000) == 0", whose zero-compare
        // heuristic lays the pEntity type tests out of line (8 bytes over on armv7, 4 on arm64: both builds pick this
        // order). The line table agrees: the original's type-and-model compare sequence is all at 8178:39, a single
        // location as this order gives (the "&&"), where the other order spreads it over the model "==" (#811)
        if (m_nPhysicalFlags.bHalfSpeedCollision || m_nPhysicalFlags.bSkipLineCol || pEntity->GetIsTypePed() ||
            (m_nModelIndex == -2 && pEntity->GetIsTypeVehicle()))
        {
            pColData->m_nNoOfLines = 0;
        }

        int32 nNoOfTris = -1;
        int32 nOtherNoOfTris = -1;
        if (m_pTowingVehicle == pEntity || m_pVehicleBeingTowed == pEntity)
        {
            nNoOfTris = pColData->m_nNoOfTriangles;
            pColData->m_nNoOfTriangles = 0;
            nOtherNoOfTris = pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles;
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = 0;
        }

        if (GetStatus() != STATUS_GHOST)
        {
            nNoOfCollisions =
                CCollision::ProcessColModels(GetMatrix(), ColModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                             aColPoints, aAutomobileColPoints, aWheelRatios, false);
        }
        else
        {
            nNoOfCollisions = 0;
        }

        if (nOtherNoOfTris >= 0)
        {
            pEntity->GetColModel().GetCollisionData()->m_nNoOfTriangles = nOtherNoOfTris;
        }
        if (nNoOfTris >= 0)
        {
            pColData->m_nNoOfTriangles = nNoOfTris;
        }

        if (pColData->m_nNoOfLines == 0)
        {
            pColData->m_nNoOfLines = nNoOfLines;
        }
        else
        {
            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT && aWheelRatios[i] < m_aWheelRatios[i])
                {
                    m_aWheelRatios[i] = aWheelRatios[i];
                    m_aWheelColPoints[i] = aAutomobileColPoints[i];
                    nNoOfWheelCollisions++;

                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);
                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                        {
                            m_storedCollisionLighting[i] = ((CVehicle *)pEntity)->m_storedCollisionLighting[i];
                        }
                    }

                    m_LastMaterialToHaveBeenStandingOn = m_aWheelColPoints[i].GetSurfaceTypeB();

                    if (pEntity->GetIsTypeBuilding())
                    {
                        pEntityWeAreOnForVisibilityCheck = pEntity;
                        m_nFlags.bTunnel = pEntity->m_nFlags.bTunnel;
                        m_nFlags.bTunnelTransition = pEntity->m_nFlags.bTunnelTransition;
                    }
                }
            }

            if (GetModelIndex() == MODEL_RHINO)
            {
                for (int f = MAX_WHEELS; f < RHINO_NUM_SUSPENSION_LINES; f++)
                {
                    aWheelRatios[f] = CMaths::Min(aWheelRatios[f], aOldWheelRatios[f]);
                }
                Door[REAR_LEFT_DOOR].SetExtraWheelPositions(
                    aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE], aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 1],
                    aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 2], aWheelRatios[RHINO_LEFT_ROAD_WHEEL_LINE + 3]);
                Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(
                    aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE], aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 1],
                    aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 2], aWheelRatios[RHINO_RIGHT_ROAD_WHEEL_LINE + 3]);
            }
        }

        if (GetModelIndex() == MODEL_FORKLIFT && nNoOfCollisions > 0 &&
            (pEntity->GetIsTypeObject() && m_nSuspensionHydraulics == 0 && m_nOldSuspensionHydraulics == 0))
        {
            for (int i = 0; i < nNoOfCollisions; i++)
            {
                if (aColPoints[i].GetSurfaceTypeA() == SURFACE_TYPE_CAR_MOVINGCOMPONENT)
                {
                    if (i < nNoOfCollisions - 1)
                    {
                        for (int j = i; j < nNoOfCollisions - 1; j++)
                        {
                            aColPoints[j] = aColPoints[j + 1];
                        }
                        i--;
                    }
                    nNoOfCollisions--;
                }
            }
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);
            if (!pEntity->GetIsTypeBuilding())
            {
                ((CPhysical *)pEntity)->AddCollisionRecord(this);
            }

            if (nNoOfCollisions > 0)
            {
                if (pEntity->GetIsTypeBuilding() ||
                    (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass))
                {
                    SetHasHitWall(true);
                }
            }
        }

        if (nNoOfWheelCollisions > 0 && pEntity->GetIsTypeBuilding() && pHandling->fSuspensionHighSpdComDamp > 0.0f)
        {
            // PC's .data statics are MIN and MAX (at 8d3200 and 8d31fc: a function's statics are in reverse order);
            // Android's TEST_CAR_LINE_COL_DEPTH_MULT (1.0f) is a constant here. TEST_CAR_LINE_COL_SUB_CHANGE is the
            // .bss float subtracted from the change (c1c214, after vecTURBAR, where a function's static goes): zero, as
            // nothing writes it. libGTASA has all four as this function's statics with no location (DWARF 8339-8342,
            // DIEs ahead of the parameters), and folds `- 0.0f` away; Android's 0.3f for it is inferred, not PC's (was
            // fLineColChangeOffset)
            static float TEST_CAR_LINE_COL_MIN_CHANGE = 0.1f;
            static float TEST_CAR_LINE_COL_SUB_CHANGE;
            static float TEST_CAR_LINE_COL_MAX_CHANGE = 0.2f;

            for (int32 i = 0; i < MAX_WHEELS; i++)
            {
                float oldRatio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                oldRatio = oldRatio + (1.0f - oldRatio) * m_aRatioHistory[i];
                oldRatio = MIN(aOldWheelRatios[i], oldRatio);

                if ((oldRatio - m_aWheelRatios[i]) * m_fLineLength[i] > TEST_CAR_LINE_COL_MIN_CHANGE &&
                    Damage.GetWheelStatus(i) == DT_WHEEL_INTACT &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) != ADHESION_GROUP_SAND &&
                    m_aWheelColPoints[i].GetSurfaceTypeB() != SURFACE_TYPE_RAILTRACK)
                {
                    aColPoints[nNoOfCollisions] = m_aWheelColPoints[i];

                    float fChange =
                        MIN(TEST_CAR_LINE_COL_MAX_CHANGE,
                            (oldRatio - m_aWheelRatios[i]) * m_fLineLength[i] - TEST_CAR_LINE_COL_SUB_CHANGE);
                    fChange *= CMaths::Abs(DotProduct(aColPoints[nNoOfCollisions].GetNormal(), GetMatrix().GetUp())) *
                               MIN(0.3f, CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()))) /
                               0.3f;
                    aColPoints[nNoOfCollisions].SetDepth(1.0f *
                                                         pHandling->fSuspensionHighSpdComDamp * fChange);

                    if (i == FRONT_LEFT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTLEFTWHEEL);
                    else if (i == REAR_LEFT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARLEFTWHEEL);
                    else if (i == FRONT_RIGHT_WHEEL)
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_FRONTRIGHTWHEEL);
                    else
                        aColPoints[nNoOfCollisions].SetPieceTypeA(COLPOINT_PIECETYPE_REARRIGHTWHEEL);

                    aColPoints[nNoOfCollisions].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                    aColPoints[nNoOfCollisions].SetSurfaceTypeB(SURFACE_TYPE_WHEELBASE);

                    // aColPoints holds 32 (CPhysical::ProcessCollisionSectorList's static array)
                    if (nNoOfCollisions < MAX_COLLISION_POINTS - 1)
                    {
                        nNoOfCollisions++;
                    }
                }
            }
        }

        return nNoOfCollisions;
    }
}

// the handbrake rear steer's smoothing a time step (#4956): HB_REARSTEER_TURN_FRAC and HB_REARSTEER_RETURN_FRAC (0.9) kept
// a frame at PC's 25 fps, per time step (their square root, a 25 fps frame being 2.0 of time step)
#define HB_REARSTEER_FRAC_PER_TIME_STEP 0.9486833f

// PC steers with the mouse where Android has GetNewSteeringAmt (written from the asm, below), compares the pedals against
// 150.0f, squares the steering (keeping its sign) before scaling it by the lock, and clamps the steering with Min first
void CAutomobile::ProcessControlInputs(uint8 CtrlNum)
{
    // the steering's square, kept with its sign: only this function uses it (in this file's .bss after
    // TEST_CAR_LINE_COL_SUB_CHANGE, where a function's static goes), and nothing says what it was called, as Bike.cpp's
    // fBikeSteerSquared
    // real name unknown: named from its use in CAutomobile::ProcessControlInputs (was unk_c1c218)
    static float fSteerSquared;
    float Forwardness;
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());
    bool bForceBrake = false;

    if (pDriver && !pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_JUMP_OUT) &&
        (pDriver->GetPedState() == PED_ARRESTED ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_SLOW_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_CAR_QUICK_BE_DRAGGED_OUT) ||
         pDriver->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_SIMPLE_CAR_WAIT_TO_SLOW_DOWN) ||
         CPad::GetPad(CtrlNum)->GetExitVehicle()))
    {
        SetIsHandbrakeOn(true);
        bForceBrake = true;
    }
    else
    {
        SetIsHandbrakeOn(CPad::GetPad(CtrlNum)->GetHandBrake() != 0);
    }

    // PC's: Android steers with GetNewSteeringAmt (touch), and PC with the mouse, when it's on for cars
    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 &&
             CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0))
        {
            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * CAR_MOUSE_STEER_MULT;

            CVehicle::m_nLastControlInput = 2;

            // the steering comes back to the middle when the mouse is still, or looks around
            if (CMaths::Abs(fSteer) < CAR_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer *= CMaths::Pow(CAR_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            fSteer +=
                (CTimer::GetTimeStep() * (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer)) *
                CAR_STEER_SMOOTH_RATE;
            CVehicle::m_nLastControlInput = 0;
        }
    }
    else
    {
        fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) * CAR_STEER_SMOOTH_RATE *
                  CTimer::GetTimeStep();
        CVehicle::m_nLastControlInput = 0;
    }

    // An (RV) form (was FAKEMATCH #3464): libGTASA's DWARF has CMaths::Clamp inlined here (8424, Android's
    // `CMaths::Clamp(fSteer, -1.0f, 1.0f)`), whose rows test the minimum first; PC's bytes test the maximum first. PC
    // never called Clamp: cl 13 writes out every inline a unit calls and LINK keeps one copy, and the original's .text
    // has no Clamp body (cl's is 45 bytes, `fld val; fcomp minval; ...`), where CMaths::Min (404330) and Max (420800)
    // have theirs (fmv)
    fSteer = CMaths::Max(-1.0f, CMaths::Min(1.0f, fSteer));

    Forwardness = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;

    if (Forwardness == 0.0f && pDriver && pDriver->GetPedIntelligence()->GetTaskActiveSimplest() &&
        pDriver->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY &&
        TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
    {
        Forwardness =
            (CPad::GetPad(CtrlNum)->GetRightShoulder2() - CPad::GetPad(CtrlNum)->GetLeftShoulder2()) / 255.0f;
    }

    if (m_nModelIndex == -2 && Forwardness < 0.0f)
    {
        Forwardness *= 0.3f;
    }

    if (!m_nVehicleFlags.bEngineOn && m_nVehicleFlags.bIsDrowning)
    {
        Forwardness = 0.0f;
    }

    if (bForceBrake)
    {
        SetBrakePedal(1.0f);
        SetGasPedal(0.0f);
    }
    else if (ABS(fSpeed) < 0.01f)
    {
        if (CPad::GetPad(CtrlNum)->GetAccelerate() > 150.0f && CPad::GetPad(CtrlNum)->GetBrake() > 150.0f)
        {
            SetGasPedal(CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f);
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
            nBrakesOn = 1;
        }
        else
        {
            // gas first: arm64 tail-merges this block with the two other `SetGasPedal(Forwardness);
            // SetBrakePedal(0.0f);` ones
            SetGasPedal(Forwardness);
            SetBrakePedal(0.0f);
        }
    }
    else
    {
        if (fSpeed >= 0.0f)
        {
            if (Forwardness >= 0.0f)
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
            else
            {
                SetGasPedal(0.0f);
                SetBrakePedal(-Forwardness);
            }
        }
        else
        {
            if (Forwardness >= 0.0f)
            {
                if (GetGasPedal() > 0.5f && fSpeed > -0.15f)
                {
                    SetGasPedal(Forwardness);
                    SetBrakePedal(0.0f);
                }
                else
                {
                    SetGasPedal(0.0f);
                    SetBrakePedal(Forwardness);
                }
            }
            else
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
        }
    }

    if (GetGasPedal() > 0.0f && this->pDriver &&
        !CGameLogic::IsPlayerAllowedToGoInThisDirection((CPlayerPed *)pDriver, GetMatrix().GetForward(), 0.0f))
    {
        SetGasPedal(0.0f);
    }
    if (GetGasPedal() < 0.0f && this->pDriver &&
        !CGameLogic::IsPlayerAllowedToGoInThisDirection((CPlayerPed *)pDriver, GetMatrix().GetForward() * -1.0f, 0.0f))
    {
        SetGasPedal(0.0f);
    }

    fSteerSquared = fSteer >= 0.0f ? fSteer * fSteer : -(fSteer * fSteer);

    SetSteerAngle(fSteerSquared * DEGTORAD(pHandling->fSteeringLock));

    if (pHandling->hFlags & HF_HANDBRAKE_REARWHEELSTEER)
    {
        // Both 0.9f: the original's two arms multiply by one 0.9 constant, and (1.0f-TURN) gives the 0.100000024f it
        // subtracts (a vmul by its negation only after instruction selection). Reassociate would give an added negative
        // product the mul's location, and the fadd/fmadd is at the '-'s column. Static: the DWARF has both at the
        // function's scope with no location, in a static's attribute order
        static float HB_REARSTEER_TURN_FRAC = 0.9f;
        static float HB_REARSTEER_RETURN_FRAC = 0.9f;

        // The two getters leave no inlined copy here, in the original or in ours (every row and location is the same
        // with or without them), but they're the only reads that give the original's code, and both are real methods
        // (GetIsHandbrakeOn() is inlined elsewhere in this file, GetSteerAngle() in CPlane::ProcessControlInputs). The
        // original's select is select(icmp ne (flags & 32), 0), then, else), so it forms in the SimplifyCFG
        // right after inlining, before the next instcombine inverts the branch's one-use compare. That takes
        // GetIsHandbrakeOn(), which hides the test from the first instcombine, and GetSteerAngle(), whose load EarlyCSE
        // forwards from SetSteerAngle()'s store: both go through CVehicle. Reading the bitfield or m_fSteerAngle
        // directly gives the inverted select; arm64's code is the same either way
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The rear wheels of a
        // HF_HANDBRAKE_REARWHEELSTEER vehicle (the Rhino and the monster trucks among them) follow the steering while
        // the handbrake is held and straighten after it, keeping 0.9 of their angle a frame, not a time step, so the
        // higher the frame rate, the sooner they turn and come back: a Monster's rear wheels took 0.92 s to reach 90% of
        // their lock at 25 fps and 0.33 at 300, and 0.90 s to straighten at 25 fps against 0.07 at 300. Here they keep
        // HB_REARSTEER_FRAC_PER_TIME_STEP a time step, raised to the time step, so at 25 fps nothing changes
        {
            float fKeep = CMaths::Pow(HB_REARSTEER_FRAC_PER_TIME_STEP, CTimer::GetTimeStep());
            if (GetIsHandbrakeOn())
                Set2ndSteerAngle(fKeep * Get2ndSteerAngle() - (1.0f - fKeep) * GetSteerAngle());
            else
                Set2ndSteerAngle(fKeep * Get2ndSteerAngle());
        }
    }

    if (m_nVehicleFlags.bComedyControls)
    {
        UInt16 RandNum = CGeneral::GetRandomNumber() % 10;

        // 0 normal, 1 drifting one way (the steering angle creeps up), 2 the other; each step can switch at random
        switch (ComedyControlsState)
        {
        case 0:
            if (RandNum < 2)
            {
                ComedyControlsState = 1;
            }
            else if (RandNum < 4)
            {
                ComedyControlsState = 2;
            }
            break;
        case 1:
            m_fSteerAngle += 0.05f;
            if (RandNum < 2)
            {
                ComedyControlsState = 0;
            }
            break;
        case 2:
            m_fSteerAngle -= 0.05f;
            if (RandNum < 2)
            {
                ComedyControlsState = 0;
            }
            break;
        }
    }
    else
    {
        ComedyControlsState = 0;
    }

    if ((CPad::GetPad(0)->DisablePlayerControls && CGameLogic::SkipState != CGameLogic::SK_FADEOUT) ||
        CPad::GetPad(0)->bApplyBrakes)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        FindPlayerPed()->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
        {
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
        }
    }

    if (m_nVehicleFlags.bEngineBroken)
    {
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(false);
        SetGasPedal(0.0f);
    }

    // Declared here in the original (line 8638, no location); nothing shows what it was set to, if anything
    float fSteerAngle;
}

Bool8 CAutomobile::GetAllWheelsOffGround() const
{
    return m_nDriveWheelsOnGround == 0;
}

void CAutomobile::DebugCode()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    if ((FindPlayerVehicle() == this && CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == NULL) ||
        CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle == this)
    {
        int32 nHandlingIndex = pModelInfo->GetHandlingId();

        tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

        m_fMass = pHandling->fMass;
        m_fTurnMass = pHandling->fTurnMass;
        m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

        if (pHandling->fDragCoeff > 0.01f)
        {
            m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
        }
        else
        {
            m_fAirResistance = pHandling->fDragCoeff;
        }
    }
}

void CAutomobile::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    if (pCulprit == FindPlayerPed() || pCulprit == FindPlayerVehicle())
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += BLOWN_UP_VEHICLE_HAVOC;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 10.0f;
        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % BLOWN_UP_VEHICLE_PROPERTY_SPREAD +
                                                      BLOWN_UP_VEHICLE_PROPERTY_MIN);
    }

    if (GetModelIndex() == MODEL_VCNMAV)
    {
        CWanted::bUseNewsHeliInAdditionToPolice = false;
    }

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCTIGER && m_nModelIndex != MODEL_RCBANDIT)
    {
        SetBumperDamage(FRONT_BUMPER, false);
        SetBumperDamage(REAR_BUMPER, false);

        SetDoorDamage(BONNET, false);
        SetDoorDamage(BOOT, false);

        SetDoorDamage(FRONT_LEFT_DOOR, false);
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
        SetDoorDamage(REAR_LEFT_DOOR, false);
        SetDoorDamage(REAR_RIGHT_DOOR, false);

        // Fix from SilentPatch (MIT, by Silent): the wheel that comes off is the one the damage manager dropped, not
        // always the front left one (CAutomobile::HideDestroyedWheels)
        HideDestroyedWheels(true);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = CARBOMB_NONE;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;  // unused: libGTASA's DWARF declares it here

    KillPedsInVehicle();
    KillPedsGettingInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
        CCarCtrl::NumAmbulancesOnDuty--;
    }

    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
        CCarCtrl::NumFireTrucksOnDuty--;
    }

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);

    CVector vecExplosionPos = GetPosition();
    float fOffsetRange = 0.1f;
    if (GetVehicleType() == VEHICLE_TYPE_CAR || GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        fOffsetRange = 0.75f;

    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) *
                       GetColModel().GetBoundBoxMax().x * GetMatrix().GetRight();
    vecExplosionPos += CGeneral::GetRandomNumberInRange(-fOffsetRange, fOffsetRange) *
                       GetColModel().GetBoundBoxMax().y * GetMatrix().GetForward();
    vecExplosionPos.z -= CGeneral::GetRandomNumberInRange(0.5f, 1.5f) * GetColModel().GetBoundBoxMax().z;

    if (m_nModelIndex == MODEL_RCTIGER || m_nModelIndex == MODEL_RCBANDIT)
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR_QUICK, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
    else
    {
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR, vecExplosionPos, 0, true, -1.0f, bInACutscene);
    }
}

void CAutomobile::BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion,
                                            bool bMakeSound)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
    {
        return;
    }

    if (GetVehicleType() == VEHICLE_TYPE_PLANE && GetStatus() != STATUS_PLAYER)
    {
        switch (AutoPilot.Mission)
        {
        case CAutoPilot::MISSION_PLANE_FLYTOCOORS:
        case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER:
        case CAutoPilot::MISSION_PLANE_FLYINDIRECTION:
        case CAutoPilot::MISSION_PLANE_FOLLOW_ENTITY:
        case CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE:
        case CAutoPilot::MISSION_PLANE_DOG_FIGHT_ENTITY:
        case CAutoPilot::MISSION_PLANE_DOG_FIGHT_PLAYER:
            AutoPilot.Mission = CAutoPilot::MISSION_PLANE_CRASH_AND_BURN;
            return;
        }
    }

    if (GetModelIndex() == MODEL_VCNMAV)
    {
        CWanted::bUseNewsHeliInAdditionToPolice = false;
    }

    if (!bNoExplosion)
    {
        m_vecMoveSpeed.z += 0.13f;
    }

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    if (bNoExplosion)
    {
        Damage.FuckCarCompletely(true);
    }
    else
    {
        Damage.FuckCarCompletely(false);
    }

    if (m_nModelIndex != MODEL_RCBANDIT)
    {
        SetBumperDamage(FRONT_BUMPER, bDontSpawnStuff);
        SetBumperDamage(REAR_BUMPER, bDontSpawnStuff);

        SetDoorDamage(BONNET, bDontSpawnStuff);
        SetDoorDamage(BOOT, bDontSpawnStuff);

        SetDoorDamage(FRONT_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(FRONT_RIGHT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_LEFT_DOOR, bDontSpawnStuff);
        SetDoorDamage(REAR_RIGHT_DOOR, bDontSpawnStuff);

        // Fix from SilentPatch (MIT, by Silent): the wheel that comes off is the one the damage manager dropped, not
        // always the front left one (CAutomobile::HideDestroyedWheels). With bNoExplosion it keeps its wheels
        if (!bNoExplosion)
            HideDestroyedWheels(!bDontSpawnStuff);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = CARBOMB_NONE;

    if (!bDontShakeCam)
    {
        TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);
    }

    CVector Temp = GetPosition();  // unused: libGTASA's DWARF declares it and inlines its GetPosition here

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
        CCarCtrl::NumAmbulancesOnDuty--;
    }

    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
        CCarCtrl::NumFireTrucksOnDuty--;
    }

    ChangeLawEnforcerState(false);

    if (!bNoExplosion)
    {
        CDarkel::RegisterCarBlownUpByPlayer(this, 0);

        gFireManager.StartFire(this, NULL, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);
        CExplosion::AddExplosion(this, NULL, EXP_TYPE_MOLOTOV, GetPosition(), 0, bMakeSound, -1.0f, false);
    }
}

void CAutomobile::RemoveRefsToVehicle(CEntity *pEntity)
{
    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (m_aGroundPhysicalPtrs[i] == pEntity)
        {
            m_aGroundPhysicalPtrs[i] = NULL;
        }
    }
}

bool CAutomobile::SetUpWheelColModel(CColModel *pColModel)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData;
    CCollisionData *pColData2 = pColModel->GetCollisionData();

    if (GetModelIndex() == MODEL_TRACTOR || GetModelIndex() == MODEL_COMBINE || GetModelIndex() == MODEL_KART)
    {
        return false;
    }

    pColModel->GetBoundSphere() = colModel.GetBoundSphere();
    pColModel->GetBoundBox() = colModel.GetBoundBox();

    CMatrix matrix;

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LF]), false);
    // 0.5f first through GetWheelScale: libGTASA's multiplies are at the `*` four columns into the argument (9141:39
    // to 9151:39; 9157:40 and 9160:40 in the if), with no row of the member's own and libGTASA's line-0 rows for the
    // rear scale's loads
    pColData2->m_pSphereArray[FRONT_LEFT_WHEEL].Set(0.5f*pModelInfo->GetWheelScale(true), matrix.GetTranslate(),
                                                    SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
                                                    COL_LIGHTING_FULL);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LR]), false);
    pColData2->m_pSphereArray[REAR_LEFT_WHEEL].Set(0.5f*pModelInfo->GetWheelScale(false), matrix.GetTranslate(),
                                                   SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL,
                                                   COL_LIGHTING_FULL);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RF]), false);
    pColData2->m_pSphereArray[FRONT_RIGHT_WHEEL].Set(0.5f*pModelInfo->GetWheelScale(true), matrix.GetTranslate(),
                                                     SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_FRONTRIGHTWHEEL,
                                                     COL_LIGHTING_FULL);

    matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RR]), false);
    pColData2->m_pSphereArray[REAR_RIGHT_WHEEL].Set(0.5f*pModelInfo->GetWheelScale(false), matrix.GetTranslate(),
                                                    SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARRIGHTWHEEL,
                                                    COL_LIGHTING_FULL);

    if (m_aCarNodes[CAR_WHEEL_LM] && m_aCarNodes[CAR_WHEEL_RM])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LM]), false);
        pColData2->m_pSphereArray[MAX_WHEELS].Set(0.5f*pModelInfo->GetWheelScale(false), matrix.GetTranslate(),
                                         SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARLEFTWHEEL, COL_LIGHTING_FULL);

        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RM]), false);
        pColData2->m_pSphereArray[MAX_WHEELS + 1].Set(0.5f*pModelInfo->GetWheelScale(false), matrix.GetTranslate(),
                                         SURFACE_TYPE_RUBBER, COLPOINT_PIECETYPE_REARRIGHTWHEEL, COL_LIGHTING_FULL);

        pColData2->m_nNoOfSpheres = MAX_WHEELS + 2;  // the middle wheels' after the four's
    }
    else
    {
        pColData2->m_nNoOfSpheres = MAX_WHEELS;
    }

    return true;
}

bool CAutomobile::BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
{
    if (GetModelIndex() == MODEL_RHINO)
        return false;

    if (m_nVehicleFlags.bTyresDontBurst || m_nPhysicalFlags.bRenderScorched)
        return false;

    switch (nWheelPieceType)
    {
    case COLPOINT_PIECETYPE_FRONTLEFTWHEEL:
        nWheelPieceType = FRONT_LEFT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_REARLEFTWHEEL:
        nWheelPieceType = REAR_LEFT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_FRONTRIGHTWHEEL:
        nWheelPieceType = FRONT_RIGHT_WHEEL;
        break;
    case COLPOINT_PIECETYPE_REARRIGHTWHEEL:
        nWheelPieceType = REAR_RIGHT_WHEEL;
        break;
    }

    if (Damage.GetWheelStatus(nWheelPieceType) == DT_WHEEL_INTACT)
    {
        Damage.SetWheelStatus(nWheelPieceType, DT_WHEEL_BURST);

        CStats::IncrementStat(TYRES_POPPED, 1.0f);

        m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TYRE_BURST, 0.0f);

        if (GetStatus() == STATUS_SIMPLE)
        {
            CCarCtrl::SwitchVehicleToRealPhysics(this);
        }

        if (bApplyForce)
        {
            ApplyMoveForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fMass *
                           GetMatrix().GetRight());
            ApplyTurnForce(CGeneral::GetRandomNumberInRange(-fBurstForceMult, fBurstForceMult) * m_fTurnMass *
                               GetMatrix().GetRight(),
                           GetMatrix().GetForward());
            m_nNoOfStaticFrames = 0;
        }
        return true;
    }

    return false;
}

void CAutomobile::Fix()
{
    Damage.ResetDamageStatus();

    if (pHandling->bNoDoors)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    m_nVehicleFlags.bIsDamaged = false;

    RpClumpForAllAtomics((RpClump *)m_pRwObject, CVehicleModelInfo::HideAllComponentsAtomicCB, (void *)VEHICLE_ATOMIC_DAMAGED);

    // Fix from SilentPatch (MIT, by Silent): the doors, bumpers, panels and misc parts go back to the model's own
    // frames. PC keeps each one's position and sets its rotation to none, which bends the parts the model has turned
    // (Rumpo's front bumper, Bandito's moving part)
    RpClump *pModelClump = ((CClumpModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetClump();
    for (int32 i = CAR_DOOR_RF; i < MAX_CAR_NODES; i++)
    {
        if (m_aCarNodes[i])
        {
            RwFrame *pModelFrame = pModelClump ? CClumpModelInfo::GetFrameFromId(pModelClump, i) : NULL;
            if (pModelFrame)
            {
                *RwFrameGetMatrix(m_aCarNodes[i]) = *RwFrameGetMatrix(pModelFrame);
                RwMatrixUpdate(RwFrameGetMatrix(m_aCarNodes[i]));
                continue;
            }
            CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[i]), false);
            matrix.SetTranslate(matrix.GetTranslate());
            matrix.UpdateRW();
        }
    }

    Damage.SetWheelStatus(FRONT_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_LEFT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(FRONT_RIGHT_WHEEL, DT_WHEEL_INTACT);
    Damage.SetWheelStatus(REAR_RIGHT_WHEEL, DT_WHEEL_INTACT);

    // Fix from SilentPatch (MIT, by Silent): the tow truck's and the tractor's hitch, which the constructor set up as
    // bouncing panel 0, keeps swinging once the truck is fixed (PC reset it with the damaged panels), and only the
    // NUM_BOUNCING_PANELS panels there are get reset: PC's fourth write went into ChassisDoor's m_fOpenAngle
    bool bKeepHitch = (GetModelIndex() == MODEL_TOWTRUCK && m_aCarNodes[CAR_MISC_B]) ||
                      (GetModelIndex() == MODEL_TRACTOR && m_aCarNodes[CAR_BOOT]);
    for (int32 i = bKeepHitch ? 1 : 0; i < NUM_BOUNCING_PANELS; i++)
    {
        BouncingPanels[i].m_nComponentIndex = -1;
    }

    // Fix from SilentPatch (MIT, by Silent): the Rhino's middle wheels stay hidden, as the constructor hides them,
    // and its extra wheels' positions are reset. HideAllComponentsAtomicCB above shows every undamaged atomic, so PC's
    // Rhino got two more wheels once fixed
    if (GetModelIndex() == MODEL_RHINO)
    {
        Door[REAR_LEFT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);
        Door[REAR_RIGHT_DOOR].SetExtraWheelPositions(1.0f, 1.0f, 1.0f, 1.0f);

        if (m_aCarNodes[CAR_WHEEL_LM])
            rwObjectSetFlags(GetFirstObject(m_aCarNodes[CAR_WHEEL_LM]), 0);
        if (m_aCarNodes[CAR_WHEEL_RM])
            rwObjectSetFlags(GetFirstObject(m_aCarNodes[CAR_WHEEL_RM]), 0);
    }
}

void CAutomobile::FixTyre(eWheels tyre)
{
    Damage.SetWheelStatus(tyre, DT_WHEEL_INTACT);
}

void CAutomobile::FixDoor(int32 index, eDoors iDoor)
{
    if (pHandling->bNoDoors)
    {
        return;
    }

    Door[iDoor].Open(0.0f);
    Damage.SetDoorStatus(iDoor, DT_DOOR_INTACT);

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff)
{
    uint8 Status = Damage.GetDoorStatus(iDoor);

    if (Status == DT_DOOR_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with eDoors values
        switch (index)
        {
        case BOOT:
            SpawnFlyingComponent(index, CG_BOOT);
            break;
        case BONNET:
            m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_BONNET_FLUBBER_FLUBBER,
                                               SpawnFlyingComponent(index, CG_BONNET));
            break;
        default:
            SpawnFlyingComponent(index, CG_DOOR);
            break;
        }
    }

    Damage.SetDoorStatus(iDoor, DT_DOOR_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}

void CAutomobile::FixPanel(int32 index, ePanels iPanel)
{
    Damage.SetPanelStatus(iPanel, DT_PANEL_INTACT);

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page): the panels there are, as Fix's. PC's fourth pass
    // reads and may write ChassisDoor's m_fOpenAngle, undefined behaviour that gcc warns about (iteration 3) and newer
    // compilers may use to leave the pass out or bend the loop
    for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
    {
        if (BouncingPanels[i].m_nComponentIndex == index)
        {
            BouncingPanels[i].m_nComponentIndex = -1;
        }
    }

    if (m_aCarNodes[index])
    {
        SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_OK);

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        matrix.SetTranslate(matrix.GetTranslate());
        matrix.UpdateRW();
    }
}

void CAutomobile::PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff)
{
    uint8 Status = Damage.GetPanelStatus(iPanel);

    if (Status == DT_PANEL_MISSING)
    {
        return;
    }

    if (bSpawnStuff)
    {
        // the original compares the frame index with ePanels values
        if (index >= FRONT_BUMPER && index <= REAR_BUMPER)
        {
            SpawnFlyingComponent(index, CG_BUMPER);
        }
        else
        {
            SpawnFlyingComponent(index, CG_PANEL);
        }
    }

    Damage.SetPanelStatus(iPanel, DT_PANEL_MISSING);
    SetComponentVisibility(m_aCarNodes[index], VEHICLE_ATOMIC_NONE);
}


void CAutomobile::SetupDamageAfterLoad()
{
    if (m_aCarNodes[CAR_BUMPFRONT])
        SetBumperDamage(FRONT_BUMPER, false);
    if (m_aCarNodes[CAR_BONNET])
        SetDoorDamage(BONNET, false);
    if (m_aCarNodes[CAR_BUMPREAR])
        SetBumperDamage(REAR_BUMPER, false);
    if (m_aCarNodes[CAR_BOOT])
        SetDoorDamage(BOOT, false);
    if (m_aCarNodes[CAR_DOOR_LF])
        SetDoorDamage(FRONT_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RF])
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_LR])
        SetDoorDamage(REAR_LEFT_DOOR, false);
    if (m_aCarNodes[CAR_DOOR_RR])
        SetDoorDamage(REAR_RIGHT_DOOR, false);
    if (m_aCarNodes[CAR_WING_LF])
        SetPanelDamage(FRONT_LEFT_PANEL, false);
    if (m_aCarNodes[CAR_WING_RF])
        SetPanelDamage(FRONT_RIGHT_PANEL, false);
}

void CAutomobile::SetTaxiLight(bool State)
{
    m_nAutomobileFlags.bTaxiLight = State;
}

void CAutomobile::SetAllTaxiLights(bool State)
{
    m_sAllTaxiLights = State;
}

void CAutomobile::PlayCarHorn()
{
    UInt32 r;

    if (IsAlarmActivated())
    {
        return;
    }

    if (m_cHorn != 0)
    {
        return;
    }

    if (m_NoHornCount > 0)
    {
        // the wait between honks counts PC's 25 fps frames, 40 ms of the game clock (#4956, ReduceHornCounter). Only
        // the count waits for a new 40 ms (#4956, fpsAud4): with the whole call gated, a call on a frame that starts
        // none did nothing, and carai.cpp's stuck test calls once, on the frame it fires, so one stuck car in six at
        // 30 fps (most from 60 fps) neither honked nor swore. A call with the count at 0 decides as PC's does
        if (CTimer::IsNewStep(HORN_COUNT_INTERVAL_MS))
            m_NoHornCount--;
        return;
    }

    m_NoHornCount = (CGeneral::GetRandomNumber() & 127) + 150;  // 150 to 277 frames to the next honk

    r = m_NoHornCount & 7;

    if (r < 2)
    {
        m_cHorn = AI_HORN_HONK_LENGTH;
    }
    else if (r < 4)
    {
        if (pDriver && AutoPilot.SlowingDownForCar)
        {
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        }
        m_cHorn = AI_HORN_HONK_LENGTH;
    }
    else
    {
        if (pDriver)
        {
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        }
    }
}

void CAutomobile::PlayHornIfNecessary()
{
    if ((AutoPilot.SlowingDownForCar || AutoPilot.SlowingDownForPed) && !HasCarStoppedBecauseOfLight())
    {
        PlayCarHorn();
    }
}

void CAutomobile::ScanForCrimes()
{
    CVector vecEvent;

    if (FindPlayerVehicle() && FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (FindPlayerVehicle()->IsAlarmActivated())
        {
            // declared, then assigned: libGTASA's DWARF declares Dist on 9558 and inlines operator- on 9559, whose row
            // starts at column 11, `Dist = FindPlayerVehicle()` three tabs in
            CVector Dist;
            Dist = FindPlayerVehicle()->GetPosition() - GetPosition();
            if (Dist.MagnitudeSqr() < 20.0f * 20.0f)
            {
                CWorld::Players[CWorld::PlayerInFocus].pPed->SetWantedLevelNoDrop(WANTED_LEVEL1);
            }
        }
    }
}

bool CAutomobile::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}

bool16 CAutomobile::RcbanditCheckHitWheels() const
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    MinX = GetPosition().x - 2.0f;
    MaxX = GetPosition().x + 2.0f;
    MinY = GetPosition().y - 2.0f;
    MaxY = GetPosition().y + 2.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            if (RcbanditCheck1CarWheels(rsector.GetOverlapVehiclePtrList()))
            {
                return true;
            }
        }
    }

    return false;
}

bool16 CAutomobile::RcbanditCheck1CarWheels(CPtrList &list) const
{
    CColModel &colModel = CModelInfo::GetColModel(GetModelIndex());
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CAutomobile *pCar;
    CVehicleModelInfo *pModelInfo;
    CVector WheelOffset;
    Int32 i;
    CColSphere WheelSphere;
    static CMatrix matW2B;

    while (pNode)
    {
        pCar = (CAutomobile *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pCar != this && pCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR && pCar->GetModelIndex() != MODEL_RCBANDIT)
        {
            if (pCar->GetScanCode() != CWorld::GetCurrentScanCode())
            {
                pCar->SetScanCode(CWorld::GetCurrentScanCode());

                if (ABS(GetPosition().x - pCar->GetPosition().x) < 10.0f &&
                    ABS(GetPosition().y - pCar->GetPosition().y) < 10.0f)
                {
                    pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pCar->GetModelIndex());

                    for (i = 0; i < MAX_WHEELS; i++)
                    {
                        if (pCar->m_aRatioHistory[i] < 1.0f || pCar->GetStatus() == STATUS_SIMPLE)
                        {
                            pModelInfo->GetWheelPosn(i, WheelOffset, false);

                            matW2B = Invert(GetMatrix(), matW2B);
                            WheelSphere.m_vecCentre = matW2B * (pCar->GetMatrix() * WheelOffset);
                            WheelSphere.m_fRadius = pModelInfo->m_wheelScale * 0.25f;

                            if (CCollision::TestSphereBox(WheelSphere, colModel.GetBoundBox()))
                            {
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }

    return false;
}

void CPed::DeadPedMakesTyresBloody()
{
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;

    MinX = GetPosition().x - 2.0f;
    MaxX = GetPosition().x + 2.0f;
    MinY = GetPosition().y - 2.0f;
    MaxY = GetPosition().y + 2.0f;

    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &rsector = CWorld::GetRepeatSector(LoopX, LoopY);

            MakeTyresMuddySectorList(rsector.GetOverlapVehiclePtrList());
        }
    }
}

/* Four things here aren't Android's text, each decided by this binary's bytes:
   - pNode is initialised at its declaration, ahead of pCar and pBike's NULLs, and the loop is a `while` (Android: `for
     (pNode = list.GetHeadPtr(); pNode;)` after them). The prologue is the same either way; what moves is the bike
     loop's latch, which reloads `this` and then pBike (`mov edi, [esp+10h] / mov esi, [esp+14h]`). With the NULLs
     ahead of the head's read the allocator numbers pBike's second live range (id 39) below `this`'s (43 to 46) and
     reloads pBike first; with the head read first that range is numbered 84 (docs/symptoms/2026-11-13-1338);
   - the wheel ratios are compared with a literal 1.0f, not Automobile.h's BILLS_EXTENSION_LIMIT, a static const with
     its own copy: the original reads the shared 1.0f eight times (ch17's count on #273);
   - MIN(1.0f, x) for both forces, the original's `fld 1.0; fcomp st(1)` (Android: MIN(x, 1.0f));
   - the bike arm sets pCar = NULL ahead of pBike (`xor ebx, ebx` then the store). */
void CPed::MakeTyresMuddySectorList(CPtrList &list)
{
    CPtrNode *pNode = list.GetHeadPtr();
    CEntity *pEntity;
    CVehicle *pVehicle;
    CAutomobile *pCar = NULL;
    CBike *pBike = NULL;
    CVector WheelOffset, WheelOffsetXFormed;
    Int32 i;
    float DistSqr;

    while (pNode)
    {
        pEntity = (CEntity *)pNode->GetPtr();
        pVehicle = (CVehicle *)pEntity;
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (ABS(GetPosition().x - pVehicle->GetPosition().x) < 10.0f &&
                ABS(GetPosition().y - pVehicle->GetPosition().y) < 10.0f)
            {
                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    pCar = (CAutomobile *)pEntity;
                    pBike = NULL;
                }
                else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                {
                    pCar = NULL;
                    pBike = (CBike *)pEntity;
                }

                if (pVehicle->m_vecMoveSpeed.x * pVehicle->m_vecMoveSpeed.x +
                        pVehicle->m_vecMoveSpeed.y * pVehicle->m_vecMoveSpeed.y >
                    0.05f)
                {
                    if (pCar)
                    {
                        for (i = 0; i < MAX_WHEELS; i++)
                        {
                            if (!pCar->bWheelBloody[i])
                            {
                                if (pCar->m_aWheelRatios[i] < 1.0f)
                                {
                                    switch (i)
                                    {
                                    case FRONT_LEFT_WHEEL:
                                        WheelOffset = CVector(
                                            -CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                        break;
                                    case REAR_LEFT_WHEEL:
                                        WheelOffset = CVector(
                                            -CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                        break;
                                    case FRONT_RIGHT_WHEEL:
                                        WheelOffset = CVector(
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().y, 0.0f);
                                        break;
                                    case REAR_RIGHT_WHEEL:
                                        WheelOffset = CVector(
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMax().x,
                                            CModelInfo::GetColModel(pCar->GetModelIndex()).GetBoundBoxMin().y, 0.0f);
                                        break;
                                    }

                                    WheelOffsetXFormed = pCar->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) *
                                                      (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) *
                                                      (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            if (CLocalisation::Blood())
                                            {
                                                pCar->bWheelBloody[i] = true;
                                                pCar->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER,
                                                                                         0.0f);
                                            }

                                            if (pCar->m_fMass > 500.0f)
                                            {
                                                pCar->ApplyMoveForce(0.0f, 0.0f, MIN(1.0f, m_fMass / 1000.0f) * 50.0f);
                                                pCar->ApplyTurnForce(0.0f, 0.0f,
                                                                     MIN(1.0f, m_fTurnMass / 2000.0f) * 50.0f,
                                                                     WheelOffsetXFormed.x - pCar->GetPosition().x,
                                                                     WheelOffsetXFormed.y - pCar->GetPosition().y,
                                                                     WheelOffsetXFormed.z - pCar->GetPosition().z);

                                                if (pCar == FindPlayerVehicle())
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (pBike)
                    {
                        for (i = 0; i < 2; i++)
                        {
                            if (!pBike->bWheelBloody[i])
                            {
                                if (pBike->m_aWheelRatios[i * 2] < 1.0f)
                                {
                                    switch (i)
                                    {
                                    case 0:
                                        WheelOffset = CVector(
                                            0.0f,
                                            CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMax().y * 0.8f,
                                            0.0f);
                                        break;
                                    case 1:
                                        WheelOffset = CVector(
                                            0.0f,
                                            CModelInfo::GetColModel(pBike->GetModelIndex()).GetBoundBoxMin().y * 0.8f,
                                            0.0f);
                                        break;
                                    }

                                    WheelOffsetXFormed = pBike->GetMatrix() * WheelOffset;

                                    if (ABS(WheelOffsetXFormed.z - GetPosition().z) < 2.0f)
                                    {
                                        DistSqr = (WheelOffsetXFormed.x - GetPosition().x) *
                                                      (WheelOffsetXFormed.x - GetPosition().x) +
                                                  (WheelOffsetXFormed.y - GetPosition().y) *
                                                      (WheelOffsetXFormed.y - GetPosition().y);
                                        if (DistSqr < 1.0f)
                                        {
                                            if (CLocalisation::Blood())
                                            {
                                                pBike->bWheelBloody[i] = true;
                                                pBike->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_DRIVE_OVER,
                                                                                          0.0f);
                                            }

                                            if (pBike->m_fMass > 100.0f)
                                            {
                                                pBike->ApplyMoveForce(0.0f, 0.0f, 10.0f);
                                                pBike->ApplyTurnForce(0.0f, 0.0f, 10.0f,
                                                                      WheelOffsetXFormed.x - pBike->GetPosition().x,
                                                                      WheelOffsetXFormed.y - pBike->GetPosition().y,
                                                                      WheelOffsetXFormed.z - pBike->GetPosition().z);

                                                if (pBike == FindPlayerVehicle())
                                                    CPad::GetPad(0)->StartShake(300, 70, 0);
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// the doors stay open for at least 1 s (nStatus non-zero: already open for 500 ms) and swing shut over the timer's last
// 500 ms; m_nGettingInFlags' 1 and 4 are TaskCarUtils.h's CAR_DOOR_FLAG_LF and CAR_DOOR_FLAG_RF
void CAutomobile::SetBusDoorTimer(uint32 nTime, uint8 nStatus)
{
    if (nTime < 1000)
        nTime = 1000;

    if (nStatus == 0)
        m_nBusDoorStart = CTimer::GetTimeInMilliseconds();
    else
        m_nBusDoorStart = CTimer::GetTimeInMilliseconds() - 500;

    m_nBusDoorTimer = m_nBusDoorStart + nTime;
}

void CAutomobile::ProcessAutoBusDoors()
{
    // A fix of PC's own (#4427, wrapA). PC compares the doors' end with the clock as plain numbers
    // (`m_nBusDoorTimer > GetTimeInMilliseconds()`, `GetTimeInMilliseconds() > m_nBusDoorTimer - 500`), so doors open
    // when the clock wrapped at 2^32 ms (49.7 days, which a save carries on) stayed as they were until a stop set
    // them again, and doors opened in the second before it shut at once. Those are now signed differences while the
    // doors run (m_nBusDoorStart set), and PC's own tests otherwise: the timer doubles as the gear change's countdown,
    // a small number, in other cars
    if (m_nBusDoorStart != 0 ? CTimer::IsAhead(m_nBusDoorTimer)
                             : m_nBusDoorTimer > CTimer::GetTimeInMilliseconds())
    {
        float fRatioOpen;

        if (m_nBusDoorTimer > 0 &&
            (m_nBusDoorStart != 0 ? CTimer::HasPassed(m_nBusDoorTimer - 500)
                                  : CTimer::GetTimeInMilliseconds() > m_nBusDoorTimer - 500))
        {
            if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & 1))
            {
                if (!IsDoorClosed(FRONT_LEFT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() - m_nBusDoorTimer + 500) / 500.0f;
                else
                {
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                    fRatioOpen = 0.0f;
                }

                OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, fRatioOpen, true);
            }

            if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & 4))
            {
                if (!IsDoorClosed(FRONT_RIGHT_DOOR))
                    fRatioOpen = 1.0f - (CTimer::GetTimeInMilliseconds() - m_nBusDoorTimer + 500) / 500.0f;
                else
                {
                    m_nBusDoorTimer = CTimer::GetTimeInMilliseconds();
                    fRatioOpen = 0.0f;
                }

                OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, fRatioOpen, true);
            }
        }
    }
    else
    {
        if (m_nBusDoorStart)
        {
            if (!IsDoorMissing(FRONT_LEFT_DOOR) && !(m_nGettingInFlags & 1))
                OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);
            if (!IsDoorMissing(FRONT_RIGHT_DOOR) && !(m_nGettingInFlags & 4))
                OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

            m_nBusDoorStart = 0;
            m_nBusDoorTimer = 0;
        }
    }
}

void CAutomobile::TankControl()
{
    if (GetModelIndex() == MODEL_RCTIGER && GetStatus() == STATUS_PLAYER_REMOTE)
    {
        if (CPad::GetPad(0)->CarGunJustDown() &&
            // PC: `GetTimeInMilliseconds() > TimeOfLastShotFired + TIGER_GUNFIRE_RATE`, which after the clock's wrap at
            // 2^32 ms (49.7 days) kept an RC Tiger that fired before it from firing until the clock came back round
            // (#4427, wrapA; FireFixedMachineGuns' reload stores a time ahead of the clock): the signed difference, and
            // PC's own test for 0, a new vehicle's
            (TimeOfLastShotFired == 0
                 ? CTimer::GetTimeInMilliseconds() > TIGER_GUNFIRE_RATE
                 : CTimer::GetTimeSince(TimeOfLastShotFired) > (Int32)TIGER_GUNFIRE_RATE))
        {
            CWeapon tempWeapon(WEAPONTYPE_MINIGUN, 5000);  // the ammo, as FirePlaneGuns' guns
            CVector vecFirePos = TIGER_GUN_POS;
            vecFirePos = GetMatrix() * vecFirePos + m_vecMoveSpeed * CTimer::GetTimeStep();

            tempWeapon.FireInstantHit(this, &vecFirePos, &vecFirePos, NULL, NULL, NULL, false, true);
            tempWeapon.AddGunshell(this, vecFirePos, CVector2D(0.0f, 0.1f), 0.025f);

            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_MINIGUN, this);

            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();
        }
    }
    else if (GetStatus() == STATUS_PLAYER && GetModelIndex() == MODEL_RHINO &&
             CGameLogic::GameState == CGameLogic::GAMESTATE_PLAYING)  // rhino
    {
        if (pDriver && pDriver->IsPlayer())
        {
            CPad *pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();
            if (pPad == NULL)
                return;

            float OldGunOrientation = GunOrientation;
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAM_ON_A_STRING)
            {
                CVector vecForward = TheCamera.Cams[TheCamera.ActiveCam].Front;
                vecForward = Multiply3x3(vecForward, GetMatrix());

                float fDesGunOrientation = CMaths::ATan2(-vecForward.x, vecForward.y);
                float fDesGunElevation = CMaths::ATan2(vecForward.z, vecForward.Magnitude2D()) + TANK_GUN_ELEVATION;

                if (fDesGunOrientation > GunOrientation + PI)
                    fDesGunOrientation -= TWOPI;
                else if (fDesGunOrientation < GunOrientation - PI)
                    fDesGunOrientation += TWOPI;

                float fMove = fDesGunOrientation - GunOrientation;
                if (fMove > TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation += TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ROTATE_RATE * CTimer::GetTimeStep())
                    GunOrientation -= TANK_ROTATE_RATE * CTimer::GetTimeStep();
                else
                    GunOrientation = fDesGunOrientation;

                fMove = fDesGunElevation - GunElevation;
                if (fMove > TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else if (fMove < -TANK_ELEVATE_RATE * CTimer::GetTimeStep())
                    GunElevation -= TANK_ELEVATE_RATE * CTimer::GetTimeStep();
                else
                    GunElevation = fDesGunElevation;
            }
            else
            {
                GunOrientation +=
                    -TANK_ROTATE_RATE * CTimer::GetTimeStep() * pPad->GetCarGunLeftRight() / PAD_STICK_RANGE;
                GunElevation += TANK_ELEVATE_RATE * CTimer::GetTimeStep() *
                                pPad->GetCarGunUpDown() / PAD_STICK_RANGE;
            }

            if (GunOrientation < -PI)
                GunOrientation += TWOPI;
            else if (GunOrientation > PI)
                GunOrientation -= TWOPI;

            if (GunElevation > TANK_ELEVATE_MAX)
                GunElevation = TANK_ELEVATE_MAX;
            else if (GunOrientation > HALFPI || GunOrientation < -HALFPI)
            {
                float fSmoothRearMin = TANK_ELEVATE_MIN - (TANK_ELEVATE_MIN_REVERSE - TANK_ELEVATE_MIN) *
                                                              CMaths::Max(-1.0f, CMaths::Cos(GunOrientation) * 1.3f);
                if (GunElevation < fSmoothRearMin)
                    GunElevation = fSmoothRearMin;
            }
            else if (GunElevation < TANK_ELEVATE_MIN)
                GunElevation = TANK_ELEVATE_MIN;

            if (pPad->CarGunJustDown())
            {
                // PC: `GetTimeInMilliseconds() > LastTimeBigGunFired + TANK_GUN_RELOAD_TIME`, so after the clock's
                // wrap at 2^32 ms (49.7 days, which a save carries on) the player's Rhino couldn't fire once it had
                // before it, until the clock came back round (#4427, wrapA). The time since the last shell (only ever
                // stored as the clock's time) is the unsigned difference, the same below the wrap
                if (CTimer::GetTimeInMilliseconds() - CWorld::Players[CWorld::PlayerInFocus].LastTimeBigGunFired >
                    TANK_GUN_RELOAD_TIME)
                {
                    CWorld::Players[CWorld::PlayerInFocus].LastTimeBigGunFired = CTimer::GetTimeInMilliseconds();

                    CVector ShotVector(CMaths::Sin(-GunOrientation), CMaths::Cos(GunOrientation),
                                       CMaths::Sin(GunElevation));
                    ShotVector = Multiply3x3(GetMatrix(), ShotVector);

                    CVector ShotOrigin;
                    CVector Offset;
                    if (m_aCarNodes[CAR_MISC_C])
                    {
                        ShotOrigin = RwFrameGetLTM(m_aCarNodes[CAR_MISC_C])->pos;

                        Offset = ShotOrigin - GetPosition();
                        Offset = GetSpeed(Offset);
                        ShotOrigin += Offset * CTimer::GetTimeStep();
                    }
                    else
                    {
                        const float sinx = CMaths::Sin(GunOrientation);
                        const float cosx = CMaths::Cos(GunOrientation);
                        Offset.x = cosx * vecTURBAR.x - sinx * vecTURBAR.y;
                        Offset.y = sinx * vecTURBAR.x + cosx * vecTURBAR.y;
                        Offset.z = vecTURBAR.z - 1.0f;
                        Offset += vecTURRET_CENTRE;
                        // the original's bug: this ShotOrigin hides the outer one, which stays unset
                        CVector ShotOrigin = GetMatrix() * Offset;
                    }

                    Offset = ShotOrigin - GetPosition();
                    ApplyForce(TANK_RECOIL_FORCE_MULT * m_fMass * ShotVector, Offset, true);

                    CVector ShotTarget = ShotOrigin + ShotVector * 60.0f;

                    CWeapon::DoTankDoomAiming(this, pDriver, &ShotOrigin, &ShotTarget);

                    CColPoint colPoint;
                    CEntity *pHitEntity = NULL;
                    CWorld::pIgnoreEntity = this;
                    CWorld::ProcessLineOfSight(ShotOrigin, ShotTarget, colPoint, pHitEntity, true, true, true, true,
                                               true, true, false, false);
                    CWorld::pIgnoreEntity = NULL;

                    // one AddExplosion per branch: the original's call has line 0 (two calls merged by sinking), and
                    // with a single call after the if its argument loads pair into an ldrd
                    if (pHitEntity)
                    {
                        ShotTarget = colPoint.GetPosition();
                        ShotTarget -= (ShotTarget - ShotOrigin) * 0.04f;
                        CExplosion::AddExplosion(NULL, FindPlayerPed(), EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true,
                                                 -1.0f, false);
                    }
                    else
                    {
                        CExplosion::AddExplosion(NULL, FindPlayerPed(), EXP_TYPE_TANK_GRENADE, ShotTarget, 0, true,
                                                 -1.0f, false);
                    }

                    CVector fireDir = ShotTarget - ShotOrigin;
                    g_fx.TriggerTankFire(ShotOrigin, fireDir);
                }
            }
        }
    }
}

void CAutomobile::BlowUpCarsInPath()
{
    Int32 Collision;

    if (m_vecMoveSpeed.Magnitude() > 0.1f && m_nAutomobileFlags.bTankExplodesCars)
    {
        for (Collision = 0; Collision < m_nNoOfCollisionRecords; Collision++)
        {
            if (m_aCollisionRecordPtrs[Collision])
            {
                if (m_aCollisionRecordPtrs[Collision]->GetIsTypeVehicle())
                {
                    if (m_aCollisionRecordPtrs[Collision]->GetModelIndex() != MODEL_RHINO)
                    {
                        if (!((CVehicle *)m_aCollisionRecordPtrs[Collision])->m_nPhysicalFlags.bRenderScorched)
                        {
                            if (this == FindPlayerVehicle())
                                CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, m_aCollisionRecordPtrs[Collision],
                                                    FindPlayerPed());

                            ((CVehicle *)m_aCollisionRecordPtrs[Collision])->BlowUpCar(this, false);
                        }
                    }
                }
            }
        }
    }
}

void CAutomobile::BoostJumpControl()
{
    if (pDriver && pDriver->IsPlayer() && ((CPlayerPed *)pDriver)->GetPadFromPlayer() &&
        ((CPlayerPed *)pDriver)->GetPadFromPlayer()->HornJustDown())
    {
        // [0] four times
        if (m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
            m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
            m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
            m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT)
        {
            ApplyMoveForce(m_fMass * 0.15f * CVector(0.0f, 0.0f, 1.0f));
            ApplyTurnForce(m_fTurnMass * 0.01f * GetMatrix().GetUp(), 1.0f * GetMatrix().GetForward());
        }
    }
}

void CAutomobile::DoNitroEffect(float keyframeTime)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CVector exhaustPos = pModelInfo->GetPosnOnVehicle(VEHICLE_EXHAUST_POSN);
    CVector exhaustPos2;
    bool8 inWater1 = false;
    bool8 inWater2 = false;

    if (m_nPhysicalFlags.bForceFullWaterCheck)
    {
        CVector exhaustPosWld = GetMatrix() * exhaustPos;
        float waterLevel;
        if (CWaterLevel::GetWaterLevel(exhaustPosWld.x, exhaustPosWld.y, exhaustPosWld.z, &waterLevel, true, NULL))
        {
            if (waterLevel >= exhaustPosWld.z)
                inWater1 = true;
        }
    }

    if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
    {
        exhaustPos2 = exhaustPos;
        exhaustPos2.x *= -1.0f;

        if (m_nPhysicalFlags.bForceFullWaterCheck)
        {
            CVector exhaustPos2Wld = GetMatrix() * exhaustPos2;
            float waterLevel;
            if (CWaterLevel::GetWaterLevel(exhaustPos2Wld.x, exhaustPos2Wld.y, exhaustPos2Wld.z, &waterLevel, true,
                                           NULL))
            {
                if (waterLevel >= exhaustPos2Wld.z)
                    inWater2 = true;
            }
        }
    }

    RwMatrix *pParentMat = GetRwMatrix();

    if (m_pFxSysNitro1 == NULL && !inWater1 && pParentMat)
    {
        m_pFxSysNitro1 = g_fxMan.CreateFxSystem("nitro", &exhaustPos, pParentMat, true);
        if (m_pFxSysNitro1)
        {
            m_pFxSysNitro1->SetLocalParticles(true);
            m_pFxSysNitro1->Play();
        }
    }
    else if (m_pFxSysNitro1)
    {
        m_pFxSysNitro1->SetConstTime(true, CMaths::Abs(keyframeTime));

        if (m_pFxSysNitro1->GetPlayStatus() == 0 && inWater1)
            m_pFxSysNitro1->Stop();
        else if (m_pFxSysNitro1->GetPlayStatus() == 1 && !inWater1)
            m_pFxSysNitro1->Play();
    }

    if (pHandling->mFlags & MF_DOUBLE_EXHAUST)
    {
        if (m_pFxSysNitro2 == NULL && !inWater1 && pParentMat)
        {
            m_pFxSysNitro2 = g_fxMan.CreateFxSystem("nitro", &exhaustPos2, pParentMat, true);
            if (m_pFxSysNitro2)
            {
                m_pFxSysNitro2->SetLocalParticles(true);
                m_pFxSysNitro2->Play();
            }
        }
        else if (m_pFxSysNitro2)
        {
            m_pFxSysNitro2->SetConstTime(true, CMaths::Abs(keyframeTime));

            if (m_pFxSysNitro2->GetPlayStatus() == 0 && inWater2)
                m_pFxSysNitro2->Stop();
            else if (m_pFxSysNitro2->GetPlayStatus() == 1 && !inWater2)
                m_pFxSysNitro2->Play();
        }
    }
}

void CAutomobile::StopNitroEffect()
{
    if (m_pFxSysNitro1)
    {
        m_pFxSysNitro1->Kill();
        m_pFxSysNitro1 = NULL;
    }
    if (m_pFxSysNitro2)
    {
        m_pFxSysNitro2->Kill();
        m_pFxSysNitro2 = NULL;
    }
}

void CAutomobile::NitrousControl(int8 nGiveBoosts)
{
    CPad *pPad = NULL;
    if (GetStatus() == STATUS_PLAYER && pDriver->IsPlayer())
        pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer();

    bool8 killNitroEffect = false;

    if (nGiveBoosts > 0)
    {
        hFlagsLocal |= HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = nGiveBoosts;
        killNitroEffect = true;
    }
    else if (nGiveBoosts < 0)
    {
        hFlagsLocal &= ~HF_NOS_INSTALLED;
        m_fTyreTemp = 1.0f;
        m_nNitroBoosts = 0;
        killNitroEffect = true;
    }
    else if (m_fTyreTemp == 1.0f && m_nNitroBoosts > 0)
    {
        if (GetStatus() == STATUS_PHYSICS || (pPad && pPad->GetCarGunFired() && !pPad->GetLookLeft() &&
                                              !pPad->GetLookRight() && !pPad->GetLookBehindForCar()))
        {
            m_fTyreTemp = -0.000001f;
            if (m_nNitroBoosts < NITRO_INFINITE_BOOSTS)
                m_nNitroBoosts--;
        }
        killNitroEffect = true;
    }
    else if (m_fTyreTemp < 0.0)
    {
        m_fTyreTemp -= CTimer::GetTimeStep() * NOS_USE_RATE;

        if (m_fTyreTemp < -1.0f)
        {
            m_fTyreTemp = 0.000001f;

            if (m_nNitroBoosts == 0)
            {
                hFlagsLocal &= ~HF_NOS_INSTALLED;
                RemoveUpgrade(VEH_UPGRADE_NITRO);
                m_fTyreTemp = 1.0f;
            }
        }

        if (m_fGasPedal > 0.0f)
        {
            float keyTime = (CMaths::Abs(m_fGasPedal) * 0.5f) + 0.5f;
            DoNitroEffect(keyTime);
        }
        else
        {
            DoNitroEffect(0.5f);
        }
    }
    else
    {
        // Fix from SilentPatch (MIT, by Silent; by Wesser): reversing counts as no throttle. The gas pedal is negative
        // in reverse, so PC's 1 - m_fGasPedal went up to 2 and the nitrous recharged up to twice as fast backwards
        float fCooling = CMaths::Max(0.25f, 1.0f - CMaths::Max(0.0f, m_fGasPedal));
        m_fTyreTemp += CTimer::GetTimeStep() * NOS_COOL_RATE * fCooling;
        if (m_fTyreTemp > 1.0f)
            m_fTyreTemp = 1.0f;

        DoNitroEffect((1.0f - m_fTyreTemp) * 0.5f);
    }

    if (killNitroEffect)
        StopNitroEffect();
}

void CAutomobile::TowTruckControl()
{
    if (GetStatus() != STATUS_PLAYER)
        return;

    CPad *pPad;
    if (pDriver && pDriver->IsPlayer() && (pPad = ((CPlayerPed *)pDriver)->GetPadFromPlayer()) != NULL)
    {
        if (CMaths::Abs(pPad->GetCarGunUpDown()) > 10.0f)
        {
            uint16 nMinHeight = 0;
            if (m_pVehicleBeingTowed)
                nMinHeight = TOWTRUCK_HOIST_UP_LIMIT;

            // the move's fraction carried (MovingPartStep; once, out of MAX and MIN, which read their arguments twice)
            if (pPad->GetCarGunUpDown() > 0.0f)
            {
                int16 nMove = MovingPartStep(pPad->GetCarGunUpDown() * TOWTRUCK_HOIST_SPEED_UP);
                m_nSuspensionHydraulics = MAX(nMinHeight, m_nSuspensionHydraulics - nMove);
            }
            else if (m_nSuspensionHydraulics < TOWTRUCK_HOIST_DOWN_LIMIT)
            {
                int16 nMove = MovingPartStep(pPad->GetCarGunUpDown() * TOWTRUCK_HOIST_SPEED_DOWN);
                m_nSuspensionHydraulics = MIN(TOWTRUCK_HOIST_DOWN_LIMIT, m_nSuspensionHydraulics - nMove);
            }
        }

        if (m_nSuspensionHydraulics == TOWTRUCK_HOIST_DOWN_LIMIT && m_pVehicleBeingTowed == NULL)
        {
            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (GetTowBarPos(vecTowBarPos, false, this))
            {
                CEntity *ppResults[TOWTRUCK_PICKUP_MAX_FOUND];
                CEntity *pFoundEntity;  // unused: the DWARF has it with no location
                int16 nNum, i;
                CWorld::FindObjectsInRange(vecTowBarPos, 10.0f, true, &nNum, TOWTRUCK_PICKUP_MAX_FOUND, ppResults,
                                           false, true, false, false, false);

                CVehicle *pVehicle;
                for (i = 0; i < nNum; i++)
                {
                    pVehicle = (CVehicle *)ppResults[i];
                    if (pVehicle != this && pVehicle->GetTowHitchPos(vecTowHitchPos, true, this) &&
                        !pVehicle->m_nVehicleFlags.bIsLocked)
                    {
                        CVector vecDiff = vecTowHitchPos - vecTowBarPos;
                        if (vecDiff.Magnitude2D() < TOWTRUCK_PICKUP_LIMIT_XY && CMaths::Abs(vecDiff.z) < TOWTRUCK_PICKUP_LIMIT_Z)
                        {
                            pVehicle->SetTowLink(this, false);
                            m_nSuspensionHydraulics -= 100;
                            return;
                        }
                    }
                }
            }
        }
    }
}

bool CAutomobile::GetTowHitchPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (bGenericPosOk)
    {
        vecResult.x = 0.0f;
        vecResult.y = CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMax.y - 0.5f;
        vecResult.z = 0.5f - m_fHeightAboveRoad;

        vecResult = GetMatrix() * vecResult;
        return true;
    }

    return false;
}

bool CAutomobile::GetTowBarPos(CVector &vecResult, bool bGenericPosOk, CVehicle *pVeh)
{
    if (GetModelIndex() == MODEL_TOWTRUCK || GetModelIndex() == MODEL_TRACTOR)  // towtruck, tractor
    {
        float fOffsetY = TOWTRUCK_OFFSET_Y;
        if (GetModelIndex() == MODEL_TRACTOR)
        {
            if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER && pVeh->GetModelIndex() != MODEL_FARMTR1)
                return false;
            fOffsetY = TRACTOR_OFFSET_Y;
        }
        else if (pVeh && pVeh->GetVehicleType() == VEHICLE_TYPE_TRAILER)
            return false;

        vecResult.x = 0.0f;
        vecResult.y = fOffsetY + CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
        vecResult.z = TRACTOR_OFFSET_Z * (1.0f - (float)m_nSuspensionHydraulics / (float)TOWTRUCK_HOIST_DOWN_LIMIT) + 0.5f -
                      m_fHeightAboveRoad;
        vecResult = GetMatrix() * vecResult;
        return true;
    }
    else
    {
        bool bUseMiscA = false;
        if (GetModelIndex() == MODEL_PETRO || GetModelIndex() == MODEL_RDTRAIN || GetModelIndex() == MODEL_LINERUN || GetModelIndex() == MODEL_ARTICT3)
            bUseMiscA = true;
        else if (GetModelIndex() == MODEL_UTILITY && pVeh && pVeh->GetModelIndex() == MODEL_UTILTR1)
            bUseMiscA = true;
        else if (GetModelIndex() == MODEL_BAGGAGE || GetModelIndex() == MODEL_TUG || GetModelIndex() == MODEL_BAGBOXA || GetModelIndex() == MODEL_BAGBOXB)
        {
            if (pVeh && (pVeh->GetModelIndex() == MODEL_BAGBOXA || pVeh->GetModelIndex() == MODEL_BAGBOXB || pVeh->GetModelIndex() == MODEL_TUGSTAIR))
                bUseMiscA = true;
        }

        // Fix from SilentPatch (MIT, by Silent): the Tug's tow bar is its CAR_MISC_B, as its model has no misc_a, so
        // a vehicle with no CAR_MISC_A tows from its CAR_MISC_B. For the baggage trailers and the stairs PC's Tug had
        // no tow bar when a trailer looked for one (CTrailer::ScanForTowLink), and the generic one behind its bounding
        // box once linked
        RwFrame *pTowBar = m_aCarNodes[CAR_MISC_A] ? m_aCarNodes[CAR_MISC_A] : m_aCarNodes[CAR_MISC_B];
        if (bUseMiscA && pTowBar)
        {
            vecResult = RwFrameGetLTM(pTowBar)->pos;
            return true;
        }

        if (bGenericPosOk)
        {
            vecResult.x = 0.0f;
            vecResult.y = CAR_TOWBAR_OFFSET_Y + CModelInfo::GetColModel(GetModelIndex()).GetBoundBox().m_vecMin.y;
            vecResult.z = 0.5f - m_fHeightAboveRoad;
            vecResult = GetMatrix() * vecResult;
            return true;
        }
    }

    return false;
}

bool CAutomobile::SetTowLink(CVehicle *pTractor, bool bWarpPosition)
{
    if (pTractor == NULL || m_pTowingVehicle)
        return false;

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_ABANDONED ||
        GetStatus() == STATUS_SIMPLE)
    {
        if (GetStatus() == STATUS_SIMPLE)
            CCarCtrl::SwitchVehicleToRealPhysics(this);

        SetStatus(STATUS_TRAILER);
        m_pTowingVehicle = pTractor;
        REGREF(pTractor, (CEntity **)&m_pTowingVehicle);

        pTractor->m_pVehicleBeingTowed = this;
        RegisterReference((CEntity **)&pTractor->m_pVehicleBeingTowed);

        RemoveFromMovingList();
        m_pTowingVehicle->RemoveFromMovingList();

        AddToMovingList();
        m_pTowingVehicle->AddToMovingList();

        if (bWarpPosition)
        {
            CVector vecTowBarPos(0.0f, 0.0f, 0.0f), vecTowHitchPos(0.0f, 0.0f, 0.0f);

            if (pTractor->GetModelIndex() == MODEL_TOWTRUCK || pTractor->GetModelIndex() == MODEL_TRACTOR)
                ((CAutomobile *)m_pTowingVehicle)->m_nSuspensionHydraulics = TOWTRUCK_HOIST_UP_LIMIT;

            SetHeading(pTractor->GetHeading());

            if (!GetTowHitchPos(vecTowHitchPos, true, this))
                return false;

            if (!pTractor->GetTowBarPos(vecTowBarPos, true, this))
                return false;

            vecTowHitchPos -= GetPosition();
            SetPosition(vecTowBarPos - vecTowHitchPos);

            PlaceOnRoadProperly();
        }
        else
        {
            UpdateTrailerLink(true, false);
        }

        return true;
    }

    return false;
}

bool CAutomobile::BreakTowLink()
{
    if (m_pTowingVehicle)
    {
        if (m_pTowingVehicle->m_pVehicleBeingTowed)
        {
            m_pTowingVehicle->m_pVehicleBeingTowed->CleanUpOldReference(
                (CEntity **)&m_pTowingVehicle->m_pVehicleBeingTowed);
            m_pTowingVehicle->m_pVehicleBeingTowed = NULL;
        }
        m_pTowingVehicle->CleanUpOldReference((CEntity **)&m_pTowingVehicle);
        m_pTowingVehicle = NULL;
    }

    if (GetStatus() == STATUS_TRAILER || GetStatus() == STATUS_SIMPLE_TRAILER)
    {
        if (pDriver)
        {
            if (pDriver->IsPlayer())
                SetStatus(STATUS_PLAYER);
            else
                SetStatus(STATUS_PHYSICS);
        }
        else if (m_nHealth < 1.0f)
            SetStatus(STATUS_WRECKED);
        else
            SetStatus(STATUS_ABANDONED);

        return true;
    }

    return false;
}

// Each second test has Android's two bodies (gcols: libGTASA's line table has them at line 0, merged by clang), with
// bHeightFound set after the if/else rather than in the else: the two bodies are then the same and both compilers
// merge them, the else's copy loading the new height itself where the Abs test's keeps it on the x87 stack. Steam's
// VC10 build showed it (steamw, 2026-11-14): with one `!bHeightFound || ...` body VC10 hoisted that load above the
// bHeightFound test, where Steam loads it on each path. Earlier drafts' notes (#2386, #2420 and before) are obsolete.
void CAutomobile::PlaceOnRoadProperly()
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector Up;
    bool bHeightFound;
    float HeightFound;
    CVehicleModelInfo *pModelInfo;  // unused: the DWARF has it with no location
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    float CarLengthFront = pColData->m_pLineArray[FRONT_LEFT_WHEEL].m_vecStart.y;
    float CarLengthRear = -pColData->m_pLineArray[REAR_RIGHT_WHEEL].m_vecStart.y;

    // front wheels
    VecAlongLength = GetMatrix().GetForward();

    RearPoint.x = GetPosition().x - CarLengthRear * VecAlongLength.x;
    RearPoint.y = GetPosition().y - CarLengthRear * VecAlongLength.y;

    FrontPoint.x = GetPosition().x + CarLengthFront * VecAlongLength.x;
    FrontPoint.y = GetPosition().y + CarLengthFront * VecAlongLength.y;

    FrontPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(FrontPoint, FrontPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(FrontPoint.z - HeightFound) > CMaths::Abs(FrontPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;
                pEntityWeAreOnForVisibilityCheck = TestEntity;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            HeightFound = TestColPoint.GetPosition().z;
            pEntityWeAreOnForVisibilityCheck = TestEntity;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
        bHeightFound = true;
    }

    if (bHeightFound)
    {
        FrontPoint.z = HeightFound;
        StoredCollPolys[0].lighting = TestColPoint.GetLightingB();
    }

    // rear wheels
    RearPoint.z = GetPosition().z;

    bHeightFound = false;
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z + 5.0f, TestColPoint, TestEntity, true, false, false, false,
                                    false, false, NULL))
    {
        bHeightFound = true;
        HeightFound = TestColPoint.GetPosition().z;
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    if (CWorld::ProcessVerticalLine(RearPoint, RearPoint.z - 5.0f, TestColPoint, TestEntity, true, false, false, false,
                                    false, false, NULL))
    {
        if (bHeightFound)
        {
            if (CMaths::Abs(RearPoint.z - HeightFound) > CMaths::Abs(RearPoint.z - TestColPoint.GetPosition().z))
            {
                HeightFound = TestColPoint.GetPosition().z;
                pEntityWeAreOnForVisibilityCheck = TestEntity;

                m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
                m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
            }
        }
        else
        {
            HeightFound = TestColPoint.GetPosition().z;
            pEntityWeAreOnForVisibilityCheck = TestEntity;

            m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
            m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
        }
        bHeightFound = true;
    }

    if (bHeightFound)
    {
        RearPoint.z = HeightFound;
        StoredCollPolys[1].lighting = TestColPoint.GetLightingB();
    }

    FrontPoint.z += GetHeightAboveRoad();
    RearPoint.z += GetRearHeightAboveRoad();

    // set the matrix
    GetMatrix().GetRight().x = (FrontPoint.y - RearPoint.y) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().y = -(FrontPoint.x - RearPoint.x) / (CarLengthFront + CarLengthRear);
    GetMatrix().GetRight().z = 0.0f;

    CVector FrontVec = FrontPoint - RearPoint;
    FrontVec.Normalise();
    GetMatrix().GetForward().x = FrontVec.x;
    GetMatrix().GetForward().y = FrontVec.y;
    GetMatrix().GetForward().z = FrontVec.z;

    Up = CrossProduct(GetMatrix().GetRight(), GetMatrix().GetForward());
    GetMatrix().GetUp().x = Up.x;
    GetMatrix().GetUp().y = Up.y;
    GetMatrix().GetUp().z = Up.z;

    ResultCoors = (FrontPoint * CarLengthRear + RearPoint * CarLengthFront) / (CarLengthFront + CarLengthRear);
    SetPosition(ResultCoors);

    if (GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        ((CPlane *)this)->m_TakeOffDirection =
            CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);
    }
}

CPed *CAutomobile::KnockPedOutCar(eWeaponType nHitType, uint16 nDoor, CPed *pPed)
{
    return pPed;
}

void CAutomobile::PopBoot()
{
    switch (Damage.GetDoorStatus(BOOT))
    {
    case DT_DOOR_INTACT:
    case DT_DOOR_BASHED:
    {
        Door[BOOT].m_fAngle = Door[BOOT].m_fOpenAngle;

        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[CAR_BOOT]), false);
        CVector posn = matrix.GetTranslate();
        float orien[3] = {0.0f, 0.0f, 0.0f};

        orien[Door[BOOT].RetAxes()] = Door[BOOT].RetDoorAngle();

        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
        break;
    }
    }
}

void CAutomobile::PopBootUsingPhysics()
{
    switch (Damage.GetDoorStatus(BOOT))
    {
    case DT_DOOR_INTACT:
        Damage.SetDoorStatus(BOOT, DT_DOOR_SWINGING_FREE);
    case DT_DOOR_BASHED:
        Damage.SetDoorStatus(BOOT, DT_DOOR_BASHED_AND_SWINGING_FREE);
        break;
    }

    Door[BOOT].m_fAngVel = -2.0f;
}

void CAutomobile::CloseBoot()
{
    Door[BOOT].m_fAngle = Door[BOOT].m_fClosedAngle;

    CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[CAR_BOOT]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};

    orien[Door[BOOT].RetAxes()] = Door[BOOT].RetDoorAngle();

    matrix.SetRotate(orien[0], orien[1], orien[2]);
    matrix.Translate(posn);
    matrix.UpdateRW();
}

void CAutomobile::CloseAllDoors()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    if (!IsDoorMissing(FRONT_LEFT_DOOR))
        OpenDoor(NULL, CAR_DOOR_LF, FRONT_LEFT_DOOR, 0.0f, true);

    if (pModelInfo->GetNumberOfDoors() > 1)
    {
        if (!IsDoorMissing(FRONT_RIGHT_DOOR))
            OpenDoor(NULL, CAR_DOOR_RF, FRONT_RIGHT_DOOR, 0.0f, true);

        if (pModelInfo->GetNumberOfDoors() > 2)
        {
            if (!IsDoorMissing(REAR_LEFT_DOOR))
                OpenDoor(NULL, CAR_DOOR_LR, REAR_LEFT_DOOR, 0.0f, true);

            if (!IsDoorMissing(REAR_RIGHT_DOOR))
                OpenDoor(NULL, CAR_DOOR_RR, REAR_RIGHT_DOOR, 0.0f, true);
        }
    }
}

void CAutomobile::DoHoverSuspensionRatios()
{
    if (GetMatrix().GetUp().z < 0.3f || m_nVehicleFlags.bIsDrowning)
        return;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    CVector vecLineStartPos, vecLineEndPos;
    float fWaterLevel, fGroundLevel;

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        vecLineStartPos = GetMatrix() * pColData->m_pLineArray[i].m_vecStart;
        vecLineEndPos = GetMatrix() * pColData->m_pLineArray[i].m_vecEnd;

        if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            fGroundLevel = m_aWheelColPoints[i].GetPosition().z;
        else
            fGroundLevel = -100.0f;

        if (CWaterLevel::GetWaterLevel(vecLineEndPos.x, vecLineEndPos.y, vecLineEndPos.z, &fWaterLevel, false, NULL) &&
            fWaterLevel > fGroundLevel && fWaterLevel > vecLineEndPos.z - 1.0f)
        {
            if (fWaterLevel <= vecLineEndPos.z)
                m_aWheelRatios[i] = 0.99999f;
            else if (fWaterLevel > vecLineStartPos.z)
                m_aWheelRatios[i] = 0.0f;
            else
                m_aWheelRatios[i] = (vecLineStartPos.z - fWaterLevel) / (vecLineStartPos.z - vecLineEndPos.z);

            vecLineEndPos = vecLineStartPos + m_aWheelRatios[i] * (vecLineEndPos - vecLineStartPos);
            vecLineEndPos.z = fWaterLevel;
            m_aWheelColPoints[i].SetPosition(vecLineEndPos);
            m_aWheelColPoints[i].SetNormal(0.0f, 0.0f, 1.0f);
            m_aWheelColPoints[i].SetSurfaceTypeB(SURFACE_TYPE_WATER_SHALLOW);
        }
    }
}

void CAutomobile::DoBurstAndSoftGroundRatios()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (int32 i = 0; i < MAX_WHEELS; i++)
    {
        if (Damage.GetWheelStatus(i) == DT_WHEEL_MISSING)
        {
            m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (Damage.GetWheelStatus(i) == DT_WHEEL_BURST)
        {
            if (CGeneral::GetRandomNumberInRange(0, 98 + (uint16)(40.0f * fForwardSpeed)) < 100)
            {
                m_aWheelRatios[i] += (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * WHEEL_RATIO_BURST_MULT;
                if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                    m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
            }
        }
        else if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
                 g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) == ADHESION_GROUP_SAND &&
                 GetModelIndex() != MODEL_RHINO)
        {
            float fSinkRatio = WHEEL_RATIO_SINK_IN_SAND;
            if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA2;
            else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
                fSinkRatio = WHEEL_RATIO_SINK_IN_SAND_OA1;

            m_aWheelRatios[i] +=
                (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * fSinkRatio *
                MAX(0.4f, 1.0f - fForwardSpeed / SAND_WHEEL_BOGDOWN_LIMIT * 0.7f - CWeather::WetRoads * 0.7f);
            if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
        else if (m_aWheelRatios[i] < 1.0f && m_aWheelColPoints[i].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)
        {
            float fBumpAngle = WHEEL_RATIO_RAILTRACK_BUMP_DIST /
                               (pModelInfo->GetWheelScale(i == FRONT_LEFT_WHEEL || i == FRONT_RIGHT_WHEEL) * 0.5f);
            if (fForwardSpeed > WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED)
                fBumpAngle *= (fForwardSpeed / WHEEL_RATIO_RAILTRACK_BUMP_DIST_SPEED);

            float fWheelAngleFrac = m_aWheelPitchAngles[i] / fBumpAngle;
            fWheelAngleFrac -= CMaths::Floor(fWheelAngleFrac);

            float fNewWheelAngleFrac =
                (m_aWheelPitchAngles[i] + m_aWheelAngularVelocity[i] * CTimer::GetTimeStep()) / fBumpAngle;
            fNewWheelAngleFrac -= CMaths::Floor(fNewWheelAngleFrac);

            if ((m_aWheelAngularVelocity[i] > 0.0f && fNewWheelAngleFrac < fWheelAngleFrac) ||
                (m_aWheelAngularVelocity[i] < 0.0f && fNewWheelAngleFrac > fWheelAngleFrac))
            {
                float fWheelRatioAdd =
                    (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i] * WHEEL_RATIO_RAILTRACK_BUMP_MULT;

                m_aWheelRatios[i] = CMaths::Max(m_aWheelRatios[i] - fWheelRatioAdd, 0.2f);
            }
        }
    }
}

void CAutomobile::DoSoftGroundResistance(uint32 &nProcContFlags)
{
    if (((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
         (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
          g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB()) == ADHESION_GROUP_SAND)) &&
        GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RHINO)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();
        float fSpeedDampingMult = vecThisSpeed.MagnitudeSqr();
        if (fSpeedDampingMult > SAND_WHEEL_BOGDOWN_LIMIT * SAND_WHEEL_BOGDOWN_LIMIT)
        {
            fSpeedDampingMult = CMaths::Sqrt(fSpeedDampingMult);
            vecThisSpeed = SAND_WHEEL_BOGDOWN_LIMIT * vecThisSpeed / fSpeedDampingMult;
            fSpeedDampingMult = SAND_WHEEL_MOVERES_MULT * MAX(0.2f, 1.0f - 2.0f * fSpeedDampingMult);
        }
        else
        {
            m_nAutomobileFlags.bIsBoggedDownInSand = true;
            fSpeedDampingMult = SAND_WHEEL_MOVERES_MULT;
        }

        if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
            fSpeedDampingMult *= 0.3f;
        else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
            fSpeedDampingMult *= 0.6f;

        if (CWeather::WetRoads > 0.2f)
            fSpeedDampingMult *= 1.2f - CWeather::WetRoads;

        ApplyMoveForce(-fSpeedDampingMult * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);

        nProcContFlags |= PROCCONT_SOFT_GROUND;
    }
    else if (((m_aWheelRatios[FRONT_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                m_aWheelColPoints[FRONT_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[REAR_LEFT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                m_aWheelColPoints[REAR_LEFT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[FRONT_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                m_aWheelColPoints[FRONT_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
              (m_aWheelRatios[REAR_RIGHT_WHEEL] < BILLS_EXTENSION_LIMIT &&
                m_aWheelColPoints[REAR_RIGHT_WHEEL].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK)) &&
             GetModelIndex() != MODEL_RCBANDIT && GetModelIndex() != MODEL_RHINO)
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();

        ApplyMoveForce(-CVehicle::ms_fRailTrackResistance * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
}

/* PC's: the rhino's three passes are skipped during a replay; the hydraulics test checks its three flags one at a time,
   the geometry flag first; the hydraulic force is multiplied in both arms; the speed tests take CMaths::Abs of the
   forward speed again (an out-of-line call); the wheel ratio loops compare with BILLS_EXTENSION_LIMIT and the roll's
   tests with 1.0f (== as an integer compare) */
// the roll back onto the wheels a time step (#4956): ROLL_ONTO_WHEELS_FORCE (doubled for a car no player drives) a frame
// at PC's 25 fps, a frame being 2.0 of time step
#define ROLL_ONTO_WHEELS_PER_TIME_STEP 0.5f
void CAutomobile::ProcessSuspension()
{
    float aWheelSpringForces[MAX_WHEELS] = {0.0f, 0.0f, 0.0f, 0.0f};
    float aWheelRatios[MAX_WHEELS] = {m_aWheelRatios[FRONT_LEFT_WHEEL], m_aWheelRatios[REAR_LEFT_WHEEL],
                                      m_aWheelRatios[FRONT_RIGHT_WHEEL], m_aWheelRatios[REAR_RIGHT_WHEEL]};
    CVector aWheelSpeeds[MAX_WHEELS];
    CVector aWheelDirections[MAX_WHEELS];
    CVector aWheelOffsets[MAX_WHEELS];

    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    int32 nLoops = 1;
    bool bRealWheel = true;  // unused
    // the rhino runs the suspension three times, the second and third with its middle wheels (the rear doors' extra
    // wheel positions and collision lines 5-10, below)
    // not during a replay, on PC
    if (GetModelIndex() == MODEL_RHINO && CReplay::Mode != REPLAY_MODE_PLAYBACK)
        nLoops = 3;

    while (nLoops > 0)
    {
        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelDirections[i] = -1.0f * GetMatrix().GetUp();

            if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
            else
                aWheelOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            if (aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                float fSusBias = pHandling->fSuspensionBias;
                if (i == REAR_LEFT_WHEEL || i == REAR_RIGHT_WHEEL)
                    fSusBias = 1.0f - fSusBias;

                if ((hFlagsLocal & HF_HYDRAULICS_GEOMETRY) && (hFlagsLocal & HF_HYDRAULICS_INSTALLED) &&
                    (hFlagsLocal & HF_NPC_NEUTRAL_HANDLING) && GetStatus() == STATUS_PHYSICS)
                    fSusBias = 0.5f;

                float fSusForce = pHandling->fSuspensionForce;
                if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && CMaths::Abs(fForwardSpeed) < 0.15f)
                {
                    if (hFlagsLocal & HF_HYDRAULICS_GEOMETRY)
                        fSusForce *= LOWRIDER_HYDRAULIC_FORCE_MULT;
                    else
                        fSusForce *= HYDRAULIC_FORCE_MULT;
                }
                else if (GetModelIndex() == MODEL_VORTEX)
                {
                    fSusForce *= 1.0f + 0.25f * CMaths::Abs(((CPlane *)this)->m_fThrottleControl);
                }

                if (CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) || GetModelIndex() == MODEL_VORTEX)
                    ApplySpringCollision(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias,
                                         aWheelSpringForces[i]);
                else
                    ApplySpringCollisionAlt(fSusForce, aWheelDirections[i], aWheelOffsets[i], aWheelRatios[i], fSusBias,
                                            m_aWheelColPoints[i].GetNormal(), aWheelSpringForces[i]);
            }
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
            {
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
            }

            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelColPoints[i].GetNormal().z > 0.35f)
                aWheelDirections[i] = -m_aWheelColPoints[i].GetNormal();
        }

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float fSusDamping = pHandling->fSuspensionDamping;
            if ((hFlagsLocal & HF_HYDRAULICS_INSTALLED) && HYDRAULIC_DAMPING < fSusDamping &&
                CMaths::Abs(fForwardSpeed) < 0.15f)
                fSusDamping = HYDRAULIC_DAMPING;

            if (aWheelRatios[i] < 0.99999f && !m_nAutomobileFlags.bIsMonsterTruck)
                ApplySpringDampening(fSusDamping, aWheelSpringForces[i], aWheelDirections[i], aWheelOffsets[i],
                                     aWheelSpeeds[i]);
        }

        nLoops--;

        // the model test comes first: the line table has one row for the whole condition (the two tests were folded
        // into one branch, so the rhino test's false edges reach the loop test instead of being threaded past it)
        if (GetModelIndex() == MODEL_RHINO && nLoops > 0)
        {
            CColModel &colModel = GetColModel();
            CCollisionData *pColData = colModel.GetCollisionData();
            float fDummy1, fDummy2;
            // the lines of each side's outer road wheels, or (nLoops 1) its inner ones
            int nLineIndex[MAX_WHEELS] = {4, 7, 8, 11};

            if (nLoops == 2)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(aWheelRatios[0], fDummy1, fDummy2, aWheelRatios[1]);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(aWheelRatios[2], fDummy1, fDummy2, aWheelRatios[3]);
            }
            else if (nLoops == 1)
            {
                Door[REAR_LEFT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[0], aWheelRatios[1], fDummy2);
                Door[REAR_RIGHT_DOOR].GetExtraWheelPositions(fDummy1, aWheelRatios[2], aWheelRatios[3], fDummy2);
                nLineIndex[0] = 5;
                nLineIndex[1] = 6;
                nLineIndex[2] = 9;
                nLineIndex[3] = 10;
            }
            else
                continue;  // the original skips the wheel loop here and goes back to the loop test

            for (int i = 0; i < MAX_WHEELS; i++)
            {
                aWheelOffsets[i] = pColData->m_pLineArray[nLineIndex[i]].m_vecStart +
                                   CVector(0.0f, 0.0f, -aWheelRatios[i] * m_fLineLength[i]);
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), aWheelOffsets[i]);
                fDummy1 = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                aWheelRatios[i] = (aWheelRatios[i] - fDummy1) / (1.0f - fDummy1);
            }
        }
    }

    float fRoll = -1111.1f;  // the DWARF's location list starts with this value: "no roll"
    float fSpeedLimit = 0.02f;
    float fRollForce = ROLL_ONTO_WHEELS_FORCE;
    if (GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE)
    {
        fSpeedLimit = 0.04f;
        fRollForce *= 2.0f;
    }
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC rolls a car stuck on its
    // side back onto its wheels with a turn of ROLL_ONTO_WHEELS_FORCE a frame, so the higher the frame rate, the harder
    // it's thrown: an Infernus rolled back up at 180 degrees a second at 25 fps, 240 at 140, and at 300 fps it went on
    // over onto its roof; uncapped (1100 degrees a second) it rolled over and over. Here the roll is per time step,
    // PC's push a 25 fps frame of 2.0 of time step, so at 25 fps nothing changes
    fRollForce *= CTimer::GetTimeStep() * ROLL_ONTO_WHEELS_PER_TIME_STEP;

    // roll a car stuck on its side (only one side's wheels touching, nearly stopped) back onto its wheels
    if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f &&
        m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f &&
        (m_aWheelRatios[FRONT_RIGHT_WHEEL] < 1.0f || m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f))
    {
        fRoll = 1.0f;
    }
    else if (fForwardSpeed < fSpeedLimit && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f &&
             m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f &&
             (m_aWheelRatios[FRONT_LEFT_WHEEL] < 1.0f || m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f))
    {
        fRoll = -1.0f;
    }

    // vecTempRight is in a block of its own in the DWARF (from line 11501, 21 lines after fRollForce's): the test
    // of fRoll fits those lines, and jump threading folds it into the two tests above
    if (fRoll != -1111.1f)
    {
        CVector vecTempRight = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1985).
        // stands in for Android's `DotProduct(GetMatrix().GetRight(), vecTempRight)`, written out as an
        // inlined call's expansion (its two references in a block of their own) without the parentheses round Vector.h's
        // return: with them the rhino's wheel loop loads aWheelRatios[i] before m_fLineLength[i] in -aWheelRatios[i] *
        // m_fLineLength[i], where the original loads the member first; an unbracketed inline of its own would leave a copy
        // the original lacks. The rest is Android's text: the DWARF's bRealWheel (11352) and GetMatrix() in fForwardSpeed
        float fDot;
        {
            const CVector &v1 = GetMatrix().GetRight();
            const CVector &v2 = vecTempRight;
            fDot = v1.x * v2.x + v1.y * v2.y + v1.z * v2.z;
        }
        if (CMaths::Abs(fDot) < 0.6f)
        {
            CVector vecRollForce = fRollForce * fRoll * m_fTurnMass * GetMatrix().GetUp();
            CVector vecRollPoint =
                CModelInfo::GetBoundingBox(GetModelIndex()).GetBoundBoxMax().x * GetMatrix().GetRight();
            ApplyTurnForce(vecRollForce, vecRollPoint);
            vecRollForce =
                fRollForce * fRoll * m_fMass * CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetForward());
            ApplyMoveForce(vecRollForce);
        }
    }
}
// the burnout's turn a time step (#4956): PC's push a frame at its 25 fps, a frame being 2.0 of time step
#define BURNOUT_PUSH_PER_TIME_STEP 0.5f
// PC's is compiled without optimisation
#pragma optimize("", off)
void CAutomobile::ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector *aWheelSpeeds,
                                      CVector *aWheelOffsets, float fAdhesiveScalar, float fDriveForce,
                                      float fFrictionForce, bool bFrontWheels)
{
    bool bDriveWheels = false;
    if (bFrontWheels && mod_HandlingManager.IsFrontWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;
    else if (!bFrontWheels && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        bDriveWheels = true;

    float fTempSuspensionBias = 2.0f * pHandling->fSuspensionBias;
    if (!bFrontWheels)
        fTempSuspensionBias = 2.0f - fTempSuspensionBias;

    if (!bFrontWheels)
    {
        if (GetIsHandbrakeOn() && !(hFlagsLocal & HF_HANDBRAKE_REARWHEELSTEER))
        {
            fFrictionForce = 20000.0f;
        }
        else if (bDriveWheels && nBrakesOn)
        {
            fFrictionForce = 0.0f;
            fAdhesiveScalar = 0.0f;
            float fBurnoutRotForce = BURNOUT_STEER_MULT * m_fTurnMass * CMaths::Min(1.0f, 3000.0f / m_fTurnMass);
            // the force and the point are swapped (kept as the original has them)
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC turns a car in a
            // burnout (gas and brake held at a standstill, the steering turned) with this push a frame, not a time
            // step, so the higher the frame rate, the faster it spins on the spot: an Infernus turned 176 degrees in 4
            // s at 25 fps, 265 at 140, 512 at 300 and over 1,400 uncapped. Here the push is per time step, PC's a 25
            // fps frame (a frame of 2.0 of time step), all of it: the force and the point being swapped, the force (the
            // wheel's offset) is what's scaled, as the turn it gives also has a part the steering doesn't scale. The
            // front tyres' grip in a burnout is per time step too (ProcessWheel). At 25 fps nothing changes
            ApplyTurnForce(aWheelOffsets[nWheel1] * (CTimer::GetTimeStep() * BURNOUT_PUSH_PER_TIME_STEP),
                           m_fSteerAngle * fBurnoutRotForce * GetMatrix().GetRight());
        }
        else if (!(hFlagsLocal & HF_NOS_INSTALLED) && mod_HandlingManager.IsRearWheelDrive(pHandling->nVehicleID))
        {
            fAdhesiveScalar *= m_fTyreTemp;
        }
    }

    if (m_aWheelCounts[nWheel1] > 0.0f || m_aWheelCounts[nWheel2] > 0.0f)
    {
        float fSin, fCos;
        float fThrust, fAdhesiveLimit;
        float BRAKE_BIAS, TRACTION_BIAS;
        CVector vecForward, vecRight, vecTempStore;
        bool bSteeringWheels = false;
        tWheelState fTempWheelState;

        // a steering angle of -100 or less: these wheels don't steer (ProcessControl passes one for the fixed pair)
        if (fSteerAngle > -100.0f)
        {
            bSteeringWheels = true;
            fSin = CMaths::Sin(fSteerAngle);
            fCos = CMaths::Cos(fSteerAngle);
        }

        bool bNeutralHandling = GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
                                (hFlagsLocal & HF_NPC_NEUTRAL_HANDLING);
        if (bFrontWheels)
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f * pHandling->fTractionBias;
        }
        else
        {
            BRAKE_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fBrakeBias;
            TRACTION_BIAS = bNeutralHandling ? 1.0f : 2.0f - 2.0f * pHandling->fTractionBias;
        }

        if (m_aWheelCounts[nWheel1] > 0.0f)
        {
            if (bDriveWheels)
                fThrust = fDriveForce;
            else
                fThrust = 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel1].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel1].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels && GetModelIndex() != MODEL_HYDRA)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel1].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel1]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel1].GetSurfaceTypeB());
                fAdhesiveLimit *= CMaths::Min(2.0f, fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel1]) *
                                                                           pHandling->fSuspensionForce));

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) &&
                         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel1].GetSurfaceTypeB()) >
                             ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = (tWheelState)m_aWheelState[nWheel1];

            if (Damage.GetWheelStatus(nWheel1) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel1,
                             &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel1], aWheelOffsets[nWheel1], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS, fAdhesiveLimit * TRACTION_BIAS, nWheel1,
                             &m_aWheelLongitudinalSlip[nWheel1], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel1] = WS_ROLLING;
            else
                m_aWheelState[nWheel1] = fTempWheelState;
        }

        if (m_aWheelCounts[nWheel2] > 0.0f)
        {
            if (bDriveWheels)
                fThrust = fDriveForce;
            else
                fThrust = 0.0f;

            vecForward = GetMatrix().GetForward();
            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nWheel2].GetNormal();
            vecForward.Normalise();
            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nWheel2].GetNormal());
            vecRight.Normalise();

            if (bSteeringWheels)
            {
                vecTempStore = fCos * vecForward - fSin * vecRight;
                vecRight = fSin * vecForward + fCos * vecRight;
                vecForward = vecTempStore;
            }

            m_aWheelColPoints[nWheel2].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nWheel2]);
            if (TreatAsPlayerForCollisions())
            {
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nWheel2].GetSurfaceTypeB());
                fAdhesiveLimit *=
                    MIN(2.0f,
                        fTempSuspensionBias * (4.0f * (1.0f - m_aWheelRatios[nWheel2]) * pHandling->fSuspensionForce));

                if ((hFlagsLocal & HF_OFFROAD_ABILITIES_X2) &&
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) > ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.4f;
                else if ((hFlagsLocal & HF_OFFROAD_ABILITIES) &&
                         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nWheel2].GetSurfaceTypeB()) >
                             ADHESION_GROUP_ROAD)
                    fAdhesiveLimit *= 1.15f;
            }

            fTempWheelState = (tWheelState)m_aWheelState[nWheel2];

            if (Damage.GetWheelStatus(nWheel2) == DT_WHEEL_BURST)
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS,
                             TRACTION_BIAS * (fAdhesiveLimit * Damage.fWheelDamageEffect), nWheel2,
                             &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_BURST);
            else
                ProcessWheel(vecForward, vecRight, aWheelSpeeds[nWheel2], aWheelOffsets[nWheel2], nNoOfContactWheels,
                             fThrust, fFrictionForce * BRAKE_BIAS, fAdhesiveLimit * TRACTION_BIAS, nWheel2,
                             &m_aWheelLongitudinalSlip[nWheel2], &fTempWheelState, DT_WHEEL_INTACT);

            if (bDriveWheels && m_fGasPedal < 0.0f && fTempWheelState == WS_SPINNING)
                m_aWheelState[nWheel2] = WS_ROLLING;
            else
                m_aWheelState[nWheel2] = fTempWheelState;
        }
    }

    // without nitro, m_fTyreTemp is the rear tyres' heat: a burnout (brakes on, drive wheels spinning) raises it up
    // to 3, and it falls back to 1 (it scales the rear drive wheels' grip, above)
    if (!bFrontWheels && !(hFlagsLocal & HF_NOS_INSTALLED))
    {
        if (nBrakesOn && bDriveWheels &&
            (m_aWheelState[REAR_LEFT_WHEEL] == WS_SPINNING || m_aWheelState[REAR_RIGHT_WHEEL] == WS_SPINNING))
        {
            m_fTyreTemp += 0.001f * CTimer::GetTimeStep();
            if (m_fTyreTemp > 3.0f)
                m_fTyreTemp = 3.0f;
        }
        else if (m_fTyreTemp > 1.0f)
        {
            m_fTyreTemp = (m_fTyreTemp - 1.0f) * CMaths::Pow(0.995f, CTimer::GetTimeStep()) + 1.0f;
        }
    }

    if (!(pHandling->mFlags & MF_IS_HELI))
    {
        if (m_aWheelCounts[nWheel1] <= 0.0f)
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC spins a wheel off
            // the ground up by 0.1 (back by 0.05) a frame with the throttle on and slows it by 0.95 a frame with it
            // off, so in a jump the wheels went 12 times faster at 300 fps and stopped in 0.15 s, not 1.8. Here
            // they're so much a time step and Pow(0.9746794, time step), PC's values a frame at its 25 fps (a frame of
            // 2.0 of time step), so at 25 fps nothing changes
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[nWheel1] < 1.0f)
                        m_aWheelAngularVelocity[nWheel1] -= WHEEL_AIR_SPIN_UP_PER_TIME_STEP * CTimer::GetTimeStep();
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel1] > -1.0f)
                        m_aWheelAngularVelocity[nWheel1] += WHEEL_AIR_SPIN_BACK_PER_TIME_STEP * CTimer::GetTimeStep();
                }
                m_aWheelPitchAngles[nWheel1] += m_aWheelAngularVelocity[nWheel1] * CTimer::GetTimeStep();
            }
            else
            {
                m_aWheelAngularVelocity[nWheel1] *=
                    CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
                m_aWheelPitchAngles[nWheel1] += m_aWheelAngularVelocity[nWheel1] * CTimer::GetTimeStep();
            }
        }

        if (m_aWheelCounts[nWheel2] <= 0.0f)
        {
            // as the first wheel's (#4956)
            if (bDriveWheels && fDriveForce != 0.0f)
            {
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[nWheel2] < 1.0f)
                        m_aWheelAngularVelocity[nWheel2] -= WHEEL_AIR_SPIN_UP_PER_TIME_STEP * CTimer::GetTimeStep();
                }
                else
                {
                    if (m_aWheelAngularVelocity[nWheel2] > -1.0f)
                        m_aWheelAngularVelocity[nWheel2] += WHEEL_AIR_SPIN_BACK_PER_TIME_STEP * CTimer::GetTimeStep();
                }
                m_aWheelPitchAngles[nWheel2] += m_aWheelAngularVelocity[nWheel2] * CTimer::GetTimeStep();
            }
            else
            {
                m_aWheelAngularVelocity[nWheel2] *=
                    CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
                m_aWheelPitchAngles[nWheel2] += m_aWheelAngularVelocity[nWheel2] * CTimer::GetTimeStep();
            }
        }
    }
}
#pragma optimize("", on)

float CAutomobile::GetCarRoll()
{
    float fRoll = GetMatrix().GetRight().Magnitude2D();

    if (GetMatrix().GetUp().z < 0.0f)
        fRoll *= -1.0f;

    fRoll = CMaths::ATan2(GetMatrix().GetRight().z, fRoll);
    fRoll = RADTODEG(fRoll);

    return fRoll;
}

float CAutomobile::GetCarPitch()
{
    float fPitch = GetMatrix().GetForward().Magnitude2D();

    if (GetMatrix().GetUp().z < 0.0f)
        fPitch *= -1.0f;

    return CMaths::ATan2(GetMatrix().GetForward().z, fPitch);
}

float CAutomobile::FindWheelWidth(bool bRear)
{
    float fWidth =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetWheelScale(!bRear) / 0.7f * 0.25f;

    if (bRear && (hFlagsLocal & (HF_WHEEL_R_NARROW_X2 | HF_WHEEL_R_NARROW | HF_WHEEL_R_WIDE | HF_WHEEL_R_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_R_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_R_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_R_WIDE_X2)
            fWidth *= 1.25f;
    }
    else if (!bRear &&
             (hFlagsLocal & (HF_WHEEL_F_NARROW_X2 | HF_WHEEL_F_NARROW | HF_WHEEL_F_WIDE | HF_WHEEL_F_WIDE_X2)))
    {
        if (hFlagsLocal & HF_WHEEL_F_NARROW_X2)
            fWidth *= 0.65f;
        else if (hFlagsLocal & HF_WHEEL_F_NARROW)
            fWidth *= 0.8f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE)
            fWidth *= 1.1f;
        else if (hFlagsLocal & HF_WHEEL_F_WIDE_X2)
            fWidth *= 1.25f;
    }

    if (m_nModelIndex == MODEL_KART)
        fWidth *= KART_WHEEL_SKID_MULT;

    return fWidth;
}

void CAutomobile::DoHeliDustEffect(float power, float radiusMult)
{
    // a heli's m_aWheelAngularVelocity[1] is its rotor speed (it flies above 0.15): the dust starts at three quarters
    // of that. The constant is 0x3de66667 (0.15f * 0.75f), not 0.1125f (0x3de66666): its real spelling is unconfirmed
    if ((GetVehicleType() == VEHICLE_TYPE_HELI && m_aWheelAngularVelocity[1] > 0.15f * 0.75f) ||
        GetVehicleType() == VEHICLE_TYPE_PLANE)
    {
        bool bGround = false;  // unused: libGTASA's DWARF (11856, const 0)
        float waterlevel = -1000.0f;

        CColPoint testColPoint;
        CEntity *testEntity;
        bool returnVal = CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, testColPoint, testEntity, true, false,
                                                     false, false, false, false, NULL);
        // A fix of PC's own bug (#4427): when the line finds nothing below, testColPoint is left as the stack held it,
        // and PC took the land's height and surface from it, so the dust and the peds' danger event below went by
        // whatever height that was (Android's is the same). No land found counts as no land: the line's end, -1000,
        // as waterlevel's default, so only water under the heli raises dust there
        float landlevel = returnVal ? testColPoint.GetPosition().z : -1000.0f;
        uint8 surfaceType = returnVal ? testColPoint.GetSurfaceTypeB() : (uint8)SURFACE_TYPE_DEFAULT;
        bool8 isSand = g_surfaceInfos.IsSand(surfaceType);

        bool8 isWater = false;
        if (CWaterLevel::GetWaterLevel(GetPosition().x, GetPosition().y, GetPosition().z, &waterlevel, false, NULL))
        {
            if (waterlevel > landlevel)
            {
                landlevel = waterlevel;
                isWater = true;
            }
        }

        float fRadius = 30.0f;
        if (GetModelIndex() == MODEL_RCGOBLIN || GetModelIndex() == MODEL_RCRAIDER)
            fRadius = 3.0f;

        fRadius *= radiusMult;

        float distToCamSqr = (GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
        if (distToCamSqr < 50.0f * 50.0f && GetPosition().z - landlevel < fRadius)
        {
            if (EVERY_N_FRAMES(20))
            {
                float fleeRange = 20.0f;
                if (GetModelIndex() == MODEL_HYDRA)
                    fleeRange = 30.0f;

                if (GetPosition().z - landlevel < fleeRange)
                {
                    CEventDanger event(this, fleeRange);
                    GetEventGlobalGroup()->Add(event, false);
                }
            }

            if (m_fxSysHeliDust == NULL)
            {
                CVector offsetPos(0.0f, 0.0f, 0.0f);
                m_fxSysHeliDust = g_fxMan.CreateFxSystem("heli_dust", &offsetPos, NULL, true);
                if (m_fxSysHeliDust)
                {
                    m_fxSysHeliDust->SetLocalParticles(true);
                    m_fxSysHeliDust->Play();
                }
            }

            if (m_fxSysHeliDust)
            {
                float playTime = (fRadius - (GetPosition().z - landlevel)) / fRadius;
                playTime *= power;
                playTime = playTime * playTime;

                if (playTime > m_heliDustRatio)
                    // MIN and MAX: libGTASA's rows 11922 and 11926 have one column each (written out, the compare adds
                    // one)
                    m_heliDustRatio = MIN(m_heliDustRatio + 0.04f, playTime);
                else if (playTime < m_heliDustRatio)
                    m_heliDustRatio = MAX(m_heliDustRatio - 0.04f, playTime);

                m_fxSysHeliDust->SetConstTime(true, m_heliDustRatio);

                CVector effectPos = GetPosition();
                effectPos.z = landlevel;

                m_fxSysHeliDust->SetOffsetPos(&effectPos);

                // heli_dust's three prims: 0 dust, 1 sand, 2 spray
                if (isWater)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, true);
                }
                else if (isSand)
                {
                    m_fxSysHeliDust->EnablePrim(0, false);
                    m_fxSysHeliDust->EnablePrim(1, true);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
                else
                {
                    m_fxSysHeliDust->EnablePrim(0, true);
                    m_fxSysHeliDust->EnablePrim(1, false);
                    m_fxSysHeliDust->EnablePrim(2, false);
                }
            }
        }
        else
        {
            if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }
        }
    }
    else
    {
        if (m_fxSysHeliDust)
        {
            m_fxSysHeliDust->Kill();
            m_fxSysHeliDust = NULL;
            m_heliDustRatio = 0.0f;
        }
    }
}

bool8 CAutomobile::IsInAir()
{
    if (m_nPhysicalFlags.bCoorsFrozenByScript)
        return true;

    if (m_nPhysicalFlags.bIsInWater || m_aWheelRatios[FRONT_LEFT_WHEEL] < 1.0f ||
        m_aWheelRatios[REAR_LEFT_WHEEL] < 1.0f || m_aWheelRatios[FRONT_RIGHT_WHEEL] < 1.0f ||
        m_aWheelRatios[REAR_RIGHT_WHEEL] < 1.0f ||
        (GetMoveSpeed().x == 0.0f && GetMoveSpeed().y == 0.0f && GetMoveSpeed().z == 0.0f))
        return false;

    return true;
}
