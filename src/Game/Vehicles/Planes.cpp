// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c1cae4)
#include "../Core/Camera.h"
#include <new>
#include "Planes.h"
#include "Heli.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColSphere.h"
#include "../Collision/Collision.h"
#include "../Control/carctrl.h"
#include "../Control/darkel.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Maths/Vector2D.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Weapons/explosion.h"
#include "../Animation/CutsceneMgr.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Game.h"
#include "../Event/Events.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Collision/ColModel.h"
#include "../Maths/Quaternion.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/specialfx.h"
#include "../Core/ModelIds.h"

// Maths.h's DEGTORAD: libGTASA has each conversion's operations at one column (Planes.cpp:438, 1845:17) (was written
// out, `x * PI / 180.0f`)

bool CPlane::GenPlane_Active = true;
float CPlane::ANDROM_COL_ANGLE_MULT = 0.00015f;
int16 CPlane::HARRIER_NOZZLE_ROTATE_LIMIT = 5000;
int16 CPlane::HARRIER_NOZZLE_SWITCH_LIMIT = 3000;
float CPlane::PLANE_MIN_PROP_SPEED = 0.05f;
float CPlane::PLANE_STD_PROP_SPEED = 0.18f;
float CPlane::PLANE_MAX_PROP_SPEED = 0.34f;
float CPlane::PLANE_ROC_PROP_SPEED = 0.01f;

// the other way round from the original's .bss (c1cad8-c1cae4): the precompiled header lays out the last defined first
UInt32 CPlane::GenPlane_LastTimeGenerated;
Int32 CPlane::GenPlane_Status;
Int32 CPlane::GenPlane_ModelIndex;

// this file's constants, in .rdata in the order they're read: literals in Android, and cl doesn't fold these
static const float PLANE_RETRACT_GEAR_RATE = 0.02f;  // m_fLGearAngle's change per time step
// PC's mouse flying: Android has none of it, so no names
// real name unknown: named from its use in the mouse flying of CPlane::ProcessControlInputs (was unk_871908)
static const float PLANE_MOUSE_CONTROL_MULT = 0.0015f;
// real name unknown: named from its use in the mouse flying of CPlane::ProcessControlInputs (was unk_87190c)
static const float PLANE_MOUSE_CONTROL_RETURN_LIMIT = 0.15f;
// real name unknown: named from its use in the mouse flying of CPlane::ProcessControlInputs (was unk_871910)
static const float PLANE_MOUSE_CONTROL_RETURN_RATE = 0.99f;
// the control surfaces' full deflections (degrees) and the flaps
static const float PLANE_RUDDER_ANGLE = 40.0f;
static const float PLANE_ELEVATOR_ANGLE = 25.0f;
static const float PLANE_AILERON_ANGLE = -30.0f;
static const float PLANE_FLAPS_LENGTH_MULT = 0.5f;
static const float PLANE_FLAPS_ANGLE_MULT = 0.3f;
static const float PLANE_FLAPS_MOVE_FLAP_DIST = 0.03f;
// how far each plane's undercarriage turns when retracted (radians)
static const float MUSTANG_UNDERCARRIGE_ANGLE = 85.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE = -90.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE_F1 = -80.0f * PI / 180.0f;
static const float HARRIER_UNDERCARRIGE_ANGLE_F2 = 130.0f * PI / 180.0f;
static const float ANDROM_UNDERCARRIGE_ANGLE = 130.0f * PI / 180.0f;
static const float NEVADA_UNDERCARRIGE_ANGLE = 75.0f * PI / 180.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Planes.cpp has 97 of their 97 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

CPlane::CPlane(int nModelIndex, UInt8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, true)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_PLANE;

    m_fYawControl = 0.0f;
    m_fPitchControl = 0.0f;
    m_fRollControl = 0.0f;
    m_fThrottleControl = 0.0f;
    m_fScriptThrottleControl = 1.0f;

    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;
    m_fLGearAngle = 0.0f;
    m_nStallCounter = 0;

    m_TakeOffDirection = 0.0f;
    m_FlightDirection = 0.0f;
    m_FlightDirectionAvoidingTerrain = 0.0f;
    m_LowestFlightHeight = PLANE_DEFAULT_LOWEST_FLIGHT_HEIGHT;
    m_DesiredHeight = PLANE_DEFAULT_DESIRED_HEIGHT;
    m_MinHeightAboveTerrain = PLANE_DEFAULT_MIN_HEIGHT_ABOVE_TERRAIN;

    m_OldTilt = 0.0f;
    m_OnGroundTimer = 0;
    m_fPreviousRoll = 0.0f;

    if (GetModelIndex() != MODEL_VORTEX)
        m_nPhysicalFlags.bFlyer = true;

    ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
    m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
    m_nVehicleFlags.bIsBig = true;

    if (nModelIndex == MODEL_HYDRA || nModelIndex == MODEL_RUSTLER || nModelIndex == MODEL_CROPDUST)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
    }
    else if (nModelIndex == MODEL_SHAMAL)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.75f, 0.0f, DOOR_DIRN_POS_Z, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        RwObject *pRwObject;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LF]);
        pRwObject->flags = 0;
    }
    else if (nModelIndex == MODEL_NEVADA)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else if (nModelIndex == MODEL_VORTEX)
    {
        if (BouncingPanels[0].GetCompIndex() == -1)
            BouncingPanels[0].SetPanel(21, 1, -0.25f);
    }
    else if (nModelIndex == MODEL_STUNT)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.6f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
        RwObject *pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_LR]);
        pRwObject->flags = 0;
        pRwObject = GetFirstObject(m_aCarNodes[CAR_WHEEL_RR]);
        pRwObject->flags = 0;
    }

    for (int i = 0; i < MAX_WHEELS; i++)
    {
        CVector posn1, posn2;
        pModelInfo->GetWheelPosn(i, posn1, false);
        pModelInfo->GetWheelPosn(i, posn2, true);
        m_aWheelSuspensionHeights[i] = m_aWheelSuspensionHeights[i] - posn1.z + posn2.z;
    }

    m_nDamageControlWaveCounter = 0;
    m_GunflashFxPtrs = NULL;
    m_FiringRateMultiplier = 16;  // in 16ths: the normal rate (Heli.cpp's too)
    m_FireMissilePressedTime = 0;
    m_pLastMissileTarget = NULL;

    for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
        m_fxSysNozzle[i] = NULL;
    m_fxSysFire = NULL;

    if (GetModelIndex() == MODEL_HYDRA)
        m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;

    m_fxActive = false;
}

CPlane::~CPlane()
{
    if (m_GunflashFxPtrs)
    {
        for (int i = 0; i < GetPlaneNumGuns(); i++)
        {
            if (m_GunflashFxPtrs[i])
            {
                m_GunflashFxPtrs[i]->Kill();
                g_fxMan.DestroyFxSystem(m_GunflashFxPtrs[i]);
            }
        }

        delete[] m_GunflashFxPtrs;
        m_GunflashFxPtrs = NULL;
    }

    for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
    {
        if (m_fxSysNozzle[i])
        {
            m_fxSysNozzle[i]->Kill();
            m_fxSysNozzle[i] = NULL;
        }
    }

    if (m_fxSysFire)
    {
        m_fxSysFire->Kill();
        m_fxSysFire = NULL;
    }

    m_VehicleAudioEntity.Terminate();
}

// a plane's smoke (burning, damaged parts, the crop duster's spray and the stunt plane's trail), a 25 fps frame
// (#4956): PC adds it once a frame
#define PLANE_SMOKE_PUFFS_PER_FRAME 1
// a bashed or missing rudder, elevator or aileron's hold on its control, a time step (#4956): PC keeps 1 - 0.2 of it a
// damage level a frame, at its 25 fps a frame being 2.0 of time step; per time step the square root of that, sqrt(0.8)
// and sqrt(0.6) (0.7745967f squares to 0.6f exactly, no float squares to 0.8f: 0.8944272f, the nearest root, gives a
// float one below it)
#define PLANE_BASHED_CONTROL_KEEP_PER_TIME_STEP 0.8944272f
#define PLANE_MISSING_CONTROL_KEEP_PER_TIME_STEP 0.7745967f

void CPlane::ProcessControl()
{
    if (GetStatus() == STATUS_PLAYER && (GetModelIndex() == MODEL_CROPDUST || GetModelIndex() == MODEL_STUNT))
    {
        int32 playerId = 0;
        if (pDriver && pDriver->GetPedType() == PEDTYPE_PLAYER2)
            playerId = 1;
        CPad *pPad = CPad::GetPad(playerId);

        if (pPad->ShockButtonRJustDown())
            m_fxActive = !m_fxActive;
    }

    if (m_fxActive)
    {
        if (!m_nVehicleFlags.bEngineOn || m_nVehicleFlags.bIsDrowning || pDriver == NULL)
            m_fxActive = false;
    }

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        for (int i = 0; i < MAX_WHEELS; i++)
            Damage.SetWheelStatus(i, DT_WHEEL_MISSING);
    }

    CAutomobile::ProcessControl();

    if (m_nStallCounter > 0)
    {
        m_VehicleAudioEntity.m_nStallCounter = m_nStallCounter;
        m_nStallCounter = 0;
    }
    else
        m_VehicleAudioEntity.m_nStallCounter = m_nStallCounter;

    ProcessWeapons();

    if (GetModelIndex() == MODEL_VORTEX)
    {
        for (int i = 0; i < MAX_WHEELS; i++)
            m_aWheelState[i] = WS_ROLLING;
    }

    if (m_fxSysFire)
    {
        m_fireTime -= CTimer::GetTimeElapsedInMilliseconds();

        RwMatrix fireMat;
        m_fxSysFire->GetCompositeMatrix(&fireMat);
        RwV3d *pFirePos = &fireMat.pos;

        CVector vel = -m_vecMoveSpeed * 5.0f;

        FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, 0.1f);
        // A fix of PC's own frame-rate dependence (#4956): a burning plane's smoke trail, two particles a frame in PC,
        // comes as often as at 25 fps (fx.h)
        for (int32 puffs = FxParticlesThisFrame(PLANE_SMOKE_PUFFS_PER_FRAME, RandomSeed); puffs > 0; puffs--)
        {
        g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                           FX_LIGHT_MULT_LIMIT, false);
        g_fx.m_fxSysSmokeHuge->AddParticle(pFirePos, &vel, 0.05f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                           FX_LIGHT_MULT_LIMIT, false);
        }

        if (m_fireTime <= 0 || m_nVehicleFlags.bIsDrowning)
        {
            m_fxSysFire->Kill();
            m_fxSysFire = NULL;
        }
    }
}

// the Vortex's yaw with the handbrake on (#4956): it moves once every 40 ms, PC's frame at its 25 fps, by that frame's
// step (2.0 of time step)
#define VORTEX_HANDBRAKE_YAW_FRAME_MS 40
#define VORTEX_HANDBRAKE_YAW_TIME_STEP 2.0f

float HARRIER_NOZZLE_ROTATERATE = 25.0f;
// Android's, after HARRIER_NOZZLE_ROTATERATE (its Planes.cpp:62); nothing here reads it. cl folds its constructor into a
// value, and a file's folded objects come after its plain .data (8d33f0)
CVector vecRCBaronGunPos(0.0f, 0.45f, 0.0f);

