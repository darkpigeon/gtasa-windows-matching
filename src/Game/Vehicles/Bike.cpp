// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c1c808)
#include "../Core/Camera.h"
#include "Bike.h"
#include "Bmx.h"
#include "Automobile.h"
#include "Floater.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColData.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColModel.h"
#include "../Collision/Collision.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/carai.h"
#include "../Control/carctrl.h"
#include "../Control/record.h"
#include "../Event/EventGroup.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxManager.h"
#include "../Control/cheat.h"
#include "../Control/replay.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Maths/Quaternion.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIK.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/TaskTypes.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Weapons/explosion.h"
#include <stdio.h>
#include "../Core/ModelIds.h"

// Maths.h's DEGTORAD: libGTASA has each conversion's operations at one column (Bike.cpp:180, 4232:40, 4706:26) (was
// written out, `x * PI / 180.0f`)


// Android's tweak constants, in .rdata here in Android's order (from 871288), with this binary's values
static const float BRAKE_TO_REVERSE_DURATION = 20.0f;
static const float BURST_GRIP_MULTIPLIER = 0.4f;
static const float BIKE_LEAN_TO_PITCH_SCALE = -0.05f;
static const float BIKE_TUCK_TIME_START = 0.06f;
static const float BIKE_TUCK_TIME_END = 0.14f;


static const float ABS_MINFALLTHRESHOLD = 10.0f;
static const float FALLTHRESHOLD = 75.0f;
static const float FALLTHRESHOLD_EASY = 20.0f;

static const float BIKE_FRONT_SCALE_MULT = 7.0f;
static const float BIKE_FRONT_MULT = 0.6f;
static const float BIKE_SIDE_MULT = 0.45f;
// a stopped bike's speed is zeroed at most once in this many ms of the game clock: PC did it once a frame, and its
// frames were 40 ms (25 fps) (#4956, fps5)
static const uint32 BIKE_STOP_INTERVAL_MS = 40;
static const float BIKE_BOTTOM_MULT = 0.05f;
static const float BIKE_TOP_MULT = 1.5f;
static const float BIKE_TOP_UPSIDEDOWN_MULT = 5.0f;
static const float BIKE_FALL_DAMAGE_MULT = 0.05f;

static const float DIRTBIKE_FRONT_MULT = 0.65f;
static const float DIRTBIKE_BOTTOM_MULT = 0.75f;
static const float QUADBIKE_FRONT_MULT = 0.65f;
static const float QUADBIKE_BOTTOM_MULT = 0.75f;
static const float QUADBIKE_TOP_MULT = 2.0f;

// Android's (Bike.cpp:646), the original's at 8d3218; nothing on PC reads it
float fFlySpeedMult = -0.6f;

CVector vecTestResistance(0.9995f, 0.9f, 0.95f);

// ProcessControl's tweak constants, in .rdata in Android's order (from 8712d8), with this binary's values
static const float fDAxisX = 1.0f;
static const float fDAxisXExtra = 100.0f;
static const float fInAirXRes = 0.98f;
static const float fDAxisY = 1000.0f;

static const float fRiderStabiliseForce = -0.07f;
static const float fPickUpStabiliseForce = -0.1f;
static const float BIKE_BURNOUT_STEER_MULT = -0.0007f;

static const float fTestSkidMult1 = 0.7f;
static const float fTestSkidMult2 = 0.9f;

static const float BIKE_BALANCE_MOVESPEED_CAP = 0.1f;

// Android's (Bike.cpp:2362-2365), the original's at 8d321c-8d322c; nothing on PC reads them
bool8 bTestDbg = true;
float fSteerAng1 = 1.0f;
float fSteerAng2 = 1.0f;
float fSteerAng3 = 1.0f;

static const float BIKE_STEER_SMOOTH_RATE = 0.2f;
// PC's mouse steering: these follow BIKE_STEER_SMOOTH_RATE, and nothing says what they were called
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_871304)
static const float BIKE_MOUSE_STEER_MULT = -0.0035f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_871308)
static const float BIKE_MOUSE_STEER_RETURN_LIMIT = 0.35f;
// real name unknown: named from its use in the mouse steering of ProcessControlInputs (was flt_87130c)
static const float BIKE_MOUSE_STEER_RETURN_RATE = 0.98f;

// the steering's square, kept with its sign: only this function uses it (fBikeSteerSquared, in this file's .bss after
// ProcessEntityCollision's static), and nothing says what it was called
static float fBikeSteerSquared; // real name unknown: named from its use in CBike::ProcessControlInputs (was unk_c1c804)

float fBikeBurstForceMult = 0.02f;
float fBikeBurstFallSpeed = 0.3f;
float fBikeBurstFallSpeedPlayer = 0.55f;


static const float BIKE_RATIO_BURST_MULT = 0.2f;
static const float BIKE_RATIO_SINK_IN_SAND = 0.25f;
static const float BIKE_RATIO_SINK_IN_SAND_OA1 = 0.15f;
static const float BIKE_RATIO_SINK_IN_SAND_OA2 = 0.1f;
static const float BIKE_RATIO_SAND_BOGDOWN_LIMIT = 0.3f;

static const float BIKE_RATIO_RAILTRACK_BUMP_MULT = 0.3f;
static const float BIKE_RATIO_RAILTRACK_BUMP_DIST = 1.5f;
static const float BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED = 0.3f;

static const float BIKE_SAND_MOVERES_MULT = 0.02f;

// ProcessRiderAnims's tweak constants, Android's
static const float PED_BIKE_FOOTDOWN_SPEED = 0.02f;
static const float PED_BIKE_HEAD_WOBBLE = 6.0f;
static const float PED_BIKE_BRAKELEANFWD = 0.1f;
static const float PED_BIKE_GASLEANBACK = -0.3f;
static const float PED_BIKE_WHEELIELEANFWD = 0.25f;

static const float PED_BIKE_SPINFALL_SPEED = 0.3f;

static const float PED_BIKE_LEANFWD_RATE = 0.89f;
static const float PED_BIKE_LEANLEFT_RATE = 0.86f;

static const float PED_BIKE_LEANBLENDLIMIT = 0.56f;
static const float PED_BIKE_FWDBLENDOUTSTART = 0.3f;
static const float PED_BIKE_MINBLENDSCALE = 0.01f;


CVector vecBmxHandleBarPos(0.25f, 0.29f, 0.525f);
CVector vecMtbHandleBarPos(0.25f, 0.29f, 0.525f);
CVector vecChopperHandleBarPos(0.25f, 0.21f, 0.69f);
CVector vecTweakHandleBarPos(0.0f, -0.04f, 0.04f);
CVector vecTweakHandleBarPos2(-0.075f, -0.03f, 0.0f);

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Bike.cpp has 178 of their 182 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// The bare ints: the wheel line subscripts are Bike.h's layout (the front wheel's lines 0 and 1, the rear's 2 and 3),
// the siren's colours cycle over 512 milliseconds, and the rest (collision retries, wheel particle bits, timer
// masks) are one-off values Android writes as literals too.

RwObject *GetBikeAtomicObjectCB(RwObject *pObject, void *data)
{
    if (RpAtomicGetFlags((RpAtomic *)pObject) & rpATOMICRENDER)
        *(RpAtomic **)data = (RpAtomic *)pObject;

    return pObject;
}

// Android's, but for the order of the first wheel loop's stores, the literal 1.0f of the second (an immediate here, as
// m_fExtraTractionMult reuses it), and the drag divided before it's halved, as CTrain's is
CBike::CBike(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);
    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE)
    {
        RideAnimData.m_animGroup = CAnimManager::GetAnimationBlock(pModelInfo->GetAnimFileIndex())->m_firstAssocGroup;

        if (RideAnimData.m_animGroup < ANIM_BIKE_PED || RideAnimData.m_animGroup > ANIM_BIKEW_PED)
            RideAnimData.m_animGroup = ANIM_BIKE_PED;
    }

    m_baseVehicleType = m_vehicleType = VEHICLE_TYPE_BIKE;
    m_BlowUpTimer = 0.0f;
    nBrakesOn = 0;

    m_nBikeFlags.bShouldNotChangeColour = false;
    m_nBikeFlags.bPanelsAreThougher = false;
    m_nBikeFlags.bWaterTight = false;
    m_nBikeFlags.bGettingPickedUp = false;
    m_nBikeFlags.bOnSideStand = false;
    m_nBikeFlags.bPlayerBoost = false;
    m_nBikeFlags.bEngineOnFire = false;
    m_nBikeFlags.bWheelieForCamera = false;

    SetModelIndex(nModelIndex);
    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    pBikeHandling = mod_HandlingManager.GetBikePointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    pFlyingHandling = mod_HandlingManager.GetFlyingPointer(nHandlingIndex);

    fBrakeCount = BRAKE_TO_REVERSE_DURATION;
    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);
    m_fSwingArmLength = 0.0f;
    m_fForkYOffset = 0.0f;
    m_fForkZOffset = 0.0f;
    m_fSteerAngleTan = CMaths::Tan(DEGTORAD(pModelInfo->GetSteerAngle()));

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_nTestPedCollision as the vehicle
    // pool's slot held it (Android's constructor too). ProcessControl counts it 0, 1, 2 while the player rides, and
    // sets it 0 otherwise; ProcessEntityCollision adds the rider's collision only at 2, and at 1 a rider who already
    // touches something sends it back to 0, so the rider's body doesn't push the bike about when he's put on it against
    // a wall. A bike the player got on before ProcessControl had once run without him (a new bike he's warped onto)
    // kept the slot's old byte: above 2 it stays there, and the rider's collision counted from the first frame. It
    // starts at 0
    m_nTestPedCollision = 0;

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;

    m_vecCOM.z = 0.1f;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    m_fSteerAngle = 0.0f;
    m_fGasPedal = 0.0f;
    m_fBrakePedal = 0.0f;

    pEntityThatSetUsOnFire = NULL;
    pBombOwner = NULL;

    m_fGasPedalAudioRevs = 0.0f;

    m_fTyreTemp = 1.0f;
    m_fBrakingSlide = 0.0f;
    fPrevSpeed = 0.0f;

    for (int32 i = 0; i < NUM_BIKE_WHEELS; i++)
    {
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelAngularVelocity[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
        aWheelSkidmarkType[i] = SKIDMARKTYPE_DEFAULT;
        bWheelBloody[i] = false;
        bMoreSkidMarks[i] = false;
        m_nWheelStatus[i] = DT_WHEEL_INTACT;
    }

    for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        m_aGroundPhysicalPtrs[i] = NULL;
        m_aGroundOffsets[i] = CVector(0.0f, 0.0f, 0.0f);
        m_aWheelRatios[i] = 1.0f;
        m_aRatioHistory[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
        // A fix of PC's own read of a contact never made (#4427, soakD; GTA_FIXES: the wiki's Fixes page): for a few
        // frames after a wheel leaves the ground, ProcessControl takes its contact from the wheel's second line when
        // neither line touches, though only the first may ever have touched. That contact was then whatever the pool
        // slot held before (another vehicle's members), so it starts as flat ground of the default surface
        m_aWheelColPoints[i].SetPosition(0.0f, 0.0f, 0.0f);
        m_aWheelColPoints[i].SetNormal(0.0f, 0.0f, 1.0f);
        m_aWheelColPoints[i].SetSurfaceTypeA(SURFACE_TYPE_DEFAULT);
        m_aWheelColPoints[i].SetPieceTypeA(0);
        m_aWheelColPoints[i].SetSurfaceTypeB(SURFACE_TYPE_DEFAULT);
        m_aWheelColPoints[i].SetPieceTypeB(0);
        m_aWheelColPoints[i].SetLightingB(0);
        m_aWheelColPoints[i].SetDepth(0.0f);
    }

    nNoOfContactWheels = 0;
    m_nDriveWheelsOnGround = 0;
    m_nDriveWheelsOnGroundLastFrame = 0;
    m_fHeightAboveRoad = 0.0f;
    m_fExtraTractionMult = 1.0f;

    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (pColData->m_pLineArray == NULL)
    {
        pColData->m_nNoOfLines = NUM_BIKE_WHEEL_LINES;
        pColData->m_pLineArray = (CColLine *)CMemoryMgr::Malloc(NUM_BIKE_WHEEL_LINES * sizeof(CColLine), 0);
        pColData->m_pLineArray[1].m_vecStart.z = BIKE_LINE_NOT_SET_UP;
    }

    pColData->m_pLineArray[0].m_vecStart.z = BIKE_LINE_NOT_SET_UP;

    SetupSuspensionLines();

    AutoPilot.Mission = CAutoPilot::MISSION_NONE;
    AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
    AutoPilot.LastTimeNotStuck = CTimer::GetTimeInMilliseconds();
    AutoPilot.AvoidLevelTransitions = false;
    SetStatus(STATUS_SIMPLE);

    m_nNumPassengers = 0;

    m_nVehicleFlags.bIsVan = false;
    m_nVehicleFlags.bIsBus = false;
    m_nVehicleFlags.bIsBig = false;
    m_nVehicleFlags.bLowVehicle = false;
    m_bLeanMatrix = false;
    m_LeanMatrix = GetMatrix();
    m_vecOldSpeedForPlayback = CVector(0.0f, 0.0f, 0.0f);

    m_VehicleAudioEntity.Initialise(this);
}

CBike::~CBike()
{
    m_VehicleAudioEntity.Terminate();
}

void CBike::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);
    SetupModelNodes();
}

void CBike::SetupModelNodes()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());  // unused: libGTASA's DWARF declares it here, with no location

    for (int32 i = 0; i < MAX_BIKE_NODES; i++)
        m_aBikeNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aBikeNodes);
}

// Android's, with PC's forms: pFrame is cleared once, at its declaration, the reset heights are an if, the swing arm
// is read from m_aBikeNodes each time, the suspension's softening is 1 - 1 / (4 * force), and the height above the road
// adds fLength last
void CBike::SetupSuspensionLines()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = pModelInfo->GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();
    int16 i;

    float fYOffset = 0.0f;
    CVector posn;
    RwFrame *pFrame = NULL;
    RwFrame *pParentFrame;
    RwMatrix tempNodeMatrx;

    bool bFirstTime = (pColData->m_pLineArray[1].m_vecStart.z == BIKE_LINE_NOT_SET_UP);

    bool bResetSuspension = (pColData->m_pLineArray[0].m_vecStart.z != BIKE_LINE_NOT_SET_UP);

    for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        if (bResetSuspension)
        {
            posn = pColData->m_pLineArray[i].m_vecStart;
            if (i < 2)
                posn.z = m_aWheelOrigHeights[0];
            else
                posn.z = m_aWheelOrigHeights[1];
        }
        else
        {
            switch (i)
            {
            case 0:
                pFrame = m_aBikeNodes[BIKE_WHEEL_F];
                fYOffset = 0.25f * pModelInfo->GetWheelScale(true);
                break;
            case 1:
                pFrame = m_aBikeNodes[BIKE_WHEEL_F];
                fYOffset = -0.25f * pModelInfo->GetWheelScale(true);
                break;
            case 2:
                pFrame = m_aBikeNodes[BIKE_WHEEL_R];
                fYOffset = 0.25f * pModelInfo->GetWheelScale(false);
                break;
            case 3:
                pFrame = m_aBikeNodes[BIKE_WHEEL_R];
                fYOffset = -0.25f * pModelInfo->GetWheelScale(false);
                break;
            }

            pParentFrame = RpClumpGetFrame((RpClump *)m_pRwObject);
            tempNodeMatrx = *RwFrameGetMatrix(pFrame);
            pFrame = RwFrameGetParent(pFrame);
            while (pFrame)
            {
                RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

                pFrame = RwFrameGetParent(pFrame);
                if (pFrame == pParentFrame)
                    pFrame = NULL;
            }
            posn = tempNodeMatrx.pos;

            if (i == 0)
                m_aWheelOrigHeights[0] = posn.z;
            else if (i == 2)
            {
                m_aWheelOrigHeights[1] = posn.z;

                if (m_aBikeNodes[BIKE_SWINGARM])
                {
                    tempNodeMatrx = *RwFrameGetMatrix(m_aBikeNodes[BIKE_SWINGARM]);
                    pFrame = RwFrameGetParent(m_aBikeNodes[BIKE_SWINGARM]);
                    while (pFrame)
                    {
                        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

                        pFrame = RwFrameGetParent(pFrame);
                        if (pFrame == pParentFrame)
                            pFrame = NULL;
                    }

                    m_fSwingArmLength = CMaths::Sqrt((posn.y - tempNodeMatrx.pos.y) * (posn.y - tempNodeMatrx.pos.y) +
                                                     (posn.z - tempNodeMatrx.pos.z) * (posn.z - tempNodeMatrx.pos.z));
                }
                else
                    m_fSwingArmLength = 0.0f;
            }

            posn.y += fYOffset;
        }

        posn.z += pHandling->fSuspensionUpperLimit;
        pColData->m_pLineArray[i].m_vecStart = posn;
        posn.z += pHandling->fSuspensionLowerLimit - pHandling->fSuspensionUpperLimit -
                  pModelInfo->GetWheelScale(i == 0 || i == 1) * 0.5f;
        pColData->m_pLineArray[i].m_vecEnd = posn;

        m_fSuspensionLength[i] = pHandling->fSuspensionUpperLimit - pHandling->fSuspensionLowerLimit;
        m_fLineLength[i] = pColData->m_pLineArray[i].m_vecStart.z - pColData->m_pLineArray[i].m_vecEnd.z;
    }

    if (!bResetSuspension)
    {
        pFrame = m_aBikeNodes[BIKE_FORKS];
        pParentFrame = pFrame;
        tempNodeMatrx = *RwFrameGetMatrix(pFrame);
        pFrame = RwFrameGetParent(pFrame);
        while (pFrame)
        {
            RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

            pFrame = RwFrameGetParent(pFrame);
            if (pFrame == pParentFrame)
                pFrame = NULL;
        }

        m_fForkYOffset = tempNodeMatrx.pos.y;
        m_fForkZOffset = tempNodeMatrx.pos.z;
    }

    float fStart = pColData->m_pLineArray[0].m_vecStart.z;
    float fLength = m_fSuspensionLength[0];
    fLength *= 1.0f - 1.0f / (pHandling->fSuspensionForce * 4.0f);
    m_fHeightAboveRoad = pModelInfo->GetWheelScale(true) * 0.5f - fStart + fLength;

    for (i = 0; i < NUM_BIKE_WHEELS; i++)
        m_aWheelSuspensionHeights[i] = pModelInfo->GetWheelScale(i == 0) * 0.5f - m_fHeightAboveRoad;

    if (pColData->m_pLineArray[0].m_vecEnd.z < colModel.GetBoundBox().m_vecMin.z)
        colModel.GetBoundBox().m_vecMin.z = pColData->m_pLineArray[0].m_vecEnd.z;

    fLength = MAX(colModel.GetBoundBox().m_vecMin.Magnitude(), colModel.GetBoundBox().m_vecMax.Magnitude());
    if (colModel.GetBoundSphere().m_fRadius < fLength)
        colModel.GetBoundSphere().m_fRadius = fLength;

    if ((pHandling->mFlags & MF_FORCE_GRND_CLEARANCE) && bFirstTime)
    {
        float MIN_CLEARANCE_ON_MODEL = 0.25f;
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
}

