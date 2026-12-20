#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "Object.h"
#include "BreakObject.h"
#include "CutsceneObject.h"
#include "DummyObject.h"
#include "ObjectData.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Core/Fire.h"
#include "../Core/TimeCycle.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Renderer/Shadows.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/player.h"
#include "../Peds/PedIntelligence.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Weapons/explosion.h"
#include "../Core/PtrList.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/ModelIndices.h"
#include "../Core/ropes.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/ColTriangle.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Floater.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/train.h"
#include "../Vehicles/WaterCreatures.h"
#include "../Core/ModelIds.h"

#include "../Control/garages.h"

typedef const float TweakFloat;

static TweakFloat BOMB_TAIL_FORCEMULT = -0.05f;
static TweakFloat BOMB_TAIL_DAMPMULT = 0.2f;
static TweakFloat OBJECT_AUTO_ATTACH_SPEED = 0.0001f;
static TweakFloat OBJECT_AUTO_ATTACH_ROTSPEED = 0.0001f;
static TweakFloat DOOR_MIN_OPEN_ANGLE = 0.5235988f;  // PI / 6

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
bool CObject::bArea51SamSiteDisabled;
int16 CObject::nBodyCastHealth = 1000;
float CObject::fDistToNearestTree = 999999.9f;
uint16 CObject::nNoTempObjects;
bool CObject::bAircraftCarrierSamSiteDisabled = true;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Object.cpp has 33 of their 33 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

// The constructors first, as libGTASA's Object.cpp has them (:87, ahead of operator new :265 and Init :340): they wait
// for Init, and come out after CPool's New, Delete and IsValidPtr copies, as the original's 5a1d10-5a1df0 do (#3751)
CObject::CObject()
{
    m_pRelatedDummy = NULL;
    Init();

    ObjectCreatedBy = UNUSED_OBJECT;
}

CObject::CObject(int32 nModelIndex, bool CreateRWObject)
{
    m_pRelatedDummy = NULL;
    if (CreateRWObject)
        SetModelIndex(nModelIndex);
    else
        SetModelIndexNoCreate(nModelIndex);

    Init();
}

CObject::CObject(CDummyObject *pDummy)
{
    SetModelIndexNoCreate(pDummy->GetModelIndex());

    if (pDummy->m_pRwObject)
        AttachToRwObject(pDummy->GetRwObject(), true);
    else
        SetMatrix(pDummy->GetMatrix());

    pDummy->DetachFromRwObject();

    Init();

    SetIplIndex(pDummy->GetIplIndex());
    SetAreaCode(pDummy->GetAreaCode());
    m_nFlags.bRenderDamaged = pDummy->m_nFlags.bRenderDamaged;

    if (m_pRwObject)
    {
        RpAtomic *pAtomic;
        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
            pAtomic = (RpAtomic *)m_pRwObject;
        else
            pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);

        if (!CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
            m_nFlags.bLightObject = true;
    }
}
void *CObject::operator new(size_t nSize)
{
    return CPools::GetObjectPool().New();
}

CObject::~CObject()
{
    if (m_nObjectFlags.ScriptBrainStatus != OBJECT_DOESNT_USE_SCRIPT_BRAIN)
    {
        CStreaming::SetMissionDoesntRequireScript(
            CTheScripts::ScriptsForBrains.ScriptBrainArray[StreamedScriptBrainToLoad].StreamedScriptIndex);
        m_nObjectFlags.ScriptBrainStatus = OBJECT_DOESNT_USE_SCRIPT_BRAIN;
        CTheScripts::RemoveFromWaitingForScriptBrainArray(this, StreamedScriptBrainToLoad);
        StreamedScriptBrainToLoad = -1;
    }

    if (m_nObjectFlags.bReferencedCollision)
    {
        CColModel &colModel = CModelInfo::GetColModel(m_nModelIndex);
        CColStore::RemoveRef(colModel.GetLevel());
    }

    CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(this));

#ifdef PLATFORM_PSP
    {
        extern void PspForgetFlyingLimb(CObject *pObj);
        PspForgetFlyingLimb(this);  // (a flying limb's slot, PedFight.cpp)
    }
#endif
    if (m_nParentModelIndex != -1)
        CModelInfo::GetModelInfo(m_nParentModelIndex)->RemoveRef();

    if (m_remapTxdIndex != -1)
        CTxdStore::RemoveRef(m_remapTxdIndex);

    if (ObjectCreatedBy == TEMP_OBJECT && nNoTempObjects > 0)
        nNoTempObjects--;

    RemoveFromControlCodeList();

    if (GetModelIndex() == miTraincross1)
    {
        CVector posn = m_pRelatedDummy->GetPosition();
        ThePaths.SetLinksBridgeLights(posn.x - TRAINCROSSING_LIGHTS_RANGE, posn.x + TRAINCROSSING_LIGHTS_RANGE,
                                      posn.y - TRAINCROSSING_LIGHTS_RANGE, posn.y + TRAINCROSSING_LIGHTS_RANGE, false);
    }

    if (m_pFire)
        m_pFire->Extinguish();
}

void *CObject::operator new(size_t nSize, int32 index)
{
    return CPools::GetObjectPool().New(index);
}

void CObject::operator delete(void *pVoid)
{
    CPools::GetObjectPool().Delete((CObject *)pVoid);
}

CObject *CObject::Create(int32 nModelIndex, bool CreateRWObject)
{
    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pObject = new CObject(nModelIndex, false);
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(NUM_TEMP_OBJECTS_TO_FREE);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(NUM_TEMP_OBJECTS_TO_FREE);
        pObject = new CObject(nModelIndex, false);
    }

    return pObject;
}

CObject *CObject::Create(CDummyObject *pDummy)
{
    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pObject = new CObject(pDummy);
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);

    if (pObject == NULL)
    {
        TryToFreeUpTempObjects(NUM_TEMP_OBJECTS_TO_FREE);
        g_waterCreatureMan.TryToFreeUpWaterCreatures(NUM_TEMP_OBJECTS_TO_FREE);
        pObject = new CObject(pDummy);
    }

    return pObject;
}

