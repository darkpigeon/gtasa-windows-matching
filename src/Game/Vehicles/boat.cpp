#include <string.h>
#include <stdio.h>
// Camera.h ahead of handlingMgr.h (Boat.h's): the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f and 50.0f
// (872178), and its initialisers have MIN_HORIZONTAL_ACCEL's first (853ff0)
#include "../Core/Camera.h"
#include "Boat.h"
#include "Heli.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/PlayerPed.h"
#include "Planes.h"
#include "../Control/carai.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/Object.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Weapons/explosion.h"
#include "../Core/ModelIds.h"

// Maths.h's DEGTORAD: libGTASA's row 782:25 puts the multiply and the divide in one column (was
// `(pHandling->fSteeringLock * PI / 180.0f)`)


// gpWaterRaster, the water's raster (Android gets it from gpWaterTex)
#include "WaterLevel.h"

// Beyond this distance from the player an abandoned or wrecked boat stops dead
static const float SECOND_LOD_DISTANCE = 150.0f;

float CBoat::MAX_WAKE_LENGTH = 50.0f;
float CBoat::MIN_WAKE_INTERVAL = 2.0f;
float CBoat::WAKE_LIFETIME = 150.0f;
float fShapeLength = 0.4f;
float fShapeTime = 0.05f;
float fRangeMult = 0.6f;

// defined last to first of the original's .bss (c278f8-c279cf), as the precompiled header lays out the last defined first
float fTimeMult = 1.2f / CBoat::WAKE_LIFETIME;
static int16 nWakeSkipCounterVertex[NUM_WAKE_QUADRANTS];
static int16 nWakeSkipCounters[NUM_WAKE_QUADRANTS];
CBoat *CBoat::apFrameWakeGeneratingBoats[MAX_WAKE_GENERATING_BOATS];
static RwImVertexIndex KeepWaterOutIndices[KEEP_WATER_OUT_NUM_INDICES];
static RxObjSpace3DVertex KeepWaterOutVertices[KEEP_WATER_OUT_NUM_VERTICES];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's boat.cpp has 161 of their 163 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the police chatter's 4.5 s plus a random 4 s, the keep-water-out quad's 6
// indices and 4 white vertices, the rotor alpha's 150, the gun's 20 rounds, a part's 20 s life, the 3 s at a smaller
// removal range and the wake's skip count