// Android calls CVehicle::ReduceVehicleDamage and passes the arguments on to DamageKnockOffRider: PC halves the damage
// to the player's bike once the game is complete, and passes the collision's own entity and position. The first
// test compares with a double 0 (unk_859ef8), and the speeds read the player's vehicle through GetMoveSpeed, as with
// the member directly cl evaluates the calls in another order
void CBike::VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                          CVector *pVecDamageNormal, eWeaponType weaponType)
{
    if (fImpulse > 0.0 || GetDamageImpulseMagnitude() < 1.0f)
        return;

    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    fImpulse = GetDamageImpulseMagnitude();

    if (GetStatus() == STATUS_PLAYER && CStats::GetPercentageProgress() >= 100.0f)
        fImpulse *= 0.5f;

    if (m_nBikeFlags.bOnSideStand && fImpulse > 20.0f)
        m_nBikeFlags.bOnSideStand = false;

    DamageKnockOffRider(this, GetDamageImpulseMagnitude(), m_nDamagedPieceType, GetDamageEntity(), m_vecDamagePos,
                        m_vecDamageNormal);

    if (GetDamageEntity())
    {
        if (GetDamageEntity()->GetIsTypeVehicle())
        {
            LastDamagedWeaponType = WEAPONTYPE_RAMMEDBYCAR;
            pLastDamageEntity = GetDamageEntity();

            REGREF(pLastDamageEntity, &pLastDamageEntity);
        }
    }

    if (m_nPhysicalFlags.bNotDamagedByCollisions)
        return;

    if (GetDamageEntity() && GetDamageEntity()->GetIsTypeBuilding() &&
        DotProduct(m_vecDamageNormal, GetMatrix().GetUp()) > 0.6f)
        return;

    if (fImpulse > 25.0f && GetStatus() != STATUS_WRECKED)
    {
        if (GetIsLawEnforcer() && FindPlayerVehicle() && GetDamageEntity() == FindPlayerVehicle() &&
            GetStatus() != STATUS_ABANDONED &&
            m_vecMoveSpeed.Magnitude() <= FindPlayerVehicle()->GetMoveSpeed().Magnitude() &&
            FindPlayerVehicle()->GetMoveSpeed().Magnitude() > 0.1f)
        {
            FindPlayerPed()->SetWantedLevelNoDrop(WANTED_LEVEL1);
        }

        fImpulse -= 25.0f;
        fImpulse *= pHandling->fCollisionDamageMultiplier;

        if (fImpulse > 0.0f)
        {
            if (fImpulse > 5.0f)
            {
                if (pDriver)
                {
                    CEntity *pEnt;
                    pEnt = GetDamageEntity();
                    if (pEnt)
                    {
                        if (pEnt->GetIsTypeVehicle())
                        {
                            if (!(FindPlayerVehicle() == this &&
                                  ((CVehicle *)pEnt)->GetVehicleCreatedBy() == MISSION_VEHICLE))
                            {
                                if (((CVehicle *)pEnt)->pDriver)
                                {
                                    // Fix from SilentPatch (MIT, by Silent): the generic crash lines when the rider
                                    // has none for a bike (CJ has no CRASH_BIKE lines, so he never commented on a bike
                                    // crash)
                                    if (pDriver->Say(CONTEXT_GLOBAL_CRASH_BIKE, 0, 1.0f, false, false, false) < 0)
                                        pDriver->Say(CONTEXT_GLOBAL_CRASH_GENERIC, 0, 1.0f, false, false, false);
                                }
                            }
                        }
                    }
                }
            }

            float fOldHealth = m_nHealth;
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

            if (m_nHealth <= 1.0f && fOldHealth > 1.0f)
                m_nHealth = 1.0f;
        }
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && !m_nBikeFlags.bEngineOnFire)
    {
        m_nBikeFlags.bEngineOnFire = true;
        m_BlowUpTimer = 0.0f;
        pEntityThatSetUsOnFire = GetDamageEntity();
        if (pEntityThatSetUsOnFire)
            REGREF(pEntityThatSetUsOnFire, &pEntityThatSetUsOnFire);
    }
}


void CBike::GetComponentWorldPosition(int32 component, CVector &posn)
{
    RwMatrix *pMatrix;

    if (m_aBikeNodes[component])
    {
        pMatrix = RwFrameGetLTM(m_aBikeNodes[component]);
        posn = pMatrix->pos;
    }
    else
        printf("BikeNode missing: %d %d\n", m_nModelIndex, component);
}

bool CBike::IsComponentPresent(int32 component) const
{
    return m_aBikeNodes[component];
}

void CBike::dmgDrawCarCollidingParticles(const CVector &DamagePosition, float fImpulse, eWeaponType weaponType)
{
}

// Android's, with PC's scaling for the player (0.75), and no third event for a player driver when there's a passenger
bool CBike::DamageKnockOffRider(CVehicle *pVehicle, float fImpulse, uint16 nPieceType, CEntity *pDamageEntity,
                                CVector &vecDamagePos, CVector &vecDamageNormal)
{
    float fFallImpulse = fImpulse * 800.0f / pVehicle->m_fMass;

    if (pVehicle->GetStatus() == STATUS_PLAYER)
    {
        fFallImpulse *= 0.75f;
        if (pVehicle->pDriver)
            fFallImpulse *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.5f;
    }
    else if (pVehicle->pDriver)
    {
        if (pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike != KNOCKOFFBIKE_ALWAYSNORMAL)
            fFallImpulse *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.6f;
    }

    if (pVehicle->pDriver && pVehicle->pDriver->GetPedState() == PED_DRIVING && fFallImpulse > ABS_MINFALLTHRESHOLD &&
        (!pVehicle->pDriver->GetPedIntelligence()->GetTaskActive() ||
         pVehicle->pDriver->GetPedIntelligence()->GetTaskActive()->GetTaskType() !=
             CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY ||
         pVehicle->pDriver->GetPedType() == PEDTYPE_COP))
    {
        float fScaledFront;
        float fFrontDotProd = CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward()));
        if (fFrontDotProd > 0.85f)
        {
            fScaledFront = MAX(0.0f, DotProduct(vecDamageNormal, CVector(0.0f, 0.0f, 1.0f)));
            if (fScaledFront < 0.85f)
                fScaledFront = 0.0f;
            fScaledFront = BIKE_FRONT_MULT + BIKE_FRONT_SCALE_MULT * fScaledFront * fScaledFront;
        }
        else
            fScaledFront = BIKE_FRONT_MULT;

        float fScaledTop = BIKE_TOP_MULT;
        if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            fScaledFront = BIKE_TOP_UPSIDEDOWN_MULT;

        float fScaledBottom = BIKE_BOTTOM_MULT;
        if (pVehicle->GetModelIndex() == MODEL_SANCHEZ)
        {
            fScaledFront *= DIRTBIKE_FRONT_MULT;
            fScaledBottom *= DIRTBIKE_BOTTOM_MULT;
        }
        else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            fScaledTop *= QUADBIKE_TOP_MULT;
            fScaledFront *= QUADBIKE_FRONT_MULT;
            fScaledBottom *= QUADBIKE_BOTTOM_MULT;
        }

        if (pVehicle->pDriver && DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward()) > 0.0f)
            fScaledFront *= 1.0f - pVehicle->pDriver->GetBikeRidingSkill() * 0.6f;

        fFallImpulse *= fScaledFront * CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetForward())) +
                        CMaths::Abs(DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetRight())) * BIKE_SIDE_MULT +
                        fScaledBottom * MAX(0.0f, DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetUp())) -
                        fScaledTop * MIN(0.0f, DotProduct(vecDamageNormal, pVehicle->GetMatrix().GetUp()));

        if (pVehicle->pDriver->IsPlayer() && CCullZones::CamStairsForPlayer() &&
            CCullZones::FindZoneWithStairsAttributeForPlayer())
            fFallImpulse = 0.0f;

        if (fFallImpulse > FALLTHRESHOLD || (pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_EASY &&
                                             fFallImpulse > FALLTHRESHOLD_EASY))
        {
            if ((pVehicle->pDriver && pVehicle->pDriver->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER) ||
                (pVehicle->pPassengers[0] &&
                 pVehicle->pPassengers[0]->m_nPedFlags.CantBeKnockedOffBike == KNOCKOFFBIKE_NEVER))
                return false;

            CVector2D dir2d(-1.0f * vecDamageNormal.x, -1.0f * vecDamageNormal.y);
            int32 dirOffset = BIKE_NO_KNOCKOFF_DIRECTION;

            if (pVehicle->pDriver)
            {
                dirOffset = pVehicle->pDriver->GetLocalDirection(dir2d);
                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecDamageNormal, fImpulse,
                                         fFallImpulse * BIKE_FALL_DAMAGE_MULT, WEAPONTYPE_RAMMEDBYCAR, dirOffset, 0,
                                         NULL, true, false);
                pVehicle->pDriver->GetPedIntelligence()->AddEvent(event, false);
            }

            if (pVehicle->pPassengers[0])
            {
                if (dirOffset == BIKE_NO_KNOCKOFF_DIRECTION)
                    dirOffset = pVehicle->pPassengers[0]->GetLocalDirection(dir2d);

                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, vecDamageNormal, fImpulse,
                                         fFallImpulse * BIKE_FALL_DAMAGE_MULT, WEAPONTYPE_RAMMEDBYCAR, dirOffset, 0,
                                         NULL, false, false);
                pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
                // RV: libGTASA declares a third CEventKnockOffBike event here (DWARF line 782, for a driver who is the
                // player); declared, it calls PC's out-of-line CEventKnockOffBike constructor (4afcf0), and PC's
                // function makes two such calls, both above, so PC's source didn't have it
            }

            return true;
        }
    }

    return false;
}

CPed *CBike::KnockOffRider(eWeaponType nHitType, uint8 nLocalDirn, CPed *pPed, bool bBeingJacked)
{
    return pPed;
}

void CBike::SetRemoveAnimFlags(CPed *pPed)
{
    CAnimBlendAssociation *pAnim;

    if (pPed->GetIsTypePed())
    {
        pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER5);
        while (pAnim)
        {
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            pAnim = RpAnimBlendGetNextAssociation(pAnim, ABA_FLAG_USER5);
        }
    }
}

void CBike::ReduceHornCounter()
{
    // PC's 25 fps frames, 40 ms of the game clock (#4956, CAutomobile::ReduceHornCounter)
    if (m_cHorn > 0 && CTimer::IsNewStep(HORN_COUNT_INTERVAL_MS))
        m_cHorn--;
}