void CPlane::ProcessControlInputs(uint8 CtrlNum)
{
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseFlying)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y != 0.0f ||
            ((CMaths::Abs(m_fRollControl) > 0.0f || CMaths::Abs(m_fPitchControl) > 0.0f) &&
             CVehicle::m_nLastControlInput == 2 && CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0 &&
             CPad::GetPad(CtrlNum)->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                m_fRollControl += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * PLANE_MOUSE_CONTROL_MULT;
                m_fPitchControl += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * PLANE_MOUSE_CONTROL_MULT;
            }

            if (CMaths::Abs(m_fRollControl) < PLANE_MOUSE_CONTROL_RETURN_LIMIT)
                m_fRollControl *= CMaths::Pow(PLANE_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_fPitchControl) < PLANE_MOUSE_CONTROL_RETURN_LIMIT)
                m_fPitchControl *= CMaths::Pow(PLANE_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() != 0 ||
                 CPad::GetPad(CtrlNum)->GetSteeringUpDown() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            m_fRollControl += CTimer::GetTimeStep() *
                              (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fRollControl) * 0.2f;
            m_fPitchControl += CTimer::GetTimeStep() *
                               (CPad::GetPad(CtrlNum)->GetSteeringUpDown() / PAD_STICK_RANGE - m_fPitchControl) * 0.2f;
        }
    }
    else
    {
        CVehicle::m_nLastControlInput = 0;
        m_fRollControl += CTimer::GetTimeStep() *
                          (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fRollControl) * 0.2f;
        m_fPitchControl += CTimer::GetTimeStep() *
                           (CPad::GetPad(CtrlNum)->GetSteeringUpDown() / PAD_STICK_RANGE - m_fPitchControl) * 0.2f;
    }

    m_fRollControl = MIN(MAX(m_fRollControl, -1.0f), 1.0f);
    m_fPitchControl = MIN(MAX(m_fPitchControl, -1.0f), 1.0f);

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). With the handbrake on, the
    // Vortex's yaw is multiplied by 1.5 below every frame and kept, and the pull to the stick here is 0.2 a time step:
    // at 25 fps (a frame of 2.0) that's 0.6 x 1.5, 0.9 a frame, so the yaw follows the stick, but above 30 fps the
    // 1.5 wins and the yaw locks at full lock whatever the stick (centred or full the other way, it spun at 247
    // degrees a second from 60 fps). Here, with the handbrake on, the yaw takes 25 fps's step, the pull of a 2.0 time
    // step and the 1.5, once every 40 ms of the game clock (PC's frame at its 25 fps), and keeps it in between
    bool bYawStep = true;
    if (GetModelIndex() == MODEL_VORTEX)
    {
        float fYawTimeStep = CTimer::GetTimeStep();
        if (CPad::GetPad(CtrlNum)->GetHandBrake())
        {
            fYawTimeStep = VORTEX_HANDBRAKE_YAW_TIME_STEP;
            bYawStep = CTimer::IsNewStep(VORTEX_HANDBRAKE_YAW_FRAME_MS);
        }
        if (bYawStep)
        {
            m_fYawControl += fYawTimeStep *
                             (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - m_fYawControl) * 0.2f;
            m_fYawControl = MIN(MAX(m_fYawControl, -1.0f), 1.0f);
        }
    }
    else
    {
        float fYawControl = CPad::GetPad(CtrlNum)->GetLookRight();
        if (CPad::GetPad(CtrlNum)->GetLookLeft())
            fYawControl = -1.0f;
        m_fYawControl += (fYawControl - m_fYawControl) * CTimer::GetTimeStep() * 0.2f;
        m_fYawControl = MIN(MAX(m_fYawControl, -1.0f), 1.0f);
    }

    // Android multiplies by the MAX in place. The original keeps it deep on the x87 stack (`fmul st(1)`, popped after
    // the store), which is what a named float local gives (PR #2084, a value left deep on the x87 stack is a named local)
    // No steer-multiplier local, as the DWARF has none (pads, 2026-11-18: the invented fSteerMult is no longer needed).
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2387). MAX's operands are
    // the other way round from Android's MAX(1.0f - fSpeed, 0.1f), and libGTASA can't tell them apart: its row 438 has
    // the whole MAX at the macro's column, and Android's Planes.cpp compiled under r15c with either order gives the
    // same code and rows (mac, #2387). Android's order, with or without its `(fSteeringLock * -PI / 180.0f)` bracket,
    // differs under cl
    SetSteerAngle(m_fYawControl * -DEGTORAD(pHandling->fSteeringLock) * MAX(0.1f, 1.0f - fSpeed));

    if (GetModelIndex() == MODEL_VORTEX && CPad::GetPad(CtrlNum)->GetHandBrake())
    {
        // between the 40 ms steps the kept yaw already has its 1.5 (above), and so has the steer angle made from it
        if (bYawStep)
        {
            SetSteerAngle(GetSteerAngle() * 1.5f);
            m_fYawControl *= 1.5f;
        }
    }

    m_fThrottleControl = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;

    if (CPad::GetPad(CtrlNum)->ShockButtonRJustDown() && m_aWheelRatios[FRONT_LEFT_WHEEL] == 1.0f &&
        m_aWheelRatios[REAR_LEFT_WHEEL] == 1.0f && m_aWheelRatios[FRONT_RIGHT_WHEEL] == 1.0f &&
        m_aWheelRatios[REAR_RIGHT_WHEEL] == 1.0f && pFlyingHandling->fGearUpResMult < 1.0f &&
        GetModelIndex() != MODEL_RCBARON)
    {
        if (m_fLGearAngle == 0.0f)
        {
            m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;

            Damage.m_Wheel[FRONT_LEFT_WHEEL] = DT_WHEEL_MISSING;
            Damage.m_Wheel[REAR_LEFT_WHEEL] = DT_WHEEL_MISSING;
            Damage.m_Wheel[FRONT_RIGHT_WHEEL] = DT_WHEEL_MISSING;
            Damage.m_Wheel[REAR_RIGHT_WHEEL] = DT_WHEEL_MISSING;
        }
        else if (m_fLGearAngle == 1.0f)
        {
            m_fLGearAngle = -1.0f + CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        }
        else
        {
            m_fLGearAngle *= -1.0f;
        }
    }
    else if (m_fLGearAngle < 0.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 0.0f)
            SetGearDown();
    }
    else if (m_fLGearAngle > 0.0f && m_fLGearAngle < 1.0f)
    {
        m_fLGearAngle += CTimer::GetTimeStep() * PLANE_RETRACT_GEAR_RATE;
        if (m_fLGearAngle >= 1.0f)
            SetGearUp();
    }

    if (GetModelIndex() == MODEL_HYDRA && CMaths::Abs(CPad::GetPad(CtrlNum)->GetCarGunUpDown()) > 10.0f)
    {
        m_nOldSuspensionHydraulics = m_nSuspensionHydraulics;
        // the move's fraction carried (CAutomobile::MovingPartStep, #4956; once, out of MAX, which reads its arguments
        // twice)
        int16 nMove = MovingPartStep(CPad::GetPad(CtrlNum)->GetCarGunUpDown() * HARRIER_NOZZLE_ROTATERATE / PAD_STICK_RANGE);
        m_nSuspensionHydraulics = MAX(0, m_nSuspensionHydraulics + nMove);

        if (m_nSuspensionHydraulics > HARRIER_NOZZLE_ROTATE_LIMIT)
            m_nSuspensionHydraulics = HARRIER_NOZZLE_ROTATE_LIMIT;
    }

    SetIsHandbrakeOn(false);

    SetGasPedal(0.0f);

    if (fSpeed > 0.0f && CPad::GetPad(CtrlNum)->GetBrake())
    {
        if (fSpeed > 0.35f)
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() * 0.5f / 255.0f);
        else
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
    }
    else if (m_vecMoveSpeed.Magnitude() < 0.1f && CPad::GetPad(CtrlNum)->GetBrake() < 10 &&
             CPad::GetPad(CtrlNum)->GetAccelerate() < 10)
    {
        SetBrakePedal(0.5f);
    }
    else
    {
        SetBrakePedal(0.0f);
    }

    if (CPad::GetPad(CtrlNum)->DisablePlayerControls)
    {
        SetBrakePedal(1.0f);
        SetIsHandbrakeOn(true);
        SetGasPedal(0.0f);

        FindPlayerPed()->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();
        if (Speed > 0.28f)
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
    }
}

float PLANE_DAMAGE_WAVE_COUNTER_VAR = 0.75f;