RwObject *GetBoatAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags(pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

CBoat::CBoat(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_BOAT;
    nPadNum = 0;
    m_fScan = 0.0f;
    m_fEngineSpeed = 0.0f;
    m_fPropellerAngle = 0.0f;

    m_vecOldMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecOldTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    m_nNextTalkTimer = CTimer::GetTimeInMilliseconds();

    SetModelIndex(nModelIndex);

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    pBoatHandling = mod_HandlingManager.GetBoatPointer(nHandlingIndex);

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass * 0.5f;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.1f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    fSteer = 0.0f;

    nCurrentField = 0;

    fPrevVolume = 7.0f;

    m_nBoatFlags.bBoatInWater = true;

    m_nPhysicalFlags.bForceFullWaterCheck = true;

    TimeOfLastParticle = 0;

    m_nBoatFlags.bBoatEngineInWater = true;
    m_nBoatFlags.bLockedToXY = true;
    fLockedHeading = BOAT_NO_LOCKED_HEADING;

    m_nPhysicalFlags.bIsInWater = true;
    m_BlowUpTimer = 0.0f;
    pEntityThatSetUsOnFire = NULL;

    m_nNumWakeCoords = 0;
    for (uint16 i = 0; i < NUM_BOAT_WAKE_POINTS; i++)
        m_fWakePtCounters[i] = 0.0f;

    AmmoInClip = 20;  // the boat gun's clip: tuning, as Android writes it

    if (GetModelIndex() == MODEL_MARQUIS)
        BoatDoor.Init(PI * 0.1f, -PI * 0.1f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, 0);
    else
        BoatDoor.Init(PI * 0.2f, -PI * 0.2f, DOOR_DIRN_NEG_X, DOOR_AXIS_Z, 0);

    m_VehicleAudioEntity.Initialise(this);

    m_fxSysProp[0] = m_fxSysProp[1] = NULL;
}

CBoat::~CBoat()
{
    if (m_fxSysEngFire)
    {
        m_fxSysEngFire->Kill();
        m_fxSysEngFire = NULL;
    }

    for (int32 i = 0; i < 2; i++)
    {
        if (m_fxSysProp[i])
        {
            m_fxSysProp[i]->Kill();
            m_fxSysProp[i] = NULL;
        }
    }

    m_VehicleAudioEntity.Terminate();
}

void CBoat::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CBoat::PreRender()
{
    CVehicle::PreRender();

    m_lightingFromCollision = 0.5f;

    CMatrix matrix;
    CVector posn;
    RpAtomic *pRotorAtomic = NULL;
    RpAtomic **ppAtomicData = &pRotorAtomic;

    SetComponentRotation(m_aBoatNodes[BOAT_RUDDER], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_LEFT], ROT_AXIS_Z, -m_fSteerAngle, true);
    SetComponentRotation(m_aBoatNodes[BOAT_REARFLAP_RIGHT], ROT_AXIS_Z, -m_fSteerAngle, true);

    int nPropAlpha = 255.0f * (1.0f - MIN(1.0f, 2.0f * m_fEngineSpeed / (PI / 8.0f)));
    int32 nCompStatic = BOAT_STATIC_PROP;
    int32 nCompMoving = BOAT_MOVING_PROP;
    float fRotationDirn = 1.0f;

    m_fPropellerAngle += m_fEngineSpeed * CTimer::GetTimeStep();
    while (m_fPropellerAngle > TWOPI)
        m_fPropellerAngle -= TWOPI;

    // Android counts up to 10 in steps of 2, and the original tests for 8 and moves 10, 11 and -1.0f in as constants,
    // which cl 13 only gives from source that assigns them after a test for 8 (it doesn't peel the loop). libGTASA can't
    // say otherwise, as clang unrolled the loop
    while (true)
    {
        if (m_aBoatNodes[nCompStatic])
        {
            SetComponentRotation(m_aBoatNodes[nCompStatic], ROT_AXIS_Y, 2.0f * fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aBoatNodes[nCompStatic], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, nPropAlpha);
        }

        if (m_aBoatNodes[nCompMoving])
        {
            SetComponentRotation(m_aBoatNodes[nCompMoving], ROT_AXIS_Y, -fRotationDirn * m_fPropellerAngle, true);

            pRotorAtomic = NULL;
            RwFrameForAllObjects(m_aBoatNodes[nCompMoving], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, MAX(0, 150 - nPropAlpha));
        }

        if (nCompStatic != BOAT_STATIC_PROP)
            break;

        nCompStatic = BOAT_STATIC_PROP2;
        nCompMoving = BOAT_MOVING_PROP2;
        fRotationDirn = -1.0f;
    }

    // A switch with one case, as libGTASA's row 415 shows: the compare at the keyword (:2) with no load in the main
    // file (GetModelIndex inlined); an `if` puts the compare at the condition's start
    switch (GetModelIndex())
    {
    case MODEL_MARQUIS:
        if (m_aBoatNodes[BOAT_FLAP_LEFT])
        {
            matrix.Attach(RwFrameGetMatrix(m_aBoatNodes[BOAT_FLAP_LEFT]), false);
            posn = matrix.GetTranslate();

            float orien[3] = {0.0f, 0.0f, 0.0f};
            CVector vecDoorOffset = Multiply3x3(GetMatrix(), posn);
            BoatDoor.Process(this, m_vecOldMoveSpeed, m_vecOldTurnSpeed, vecDoorOffset);
            orien[BoatDoor.m_nAxis] = BoatDoor.RetDoorAngle();

            matrix.SetRotate(orien[0], orien[1], orien[2]);
            matrix.Translate(posn);
            matrix.UpdateRW();
        }
        break;
    }

    if (GetModelIndex() == MODEL_PREDATOR || GetModelIndex() == MODEL_REEFER || GetModelIndex() == MODEL_TROPIC)
    {
        if (m_aBoatNodes[BOAT_MOVING])
        {
            SetComponentRotation(m_aBoatNodes[BOAT_MOVING], ROT_AXIS_Z, m_fScan, true);
            if (CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
                RpAtomicRender((RpAtomic *)GetFirstObject(m_aBoatNodes[BOAT_MOVING]));
        }
        m_fScan += CTimer::GetTimeStep() * 0.02f;
    }

    m_vecOldMoveSpeed = m_vecMoveSpeed + m_vecMoveFriction;
    m_vecOldTurnSpeed = m_vecTurnSpeed + m_vecTurnFriction;

    float fVelMag = m_vecMoveSpeed.Magnitude();

    for (int32 i = 0; i < 2; i++)
    {
        RwV3d propPos;
        RwMatrix *pParentMat = GetRwMatrix();

        if (m_fxSysProp[i] == NULL && pParentMat)
        {
            if (m_aBoatNodes[i * 2 + BOAT_STATIC_PROP])
            {
                CVector offset(0.0f, 0.0f, 0.0f);

                propPos = RwFrameGetLTM(m_aBoatNodes[i * 2 + BOAT_STATIC_PROP])->pos;

                pParentMat->pos.x = propPos.x;
                pParentMat->pos.y = propPos.y;
                pParentMat->pos.z = propPos.z;
                RwMatrixUpdate(pParentMat);

                m_fxSysProp[i] = g_fxMan.CreateFxSystem("boat_prop", &offset, pParentMat, false);
                if (m_fxSysProp[i])
                {
                    m_fxSysProp[i]->Play();
                    m_fxSysProp[i]->SetLocalParticles(true);
                    m_fxSysProp[i]->CopyParentMatrix();
                }
            }
        }

        if (m_fxSysProp[i])
        {
            if (!m_nPhysicalFlags.bIsInWater)
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_PLAYING)
                    m_fxSysProp[i]->Stop();
            }
            else
            {
                if (m_fxSysProp[i]->GetPlayStatus() == FX_STOPPED)
                    m_fxSysProp[i]->Play();

                propPos = RwFrameGetLTM(m_aBoatNodes[i * 2 + BOAT_STATIC_PROP])->pos;

                pParentMat->pos.x = propPos.x;
                pParentMat->pos.y = propPos.y;
                pParentMat->pos.z = propPos.z;
                RwMatrixUpdate(pParentMat);

                m_fxSysProp[i]->SetMatrix(pParentMat);
                m_fxSysProp[i]->SetConstTime(true, CMaths::Min(1.0f, 2.0f * fVelMag));
            }
        }
    }

    DoBoatSplashes(m_fxBuoyancyForce.Magnitude());
}

void CBoat::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo;

    for (int32 i = 0; i < MAX_BOAT_NODES; i++)
        m_aBoatNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aBoatNodes);
}

void CBoat::GetComponentWorldPosition(int32 component, CVector &posn)
{
    RwMatrix *pMatrix;
    pMatrix = RwFrameGetLTM(m_aBoatNodes[component]);
    posn = pMatrix->pos;
}