// Android's, with the time step's floor compared the other way round and the mass ratio divided before the 1.05f
void CBike::ProcessBuoyancy()
{
    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;

    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        m_nPhysicalFlags.bForceFullWaterCheck = true;
        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        CVector vecOldMoveSpeed;

        float fBuoyancyFraction = BuoyancyForce.z / (m_fMass * PHYSICAL_GRAVITY * MAX(0.01f, CTimer::GetTimeStep()));

        if (m_fBuoyancyConstant < m_fMass * PHYSICAL_GRAVITY)
            fBuoyancyFraction *= m_fMass * PHYSICAL_GRAVITY / m_fBuoyancyConstant * 1.05f;

        if (m_nPhysicalFlags.bExtraHeavy)
            fBuoyancyFraction *= 1.5f;

        float fPow = CMaths::Pow(CMaths::Max(0.5f, 1.0f - 0.05f * fBuoyancyFraction), CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;

        if (fBuoyancyFraction > 0.8f ||
            (fBuoyancyFraction > 0.4f &&
             (m_aWheelRatios[0] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] == BILLS_EXTENSION_LIMIT ||
              m_aWheelRatios[2] == BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] == BILLS_EXTENSION_LIMIT)))
        {
            m_nPhysicalFlags.bIsInWater = true;
            m_nVehicleFlags.bIsDrowning = true;

            if (m_vecMoveSpeed.z < -0.1f)
                m_vecMoveSpeed.z = -0.1f;

            if (pDriver)
            {
                pDriver->m_nPhysicalFlags.bForceFullWaterCheck = true;

                if (pDriver->IsPlayer() || !m_nBikeFlags.bWaterTight)
                {
                    if (pDriver->IsPlayer())
                        ((CPlayerPed *)pDriver)->HandlePlayerBreath(true, 1.0f);

                    if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
                        m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                    {
                        if (!pDriver->IsPlayer())
                        {
                            CPedDamageResponseCalculator damageResponseCalculator(
                                this, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, false);
                            CEventDamage event(this, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING,
                                               PED_SPHERE_CHEST, 0, false, true);
                            if (event.AffectsPed(pDriver))
                                damageResponseCalculator.ComputeDamageResponse(pDriver, event.GetDamageResponseData(),
                                                                               true);
                            else
                                event.GetDamageResponseData().SetDamageCalculated();

                            pDriver->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                    else
                    {
                        CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, GetDamageImpulseMagnitude(),
                                                 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL, true, false);
                        pDriver->GetPedIntelligence()->AddEvent(event, false);
                        m_nVehicleFlags.bEngineOn = false;
                    }
                }
            }
            else
            {
                m_nVehicleFlags.bEngineOn = false;
            }

            for (int32 i = 0; i < m_nMaxPassengers; i++)
            {
                if (pPassengers[i])
                {
                    pPassengers[i]->m_nPhysicalFlags.bForceFullWaterCheck = true;

                    if (pPassengers[i]->IsPlayer())
                        ((CPlayerPed *)pPassengers[i])->HandlePlayerBreath(true, 1.0f);

                    if (pPassengers[i]->IsPlayer() || !m_nBikeFlags.bWaterTight)
                    {
                        if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT ||
                            m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                        {
                            if (!pPassengers[i]->IsPlayer())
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
                        else
                        {
                            CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal,
                                                     GetDamageImpulseMagnitude(), 0.0f, WEAPONTYPE_DROWNING, 0, 0, NULL,
                                                     false, false);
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
    }
}

// PC's: it returns during a replay's playback, uses its own tweak values and literals in places, clamps the burst
// wheel's lean with BURST_GRIP_MULTIPLIER, and skids its wheels with fTestSkidMult2 on hard and loose ground and
// fTestSkidMult1 on roads. Notes from the draft passes: the frame takes fSteerLimitNotSkid's product assigned to
// fAdhesiveLimit itself (backed: libGTASA's location list for fAdhesiveLimit, #2155, untagged in #2777); Android's
// `*= 1.0f / (1.0f + ...)` turn resistance ends a capped scheduler region at `sub esp, 12`; the static frames'
// `!bSkipPhysics` is always true there, but it keeps their CVector operators out of line; the ratio loop counts with a
// uint16 in a block of its own (an int gets it unrolled). Was FAKEMATCH #2345, eight unused locals, now eight named
// limits (the original has about that many more numbered symbols: they fix fDotProd's x term and the length; the
// DWARF's fSpeedMag in the wheelie arm is another; seven before vecOrigMoveSpeed's declaration took the line table's
// one-line form, jnt 2026-11-19). (padcheck, 2026-11-16) Android's unset `float fMoveSpeedMag;` (libGTASA 2387, no
// location) ahead of the spring loop changes nothing (7 ints: 0; 6 ints: 2 masked; 5: 6; none: 6), as a local that's
// never referenced takes no number
void CBike::ProcessControl()
{
    static float fThrust;
    static tWheelState WheelState[4];
    float fDriveForce = 0.0f;
    float fFriction = 0.0f;
    CColModel *pColModel = &GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    uint32 nBikePCFlags = 0;
    int32 i;
    // The bike's limits as named constants (fmb, 2026-11-24; was FAKEMATCH #2345's eight unused locals): the original
    // numbers eight more locals here (8 with vecOrigMoveSpeed declared on one line as the line table has it, 7 with it
    // split; 0-7 and 9-14 differ)
    const float fMinGroundNormalZ = 0.35f;          // a contact normal's z above this is ground
    const float fSideStandSteerAngle = 0.34906587f; // 20 degrees
    const float fStillSpeed = 0.01f;
    const float fStoppedSpeed = 0.005f;
    const float fMaxTyreTemp = 1.0f;
    const float fWheelieLimit = 0.15f;
    const float fUpsideDownDot = -0.5f;
    const float fBurnoutGasPedal = 0.75f;

    m_VehicleAudioEntity.Service();

    m_nVehicleFlags.bWarnedPeds = false;

    m_bLeanMatrix = false;
    nBrakesOn = 0;
    m_nBikeFlags.bPlayerBoost = false;
    m_nVehicleFlags.bRestingOnPhysical = false;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    ProcessCarAlarm();

    ActivateBombWhenEntered();

    UpdateClumpAlpha();

    if (pDriver && (pDriver->IsPlayer() || (pPassengers[0] && pPassengers[0]->IsPlayer())))
    {
        if (m_nTestPedCollision == 1)
            m_nTestPedCollision = 2;
        else if (m_nTestPedCollision < 1)
            m_nTestPedCollision = 1;
    }
    else
        m_nTestPedCollision = 0;

    ProcessAI(nBikePCFlags);
    if (GetStatus() == STATUS_SIMPLE)
        return;

    if (m_nBikeFlags.bOnSideStand &&
        (CMaths::Abs(GetMatrix().GetRight().z) > 0.35f || CMaths::Abs(GetMatrix().GetForward().z) > 0.5f))
        m_nBikeFlags.bOnSideStand = false;

    if ((nBikePCFlags & BIKE_PROCCONT_HELD_UPRIGHT) || m_nBikeFlags.bGettingPickedUp || m_nBikeFlags.bOnSideStand)
    {
        float fBalanceSpeedMult = fDAxisX;
        CVector TurnResistance = vecTestResistance;
        CVector m_vecTurnSpeedTemp = Multiply3x3(m_vecTurnSpeed, GetMatrix());

        if (GetStatus() == STATUS_PLAYER)
        {
            if (m_aWheelRatios[0] >= 1.0f && m_aWheelRatios[1] >= 1.0f)
            {
                fBalanceSpeedMult = fDAxisXExtra;
                float fMinWheelieDampingMod = 0.05f;
                float fWheelieDampingMult = 0.2f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                if ((m_aWheelRatios[2] < 1.0f || m_aWheelRatios[3] < 1.0f) && GetMatrix().GetForward().z > 0.0f)
                    TurnResistance.x -= MIN(fMinWheelieDampingMod,
                                            fWheelieDampingMult * CMaths::Abs(pBikeHandling->fWheelieBalancePoint -
                                                                              GetMatrix().GetForward().z));
                else
                    TurnResistance.x = fInAirXRes;
            }
            else if (m_aWheelCounts[2] <= 0.0f && m_aWheelCounts[3] <= 0.0f)
            {
                fBalanceSpeedMult = fDAxisXExtra;
                float fMinWheelieDampingMod =
                    0.075f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                float fWheelieDampingMult = 0.25f * CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_DAMPING);
                if (GetMatrix().GetForward().z < 0.0f)
                    TurnResistance.x *=
                        0.9f + MIN(fMinWheelieDampingMod,
                                   fWheelieDampingMult *
                                       CMaths::Abs(pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z));
            }
        }

        TurnResistance.x *= 1.0f / (1.0f + fBalanceSpeedMult * m_vecTurnSpeedTemp.x * m_vecTurnSpeedTemp.x);
        TurnResistance.y *= 1.0f / (1.0f + fDAxisY * m_vecTurnSpeedTemp.y * m_vecTurnSpeedTemp.y);

        TurnResistance.x = CMaths::Pow(TurnResistance.x, CTimer::GetTimeStep());
        TurnResistance.y = CMaths::Pow(TurnResistance.y, CTimer::GetTimeStep());

        float fTempTurnForceX = m_vecTurnSpeedTemp.x * TurnResistance.x - m_vecTurnSpeedTemp.x;
        float fTempTurnForceY = m_vecTurnSpeedTemp.y * TurnResistance.y - m_vecTurnSpeedTemp.y;

        TurnResistance = -1.0f * GetMatrix().GetUp() * fTempTurnForceY * m_fTurnMass;
        CVector TurnOffset = GetMatrix().GetRight() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        TurnResistance = GetMatrix().GetUp() * fTempTurnForceX * m_fTurnMass;
        TurnOffset = GetMatrix().GetForward() + Multiply3x3(GetMatrix(), m_vecCOM);
        ApplyTurnForce(TurnResistance, TurnOffset);

        if (GetStatus() != STATUS_PLAYER)
            m_vecCOM = pHandling->CentreOfMass;
    }
    else
    {
        m_vecCOM.x = pHandling->CentreOfMass.x;
        m_vecCOM.y = pHandling->CentreOfMass.y;
        m_vecCOM.z = pBikeHandling->fNoRiderCOMz;
    }

    bool bSkipPhysics = false;
    // always true here: see above
    if (!bSkipPhysics && !GetIsStuck() && (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED) &&
        !m_nBikeFlags.bGettingPickedUp)
    {
        bool bForceStatic = false;
        if (!m_nVehicleFlags.bVehicleColProcessed && m_vecMoveSpeed.x == 0.0f && m_vecMoveSpeed.y == 0.0f &&
            m_vecMoveSpeed.z == 0.0f &&
            !(m_aRatioHistory[3] == 1.0f && m_aRatioHistory[3] == 1.0f && m_aRatioHistory[3] == 1.0f &&
              m_aRatioHistory[3] == 1.0f))
            bForceStatic = true;

        float fMoveSpeedLimit, fTurnSpeedLimit, fDistanceLimit;
        if (GetStatus() == STATUS_WRECKED)
        {
            fMoveSpeedLimit = 0.006f;
            fTurnSpeedLimit = 0.0015f;
            fDistanceLimit = 0.015f;
        }
        else
        {
            fMoveSpeedLimit = 0.003f;
            fTurnSpeedLimit = 0.003f * 0.3f;
            fDistanceLimit = 0.005f;
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the still test that puts
        // a bike with no rider to sleep is 25 fps's whatever the frame, as CAutomobile::ProcessControl's (its comment)
        float fAverageKept = CMaths::Pow(STATIC_TEST_AVERAGE_KEPT, CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP);
        m_vecAverageMoveSpeed = m_vecAverageMoveSpeed * fAverageKept + m_vecMoveSpeed * (1.0f - fAverageKept);
        m_vecAverageTurnSpeed = m_vecAverageTurnSpeed * fAverageKept + m_vecTurnSpeed * (1.0f - fAverageKept);
        if (((m_vecAverageMoveSpeed.MagnitudeSqr()) <= CMaths::Sqr(fMoveSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
             (m_vecAverageTurnSpeed.MagnitudeSqr()) <= CMaths::Sqr(fTurnSpeedLimit * STATIC_TEST_FRAME_TIME_STEP) &&
             GetDistanceTravelled() < fDistanceLimit * CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP) ||
            bForceStatic)
        {
            if (CTimer::IsNewStep(STATIC_TEST_FRAME_MS))
                m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES || bForceStatic)
            {
                if (!CCarCtrl::MapCouldMoveInThisArea(GetPosition().x, GetPosition().y))
                {
                    if (!bForceStatic || m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES)
                        // a bike put to sleep stays asleep through the frames that don't count (#5401), as a car does
                        // (CAutomobile::ProcessControl's comment)
                        m_nNoOfStaticFrames = STATIC_TEST_ASLEEP_FRAMES;

                    bSkipPhysics = true;

                    m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                }
            }
        }
        else
            m_nNoOfStaticFrames = 0;
    }

    for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        if (m_aGroundPhysicalPtrs[i])
        {
            m_nVehicleFlags.bRestingOnPhysical = true;
            if (CWorld::bForceProcessControl)
            {
                if (m_aGroundPhysicalPtrs[i]->GetIsInSafePosition())
                {
                    SetWasPostponed(true);
                    return;
                }
            }
        }
    }

    if (m_nVehicleFlags.bRestingOnPhysical)
    {
        bSkipPhysics = false;
        m_nNoOfStaticFrames = 0;
    }

    VehicleDamage(0.0f, 0, NULL, NULL, NULL, WEAPONTYPE_RAMMEDBYCAR);

    bool bStabiliseToVertical = false;
    if (GetDamageImpulseMagnitude() > 0.0 &&
        CMaths::Abs(DotProduct(m_vecDamageNormal, GetMatrix().GetRight())) > 0.5f &&
        m_vecMoveSpeed.MagnitudeSqr() < 0.1f)
        bStabiliseToVertical = true;
    else if (m_nBikeFlags.bGettingPickedUp)
        bStabiliseToVertical = true;

    if (bSkipPhysics)
    {
        SkipPhysics();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;

        if (m_nBikeFlags.bOnSideStand && RideAnimData.m_fBarSteerAngle < fSideStandSteerAngle)
            RideAnimData.m_fBarSteerAngle += 0.017453292f * CTimer::GetTimeStep();

        if (m_nBikeFlags.bOnSideStand)
        {
            float fTimeStepCorrectedLeanReturn = CMaths::Pow(0.97f, CTimer::GetTimeStep());
            float fRightUp = CLAMP(GetMatrix().GetRight().z, -1.0f, 1.0f);
            RideAnimData.m_fDesiredLeanAngle =
                fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle -
                (1.0f - fTimeStepCorrectedLeanReturn) * (CMaths::ASin(fRightUp) + 0.2617994f);
            RideAnimData.m_fLeanAngle = RideAnimData.m_fDesiredLeanAngle;
        }
    }
    else
    {
        if (!m_nVehicleFlags.bVehicleColProcessed)
            ProcessControlCollisionCheck(true);

        if (!(nBikePCFlags & BIKE_PROCCONT_HELD_UPRIGHT) && !m_nBikeFlags.bGettingPickedUp &&
            !m_nBikeFlags.bOnSideStand)
        {
            if (GetMatrix().GetRight().z < 0.0f)
            {
                if (m_fSteerAngle > -0.43633232f)
                    m_fSteerAngle -= 0.008726646f * CTimer::GetTimeStep();
            }
            else
            {
                if (m_fSteerAngle < 0.43633232f)
                    m_fSteerAngle += 0.008726646f * CTimer::GetTimeStep();
            }
        }

        float fDragCoefficient = m_fAirResistance;
        if (GetStatus() == STATUS_PLAYER && pDriver)
        {
            CAnimBlendAssociation *pAnimFwd =
                RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_LEANF);
            if (pAnimFwd && pAnimFwd->GetBlendAmount() > 0.5f && pAnimFwd->GetCurrentTime() > BIKE_TUCK_TIME_START &&
                pAnimFwd->GetCurrentTime() < BIKE_TUCK_TIME_END)
            {
                if (CCullZones::DoExtraAirResistanceForPlayer())
                    m_fAirResistance *= 0.85f;
                else
                    m_fAirResistance *= 0.6f;

                if (GetGasPedal() > 0.5f && DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()) > 0.25f)
                {
                    ApplyMoveForce(0.2f * m_fMass * PHYSICAL_GRAVITY * CTimer::GetTimeStep() *
                                   GetMatrix().GetForward());
                    m_nBikeFlags.bPlayerBoost = true;
                }
            }
        }

        Bool bPreviouslyInWater = m_nPhysicalFlags.bIsInWater;

        NoteBodyAgainstWall();  // the tyres' sideways share against a wall (CVehicle::ProcessBikeWheel, #4956)
        CPhysical::ProcessControl();

        m_fAirResistance = fDragCoefficient;

        ProcessBuoyancy();

        if (!bPreviouslyInWater && m_nPhysicalFlags.bIsInWater)
        {
            if (pDriver && pDriver->IsPlayer())
                ((CPlayerPed *)pDriver)->ResetPlayerBreath();
            else
            {
                for (int32 i = 0; i < m_nMaxPassengers; i++)
                {
                    if (pPassengers[i] && pPassengers[i]->IsPlayer())
                        ((CPlayerPed *)pPassengers[i])->ResetPlayerBreath();
                }
            }
        }

        float ratio;
        // a 16-bit count in a block of its own, as the original's loop isn't unrolled and the next ones count with an int
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
        // libGTASA's DWARF has no counter here: its only uint16 i is the one declared below (2318),
        // ahead of the speeds loop, and ratio's loop counts with the function's i in Android's text. With that loop
        // (or with this counter in the for, no block) cl's code differs from +3f or +91 at 0-16 unused ints (jnt2)
        {
            for (uint16 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
            {
                ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
                m_aWheelRatios[i] = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);
            }
        }

        float aWheelSpringForces[NUM_BIKE_WHEEL_LINES];
        CVector aWheelDirections[NUM_BIKE_WHEEL_LINES];
        CVector aWheelSpeeds[NUM_BIKE_WHEEL_LINES];
        CVector aWheelOffsets[NUM_BIKE_WHEEL_LINES];

        uint16 nBumpWheel = 0;
        uint16 nWheelNum = 0;
        float fForwardSpeed;

        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                aWheelOffsets[i] = m_aWheelColPoints[i].GetPosition() - GetPosition();
                aWheelDirections[i] =
                    Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd - pColData->GetLine(i).m_vecStart);
                aWheelDirections[i].Normalise();
            }
        }

        aWheelSkidmarkType[0] = aWheelSkidmarkType[1] = SKIDMARKTYPE_DEFAULT;
        bMoreSkidMarks[0] = bMoreSkidMarks[1] = false;

        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
            {
                float fSusBias = pHandling->fSuspensionBias;
                if (i == 2 || i == 3)
                    fSusBias = 1.0f - fSusBias;

                if (m_aWheelColPoints[i].GetNormal().z > fMinGroundNormalZ)
                    ApplySpringCollisionAlt(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                            m_aWheelRatios[i], fSusBias, m_aWheelColPoints[i].GetNormal(),
                                            aWheelSpringForces[i]);
                else
                    ApplySpringCollision(pHandling->fSuspensionForce, aWheelDirections[i], aWheelOffsets[i],
                                         m_aWheelRatios[i], fSusBias, aWheelSpringForces[i]);

                int32 wheelIndex;
                if (i < 2)
                    wheelIndex = 0;
                else
                    wheelIndex = 1;

                aWheelSkidmarkType[wheelIndex] =
                    (eSkidmarkType)g_surfaceInfos.GetSkidmarkType(m_aWheelColPoints[i].GetSurfaceTypeB());
                if (aWheelSkidmarkType[wheelIndex] == SKIDMARKTYPE_SANDY)
                    bMoreSkidMarks[wheelIndex] = true;
            }
            else
                aWheelOffsets[i] = Multiply3x3(GetMatrix(), pColData->GetLine(i).m_vecEnd);
        }

        uint16 i;
        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        CVector vecTestDampingDirn;
        if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT)
        {
            if (m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[0].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[1].GetNormal();
            if (vecTestDampingDirn.z > fMinGroundNormalZ)
                aWheelDirections[0] = -vecTestDampingDirn;

            if (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[1].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[0].GetNormal();
            if (vecTestDampingDirn.z > fMinGroundNormalZ)
                aWheelDirections[1] = -vecTestDampingDirn;
        }
        if (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT || m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
        {
            if (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[2].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[3].GetNormal();
            if (vecTestDampingDirn.z > fMinGroundNormalZ)
                aWheelDirections[2] = -vecTestDampingDirn;

            if (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT)
                vecTestDampingDirn = m_aWheelColPoints[3].GetNormal();
            else
                vecTestDampingDirn = m_aWheelColPoints[2].GetNormal();
            if (vecTestDampingDirn.z > fMinGroundNormalZ)
                aWheelDirections[3] = -vecTestDampingDirn;
        }

        float fMoveSpeedMag;
        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                ApplySpringDampening(pHandling->fSuspensionDamping, aWheelSpringForces[i], aWheelDirections[i],
                                     aWheelOffsets[i], aWheelSpeeds[i]);
        }

        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            aWheelSpeeds[i] = GetSpeed(aWheelOffsets[i]);
            if (m_aGroundPhysicalPtrs[i])
                aWheelSpeeds[i] -= m_aGroundPhysicalPtrs[i]->GetSpeed(m_aGroundOffsets[i]);
        }

        float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

        fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(
            m_fGasPedal, m_nCurrentGear, m_fGearChangeCount, fSpeed, NULL, NULL, m_nDriveWheelsOnGround,
            CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT));
        fDriveForce /= m_fMassMultiplier;

        fFriction = m_fBrakePedal * pHandling->fBrakeDeceleration * CTimer::GetTimeStep();

        const bool bNeutralHandling = GetStatus() != STATUS_PLAYER && GetStatus() != STATUS_PLAYER_REMOTE &&
                                      (pHandling->hFlags & HF_NPC_NEUTRAL_HANDLING);
        const float FRONT_BIAS = bNeutralHandling ? 1.0f : (2.0f * pHandling->fBrakeBias);
        const float REAR_BIAS = bNeutralHandling ? 1.0f : (2.0f * (1.0f - pHandling->fBrakeBias));
        const float FRONT_TRAC_BIAS = bNeutralHandling ? 1.0f : (2.0f * pHandling->fTractionBias);
        const float REAR_TRAC_BIAS = bNeutralHandling ? 1.0f : (2.0f - FRONT_TRAC_BIAS);

        nNoOfContactWheels = 0;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 0;

        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        {
            if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT)
                m_aWheelCounts[i] = 4.0f;
            else
                m_aWheelCounts[i] = MAX(m_aWheelCounts[i] - CTimer::GetTimeStep(), 0.0f);

            if (m_aWheelCounts[i] > 0.0f)
            {
                nNoOfContactWheels++;

                if (i == 2 || i == 3)
                    m_nDriveWheelsOnGround = 1;

                if (nNoOfContactWheels == 1)
                    m_vecAveGroundNormal = m_aWheelColPoints[i].GetNormal();
                else
                    m_vecAveGroundNormal += m_aWheelColPoints[i].GetNormal();
            }
        }

        if (nNoOfContactWheels > 0)
        {
            m_vecAveGroundNormal = m_vecAveGroundNormal / (float)nNoOfContactWheels;
            if (DotProduct(m_vecAveGroundNormal, GetMatrix().GetUp()) < fUpsideDownDot)
                m_vecAveGroundNormal *= -1.0f;
        }
        else
            m_vecAveGroundNormal = CVector(0.0f, 0.0f, 1.0f);

        float fAdhesiveScalar, fAdhesiveLimit;
        uint8 nFrontWheelLine, nRearWheelLine;
        CVector vecWheelSpeed, vecResolvedWheelOffset[2];

        if (m_aWheelRatios[0] < m_aWheelRatios[1])
            nFrontWheelLine = 0;
        else
            nFrontWheelLine = 1;
        vecResolvedWheelOffset[0].x = 0.0f;
        vecResolvedWheelOffset[0].y = pColData->GetLine(0).m_vecStart.y;
        vecResolvedWheelOffset[0].z = pColData->GetLine(0).m_vecStart.z -
                                      m_aWheelRatios[nFrontWheelLine] * m_fSuspensionLength[0] -
                                      pModelInfo->m_wheelScale * 0.5f;
        vecResolvedWheelOffset[0] = Multiply3x3(GetMatrix(), vecResolvedWheelOffset[0]);

        if (m_aWheelRatios[2] < m_aWheelRatios[3])
            nRearWheelLine = 2;
        else
            nRearWheelLine = 3;
        vecResolvedWheelOffset[1].x = 0.0f;
        vecResolvedWheelOffset[1].y = pColData->GetLine(3).m_vecStart.y;
        vecResolvedWheelOffset[1].z = pColData->GetLine(2).m_vecStart.z -
                                      m_aWheelRatios[nRearWheelLine] * m_fSuspensionLength[2] -
                                      pModelInfo->m_wheelScaleRear * 0.5f;
        vecResolvedWheelOffset[1] = Multiply3x3(GetMatrix(), vecResolvedWheelOffset[1]);

        fAdhesiveScalar = pHandling->fTractionMultiplier * m_fExtraTractionMult * G_fGravity * 0.25f;

        if (GetStatus() != STATUS_PLAYER && m_nBikeFlags.bOnSideStand && !m_nBikeFlags.bGettingPickedUp)
        {
            if (RideAnimData.m_fBarSteerAngle < fSideStandSteerAngle)
                RideAnimData.m_fBarSteerAngle += 0.02617994f * CTimer::GetTimeStep();
        }
        else if (CMaths::Abs(m_vecMoveSpeed.x) < fStillSpeed && CMaths::Abs(m_vecMoveSpeed.y) < fStillSpeed &&
                 m_fSteerAngle == 0.0f)
            RideAnimData.m_fBarSteerAngle *= CMaths::Pow(0.96f, CTimer::GetTimeStep());
        else
        {
            float fSteerLimitNotSkid;
            if (fSpeed > 0.01f && (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f) &&
                GetStatus() == STATUS_PLAYER)
            {
                CColPoint colTempPoint;
                colTempPoint.SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                colTempPoint.SetSurfaceTypeB(SURFACE_TYPE_TARMAC);
                // fAdhesiveLimit, where Android has fSteerLimitNotSkid: libGTASA's location list for fAdhesiveLimit
                // starts with d12 at 563028, right after this product's last multiply into s24 (Bike.cpp:2541), and holds
                // it through the slippy `*=` (2545) to the asin's Min (2547), where fSteerLimitNotSkid's d0 range starts.
                // In the frame, this is fAdhesiveLimit's slot for the wheels (esp+0x14)
                fAdhesiveLimit = g_surfaceInfos.GetAdhesiveLimit(colTempPoint) * pBikeHandling->fSpeedSteerFrac *
                                     fAdhesiveScalar * 4.0f;
                if (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()) ==
                        ADHESION_GROUP_LOOSE ||
                    g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()) ==
                        ADHESION_GROUP_SAND)
                    fAdhesiveLimit *= pBikeHandling->fSlippySpeedSteerMult;

                // the steering-lock conversion is written out here and in fSideForce below, as the original has it
                // (its rows put the multiply and divide at one column, 2548:59 and 2890:34; Maths.h's DEGTORAD, with
                // its bracketed parameter, is 14 bytes off)
                fSteerLimitNotSkid = CMaths::ASin(MIN(1.0f, fAdhesiveLimit / (fSpeed * fSpeed))) /
                                     (pHandling->fSteeringLock * PI / 180.0f);

                if ((m_fSteerAngle < 0.0 && RideAnimData.m_fLeanAngle < 0.0f) ||
                    (m_fSteerAngle > 0.0f && RideAnimData.m_fLeanAngle > 0.0f))
                    fSteerLimitNotSkid *= 2.0f;

                fSteerLimitNotSkid = MIN(1.0f, fSteerLimitNotSkid);
            }
            else
                fSteerLimitNotSkid = 1.0f;

            if (GetStatus() != STATUS_PLAYER)
                fSteerLimitNotSkid = 1.0f;

            RideAnimData.m_fBarSteerAngle = m_fSteerAngle * fSteerLimitNotSkid;
        }

        CVector vecOrigMoveSpeed = m_vecMoveSpeed;

        bool bDoRearWheelsFirst = (pHandling->hFlags & HF_PROCESS_REARWHEEL_1ST) != 0;
        if (!bDoRearWheelsFirst)
        {
            if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
            {
                eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_F_STD;
                float fSin = CMaths::Sin(RideAnimData.m_fBarSteerAngle);
                float fCos = CMaths::Cos(RideAnimData.m_fBarSteerAngle);

                CVector vecForward, vecRight;
                vecForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
                float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecForward -= fAlongNormal * m_aWheelColPoints[nFrontWheelLine].GetNormal();
                vecForward.Normalise();

                vecRight = CrossProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecRight.Normalise();

                if (bStabiliseToVertical)
                    vecRight.z = 0.0f;

                fThrust = 0.0f;

                m_aWheelColPoints[nFrontWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nFrontWheelLine]);
                float fBrakingAdhesiveSideLimit = 1.0f;
                if (m_fBrakingSlide > 0.0f)
                {
                    switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB()))
                    {
                    case ADHESION_GROUP_HARD:
                    case ADHESION_GROUP_LOOSE:
                        fBrakingAdhesiveSideLimit = fTestSkidMult2;
                        break;
                    case ADHESION_GROUP_ROAD:
                        fBrakingAdhesiveSideLimit = fTestSkidMult1;
                        break;
                    }
                }

                if (TreatAsPlayerForCollisions())
                    fAdhesiveLimit *=
                        g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB());
                if (m_nWheelStatus[0] == DT_WHEEL_BURST)
                    fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
                WheelState[0] = m_aWheelState[0];

                vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[0]);
                if (m_aGroundPhysicalPtrs[nFrontWheelLine])
                    vecWheelSpeed -=
                        m_aGroundPhysicalPtrs[nFrontWheelLine]->GetSpeed(m_aGroundOffsets[nFrontWheelLine]);

                ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[0], 2, fThrust,
                                 fFriction * FRONT_BIAS, fAdhesiveLimit * FRONT_TRAC_BIAS, fBrakingAdhesiveSideLimit, 0,
                                 &m_aWheelAngularVelocity[0], &WheelState[0], nWheelSpecial, m_nWheelStatus[0]);
                if ((nBikePCFlags & BIKE_PROCCONT_BOGGED_DOWN) &&
                    (WheelState[0] == WS_SPINNING || WheelState[0] == WS_SKIDDING))
                    WheelState[0] = WS_ROLLING;
            }
            else
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the front wheel
                // off the ground (a wheelie, a jump) slowed by 0.95 a frame and, here, turned by its spin a frame, so
                // at 300 fps it stopped in 0.15 s, not 1.8. Pow(0.9746794, time step) and the spin a half time step
                // are PC's values a frame at its 25 fps, so at 25 fps nothing changes
                m_aWheelAngularVelocity[0] *= CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
                m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep() * 0.5f;
            }
        }

        if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
        {
            float fRearAdhesiveScalar = fAdhesiveScalar;
            float fRearFriction = fFriction;
            eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_R_STD;
            CVector vecForward = GetMatrix().GetForward();
            CVector vecRight = GetMatrix().GetRight();

            float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nRearWheelLine].GetNormal());
            vecForward -= fAlongNormal * m_aWheelColPoints[nRearWheelLine].GetNormal();
            vecForward.Normalise();

            vecRight = CrossProduct(vecForward, m_aWheelColPoints[nRearWheelLine].GetNormal());
            vecRight.Normalise();

            if (bStabiliseToVertical)
                vecRight.z = 0.0f;

            if (GetIsHandbrakeOn())
            {
                fRearFriction = 20000.0f;
                m_fTyreTemp = fMaxTyreTemp;
            }
            else if (nBrakesOn)
            {
                fRearFriction = 0.0f;
                fRearAdhesiveScalar = 0.0f;
                ApplyTurnForce(aWheelOffsets[2], m_fSteerAngle * m_fTurnMass * BIKE_BURNOUT_STEER_MULT *
                                                     GetMatrix().GetRight() * CTimer::GetTimeStep());
            }
            else if (m_fTyreTemp < fMaxTyreTemp && m_fGasPedal > fBurnoutGasPedal)
            {
                fRearAdhesiveScalar = fAdhesiveScalar * m_fTyreTemp;
                ApplyTurnForce(aWheelOffsets[2], (1.0f - m_fTyreTemp) * m_fSteerAngle * m_fTurnMass *
                                                     BIKE_BURNOUT_STEER_MULT * GetMatrix().GetRight() *
                                                     CTimer::GetTimeStep());
            }

            if (fThrust > 0.0f && fFriction > 0.0f)
                fFriction = 0.0f;

            fThrust = fDriveForce;

            m_aWheelColPoints[nRearWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
            fAdhesiveLimit = fRearAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nRearWheelLine]);
            float fBrakingAdhesiveSideLimit = 1.0f;
            if (m_fBrakingSlide > 0.0f)
            {
                switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB()))
                {
                case ADHESION_GROUP_HARD:
                case ADHESION_GROUP_LOOSE:
                    fBrakingAdhesiveSideLimit = fTestSkidMult2;
                    break;
                case ADHESION_GROUP_ROAD:
                    fBrakingAdhesiveSideLimit = fTestSkidMult1;
                    break;
                }
            }

            if (TreatAsPlayerForCollisions())
                fAdhesiveLimit *= g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nRearWheelLine].GetSurfaceTypeB());
            if (m_nWheelStatus[1] == DT_WHEEL_BURST)
                fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
            WheelState[1] = m_aWheelState[1];

            vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[1]);
            if (m_aGroundPhysicalPtrs[nRearWheelLine])
                vecWheelSpeed -= m_aGroundPhysicalPtrs[nRearWheelLine]->GetSpeed(m_aGroundOffsets[nRearWheelLine]);

            ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[1], 2, fThrust,
                             fRearFriction * REAR_BIAS, fAdhesiveLimit * REAR_TRAC_BIAS, fBrakingAdhesiveSideLimit, 1,
                             &m_aWheelAngularVelocity[1], &WheelState[1], nWheelSpecial, m_nWheelStatus[1]);
            if ((nBikePCFlags & BIKE_PROCCONT_BOGGED_DOWN) &&
                (WheelState[1] == WS_SPINNING || WheelState[1] == WS_SKIDDING))
                WheelState[1] = WS_ROLLING;
        }
        else
        {
            if (GetIsHandbrakeOn())
                m_aWheelAngularVelocity[1] = 0.0f;
            else if (fDriveForce != 0.0f)
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the rear wheel
                // off the ground spins up with the throttle so much a time step, PC's 0.1 (back, 0.05) a frame at its
                // 25 fps
                if (fDriveForce > 0.0f)
                {
                    if (m_aWheelAngularVelocity[1] < 1.0f)
                        m_aWheelAngularVelocity[1] -= WHEEL_AIR_SPIN_UP_PER_TIME_STEP * CTimer::GetTimeStep();
                }
                else
                {
                    if (m_aWheelAngularVelocity[1] > -1.0f)
                        m_aWheelAngularVelocity[1] += WHEEL_AIR_SPIN_BACK_PER_TIME_STEP * CTimer::GetTimeStep();
                }
            }

            m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
        }

        if (nBrakesOn && m_aWheelState[1] == WS_SPINNING)
        {
            m_fTyreTemp -= 0.002f * CTimer::GetTimeStep();
            if (m_fTyreTemp < 0.0f)
                m_fTyreTemp = 0.0f;
        }
        else if (m_fTyreTemp < fMaxTyreTemp)
            m_fTyreTemp += 0.005f * CTimer::GetTimeStep();

        if (bDoRearWheelsFirst)
        {
            if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
            {
                eBikeWheelSpecial nWheelSpecial = BIKE_WHEEL_F_STD;
                float fSin = CMaths::Sin(RideAnimData.m_fBarSteerAngle);
                float fCos = CMaths::Cos(RideAnimData.m_fBarSteerAngle);

                CVector vecForward, vecRight;
                vecForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
                float fAlongNormal = DotProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecForward -= fAlongNormal * m_aWheelColPoints[nFrontWheelLine].GetNormal();
                vecForward.Normalise();

                vecRight = CrossProduct(vecForward, m_aWheelColPoints[nFrontWheelLine].GetNormal());
                vecRight.Normalise();

                fThrust = 0.0f;

                m_aWheelColPoints[nFrontWheelLine].SetSurfaceTypeA(SURFACE_TYPE_WHEELBASE);
                fAdhesiveLimit = fAdhesiveScalar * g_surfaceInfos.GetAdhesiveLimit(m_aWheelColPoints[nFrontWheelLine]);
                float fBrakingAdhesiveSideLimit = 1.0f;
                if (m_fBrakingSlide > 0.0f)
                {
                    switch (g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB()))
                    {
                    case ADHESION_GROUP_HARD:
                    case ADHESION_GROUP_LOOSE:
                        fBrakingAdhesiveSideLimit = fTestSkidMult2;
                        break;
                    case ADHESION_GROUP_ROAD:
                        fBrakingAdhesiveSideLimit = fTestSkidMult1;
                        break;
                    }
                }

                if (TreatAsPlayerForCollisions())
                    fAdhesiveLimit *=
                        g_surfaceInfos.GetWetMultiplier(m_aWheelColPoints[nFrontWheelLine].GetSurfaceTypeB());
                if (m_nWheelStatus[0] == DT_WHEEL_BURST)
                    fAdhesiveLimit *= BURST_GRIP_MULTIPLIER;
                WheelState[0] = m_aWheelState[0];

                vecWheelSpeed = GetSpeed(vecResolvedWheelOffset[0]);
                if (m_aGroundPhysicalPtrs[nFrontWheelLine])
                    vecWheelSpeed -=
                        m_aGroundPhysicalPtrs[nFrontWheelLine]->GetSpeed(m_aGroundOffsets[nFrontWheelLine]);

                ProcessBikeWheel(vecForward, vecRight, vecWheelSpeed, vecResolvedWheelOffset[0], 2, fThrust,
                                 fFriction * FRONT_BIAS, fAdhesiveLimit * FRONT_TRAC_BIAS, fBrakingAdhesiveSideLimit, 0,
                                 &m_aWheelAngularVelocity[0], &WheelState[0], nWheelSpecial, m_nWheelStatus[0]);
                if ((nBikePCFlags & BIKE_PROCCONT_BOGGED_DOWN) &&
                    (WheelState[0] == WS_SPINNING || WheelState[0] == WS_SKIDDING))
                    WheelState[0] = WS_ROLLING;
            }
            else
            {
                // the front wheel off the ground slowed per time step, as above (#4956)
                m_aWheelAngularVelocity[0] *= CMaths::Pow(WHEEL_AIR_SPIN_SLOW_PER_TIME_STEP, CTimer::GetTimeStep());
                m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
            }
        }

        for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
            m_aGroundPhysicalPtrs[i] = NULL;

        CAnimBlendAssociation *pAnimStop;
        float fStopLean = 0.0f;
        if (pDriver)
        {
            pAnimStop = RpAnimBlendClumpGetAssociation((RpClump *)pDriver->m_pRwObject, ANIM_BIKE_READY);
            if (pAnimStop)
                fStopLean = pAnimStop->GetBlendAmount() * 0.17453294f;
        }

        if (bStabiliseToVertical)
        {
            m_vecAveGroundNormal = CVector(0.0f, 0.0f, 1.0f);
            CVector vecTempRight = CrossProduct(GetMatrix().GetForward(), m_vecAveGroundNormal);
            vecTempRight.Normalise();
            m_vecAveGroundNormal = CrossProduct(vecTempRight, GetMatrix().GetForward());
            m_vecAveGroundNormal.Normalise();
        }

        float fTimeStepCorrectedLeanReturn;
        if ((nBikePCFlags & BIKE_PROCCONT_HELD_UPRIGHT) || m_nBikeFlags.bGettingPickedUp)
        {
            float fSideForce = 0.0f;

            m_vecGroundRight = CrossProduct(GetMatrix().GetForward(), m_vecAveGroundNormal);
            m_vecGroundRight.Normalise();

            if (m_pAttachToEntity)
                fSideForce = 0.0f;
            else if (nNoOfContactWheels == 0)
                // written out, see fSteerLimitNotSkid above
                fSideForce = m_fSteerAngle / (pHandling->fSteeringLock * PI / 180.0f) * CTimer::GetTimeStep() * -0.004f;
            else if (m_nPhysicalFlags.bInfiniteMass)
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2443).
                // split; libGTASA declares vecTempSpeed and inlines its operator- on one line
                // (2894), Android's `CVector vecTempSpeed = vecOrigMoveSpeed - m_vecOldSpeedForPlayback;`. With it
                // (and vecOrigMoveSpeed's one line): 0-14 unused ints all differ, the nearest 10 (8 bytes off at +1561),
                // 9 15, 11 and 12 12, each an operand order
                CVector vecTempSpeed;
                vecTempSpeed = vecOrigMoveSpeed - m_vecOldSpeedForPlayback;
                m_vecOldSpeedForPlayback = vecOrigMoveSpeed;
                fSideForce = DotProduct(vecTempSpeed, m_vecGroundRight);
            }
            else
                fSideForce = DotProduct(m_vecMoveSpeed - vecOrigMoveSpeed, m_vecGroundRight);

            fSideForce /= MAX(0.01f, CTimer::GetTimeStep()) * PHYSICAL_GRAVITY;

            if (m_nWheelStatus[0] == DT_WHEEL_BURST)
            {
                if (fSideForce > BURST_GRIP_MULTIPLIER * pBikeHandling->fMaxBankAngle)
                    fSideForce = BURST_GRIP_MULTIPLIER * pBikeHandling->fMaxBankAngle;
                else if (fSideForce < -(BURST_GRIP_MULTIPLIER * pBikeHandling->fMaxBankAngle))
                    fSideForce = -(BURST_GRIP_MULTIPLIER * pBikeHandling->fMaxBankAngle);
            }
            else
            {
                if (fSideForce > pBikeHandling->fMaxBankAngle)
                    fSideForce = pBikeHandling->fMaxBankAngle;
                else if (fSideForce < -pBikeHandling->fMaxBankAngle)
                    fSideForce = -pBikeHandling->fMaxBankAngle;
            }

            fTimeStepCorrectedLeanReturn = CMaths::Pow(pBikeHandling->fDesLeanReturnFrac, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle =
                fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle +
                (1.0f - fTimeStepCorrectedLeanReturn) * (CMaths::ASin(fSideForce) - fStopLean);
        }
        else if (m_nBikeFlags.bOnSideStand)
        {
            fTimeStepCorrectedLeanReturn = CMaths::Pow(0.97f, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle = fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle -
                                               (1.0f - fTimeStepCorrectedLeanReturn) *
                                                   (CMaths::ASin(GetMatrix().GetRight().z) + fStopLean + 0.2617994f);
        }
        else
        {
            fTimeStepCorrectedLeanReturn = CMaths::Pow(0.95f, CTimer::GetTimeStep());
            RideAnimData.m_fDesiredLeanAngle = fTimeStepCorrectedLeanReturn * RideAnimData.m_fDesiredLeanAngle;
        }

        RideAnimData.m_fLeanAngle = RideAnimData.m_fDesiredLeanAngle;

        for (i = 0; i < NUM_BIKE_WHEELS; i++)
            m_aWheelState[i] = WheelState[i];

        if (m_fGasPedal < 0.0f && m_aWheelState[1] == WS_SPINNING)
            m_aWheelState[1] = WS_ROLLING;

        if (GetStatus() == STATUS_PLAYER)
            ProcessSirenAndHorn(true);
        else
            ReduceHornCounter();
    }

    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE && GetStatus() != STATUS_WRECKED)
    {
        if (GetVehicleType() != VEHICLE_TYPE_BMX)
        {
            RwMatrix *pParentMat = GetRwMatrix();
            if (!m_fxSysEngFire && pParentMat)
            {
                CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
                CVector engineOffset = pModelInfo->GetPosnOnVehicle(VEHICLE_ENGINE_POSN);
                m_fxSysEngFire = g_fxMan.CreateFxSystem("fire_bike", &engineOffset, pParentMat, false);
                if (m_fxSysEngFire)
                {
                    m_fxSysEngFire->Play();
                    CEventVehicleOnFire event(this);
                    GetEventGlobalGroup()->Add(event, false);
                }
            }
        }

        m_BlowUpTimer += CTimer::GetTimeElapsedInMilliseconds();
        if (m_BlowUpTimer > BIKE_BURN_TIME_TO_BLOW_UP)
            BlowUpCar(pEntityThatSetUsOnFire, false);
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

    ProcessDelayedExplosion();

    float fBumpShakePad = 0.0f;
    float fSurfaceShakePad = 0.0f;
    float fVelSqr = m_vecMoveSpeed.MagnitudeSqr();
    for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        float fWheelRatioDiff;
        fWheelRatioDiff = m_aRatioHistory[i] - m_aWheelRatios[i];
        if (fWheelRatioDiff > 0.3f && (i == 0 || i == 2) && fVelSqr > 0.2f * 0.2f)
        {
            if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS)
            {
                if (fWheelRatioDiff > fBumpShakePad)
                    fBumpShakePad = fWheelRatioDiff;
            }
        }

        if (m_aWheelRatios[i] < 1.0f && GetStatus() == STATUS_PLAYER)
        {
            float fShake = 0.1f * g_surfaceInfos.GetRoughness(m_aWheelColPoints[i].GetSurfaceTypeB());
            fSurfaceShakePad = CMaths::Max(fSurfaceShakePad, fShake);
        }

        m_aRatioHistory[i] = m_aWheelRatios[i];
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
    }

    // the pad's bump and surface shakes are cut for the last 1247 ms of every 2048, as the car's
    if ((CTimer::GetTimeInMilliseconds() & 2047) > 800)
    {
        if (fSurfaceShakePad >= 0.29f)
            fBumpShakePad = 0.0f;
        fSurfaceShakePad = 0.0f;
    }

    float fTempMoveSpeed = 0.0f;
    if ((fBumpShakePad > 0.0f || fSurfaceShakePad > 0.0f) && GetStatus() == STATUS_PLAYER)
    {
        fTempMoveSpeed = m_vecMoveSpeed.MagnitudeSqr();
        if (fTempMoveSpeed > 0.1f * 0.1f)
        {
            fTempMoveSpeed = CMaths::Sqrt(fTempMoveSpeed);
            if (fBumpShakePad > 0.0f)
            {
                uint8 nFreq = MIN(250.0f, fTempMoveSpeed / m_fMass * fBumpShakePad * 400000.0f + 100.0f);
                uint16 nLength = 20000.0f * CTimer::GetTimeStep() / nFreq;
                CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
            }
            else
            {
                uint8 nFreq = MIN(150.0f, fTempMoveSpeed / m_fMass * fSurfaceShakePad * 400000.0f + 40.0f);
                uint16 nLength = 5000.0f * CTimer::GetTimeStep() / nFreq;
                CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
            }
        }
    }

    m_nVehicleFlags.bVehicleColProcessed = false;
    m_nVehicleFlags.bAudioChangingGear = false;

    if (!m_nVehicleFlags.bWarnedPeds)
        CCarCtrl::ScanForPedDanger(this);

    if (m_nPhysicalFlags.bInfiniteMass && m_nPhysicalFlags.bInfiniteMassFixed)
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecMoveFriction = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnFriction = CVector(0.0f, 0.0f, 0.0f);
    }
    // A fix of PC's own frame-rate dependence (#4956, fps5): a bike under fStoppedSpeed with no gas has its move speed
    // (and its yaw speed) zeroed, once a frame. Its roll and pitch speeds are kept, so between two stops the springs,
    // the rider's stabiliser and the tyres turn it about its centre of mass while it can't move. At 25 fps a roll dies
    // down at once; the more stops a second, the slower it dies (some 4 s at 120 fps), and from between 200 and 300 fps
    // it grows instead: a stopped BMX or mountain bike rocks from side to side, 2.4 degrees of roll (36 of the rider's
    // drawn lean) at 300 fps and 4.6 (51) uncapped, and an NRG-500 too once it has stopped after a ride. The stop now
    // comes once in each 40 ms of the game clock, PC's 25 fps frame, so the forces between two stops are those of one
    // 25 fps frame and fStoppedSpeed (0.005, a speed a time step) keeps its meaning. At 25 fps it's every frame, as PC's
    else if (!bSkipPhysics && (GetGasPedal() == 0.0f || GetStatus() == STATUS_WRECKED) &&
             CTimer::IsNewStep(BIKE_STOP_INTERVAL_MS) &&
             CMaths::Abs(m_vecMoveSpeed.x) < fStoppedSpeed && CMaths::Abs(m_vecMoveSpeed.y) < fStoppedSpeed &&
             CMaths::Abs(m_vecMoveSpeed.z) < fStoppedSpeed &&
             !(GetDamageImpulseMagnitude() > 0.0f && GetDamageEntity() == FindPlayerPed()))
    {
        m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        m_vecTurnSpeed.z = 0.0f;
    }

    if ((nBikePCFlags & BIKE_PROCCONT_HELD_UPRIGHT) || m_nBikeFlags.bGettingPickedUp || m_nBikeFlags.bOnSideStand)
    {
        float fDotProd = DotProduct(GetMatrix().GetRight(), m_vecAveGroundNormal);
        if (fDotProd > 1.0f)
            fDotProd = 1.0f;
        else if (fDotProd < -1.0f)
            fDotProd = -1.0f;

        CVector vecCOM = Multiply3x3(GetMatrix(), m_vecCOM);
        if (nBikePCFlags & BIKE_PROCCONT_HELD_UPRIGHT)
        {
            ApplyTurnForce(fDotProd * fRiderStabiliseForce * m_fTurnMass * GetMatrix().GetUp() * CTimer::GetTimeStep(),
                           vecCOM + GetMatrix().GetRight());
            m_nBikeFlags.bOnSideStand = false;
        }
        else
            ApplyTurnForce(fDotProd * fPickUpStabiliseForce * m_fTurnMass * GetMatrix().GetUp() * CTimer::GetTimeStep(),
                           vecCOM + GetMatrix().GetRight());

        if (GetStatus() != STATUS_PLAYER)
            return;

        float fWheelieStabiliseForce = 0.0f;
        if (m_aWheelCounts[0] <= 0.0f && m_aWheelCounts[1] <= 0.0f && GetMatrix().GetForward().z > 0.0f &&
            (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f))
        {
            fWheelieStabiliseForce = pBikeHandling->fWheelieBalancePoint - GetMatrix().GetForward().z;
            if (fWheelieStabiliseForce > fWheelieLimit)
                fWheelieStabiliseForce = MAX(0.0f, 0.3f - fWheelieStabiliseForce);
            else if (fWheelieStabiliseForce < -0.08f)
                fWheelieStabiliseForce = MIN(0.0f, -0.14f - fWheelieStabiliseForce);

            fWheelieStabiliseForce *= pBikeHandling->fRearBalanceMult * MIN(0.1f, m_vecMoveSpeed.Magnitude());
            fWheelieStabiliseForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_FORCE);
            ApplyTurnForce(fWheelieStabiliseForce * m_fTurnMass * CTimer::GetTimeStep() * 0.5f * GetMatrix().GetUp(),
                           vecCOM + GetMatrix().GetForward());

            ApplyTurnForce(pBikeHandling->fWheelieSteerMult * RideAnimData.m_fBarSteerAngle * m_fTurnMass *
                               CTimer::GetTimeStep() * 0.5f * GetMatrix().GetRight(),
                           vecCOM + GetMatrix().GetForward());

            // The DWARF's local, where Android declares it, but the length is worked out again at both uses below.
            // libGTASA's DWARF inlines one Magnitude here (3326) and keeps fSpeedMag in d0 for both products, but PC's
            // code computes the length at each product (fSpeedMag at both gives one, 0x25 bytes shorter): PC's text
            // isn't mobile's here
            float fSpeedMag = m_vecMoveSpeed.Magnitude();
            static float WHEELIE_STEER_MOVE_FORCE_MULT = 0.01f;
            ApplyMoveForce(m_vecMoveSpeed.Magnitude() * m_fMass * pBikeHandling->fWheelieSteerMult *
                           RideAnimData.m_fBarSteerAngle * CTimer::GetTimeStep() * WHEELIE_STEER_MOVE_FORCE_MULT *
                           GetMatrix().GetRight() * m_vecMoveSpeed.Magnitude());

            static float WHEELIE_STEER_LEAN_ANGLE_MULT = -0.1f;
            RideAnimData.m_fLeanAngle +=
                CTimer::GetTimeStep() * RideAnimData.m_fBarSteerAngle * WHEELIE_STEER_LEAN_ANGLE_MULT;
        }
        else if (m_aWheelCounts[2] <= 0.0f && m_aWheelCounts[3] <= 0.0f && GetMatrix().GetForward().z < 0.0f &&
                 (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f))
        {
            fWheelieStabiliseForce = pBikeHandling->fStoppieBalancePoint - GetMatrix().GetForward().z;
            if (fWheelieStabiliseForce > fWheelieLimit)
                fWheelieStabiliseForce = MAX(0.0f, 0.3f - fWheelieStabiliseForce);
            else if (fWheelieStabiliseForce < -fWheelieLimit)
                fWheelieStabiliseForce = MIN(0.0f, -0.3f - fWheelieStabiliseForce);

            float fSpeedMag = m_vecMoveSpeed.Magnitude();
            fWheelieStabiliseForce *= pBikeHandling->fFrontBalanceMult * MIN(0.1f, fSpeedMag);
            fWheelieStabiliseForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_BALANCE_FORCE);
            ApplyTurnForce(fWheelieStabiliseForce * m_fTurnMass * CTimer::GetTimeStep() * 0.5f * GetMatrix().GetUp(),
                           vecCOM + GetMatrix().GetForward());

            static float STOPPIE_RUDDER_EFFECT_MULT = 0.05f;
            float fSideForce = DotProduct(m_vecMoveSpeed, GetMatrix().GetRight());
            fSideForce *= m_fTurnMass * CTimer::GetTimeStep() * STOPPIE_RUDDER_EFFECT_MULT;
            CVector vecFlatFwd = CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetRight());
            vecFlatFwd.Normalise();
            ApplyTurnForce(-fSideForce * GetMatrix().GetRight(), -vecFlatFwd);
        }
    }
}