void CObject::Init()
{
    SetTypeObject();
    m_pObjectInfo = &CObjectData::ms_aObjectInfo[OBJECT_INFO_DEFAULT];
    m_nCollisionDamageEffect = D_EFFECT_NONE;
    m_nStoredCollisionDamageEffect = D_EFFECT_NONE;

    ObjectCreatedBy = RANDOM_OBJECT;

    SetIsStatic(true);

    m_nObjectFlags.bIsPickUp = false;
    m_nObjectFlags.bNoPickUpEffects = false;
    m_nObjectFlags.bPickUpCostsMoney = false;
    m_nObjectFlags.bPickUpOutOfStock = false;
    m_nObjectFlags.bGlassShattered = false;
    m_nObjectFlags.bGlassBrokenAltogether = false;
    m_nObjectFlags.bHasExploded = false;
    m_nObjectFlags.bParentIsACar = false;
    m_nObjectFlags.bLampPostCollision = false;
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    m_nObjectFlags.bHasBeenShattered = false;
    m_nObjectFlags.bTrainNearby = false;
    m_nObjectFlags.bHasBeenPhotographed = false;
    m_nObjectFlags.bIsStealable = false;
    m_nObjectFlags.bWasDoorLocked = false;
    m_nObjectFlags.bDoorOpenedEnough = false;
    m_nObjectFlags.bReferencedCollision = false;
    m_nObjectFlags.bScaled = false;
    m_nObjectFlags.bWinchCanPickMeUp = true;
    m_nObjectFlags.bLandedOnMovingCol = false;
    m_nObjectFlags.ScriptBrainStatus = OBJECT_DOESNT_USE_SCRIPT_BRAIN;
    m_nObjectFlags.bFadeOut = false;
    m_nObjectFlags.bCalculateLighting = false;
    m_nObjectFlags.bEnableDisabledAttractors = false;
    m_nObjectFlags.bDoPreRenderButDontRender = false;

    // RV (#3296): libGTASA inlines CBaseModelInfo::HasColModel in this test (384, Android's `&&
    // CModelInfo::GetModelInfo(m_nModelIndex)->HasColModel()`), but PC tests the index alone: the HasColModel test
    // gives other bytes (59f840 differs, and 4 more Object functions) (inl, 2026-11-21)
    if (m_nModelIndex != -1)
    {
        CObjectData::SetObjectData(m_nModelIndex, *this);

        CColModel &colModel = CModelInfo::GetColModel(m_nModelIndex);
        if (colModel.m_hasCollisionVolumes)
        {
            CColStore::AddRef(colModel.GetLevel());
            m_nObjectFlags.bReferencedCollision = true;
        }

        CAtomicModelInfo *pAtomicModel = CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr();
        if (pAtomicModel && pAtomicModel->GetIsAnyTree() && !m_nPhysicalFlags.bInfiniteMass)
        {
            m_vecCOM.z =
                colModel.GetBoundBoxMin().z + (colModel.GetBoundBoxMax().z - colModel.GetBoundBoxMin().z) * 0.2f;
        }
    }
    else
    {
        m_nObjectFlags.bReferencedCollision = false;
    }

    if (m_nPhysicalFlags.bDoorPhysics)
    {
        CCollisionData *pColData = GetColModel().GetCollisionData();
        if (pColData)
            pColData->m_nNoOfSpheres = 0;
    }

    m_fHealth = OBJECT_HEALTH_FULL;
    m_fOriginalAngle = OBJECT_ANGLE_NOT_SET;
    m_nEndOfLifeTime = 0;

    ObjectMessage = 0;
    ObjectMessageAmount = 0;
    m_colour1 = m_colour2 = 0;
    m_nParentModelIndex = -1;
    m_Garage = -1;
    LastDamagedWeaponType = -1;

    m_pFire = NULL;

    if (m_nModelIndex == MI_BUOY)
        m_nPhysicalFlags.bForceFullWaterCheck = true;

    if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->GetModelType() == MI_TYPE_WEAPON)
        m_nFlags.bLightObject = true;

    if (m_nModelIndex == MI_TRAFFICLIGHTS_MIAMI || m_nModelIndex == miMlamppost ||
        m_nModelIndex == miLamppost1 || m_nModelIndex == miLamppost2 ||
        m_nModelIndex == miLamppost3 || m_nModelIndex == miDoublestreetlight1 ||
        m_nModelIndex == MI_TRAFFICLIGHTS_TWOVERTICAL || m_nModelIndex == MI_TRAFFICLIGHTS_VEGAS)
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else if (m_nModelIndex != -1 && CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr() &&
             CModelInfo::GetModelInfo(m_nModelIndex)->AsAtomicModelInfoPtr()->GetIsAnyTree())
    {
        m_nObjectFlags.bLampPostCollision = true;
    }
    else
    {
        m_nObjectFlags.bLampPostCollision = false;
    }

    SetAreaCode(AREA_EVERYWHERE);
    m_nObjectFlags.bCanBeTargettedByPlayer = false;
    m_remapTxdIndex = -1;
    m_pRemapTexture = NULL;
    SetNeverGoStatic(false);

    m_pControlListNode = NULL;
    if (GetModelIndex() == MI_SAMSITE || m_nModelIndex == MI_SAMSITE2 || m_nModelIndex == MI_TRAINCROSSING ||
        m_nModelIndex == miTraincross1 || m_nModelIndex == miMagnoCrane03 || m_nModelIndex == miTwrCraneM02 ||
        m_nModelIndex == miQuarryCranearm || CGarages::IsModelIndexADoor(m_nModelIndex))
    {
        AddToControlCodeList();
    }

    m_burnTimer = 0;
    m_fScale = 1.0f;

    m_storedCollisionLighting = COL_LIGHTING_DEFAULT;

    StreamedScriptBrainToLoad = -1;
}

void CObject::CreateRwObject()
{
    CEntity::CreateRwObject();
}

Bool8 CObject::CanBeDeleted()
{
    switch (ObjectCreatedBy)
    {
    case RANDOM_OBJECT:
        return true;
    case MISSION_OBJECT:
        return false;
    case TEMP_OBJECT:
        return true;
    case CUTSCENE_OBJECT:
        return false;
    case GAME_OBJECT:
        return false;
    case MISSION_BRAIN_OBJECT:
        return false;
    }

    return true;
}

void CObject::SetRelatedDummy(CDummyObject *pDummy)
{
    m_pRelatedDummy = pDummy;
    REGREF(pDummy, (CEntity **)&m_pRelatedDummy);
}