// PC's: no ReduceVehicleDamage, the player's boat takes half the damage at 100% progress, and the fire's offsets are
// 1 lower than Android's, with 1 added after. The tests of bTakeLessDamage are the other way round from Android's, and
// the health tests in the other order, as the original's branches go
void CBoat::ProcessControl()
{
    m_VehicleAudioEntity.Service();

    PruneWakeTrail();

    ProcessDelayedExplosion();

    if (m_nPhysicalFlags.bRenderScorched)
    {
        if (m_fBuoyancyConstant > m_fMass * PHYSICAL_GRAVITY * 100.0f / 125.0f)
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page), the twin of
            // CAutomobile::ProcessBuoyancy's. A burnt-out boat loses its buoyancy by so much a frame, not a time step,
            // until it sinks, so the faster the frame rate, the sooner the wreck goes down: a Speeder's went 1 m under
            // after 98 s at 25 fps, 43 s at 60, 8 s at 300 and under a second uncapped. Here the loss is per time step:
            // PC's m_fMass * 0.001 * PHYSICAL_GRAVITY a frame at its 25 fps (a frame of 2.0 of time step) is half that,
            // 0.0005, a time step; at 25 fps nothing changes
            m_fBuoyancyConstant += m_fMass * -0.0005f * PHYSICAL_GRAVITY * CTimer::GetTimeStep();
    }

    if (FindPlayerPed()->GetWantedLevel() > 0)
    {
        if (GetModelIndex() == MODEL_PREDATOR)
        {
            CVehicle *pPlayerVehicle = FindPlayerVehicle();
            if (pPlayerVehicle && pPlayerVehicle->GetVehicleAppearance() == APR_BOAT)
            {
                switch (AutoPilot.Mission)
                {
                case CAutoPilot::MISSION_RAMPLAYER_FARAWAY:
                case CAutoPilot::MISSION_RAMPLAYER_CLOSE:
                case CAutoPilot::MISSION_BLOCKPLAYER_FARAWAY:
                case CAutoPilot::MISSION_BLOCKPLAYER_CLOSE:
                case CAutoPilot::MISSION_BOAT_ATTACKPLAYER:
                {
                    UInt32 timer = CTimer::GetTimeInMilliseconds();
                    if (timer > m_nNextTalkTimer)
                        m_nNextTalkTimer = timer + 4500 + (CGeneral::GetRandomNumber() & 4095);  // 4.5 to 8.6 s
                    break;
                }
                default:
                    break;
                }
            }
        }
    }

    UpdateClumpAlpha();

    ProcessCarAlarm();
    switch (GetStatus())
    {
    case STATUS_PLAYER:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_NO_LOCKED_HEADING;

        if (pDriver)
            ProcessControlInputs(pDriver->GetPedType());

        if (GetModelIndex() == MODEL_PREDATOR)
            DoFixedMachineGuns();

        DoDriveByShootings();
        break;
    case STATUS_SIMPLE:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_NO_LOCKED_HEADING;

        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        m_nBoatFlags.bBoatInWater = true;
        m_nBoatFlags.bBoatEngineInWater = true;
        m_nPhysicalFlags.bIsInWater = true;
        return;
    case STATUS_PHYSICS:
        m_nBoatFlags.bLockedToXY = false;
        fLockedHeading = BOAT_NO_LOCKED_HEADING;

        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        break;
    case STATUS_ABANDONED:
    case STATUS_WRECKED:
    {
        m_nBoatFlags.bBoatInWater = true;
        m_nBoatFlags.bBoatEngineInWater = true;
        m_nPhysicalFlags.bIsInWater = true;

        SetSteerAngle(0.0f);
        SetIsHandbrakeOn(false);
        SetBrakePedal(0.5f);
        SetGasPedal(0.0f);

        CVector vecTemp = GetPosition() - FindPlayerCentreOfWorld_NoSniperShift(0);
        if (vecTemp.Magnitude() > SECOND_LOD_DISTANCE)
        {
            m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
            return;
        }
        break;
    }
    default:
        break;
    }

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE || GetStatus() == STATUS_PHYSICS)
    {
        float fDesEngineSpeed = 0.0f;
        float fRateOfChange = CPlane::PLANE_ROC_PROP_SPEED;

        if (GetModelIndex() == MODEL_SKIMMER)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED;
        else if (m_fGasPedal != 0.0f)
            fRateOfChange = CPlane::PLANE_ROC_PROP_SPEED * 5.0f;

        if (m_fGasPedal > 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED +
                              m_fGasPedal * (CPlane::PLANE_MAX_PROP_SPEED - CPlane::PLANE_STD_PROP_SPEED);
        else if (m_fGasPedal < 0.0f)
            fDesEngineSpeed = CPlane::PLANE_STD_PROP_SPEED +
                              m_fGasPedal * (CPlane::PLANE_STD_PROP_SPEED - CPlane::PLANE_MIN_PROP_SPEED);

        m_fEngineSpeed += (fDesEngineSpeed - m_fEngineSpeed) * CTimer::GetTimeStep() * fRateOfChange;
    }
    else if (m_fEngineSpeed > 0.0f)
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). With the engine off PC
        // slows the propeller by 0.95 a frame, so it stopped in 1.8 s at 25 fps and 0.15 s at 300. Here by
        // Pow(0.9746794, time step), PC's 0.95 a frame at its 25 fps, so at 25 fps nothing changes
        m_fEngineSpeed *= CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
    }

    float fImpulse = GetDamageImpulseMagnitude() * pHandling->fCollisionDamageMultiplier;
    if (fImpulse > BOAT_DAMAGE_IMPULSE_MIN && GetStatus() != STATUS_WRECKED && m_nHealth >= VEHICLE_HEALTH_ON_FIRE)
    {
        float OldHealth = m_nHealth;

        if (GetStatus() == STATUS_PLAYER && CStats::GetPercentageProgress() >= 100.0f)
            fImpulse *= 0.5f;

        if (this == FindPlayerVehicle())
        {
            if (!m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 2.0f;
            else
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 6.0f;
        }
        else
        {
            if (fImpulse > BOAT_CRASH_SPEECH_IMPULSE && pDriver)
                pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 1.0f, false, false, false);

            if (!m_nVehicleFlags.bTakeLessDamage)
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 4.0f;
            else
                m_nHealth -= (fImpulse - BOAT_DAMAGE_IMPULSE_MIN) / 12.0f;
        }

        if (m_nHealth <= 0.0f && OldHealth > 0.0f)
        {
            m_nHealth = 1.0f;
            pEntityThatSetUsOnFire = GetDamageEntity();
        }
    }

    if (m_nHealth <= BOAT_DAMAGE_SMOKE_HEALTH && GetStatus() != STATUS_WRECKED)
    {
        if (ABS(GetPosition().x - TheCamera.GetPosition().x) < BOAT_DAMAGE_FX_RANGE &&
            ABS(GetPosition().y - TheCamera.GetPosition().y) < BOAT_DAMAGE_FX_RANGE)
        {
            CVector DamagePosition;

            switch (m_nModelIndex)
            {
            case MODEL_SPEEDER:
                DamagePosition = CVector(0.4f, -2.4f, 0.8f);
                break;
            case MODEL_REEFER:
                DamagePosition = CVector(2.0f, -1.0f, 0.5f);
                break;
            default:
                DamagePosition = CVector(-1.5f, -0.5f, 1.2f);
                break;
            }

            DamagePosition.z += 1.0f;

            if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
            {
                if (m_fxSysEngFire == NULL)
                {
                    RwMatrix *pParentMat = GetRwMatrix();
                    if (pParentMat)
                    {
                        m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_car", &DamagePosition, pParentMat, false);

                        if (m_fxSysEngFire)
                        {
                            m_fxSysEngFire->Play();

                            CEventVehicleOnFire event(this);
                            GetEventGlobalGroup()->Add(event, false);
                        }
                    }
                }

                m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
                if (m_BlowUpTimer > BOAT_BLOW_UP_TIME)
                    BlowUpCar(pEntityThatSetUsOnFire, false);
            }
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

    bool bBoatHasHitWall = GetHasHitWall();
    bool bBoatGrounded = false;
    if (GetDamageImpulseMagnitude() > 0.0f && m_vecDamageNormal.z > 0.1f)
        bBoatGrounded = true;

    CPhysical::ProcessControl();

    ProcessBoatControl(pBoatHandling, fPrevVolume, bBoatHasHitWall, bBoatGrounded);

    if (GetModelIndex() == MODEL_SKIMMER)
    {
        if (m_fEngineSpeed > CPlane::PLANE_MIN_PROP_SPEED || m_vecMoveSpeed.MagnitudeSqr() > 0.05)
            FlyingControl(FLIGHTMODEL_PLANE, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                          FLYING_CONTROL_FROM_PAD);
    }
    else if (CCheat::IsCheatActive(CCheat::FLYINGFISH_CHEAT))
    {
        FlyingControl(FLIGHTMODEL_PLANE_GLIDER, FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD,
                      FLYING_CONTROL_FROM_PAD, FLYING_CONTROL_FROM_PAD);
    }

    if (m_nBoatFlags.bLockedToXY)
    {
        m_vecMoveSpeed.x = 0.0f;
        m_vecMoveSpeed.y = 0.0f;

        if (fLockedHeading == BOAT_NO_LOCKED_HEADING)
        {
            fLockedHeading = GetHeading();
        }
        else
        {
            float fHeadingDiff = fLockedHeading - GetHeading();
            CVector vecOldPos = GetPosition();
            GetMatrix().RotateZ(fHeadingDiff);
            GetMatrix().GetTranslate().x = vecOldPos.x;
            GetMatrix().GetTranslate().y = vecOldPos.y;
            GetMatrix().GetTranslate().z = vecOldPos.z;
        }
    }
}

bool CBoat::IsComponentPresent(int32 component) const
{
    return true;
}


void CBoat::Render()
{
    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;  // seen in the last 3 s

    if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
        CVehicle::Render();

    if (GetModelIndex() == MODEL_SKIMMER)
        return;

    KeepWaterOutIndices[0] = 0;
    KeepWaterOutIndices[1] = 2;
    KeepWaterOutIndices[2] = 1;
    KeepWaterOutIndices[3] = 1;
    KeepWaterOutIndices[4] = 2;
    KeepWaterOutIndices[5] = 3;

    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[0], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[1], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[2], 255, 255, 255, 255);
    RwIm3DVertexSetRGBA(&KeepWaterOutVertices[3], 255, 255, 255, 255);

    switch (m_nModelIndex)
    {
    case MODEL_SPEEDER:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.15f, 3.61f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.15f, 3.61f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.15f, 0.06f, 1.03f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.15f, 0.06f, 1.03f);
        break;
    case MODEL_REEFER:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.9f, 2.83f, 1.0f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.9f, 2.83f, 1.0f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.66f, -4.48f, 0.83f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.66f, -4.48f, 0.83f);
        break;
    case MODEL_PREDATOR:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.45f, 1.9f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.45f, 1.9f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.45f, -3.75f, 0.96f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.45f, -3.75f, 0.96f);
        break;
    case MODEL_DINGHY:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -0.797f, 1.641f, 0.573f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 0.797f, 1.641f, 0.573f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -0.865f, -1.444f, 0.509f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 0.865f, -1.444f, 0.509f);
        break;
    case MODEL_COASTG:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -0.663f, 3.565f, 0.382f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 0.663f, 3.565f, 0.382f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.087f, 0.831f, 0.381f);
        break;
    case MODEL_SQUALO:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.222f, 2.004f, 1.409f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.222f, 2.004f, 1.409f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.24f, -1.367f, 0.846f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.24f, -1.367f, 0.846f);
        break;
    case MODEL_MARQUIS:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.246f, -1.373f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.246f, -1.373f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.023f, -5.322f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.023f, -5.322f, 0.787f);
        break;
    case MODEL_TROPIC:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.886f, -2.347f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.886f, -2.347f, 0.787f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.886f, -4.67f, 0.842f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.886f, -4.67f, 0.842f);
        break;
    case MODEL_LAUNCH:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.0f, 2.5f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.0f, 2.5f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.0f, -5.4f, 0.3f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.0f, -5.4f, 0.3f);
        break;
    default:
        return;
    }

    RwIm3DVertexSetU(&KeepWaterOutVertices[0], 0.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[0], 0.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[1], 1.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[1], 0.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[2], 0.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[2], 1.0f);
    RwIm3DVertexSetU(&KeepWaterOutVertices[3], 1.0f);
    RwIm3DVertexSetV(&KeepWaterOutVertices[3], 1.0f);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, gpWaterRaster);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
    {
        RwMatrix TempMat;
        GetMatrix().UpdateRwMatrix(&TempMat);
        if (RwIm3DTransform(KeepWaterOutVertices, KEEP_WATER_OUT_NUM_VERTICES, &TempMat, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, KeepWaterOutIndices, KEEP_WATER_OUT_NUM_INDICES);
            RwIm3DEnd();
        }
    }

    bool bDoSecondPoly = false;  // unused
    // A switch with one case, as libGTASA's row 694 shows: the compare at the keyword (:2) and the member's load in the
    // main file 7 further right (:9), as the switch above has them (595:2/595:9); no GetModelIndex record at 694
    switch (m_nModelIndex)
    {
    case MODEL_COASTG:
        RwIm3DVertexSetPos(&KeepWaterOutVertices[0], -1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[1], 1.087f, 0.831f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[2], -1.097f, -2.977f, 0.381f);
        RwIm3DVertexSetPos(&KeepWaterOutVertices[3], 1.097f, -2.977f, 0.381f);

        RwIm3DVertexSetU(&KeepWaterOutVertices[0], 0.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[0], 0.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[1], 1.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[1], 0.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[2], 0.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[2], 1.0f);
        RwIm3DVertexSetU(&KeepWaterOutVertices[3], 1.0f);
        RwIm3DVertexSetV(&KeepWaterOutVertices[3], 1.0f);

        if (!CCheat::IsCheatActive(CCheat::ONLYRENDERWHEELS_CHEAT))
        {
            RwMatrix TempMat;
            GetMatrix().UpdateRwMatrix(&TempMat);
            if (RwIm3DTransform(KeepWaterOutVertices, KEEP_WATER_OUT_NUM_VERTICES, &TempMat, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, KeepWaterOutIndices, KEEP_WATER_OUT_NUM_INDICES);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
}

static const float BOAT_STEER_SMOOTH_RATE = 0.2f;
// PC's mouse steering: these follow BOAT_STEER_SMOOTH_RATE, and nothing says what they were called
// real name unknown: named from its use in the mouse steering of CBoat::ProcessControlInputs (was fConst_872190)
static const float BOAT_MOUSE_STEER_MULT = -0.0035f;
// real name unknown: named from its use in the mouse steering of CBoat::ProcessControlInputs (was fConst_872194)
static const float BOAT_MOUSE_STEER_RETURN_LIMIT = 0.5f;
// real name unknown: named from its use in the mouse steering of CBoat::ProcessControlInputs (was fConst_872198)
static const float BOAT_MOUSE_STEER_RETURN_RATE = 0.985f;

// the brake pedal's smoothing a time step (#4956): PC keeps 0.9 of the pedal's way to the pad a frame at its 25 fps,
// per time step its square root (a 25 fps frame being 2.0 of time step)
#define BOAT_BRAKE_PEDAL_KEEP_PER_TIME_STEP 0.9486833f

// PC's: Android steers with GetNewSteeringAmt (touch), and PC with the mouse, as CAutomobile::ProcessControlInputs
// does, the steering angle goes with the square of fSteer, and the pad number is clamped after it is stored
void CBoat::ProcessControlInputs(uint8 CtrlNum)
{
    nPadNum = CtrlNum;
    if (CtrlNum > 3)
        nPadNum = 3;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC moves the brake pedal (the
    // boat's brake and reverse) 0.1 of its way to the pad a frame, not a time step, so the higher the frame rate, the
    // sooner it's down: it took 0.88 s to reach 90% at 25 fps and 0.07 s at 300, and a Speeder backing off from 18 m/s
    // was reversing at 4.3 m/s 3 s later at 25 fps and 5.4 at 300. Here the pedal keeps
    // BOAT_BRAKE_PEDAL_KEEP_PER_TIME_STEP of its way a time step, raised to the time step. PC lets go of a pedal under
    // 0.05; its first frame's step from rest, 0.1 of the pad, is past that when the pad is pressed more than half way,
    // so while such a pad is held the pedal isn't let go on its way up, as at 25 fps, where nothing changes
    float fBrake = CPad::GetPad(CtrlNum)->GetBrake() / 255.0f;
    m_fBrakePedal +=
        (fBrake - m_fBrakePedal) * (1.0f - CMaths::Pow(BOAT_BRAKE_PEDAL_KEEP_PER_TIME_STEP, CTimer::GetTimeStep()));
    m_fBrakePedal = MIN(MAX(m_fBrakePedal, 0.0f), 1.0f);

    if (m_fBrakePedal < 0.05f && fBrake * 0.1f < 0.05f)
    {
        m_fBrakePedal = 0.0f;
        m_fGasPedal = CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f;
    }
    else
    {
        m_fGasPedal = -0.3f * m_fBrakePedal;
    }

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 &&
             CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0))
        {
            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * BOAT_MOUSE_STEER_MULT;

            CVehicle::m_nLastControlInput = 2;

            if (CMaths::Abs(fSteer) < BOAT_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer *= CMaths::Pow(BOAT_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) *
                      BOAT_STEER_SMOOTH_RATE * CTimer::GetTimeStep();
            CVehicle::m_nLastControlInput = 0;
        }
    }
    else
    {
        fSteer += (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer) * BOAT_STEER_SMOOTH_RATE *
                  CTimer::GetTimeStep();
        CVehicle::m_nLastControlInput = 0;
    }

    fSteer = CMaths::Max(-1.0f, CMaths::Min(1.0f, fSteer));

    float fSteerSquared = fSteer >= 0.0f ? fSteer * fSteer : -(fSteer * fSteer);
    SetSteerAngle(fSteerSquared * DEGTORAD(pHandling->fSteeringLock));
}

void CBoat::DebugCode()
{
    if (FindPlayerVehicle() == this && !CPad::GetPad(nPadNum)->GetStart() &&
        CPad::GetPad(0)->DPadLeftJustDown())
    {
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
        uint16 nHandlingIndex = pModelInfo->GetHandlingId();
        pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);
        SetupModelNodes();
    }
}