void CPlane::ProcessFlyingCarStuff()
{
    if (CTimer::GetTimeStep() <= 0.0f)
        return;

    CVector vecSmokePosn;
    m_nDamageControlWaveCounter += (uint32)(CTimer::GetTimeElapsedInMilliseconds() *
                                            CGeneral::GetRandomNumberInRange(1.0f - PLANE_DAMAGE_WAVE_COUNTER_VAR,
                                                                             1.0 + PLANE_DAMAGE_WAVE_COUNTER_VAR));
    float fDamageControlSpeed = MIN(1.0f, m_vecMoveSpeed.Magnitude() * 3.0f);

    float fApplyYawControl = m_fYawControl;
    float fApplyPitchControl = m_fPitchControl;
    float fApplyRollControl = m_fRollControl;

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() == STATUS_PLAYER)
    {
        Damage.SetAeroplaneCompStatus(PLANE_STATIC_PROP, DT_PLANE_MISSING);
        Damage.SetAeroplaneCompStatus(PLANE_MOVING_PROP, DT_PLANE_MISSING);

        fApplyYawControl += 0.5f;
        if (CMaths::Abs(GetRoll()) < 3.0f * PI / 4.0f)
            fApplyRollControl += 0.75f;
        if (CMaths::Abs(GetRoll()) > PI / 2.0f)
            fApplyPitchControl += 0.5f;
    }

    if (GetModelIndex() != MODEL_RCBARON)
    {
        for (int nComp = PLANE_STATIC_PROP; nComp < MAX_PLANE_NODES; nComp++)
        {
            float fDamageRatio = 0.0f;
            int nDamageLevel = Damage.GetAeroplaneCompStatus(nComp);

            if (m_aCarNodes[nComp] && nDamageLevel > 0)
            {
                int nBounceIndex = -1;
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A damaged
                // rudder, elevator or aileron multiplied its control by 1 - 0.2 a damage level every frame, against
                // ProcessControlInputs' pull to the stick of 0.2 a time step, so the higher the frame rate the less
                // of the stick a damaged plane answered: a bashed aileron held 62% of full stick at 25 fps, 22% at
                // 140, 12% at 300 and 1% uncapped. Here the control keeps that share a 25 fps frame, per time step
                float fControlKeep = CMaths::Pow(nDamageLevel == DT_PLANE_BASHED ? PLANE_BASHED_CONTROL_KEEP_PER_TIME_STEP
                                                                                 : PLANE_MISSING_CONTROL_KEEP_PER_TIME_STEP,
                                                 CTimer::GetTimeStep());
                // original bug: reads past BouncingPanels[2] into ChassisDoor
                // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page): the panels there are. PC's fourth
                // pass reads past BouncingPanels into ChassisDoor, which is undefined behaviour: gcc (16, -O2) takes it
                // as proof that the loop ends by the third panel, never tests that one and gives every component not on
                // the first two panels the third panel's index, so a damaged plane's controls bounced and pulled as if
                // their part had a panel. PC's fourth read of ChassisDoor's m_fOpenAngle never matches a component in
                // play
                for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
                {
                    if (BouncingPanels[i].m_nComponentIndex == nComp)
                    {
                        nBounceIndex = i;
                        break;
                    }
                }

                switch (nComp)
                {
                case PLANE_STATIC_PROP:
                case PLANE_MOVING_PROP:
                case PLANE_STATIC_PROP2:
                case PLANE_MOVING_PROP2:
                {
                    static float PLANE_THROTTLE_DAMAGE_MULT = 0.2f;
                    static float PLANE_THROTTLE_DAMAGE_VAR = 0.8f;
                    static uint32 PLANE_THROTTLE_WAVE_PERIOD = 2500;

                    if (m_fThrottleControl > 0.0f)
                    {
                        m_fThrottleControl +=
                            PLANE_THROTTLE_DAMAGE_MULT * nDamageLevel * nDamageLevel * CTimer::GetTimeStep() *
                            CGeneral::GetRandomNumberInRange(1.0f - PLANE_THROTTLE_DAMAGE_VAR,
                                                             1.0f + PLANE_THROTTLE_DAMAGE_VAR) *
                            (CMaths::Sin(m_nDamageControlWaveCounter * TWOPI / PLANE_THROTTLE_WAVE_PERIOD) - 1.0f);
                    }

                    fDamageRatio = 0.5f * nDamageLevel;
                    break;
                }
                case PLANE_RUDDER:
                {
                    static float PLANE_YAW_DAMAGE_VAR = 0.05f;
                    static float PLANE_YAW_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_YAW_DAMAGE_BOUNCEMULT = 10.0f;

                    m_fYawControl *= fControlKeep;
                    m_fYawControl += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                     CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_VAR, PLANE_YAW_DAMAGE_VAR) *
                                     CTimer::GetTimeStep();
                    fApplyYawControl = m_fYawControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_YAW_DAMAGE_BOUNCEVAR, PLANE_YAW_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        if (nComp == PLANE_AILERON_L)
                            fApplyYawControl +=
                                PLANE_YAW_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        else
                            fApplyYawControl -=
                                PLANE_YAW_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.2f * nDamageLevel;
                    break;
                }
                case PLANE_ELEVATOR_L:
                case PLANE_ELEVATOR_R:
                {
                    static float PLANE_PITCH_DAMAGE_VAR = 0.05f;
                    static float PLANE_PITCH_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_PITCH_DAMAGE_BOUNCEMULT = 10.0f;

                    m_fPitchControl *= fControlKeep;
                    m_fPitchControl +=
                        nDamageLevel * nDamageLevel * fDamageControlSpeed *
                        CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_VAR, PLANE_PITCH_DAMAGE_VAR) *
                        CTimer::GetTimeStep();
                    fApplyPitchControl = m_fPitchControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_PITCH_DAMAGE_BOUNCEVAR,
                                                             PLANE_PITCH_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        if (nComp == PLANE_AILERON_L)
                            fApplyPitchControl +=
                                PLANE_PITCH_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        else
                            fApplyPitchControl -=
                                PLANE_PITCH_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.15f * nDamageLevel;
                    break;
                }
                case PLANE_AILERON_L:
                case PLANE_AILERON_R:
                {
                    static float PLANE_ROLL_DAMAGE_VAR = 0.05f;
                    static float PLANE_ROLL_DAMAGE_BOUNCEVAR = 0.002f;
                    static float PLANE_ROLL_DAMAGE_BOUNCEMULT = 10.0f;

                    m_fRollControl *= fControlKeep;
                    m_fRollControl += nDamageLevel * nDamageLevel * fDamageControlSpeed *
                                      CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_VAR, PLANE_ROLL_DAMAGE_VAR) *
                                      CTimer::GetTimeStep();
                    fApplyRollControl = m_fRollControl;

                    if (nBounceIndex >= 0)
                    {
                        BouncingPanels[nBounceIndex].m_vecBounceTurnSpeed.y +=
                            nDamageLevel * nDamageLevel * fDamageControlSpeed *
                            CGeneral::GetRandomNumberInRange(-PLANE_ROLL_DAMAGE_BOUNCEVAR,
                                                             PLANE_ROLL_DAMAGE_BOUNCEVAR) *
                            CTimer::GetTimeStep();

                        if (nComp == PLANE_AILERON_L)
                            fApplyRollControl +=
                                PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                        else
                            fApplyRollControl -=
                                PLANE_ROLL_DAMAGE_BOUNCEMULT * BouncingPanels[nBounceIndex].m_vecBounceAngle.y;
                    }

                    fDamageRatio = 0.25f * nDamageLevel;
                    break;
                }
                }
            }

            // A fix of PC's own frame-rate dependence (#4956): a damaged part's smoke, one particle a frame in PC (or
            // one frame in eight, slow), as often as at 25 fps
            if (fDamageRatio > 0.0f && !m_nVehicleFlags.bIsDrowning &&
                FxParticlesThisFrame(PLANE_SMOKE_PUFFS_PER_FRAME, RandomSeed) > 0 &&
                (fDamageControlSpeed > 0.3f || (CGeneral::GetRandomNumber() & 7) == 0))
            {
                CVector camToVeh = GetPosition() - TheCamera.GetPosition();
                float distToVehSqr = camToVeh.MagnitudeSqr();

                if ((distToVehSqr < 6400.0f || GetStatus() == STATUS_PLAYER) && m_aCarNodes[nComp])
                {
                    vecSmokePosn = CVector(RwFrameGetMatrix(m_aCarNodes[nComp])->pos);
                    vecSmokePosn = GetMatrix() * vecSmokePosn;

                    FxPrtMult_c fxMults(0.0f, 0.0f, 0.0f, 0.2f, 1.0f, 1.0f, fDamageRatio);
                    RwV3d velAdd = 0.25f * m_vecMoveSpeed * 50.0f;
                    velAdd.x *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.y *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    velAdd.z *= CGeneral::GetRandomNumberInRange(0.9f, 1.1f);
                    fxMults.m_life = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                    vecSmokePosn.x += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.y += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    vecSmokePosn.z += CGeneral::GetRandomNumberInRange(-fDamageRatio, fDamageRatio);
                    g_fx.m_fxSysSmokeHuge->AddParticle(&vecSmokePosn, &velAdd, 0.0f, &fxMults, FX_NO_ZROT,
                                                       FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
                }
            }
        }
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE || GetStatus() == STATUS_PHYSICS)
    {
        float fDesEngineSpeed = PLANE_STD_PROP_SPEED;
        if (m_fThrottleControl > 0.0f)
            fDesEngineSpeed = PLANE_STD_PROP_SPEED + m_fThrottleControl * (PLANE_MAX_PROP_SPEED - PLANE_STD_PROP_SPEED);
        else if (m_fThrottleControl < 0.0f)
            fDesEngineSpeed = PLANE_STD_PROP_SPEED + m_fThrottleControl * (PLANE_STD_PROP_SPEED - PLANE_MIN_PROP_SPEED);

        if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
        {
            eFlightModel nType = m_nModelIndex == MODEL_RCBARON ? FLIGHTMODEL_RCPLANE : FLIGHTMODEL_PLANE;
            if (HeightAboveCeiling(GetPosition().z, nType) > 0.0f)
            {
                fDesEngineSpeed *= CMaths::Max(0.0f, HeightAboveCeiling(GetPosition().z, nType) / 50.0f);
                m_fThrottleControl =
                    CMaths::Max(-1.0f, m_fThrottleControl - HeightAboveCeiling(GetPosition().z, nType) / 25.0f);
            }
        }

        m_fEngineSpeed += (fDesEngineSpeed - m_fEngineSpeed)*PLANE_ROC_PROP_SPEED*CTimer::GetTimeStep();

        if (m_nVehicleFlags.bIsDrowning)
        {
            m_fEngineSpeed = 0.0f;
            m_fThrottleControl = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }

        if (m_nModelIndex == MODEL_RCBARON)
        {
            if (!m_nVehicleFlags.bIsDrowning && m_nVehicleFlags.bEngineOn)
                FlyingControl(FLIGHTMODEL_RCPLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl,
                              m_fThrottleControl);
        }
        else if (m_nVehicleFlags.bEngineOn &&
                 (m_fEngineSpeed > PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05))
        {
            if (GetModelIndex() == MODEL_HYDRA && GetStatus() == STATUS_PLAYER &&
                m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
            {
                tFlyingHandlingData *pPlaneHandling = pFlyingHandling;
                CVehicleModelInfo *pHeliModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(MODEL_HUNTER);
                pFlyingHandling = mod_HandlingManager.GetFlyingPointer(pHeliModelInfo->m_handlingId);

                static float HARRIER_HOVER_THRUST_MULT = 0.25f;
                if (m_fThrottleControl > 0.0 ||
                    !(nNoOfContactWheels >= MAX_WHEELS || m_nPhysicalFlags.bForceFullWaterCheck))
                    FlyingControl(FLIGHTMODEL_HELI, fApplyYawControl, fApplyPitchControl, -fApplyRollControl,
                                  HARRIER_HOVER_THRUST_MULT * m_fThrottleControl);

                pFlyingHandling = pPlaneHandling;
            }
            else
                FlyingControl(FLIGHTMODEL_PLANE, fApplyYawControl, fApplyPitchControl, fApplyRollControl,
                              m_fThrottleControl);
        }
    }
    else
    {
        if (m_fEngineSpeed > 0.001f * CTimer::GetTimeStep())
        {
            if (m_fEngineSpeed > PLANE_STD_PROP_SPEED)
                m_fEngineSpeed -= 0.003f * CTimer::GetTimeStep();
            else
                m_fEngineSpeed -= 0.001f * CTimer::GetTimeStep();

            m_nNoOfStaticFrames = 0;
        }
        else
        {
            m_fEngineSpeed = 0.0f;
            m_nVehicleFlags.bEngineOn = false;
        }
    }
}

float PLANE_DAMAGE_THRESHHOLD = 500.0f;
float PLANE_DAMAGE_SCALE_MASS = 10000.0f;
float PLANE_DAMAGE_DESTROY_THRESHHOLD = 5000.0f;

void CPlane::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                           CVector *pVecDamageNormal, eWeaponType weaponType)
{
    bool bDamageDone = false;
    bool bExplosion = false;
    float fAffectHealthMult = 0.333f;
    float fDamageThreshhold = PLANE_DAMAGE_THRESHHOLD;
    float fDestroyThreshhold = PLANE_DAMAGE_DESTROY_THRESHHOLD;

    if (GetModelIndex() == MODEL_VORTEX)
    {
        CAutomobile::VehicleDamage(fImpulse, nPieceType, pDamageEntity, pVecDamagePos, pVecDamageNormal, weaponType);
        return;
    }

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER && m_nPhysicalFlags.bOnlyDamagedByPlayer &&
        GetDamageEntity() != FindPlayerPed() && GetDamageEntity() != FindPlayerVehicle())
        return;

    if (!fImpulse)
    {
        fImpulse = GetDamageImpulseMagnitude();
        fAffectHealthMult = 1.0f;
        fDamageThreshhold *= CMaths::Max(1.0f, m_fMass / PLANE_DAMAGE_SCALE_MASS);
        fDestroyThreshhold *= m_fMass / PLANE_DAMAGE_SCALE_MASS;

        // The original's DWARF has one GetDamageEntity here, on its own line ahead of pVecDamagePos's (Planes.cpp:1598),
        // no local for it and one GetIsTypePed at the ped test: the parameter takes it
        pDamageEntity = GetDamageEntity();
        pVecDamagePos = &m_vecDamagePos;

        if (fImpulse <= 0.0f)
            return;

        if (m_nPhysicalFlags.bNotDamagedByCollisions)
            return;

        if (pDamageEntity && pDamageEntity->GetIsTypePed())
            return;
    }
    else
    {
        bool8 bIgnore = false;
        if (!CanVehicleBeDamaged(pDamageEntity, weaponType, &bIgnore))
            return;

        if (weaponType != WEAPONTYPE_ROCKET && weaponType != WEAPONTYPE_ROCKET_HS &&
            weaponType != WEAPONTYPE_FREEFALL_BOMB && weaponType != WEAPONTYPE_EXPLOSION)
            return;

        bExplosion = true;
        fImpulse = 0.0f;
    }

    float fOldHealth = m_nHealth;
    float fHealthImpulse = fImpulse * pHandling->fCollisionDamageMultiplier;

    if (this == FindPlayerVehicle())
    {
        if (!m_nVehicleFlags.bTakeLessDamage)
            m_nHealth -= fHealthImpulse / 2.0f;
        else
            m_nHealth -= fHealthImpulse / 6.0f;
    }
    else if (!m_nVehicleFlags.bTakeLessDamage)
    {
        if (GetDamageEntity() && GetDamageEntity() == FindPlayerVehicle())
            m_nHealth -= fHealthImpulse / 1.5f;
        else
            m_nHealth -= fHealthImpulse / 4.0f;
    }
    else
    {
        m_nHealth -= fHealthImpulse / 12.0f;
    }

    if (m_nHealth <= 0.0f && fOldHealth > 0.0f)
        m_nHealth = 1.0f;

    if (fImpulse > fDestroyThreshhold || (m_nHealth <= 1.0f && fOldHealth > 0.0f))
    {
        BlowUpCar(this, false);
        return;
    }

    if ((fImpulse > fDamageThreshhold || bExplosion) && GetStatus() != STATUS_WRECKED && m_fMass > 1000.0f)
    {
        CVector vecDamageLocal = *pVecDamagePos - GetPosition();
        vecDamageLocal = Multiply3x3(vecDamageLocal, GetMatrix());
        CVector vecComponentPos;
        float fComponentDist;
        float fClosestDist = 1000.0f;
        int nClosestComponent = -1;
        for (int i = PLANE_STATIC_PROP; i < MAX_PLANE_NODES; i++)
        {
            if (m_aCarNodes[i])
            {
                vecComponentPos = CVector(RwFrameGetMatrix(m_aCarNodes[i])->pos);
                fComponentDist = (vecComponentPos - vecDamageLocal).MagnitudeSqr();
                if (fComponentDist < fClosestDist * fClosestDist)
                {
                    fClosestDist = CMaths::Sqrt(fComponentDist);
                    nClosestComponent = i;
                }
            }
        }

        if (nClosestComponent > -1)
        {
            if (nClosestComponent == PLANE_RUDDER && CGeneral::GetRandomNumber() & 1)
            {
                if (m_aCarNodes[PLANE_ELEVATOR_L] && CGeneral::GetRandomNumber() & 1)
                    nClosestComponent = PLANE_ELEVATOR_L;
                else if (m_aCarNodes[PLANE_ELEVATOR_R])
                    nClosestComponent = PLANE_ELEVATOR_R;
            }

            if (Damage.ProgressAeroplaneDamage(nClosestComponent))
            {
                if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_BASHED && nClosestComponent >= PLANE_RUDDER &&
                    nClosestComponent <= PLANE_GEAR_R)
                {
                    // the original walks four panels: the fourth reads past BouncingPanels into ChassisDoor
                    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as ProcessFlyingCarStuff's: the
                    // panels there are, without the fourth pass into ChassisDoor, which newer compilers may leave out
                    // or bend
                    for (int i = 0; i < NUM_BOUNCING_PANELS; i++)
                    {
                        if (BouncingPanels[i].GetCompIndex() == -1)
                        {
                            BouncingPanels[i].SetPanel(nClosestComponent, 0, -0.02f);
                            break;
                        }
                        else if (BouncingPanels[i].GetCompIndex() == nClosestComponent)
                        {
                            break;
                        }
                    }
                }
                else if (Damage.GetAeroplaneCompStatus(nClosestComponent) == DT_PLANE_MISSING)
                {
                    SetComponentVisibility(m_aCarNodes[nClosestComponent], VEHICLE_ATOMIC_DAMAGED);
                }
            }

            dmgDrawCarCollidingParticles(*pVecDamagePos, fAffectHealthMult * fImpulse, weaponType);

            vecComponentPos = CVector(RwFrameGetMatrix(m_aCarNodes[nClosestComponent])->pos);

            if (m_fxSysFire)
            {
                m_fxSysFire->Kill();
                m_fxSysFire = NULL;
            }

            RwMatrix *pParentMat = GetRwMatrix();
            if (pParentMat)
            {
                m_fxSysFire = g_fxMan.CreateFxSystem("fire_med", &vecComponentPos, pParentMat, false);

                if (m_fxSysFire)
                {
                    m_fxSysFire->Play();
                    RwV3d velAdd = -m_vecMoveSpeed * 5.0f;
                    m_fxSysFire->SetVelAdd(&velAdd);
                    m_fxSysFire->SetLocalParticles(true);
                    m_fireTime = CGeneral::GetRandomNumberInRange(PLANE_FIRE_MIN_TIME, PLANE_FIRE_MAX_TIME);
                }
            }
        }
    }
}