// Android's, with PC's own test of the car below: a forklift (530) only counts with its word at 0x86c above 0
void CObject::ProcessControl()
{
    bool bIsAnimated = false;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(m_nModelIndex);
    if (pModelInfo->GetRwModelType() == rpCLUMP && ((CClumpModelInfo *)pModelInfo)->GetIsAnimated() && GetRwObject())
        bIsAnimated = true;

    if (GetDamageImpulseMagnitude() > 0.0f && m_nObjectFlags.bLandedOnMovingCol && m_pAttachToEntity == NULL &&
        !IsMIMagnet(GetModelIndex()) && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics &&
        GetDamageEntity() &&
        (GetDamageEntity()->GetModelIndex() == MODEL_DUMPER ||
         (GetDamageEntity()->GetModelIndex() == MODEL_FORKLIFT &&
          ((CAutomobile *)GetDamageEntity())->m_nSuspensionHydraulics > 0)) &&
        !CRopes::IsCarriedByRope(this))
    {
        if (m_nCollisionDamageEffect && GetDamageImpulseMagnitude() > 5.0f)
            ObjectDamage(GetDamageImpulseMagnitude(), &m_vecDamagePos, &m_vecDamageNormal, GetDamageEntity(),
                         WEAPONTYPE_RAMMEDBYCAR);

        if (m_vecDamageNormal.z > 0.3f)
        {
            CVehicle *pCar = (CVehicle *)GetDamageEntity();
            m_nNoOfStaticFrames = 0;
            CVector vecOffset = GetPosition() - pCar->GetPosition();
            CVector vecSpeed = pCar->GetSpeed(vecOffset) - m_vecMoveSpeed;
            if (vecSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_SPEED &&
                m_vecTurnSpeed.MagnitudeSqr() < OBJECT_AUTO_ATTACH_ROTSPEED)
            {
                AttachEntityToEntity(pCar, (CVector *)NULL, (RtQuat *)NULL);
                SetElasticity(0.2f);
            }
        }
    }

    m_nObjectFlags.bLandedOnMovingCol = false;

    if (!GetIsStuck() && !GetIsStatic() && !m_nPhysicalFlags.bDoorPhysics && !m_nPhysicalFlags.bHangingPhysics &&
        !m_nPhysicalFlags.bPoolBallPhysics)
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). An object goes static once
        // its speeds, averaged over about two frames, have been under 0.003 times the time step for more than 10
        // frames: 440 ms under 0.3 m/s at 25 fps, 79 ms under 0.054 m/s at 140. A traffic cone dropped tilted onto the
        // runway came to rest leaning 21 degrees 2.2 s later at 25 fps and was still rocking 7 s later at 140 and
        // 300 fps. Here the test is 25 fps's whatever the frame, as CAutomobile::ProcessControl's (its comment); at
        // 25 fps nothing changes
        float fAverageKept = CMaths::Pow(STATIC_TEST_AVERAGE_KEPT, CTimer::GetTimeStep() / STATIC_TEST_FRAME_TIME_STEP);
        m_vecAverageMoveSpeed = m_vecAverageMoveSpeed * fAverageKept + m_vecMoveSpeed * (1.0f - fAverageKept);
        m_vecAverageTurnSpeed = m_vecAverageTurnSpeed * fAverageKept + m_vecTurnSpeed * (1.0f - fAverageKept);
        if (m_vecAverageMoveSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * STATIC_TEST_FRAME_TIME_STEP) &&
            m_vecAverageTurnSpeed.MagnitudeSqr() < CMaths::Sqr(0.003f * STATIC_TEST_FRAME_TIME_STEP))
        {
            if (CTimer::IsNewStep(STATIC_TEST_FRAME_MS))
                m_nNoOfStaticFrames++;
            if (m_nNoOfStaticFrames > PHYSICAL_MAX_STATIC_FRAMES && !GetNeverGoStatic())
            {
                // An object put to sleep stays asleep through the frames that don't count (#4956, fpsAud4), as a car
                // does (#5401, CAutomobile::ProcessControl's comment). An animated object never goes static, so it
                // takes this test every frame: left at the cap, it ran its physics on each frame between counts,
                // where PC holds it still. And any object woken without moving (SetIsStatic(false)) ran one to three
                // physics frames at 60-144 fps before going static again, where PC's goes static on its next frame
                m_nNoOfStaticFrames = STATIC_TEST_ASLEEP_FRAMES;

                if (!bIsAnimated)
                    SetIsStatic(true);

                m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
                return;
            }
        }
        else
        {
            m_nNoOfStaticFrames = 0;
        }
    }

    if (!GetIsStatic())
        CPhysical::ProcessControl();

    if (bIsAnimated)
        SetIsStatic(false);

    CVector CentreOfBuoyancy;
    CVector BuoyancyForce;
    if (mod_Buoyancy.ProcessBuoyancy(this, m_fBuoyancyConstant, &CentreOfBuoyancy, &BuoyancyForce))
    {
        m_nPhysicalFlags.bForceFullWaterCheck = true;
        m_nPhysicalFlags.bIsInWater = true;

        SetIsStatic(false);

        ApplyMoveForce(BuoyancyForce);
        ApplyTurnForce(BuoyancyForce, CentreOfBuoyancy);

        float fPow = CMaths::Pow(0.97f, CTimer::GetTimeStep());
        m_vecMoveSpeed *= fPow;
        m_vecTurnSpeed *= fPow;
    }
    else if (m_nModelIndex != MI_BUOY)
    {
        m_nPhysicalFlags.bForceFullWaterCheck = false;
    }

    if (m_pObjectInfo->m_causesExplosion)
    {
        if (m_nObjectFlags.bHasExploded && m_nFlags.bIsVisible)
        {
            if ((CGeneral::GetRandomNumber() & 31) == 10)
            {
                m_nPhysicalFlags.bIgnoresExplosions = true;
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                SetMoveSpeed(0.0f, 0.0f, 0.0f);
                m_nPhysicalFlags.bDoGravity = false;

                DeleteRwObject();
            }
        }
    }

    if (GetModelIndex() == miRcbomb)
    {
        ApplyTurnForce(m_fTurnMass * BOMB_TAIL_FORCEMULT * m_vecMoveSpeed, -GetMatrix().GetForward());
        m_vecMoveSpeed *= CMaths::Pow(1.0f - m_vecMoveSpeed.MagnitudeSqr() * BOMB_TAIL_DAMPMULT, CTimer::GetTimeStep());
    }

    if (m_nFlags.bIsBIGBuilding)
        SetIsInSafePosition(true);

    static float DOOR_PHYSICS_SPRING_ANGLE_LIMIT = 0.3f;
    static float DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT = 0.02f;
    static float DOOR_PHYSICS_SPRING_ROT_FORCE = 0.002f;

    if (m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle > OBJECT_ANGLE_SET_ABOVE)
    {
        float fSwingSpring = GetHeading();
        if (fSwingSpring > m_fOriginalAngle + PI)
            fSwingSpring -= TWOPI;
        else if (fSwingSpring < m_fOriginalAngle - PI)
            fSwingSpring += TWOPI;
        fSwingSpring = m_fOriginalAngle - fSwingSpring;

        if (CMaths::Abs(fSwingSpring) > DOOR_MIN_OPEN_ANGLE)
            m_nObjectFlags.bDoorOpenedEnough = true;

        if (fSwingSpring > DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = DOOR_PHYSICS_SPRING_ANGLE_LIMIT;
        else if (fSwingSpring < -DOOR_PHYSICS_SPRING_ANGLE_LIMIT)
            fSwingSpring = -DOOR_PHYSICS_SPRING_ANGLE_LIMIT;

        if ((fSwingSpring > 0.0f && m_vecTurnSpeed.z < DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT) ||
            (fSwingSpring < 0.0f && m_vecTurnSpeed.z > -DOOR_PHYSICS_SPRING_ROT_SPEED_LIMIT))
        {
            m_vecTurnSpeed.z += fSwingSpring * DOOR_PHYSICS_SPRING_ROT_FORCE * CTimer::GetTimeStep();
        }

        if (fSwingSpring != 0.0f && m_nObjectFlags.bWasDoorLocked)
            AudioEngine.ReportDoorMovement(this);

        if (GetIsStuck() || GetIsStatic())
            return;

        if (CMaths::Abs(fSwingSpring) < 0.01f &&
            (m_nObjectFlags.bWasDoorLocked || CMaths::Abs(m_vecTurnSpeed.z) < 0.01f))
        {
            SetIsStatic(true);
            m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

            if (m_nObjectFlags.bWasDoorLocked && m_nObjectFlags.bDoorOpenedEnough)
                LockDoor();
        }
    }
}

void CObject::ProcessControlLogic()
{
    if (GetModelIndex() == MI_SAMSITE || GetModelIndex() == MI_SAMSITE2)
        ProcessSamSiteBehaviour();

    if (GetModelIndex() == MI_TRAINCROSSING || GetModelIndex() == miTraincross1)
        ProcessTrainCrossingBehaviour();

    if (GetModelIndex() == miMagnoCrane03 || GetModelIndex() == miTwrCraneM02 || GetModelIndex() == miQuarryCranearm)
    {
        float RopeZOffset = 0.0f;
        UInt32 FixedAtNode = 0;
        Int32 RopeIndex = CRopes::FindRope((u_native)this), RopeType;
        CVector RopeOffset(0.0f, 0.0f, 0.0f);

        if (RopeIndex >= 0)
        {
            RopeZOffset =
                CRopes::aRopes[RopeIndex].m_fWinchHeight * CRopes::aRopes[RopeIndex].m_RopeLength -
                CRopes::aRopes[RopeIndex].m_SegmentLength * (Int32)(CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f) +
                RopeZOffset;
            FixedAtNode = CRopes::aRopes[RopeIndex].m_fWinchHeight * 32.0f;
        }

        if (GetModelIndex() == miMagnoCrane03)
        {
            RopeType = ROPETYPE_CRANEDOCKS;
            RopeOffset = CVector(0.0f, 36.64f, -1.69f);
        }
        else if (GetModelIndex() == miTwrCraneM02)
        {
            if (GetPosition().x < 0.0f)
                RopeType = ROPETYPE_CRANEBUILDINGSITE;
            else
                RopeType = ROPETYPE_CRANELASVEGAS;
        }
        else
        {
            RopeType = ROPETYPE_CRANEQUARRY;
            RopeOffset = CVector(0.0f, 0.0f, 59.0f);
        }

        CVector RopeBase = GetMatrix() * RopeOffset;
        RopeBase.z += RopeZOffset;
        CRopes::RegisterRope((u_native)this, RopeType, RopeBase, false, FixedAtNode, true, this, 20000);
    }

    if (CGarages::IsModelIndexADoor(GetModelIndex()))
        ProcessGarageDoorBehaviour();
}

void CObject::DoBurnEffect()
{
    CVector bbMin = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin();
    CVector bbMax = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax();

    float volume = (bbMax.x - bbMin.x) * (bbMax.y - bbMin.y) * (bbMax.z - bbMin.z);

    int32 numParticles = m_burnMult * volume / 20.0f;
    // A fix of PC's own frame-rate dependence (#4956): a burning object's smoke, so many particles a frame in PC
    // (PreRender), so many a 25 fps frame here, shared out by the game clock (fx.h)
    numParticles = FxParticlesThisFrame(numParticles, RandomSeed);

    for (int32 i = 0; i < numParticles; i++)
    {
        CVector randPos;
        randPos.x = CGeneral::GetRandomNumberInRange(bbMin.x, bbMax.x);
        randPos.y = CGeneral::GetRandomNumberInRange(bbMin.y, bbMax.y);
        randPos.z = CGeneral::GetRandomNumberInRange(bbMin.z, bbMax.z);

        randPos = GetMatrix() * randPos;

        FxPrtMult_c fxMults;
        fxMults = FxPrtMult_c(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.4f);

        CVector vel(0.0f, 0.0f, 0.02f);

        g_fx.m_fxSysSmoke2->AddParticle(&randPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                        FX_LIGHT_MULT_LIMIT, 0);
    }
}