void CBoat::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

void CBoat::DisplayHandlingData()
{
    char szBuffer[64];
    int x = 1, y = 3;  // unused: libGTASA's DWARF (1282; x const 1, y's location list starts at 3)

    sprintf(szBuffer, "Thrust %3.2f", pHandling->Transmission.m_fEngineAcceleration * pHandling->fMass);

    sprintf(szBuffer, "Rudder Angle  %3.2f", pHandling->fSteeringLock);
}

void CBoat::ModifyHandlingValue(const bool &bPlus)
{
    float fSign = -1.0f;
    int nSign = 1;  // unused: libGTASA's DWARF (1321, const 1)

    if (bPlus)
        fSign = 1.0f;

    switch (nCurrentField)
    {
    case 4:
        pHandling->fSteeringLock += fSign;
        break;
    }
}

void CBoat::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    m_vecMoveSpeed.z += 0.13f;

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    m_nHealth = 0.0f;
    DelayedExplosion = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;

    ChangeLawEnforcerState(false);

    CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_BOAT, GetPosition(), 0, true, -1.0f, bInACutscene);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);

    if (m_aBoatNodes[BOAT_MOVING])
    {
        RpAtomic *pCurrentAtomic = NULL;
        RpAtomic **ppAtomicData = &pCurrentAtomic;

        RwFrameForAllObjects(m_aBoatNodes[BOAT_MOVING], GetBoatAtomicObjectCB, ppAtomicData);
        if (pCurrentAtomic == NULL)
            return;

        CObject *pComponent = new CObject();

        if (pComponent == NULL)
            return;

        pComponent->SetModelIndexNoCreate(MODELID_CAR_WHEEL);

        pComponent->RefModelInfo(m_nModelIndex);

        RwMatrix *pMatrix = RwFrameGetLTM(m_aBoatNodes[BOAT_MOVING]);
        RwFrame *pFrame = RwFrameCreate();

        pCurrentAtomic = RpAtomicClone(pCurrentAtomic);
        *RwFrameGetMatrix(pFrame) = *pMatrix;
        RpAtomicSetFrame(pCurrentAtomic, pFrame);

        CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);

        pComponent->AttachToRwObject((RwObject *)pCurrentAtomic, true);
        pComponent->m_nFlags.bDontStream = true;

        pComponent->SetMass(10.0f);
        pComponent->SetTurnMass(25.0f);
        pComponent->SetAirResistance(0.99f);
        pComponent->SetElasticity(0.1f);
        // A stand-in for text neither binary can recover (was FAKEMATCH #1075), accepted as class K by the
        // maintainer (#3296, 2026-11-20).
        // Android's 0.008f * 10.0f / 0.75f, which cl folds one bit lower, as in SpawnFlyingComponent
        pComponent->SetBuoyancyConstant(0.10666668f);

        CObject::nNoTempObjects++;
        pComponent->ObjectCreatedBy = TEMP_OBJECT;
        pComponent->SetIsStatic(false);
        pComponent->m_nObjectFlags.bIsPickUp = false;

        pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000;

        pComponent->m_vecMoveSpeed = m_vecMoveSpeed;
        if (GetMatrix().zz > 0.0f)
            pComponent->m_vecMoveSpeed.z = 0.3f;
        else
            pComponent->m_vecMoveSpeed.z = 0.0f;

        pComponent->m_vecTurnSpeed = m_vecTurnSpeed * 2.0f;
        pComponent->m_vecTurnSpeed.x = 0.5f;

        CVector vecTemp = pComponent->GetPosition() - GetPosition();
        vecTemp.Normalise();
        if (GetMatrix().zz > 0.0f)
            vecTemp += GetMatrix().GetUp();
        pComponent->GetMatrix().Translate(vecTemp);

        CWorld::Add(pComponent);

        pCurrentAtomic = NULL;
        RwFrameForAllObjects(m_aBoatNodes[BOAT_MOVING], GetBoatAtomicObjectCB, ppAtomicData);
        if (pCurrentAtomic)
            RpAtomicSetFlags(pCurrentAtomic, 0);
    }
}