// The rotation of frame pFrom given to frame pTo, which keeps its position (for SilentPatch's extra flaps, in PreRender)
static void CopyFrameRotation(RwFrame *pFrom, RwFrame *pTo)
{
    if (pFrom == NULL || pTo == NULL)
        return;

    RwMatrix *pToMatrix = RwFrameGetMatrix(pTo);
    const RwMatrix *pFromMatrix = RwFrameGetMatrix(pFrom);
    pToMatrix->right = pFromMatrix->right;
    pToMatrix->up = pFromMatrix->up;
    pToMatrix->at = pFromMatrix->at;
    RwMatrixUpdate(pToMatrix);
}

// (tvapply, 2026-11-15) The original's text per libGTASA's rows (fAngle on a line of its own at the three quat.Set
// sites, the propeller as `fRotationDirn * 2.0f * m_fPropellerAngle`) is 2285 bytes off with any count of 0-20 unused
// ints: the first difference is the frame (a call result at [esp+18h] for 10h), so the fAngle splits are a
// frame-packing question before they're a temporary count.
// (near8, 2026-11-14) MATCHES with FAKEMATCH #2371. The hydraulics test's load order isn't a scheduler tie at heart:
// the two loads tie (prio 40960) and the first in the block wins, but the block order comes from the compare's
// operand ranks. m_nSuspensionHydraulics is read for fNozzleAngle first, so cl keeps its address in a CSE temporary
// (tv2168) and the compare reads `(cvt [tv2168+0])`, rank (n mod 4)*4000h+0x24 = 0x24, below the global limit's
// `(cvt HARRIER_NOZZLE_SWITCH_LIMIT$N)` (32*N+0x1c), so the limit is loaded first (a probe file shows the same: with
// an earlier read of the member the global goes first, without one the member does). One more C2 temporary in any
// earlier statement makes it tv2169 and the member goes first; nothing else moves. The bracket round the first
// propeller product is that temporary (the elevator RHS bracketed works the same; DEGTORAD's lone-load brackets,
// Android's elevator text and fAngle splits, and the five other factor orders don't). The ten nUnused ints are still
// the skirt's count (with the bracket, 0-9 ints leave 19-1161 bytes; 10 matches). Android's DWARF lists no local we
// lack, so both are FAKEMATCHes.
// (tvscan, 2026-11-14) The skirt DotProducts' x terms against the count, read with try-func and the masked diff: 4
// unused ints just ahead of the skirt statics (or 8 at the top plus 1 there) turn the forward line's x term and keep
// the blends, 8 masked instructions: the right line still loads the move speed first in one or two of its copies, and
// the hydraulics test stays. Ints put between the forward and the right statements count exactly like ones at the top
// (k between = k more ahead: mid4+right1 = mid5, 21 placements), since the argument temporaries are numbered after
// every named local. By the commute ranks (x term = number mod 8) the forward pair ($T1551/1552) turns at +1 to +7 and
// the right pair ($T1561/1560) only at +7 mod 8, but +7 (37 bytes) breaks the blends that +4 keeps, and nothing in
// 0-23 ints, in any split, gets below 16 bytes.
// (free2, 2026-11-13) The Harrier's hydraulics test: the two loads tie in the scheduler (prio 40960) and the limit's
// movsx is the first in the block, where ProcessControl's same compare (line 680, matched) emits the member's movzx
// first. Not moved by braces round the call, int32 casts on both sides, `!(a < b)` or `/ 2.0f` in thrust.
// (opx, 2026-11-13) The commute log: MAX(-L, MIN(L, M * DotProduct(...))) expands the DotProduct four times, each with
// its own pair of argument temporaries ($T1537/$T1538, $T1548/$T1549, $T1551/$T1552, $T1554/$T1555 for the forward
// line). The x term reads both through the bare pointers, whose rank keeps only the number mod 8, while y and z read
// through computed addresses ranked by the whole number, so the x term alone turns round when a pair straddles a multiple
// of 8 (1551/1552 does). The original turns it in one emitted copy of the forward line and two of the right one, so its
// pairs sat elsewhere mod 8. Brackets don't move $T numbers. The hydraulics test is an integer compare, which isn't
// sorted (no commute line).
// (scr, 2026-11-13) Android's two unused CVectors (vecDamageSkewDirn, vecDamageSkewPos) put back: 17 -> 14 normalised
// instructions. Each counts like two unused valued int locals (the count sweep shifts by exactly 4). On top of them,
// 4, 9, 10, 12, 16 or 17 more unused ints give 7 (the skirt blends then keep the clamped value on the x87 stack as the
// original does); what's left is the hydraulics test's load order and the right vector's x term. Never 0, so no
// FAKEMATCH: Android's MIN for fAveWheelZ, its `fRate * z` blends, its DotProduct(m_vecMoveSpeed, GetRight()) and a
// Yoda hydraulics test, in every combination with 0 to 8 extra ints, didn't get below 7.
// (tiny7, 2026-11-13) A count of the function's locals: 8 or 16 unused `int nUnusedN = 0;` locals at the top give the
// skirt blends' x87 stack use as the original (17 normalised instructions to 7 in a batch). Left with them: the first two
// skirt DotProducts' x terms still load the move speed first, and the Harrier's `m_nSuspensionHydraulics >=
// HARRIER_NOZZLE_SWITCH_LIMIT` loads the limit before the member (the original loads the member first). No change from
// there: the test written the other way round, the DotProducts written out or through m_pMat, a local for 1 - fRate,
// Android's `fRate * z` blends, the DotProducts' arguments swapped (worse).
// 0x16c9 bytes against the original's 0x16d0. All but the Harrier's skirt (539) block matches. There the original
// blends each skirt shear with the clamped value kept on the x87 stack (`fld [1 - fRate]; fmul st(2)`, then
// `fstp st(0)` after the store) where cl uses it up (`fxch st(1); fmul [1 - fRate]`), and loads the right vector's x
// before the move speed's in the first two of the three DotProducts with GetRight. The jump table's alignment then
// differs by 7 bytes. Tried: the three blends with one variable, declared at the block's or the function's top, a
// local for 1 - fRate, the second product's factors either way round, the blend first or in parentheses, `*=` then
// `+=`, the DotProduct's arguments both ways. The suspension heights' sum is h3 + h1 + h2 + h0 only with every step in
// parentheses (cl reorders a flat sum whatever its order, as the product in 2026-11-11-1503). The propeller loop is
// written with the break the original tests (`cmp edi, 0Ch`): Android's while loop gives a pointer walk.
// (nvh2) The angles written as DEGTORAD(PLANE_..._ANGLE) change nothing (51 instructions).
// (du6, 2026-11-12) VC10 against Steam's 6fe1c0 (likely): there too the x term of the skirt's DotProducts loads the
// other vector first (`fld [esi + 44h]; fmul [ecx + 10h]` in Steam's where VC10 gives the reverse), for GetForward as
// well as GetRight, and the MAX/MIN expansions come in another order. Android's DotProduct(m_vecMoveSpeed, GetRight())
// is 4 instructions worse in cl 13; Android's `fRate * z` blends give cl 13 and VC10 the same bytes as these.
// (swaps, 2026-11-14) 1073 -> 8 bytes: Android's argument order for the right line, DotProduct(m_vecMoveSpeed,
// GetRight()), numbers its pair of argument temporaries the forward line's way round, so one count now turns both x
// terms and keeps the blends: 10 or 18 unused ints at the top (also 34-58 in steps of 8; 4-9 and 11-17 leave 16-37
// bytes, 19-26 over 1000). The ten nUnused ints are that count probe, kept so the draft shows how close it is. All that's
// left (masked diff) is the hydraulics test's load order: the original loads the member (`movzx eax`) before the
// fadd and the limit after, this the limit first; the Yoda test, `!(<)`, int32 casts and thrust as `(1 + t) * 0.5`,
// `0.5 * (t + 1)` or `/ 2.0f` all keep the 8 bytes at 10 and 18 ints, and 1-3 unused floats lose the blends.
// (frame, 2026-11-15) The rudder's and ailerons' angles are NOT fAngle in this build, whatever libGTASA's lines say: cl
// passes a named float local to a call through its slot (`fstp [fAngle]; mov ecx, [fAngle]; push ecx`, as both
// elevators here do, and as each libGTASA split does at its site), and the original pushes these three with `push ecx;
// ...; fstp [esp]`, the code of an expression argument. Written as fAngle, each gives fAngle stores and reloads there,
// which put it in a slot of its own with fSecondRetractAngleL (the original packs it with fExtendFlapAngle and
// fRotationDirn, live apart), and that repacks every 4-byte slot (1071-1537 bytes each, 2285 all three). So those
// three lines are this build's text, and libGTASA's separate fAngle lines are mobile's. The propeller as libGTASA
// writes it, `fRotationDirn * 2.0f * m_fPropellerAngle`, keeps the frame and is 8 bytes off: the hydraulics test's
// load order only (a temporary count, not the frame).
// (batch3, 2026-11-18) The propeller step and the second aileron's flap offset have Android's operand orders, as
// libGTASA's columns give them (1001: m_fEngineSpeed first; 1095: PLANE_FLAPS_MOVE_FLAP_DIST first); same bytes. With
// them the pad is still exactly 10 (0-9 and 11-14 leave 19-1161 bytes) and the bracket still 8 bytes at +aea.
// (unr, 2026-11-24) The pad's ten unused locals (FAKEMATCH #2371) are gone: ten values are held in used locals instead
// (wheelRatio, fPitch, fPropStep, nModelIndex, fGearDownLiftMult, fThrottle, fUpSpeed, fAbsDotProd, fStreakAlpha,
// nStreakId), which number the skirt DotProducts' argument temporaries as the pad did. Same bytes.
void CPlane::PreRender()
{
    int32 alpha = 255;
    CQuaternion quat;
    CMatrix matrix;
    CVector posn;
    CVector vecDirn;
    CVector vecDamageSkewDirn;
    CVector vecDamageSkewPos;
    float fAngle;
    RpAtomic *pRotorAtomic = NULL;
    RpAtomic **ppAtomicData = &pRotorAtomic;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CColModel &colModel = GetColModel();

    CVehicle::PreRender();

    if (GetModelIndex() == MODEL_VORTEX)
        DoHoverSuspensionRatios();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            float wheelRatio = m_aWheelRatios[i];
            ratio = (wheelRatio - ratio) / (1.0f - ratio);

            pModelInfo->GetWheelPosn(i, posn, true);
            float fHeight = posn.z + pHandling->fSuspensionUpperLimit;

            if (ratio > 0.0f)
                fHeight -= ratio * m_fSuspensionLength[i];

            if (fHeight > m_aWheelSuspensionHeights[i] ||
                (m_nPhysicalFlags.bUsingSpecialColModel && (hFlagsLocal & HF_HYDRAULICS_INSTALLED)))
                m_aWheelSuspensionHeights[i] = fHeight;
            else
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;

            if (GetModelIndex() == MODEL_ANDROM)
            {
                if (m_aWheelRatios[i] < 1.0f)
                {
                    float fGroundNormalFwd = DotProduct(m_aWheelColPoints[i].GetNormal(), GetMatrix().GetForward());
                    float fPitch = CMaths::ASin(MIN(1.0f, MAX(-1.0f, fGroundNormalFwd)));
                    m_aWheelPitchAngles[i] = -fPitch;
                }
                else
                    // the Andromada's wheels level off by 0.95 a frame in the air, here per time step (#4956,
                    // GTA_FIXES), as at PC's 25 fps
                    m_aWheelPitchAngles[i] *= CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
            }
        }
    }

    int nWheelOptions = WHEELMATRIX_NO_TILT;
    UpdateWheelMatrix(CAR_WHEEL_RR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_RF, nWheelOptions);
    if (GetModelIndex() == MODEL_HYDRA)
        nWheelOptions = WHEELMATRIX_NO_TILT | WHEELMATRIX_NO_STEER;
    UpdateWheelMatrix(CAR_WHEEL_LF, nWheelOptions);

    float fPropStep = m_fEngineSpeed * CTimer::GetTimeStep();
    m_fPropellerAngle += fPropStep;
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    if (GetStatus() <= STATUS_PHYSICS)
    {
        if (m_aCarNodes[PLANE_RUDDER])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_RUDDER]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_C_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.z = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            // the angle is the argument itself, not fAngle (#2371): see the note above PreRender
            quat.Set((RwV3d *)&vecDirn, m_fYawControl * (PLANE_RUDDER_ANGLE * PI / 180.0f));
            quat.Get(matrix.GetRwMatrix());

            if (GetModelIndex() == MODEL_VORTEX && m_aCarNodes[PLANE_MISC_B])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_MISC_B]), false);
                matrix.UpdateRW();
                quat.Get(matrix.GetRwMatrix());
            }
        }

        if (m_aCarNodes[PLANE_AILERON_R])
        {
            float fExtendFlapsMult = 1.0f;
            float fExtendFlapAngle = 0.0f;
            float fGearDownLiftMult = pFlyingHandling->fGearDownLiftMult;
            if (fGearDownLiftMult > 1.0f && CMaths::Abs(m_fLGearAngle) < 1.0f &&
                (m_aCarNodes[PLANE_GEAR_L] || m_aCarNodes[PLANE_GEAR_R]))
            {
                fExtendFlapsMult = 1.0f + PLANE_FLAPS_LENGTH_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
                fExtendFlapAngle = PLANE_FLAPS_ANGLE_MULT * (1.0f - CMaths::Abs(m_fLGearAngle));
            }

            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_AILERON_R]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_HOOKUP_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            // the angle is the argument itself, not fAngle (#2371): see the note above PreRender
            quat.Set((RwV3d *)&vecDirn, fExtendFlapAngle + m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f));
            quat.Get(matrix.GetRwMatrix());
            if (fExtendFlapsMult > 1.0f)
            {
                matrix.Update();
                if (vecDirn.x == 1.0f)
                    matrix.GetForward().y *= fExtendFlapsMult;
                else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_R))
                {
                    // the factor order is libGTASA's row 1071 (the constant's multiply at 42, the subtraction at 77)
                    posn.y += PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                    matrix.SetTranslateOnly(posn);
                }
                matrix.UpdateRW();
            }

            if (m_aCarNodes[PLANE_AILERON_L])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_AILERON_L]), false);
                matrix.UpdateRW();

                vecDirn.x *= -1.0f;

                // the angle is the argument itself, not fAngle (#2371): see the note above PreRender
                quat.Set((RwV3d *)&vecDirn, m_fRollControl * (PLANE_AILERON_ANGLE * PI / 180.0f) - fExtendFlapAngle);
                quat.Get(matrix.GetRwMatrix());
                if (fExtendFlapsMult > 1.0f)
                {
                    matrix.Update();
                    if (vecDirn.x == -1.0f)
                        matrix.GetForward().y *= fExtendFlapsMult;
                    else if (pModelInfo->GetOriginalCompPosition(posn, PLANE_AILERON_L))
                    {
                        posn.y +=
                            PLANE_FLAPS_MOVE_FLAP_DIST * colModel.GetBoundBox().m_vecMax.y * (1.0f - fExtendFlapsMult);
                        matrix.SetTranslateOnly(posn);
                    }
                    matrix.UpdateRW();
                }
            }
        }

        if (m_aCarNodes[PLANE_ELEVATOR_R])
        {
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_ELEVATOR_R]), false);
            matrix.UpdateRW();

            vecDirn = pModelInfo->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
            if (vecDirn.x == 0.0f && vecDirn.y == 0.0f && vecDirn.z == 0.0f)
                vecDirn.x = 1.0f;
            else
            {
                vecDirn -= matrix.GetTranslate();
                vecDirn.Normalise();
            }

            fAngle = m_fPitchControl * -(PLANE_ELEVATOR_ANGLE * PI / 180.0f);

            quat.Set((RwV3d *)&vecDirn, fAngle);
            quat.Get(matrix.GetRwMatrix());

            if (m_aCarNodes[PLANE_ELEVATOR_L])
            {
                matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_ELEVATOR_L]), false);
                matrix.UpdateRW();

                fAngle = m_fPitchControl * (PLANE_ELEVATOR_ANGLE * PI / 180.0f);

                vecDirn.x *= -1.0f;
                quat.Set((RwV3d *)&vecDirn, fAngle);
                quat.Get(matrix.GetRwMatrix());
            }
        }
    }

    int32 nCompStatic = PLANE_STATIC_PROP;
    int32 nCompMoving = PLANE_MOVING_PROP;
    float fRotationDirn = 1.0f;
    while (true)
    {
        if (m_aCarNodes[nCompStatic])
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2371).
            // the bracket adds the C2 temporary that orders the hydraulics test's loads
            SetComponentRotation(m_aCarNodes[nCompStatic], ROT_AXIS_Y, (fRotationDirn * m_fPropellerAngle) * 2.0f,
                                 true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aCarNodes[nCompStatic], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha);
        }

        if (m_aCarNodes[nCompMoving])
        {
            SetComponentRotation(m_aCarNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aCarNodes[nCompMoving], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, 0);
        }

        if (nCompStatic != PLANE_STATIC_PROP)
            break;

        nCompStatic = PLANE_STATIC_PROP2;
        nCompMoving = PLANE_MOVING_PROP2;
        fRotationDirn = -1.0f;
    }

    int nMainGearAxis = -1;
    int nSecondaryGearAxis = -1;
    float fRetractAngleL = 0.0f;
    float fRetractAngleR = 0.0f;
    float fSecondRetractAngleL = 0.0f;
    float fSecondRetractAngleR = 0.0f;
    int32 nModelIndex = GetModelIndex();
    switch (nModelIndex)
    {
    case MODEL_RUSTLER:
        nMainGearAxis = ROT_AXIS_Y;
        fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
        fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
        break;
    case MODEL_SHAMAL:
    case MODEL_AT400:
        nMainGearAxis = ROT_AXIS_Y;
        fRetractAngleL = -MUSTANG_UNDERCARRIGE_ANGLE;
        fRetractAngleR = MUSTANG_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        fSecondRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE_F2;
        break;
    case MODEL_HYDRA:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE;
        fRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        fSecondRetractAngleL = HARRIER_UNDERCARRIGE_ANGLE_F1;
        fSecondRetractAngleR = HARRIER_UNDERCARRIGE_ANGLE_F2;
        break;
    case MODEL_ANDROM:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = ANDROM_UNDERCARRIGE_ANGLE;
        fRetractAngleR = ANDROM_UNDERCARRIGE_ANGLE;
        nSecondaryGearAxis = ROT_AXIS_X;
        fSecondRetractAngleL = -ANDROM_UNDERCARRIGE_ANGLE;
        break;
    case MODEL_NEVADA:
        nMainGearAxis = ROT_AXIS_X;
        fRetractAngleL = NEVADA_UNDERCARRIGE_ANGLE;
        fRetractAngleR = NEVADA_UNDERCARRIGE_ANGLE;
        break;
    }

    if (nMainGearAxis > -1)
    {
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_L], nMainGearAxis, fRetractAngleL * CMaths::Abs(m_fLGearAngle),
                             true);
        SetComponentRotation(m_aCarNodes[PLANE_GEAR_R], nMainGearAxis, fRetractAngleR * CMaths::Abs(m_fLGearAngle),
                             true);
    }
    if (nSecondaryGearAxis > -1)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_A], nSecondaryGearAxis,
                             fSecondRetractAngleL * CMaths::Abs(m_fLGearAngle), true);
        if (fSecondRetractAngleR > 0.0)
            SetComponentRotation(m_aCarNodes[PLANE_MISC_B], nSecondaryGearAxis,
                                 fSecondRetractAngleR * CMaths::Abs(m_fLGearAngle), true);
    }

    if (GetModelIndex() == MODEL_ANDROM)
    {
        SetComponentRotation(m_aCarNodes[PLANE_MISC_B], ROT_AXIS_X, ANDROM_COL_ANGLE_MULT * m_nSuspensionHydraulics,
                             true);
    }
    else if (GetModelIndex() == MODEL_HYDRA)
    {
        float fNozzleAngle = HALFPI * m_nSuspensionHydraulics / HARRIER_NOZZLE_ROTATE_LIMIT;

        // the Harrier's nozzles are its middle-wheel frames
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_LM], ROT_AXIS_X, fNozzleAngle, true);
        SetComponentRotation(m_aCarNodes[CAR_WHEEL_RM], ROT_AXIS_X, fNozzleAngle, true);

        if (m_nVehicleFlags.bEngineOn)
        {
            float fThrottle = m_fThrottleControl + 1.0f;
            float thrust = fThrottle * 0.5f;

            if (m_nSuspensionHydraulics >= HARRIER_NOZZLE_SWITCH_LIMIT)
                DoHeliDustEffect(thrust, 2.0f);
            else
            {
                if (m_fxSysHeliDust)
                {
                    m_fxSysHeliDust->Kill();
                    m_fxSysHeliDust = NULL;
                    m_heliDustRatio = 0.0f;
                }
            }

            RwMatrix *pNozzleMat1 = RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_LM]);
            RwMatrix *pNozzleMat2 = RwFrameGetMatrix(m_aCarNodes[CAR_WHEEL_RM]);

            for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
            {
                RwMatrix *pParentMat = GetRwMatrix();
                if (pParentMat && m_fxSysNozzle[i] == NULL)
                {
                    CVector offset(0.0f, 0.0f, 0.0f);
                    m_fxSysNozzle[i] = g_fxMan.CreateFxSystem("jetthrust", (RwV3d *)&offset, pParentMat, false);
                    if (m_fxSysNozzle[i])
                    {
                        m_fxSysNozzle[i]->Play();
                        m_fxSysNozzle[i]->SetLocalParticles(true);
                        m_fxSysNozzle[i]->CopyParentMatrix();
                    }
                }
            }

            if (m_fxSysNozzle[0])
            {
                CVector offset0(0.7f, -0.45f, 0.05f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat1;
                // Fix from SilentPatch (MIT, by Silent; by B1ack_Wh1te): the product's RwMatrix flags are cleared.
                // CMatrix's operator* leaves them (the word after the right vector) as the stack had them, and the jet
                // system copies them with the matrix, so where they held rwMATRIXINTERNALIDENTITY RenderWare took the
                // nozzle's matrix for the identity and drew the Hydra's thrust at the map's origin (thrusters missing)
                rwMatrixSetFlags((RwMatrix *)&nozzleMat, 0);
                m_fxSysNozzle[0]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[0]->SetOffsetPos((RwV3d *)&offset0);
                m_fxSysNozzle[0]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[1])
            {
                CVector offset1(-0.82f, -0.45f, 0.05f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat1;
                rwMatrixSetFlags((RwMatrix *)&nozzleMat, 0);  // Fix from SilentPatch (MIT, by Silent): as nozzle 0's
                m_fxSysNozzle[1]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[1]->SetOffsetPos((RwV3d *)&offset1);
                m_fxSysNozzle[1]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[2])
            {
                CVector offset2(0.63f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat2;
                rwMatrixSetFlags((RwMatrix *)&nozzleMat, 0);  // Fix from SilentPatch (MIT, by Silent): as nozzle 0's
                m_fxSysNozzle[2]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[2]->SetOffsetPos((RwV3d *)&offset2);
                m_fxSysNozzle[2]->SetConstTime(true, thrust);
            }

            if (m_fxSysNozzle[3])
            {
                CVector offset3(-0.75f, -0.45f, 0.07f);
                CMatrix nozzleMat = GetMatrix() * *(CMatrix *)pNozzleMat2;
                rwMatrixSetFlags((RwMatrix *)&nozzleMat, 0);  // Fix from SilentPatch (MIT, by Silent): as nozzle 0's
                m_fxSysNozzle[3]->SetMatrix((RwMatrix *)&nozzleMat);
                m_fxSysNozzle[3]->SetOffsetPos((RwV3d *)&offset3);
                m_fxSysNozzle[3]->SetConstTime(true, thrust);
            }
        }
        else
        {
            for (int32 i = 0; i < HARRIER_NUM_NOZZLES; i++)
            {
                if (m_fxSysNozzle[i])
                {
                    m_fxSysNozzle[i]->Kill();
                    m_fxSysNozzle[i] = NULL;
                }
            }

            if (m_fxSysHeliDust)
            {
                m_fxSysHeliDust->Kill();
                m_fxSysHeliDust = NULL;
                m_heliDustRatio = 0.0f;
            }
        }
    }
    else if (GetModelIndex() == MODEL_VORTEX)
    {
        if (m_aCarNodes[PLANE_MISC_A])
        {
            CColModel &colModel = GetColModel();
            CCollisionData *pColData = colModel.GetCollisionData();

            CVector wheelPosn;
            pModelInfo->GetWheelPosn(0, wheelPosn, false);
            matrix.Attach(RwFrameGetMatrix(m_aCarNodes[PLANE_MISC_A]), false);

            static float SKIRT_DRAG_SHEAR_MULT = 2.0f;
            static float SKIRT_DRAG_SHEAR_LIMIT = 0.3f;
            matrix.GetUp().y = CLAMP(SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()),
                                     -SKIRT_DRAG_SHEAR_LIMIT, SKIRT_DRAG_SHEAR_LIMIT);
            matrix.GetUp().x = CLAMP(SKIRT_DRAG_SHEAR_MULT * DotProduct(m_vecMoveSpeed, GetMatrix().GetRight()),
                                     -SKIRT_DRAG_SHEAR_LIMIT, SKIRT_DRAG_SHEAR_LIMIT);

            static float SKIRT_LEAN_BLEND_RATE = 0.9f;
            float fRate = CMaths::Pow(SKIRT_LEAN_BLEND_RATE, CTimer::GetTimeStep());

            float fAveFwdDiffZ =
                ((m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL] - m_aWheelSuspensionHeights[REAR_LEFT_WHEEL]) +
                 (m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] - m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL])) *
                0.5f;
            fAveFwdDiffZ /= pColData->m_pLineArray[FRONT_LEFT_WHEEL].m_vecStart.y -
                            pColData->m_pLineArray[REAR_LEFT_WHEEL].m_vecStart.y;

            static float SKIRT_LEAN_SHEAR_FWD_LIMIT = 0.1f;
            if (fAveFwdDiffZ > SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = SKIRT_LEAN_SHEAR_FWD_LIMIT;
            else if (fAveFwdDiffZ < -SKIRT_LEAN_SHEAR_FWD_LIMIT)
                fAveFwdDiffZ = -SKIRT_LEAN_SHEAR_FWD_LIMIT;

            // fRate first in the three blends, as in Android's text and libGTASA's rows (1376/1388/1398: the first
            // multiply 5 columns after the right-hand side's start), and 0.5f first in fAveWheelZ's divisor (1392)
            matrix.GetForward().z = fRate * matrix.GetForward().z + (1.0f - fRate) * fAveFwdDiffZ;

            float fAveRightDiffZ =
                ((m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL] - m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL]) +
                 (m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL] - m_aWheelSuspensionHeights[REAR_LEFT_WHEEL])) *
                0.5f;
            fAveRightDiffZ /= pColData->m_pLineArray[REAR_RIGHT_WHEEL].m_vecStart.x -
                              pColData->m_pLineArray[REAR_LEFT_WHEEL].m_vecStart.x;

            static float SKIRT_LEAN_SHEAR_SIDE_LIMIT = 0.1f;
            if (fAveRightDiffZ > SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = SKIRT_LEAN_SHEAR_SIDE_LIMIT;
            else if (fAveRightDiffZ < -SKIRT_LEAN_SHEAR_SIDE_LIMIT)
                fAveRightDiffZ = -SKIRT_LEAN_SHEAR_SIDE_LIMIT;

            matrix.GetRight().z = fRate * matrix.GetRight().z + (1.0f - fRate) * fAveRightDiffZ;

            float fAveWheelZ =
                (((m_aWheelSuspensionHeights[REAR_RIGHT_WHEEL] + m_aWheelSuspensionHeights[REAR_LEFT_WHEEL]) +
                  m_aWheelSuspensionHeights[FRONT_RIGHT_WHEEL]) +
                 m_aWheelSuspensionHeights[FRONT_LEFT_WHEEL]) *
                0.25f;
            fAveWheelZ = 1.0f - (fAveWheelZ - wheelPosn.z) / (0.5f * pModelInfo->m_wheelScale);

            static float SKIRT_SCALE_Z_MAX_LIMIT = 1.3f;
            if (fAveWheelZ > SKIRT_SCALE_Z_MAX_LIMIT)
                fAveWheelZ = SKIRT_SCALE_Z_MAX_LIMIT;

            matrix.GetUp().z = fRate * matrix.GetUp().z + (1.0f - fRate) * fAveWheelZ;

            matrix.UpdateRW();
        }
    }

    static float PLANE_BOUNCE_PANEL_RETURN_MULT = 0.03f;
    static float PLANE_BOUNCE_PANEL_DAMP_MULT = 0.98f;
    for (int i = 0; i < 3; i++)
    {
        if (BouncingPanels[i].GetCompIndex() > -1)
            BouncingPanels[i].ProcessPanel(this, m_aCarNodes[BouncingPanels[i].GetCompIndex()], m_vecOldMoveSpeed,
                                           m_vecOldTurnSpeed, PLANE_BOUNCE_PANEL_RETURN_MULT,
                                           PLANE_BOUNCE_PANEL_DAMP_MULT);
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    if (GetModelIndex() == MODEL_VORTEX)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_CAR);
    else if (GetModelIndex() == MODEL_AT400 || GetModelIndex() == MODEL_ANDROM)
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_HUGEPLANE);
    else
        CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_PLANE);

    if (!m_nVehicleFlags.bIsDrowning && GetModelIndex() != MODEL_VORTEX && GetModelIndex() != MODEL_RCBARON)
    {
        float fUpSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetUp());
        float dotProd = fUpSpeed * pFlyingHandling->fAttackLiftMult * 6400.0f;
        float fAbsDotProd = CMaths::Abs(dotProd);
        dotProd = fAbsDotProd - 32.0f;
        float fStreakAlpha = MAX(0.0f, dotProd);
        // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); 256 and more wrap
        uint8 alpha = (uint8)ClFtol(fStreakAlpha);

        CVector wingOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_MISC_D_POSN);
        CVector wingOffset2 = wingOffset;
        wingOffset2.x -= 0.1f;

        CVector wingPos1 = GetMatrix() * wingOffset;
        CVector wingPos2 = GetMatrix() * wingOffset2;
        u_native nStreakId = (u_native)this;
        CMotionBlurStreaks::RegisterStreak(nStreakId, 255, 255, 255, alpha, wingPos1, wingPos2);

        wingOffset.x = -wingOffset.x;
        wingOffset2.x = -wingOffset2.x;
        wingPos1 = GetMatrix() * wingOffset;
        wingPos2 = GetMatrix() * wingOffset2;
        CMotionBlurStreaks::RegisterStreak((u_native)this + 1, 255, 255, 255, alpha, wingPos1, wingPos2);
    }

    // A fix of PC's own frame-rate dependence (#4956): the crop duster's spray and the stunt plane's smoke, one
    // particle a frame in PC, as often as at 25 fps
    if (m_fxActive && FxParticlesThisFrame(PLANE_SMOKE_PUFFS_PER_FRAME, RandomSeed) > 0)
    {
        if (GetModelIndex() == MODEL_CROPDUST)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 1.0f, 1.0f, 0.2f);
            CVector cropSprayOffset(0.0f, -0.5f, -0.5f);
            CVector pos = GetMatrix() * cropSprayOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            vel.z -= 3.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((RwV3d *)&pos, (RwV3d *)&vel, 0.0f, &fxMults, FX_NO_ZROT,
                                               FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
        else if (GetModelIndex() == MODEL_STUNT)
        {
            FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, 0.4f, 1.0f, 1.0f, 0.3f);
            CVector smokeOffset(0.0f, -5.0f, 0.0f);
            CVector pos = GetMatrix() * smokeOffset;
            CVector vel = m_vecMoveSpeed * 10.0f;
            g_fx.m_fxSysSmokeHuge->AddParticle((RwV3d *)&pos, (RwV3d *)&vel, 0.0f, &fxMults, FX_NO_ZROT,
                                               FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }

    if (GetModelIndex() == MODEL_SKIMMER && m_nPhysicalFlags.bIsInWater)
        DoBoatSplashes(GunElevation);

    // Fix from SilentPatch (MIT, by Silent): flaps the models have that PC never moved follow the ones it moves. The
    // Beagle's other elevator half is the frame its model names gear_l (PLANE_GEAR_L), which turns as elevator_r does;
    // the Stuntplane's upper wing ailerons are its misc_a and misc_b, which turn as the lower ones do. (The Dodo's
    // elevator, a frame its model names "elevator", is found by the hierarchy typo fix)
    if (GetModelIndex() == MODEL_BEAGLE)
    {
        CopyFrameRotation(m_aCarNodes[PLANE_ELEVATOR_R], m_aCarNodes[PLANE_GEAR_L]);
    }
    else if (GetModelIndex() == MODEL_STUNT)
    {
        CopyFrameRotation(m_aCarNodes[PLANE_AILERON_L], m_aCarNodes[PLANE_MISC_A]);
        CopyFrameRotation(m_aCarNodes[PLANE_AILERON_R], m_aCarNodes[PLANE_MISC_B]);
    }
}