// PC's: the player's inputs go by which player is driving, the bomb goes off on the car gun button with no bomb test,
// and the lean force is scaled by half the sum of the pedal and the speed scale
bool CBike::ProcessAI(uint32 &nProcContFlags)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    AutoPilot.SlowingDownForCar = false;
    AutoPilot.SlowingDownForPed = false;

    if (AutoPilot.RecordingNumber >= 0 && !CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
    {
        nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;
        return false;
    }

    switch (GetStatus())
    {
    case STATUS_PLAYER:
        nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;
        m_nBikeFlags.bGettingPickedUp = false;

        if (FindPlayerPed()->GetPedState() != PED_EXIT_CAR &&
            FindPlayerPed()->GetPedState() != PED_DRAGGED_FROM_CAR)
        {
            if (pDriver)
            {
                if (CWorld::Players[0].pPed == pDriver)
                    ProcessControlInputs(0);
                else if (CWorld::Players[1].pPed == pDriver)
                    ProcessControlInputs(1);
            }

            float fLeanForce = 0.0f;
            if (RideAnimData.m_fLeanFwd < 0.0f)
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanBakCOMMult;

                if ((GetBrakePedal() == 0.0f && !GetIsHandbrakeOn()) || nNoOfContactWheels == 0)
                {
                    float fMoveSpeedMult = CMaths::Min(BIKE_BALANCE_MOVESPEED_CAP, m_vecMoveSpeed.Magnitude());
                    fLeanForce =
                        RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanBakForceMult * fMoveSpeedMult;
                    fLeanForce *= 0.5f * (GetGasPedal() +
                                          CMaths::Max(fMoveSpeedMult / BIKE_BALANCE_MOVESPEED_CAP, GetGasPedal()));
                    fLeanForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_WHEELIE_MULT);
                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }
            else
            {
                m_vecCOM.y = pHandling->CentreOfMass.y + RideAnimData.m_fLeanFwd * pBikeHandling->fLeanFwdCOMMult;

                if (GetBrakePedal() < 0.0f || nNoOfContactWheels == 0)
                {
                    float fMoveSpeedMult = CMaths::Min(BIKE_BALANCE_MOVESPEED_CAP, m_vecMoveSpeed.Magnitude());
                    fLeanForce =
                        RideAnimData.m_fLeanFwd * m_fTurnMass * pBikeHandling->fLeanFwdForceMult * fMoveSpeedMult;
                    fLeanForce *= 0.5f * (GetBrakePedal() +
                                          CMaths::Max(fMoveSpeedMult / BIKE_BALANCE_MOVESPEED_CAP, GetBrakePedal()));
                    fLeanForce *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BIKE_WHEELIE_MULT);
                    ApplyTurnForce(-fLeanForce * CTimer::GetTimeStep() * GetMatrix().GetUp(),
                                   m_vecCOM + GetMatrix().GetForward());
                }
            }

            PruneReferences();

            if (GetStatus() == STATUS_PLAYER)
                DoDriveByShootings();

            DoSoftGroundResistance(nProcContFlags);
        }

        if (CPad::GetPad(0)->CarGunJustDown())
            ActivateBomb();
        break;
    case STATUS_PLAYER_PLAYBACKFROMBUFFER:
        nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;
        break;
    case STATUS_SIMPLE:
        CCarAI::UpdateCarAI(this);
        CPhysical::ProcessControl();
        CCarCtrl::UpdateCarOnRails(this);

        nNoOfContactWheels = 2;
        m_nDriveWheelsOnGroundLastFrame = m_nDriveWheelsOnGround;
        m_nDriveWheelsOnGround = 2;

        pHandling->Transmission.CalculateGearForSimpleCar(AutoPilot.ActualSpeed / 50.0f, m_nCurrentGear);

        m_aWheelPitchAngles[0] +=
            CTimer::GetTimeStep() * ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed,
                                                         0.5f * pModelInfo->GetWheelScale(true));
        m_aWheelPitchAngles[1] +=
            CTimer::GetTimeStep() * ProcessWheelRotation(WS_ROLLING, GetMatrix().GetForward(), m_vecMoveSpeed,
                                                         0.5f * pModelInfo->GetWheelScale(false));

        PlayHornIfNecessary();
        ReduceHornCounter();

        m_nVehicleFlags.bVehicleColProcessed = false;
        m_nVehicleFlags.bAudioChangingGear = false;
        m_nBikeFlags.bWheelieForCamera = false;
        return true;
    case STATUS_PHYSICS:
    case STATUS_GHOST:
        CCarAI::UpdateCarAI(this);
        CCarCtrl::SteerAICarWithPhysics(this);
        PlayHornIfNecessary();

        nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;
        m_nBikeFlags.bWheelieForCamera = false;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        else
            m_nBikeFlags.bGettingPickedUp = false;
        break;
    case STATUS_ABANDONED:
        SetBrakePedal(0.0f);
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f || m_nBikeFlags.bOnSideStand)
            SetIsHandbrakeOn(true);
        else
            SetIsHandbrakeOn(false);

        SetGasPedal(0.0f);
        m_cHorn = 0;

        if ((pDriver || pPassengers[0] || m_nVehicleFlags.bIsBeingCarJacked) && !m_nBikeFlags.bOnSideStand)
            nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;

        RideAnimData.m_fAnimLeanLeft = 0.0f;
        RideAnimData.m_fAnimLeanFwd = 0.0f;
        m_nBikeFlags.bWheelieForCamera = false;

        if (m_nVehicleFlags.bIsBeingCarJacked)
        {
            SetGasPedal(0.0f);
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        break;
    case STATUS_PLAYER_DISABLED:
        if (m_vecMoveSpeed.MagnitudeSqr() < 0.01f)
        {
            SetBrakePedal(1.0f);
            SetIsHandbrakeOn(true);
        }
        else
        {
            SetBrakePedal(0.0f);
            SetIsHandbrakeOn(false);
        }
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        m_cHorn = 0;
        nProcContFlags += BIKE_PROCCONT_HELD_UPRIGHT;
        m_nBikeFlags.bWheelieForCamera = false;
        break;
    case STATUS_WRECKED:
        SetBrakePedal(0.05f);
        SetIsHandbrakeOn(true);
        SetSteerAngle(0.0f);
        SetGasPedal(0.0f);
        m_cHorn = 0;
        m_nBikeFlags.bWheelieForCamera = false;
        RideAnimData.m_fAnimLeanLeft = 0.0f;
        RideAnimData.m_fAnimLeanFwd = 0.0f;
        break;
    }

    return true;
}