void CBoat::PruneWakeTrail()
{
    for (uint16 i = 0; i < NUM_BOAT_WAKE_POINTS; i++)
    {
        if (m_fWakePtCounters[i] > 0.0f)
        {
            if (m_fWakePtCounters[i] > CTimer::GetTimeStep())
            {
                m_fWakePtCounters[i] -= CTimer::GetTimeStep();
            }
            else
            {
                m_fWakePtCounters[i] = 0.0f;
                m_nNumWakeCoords = i;
                return;
            }
        }
        else
        {
            m_nNumWakeCoords = i;
            return;
        }
    }
}

bool CBoat::IsSectorAffectedByWake(CVector2D CentreCoords, float SemiSize, CBoat **apBoatList)
{
    // Accepted as the original's: RV, PC's own code excludes mobile's form
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3324).
    // libGTASA's DWARF declares nFoundBoats an int (line 1609); the original keeps it in bl, and an
    // int is 11 bytes off
    UInt8 nFoundBoats = 0;
    CBoat *pBoat;
    float fRadius;

    if (apFrameWakeGeneratingBoats[0] == NULL)
        return false;

    for (int16 i = 0; i < MAX_WAKE_GENERATING_BOATS; i++)
    {
        pBoat = apFrameWakeGeneratingBoats[i];
        if (pBoat == NULL)
            break;

        for (int16 j = 0; j < pBoat->m_nNumWakeCoords; j++)
        {
            fRadius = fShapeLength * j + fShapeTime * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]);
            if (CMaths::Abs(pBoat->m_vecWakeCoords[j].x - CentreCoords.x) < fRadius + SemiSize &&
                CMaths::Abs(pBoat->m_vecWakeCoords[j].y - CentreCoords.y) < fRadius + SemiSize)
            {
                apBoatList[nFoundBoats] = pBoat;
                // Android's has ++ (`inc bl`); the original's `mov bl, 1` is this assignment, as cl emits it as written
                nFoundBoats = 1;
                break;
            }
        }
    }

    return nFoundBoats;
}