void CObject::GetLightingFromCollisionBelow()
{
    CColPoint TestColPoint;
    CEntity *pTestEntity;

    if (CWorld::ProcessVerticalLine(GetPosition(), -1000.0f, TestColPoint, pTestEntity, true, false, false, false, true,
                                    false, NULL))
    {
        m_storedCollisionLighting = TestColPoint.GetLightingB();
    }
}

void CObject::PreRender()
{
    if (m_nObjectFlags.bCalculateLighting)
        GetLightingFromCollisionBelow();

    // A fix of PC's own (#4427, wrapA): PC tests `m_burnTimer > GetTimeInMilliseconds()`, the burn's end as a time on
    // the clock, so a plant burning when the clock wrapped at 2^32 ms (49.7 days, which a save carries on) smoked on
    // until it came back round, and one set alight in the 10 s before it didn't smoke. Now the signed difference; 0
    // is "not burning"
    if (m_burnTimer != 0 && CTimer::IsAhead(m_burnTimer))
        DoBurnEffect();

    // ME (#3296): libGTASA's function-local static `scale` (980) belongs to mobile's shadow block for models 1265 and
    // 1230 here (Android's text), which PC's PreRender doesn't have (rvn, 2026-11-21)
    if (m_pAttachToEntity == NULL)
        m_lightingFromCollision = CColTriangle::CalculateLighting(m_storedCollisionLighting, 0.5f);

    if (GetRwObject() && RwObjectGetType(GetRwObject()) == rpCLUMP)
    {
        if (m_nObjectFlags.bFadeOut)
        {
            int32 alpha = CVisibilityPlugins::GetClumpAlpha((RpClump *)GetRwObject());
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC takes
            // OBJECT_FADE_OUT_STEP off a fading object's alpha each frame, so it's gone in 0.64 s at 25 fps and in
            // 0.05 s at 300 fps. Here once for every 40 ms of the game clock the frame starts (PC's 25 fps frame), so
            // at 25 fps nothing changes
            // (#4427, wrapA) None when the quotients' difference is negative, as CEntity's model fade does: on the
            // frame the clock wraps at 2^32 ms (49.7 days) it was about -107 million, and the alpha went up by about
            // 1.7 billion instead of down, so the object never faded out
            // Written out, not CTimer::GetStepsElapsed: across the clock's wrap (and when it goes back) this difference
            // is negative and the frame takes no step, where GetStepsElapsed counts the wrap's steps (docs/timers.md)
            alpha -= OBJECT_FADE_OUT_STEP * MAX(0, (int32)(CTimer::GetTimeInMilliseconds() / CLUMP_FADE_FRAME_MS -
                                                           CTimer::GetPreviousTimeInMilliseconds() / CLUMP_FADE_FRAME_MS));
            if (alpha < 0)
                alpha = 0;

            CVisibilityPlugins::SetClumpAlpha((RpClump *)GetRwObject(), alpha);
        }
    }

    CEntity::PreRender();

    if (m_fScale != 1.0f || m_nObjectFlags.bScaled)
    {
        RwV3d scale;
        scale.x = m_fScale;
        scale.y = m_fScale;
        scale.z = m_fScale;
        RwFrame *pFrame = RwFrameGetParent(m_pRwObject);
        RwMatrix *pRwMatrix = RwFrameGetMatrix(pFrame);
        UpdateRwMatrix();
        RwMatrixScale(pRwMatrix, &scale, rwCOMBINEPRECONCAT);
        RwFrameUpdateObjects(pFrame);
        // Android clears bScaled here. PC sets it, then converts the bit to float and clears it again if that is 1.0f
        // (fild of the bit, fcomp fOne)
        m_nObjectFlags.bScaled = true;
        if (m_nObjectFlags.bScaled == 1.0f)
            m_nObjectFlags.bScaled = false;
    }

    if (m_pRwObject && RwObjectGetType(GetRwObject()) == rpCLUMP)
        UpdateRpHAnim();
}

void CObject::Render()
{
    if (m_nObjectFlags.bDoPreRenderButDontRender)
        return;

    // Fix from SilentPatch (MIT, by Silent): a detached vehicle part keeps the vehicle's colours and is drawn from both
    // sides. The original sets the car's remap texture and colours on the model info here, but nothing applies them to
    // the part's materials (only CVehicle::SetupRender's SetEditableMaterials does, for a whole vehicle), so the part
    // was drawn in its model's placeholder colours (which the car pipeline turns black), and with back faces culled,
    // where a vehicle is drawn with culling off. Now its materials get the colours for the draw and are put back after,
    // with culling off around it. Its lighting is SpawnFlyingComponent's bLightObject (Automobile.cpp).
    bool bCarPart = false;
    void *savedCullMode = NULL;

#ifdef PLATFORM_PSP
    // a flying limb (gore 2): its bones where the piece is now (PedFight.cpp)
    if (ObjectCreatedBy == TEMP_OBJECT && m_pRwObject && RwObjectGetType(m_pRwObject) == rpCLUMP)
    {
        extern void PspFlyingLimbPose(CObject *pObj);
        PspFlyingLimbPose(this);
    }
#endif

    if (m_nParentModelIndex != -1 && ObjectCreatedBy == TEMP_OBJECT && m_nObjectFlags.bParentIsACar)
    {
        CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nParentModelIndex);
        pModelInfo->SetRemapTexture(m_pRemapTexture);
        pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);

        if (m_pRwObject)
        {
            bCarPart = true;
            if (RwObjectGetType(m_pRwObject) == rpATOMIC)
                CVehicleModelInfo::SetEditableMaterials((RpAtomic *)m_pRwObject);
            else
                CVehicleModelInfo::SetEditableMaterials((RpClump *)m_pRwObject);

            RwRenderStateGet(rwRENDERSTATECULLMODE, &savedCullMode);
            RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        }
    }

    CEntity::Render();

    if (bCarPart)
    {
        CVehicleModelInfo::ResetEditableMaterials(NULL);
        RwRenderStateSet(rwRENDERSTATECULLMODE, savedCullMode);
    }
}