void CPlane::Render()
{
    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;  // seen in the last 3 s

    CVehicle::Render();
}

void CPlane::IsAlreadyFlying()
{
    m_OnGroundTimer = CTimer::GetTimeInMilliseconds() - 20000;
}

void CPlane::Fix()
{
    Damage.ResetDamageStatus();

    if (pHandling->mFlags & MF_NO_DOORS)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
        Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
    }

    m_nVehicleFlags.bIsDamaged = false;

    // Fix from SilentPatch (MIT, by Silent): a fixed plane's moving parts stop bouncing. Damage sets its rudder,
    // elevators and ailerons swinging as bouncing panels (CPlane::VehicleDamage), which PC's Fix left as they were.
    // The Vortex keeps panel 0, which its constructor set up
    for (int32 i = GetModelIndex() == MODEL_VORTEX ? 1 : 0; i < NUM_BOUNCING_PANELS; i++)
    {
        BouncingPanels[i].m_nComponentIndex = -1;
    }
}

void CPlane::SetupDamageAfterLoad()
{
    m_nVehicleFlags.bIsDamaged = false;
}

void CPlane::SetGearUp()
{
    m_fLGearAngle = 1.0f;
    m_fAirResistance = pFlyingHandling->fGearUpResMult * (pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f);

    Damage.m_Wheel[FRONT_LEFT_WHEEL] = DT_WHEEL_MISSING;
    Damage.m_Wheel[REAR_LEFT_WHEEL] = DT_WHEEL_MISSING;
    Damage.m_Wheel[FRONT_RIGHT_WHEEL] = DT_WHEEL_MISSING;
    Damage.m_Wheel[REAR_RIGHT_WHEEL] = DT_WHEEL_MISSING;
}