void CBike::ProcessControlCollisionCheck(bool bDoMovement)
{
    CMatrix matOld(GetMatrix());

    SetIsStuck(false);

    SkipPhysics();

    m_fTrueDistanceTravelled = 0.0f;
    m_nPhysicalFlags.bSkipLineCol = false;
    m_nPhysicalFlags.bHalfSpeedCollision = false;

    for (int i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
        m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;

    if (bDoMovement)
    {
        ApplyMoveSpeed();
        ApplyTurnSpeed();

        uint16 nCounter = 0;
        while (CheckCollision() && nCounter++ < 5)  // up to five tries to move clear, as the car's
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

void CBike::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    ResetSuspension();

    CWorld::Add(this);
}

void CBike::ResetSuspension()
{
    int32 i;
    for (i = 0; i < NUM_BIKE_WHEELS; i++)
    {
        m_aWheelPitchAngles[i] = 0.0f;
        m_aWheelState[i] = WS_ROLLING;
    }

    for (i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        m_aWheelRatios[i] = 1.0f;
        m_aWheelCounts[i] = 0.0f;
    }
}

// Android's, with CBmx::PreRender's forms, but for the siren's tests in another order, the exhaust test's dot product
// and the status test written out as CBmx's is
void CBike::PreRender()
{
    CVehicle::PreRender();

    CColModel &colModel = GetColModel();
    CCollisionData *pColData = colModel.GetCollisionData();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        float ratio = 1.0f - m_fSuspensionLength[0] / m_fLineLength[0];
        if (m_aWheelRatios[1] < m_aWheelRatios[0])
            ratio = (m_aWheelRatios[1] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[0] - ratio) / (1.0f - ratio);

        float fHeight = pColData->m_pLineArray[0].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[0] * ratio;

        m_aWheelSuspensionHeights[0] += (fHeight - m_aWheelSuspensionHeights[0]) * 0.75f;

        ratio = 1.0f - m_fSuspensionLength[2] / m_fLineLength[2];
        if (m_aWheelRatios[3] < m_aWheelRatios[2])
            ratio = (m_aWheelRatios[3] - ratio) / (1.0f - ratio);
        else
            ratio = (m_aWheelRatios[2] - ratio) / (1.0f - ratio);

        fHeight = pColData->m_pLineArray[2].m_vecStart.z;
        if (ratio > 0.0f)
            fHeight -= m_fSuspensionLength[2] * ratio;

        m_aWheelSuspensionHeights[1] += (fHeight - m_aWheelSuspensionHeights[1]) * 0.75f;
    }

    if (GetStatus() == STATUS_PHYSICS || GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_PLAYBACKFROMBUFFER ||
        GetStatus() == STATUS_SIMPLE)
    {
        // the other way round from Android's: set when the rear wheel skids, and flag 4 goes on when it isn't
        bool8 bDoFrontSkidSmoke = false;
        if (m_aWheelState[1] == WS_SKIDDING)
            bDoFrontSkidSmoke = true;

        float fTempSpeed = m_vecMoveSpeed.Magnitude();
        float fOutsideVector;
        uint32 nWheelParticleFlags;
        int32 nExtendToLine = -1, nUseWheelLine;
        CVector vecWheelColPoint;

        for (int32 i = 0; i < NUM_BIKE_WHEELS; i++)
        {
            if (i == 0)
            {
                nUseWheelLine = 0;
                if (m_aRatioHistory[0] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 1;
            }
            else
            {
                nUseWheelLine = 3;
                if (m_aRatioHistory[3] >= BILLS_EXTENSION_LIMIT && m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT)
                    nUseWheelLine = 2;
            }

            nWheelParticleFlags = 0;
            if (i == 0 && !bDoFrontSkidSmoke)
                nWheelParticleFlags |= WHEEL_PARTICLES_NO_SKID;

            float fTyreTouchSide = GetColModel().GetBoundBoxMin().z * 0.8f * CMaths::Sin(RideAnimData.m_fLeanAngle);
            CVector vecRearWheelColPoint = m_aWheelColPoints[nUseWheelLine].GetPosition();
            vecRearWheelColPoint += fTyreTouchSide * GetMatrix().GetRight();

            if (bWheelBloody[i])
                nWheelParticleFlags += WHEEL_PARTICLES_BLOODY;

            if (bMoreSkidMarks[i])
                nWheelParticleFlags += WHEEL_PARTICLES_MORE_SKIDMARKS;

            if (RideAnimData.m_fLeanAngle > 0.0f)
                fOutsideVector = -1.0f;
            else
                fOutsideVector = 1.0f;

            AddSingleWheelParticles(m_aWheelState[i], m_nWheelStatus[i], m_aRatioHistory[nUseWheelLine], fTempSpeed,
                                    &m_aWheelColPoints[nUseWheelLine], &vecRearWheelColPoint, fOutsideVector, i,
                                    aWheelSkidmarkType[i], &bWheelBloody[i], nWheelParticleFlags);
        }
    }

    m_bLeanMatrix = false;
    CalculateLeanMatrix();

    const float SPEED_LIMIT_NO_EXHAUSTS = 130.0f;
    const float fAutomobileSpeed = DotProduct(GetMatrix().GetForward(), m_vecMoveSpeed) / GAME_VELOCITY_CONST;
    if (m_nVehicleFlags.bEngineOn && !(pHandling->mFlags & MF_NO_EXHAUST) &&
        fAutomobileSpeed < SPEED_LIMIT_NO_EXHAUSTS && !m_nVehicleFlags.bIsDrowning)
        AddExhaustParticles();

    AddDamagedVehicleParticles();

    if (GetModelIndex() == MODEL_COPBIKE && m_nVehicleFlags.bSirenOrAlarm && m_nVehicleFlags.bEngineOn &&
        !m_nPhysicalFlags.bRenderScorched)
    {
        CVector SirenCoorsL(0.28f, 0.6f, 0.3f);
        CVector SirenCoorsR(-0.28f, 0.6f, 0.3f);

        UInt32 TimeVal;
        UInt8 Red, Blue;

        TimeVal = CTimer::GetTimeInMilliseconds() & 511;

        if (TimeVal < 256)
        {
            Red = (UInt8)TimeVal;
            Blue = 255 - Red;
            CCoronas::RegisterCorona((u_native)this + VEHICLE_SIREN_CORONA_ID_OFFSET, this,
                                     CTimeCycle::GetSpriteBrightness() * 255.0f, 0, 0, 255, SirenCoorsR, 0.4f, 40.0f,
                                     CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, 30.0f, false, true);
        }
        else
        {
            Red = 512 - TimeVal;
            Blue = 255 - Red;
            CCoronas::RegisterCorona((u_native)this + VEHICLE_SIREN_CORONA_ID_OFFSET + 1, this, 0, 0,
                                     CTimeCycle::GetSpriteBrightness() * 255.0f, 255, SirenCoorsL, 0.4f, 40.0f,
                                     CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_NONE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, 30.0f, false, true);
        }

        // the forward vector first: the original adds it to the position's y and z, and the position to its x
        CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, GetPosition() + GetMatrix().GetForward() + GetMatrix().GetUp() * 0.5f,
                               CVector(0.0f, 0.0f, 0.0f), 10.0f, Red / 1024.0f, 0.0f, Blue / 1024.0f, CPointLights::FOGEFF_OFF, true, NULL);
    }

    DoVehicleLights(m_LeanMatrix, VEHICLE_LIGHTS_IGNORE_DAMAGE);

    CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_BIKE);

    CMatrix matrix;
    CVector posn;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);

    CVector vecWheelSpeed;
    CVector vecWheelOffset;
    float fSin = CMaths::Sin(m_fSteerAngle);
    float fCos = CMaths::Cos(m_fSteerAngle);
    CVector vecFrontForward = Multiply3x3(GetMatrix(), CVector(-fSin, fCos, 0.0f));
    CVector vecRearForward = GetMatrix().GetForward();

    if (m_aWheelCounts[0] > 0.0f || m_aWheelCounts[1] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[0].m_vecStart.z -
                           MIN(m_aRatioHistory[0], m_aRatioHistory[1]) * m_fSuspensionLength[0] -
                           pModelInfo->m_wheelScale * 0.5f;
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[0] =
            ProcessWheelRotation(WS_ROLLING, vecFrontForward, vecWheelSpeed, pModelInfo->m_wheelScale * 0.5f);
        m_aWheelPitchAngles[0] += m_aWheelAngularVelocity[0] * CTimer::GetTimeStep();
    }

    if (m_aWheelCounts[2] > 0.0f || m_aWheelCounts[3] > 0.0f)
    {
        vecWheelOffset.x = 0.0f;
        vecWheelOffset.y = 0.5f * (pColData->m_pLineArray[2].m_vecStart.y + pColData->m_pLineArray[3].m_vecStart.y);
        vecWheelOffset.z = pColData->m_pLineArray[2].m_vecStart.z -
                           MIN(m_aRatioHistory[2], m_aRatioHistory[3]) * m_fSuspensionLength[2] -
                           pModelInfo->m_wheelScale * 0.5f;
        vecWheelSpeed = GetSpeed(vecWheelOffset);

        m_aWheelAngularVelocity[1] =
            ProcessWheelRotation(m_aWheelState[1], vecRearForward, vecWheelSpeed, pModelInfo->m_wheelScaleRear * 0.5f);
        m_aWheelPitchAngles[1] += m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    }

    if (m_aBikeNodes[BIKE_FORKS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_FORKS]), false);
        posn = matrix.GetTranslate();

        CMatrix tempMat;
        RwMatrix tempRwMat;
        tempMat.m_pRwMat = &tempRwMat;
        tempMat.SetUnity();
        tempMat.UpdateRW();

        CQuaternion tempQuat;
        CVector vecRotAxis(0.0f, CMaths::Sin(DEGTORAD(pModelInfo->GetSteerAngle())),
                           -CMaths::Cos(DEGTORAD(pModelInfo->GetSteerAngle())));

        vecRotAxis.Normalise();

        tempQuat.Set(&vecRotAxis, -RideAnimData.m_fBarSteerAngle);
        tempQuat.Get(tempMat.m_pRwMat);
        tempMat.Update();

        matrix.SetUnity();
        matrix *= tempMat;
        matrix.Translate(posn);
        matrix.UpdateRW();

        if (m_aBikeNodes[BIKE_HANDLEBARS])
        {
            matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_HANDLEBARS]), false);
            posn = matrix.GetTranslate();
            if (GetStatus() == STATUS_ABANDONED || GetStatus() == STATUS_WRECKED)
            {
                matrix.SetUnity();
                matrix *= tempMat;
                matrix.Translate(posn);
            }
            else
                matrix.SetTranslate(posn);
            matrix.UpdateRW();
        }
    }

    if (m_aBikeNodes[BIKE_SWINGARM])
    {
        float fRotateAng = CMaths::ASin((m_aWheelSuspensionHeights[1] - m_aWheelOrigHeights[1]) / m_fSwingArmLength) * -1.0f;
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_SWINGARM]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotate(fRotateAng, 0.0f, 0.0f);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_WHEEL_F]), false);
    posn = matrix.GetTranslate();
    posn.z = m_aWheelSuspensionHeights[0] - m_fForkZOffset;
    posn.y = 0.5f * (pColData->m_pLineArray[0].m_vecStart.y + pColData->m_pLineArray[1].m_vecStart.y) - m_fForkYOffset;
    posn.y -= (m_aWheelSuspensionHeights[0] - m_aWheelOrigHeights[0]) * m_fSteerAngleTan;

    if (m_nWheelStatus[0] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[0], 0.0f, CMaths::Sin(m_aWheelPitchAngles[0]) * 0.05f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[0]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_MUDGUARD_F]), false);
    matrix.GetTranslate().x = posn.x;
    matrix.GetTranslate().y = posn.y;
    matrix.GetTranslate().z = posn.z;
    matrix.UpdateRW();

    matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_WHEEL_R]), false);
    posn = matrix.GetTranslate();
    if (m_nWheelStatus[1] == DT_WHEEL_BURST)
        matrix.SetRotate(m_aWheelPitchAngles[1], 0.0f, CMaths::Sin(m_aWheelPitchAngles[1]) * 0.07f);
    else
        matrix.SetRotateX(m_aWheelPitchAngles[1]);
    matrix.Translate(posn);
    matrix.UpdateRW();

    if (m_aBikeNodes[BIKE_CHASSIS])
    {
        matrix.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_CHASSIS]), false);
        posn = matrix.GetTranslate();
        posn.z = colModel.GetBoundBoxMin().z * 0.9f * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
        matrix.SetRotateX(CMaths::Abs(RideAnimData.m_fLeanAngle) * BIKE_LEAN_TO_PITCH_SCALE);
        matrix.RotateY(RideAnimData.m_fLeanAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
}