void CBoat::AddWakePoint(CVector pos)
{
    uint8 boatSpeed = m_vecMoveSpeed.Magnitude() * 100.0f;

    if (m_fWakePtCounters[0] <= 0.0f)
    {
        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakeBoatSpeed[0] = boatSpeed;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_nNumWakeCoords = 1;
    }
    else if ((GetPosition().x - m_vecWakeCoords[0].x) * (GetPosition().x - m_vecWakeCoords[0].x) +
                 (GetPosition().y - m_vecWakeCoords[0].y) * (GetPosition().y - m_vecWakeCoords[0].y) >
             MIN_WAKE_INTERVAL * MIN_WAKE_INTERVAL)
    {
        uint16 i;
        if (GetStatus() == STATUS_PLAYER)
            i = MIN(m_nNumWakeCoords, NUM_BOAT_WAKE_POINTS - 1);
        else if (VehicleCreatedBy == MISSION_VEHICLE)
            i = MIN(m_nNumWakeCoords, BOAT_MISSION_LAST_WAKE_POINT);
        else
            i = MIN(m_nNumWakeCoords, BOAT_LAST_WAKE_POINT);
        // whether the shift below moves every counted point on one (it stops at the trail's last point)
        bool bWakeTrailGrows = m_nNumWakeCoords <= i;

        // a while, not Android's for: libGTASA has the step on its own line at the body's end (1521:5), the test
        // at 1516:3
        while (i > 0)
        {
            m_vecWakeCoords[i] = m_vecWakeCoords[i - 1];
            m_fWakePtCounters[i] = m_fWakePtCounters[i - 1];
            m_fWakeBoatSpeed[i] = m_fWakeBoatSpeed[i - 1];
            i--;
        }

        m_vecWakeCoords[0].x = pos.x;
        m_vecWakeCoords[0].y = pos.y;
        m_fWakePtCounters[0] = WAKE_LIFETIME;
        m_fWakeBoatSpeed[0] = boatSpeed;

        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The shift above keeps a mission boat's
        // trail to 21 points (BOAT_MISSION_LAST_WAKE_POINT) and a random boat's to 16 (BOAT_LAST_WAKE_POINT), but PC
        // (and Android) count it up to 32 all the same. Each frame PruneWakeTrail cuts the count back to the first
        // point with no time left, the one past the trail, and then this counted it in again: so RenderBoatWakes and
        // IsVertexAffectedByWake read a point no add ever wrote (the constructor sets only the times), whatever the
        // vehicle pool's slot held before, and drew the trail's last segment out to it. The count now grows only while
        // the shift moves every counted point; the player's boat (all 32 points) is unchanged
        if (m_nNumWakeCoords < NUM_BOAT_WAKE_POINTS && bWakeTrailGrows)
            m_nNumWakeCoords++;
    }
}