void CPlane::SetGearDown()
{
    m_fLGearAngle = 0.0f;
    m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;

    Damage.m_Wheel[FRONT_LEFT_WHEEL] = DT_WHEEL_INTACT;
    Damage.m_Wheel[REAR_LEFT_WHEEL] = DT_WHEEL_INTACT;
    Damage.m_Wheel[FRONT_RIGHT_WHEEL] = DT_WHEEL_INTACT;
    Damage.m_Wheel[REAR_RIGHT_WHEEL] = DT_WHEEL_INTACT;
}

void CPlane::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    // nothing here writes it, as with CBmx's. It's OpenDoor's static: the original has it after the file's header
    // constants, in a section of its own (c1cafc). Its name is libGTASA's: the DWARF's one static of CPlane::OpenDoor
    // is `bool TEST_SLIDE_DOOR_CODE` (1803, its DIE before the parameters, no location: clang folded it; Android :1502)
    CAutomobile::OpenDoor(pPed, index, DoorID, timeRatio, bPlaySoundSample);

    // declared after the call: libGTASA's DWARF has it on 1803, the call's row is 1801:15
    static bool TEST_SLIDE_DOOR_CODE;

    if (GetModelIndex() == MODEL_STUNT && TEST_SLIDE_DOOR_CODE)
    {
        CMatrix matrix(RwFrameGetMatrix(m_aCarNodes[index]), false);
        CVector posn = matrix.GetTranslate();
        posn.y += Door[DoorID].m_fAngle - Door[DoorID].m_fPrevAngle;
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

// GetATanOfXY's y difference is in parentheses: without them the `add esp, 8` after FindPlayerCoors comes right after
// the `fild`, where the original has it just before the arguments to GetATanOfXY (with the x difference in parentheses
// too, 10 bytes). DoPlaneGenerationAndRemoval below only matches with this body ahead of it in the file (#1668)
void CPlane::FindPlaneCreationCoors(CVector *pCoors, CVector *pTargetCoors, float *pPlaneOrientation,
                                    float *pFlightHeight, bool bBigPlane)
{
    Int32 IncreasedHeight = 0;
    float CreateDist, BaseHeight;

    if (bBigPlane)
    {
        CreateDist = PLANE_BIG_CREATE_DIST;
        BaseHeight = PLANE_BIG_BASE_HEIGHT;
    }
    else
    {
        CreateDist = PLANE_CREATE_DIST;
        BaseHeight = PLANE_BASE_HEIGHT;
    }

    bool bClearRun = false;
    while (!bClearRun && IncreasedHeight < PLANE_CREATE_MAX_EXTRA_HEIGHT)
    {
        float RandomAngle;
        RandomAngle = DEGTORAD(CGeneral::GetRandomNumber() % 360);
        *pCoors = FindPlayerCoors();
        *pFlightHeight = BaseHeight + (CGeneral::GetRandomNumber() & 15) + IncreasedHeight;
        pCoors->x += CreateDist * CMaths::Cos(RandomAngle);
        pCoors->y += CreateDist * CMaths::Sin(RandomAngle);
        pCoors->z = *pFlightHeight + pCoors->z;
        *pTargetCoors = FindPlayerCoors();
        *pTargetCoors += (20.0f + (CGeneral::GetRandomNumber() & 31)) * TheCamera.m_cameraMatrix.GetForward();
        pTargetCoors->z += *pFlightHeight;
        *pPlaneOrientation = CGeneral::GetATanOfXY(pTargetCoors->x - pCoors->x, pTargetCoors->y - pCoors->y);

        CVector VecEnd = *pTargetCoors + (*pTargetCoors - *pCoors);
        CWorld::AdvanceCurrentScanCode();
        CColBox NotUsed;
        CColSphere Sphere;
        Sphere.Set(15.0f, *pCoors, 0, 0, COL_LIGHTING_FULL);
        // Fix from SilentPatch (MIT, by Silent): CheckCameraCollisionBuildings takes a sector's numbers, as
        // CCollision::BuildCacheOfCameraCollision gives them, and PC passes the plane's position, which
        // CWorld::GetSector clamps to the map's edge sectors: the 15 m sphere was never tested against the buildings
        // around the plane, so it could be made inside one and crash at once
        if (CWorld::GetIsLineOfSightClear(*pCoors, VecEnd, true, false, false, false, false, false, false) &&
            !CCollision::CheckCameraCollisionBuildings((int32)SECTOR_FROM_COORD(pCoors->x),
                                                       (int32)SECTOR_FROM_COORD(pCoors->y), &NotUsed, &Sphere, &Sphere,
                                                       &Sphere))
            bClearRun = true;
        else
            IncreasedHeight += PLANE_CREATE_HEIGHT_STEP;
    }

    *pFlightHeight += PLANE_CREATE_EXTRA_HEIGHT;
    pTargetCoors->z += PLANE_CREATE_EXTRA_HEIGHT;
}

Int32 CPlane::CountPlanesAndHelis()
{
    Int32 Number = 0;
    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);
        if (pVehicle)
        {
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                Number++;
        }
    }
    return Number;
}