void CBike::Render()
{
    Int32 alphaTestRef = 0;
    RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &alphaTestRef);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)1);

    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;  // seen in the last 3 s

    CVehicle::Render();

    if (m_bLightOnFR)
    {
        CalculateLeanMatrix();
        DoHeadLightBeam(0, m_LeanMatrix, true);
    }

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)alphaTestRef);
}

int32 CBike::ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints)
{
    if (GetStatus() != STATUS_SIMPLE)
        m_nVehicleFlags.bVehicleColProcessed = true;

    // libGTASA's DWARF has colModel and the rest in one block (4375-4516) that no test row opens
    {
        CColModel &colModel = GetColModel();
        CCollisionData *pColData = colModel.GetCollisionData();
        int32 nNoOfCollisions = 0;  // const 0 from the start in the DWARF
        int32 nNoOfWheelCollisions = 0;

        float aOldWheelRatios[4] = {m_aWheelRatios[0], m_aWheelRatios[1], m_aWheelRatios[2], m_aWheelRatios[3]};

        if (m_nPhysicalFlags.bSkipLineCol || m_nPhysicalFlags.bHalfSpeedCollision || pEntity->GetIsTypePed())
            pColData->m_nNoOfLines = 0;

        nNoOfCollisions =
            CCollision::ProcessColModels(GetMatrix(), colModel, pEntity->GetMatrix(), pEntity->GetColModel(),
                                         aColPoints, m_aWheelColPoints, m_aWheelRatios, false);

        if (pDriver && m_nTestPedCollision)
        {
            CColModel &pedCol = pDriver->GetColModel();
            static CColPoint aPedColPoints[MAX_COLLISION_POINTS];
            int32 nNoPedCollisions = 0;

            if (pedCol.GetCollisionData()->m_nNoOfLines == 0)
            {
                CMatrix pedMatrix(GetMatrix());
                CVector vecSeatPos =
                    ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetFrontSeatPosn();
                vecSeatPos = Multiply3x3(GetMatrix(), vecSeatPos);
                pedMatrix.GetTranslate() += vecSeatPos;

                nNoPedCollisions =
                    CCollision::ProcessColModels(pedMatrix, pDriver->GetColModel(), pEntity->GetMatrix(),
                                                 pEntity->GetColModel(), aPedColPoints, NULL, NULL, false);

                if (nNoPedCollisions > 0)
                {
                    if (m_nTestPedCollision == 1)
                        m_nTestPedCollision = 0;
                    else
                    {
                        for (int32 i = 0; i < nNoPedCollisions && nNoOfCollisions < MAX_COLLISION_POINTS - 1; i++)
                        {
                            if (aPedColPoints[i].GetPieceTypeA() > 0)
                            {
                                aColPoints[nNoOfCollisions] = aPedColPoints[i];
                                nNoOfCollisions++;
                            }
                        }
                    }
                }
            }
        }

        if (pColData->m_nNoOfLines == 0)
            pColData->m_nNoOfLines = NUM_BIKE_WHEEL_LINES;
        else
        {
            for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
            {
                if (m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT && m_aWheelRatios[i] < aOldWheelRatios[i])
                {
                    nNoOfWheelCollisions++;

                    m_storedCollisionLighting[i] = m_aWheelColPoints[i].GetLightingB();

                    // Vehicle first: the `||` is at column 38 (the inlined GetIsTypeVehicle is line 4526's)
                    if (pEntity->GetIsTypeVehicle() || pEntity->GetIsTypeObject())
                    {
                        m_aGroundPhysicalPtrs[i] = (CPhysical *)pEntity;
                        REGREF(pEntity, (CEntity **)&m_aGroundPhysicalPtrs[i]);
                        m_aGroundOffsets[i] = m_aWheelColPoints[i].GetPosition() - pEntity->GetPosition();

                        if (pEntity->GetIsTypeVehicle())
                            m_storedCollisionLighting[i] = ((CVehicle *)pEntity)->m_storedCollisionLighting[i];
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
        }

        if (nNoOfCollisions > 0 || nNoOfWheelCollisions > 0)
        {
            AddCollisionRecord(pEntity);
            if (!pEntity->GetIsTypeBuilding())
                ((CPhysical *)pEntity)->AddCollisionRecord(this);

            if (nNoOfCollisions > 0 &&
                (pEntity->GetIsTypeBuilding() ||
                 (pEntity->GetIsTypeObject() && ((CPhysical *)pEntity)->m_nPhysicalFlags.bInfiniteMass)))
                SetHasHitWall(true);
        }

        return nNoOfCollisions;
    }
}

// PC's: Android's stoppie and drowning knock-offs aren't here, and the mouse can steer and lean the bike. The mouse is
// read through CPad::GetAmountMouseMoved(), as CAutomobile::ProcessControlInputs does (#1207): reading
// NewMouseControllerState.m_AmountMoved directly loads the products' operands the other way round
void CBike::ProcessControlInputs(uint8 CtrlNum)
{
    // RV: libGTASA declares two CEventKnockOffBike event locals at the top of this function (DWARF lines 4608 and 4620,
    // mobile's stoppie and drowning knock-offs); declared, each calls PC's out-of-line CEventKnockOffBike constructor
    // (4afcf0), and PC's function makes no such call, so PC's source didn't have them
    float Forwardness;
    float fSpeed = DotProduct(m_vecMoveSpeed, GetMatrix().GetForward());

    if (CPad::GetPad(CtrlNum)->GetExitVehicle())
        SetIsHandbrakeOn(true);
    else
        SetIsHandbrakeOn(CPad::GetPad(CtrlNum)->GetHandBrake());

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseSteering)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y != 0.0f ||
            (CMaths::Abs(fSteer) > 0.0f && CVehicle::m_nLastControlInput == 2 &&
             CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0 && CPad::GetPad(CtrlNum)->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                fSteer += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * BIKE_MOUSE_STEER_MULT;
                RideAnimData.m_fLeanFwd += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * BIKE_MOUSE_STEER_MULT;
            }

            if (CMaths::Abs(fSteer) < BIKE_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                fSteer *= CMaths::Pow(BIKE_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(RideAnimData.m_fLeanFwd) < BIKE_MOUSE_STEER_RETURN_LIMIT || CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
                RideAnimData.m_fLeanFwd *= CMaths::Pow(BIKE_MOUSE_STEER_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (CPad::GetPad(CtrlNum)->GetSteeringLeftRight() != 0 ||
                 CPad::GetPad(CtrlNum)->GetSteeringUpDown() != 0 || CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            fSteer +=
                (CTimer::GetTimeStep() * (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer)) *
                BIKE_STEER_SMOOTH_RATE;
            RideAnimData.m_fLeanFwd +=
                CTimer::GetTimeStep() *
                (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() / PAD_STICK_RANGE - RideAnimData.m_fLeanFwd) * 0.2f;
        }
    }
    else
    {
        fSteer +=
            (CTimer::GetTimeStep() * (-CPad::GetPad(CtrlNum)->GetSteeringLeftRight() / PAD_STICK_RANGE - fSteer)) *
            BIKE_STEER_SMOOTH_RATE;
        RideAnimData.m_fLeanFwd +=
            CTimer::GetTimeStep() *
            (-CPad::GetPad(CtrlNum)->GetSteeringUpDown() / PAD_STICK_RANGE - RideAnimData.m_fLeanFwd) * 0.2f;
    }

    fSteer = CMaths::Min(CMaths::Max(fSteer, -1.0f), 1.0f);
    RideAnimData.m_fLeanFwd = CMaths::Min(CMaths::Max(RideAnimData.m_fLeanFwd, -1.0f), 1.0f);

    Forwardness = (CPad::GetPad(CtrlNum)->GetAccelerate() - CPad::GetPad(CtrlNum)->GetBrake()) / 255.0f;

    if (ABS(fSpeed) < 0.01f)
    {
        if (CPad::GetPad(CtrlNum)->GetAccelerate() > 150.0f && CPad::GetPad(CtrlNum)->GetBrake() > 150.0f &&
            GetVehicleType() != VEHICLE_TYPE_BMX)
        {
            SetGasPedal(CPad::GetPad(CtrlNum)->GetAccelerate() / 255.0f);
            SetBrakePedal(CPad::GetPad(CtrlNum)->GetBrake() / 255.0f);
            nBrakesOn = 1;
        }
        else
        {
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
                SetGasPedal(0.0f);
                SetBrakePedal(Forwardness);
            }
            else
            {
                SetGasPedal(Forwardness);
                SetBrakePedal(0.0f);
            }
        }
    }

    fBikeSteerSquared = fSteer >= 0.0f ? fSteer * fSteer : -(fSteer * fSteer);

    if (AutoPilot.RecordingNumber < 0 || CVehicleRecording::bUseCarAI[AutoPilot.RecordingNumber])
        SetSteerAngle(fBikeSteerSquared * DEGTORAD(pHandling->fSteeringLock));

    if (m_nVehicleFlags.bComedyControls)
    {
        // full gas for 12 of every 16 periods of 1024 ms, the brakes released for 12 of them 6 periods out of step,
        // and the steering drifting one way for 2048 ms and back the next
        if (CTimer::GetTimeInMilliseconds() / 1024 % 16 < 12)
            SetGasPedal(1.0f);
        if ((CTimer::GetTimeInMilliseconds() / 1024 + 6) % 16 < 12)
            SetBrakePedal(0.0f);
        SetIsHandbrakeOn(false);

        if (CTimer::GetTimeInMilliseconds() & 2048)
            m_fSteerAngle += 0.08f;
        else
            m_fSteerAngle -= 0.03f;
    }

    if (CPad::GetPad(0)->DisablePlayerControls && CGameLogic::SkipState != CGameLogic::SK_FADEOUT)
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

Bool8 CBike::GetAllWheelsOffGround()
{
    return m_nDriveWheelsOnGround == 0;
}

void CBike::DebugCode()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);  // unused: libGTASA's DWARF declares it here, with no location
}

void CBike::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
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

    m_nVehicleFlags.bLightsOn = false;
    OverrideLights = 0;
    m_nVehicleFlags.bEngineOn = false;

    ChangeLawEnforcerState(false);

    CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_CAR, GetPosition(), 0, true, -1.0f, bInACutscene);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);
}

void CBike::RemoveRefsToVehicle(CEntity *pEntity)
{
    for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        if (m_aGroundPhysicalPtrs[i] == pEntity)
            m_aGroundPhysicalPtrs[i] = NULL;
    }
}