void CObject::SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                             bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
{
    if (m_pNOCollisionVehicle == pPhysical || pPhysical->m_pNOCollisionVehicle == this)
    {
        bSkipCol = true;
    }
    else if (m_pAttachToEntity == pPhysical || pPhysical->m_pAttachToEntity == this ||
             (m_pAttachToEntity && m_pAttachToEntity == pPhysical->m_pAttachToEntity))
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics && !m_nPhysicalFlags.bDoGravity &&
             !pPhysical->m_nPhysicalFlags.bPoolBallPhysics)
    {
        bSkipTestEntirely = true;
    }
    else if (m_nPhysicalFlags.bPoolBallPhysics)
    {
        if (bDoingShift)
            bSkipTestEntirely = true;
        else if (GetIsStuck() || pPhysical->GetIsStuck())
            bForceSoftCol = true;
    }
    else if (m_nPhysicalFlags.bDoorPhysics || m_nPhysicalFlags.bHangingPhysics)
    {
        if (bDoingShift || GetIsStuck())
            bSkipTestEntirely = true;
        else if (pPhysical->GetIsStuck())
        {
            if (pPhysical->GetHasHitWall())
                bForceBuildingCol = true;
            else
                bForceSoftCol = true;
        }
    }
    else if (m_nObjectFlags.bLampPostCollision && (GetMatrix().zz < 0.66f || GetIsStuck()) &&
             (pPhysical->GetIsTypeVehicle() || pPhysical->GetIsTypePed()))
    {
        bSkipCol = true;
        if (pPhysical->GetIsTypeVehicle())
            m_pNOCollisionVehicle = pPhysical;
    }
    else if (pPhysical->GetIsTypeVehicle())
    {
        if (GetModelIndex() >= MODELID_CAR_DOOR && GetModelIndex() <= MODELID_BODYPART_2)
        {
            bSkipTestEntirely = true;
        }
        else if (ObjectCreatedBy == TEMP_OBJECT || m_nObjectFlags.bHasExploded || !GetIsStatic())
        {
            if (pPhysical->GetModelIndex() == MODEL_DUMPER || pPhysical->GetModelIndex() == MODEL_DOZER ||
                pPhysical->GetModelIndex() == MODEL_FORKLIFT)
            {
                if (GetIsStuck() || pPhysical->GetIsStuck())
                    bForceSoftCol = true;
            }
            else if (m_nCollisionDamageEffect < D_EFFECT_SMASH_COMPLETELY)
            {
                CColModel &objCol = GetColModel();
                if (objCol.GetBoundBoxMax().x < 1.0f && objCol.GetBoundBoxMax().y < 1.0f &&
                    objCol.GetBoundBoxMax().z < 1.0f)
                {
                    CMatrix matInv;
                    // max - min is the box's size, not its centre ((max + min) / 2)
                    CVector vecCentre = objCol.GetBoundBoxMax() - objCol.GetBoundBoxMin();
                    vecCentre = GetMatrix() * vecCentre;
                    if (vecCentre.z < pPhysical->GetPosition().z)
                    {
                        bSkipCol = true;
                        m_pNOCollisionVehicle = pPhysical;
                    }
                    else
                    {
                        matInv = Invert(pPhysical->GetMatrix(), matInv);
                        if ((matInv * vecCentre).z < 0.0f)
                        {
                            bSkipCol = true;
                            m_pNOCollisionVehicle = pPhysical;
                        }
                    }
                }
            }
        }
    }
    else if (GetModelIndex() == MODEL_GRENADE && pPhysical->GetIsTypePed() && GetMatrix().tz < pPhysical->GetMatrix().tz)
    {
        bSkipTestEntirely = true;
    }
    else if (pPhysical->GetIsTypeObject())
    {
        CObject *pOtherObject = (CObject *)pPhysical;
        if (pOtherObject->m_pObjectInfo->m_fUprootLimit > 0.0f && pOtherObject->m_pAttachToEntity == NULL &&
            !(pOtherObject->m_nPhysicalFlags.bInfiniteMass && !pOtherObject->m_nPhysicalFlags.bInfiniteMassFixed) &&
            m_fMass < pOtherObject->m_fMass * 10.0f)
        {
            bForceBuildingCol = true;
        }
    }

    if (!bSkipCol && (bDoingShift || GetIsStuck()))
        bForceSoftCol = true;
}

// PC only raises nNumChecks from 1 (test ah, 1 for each >=, and no store for the temp objects), where Android sets 1 in
// an else of each test, and its stealable branch has no Min(fNumChecks, 255.0f)
uint8 CObject::SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
{
    uint8 nNumChecks = 1;
    float fStepDistSqr, fStepDist;

    if (m_nPhysicalFlags.bPoolBallPhysics || m_pObjectInfo->m_nCollisionSpecial == OB_COL_GRENADE)
    {
        if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >=
            GetBoundRadius() * GetBoundRadius())
            // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); 256 steps and more wrap
            nNumChecks = (uint8)ClFtol(CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / GetBoundRadius()));
    }
    else if (m_nPhysicalFlags.bDoorPhysics)
    {
        fStepDist = MAX(GetColModel().GetBoundBoxMax().x, GetColModel().GetBoundBoxMax().y);
        fStepDistSqr = MIN(GetColModel().GetBoundBoxMin().x, GetColModel().GetBoundBoxMin().y);
        if (fStepDist < -fStepDistSqr)
            fStepDist = fStepDistSqr;

        if ((fStepDist = CMaths::Abs(m_vecTurnSpeed.z * fStepDist)) > 0.1f)
            nNumChecks = CMaths::Ceil(fStepDist / 0.1f);
    }
    else if (m_nPhysicalFlags.bHangingPhysics)
    {
        CVector vecSpeed = Multiply3x3(GetMatrix(), GetColModel().GetBoundBoxMin());
        vecSpeed = GetSpeed(vecSpeed);
        if ((fStepDistSqr = vecSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >= 0.0225f)
            nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.15f);
    }
    else if (ObjectCreatedBy != TEMP_OBJECT || m_nObjectFlags.bIsStealable)
    {
        uint8 nFastLamp = 0;  // unused: libGTASA's DWARF (1303, const 0)
        if (m_pObjectInfo->m_nCollisionSpecial == OB_COL_LPOST)
        {
            CColModel &LampCol = CModelInfo::GetColModel(GetModelIndex());
            CVector vecTemp(0.0f, 0.0f, 0.0f);
            CVector vecTemp2 = vecTemp;
            vecTemp.z = LampCol.GetBoundBoxMax().z;
            vecTemp2.z = LampCol.GetBoundBoxMin().z;
            vecTemp = Multiply3x3(GetMatrix(), vecTemp);
            vecTemp2 = Multiply3x3(GetMatrix(), vecTemp2);
            vecTemp = GetSpeed(vecTemp);
            vecTemp2 = GetSpeed(vecTemp2);
            fStepDistSqr =
                MAX(vecTemp.MagnitudeSqr(), vecTemp2.MagnitudeSqr()) * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr >= 0.09f)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
        else if (m_nObjectFlags.bIsStealable || m_pObjectInfo->m_nCollisionSpecial == OB_COL_SMALLBOX ||
                 m_pObjectInfo->m_nCollisionSpecial == OB_COL_FENCE)
        {
            CColModel &col = GetColModel();
            float fMinDimension = col.GetBoundBoxMax().x - col.GetBoundBoxMin().x;
            if (col.GetBoundBoxMax().y - col.GetBoundBoxMin().y < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().y - col.GetBoundBoxMin().y;
            if (col.GetBoundBoxMax().z - col.GetBoundBoxMin().z < fMinDimension)
                fMinDimension = col.GetBoundBoxMax().z - col.GetBoundBoxMin().z;

            static float TEST_STEALABLE_SPEED_LIMIT_MULT = 0.5f;
            fMinDimension *= TEST_STEALABLE_SPEED_LIMIT_MULT;

            if ((fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep()) >=
                fMinDimension * fMinDimension)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / fMinDimension);
        }
        else
        {
            fStepDistSqr = m_vecMoveSpeed.MagnitudeSqr() * CTimer::GetTimeStep() * CTimer::GetTimeStep();
            if (fStepDistSqr >= 0.09f)
                nNumChecks = CMaths::Ceil(CMaths::Sqrt(fStepDistSqr) / 0.3f);
        }
    }

    return nNumChecks;
}

void CObject::SetIsStatic(bool bIsStatic)
{
    CEntity::SetIsStatic(bIsStatic);

    if (!bIsStatic && m_nPhysicalFlags.bDoorPhysics && m_fOriginalAngle < OBJECT_ANGLE_SET_ABOVE)
        m_fOriginalAngle = GetHeading();

    m_nPhysicalFlags.bDoorHitEndStop = false;
}