// Android's literals: the original's file has them as __real@ constants among its own (871a78-871ab0), each
// function's last used first, where named constants would be in the file's .rdata
bool CPlane::AreWeInNoPlaneZone()
{
    CVector TestCoors = TheCamera.GetPosition();

    // libGTASA's DWARF inlines operator- here (1916), and the row's `<` at column 66 is where Android's literals put it
    if ((TestCoors - CVector(-1073.0f, -675.0f, 50.0f)).Magnitude() < 200.0f)
        return true;

    if (TestCoors.x > -2743.0f && TestCoors.x < -2626.0f && TestCoors.y > 1300.0f && TestCoors.y < 2200.0f)
        return true;

    if (TestCoors.x > -1668.0f && TestCoors.x < -1122.0f && TestCoors.y > 541.0f && TestCoors.y < 1118.0f)
        return true;

    return false;
}

bool CPlane::AreWeInNoBigPlaneZone()
{
    CVector TestCoors = TheCamera.GetPosition();

    // Android's form, which matches with its literals (#3464 had it 103 bytes off with named constants)
    if ((TestCoors - CVector(1522.0f, -1237.0f, 0.0f)).Magnitude2D() < 800.0f)
        return true;

    if ((TestCoors - CVector(-1836.0f, 659.0f, 0.0f)).Magnitude2D() < 800.0f)
        return true;

    return false;
}