bool CBike::SetUpWheelColModel(CColModel *pColModel)
{
    CVector posn;
    RwFrame *pFrame;
    RwFrame *pParentFrame = m_aBikeNodes[BIKE_CHASSIS];
    RwMatrix tempNodeMatrx;
    CCollisionData *pColData = pColModel->GetCollisionData();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    CColModel &colModel = GetColModel();

    pColModel->GetBoundSphere() = colModel.GetBoundSphere();
    pColModel->GetBoundBox() = colModel.GetBoundBox();

    pFrame = m_aBikeNodes[BIKE_WHEEL_F];

    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pFrame = RwFrameGetParent(pFrame);
    while (pFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);
        pFrame = RwFrameGetParent(pFrame);
        if (pFrame == pParentFrame)
            pFrame = NULL;
    }
    // 0.5f first through GetWheelScale: libGTASA's multiply is at the `*` four columns into the argument (4901:38,
    // 4915:38), with no row of the member's own for the scale's load
    pColData->m_pSphereArray[0].Set(0.5f*pModelInfo->GetWheelScale(true), tempNodeMatrx.pos, SURFACE_TYPE_RUBBER,
                                    COLPOINT_PIECETYPE_FRONTLEFTWHEEL, COL_LIGHTING_FULL);

    pFrame = m_aBikeNodes[BIKE_WHEEL_R];

    tempNodeMatrx = *RwFrameGetMatrix(pFrame);
    pFrame = RwFrameGetParent(pFrame);
    while (pFrame)
    {
        RwMatrixTransform(&tempNodeMatrx, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);
        pFrame = RwFrameGetParent(pFrame);
        if (pFrame == pParentFrame)
            pFrame = NULL;
    }
    pColData->m_pSphereArray[1].Set(0.5f*pModelInfo->GetWheelScale(false), tempNodeMatrx.pos, SURFACE_TYPE_RUBBER,
                                    COLPOINT_PIECETYPE_REARLEFTWHEEL, COL_LIGHTING_FULL);
    pColData->m_nNoOfSpheres = 2;
    return true;
}

bool CBike::BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
{
    if (m_nVehicleFlags.bTyresDontBurst || m_nPhysicalFlags.bRenderScorched)
        return false;

    switch (nWheelPieceType)
    {
    case COLPOINT_PIECETYPE_FRONTLEFTWHEEL:
        nWheelPieceType = 0;
        break;
    case COLPOINT_PIECETYPE_REARLEFTWHEEL:
        nWheelPieceType = 1;
        break;
    }

    bool bBurstTyre = false;
    if (m_nWheelStatus[nWheelPieceType] == DT_WHEEL_INTACT)
    {
        m_nWheelStatus[nWheelPieceType] = DT_WHEEL_BURST;

        m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_TYRE_BURST, 0.0f);

        if (GetStatus() == STATUS_SIMPLE)
            CCarCtrl::SwitchVehicleToRealPhysics(this);

        if (bApplyForce)
        {
            ApplyMoveForce(CGeneral::GetRandomNumberInRange(-fBikeBurstForceMult, fBikeBurstForceMult) * m_fMass *
                           GetMatrix().GetRight());
            ApplyTurnForce(CGeneral::GetRandomNumberInRange(-fBikeBurstForceMult, fBikeBurstForceMult) * m_fTurnMass *
                               GetMatrix().GetRight(),
                           GetMatrix().GetForward());
        }
        bBurstTyre = true;
    }

    // original bug: the switch above made the wheel's piece type a wheel index (0 or 1), so the piece-type tests
    // below never pass for those wheels, and the rear wheel's names the front right one
    float fSpeed;
    if (pDriver &&
        ((nWheelPieceType == COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
          (m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT)) ||
         (nWheelPieceType == COLPOINT_PIECETYPE_FRONTRIGHTWHEEL &&
          (m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT || m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT))) &&
        (fSpeed = m_vecMoveSpeed.Magnitude()) > fBikeBurstFallSpeed)
    {
        if (GetStatus() != STATUS_PLAYER || fSpeed > fBikeBurstFallSpeedPlayer)
        {
            if (nWheelPieceType == COLPOINT_PIECETYPE_FRONTLEFTWHEEL)
            {
                CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, 0.0f, 0.0f, WEAPONTYPE_RAMMEDBYCAR, 0,
                                         0, NULL, true, false);
                pDriver->GetPedIntelligence()->AddEvent(event, false);
                if (pPassengers[0])
                {
                    CEventKnockOffBike event(this, m_vecMoveSpeed, m_vecDamageNormal, 0.0f, 0.0f,
                                             WEAPONTYPE_RAMMEDBYCAR, 0, 0, NULL, false, false);
                    pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
                }
            }
            else
            {
                ApplyTurnForce(2.0f * fBikeBurstForceMult * m_fTurnMass * GetMatrix().GetRight(),
                               GetMatrix().GetForward());
            }
        }
    }

    return bBurstTyre;
}

// PC tests the wheel status with ifs (the original compares with 2 then 1, where a switch decrements), casts the
// burst wheel's random range to 16 bits, and compares the rail-track ratios with a literal 1.0f
void CBike::DoBurstAndSoftGroundRatios()
{
    int nWheelLine1 = 0, nWheelLine2 = 1;
    bool aWheelOk[NUM_BIKE_WHEEL_LINES] = {true, true, true, true};

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    float fForwardSpeed = CMaths::Abs(DotProduct(m_vecMoveSpeed, GetMatrix().GetForward()));

    for (int32 i = 0; i < NUM_BIKE_WHEELS; i++)
    {
        if (i == 1)
        {
            nWheelLine1 = 2;
            nWheelLine2 = 3;
        }

        if (m_nWheelStatus[i] == DT_WHEEL_MISSING)
        {
            m_aWheelRatios[nWheelLine1] = BILLS_EXTENSION_LIMIT;
            m_aWheelRatios[nWheelLine2] = BILLS_EXTENSION_LIMIT;
            aWheelOk[nWheelLine1] = false;
            aWheelOk[nWheelLine2] = false;
        }
        else if (m_nWheelStatus[i] == DT_WHEEL_BURST)
        {
            if (CGeneral::GetRandomNumberInRange(0, (uint16)(fForwardSpeed * 40.0f) + 98) < 100)
            {
                float fWheelRatioAdd = BIKE_RATIO_BURST_MULT *
                                       (m_fLineLength[nWheelLine1] - m_fSuspensionLength[nWheelLine1]) /
                                       m_fLineLength[nWheelLine1];

                m_aWheelRatios[nWheelLine1] = CMaths::Min(m_aWheelRatios[nWheelLine1] + fWheelRatioAdd, BILLS_EXTENSION_LIMIT);
                m_aWheelRatios[nWheelLine2] = CMaths::Min(m_aWheelRatios[nWheelLine2] + fWheelRatioAdd, BILLS_EXTENSION_LIMIT);
            }
            aWheelOk[nWheelLine1] = false;
            aWheelOk[nWheelLine2] = false;
        }
        else
        {
            if ((m_aWheelRatios[nWheelLine1] < 1.0f &&
                 m_aWheelColPoints[nWheelLine1].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
                (m_aWheelRatios[nWheelLine2] < 1.0f &&
                 m_aWheelColPoints[nWheelLine2].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK))
            {
                float fBumpAngle = BIKE_RATIO_RAILTRACK_BUMP_DIST / (pModelInfo->GetWheelScale(i == 0) * 0.5f);

                if (fForwardSpeed > BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED)
                    fBumpAngle *= (fForwardSpeed / BIKE_RATIO_RAILTRACK_BUMP_DIST_SPEED);

                float fWheelAngleFrac = m_aWheelPitchAngles[i] / fBumpAngle;
                fWheelAngleFrac -= CMaths::Floor(fWheelAngleFrac);

                float fNewWheelAngleFrac =
                    (m_aWheelPitchAngles[i] + m_aWheelAngularVelocity[i] * CTimer::GetTimeStep()) / fBumpAngle;
                fNewWheelAngleFrac -= CMaths::Floor(fNewWheelAngleFrac);

                if ((m_aWheelAngularVelocity[i] > 0.0f && fNewWheelAngleFrac < fWheelAngleFrac) ||
                    (m_aWheelAngularVelocity[i] < 0.0f && fNewWheelAngleFrac > fWheelAngleFrac))
                {
                    float fWheelRatioAdd = BIKE_RATIO_RAILTRACK_BUMP_MULT *
                                           (m_fLineLength[nWheelLine1] - m_fSuspensionLength[nWheelLine1]) /
                                           m_fLineLength[nWheelLine1];

                    m_aWheelRatios[nWheelLine1] = CMaths::Max(m_aWheelRatios[nWheelLine1] - fWheelRatioAdd, 0.2f);
                    m_aWheelRatios[nWheelLine2] = CMaths::Max(m_aWheelRatios[nWheelLine2] - fWheelRatioAdd, 0.2f);
                }
                aWheelOk[nWheelLine1] = false;
                aWheelOk[nWheelLine2] = false;
            }
        }
    }

    for (int32 i = 0; i < NUM_BIKE_WHEEL_LINES; i++)
    {
        if (aWheelOk[i] && m_aWheelRatios[i] < BILLS_EXTENSION_LIMIT &&
            g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[i].GetSurfaceTypeB()) == ADHESION_GROUP_SAND &&
            GetModelIndex() != MODEL_RHINO)
        {
            float fSinkRatio = BIKE_RATIO_SINK_IN_SAND;
            if (hFlagsLocal & HF_OFFROAD_ABILITIES_X2)
                fSinkRatio = BIKE_RATIO_SINK_IN_SAND_OA2;
            else if (hFlagsLocal & HF_OFFROAD_ABILITIES)
                fSinkRatio = BIKE_RATIO_SINK_IN_SAND_OA1;

            m_aWheelRatios[i] +=
                fSinkRatio *
                MAX(0.4f, 1.0f - 0.7f * fForwardSpeed / BIKE_RATIO_SAND_BOGDOWN_LIMIT - 0.7f * CWeather::WetRoads) *
                (m_fLineLength[i] - m_fSuspensionLength[i]) / m_fLineLength[i];
            if (m_aWheelRatios[i] > BILLS_EXTENSION_LIMIT)
                m_aWheelRatios[i] = BILLS_EXTENSION_LIMIT;
        }
    }
}

void CBike::DoSoftGroundResistance(uint32 &nProcContFlags)
{
    if ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[0].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[1].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[2].GetSurfaceTypeB()) == ADHESION_GROUP_SAND) ||
        (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
         g_surfaceInfos.GetAdhesionGroup(m_aWheelColPoints[3].GetSurfaceTypeB()) == ADHESION_GROUP_SAND))
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();
        if (GetGasPedal() > 0.3f)
        {
            if (vecThisSpeed.MagnitudeSqr() < BIKE_RATIO_SAND_BOGDOWN_LIMIT * BIKE_RATIO_SAND_BOGDOWN_LIMIT)
                nProcContFlags += BIKE_PROCCONT_BOGGED_DOWN;

            vecThisSpeed -= DotProduct(vecThisSpeed, GetMatrix().GetForward()) * GetMatrix().GetForward();
        }

        ApplyMoveForce(-BIKE_SAND_MOVERES_MULT * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
    else if ((m_aWheelRatios[0] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[0].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[1] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[1].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[2] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[2].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK) ||
             (m_aWheelRatios[3] < BILLS_EXTENSION_LIMIT &&
              m_aWheelColPoints[3].GetSurfaceTypeB() == SURFACE_TYPE_RAILTRACK))
    {
        CVector vecThisSpeed = m_vecMoveSpeed - DotProduct(m_vecMoveSpeed, GetMatrix().GetUp()) * GetMatrix().GetUp();

        ApplyMoveForce(-CVehicle::ms_fRailTrackResistance * m_fMass * CTimer::GetTimeStep() * vecThisSpeed);
    }
}

void CBike::Fix()
{
    m_nVehicleFlags.bIsDamaged = false;
    m_nBikeFlags.bEngineOnFire = false;

    m_nWheelStatus[0] = DT_WHEEL_INTACT;
    m_nWheelStatus[1] = DT_WHEEL_INTACT;
}

void CBike::SetupDamageAfterLoad()
{
}

void CBike::PlayCarHorn()
{
    UInt32 r;

    if (IsAlarmActivated())
        return;
    if (m_cHorn != 0)
        return;
    if (m_NoHornCount > 0)
    {
        // the wait between honks counts PC's 25 fps frames, 40 ms of the game clock (#4956,
        // CAutomobile::ReduceHornCounter); only the count waits for a new 40 ms (fpsAud4, CAutomobile::PlayCarHorn)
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
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
        m_cHorn = AI_HORN_HONK_LENGTH;
    }
    else
    {
        if (pDriver)
            pDriver->Say(CONTEXT_GLOBAL_BLOCKED, 0, 1.0f, false, false, false);
    }
}

void CBike::PlayHornIfNecessary()
{
    if (AutoPilot.SlowingDownForPed || AutoPilot.SlowingDownForCar)
        PlayCarHorn();
}

void CBike::PlaceOnRoadProperly()
{
    CVector FrontPoint, RearPoint;
    CVector VecAlongLength, ResultCoors;
    float Elevation, SinElevation, CosElevation;
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector Up, HighPoint;
    float CarLengthFront = GetColModel().GetBoundBoxMax().y;
    float CarLengthRear = -GetColModel().GetBoundBoxMin().y;

    VecAlongLength = GetMatrix().GetForward();

    RearPoint.x = GetPosition().x - VecAlongLength.x * CarLengthRear;
    RearPoint.y = GetPosition().y - VecAlongLength.y * CarLengthRear;

    FrontPoint.x = GetPosition().x + VecAlongLength.x * CarLengthFront;
    FrontPoint.y = GetPosition().y + VecAlongLength.y * CarLengthFront;

    FrontPoint.z = GetPosition().z - 5.0f;
    HighPoint = FrontPoint;
    HighPoint.z = GetPosition().z + 5.0f;

    if (CWorld::ProcessVerticalLine(HighPoint, FrontPoint.z, TestColPoint, TestEntity, true, false, false, false, false,
                                    false, NULL))
    {
        FrontPoint.z = TestColPoint.GetPosition().z;
        StoredCollPolys[0].lighting = TestColPoint.GetLightingB();
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    else
    {
        FrontPoint.z = GetPosition().z;
    }

    RearPoint.z = GetPosition().z - 5.0f;
    HighPoint = RearPoint;
    HighPoint.z = GetPosition().z + 5.0f;

    if (CWorld::ProcessVerticalLine(HighPoint, RearPoint.z, TestColPoint, TestEntity, true, false, false, false, false,
                                    false, NULL))
    {
        RearPoint.z = TestColPoint.GetPosition().z;
        StoredCollPolys[1].lighting = TestColPoint.GetLightingB();
        pEntityWeAreOnForVisibilityCheck = TestEntity;

        m_nFlags.bTunnel = TestEntity->m_nFlags.bTunnel;
        m_nFlags.bTunnelTransition = TestEntity->m_nFlags.bTunnelTransition;
    }
    else
    {
        RearPoint.z = GetPosition().z;
    }

    Elevation = CMaths::ATan((FrontPoint.z - RearPoint.z) / (CarLengthFront + CarLengthRear));
    CosElevation = CMaths::Cos(Elevation);
    SinElevation = CMaths::Sin(Elevation);

    GetMatrix().xx = (FrontPoint.y - RearPoint.y) / (CarLengthFront + CarLengthRear);
    GetMatrix().yx = -(FrontPoint.x - RearPoint.x) / (CarLengthFront + CarLengthRear);
    GetMatrix().zx = 0.0f;
    GetMatrix().xy = -CosElevation * GetMatrix().yx;
    GetMatrix().yy = CosElevation * GetMatrix().xx;
    GetMatrix().zy = SinElevation;

    Up = CrossProduct(GetMatrix().GetRight(), GetMatrix().GetForward());
    GetMatrix().xz = Up.x;
    GetMatrix().yz = Up.y;
    GetMatrix().zz = Up.z;

    ResultCoors = (FrontPoint + RearPoint) * 0.5f;

    ResultCoors.z += GetHeightAboveRoad();

    SetPosition(ResultCoors);
}


void CBike::CalculateLeanMatrix()
{
    if (m_bLeanMatrix)
        return;

    CMatrix matTemp;
    matTemp.SetRotateX(CMaths::Abs(RideAnimData.m_fLeanAngle) * BIKE_LEAN_TO_PITCH_SCALE);
    matTemp.RotateY(RideAnimData.m_fLeanAngle);
    m_LeanMatrix = GetMatrix();
    m_LeanMatrix *= matTemp;

    CVector vecDrop =
        GetMatrix().GetUp() * GetColModel().GetBoundBoxMin().z * (1.0f - CMaths::Cos(RideAnimData.m_fLeanAngle));
    m_LeanMatrix.tx += vecDrop.x;
    m_LeanMatrix.ty += vecDrop.y;
    m_LeanMatrix.tz += vecDrop.z;

    m_bLeanMatrix = true;
}

bool CBike::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}

void CBike::GetCorrectedWorldDoorPosition(CVector &vecPosToRunTo, CVector vecAnimOffset, CVector vecSeatPos)
{
    CVector vecRight = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
    CVector vecUp = CrossProduct(vecRight, GetMatrix().GetForward());

    float fUpRight = DotProduct(GetMatrix().GetUp(), vecRight);
    CColModel &colModel = GetColModel();
    float fRightAdjust = 0.0f;
    if (colModel.GetBoundBoxMax().z > colModel.GetBoundBoxMax().x)
        fRightAdjust = colModel.GetBoundBoxMax().z - colModel.GetBoundBoxMax().x;

    vecPosToRunTo = CVector(0.0f, 0.0f, 0.0f);

    vecPosToRunTo += GetMatrix().GetForward() * (vecSeatPos.y - vecAnimOffset.y);

    vecPosToRunTo += vecRight * (vecSeatPos.x - vecAnimOffset.x + fUpRight * fRightAdjust);

    vecPosToRunTo += vecUp * (vecSeatPos.z - vecAnimOffset.z);

    vecPosToRunTo += GetPosition();
}

void CBike::ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim)
{
    if (!m_nFlags.bOffscreen || GetStatus() == STATUS_PLAYER)
        ProcessRiderAnims(pPed, this, &RideAnimData, pBikeHandling, 0);
}