void CObject::ProcessSamSiteBehaviour()
{
    float DeltaRot;
    CPhysical *pPotentialTarget = NULL;

    if (m_nObjectFlags.bHasBeenShattered)
        return;

    if (GetPosition().x < SAMSITE_CARRIER_X_BELOW)
    {
        if (bAircraftCarrierSamSiteDisabled)
            return;
    }
    else
    {
        if (bArea51SamSiteDisabled)
            return;
    }

    float ZRot = CGeneral::GetATanOfXY(GetMatrix().GetForward().x, GetMatrix().GetForward().y);

    if (FindPlayerVehicle() && FindPlayerVehicle()->GetVehicleAppearance() != APR_BIKE &&
        FindPlayerVehicle()->GetVehicleAppearance() != APR_CAR)
    {
        pPotentialTarget = FindPlayerVehicle();
    }
    else if (FindPlayerPed()->GetPedIntelligence()->GetTaskJetPack())
    {
        pPotentialTarget = FindPlayerPed();
    }

    if (pPotentialTarget && pPotentialTarget->GetPosition().z < this->GetPosition().z - 2.0f)
        pPotentialTarget = NULL;

    if (pPotentialTarget && pPotentialTarget->GetPosition().y > SAMSITE_MAX_TARGET_Y)
        pPotentialTarget = NULL;

    if (pPotentialTarget)
    {
        float DeltaX = pPotentialTarget->GetPosition().x - GetPosition().x;
        float DeltaY = pPotentialTarget->GetPosition().y - GetPosition().y;
        float ReqZRot = CGeneral::GetATanOfXY(DeltaX, DeltaY);
        DeltaRot = ReqZRot - ZRot;
        while (DeltaRot > PI)
            DeltaRot -= TWOPI;
        while (DeltaRot < -PI)
            DeltaRot += TWOPI;

        float MaxChange = CTimer::GetTimeStep() * SAMSITE_TURN_SPEED;
        if (ABS(DeltaRot) > MaxChange)
        {
            if (DeltaRot < 0.0f)
                ZRot -= MaxChange;
            else
                ZRot += MaxChange;
        }
        else
        {
            ZRot = ReqZRot;
        }
    }
    else
    {
        ZRot += CTimer::GetTimeStep() * SAMSITE_IDLE_TURN_SPEED;
    }

    GetMatrix().SetRotateZOnly(ZRot - HALFPI);
    UpdateRwMatrix();
    UpdateRwFrame();

    if (pPotentialTarget)
    {
        float Dist = (GetPosition() - pPotentialTarget->GetPosition()).Magnitude2D();
        if (Dist < SAMSITE_RANGE && ABS(DeltaRot) < SAMSITE_AIM_TOLERANCE &&
            CTimer::IsNewStep(SAMSITE_FIRE_INTERVAL))
        {
            CVector Speed = GetMatrix().GetForward() + GetMatrix().GetUp();
            CProjectileInfo::AddProjectile(this, WEAPONTYPE_ROCKET_HS, GetMatrix() * CVector(0.0f, 2.0f, 4.0f), 0.0f,
                                           &Speed, pPotentialTarget);
        }
    }
}


void CObject::SetMatrixForTrainCrossing(CMatrix *pMatr, float Angle)
{
    CVector TempForward = CrossProduct(CVector(0.0f, 0.0f, 1.0f), pMatr->GetRight());
    CVector Forward = CVector(0.0f, 0.0f, 1.0f) * CMaths::Sin(Angle) + TempForward * CMaths::Cos(Angle);
    CVector TempUp = CrossProduct(pMatr->GetRight(), Forward);

    pMatr->xz = TempUp.x;
    pMatr->yz = TempUp.y;
    pMatr->zz = TempUp.z;
    pMatr->xy = Forward.x;
    pMatr->yy = Forward.y;
    pMatr->zy = Forward.z;
}

void CObject::ProcessTrainCrossingBehaviour()
{
    if (!((CTimer::m_FrameCounter + RandomSeed) & 16))
    {
        CTrain *pTrain = CTrain::FindNearestTrain(GetPosition(), true);

        bool oldTrainNearby = m_nObjectFlags.bTrainNearby;
        m_nObjectFlags.bTrainNearby = false;
        if (pTrain)
        {
            if ((pTrain->GetPosition() - GetPosition()).Magnitude2D() < TRAINCROSSING_TRAIN_RANGE)
                m_nObjectFlags.bTrainNearby = true;
        }

        if (GetModelIndex() == miTraincross1)
        {
            CVector posn;
            if (oldTrainNearby && !m_nObjectFlags.bTrainNearby)
            {
                posn = m_pRelatedDummy->GetPosition();
                ThePaths.SetLinksBridgeLights(posn.x - TRAINCROSSING_LIGHTS_RANGE,
                                              posn.x + TRAINCROSSING_LIGHTS_RANGE,
                                              posn.y - TRAINCROSSING_LIGHTS_RANGE,
                                              posn.y + TRAINCROSSING_LIGHTS_RANGE, false);
            }
            else if (!oldTrainNearby && m_nObjectFlags.bTrainNearby)
            {
                posn = m_pRelatedDummy->GetPosition();
                ThePaths.SetLinksBridgeLights(posn.x - TRAINCROSSING_LIGHTS_RANGE,
                                              posn.x + TRAINCROSSING_LIGHTS_RANGE,
                                              posn.y - TRAINCROSSING_LIGHTS_RANGE,
                                              posn.y + TRAINCROSSING_LIGHTS_RANGE, true);
            }
        }
    }

    if (GetModelIndex() == miTraincross1)
        return;

    float Angle = CMaths::ACos(GetMatrix().zz);

    if (m_nObjectFlags.bTrainNearby)
    {
        Angle = MAX(Angle - CTimer::GetTimeStep() * TRAINCROSSING_BARRIER_SPEED, 0.0f);
    }
    else
    {
        Angle = MIN(Angle + CTimer::GetTimeStep() * TRAINCROSSING_BARRIER_SPEED, TRAINCROSSING_BARRIER_OPEN_ANGLE);
    }

    SetMatrixForTrainCrossing(&GetMatrix(), Angle);
    UpdateRwMatrix();
    UpdateRwFrame();
}