void CBoat::FillBoatList()
{
    int16 nBoats = 0;

    memset(apFrameWakeGeneratingBoats, 0, sizeof(apFrameWakeGeneratingBoats));

    float fBoatCamDistSqr, fBoatOffsetX, fBoatOffsetY, fBoatCamDotProd;
    float fCamX = TheCamera.GetPosition().x;
    float fCamY = TheCamera.GetPosition().y;

    float fCamForwardX = TheCamera.m_cameraMatrix.GetForward().x;
    float fCamForwardY = TheCamera.m_cameraMatrix.GetForward().y;
    float fCamForwardMag = CMaths::Sqrt(fCamForwardX * fCamForwardX + fCamForwardY * fCamForwardY);
    if (fCamForwardMag > 0.0f)
    {
        fCamForwardX /= fCamForwardMag;
        fCamForwardY /= fCamForwardMag;
    }

    CVehiclePool &VehPool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = VehPool.GetSize();
    while (i--)
    {
        pVehicle = VehPool.GetSlot(i);

        if (pVehicle && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT && ((CBoat *)pVehicle)->m_nNumWakeCoords > 0)
        {
            fBoatOffsetX = pVehicle->GetPosition().x - fCamX;
            fBoatOffsetY = pVehicle->GetPosition().y - fCamY;
            fBoatCamDotProd = fCamForwardX * fBoatOffsetX + fCamForwardY * fBoatOffsetY;
            if (!(fBoatCamDotProd > 100.0f) && !(fBoatCamDotProd < -15.0f) &&
                !((fBoatCamDistSqr = fBoatOffsetX * fBoatOffsetX + fBoatOffsetY * fBoatOffsetY) > 6400.0f))
            {
                if (nBoats < MAX_WAKE_GENERATING_BOATS)
                {
                    apFrameWakeGeneratingBoats[nBoats] = (CBoat *)pVehicle;
                    nBoats++;
                }
                else
                {
                    int16 nClosestBoat = -1;
                    float fClosestBoatDistSqr = 999999.9f;
                    float fBoatDistSqr;
                    float fTestBoatOffsetX, fTestBoatOffsetY;

                    for (int16 j = 0; j < MAX_WAKE_GENERATING_BOATS; j++)
                    {
                        fTestBoatOffsetX = apFrameWakeGeneratingBoats[j]->GetPosition().x - fCamX;
                        fTestBoatOffsetY = apFrameWakeGeneratingBoats[j]->GetPosition().y - fCamY;
                        if ((fBoatDistSqr = fTestBoatOffsetX * fTestBoatOffsetX + fTestBoatOffsetY * fTestBoatOffsetY) <
                            fClosestBoatDistSqr)
                        {
                            fClosestBoatDistSqr = fBoatDistSqr;
                            nClosestBoat = j;
                        }
                    }

                    if (nClosestBoat != -1 &&
                        (fBoatCamDistSqr < fClosestBoatDistSqr || pVehicle->GetStatus() == STATUS_PLAYER))
                        apFrameWakeGeneratingBoats[nClosestBoat] = (CBoat *)pVehicle;
                }
            }
        }
    }
}