// Android's, with PC's forms (no NULLs for the lean animations of a ped that isn't the player, the stop anim's blend
// first, a double 0.0 for the fourth wheel count, MAX(0.0f, ...), the left lean squared first), and fBlendMult applied
// to the two lean blends once, with the forward one set first
void CBike::ProcessRiderAnims(CPed *pPed, CVehicle *pVehicle, CRideAnimData *pRideData,
                              tBikeHandlingData *pBikeHandData, int16 nFlags)
{
    bool bIsPlayer = pPed->IsPlayer();

    CBike *pBike = NULL;
    CAutomobile *pCar = NULL;
    int16 nNumWheelsOnGround = 0;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        pBike = (CBike *)pVehicle;
        nNumWheelsOnGround = pBike->nNoOfContactWheels;
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        pCar = (CAutomobile *)pVehicle;
        nNumWheelsOnGround = pCar->nNoOfContactWheels;
    }

    float fBlendMult = 1.0f, fForwardSpeed = 0.0f;
    float fReqLeanFwd = 0.0f, fReqLeanLeft = 0.0f;

    CAnimBlendAssociation *pAnimLeft;
    CAnimBlendAssociation *pAnimRight;
    CAnimBlendAssociation *pAnimStop;
    CAnimBlendAssociation *pAnimFwd;
    CAnimBlendAssociation *pAnimBack;
    CAnimBlendAssociation *pAnimWalkBack;
    CAnimBlendAssociation *pAnimDriveBy;

    pAnimLeft = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEFT);
    pAnimRight = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_RIGHT);
    pAnimStop = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_READY);
    if (bIsPlayer)
    {
        pAnimFwd = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEANF);
        pAnimBack = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_LEANB);
    }
    pAnimWalkBack = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_WALKBACK);
    pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_LHS);
    if (!pAnimDriveBy)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_RHS);
    if (!pAnimDriveBy)
        pAnimDriveBy = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_BIKE_DRIVEBY_FORWARD);

    fForwardSpeed = DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward());

    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BMX && (pAnimWalkBack || pAnimDriveBy))
        ((CBmx *)pVehicle)->m_nFixRightHand = 0;

    float fMaxSpinSpeed = PED_BIKE_SPINFALL_SPEED * (1.0f + pPed->GetBikeRidingSkill());

    if (pVehicle->m_vecTurnSpeed.MagnitudeSqr() > fMaxSpinSpeed * fMaxSpinSpeed)
    {
        CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                 WEAPONTYPE_FALL, 2, 0, NULL, true, false);
        pPed->GetPedIntelligence()->AddEvent(event, false);
        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pPed)
        {
            CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                     WEAPONTYPE_FALL, 2, 0, NULL, false, false);
            pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    if (!pAnimDriveBy && CMaths::Abs(fForwardSpeed) < PED_BIKE_FOOTDOWN_SPEED)
    {
        if (pAnimStop == NULL || (pAnimStop->GetBlendAmount() < 1.0f && pAnimStop->GetBlendDelta() <= 0.0f))
            pAnimStop = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup,
                                                     ANIM_BIKE_READY, 2.0f);
    }
    else if (fForwardSpeed < 0.0f)
    {
        float fMaxReverseSpeedMult = (pPed->GetBikeRidingSkill() + 1.0f) * 3.5f;
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
            fMaxReverseSpeedMult *= 2.0f;

        fMaxReverseSpeedMult *= pVehicle->pHandling->Transmission.m_fMaxReverseVelocity;
        if (fMaxReverseSpeedMult > fForwardSpeed &&
            (nNumWheelsOnGround > 0 || (pVehicle->GetMatrix().GetUp().z < -0.5f &&
                                    CTimer::GetTimeInMilliseconds() - pVehicle->m_LastCollisionTime < 100)))
        {
            CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                     WEAPONTYPE_FALL, 2, 0, NULL, true, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pPed)
            {
                CEventKnockOffBike event(pVehicle, pVehicle->m_vecMoveSpeed, CVector(0.0f, 0.0f, 1.0f), 0.0f, 0.0f,
                                         WEAPONTYPE_FALL, 2, 0, NULL, false, false);
                pVehicle->pPassengers[0]->GetPedIntelligence()->AddEvent(event, false);
            }
        }
        else if (pVehicle->GetGasPedal() < 0.0f &&
                 fForwardSpeed > 1.5 * pVehicle->pHandling->Transmission.m_fMaxReverseVelocity)
        {
            if (pAnimWalkBack == NULL ||
                (pAnimWalkBack->GetBlendAmount() < 1.0f && pAnimWalkBack->GetBlendDelta() <= 0.0f))
                pAnimWalkBack = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup,
                                                             ANIM_BIKE_WALKBACK, 4.0f);
        }
        else
        {
            if (bIsPlayer && fForwardSpeed < 1.5 * pVehicle->pHandling->Transmission.m_fMaxReverseVelocity)
                fReqLeanFwd = -1.0f;

            if (pAnimStop && pAnimStop->GetBlendDelta() >= 0.0f)
                pAnimStop->SetBlendDelta(-4.0f);
            if (pAnimWalkBack && pAnimWalkBack->GetBlendDelta() >= 0.0f)
                pAnimWalkBack->SetBlendDelta(-4.0f);
        }
    }
    else
    {
        if (pAnimStop && pAnimStop->GetBlendDelta() >= 0.0f)
            pAnimStop->SetBlendDelta(-4.0f);
        if (pAnimWalkBack && pAnimWalkBack->GetBlendDelta() >= 0.0f)
            pAnimWalkBack->SetBlendDelta(-4.0f);
    }

    if (pAnimStop)
        fBlendMult = 1.0f - MIN(1.0f, pAnimStop->GetBlendAmount() +
                                          CTimer::GetTimeStepInSecondsNonClipped() * pAnimStop->GetBlendDelta());

    if (pAnimDriveBy)
        fBlendMult -= MIN(fBlendMult, pAnimDriveBy->GetBlendAmount() +
                                          CTimer::GetTimeStepInSecondsNonClipped() * pAnimDriveBy->GetBlendDelta());

    if (pAnimWalkBack)
        fBlendMult -= MIN(fBlendMult, pAnimWalkBack->GetBlendAmount() +
                                          CTimer::GetTimeStepInSecondsNonClipped() * pAnimWalkBack->GetBlendDelta());

    fReqLeanLeft = pRideData->m_fLeanAngle / pBikeHandData->fFullAnimAngle;

    if (fReqLeanFwd == -1.0f)
        fReqLeanLeft = 0.0f;

    if (fReqLeanLeft > 1.0f)
        fReqLeanLeft = 1.0f;
    else if (fReqLeanLeft < -1.0f)
        fReqLeanLeft = -1.0f;

    // Fix from SilentPatch (MIT, by Silent, contributed by Wesser): no steering lean while the rider walks the bike
    // back, does a drive-by or nearly stands (under the foot-down speed): those animations blend the steering ones
    // out (fBlendMult), so the rider doesn't steer, but PC still eased m_fAnimLeanLeft towards the full lean, and the
    // Quadbike's handlebars (CQuadBike::PreRender) turn by it, left turned while the rider's hands weren't
    if (pAnimWalkBack || pAnimDriveBy || CMaths::Abs(fForwardSpeed) < PED_BIKE_FOOTDOWN_SPEED)
        fReqLeanLeft = 0.0f;

    float fLeanLeftRate_Timed = CMaths::Pow(PED_BIKE_LEANLEFT_RATE, CTimer::GetTimeStep());

    pRideData->m_fAnimLeanLeft =
        fReqLeanLeft * (1.0f - fLeanLeftRate_Timed) + pRideData->m_fAnimLeanLeft * fLeanLeftRate_Timed;

    if (!bIsPlayer || pVehicle->pPassengers[0] != NULL)
    {
        fReqLeanFwd = 0.0f;

        if (pBike)
            pBike->m_nBikeFlags.bWheelieForCamera = false;
    }
    else if (fReqLeanFwd > -1.0f)
    {
        fReqLeanFwd = pRideData->m_fLeanFwd;

        float fWheelieAngle = 1.0f;

        if (pBike)
        {
            pBike->m_nBikeFlags.bWheelieForCamera = false;

            if (pBike->m_aWheelCounts[0] <= 0.0f && pBike->m_aWheelCounts[1] <= 0.0f &&
                pBike->GetMatrix().GetForward().z > 0.0f &&
                (pBike->m_aWheelCounts[2] > 0.0f || pBike->m_aWheelCounts[3] > 0.0))
            {
                fWheelieAngle = pBikeHandData->fWheelieBalancePoint - pBike->GetMatrix().GetForward().z;
                if (fWheelieAngle < 0.5f * pBikeHandData->fWheelieBalancePoint)
                    pBike->m_nBikeFlags.bWheelieForCamera = true;
            }
            else if (pBike->m_aWheelCounts[2] <= 0.0f && pBike->m_aWheelCounts[3] <= 0.0f &&
                     pBike->GetMatrix().GetForward().z < 0.0f &&
                     (pBike->m_aWheelCounts[0] > 0.0f || pBike->m_aWheelCounts[1] > 0.0f))
            {
                float fStoppieAngle = pBikeHandData->fStoppieBalancePoint - pBike->GetMatrix().GetForward().z;
                if (fStoppieAngle > 0.6f * pBikeHandData->fStoppieBalancePoint)
                    pBike->m_nBikeFlags.bWheelieForCamera = true;
            }
        }
        else if (pCar)
        {
            if (pCar->m_aWheelCounts[0] <= 0.0f && pCar->m_aWheelCounts[1] <= 0.0f &&
                pCar->GetMatrix().GetForward().z > 0.0f &&
                (pCar->m_aWheelCounts[2] > 0.0f || pCar->m_aWheelCounts[3] > 0.0f))
            {
                fWheelieAngle = pBikeHandData->fWheelieBalancePoint - pCar->GetMatrix().GetForward().z;
            }
        }

        if (fWheelieAngle < 0.15f)
            fReqLeanFwd = MAX(fReqLeanFwd, PED_BIKE_WHEELIELEANFWD);
        else if (pVehicle->m_fBrakePedal > 0.5f && fForwardSpeed > 0.01f)
            fReqLeanFwd = MAX(fReqLeanFwd, PED_BIKE_BRAKELEANFWD);
        else if (pVehicle->m_fGasPedal > 0.5f && fReqLeanFwd <= 0.0f &&
                 fForwardSpeed < 0.3f * pVehicle->pHandling->Transmission.m_fMaxFlatVelocity)
            fReqLeanFwd = MIN(fReqLeanFwd, PED_BIKE_GASLEANBACK);

        // leaning forwards fades out as the bike leans sideways, from the start to the blend limit
        if (CMaths::Abs(fReqLeanLeft) > PED_BIKE_FWDBLENDOUTSTART)
            fReqLeanFwd *= MAX(0.0f, 1.0f - (CMaths::Abs(fReqLeanLeft) - PED_BIKE_FWDBLENDOUTSTART) /
                                                (PED_BIKE_LEANBLENDLIMIT - PED_BIKE_FWDBLENDOUTSTART));
    }

    float fLeanFwdRate_Timed;
    if (bIsPlayer)
    {
        fLeanFwdRate_Timed = CMaths::Pow(PED_BIKE_LEANFWD_RATE, CTimer::GetTimeStep());
        pRideData->m_fAnimLeanFwd =
            fReqLeanFwd * (1.0f - fLeanFwdRate_Timed) + pRideData->m_fAnimLeanFwd * fLeanFwdRate_Timed;
    }
    else
        pRideData->m_fAnimLeanFwd = 0.0f;

    float fLeanFwdBlend, fLeanLeftBlend;
    if (CMaths::Abs(pRideData->m_fAnimLeanLeft) > PED_BIKE_LEANBLENDLIMIT || !bIsPlayer)
    {
        fLeanFwdBlend = 0.0f;
        fLeanLeftBlend = 1.0f;
    }
    else if (CMaths::Abs(pRideData->m_fAnimLeanFwd) > PED_BIKE_LEANBLENDLIMIT)
    {
        fLeanFwdBlend = 1.0f;
        fLeanLeftBlend = 0.0f;
    }
    else
    {
        fLeanLeftBlend = pRideData->m_fAnimLeanLeft;
        fLeanFwdBlend = pRideData->m_fAnimLeanFwd;
        float fTempTotal = CMaths::Sqrt(fLeanFwdBlend * fLeanFwdBlend + fLeanLeftBlend * fLeanLeftBlend);
        if (fTempTotal > PED_BIKE_MINBLENDSCALE)
        {
            fLeanFwdBlend = CMaths::Abs(fLeanFwdBlend / fTempTotal);
            fLeanLeftBlend = CMaths::Abs(fLeanLeftBlend / fTempTotal);
        }
        else
        {
            fLeanFwdBlend = CMaths::Abs(fLeanFwdBlend);
            fLeanLeftBlend = CMaths::Abs(fLeanLeftBlend);
        }
    }

    fLeanFwdBlend *= fBlendMult;
    fLeanLeftBlend *= fBlendMult;

    if (bIsPlayer)
    {
        if (!pAnimFwd)
            pAnimFwd =
                CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEANF);
        if (!pAnimBack)
            pAnimBack =
                CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEANB);

        if (pRideData->m_fAnimLeanFwd >= 0.0f)
        {
            pAnimFwd->SetBlendAmount(fLeanFwdBlend);
            pAnimFwd->SetCurrentTime(pAnimFwd->GetTotalTime() * pRideData->m_fAnimLeanFwd);
            pAnimFwd->ClearFlag(ABA_FLAG_ISPLAYING);
            pAnimBack->SetBlendAmount(0.0f);
        }
        else
        {
            pAnimBack->SetBlendAmount(fLeanFwdBlend);
            pAnimBack->SetCurrentTime(-(pAnimBack->GetTotalTime() * pRideData->m_fAnimLeanFwd));
            pAnimBack->ClearFlag(ABA_FLAG_ISPLAYING);
            pAnimFwd->SetBlendAmount(0.0f);
        }
    }

    if (!pAnimLeft)
        pAnimLeft = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_LEFT);
    if (!pAnimRight)
        pAnimRight = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, pRideData->m_animGroup, ANIM_BIKE_RIGHT);

    if (pRideData->m_fAnimLeanLeft >= 0.0f)
    {
        pAnimRight->SetBlendAmount(fLeanLeftBlend);
        pAnimRight->SetCurrentTime(pAnimRight->GetTotalTime() * pRideData->m_fAnimLeanLeft);
        pAnimRight->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnimLeft->SetBlendAmount(0.0f);
    }
    else
    {
        pAnimLeft->SetBlendAmount(fLeanLeftBlend);
        pAnimLeft->SetCurrentTime(-(pAnimLeft->GetTotalTime() * pRideData->m_fAnimLeanLeft));
        pAnimLeft->ClearFlag(ABA_FLAG_ISPLAYING);
        pAnimRight->SetBlendAmount(0.0f);
    }

    if (fForwardSpeed > 0.3f)
    {
        RpHAnimBlendInterpFrame *iFrame = pPed->m_aPedFrames[PED_HEAD]->pStdKeyFrame;
        RtQuatRotate(&iFrame->q, &CPedIK::XaxisIK,
                     CGeneral::GetRandomNumberInRange(-PED_BIKE_HEAD_WOBBLE * fForwardSpeed,
                                                      PED_BIKE_HEAD_WOBBLE * fForwardSpeed),
                     rwCOMBINEPOSTCONCAT);
        RtQuatRotate(&iFrame->q, &CPedIK::YaxisIK,
                     CGeneral::GetRandomNumberInRange(-PED_BIKE_HEAD_WOBBLE * fForwardSpeed,
                                                      PED_BIKE_HEAD_WOBBLE * fForwardSpeed),
                     rwCOMBINEPOSTCONCAT);
        pPed->m_nPedFlags.bUpdateMatricesRequired = true;
    }
}

// Android's without its TestMatrix calls. The label's name was CBike__bikeAnimFixIsHere: its one caller is
// CPedIntelligence::ProcessAfterPreRender, as Android's FixHandsToBars's is. The chassis test is libGTASA's: its rows
// have the matrix set-up nested in the test (5893, two tabs in) and the rest at function level (5921 on, one tab in,
// where the DWARF has its locals), so the test's other arm returns; Android's `if (... == NULL) return;` first is
// 2007 bytes off
void CBike::FixHandsToBars(CPed *pPed)
{
    if (!m_nFixRightHand && !m_nFixLeftHand)
        return;

    CMatrix matTempBmx;
    CMatrix matRotBmx;

    if (m_aBikeNodes[BIKE_CHASSIS])
    {
        matRotBmx.Attach(RwFrameGetMatrix(m_aBikeNodes[BIKE_CHASSIS]), false);
        matTempBmx = GetMatrix();
        matTempBmx *= matRotBmx;
    }
    else
    {
        return;
    }

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
    RwMatrix *pMatrix;
    int32 nBone;

    CVector vecBarPos =
        ((CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetPosnOnVehicle(VEHICLE_PEDARM_POSN);
    if (vecBarPos.x == 0.0f && vecBarPos.y == 0.0f && vecBarPos.z == 0.0f)
    {
        if (GetModelIndex() == MODEL_MTBIKE)
            vecBarPos = vecMtbHandleBarPos;
        else if (GetModelIndex() == MODEL_BIKE)
            vecBarPos = vecChopperHandleBarPos;
        else
            vecBarPos = vecBmxHandleBarPos;
    }
    else
    {
        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        CVector vecTweakHand = vecTweakHandleBarPos2;
        CMatrix matTempHand(pMatrix, false);
        vecTweakHand = Multiply3x3(matTempHand, vecTweakHand);
        vecTweakHand = Multiply3x3(vecTweakHand, matTempBmx);

        vecBarPos += vecTweakHand;
    }

    CVector vecTempPos;
    CVector vecDelta;

    if (m_nFixRightHand)
    {
        vecTempPos = matTempBmx * vecBarPos;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        vecDelta = vecTempPos - CVector(pMatrix->pos);
        *(CVector *)&pMatrix->pos = CVector(pMatrix->pos) + vecDelta;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FINGERS);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FINGER01);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = 0.667f * vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = 0.333f * vecDelta + CVector(pMatrix->pos);

        if (pPed->IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
                *(CVector *)&pMatrix->pos = 0.333f * vecDelta + CVector(pMatrix->pos);
        }
    }

    if (m_nFixLeftHand)
    {
        vecBarPos.x *= -1.0f;
        vecTempPos = matTempBmx * vecBarPos;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        vecDelta = vecTempPos - CVector(pMatrix->pos);
        *(CVector *)&pMatrix->pos = CVector(pMatrix->pos) + vecDelta;

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FINGERS);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FINGER01);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = 0.75f * vecDelta + CVector(pMatrix->pos);

        nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_UPPERARM);
        pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        *(CVector *)&pMatrix->pos = 0.4f * vecDelta + CVector(pMatrix->pos);

        if (pPed->IsPlayer())
        {
            nBone = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_BREAST);
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
                *(CVector *)&pMatrix->pos = 0.4f * vecDelta + CVector(pMatrix->pos);
        }
    }

    m_nFixLeftHand = 0;
    m_nFixRightHand = 0;
    // The original runs the matrices' destructors in two places, here and at the very end for the NULL frame,
    // so it left the function here: cl never copies that tail itself (the block log's `copy` of it is refused,
    // cost 21 against a limit of 20), and without this return both paths share the end's copy. Android's early
    // return after the test puts the NULL frame's copy right after the test instead
    return;
}

float CBike::FindWheelWidth(bool bRear)
{
    return 0.15f;
}