// Android's, with PC's tests: the smash wall returns early (its ped's vehicle tested twice, as in the original), there's
// no nForceSwitch, hasExploded is a bool8 set by an if (xor bl, bl; mov bl, 1) and the speeds are zeroed member by
// member
void CObject::ObjectDamage(float fImpulse, CVector *colPos, CVector *colNormal, CEntity *pEntityResponsible,
                           eWeaponType WeaponUsed)
{
    if (!GetUsesCollision())
        return;

    if (WeaponUsed == WEAPONTYPE_UNIDENTIFIED && pEntityResponsible && pEntityResponsible->GetIsTypeVehicle())
        WeaponUsed = WEAPONTYPE_RUNOVERBYCAR;

    if (!CanPhysicalBeDamaged(WeaponUsed, NULL))
        return;

    m_fHealth -= fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier;
    if (m_fHealth < 0.0f)
        m_fHealth = 0.0f;

    if (m_nCollisionDamageEffect == D_EFFECT_NONE)
        return;

    if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed() &&
        pEntityResponsible != FindPlayerVehicle())
    {
        return;
    }

    if (GetModelIndex() == miImySmashWall)
    {
        CPed *pPedResponsible;
        CVehicle *pVehicleResponsible = NULL;

        if (pEntityResponsible == NULL)
            return;

        if (pEntityResponsible->GetIsTypePed())
        {
            pPedResponsible = (CPed *)pEntityResponsible;
            if (pPedResponsible->m_nPedFlags.bInVehicle && pPedResponsible->m_pMyVehicle)
                pVehicleResponsible = pPedResponsible->m_pMyVehicle;
            else
                return;
        }
        else if (pEntityResponsible->GetIsTypeVehicle())
            pVehicleResponsible = (CVehicle *)pEntityResponsible;
        else
            return;

        if (pVehicleResponsible == NULL || pVehicleResponsible->GetModelIndex() != MODEL_SWATVAN)
            return;
    }

    if (pEntityResponsible && pEntityResponsible->GetModelIndex() == MODEL_FORKLIFT)
        return;

    LastDamagedWeaponType = WeaponUsed;

    bool8 nForceSwitch = false;  // libGTASA's DWARF (1621, const 0)
    int32 fxSystemHitType = 0;

    if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier > OBJECT_DAMAGE_IMPULSE || nForceSwitch ||
        m_fHealth == 0.0f)
    {
        switch (m_nCollisionDamageEffect)
        {
        case D_EFFECT_BREAKABLE:
        case D_EFFECT_BREAKABLE_REMOVE:
        {
            RwV3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
            if (fImpulse * m_pObjectInfo->m_fCollisionDamageMultiplier >
                m_pObjectInfo->m_smashMult * OBJECT_DAMAGE_IMPULSE)
                g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);
            else
                g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_GROUPS);

            m_nFlags.bIsVisible = false;
            m_nFlags.bUsesCollision = false;
            if (!GetIsStatic())
                RemoveFromMovingList();
            m_nFlags.bIsStatic = true;
            SetIgnoresExplosions(true);
            m_vecMoveSpeed.x = 0.0f;
            m_vecMoveSpeed.y = 0.0f;
            m_vecMoveSpeed.z = 0.0f;
            m_vecTurnSpeed.x = 0.0f;
            m_vecTurnSpeed.y = 0.0f;
            m_vecTurnSpeed.z = 0.0f;
            m_nObjectFlags.bHasBeenShattered = true;

            DeleteRwObject();
            fxSystemHitType = 1;
            break;
        }
        case D_EFFECT_CHANGE_MODEL:
            if (!m_nFlags.bRenderDamaged)
            {
                fxSystemHitType = 1;
                DeleteRwObject();
            }
            m_nFlags.bRenderDamaged = true;
            break;
        case D_EFFECT_SMASH_COMPLETELY:
            m_nFlags.bIsVisible = false;
            m_nFlags.bUsesCollision = false;
            if (!GetIsStatic())
                RemoveFromMovingList();
            m_nFlags.bIsStatic = true;
            SetIgnoresExplosions(true);
            m_vecMoveSpeed.x = 0.0f;
            m_vecMoveSpeed.y = 0.0f;
            m_vecMoveSpeed.z = 0.0f;
            m_vecTurnSpeed.x = 0.0f;
            m_vecTurnSpeed.y = 0.0f;
            m_vecTurnSpeed.z = 0.0f;
            DeleteRwObject();
            fxSystemHitType = 1;
            break;
        case D_EFFECT_CHANGE_THEN_SMASH:
            if (m_nFlags.bRenderDamaged)
            {
                m_nFlags.bIsVisible = false;
                m_nFlags.bUsesCollision = false;
                if (!GetIsStatic())
                    RemoveFromMovingList();
                m_nFlags.bIsStatic = true;
                SetIgnoresExplosions(true);
                m_vecMoveSpeed.x = 0.0f;
                m_vecMoveSpeed.y = 0.0f;
                m_vecMoveSpeed.z = 0.0f;
                m_vecTurnSpeed.x = 0.0f;
                m_vecTurnSpeed.y = 0.0f;
                m_vecTurnSpeed.z = 0.0f;
                DeleteRwObject();
                fxSystemHitType = 1;
            }
            else
            {
                DeleteRwObject();
                m_nFlags.bRenderDamaged = true;
            }
            break;
        }

        if (!m_nFlags.bUsesCollision && !m_nFlags.bIsVisible)
            m_fHealth = 0.0f;
    }

    bool8 hasExploded = false;
    if (fxSystemHitType == 1)
    {
        if (TryToExplode())
            hasExploded = true;
        AudioEngine.ReportObjectDestruction(this);
        if (hasExploded)
            return;
    }

    if (m_pObjectInfo->m_fxMode > OBJECT_FX_NONE &&
        (m_pObjectInfo->m_fxMode == OBJECT_FX_ON_HIT_AND_DESTROY ||
         (fxSystemHitType == 0 && m_pObjectInfo->m_fxMode == OBJECT_FX_ON_HIT && fImpulse > OBJECT_FX_HIT_IMPULSE) ||
         (fxSystemHitType == 1 && m_pObjectInfo->m_fxMode == OBJECT_FX_ON_DESTROY)))
    {
        FxSystem_c *pFxSys;
        if (m_pObjectInfo->m_fxOffset.x < OBJECT_FX_AT_HIT_POINT_BELOW)
        {
            if (colPos == NULL)
                return;

            RwMatrix mat;
            g_fx.CreateMatFromVec(&mat, colPos, colNormal);
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &mat, NULL, false);
        }
        else
        {
            CVector fxPos;
            CMatrix objMat(GetMatrix());
            fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
            fxPos += GetPosition();
            pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        }

        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

bool8 CObject::TryToExplode()
{
    if (m_pObjectInfo->m_causesExplosion && !m_nObjectFlags.bHasExploded)
    {
        m_nObjectFlags.bHasExploded = true;
        Explode();
        return true;
    }

    return false;
}

void CObject::Explode()
{
    CVector Coors;
    Coors = GetPosition();
    Coors.z += 0.5f;
    CExplosion::AddExplosion(this, FindPlayerPed(), EXP_TYPE_OBJECT, Coors, 100, true, -1.0f, false);

    // the `||` leads the second line at the if's column: clang folds the two tests into one compare at the `||`,
    // which libGTASA has at 1893:2 (a switch would give that too, but not the `else if` at 1899:10)
    if (m_nCollisionDamageEffect == D_EFFECT_BREAKABLE_REMOVE
    || m_nCollisionDamageEffect == D_EFFECT_BREAKABLE)
    {
        Coors.z -= 1.0f;
        CVector vecUp(0.0f, 0.0f, 1.0f);
        ObjectDamage(10000.0f, &Coors, &vecUp, this, WEAPONTYPE_EXPLOSION);
    }
    else if (!m_nPhysicalFlags.bInfiniteMass)
    {
        m_vecMoveSpeed.z += 0.5f;
        m_vecMoveSpeed.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;
        m_vecMoveSpeed.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.0002f;

        if (GetIsStatic())
        {
            SetIsStatic(false);
            AddToMovingList();
        }
    }

    if (m_pObjectInfo->m_fxMode == OBJECT_FX_ON_DESTROY)
    {
        FxSystem_c *pFxSys;
        CVector fxPos;
        CMatrix objMat(GetMatrix());
        fxPos = Multiply3x3(objMat, CVector(m_pObjectInfo->m_fxOffset));
        fxPos += GetPosition();

        pFxSys = g_fxMan.CreateFxSystem(m_pObjectInfo->m_pFxSysBP, &fxPos, NULL, false);
        if (pFxSys)
            pFxSys->PlayAndKill();
    }
}

void CObject::ObjectFireDamage(float Amount, CEntity *pEntityResponsible)
{
    if (GetModelIndex() == MI_GRASSPLANT || GetModelIndex() == MI_GRASSHOUSE)
    {
        m_fHealth -= Amount;
        if (m_fHealth < 0.0f)
            m_fHealth = 0.0f;

        if (m_nCollisionDamageEffect)
        {
            if (m_nPhysicalFlags.bOnlyDamagedByPlayer && pEntityResponsible != FindPlayerPed() &&
                pEntityResponsible != FindPlayerVehicle())
            {
                return;
            }

            if (GetModelIndex() == MI_GRASSPLANT)
            {
                m_burnTimer = CTimer::GetTimeInMilliseconds() + OBJECT_BURN_TIME;
                m_burnMult = 1.0f - m_fHealth / 2000.0f;
            }

            if (m_fHealth == 0.0f)
            {
                m_burnTimer = 0;

                switch (m_nCollisionDamageEffect)
                {
                case D_EFFECT_CHANGE_MODEL:
                    if (!m_nFlags.bRenderDamaged)
                    {
                        m_nFlags.bRenderDamaged = true;
                        DeleteRwObject();
                        CVector TempCoors = GetPosition();
                        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpShadowHeliTex, &TempCoors, 3.0f, 0.0f, 0.0f,
                                                     -3.0f, 200, 0, 0, 0, 10.0f, 30000, 1.0f);
                    }
                    break;
                case D_EFFECT_BREAKABLE:
                case D_EFFECT_BREAKABLE_REMOVE:
                {
                    if (!m_nObjectFlags.bHasBeenShattered)
                        AudioEngine.ReportObjectDestruction(this);

                    RwV3d vel = {m_pObjectInfo->m_breakVelX, m_pObjectInfo->m_breakVelY, m_pObjectInfo->m_breakVelZ};
                    g_breakMan.Add(this, &vel, m_pObjectInfo->m_breakVelRand, BREAKSTYLE_SMASH);

                    m_nFlags.bUsesCollision = false;
                    m_nFlags.bIsVisible = false;
                    if (!GetIsStatic())
                        RemoveFromMovingList();
                    m_nFlags.bIsStatic = true;
                    SetIgnoresExplosions(true);
                    // Android's CVector(0.0f, 0.0f, 0.0f) temporaries go through the stack here
                    m_vecMoveSpeed.x = 0.0f;
                    m_vecMoveSpeed.y = 0.0f;
                    m_vecMoveSpeed.z = 0.0f;
                    m_vecTurnSpeed.x = 0.0f;
                    m_vecTurnSpeed.y = 0.0f;
                    m_vecTurnSpeed.z = 0.0f;
                    m_nObjectFlags.bHasBeenShattered = true;

                    DeleteRwObject();
                    break;
                }
                }
            }
        }
    }
}