float CBoat::IsVertexAffectedByWake(CVector Coords, CBoat *pBoat, int16 nWakeQuadrant, bool bForceCheck)
{
    float fRadius, fRadiusSqr;
    float xdiff, ydiff;
    float fRangeSqr;
    float fRangeDiffApprox;

    if (bForceCheck)
    {
        nWakeSkipCounters[nWakeQuadrant] = 0;
        nWakeSkipCounterVertex[nWakeQuadrant] = WAKE_SKIP_COUNTER_UNSET;
    }
    else if (nWakeSkipCounters[nWakeQuadrant] > 0)
    {
        return 0.0f;
    }

    for (int16 j = 0; j < pBoat->m_nNumWakeCoords; j++)
    {
        fRadius = fShapeLength * j + fShapeTime * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]);
        fRadiusSqr = fRadius * fRadius;

        xdiff = pBoat->m_vecWakeCoords[j].x - Coords.x;
        ydiff = pBoat->m_vecWakeCoords[j].y - Coords.y;

        fRangeSqr = xdiff * xdiff + ydiff * ydiff;
        if (fRangeSqr < fRadiusSqr)
        {
            nWakeSkipCounterVertex[nWakeQuadrant] = 0;
            return 1.0f - MIN(1.0f, CMaths::Sqrt(fRangeSqr / fRadiusSqr) * fRangeMult +
                                  fTimeMult * (WAKE_LIFETIME - pBoat->m_fWakePtCounters[j]));
        }

        // farther from the wake, more frames skipped: 3, or 2 when nearer
        fRangeDiffApprox = fRangeSqr - fRadiusSqr;
        if (fRangeDiffApprox > 20.0f)
            nWakeSkipCounterVertex[nWakeQuadrant] =
                nWakeSkipCounterVertex[nWakeQuadrant] > 3 ? 3 : nWakeSkipCounterVertex[nWakeQuadrant];
        else if (fRangeDiffApprox > 10.0f)
            nWakeSkipCounterVertex[nWakeQuadrant] =
                nWakeSkipCounterVertex[nWakeQuadrant] > 2 ? 2 : nWakeSkipCounterVertex[nWakeQuadrant];
    }

    return 0.0f;
}

void CBoat::CheckForSkippingCalculations()
{
    for (int16 i = 0; i < NUM_WAKE_QUADRANTS; i++)
    {
        if (nWakeSkipCounterVertex[i] > 0 && nWakeSkipCounterVertex[i] < WAKE_SKIP_COUNTER_UNSET)
        {
            nWakeSkipCounters[i] = MAX(nWakeSkipCounterVertex[i], nWakeSkipCounters[i] - 1);
        }
        else if (nWakeSkipCounters[i] > 0)
        {
            nWakeSkipCounters[i] -= 1;
        }

        nWakeSkipCounterVertex[i] = WAKE_SKIP_COUNTER_UNSET;
    }
}