// Android's names and locals; PC tests `< 5`, `> 3`, `< 2 && > 4`, `< 1` where Android has `<= 4`, `>= 4`,
// `== 1 && >= 5`, `<= 0`, tests CGame::currArea first and picks the big plane with a switch
void CPlane::DoPlaneGenerationAndRemoval()
{
    if ((CTimer::m_FrameCounter & 31) == 30 && GenPlane_Active)
    {
        Int32 NumPlanesAndHelis = CountPlanesAndHelis();
        switch (GenPlane_Status)
        {
        case PGEN_NOPLANE:
            if (CGame::currArea == AREA_MAIN_MAP && NumPlanesAndHelis < PLANE_GEN_MAX_PLANES_AND_HELIS && !AreWeInNoPlaneZone() &&
                !CCutsceneMgr::IsCutsceneProcessing())
            {
                if (FindPlayerPed()->GetWantedLevel() > WANTED_LEVEL3 && FindPlayerVehicle() &&
                    (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                     FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_HELI))
                {
                    if (FindPlayerVehicle()->GetModelIndex() != MODEL_AT400 &&
                        FindPlayerVehicle()->GetModelIndex() != MODEL_ANDROM)
                    {
                        // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() >
                        // GenPlane_LastTimeGenerated + ...` here and below, so after the clock wrapped at 2^32 ms
                        // (49.7 days, which a save carries on) no plane was made until it came back round past the
                        // last one's time. The time since the last one (only ever the clock's time, or 0) is now
                        // the unsigned difference, the same below the wrap
                        if (CTimer::GetTimeInMilliseconds() - GenPlane_LastTimeGenerated > PLANE_GEN_POLICE_PLANE_TIME)
                        {
                            Int32 NumPolicePlanes = 0;
                            CVehiclePool &VehPool = CPools::GetVehiclePool();
                            CVehicle *pVehicle;
                            int32 i = VehPool.GetSize();
                            while (i--)
                            {
                                pVehicle = VehPool.GetSlot(i);
                                if (pVehicle)
                                {
                                    if (pVehicle->AutoPilot.Mission == CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE)
                                        NumPolicePlanes++;
                                }
                            }

                            if (NumPolicePlanes < 1 ||
                                (NumPolicePlanes < 2 && FindPlayerPed()->GetWantedLevel() > WANTED_LEVEL4))
                            {
                                GenPlane_ModelIndex = MODEL_HYDRA;
                                GenPlane_Status = PGEN_PLANEPENDING;
                            }
                        }
                    }
                }

                if (NumPlanesAndHelis < 1)
                {
                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if ((CWeather::WeatherRegion == WEATHERREGION_DEFAULT ||
                             CWeather::WeatherRegion == WEATHERREGION_DESERT) &&
                            CWeather::OldWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CWeather::NewWeatherType != WEATHER_SANDSTORM_DESERT &&
                            !(FindPlayerVehicle() &&
                              (FindPlayerVehicle()->GetVehicleAppearance() == APR_HELI ||
                               FindPlayerVehicle()->GetVehicleAppearance() == APR_PLANE)) &&
                            CTimer::GetTimeInMilliseconds() - GenPlane_LastTimeGenerated > PLANE_GEN_SMALL_PLANE_TIME)
                        {
                            switch (CGeneral::GetRandomNumber() & 7)
                            {
                            case 0:
                            case 1:
                            case 2:
                            case 7:
                                GenPlane_ModelIndex = MODEL_RUSTLER;
                                break;
                            case 3:
                            case 4:
                                GenPlane_ModelIndex = MODEL_CROPDUST;
                                break;
                            case 5:
                            case 6:
                                GenPlane_ModelIndex = MODEL_BEAGLE;
                                break;
                            }
                            GenPlane_Status = PGEN_PLANEPENDING;
                        }
                    }

                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CPopCycle::m_bCurrentZoneIsGangArea && !CTheScripts::IsPlayerOnAMission())
                        {
                            if (CTimer::GetTimeInMilliseconds() - GenPlane_LastTimeGenerated > PLANE_GEN_GANG_HELI_TIME)
                            {
                                GenPlane_Status = PGEN_PLANEPENDING;
                                GenPlane_ModelIndex = MODEL_POLMAV;
                            }
                        }
                    }

                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CGameLogic::LaRiotsActiveHere())
                        {
                            GenPlane_Status = PGEN_PLANEPENDING;
                            GenPlane_ModelIndex = MODEL_POLMAV;
                        }
                    }
                    if (GenPlane_Status == PGEN_NOPLANE)
                    {
                        if (CWeather::WeatherRegion != WEATHERREGION_DEFAULT &&
                            CWeather::WeatherRegion != WEATHERREGION_DESERT && !CPopCycle::m_bCurrentZoneIsGangArea &&
                            CWeather::OldWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CWeather::NewWeatherType != WEATHER_SANDSTORM_DESERT &&
                            CTimer::GetTimeInMilliseconds() - GenPlane_LastTimeGenerated > PLANE_GEN_BIG_PLANE_TIME &&
                            !AreWeInNoBigPlaneZone() &&
                            !(FindPlayerVehicle() &&
                              (FindPlayerVehicle()->GetVehicleAppearance() == APR_HELI ||
                               FindPlayerVehicle()->GetVehicleAppearance() == APR_PLANE)))
                        {
                            switch (CGeneral::GetRandomNumber() & 1)
                            {
                            case 0:
                                GenPlane_ModelIndex = MODEL_AT400;
                                break;
                            case 1:
                                GenPlane_ModelIndex = MODEL_ANDROM;
                                break;
                            }
                            GenPlane_Status = PGEN_PLANEPENDING;
                        }
                    }
                }
            }
            else
                GenPlane_LastTimeGenerated = CTimer::GetTimeInMilliseconds();
            break;
        case PGEN_PLANEPENDING:
            if (!CStreaming::HasModelLoaded(GenPlane_ModelIndex))
            {
                CStreaming::RequestModel(GenPlane_ModelIndex, STRFLAG_FORCE_LOAD);
            }
            else
            {
                if (GenPlane_ModelIndex == MODEL_POLMAV)
                {
                    CVector Coors, TargetCoors;
                    float PlaneOrientation, FlightHeight;
                    FindPlaneCreationCoors(&Coors, &TargetCoors, &PlaneOrientation, &FlightHeight, false);

                    CHeli *pHeli = new CHeli(GenPlane_ModelIndex, RANDOM_VEHICLE);
                    pHeli->SetPosition(Coors);
                    pHeli->SetMatrixForOrientation(PlaneOrientation);
                    CCarCtrl::JoinCarWithRoadSystem(pHeli);
                    pHeli->m_aWheelAngularVelocity[1] = HELI_ROTOR_MAX_SPEED;
                    pHeli->SetStatus(STATUS_PHYSICS);

                    CWorld::Add(pHeli);

                    pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLYINDIRECTION;
                    pHeli->m_FlightDirection = PlaneOrientation;
                    pHeli->m_LowestFlightHeight = FlightHeight;
                    pHeli->m_MinHeightAboveTerrain = FlightHeight;
                    float FlightSpeed = 2.0f / 3.0f;
                    pHeli->SetMoveSpeed(CMaths::Cos(PlaneOrientation) * FlightSpeed,
                                        CMaths::Sin(PlaneOrientation) * FlightSpeed, 0.0f);
                    pHeli->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                    pHeli->ExtendedRemovalRange = CAR_MAX_EXTENDED_REMOVAL_RANGE;
                    pHeli->AutoPilot.CruiseSpeed = PLANE_GEN_HELI_CRUISE_SPEED;
                    pHeli->SetEngineOn(true);

                    Int32 Random = CGeneral::GetRandomNumber() % 2;
                    switch (Random)
                    {
                    case 0:
                    {
                        CVehicle *pVictimCar =
                            CWorld::FindUnsuspectingTargetCar(pHeli->GetPosition(), FindPlayerCoors());
                        if (pVictimCar)
                        {
                            pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FOLLOW_ENTITY;
                            pHeli->AutoPilot.pTargetEntity = pVictimCar;
                            REGREF(pVictimCar, &pHeli->AutoPilot.pTargetEntity);
                            pHeli->m_nHeliFlags.bUseSearchLightOnTarget = true;
                            pHeli->AutoPilot.bWarnTargetEntity = true;
                            pHeli->AutoPilot.bLeaveAfterAWhile = true;
                        }
                        break;
                    }
                    case 1:
                    {
                        CPed *pVictimPed = CWorld::FindUnsuspectingTargetPed(pHeli->GetPosition(), FindPlayerCoors());
                        if (pVictimPed)
                        {
                            pHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FOLLOW_ENTITY;
                            pHeli->AutoPilot.pTargetEntity = pVictimPed;
                            REGREF(pVictimPed, &pHeli->AutoPilot.pTargetEntity);
                            pHeli->m_nHeliFlags.bUseSearchLightOnTarget = true;
                            pHeli->AutoPilot.bWarnTargetEntity = true;
                            pHeli->AutoPilot.bLeaveAfterAWhile = true;
                            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pVictimPed);
                            if (pPedGroup && pPedGroup->GetGroupCreatedBy() != CPedGroup::MISSION_GROUP)
                            {
                                CEventDanger eventDanger(pHeli, 200.0f);
                                eventDanger.SetResponseTaskType(CTaskTypes::TASK_GROUP_FLEE_THREAT);
                                pPedGroup->GetGroupIntelligence()->AddEvent(eventDanger);
                            }
                            // Fix from SilentPatch (MIT, by Silent): in a mission during the riots, the player's
                            // recruited homies ran off. The riot police Maverick picks a ped near the player to follow,
                            // and a ped of a mission group, which the player's group is (CPlayerPed's constructor),
                            // was told to flee it on its own, so the homie left the group. On a mission, a mission
                            // group's ped (any ped with a group, here) isn't told to flee
                            else if (!(pPedGroup && CTheScripts::IsPlayerOnAMission()) && !pVictimPed->IsPlayer() &&
                                     pVictimPed->GetCharCreatedBy() != MISSION_CHAR &&
                                     pVictimPed->GetPedType() != PEDTYPE_COP)
                            {
                                CEventDanger eventDanger(pHeli, 200.0f);
                                eventDanger.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_SMART_FLEE_ENTITY);
                                pVictimPed->GetPedIntelligence()->AddEvent(eventDanger, false);
                            }
                        }
                        break;
                    }
                    }
                }
                else
                {
                    CVector Coors, TargetCoors;
                    float PlaneOrientation, FlightHeight;
                    bool bBigPlane = GenPlane_ModelIndex == MODEL_AT400 || GenPlane_ModelIndex == MODEL_ANDROM;
                    FindPlaneCreationCoors(&Coors, &TargetCoors, &PlaneOrientation, &FlightHeight, bBigPlane);

                    CPlane *pPlane = new CPlane(GenPlane_ModelIndex, RANDOM_VEHICLE);
                    pPlane->SetPosition(Coors);
                    pPlane->m_TakeOffDirection = PlaneOrientation;
                    pPlane->SetMatrixForOrientation(PlaneOrientation);
                    CCarCtrl::JoinCarWithRoadSystem(pPlane);
                    pPlane->SetStatus(STATUS_PHYSICS);

                    CWorld::Add(pPlane);

                    pPlane->AutoPilot.Mission = CAutoPilot::MISSION_PLANE_FLYINDIRECTION;
                    pPlane->m_FlightDirection = PlaneOrientation;
                    pPlane->m_FlightDirectionAvoidingTerrain = PlaneOrientation;
                    pPlane->m_LowestFlightHeight = FlightHeight;
                    pPlane->m_MinHeightAboveTerrain = FlightHeight;
                    float FlightSpeed = 2.0f / 3.0f;
                    pPlane->SetMoveSpeed(CMaths::Cos(PlaneOrientation) * FlightSpeed,
                                         CMaths::Sin(PlaneOrientation) * FlightSpeed, 0.0f);
                    pPlane->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                    if (bBigPlane || (GenPlane_ModelIndex == MODEL_HYDRA))
                    {
                        pPlane->ExtendedRemovalRange = PLANE_GEN_BIG_REMOVAL_RANGE;
                        if (bBigPlane)
                            pPlane->SetUsesCollision(false);
                    }
                    else
                    {
                        pPlane->ExtendedRemovalRange = PLANE_GEN_REMOVAL_RANGE;
                    }

                    if (GenPlane_ModelIndex == MODEL_HYDRA)
                    {
                        pPlane->AutoPilot.Mission = CAutoPilot::MISSION_PLANE_ATTACK_PLAYER_POLICE;
                        pPlane->m_nSuspensionHydraulics = 0;
                    }
                    pPlane->SetGearUp();
                    pPlane->SetEngineOn(true);

                    CStreaming::SetModelIsDeletable(GenPlane_ModelIndex);
                    CStreaming::SetModelTxdIsDeletable(GenPlane_ModelIndex);
                }

                GenPlane_LastTimeGenerated = CTimer::GetTimeInMilliseconds();
                GenPlane_Status = PGEN_NOPLANE;
            }
            break;
        }
    }
}

void CPlane::InitPlaneGenerationAndRemoval()
{
    GenPlane_Status = PGEN_NOPLANE;
    GenPlane_LastTimeGenerated = 0;
    GenPlane_Active = true;
}

void CPlane::SwitchAmbientPlanes(bool bActive)
{
    if (GenPlane_Active && !bActive)
    {
        CVehiclePool &VehPool = CPools::GetVehiclePool();
        CVehicle *pVehicle;
        int32 i = VehPool.GetSize();
        while (i--)
        {
            pVehicle = VehPool.GetSlot(i);
            if (pVehicle)
            {
                if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                {
                    if (pVehicle->GetVehicleCreatedBy() == RANDOM_VEHICLE)
                    {
                        CWorld::Remove(pVehicle);
                        delete pVehicle;
                    }
                }
            }
        }
    }

    GenPlane_Active = bActive;
}

void CPlane::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER)
    {
        if (AutoPilot.Mission != CAutoPilot::MISSION_PLANE_CRASH_AND_BURN && GetModelIndex() != MODEL_RCBARON)
        {
            AutoPilot.Mission = CAutoPilot::MISSION_PLANE_CRASH_AND_BURN;
            m_nHealth = 0.0f;
            return;
        }
    }

    if (pCulprit == FindPlayerPed() || pCulprit == FindPlayerVehicle())
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += BLOWN_UP_VEHICLE_HAVOC;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 10.0f;
        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % BLOWN_UP_VEHICLE_PROPERTY_SPREAD +
                                                      BLOWN_UP_VEHICLE_PROPERTY_MIN);
    }

    if (GetStatus() == STATUS_PLAYER)
    {
        if (pDriver)
            pDriver->m_nPedFlags.bDontRender = true;

        for (int32 i = 0; i < MAX_PASSENGERS; i++)
        {
            if (pPassengers[i])
                pPassengers[i]->m_nPedFlags.bDontRender = true;
        }

        m_nFlags.bUsesCollision = false;
        m_nFlags.bIsVisible = false;
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }

    SetStatus(STATUS_WRECKED);

    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCBARON)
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
    BombOnBoard = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;
    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    m_fxActive = false;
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

    if (GetModelIndex() == MODEL_RCBARON)
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_TINY, GetPosition(), 0, true, -1.0f, false);
    else
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_HELI, GetPosition(), 0, true, -1.0f, false);
}