void CObject::SetObjectTargettable(Bool8 bTargettable)
{
    m_nObjectFlags.bCanBeTargettedByPlayer = bTargettable;
}

// != 0: returning the bit as it is gives and eax, 1 where the original has and al, 1
Bool8 CObject::CanBeTargetted()
{
    return m_nObjectFlags.bCanBeTargettedByPlayer != 0;
}

void CObject::RefModelInfo(int32 nModelIdx)
{
    m_nParentModelIndex = nModelIdx;
    CModelInfo::GetModelInfo(nModelIdx)->AddRef();
}

void CObject::SetRemapTexture(RwTexture *pTexture, int32 txdIndex)
{
    m_pRemapTexture = pTexture;
    m_remapTxdIndex = txdIndex;
    if (txdIndex != -1)
        CTxdStore::AddRef(txdIndex);
}

void CObject::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);
    SetPosition(NewCoors);
    UpdateRwMatrix();
    UpdateRwFrame();
    CWorld::Add(this);
}

void CObject::TryToFreeUpTempObjects(int32 num)
{
    // Fix from SilentPatch (MIT, by Silent): the vending machine crash after long use. PC frees only temporary objects
    // that aren't on screen, so when the object pool is full and the temporary objects are in view (such as the objects
    // a script leaves behind, which its clean-up makes temporary objects for five and a half hours) it frees none,
    // CObject::Create's second try fails too and returns NULL, and its callers, the scripts' object creation among
    // them, use it without a test. When the first pass (PC's) frees fewer than asked, a second one frees temporary
    // objects in view too
    CObjectPool &pObjPool = CPools::GetObjectPool();

    for (int32 pass = 0; pass < 2 && num > 0; pass++)
    {
        int32 i = pObjPool.GetSize();

        while (i && num > 0)
        {
            i--;
            CObject *pObj = pObjPool.GetSlot(i);
            if (pObj && pObj->ObjectCreatedBy == TEMP_OBJECT && (pass > 0 || !pObj->IsVisible()))
            {
                CWorld::Remove(pObj);
                delete pObj;
                num--;
            }
        }
    }
}

void CObject::DeleteAllTempObjects()
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT)
            {
                CWorld::Remove(pObj);
                delete pObj;
            }
        }
    }
}

void CObject::DeleteAllMissionObjects()
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
            {
                CWorld::Remove(pObj);
                delete pObj;
            }
        }
    }
}

void CObject::DeleteAllTempObjectsInArea(CVector Centre, float Radius)
{
    CObject *pObj;
    CObjectPool &pObjPool = CPools::GetObjectPool();
    int32 nPoolSize = pObjPool.GetSize();
    float DistSqr;

    for (int32 i = 0; i < nPoolSize; i++)
    {
        pObj = pObjPool.GetSlot(i);
        if (pObj)
        {
            if (pObj->ObjectCreatedBy == TEMP_OBJECT)
            {
                DistSqr = (Centre.x - pObj->GetPosition().x) * (Centre.x - pObj->GetPosition().x) +
                          (Centre.y - pObj->GetPosition().y) * (Centre.y - pObj->GetPosition().y) +
                          (Centre.z - pObj->GetPosition().z) * (Centre.z - pObj->GetPosition().z);
                if (DistSqr < Radius * Radius)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
        }
    }
}

float CObject::GetRopeHeight()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return 0.0f;

    return CRopes::aRopes[RopeIndex].m_fWinchHeight;
}

void CObject::SetRopeHeight(float Val)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;

    CRopes::aRopes[RopeIndex].m_fWinchHeight = Val;
}

CPhysical *CObject::GetObjectCarriedWithRope()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return NULL;

    return CRopes::aRopes[RopeIndex].m_pWinchCarriedObject;
}

void CObject::ReleaseObjectCarriedWithRope()
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;

    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
}

void CObject::GrabObjectToCarryWithRope(CPhysical *pTarget)
{
    Int32 RopeIndex = CRopes::FindRope((u_native)this);
    // none when the rope wasn't made (#4427, see CRopes::RegisterRope)
    if (RopeIndex < 0)
        return;

    CRopes::aRopes[RopeIndex].ReleasePickedUpObject();
    CRopes::aRopes[RopeIndex].m_pWinchCarriedObject = pTarget;
    REGREF(pTarget, (CEntity **)&CRopes::aRopes[RopeIndex].m_pWinchCarriedObject);

    CRopes::aRopes[RopeIndex].m_pWinchHookObject->SetPosition(
        CRopes::aRopes[RopeIndex].m_pWinchCarriedObject->GetMatrix() *
        CVector(0.0f, 0.0f, CRopes::FindPickUpHeight(pTarget)));
    CRopes::aRopes[RopeIndex].m_pWinchHookObject->SetUsesCollision(false);
}

void CObject::AddToControlCodeList()
{
    m_pControlListNode = new CPtrNodeDoubleLink(this);
    m_pControlListNode->Add(CWorld::GetObjectsWithControlCodePtrList());
}

void CObject::RemoveFromControlCodeList()
{
    if (m_pControlListNode)
    {
        m_pControlListNode->Remove(CWorld::GetObjectsWithControlCodePtrList());
        delete m_pControlListNode;
        m_pControlListNode = NULL;
    }
}

bool CObject::CanBeUsedToTakeCoverBehind()
{
    if (ObjectCreatedBy == MISSION_OBJECT)
        return false;

    if (GetModelIndex() == miFireHydrant)
        return true;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(GetModelIndex());
    if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetDoesNotProvideCover())
        return false;

    float BoundingBoxHeight = CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z -
                    CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z;

    if (BoundingBoxHeight < COVER_OBJECT_MAX_HEIGHT && BoundingBoxHeight > COVER_OBJECT_MIN_HEIGHT &&
        GetMatrix().zz > 0.9f)
        return true;

    return false;
}

void CObject::ResetDoorAngle()
{
    if (!m_nPhysicalFlags.bDoorPhysics || m_fOriginalAngle <= OBJECT_ANGLE_SET_ABOVE)
        return;

    SetHeading(m_fOriginalAngle);
    SetIsStatic(true);
    m_vecMoveFriction = m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecTurnFriction = m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    UpdateRwMatrix();
    UpdateRwFrame();
}

void CObject::LockDoor()
{
    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = true;
    m_nObjectFlags.bDoorOpenedEnough = false;
    ResetDoorAngle();
}

// Android's declaration and call: the call to the function defined after it holds IsObjectPointerValid until then,
// which is the original's order of the two
bool IsObjectPointerValid_NotInWorld(CObject *pObject);

bool IsObjectPointerValid(CObject *pObject)
{
    if (!IsObjectPointerValid_NotInWorld(pObject))
        return false;

    if (!pObject->m_nFlags.bIsBIGBuilding)
        return pObject->m_listEntryInfo.GetHeadPtr();

    return true;
}

bool IsObjectPointerValid_NotInWorld(CObject *pObject)
{
    return CPools::GetObjectPool().IsValidPtr(pObject);
}
