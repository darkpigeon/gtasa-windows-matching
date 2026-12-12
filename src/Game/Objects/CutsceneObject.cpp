#include "../Animation/AnimBlendClumpData.h"
#include "CutsceneObject.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/KeyGen.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Shadows.h"
#include "../RwStuff/handy.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (850060-850100, #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452), Android's literals too: the full alpha, the smallest time step (0.01f),
// the ground probe's 5 m and the lighting's 0.1f rate

CCutsceneObject::CCutsceneObject()
    : m_vecInitialPos(0.0f, 0.0f, 0.0f),
      m_vecAddPos(0.0f, 0.0f, 0.0f)
{
    ObjectCreatedBy = CUTSCENE_OBJECT;
    // 64-bit: m_boneIndex is half of the union, so clearing it left the other half of m_pFrame as the pool slot's last
    // object had it, and IsAttachedToMatrix() true: SetupCutsceneToStart then didn't place the object, nor PreRender
    // and ProcessControl move it, and cutscene actors and props were missing at random (#5198). PC's 32-bit store
    // clears the whole pointer
    m_pFrame = NULL;
    m_pObj = NULL;
    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);
    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    SetIsStatic(false);
    m_lightingFromCollision = 0.5f;
    SetIsBackfaceCulled(false);
}

CCutsceneObject::~CCutsceneObject()
{
}

static RpAtomic *ForceVehiclePipeOnAtomicCB(RpAtomic *pAtomic, void *data)
{
    CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
    return pAtomic;
}

static void FixCutsceneVehiclePipe(int32 index, RpClump *pClump)
{
    static bool bWantedCsVehiclesHashTabInitialized = false;
    static uint32 WantedCsVehiclesHashTab[NUM_WANTED_CS_VEHICLES];
    // libGTASA's DWARF has the names as this function's third static (CutsceneObject.cpp:101, char *[6]; was
    // aWantedCsVehicles at file scope). As a static here its strings come out after the vtable, as at 868abc
    static char *WantedCsVehiclesHashNames[NUM_WANTED_CS_VEHICLES] = {"cscopcarla92", "cscopcarsf",   "csbravura",
                                                                     "CsFireLa",     "csmothership", "CsVoodoo"};

    if (!bWantedCsVehiclesHashTabInitialized)
    {
        bWantedCsVehiclesHashTabInitialized = true;
        for (int32 i = 0; i < NUM_WANTED_CS_VEHICLES; i++)
            WantedCsVehiclesHashTab[i] = CKeyGen::GetUppercaseKey(WantedCsVehiclesHashNames[i]);
    }

    CClumpModelInfo *pClumpMI = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    for (int32 i = 0; i < NUM_WANTED_CS_VEHICLES; i++)
    {
        if (pClumpMI->GetHashKey() == WantedCsVehiclesHashTab[i])
        {
            RpClumpForAllAtomics(pClump, ForceVehiclePipeOnAtomicCB, NULL);
            return;
        }
    }
}

void CCutsceneObject::SetModelIndex(uint32 index)
{
    CEntity::SetModelIndex(index);

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
    {
        RpAnimBlendClumpInit((RpClump *)m_pRwObject);
        RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetVelocityPtr((float *)&m_vecMoveSpeed);
        RPANIMBLENDCLUMPDATAPTR(m_pRwObject)->SetExtract3dVelocity(true);

        FixCutsceneVehiclePipe(index, (RpClump *)m_pRwObject);
    }

    CModelInfo::GetModelInfo(index)->SetAlpha(255);
}

// Android assigns `CMatrix(m, false)` temporaries here and in PreRender. Written so, cl passes the constructor's eax on to
// operator= (`push eax`), where the original loads the temporary's address again (`lea`): the original's are implicit
// conversions through matrix.h's `CMatrix(RwMatrix *, bool = false)`, whose temporaries cl pushes with `lea`, and the
// first one's destructor runs before SetWasPostponed(false), at the end of its statement
// (docs/symptoms/2026-11-14-0158-an-implicit-conversions-temporary-is-pushed-with-lea.md). Named locals did the same,
// the first only in a block of its own.
void CCutsceneObject::ProcessControl()
{
    if (m_boneIndex && m_pObj && !GetWasPostponed())
    {
        SetWasPostponed(true);
        return;
    }

    CPhysical::ProcessControl();

    if (m_boneIndex)
    {
        if (m_pObj)
        {
            m_pObj->UpdateRpHAnim();
            RpHAnimHierarchy *pHier = GetAnimHierarchyFromClump((RpClump *)m_pObj->GetRwObject());
            GetMatrix() = &RpHAnimHierarchyGetMatrixArray(pHier)[m_boneIndex];
            SetWasPostponed(false);
        }
        else
        {
            GetMatrix() = RwFrameGetLTM(m_pFrame);
        }
    }
    else
    {
        if (CTimer::GetTimeStep() < 0.01f)
            m_vecMoveSpeed /= 0.01f;
        else
            m_vecMoveSpeed /= CTimer::GetTimeStep();

        if (m_nPhysicalFlags.bCoorsFrozenByScript || m_nPhysicalFlags.bDoorPhysics)
        {
            m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        }
        else
        {
            m_vecAddPos += m_vecMoveSpeed * CTimer::GetTimeStep();
            CVector vecCurrent = m_vecInitialPos + m_vecAddPos;
            GetMatrix().tx = vecCurrent.x;
            GetMatrix().ty = vecCurrent.y;
            GetMatrix().tz = vecCurrent.z;
        }
    }
}

void CCutsceneObject::PreRender()
{
    if (m_boneIndex)
    {
        if (m_pObj)
        {
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromClump((RpClump *)m_pObj->GetRwObject());
            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
            GetMatrix() = pMatrix;
        }
        else
        {
            GetMatrix() = RwFrameGetLTM(m_pFrame);
        }

        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            RpClump *pClump = (RpClump *)m_pRwObject;
            if (IsClumpSkinned(pClump))
            {
                RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
                CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
                RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
                pGeom->morphTarget->boundingSphere.center = pAnimBlendClump->GetFrameDataArray()->pStdKeyFrame->t;
            }
        }
    }

    if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        UpdateRpHAnim();

    g_realTimeShadowMan.DoShadowThisFrame(this);

    if (m_pRealTimeShadow == NULL)
    {
        CShadows::StoreShadowForPedObject(this, CTimeCycle::m_fShadowDisplacementX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowDisplacementY[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowFrontX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowFrontY[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue],
                                          CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue]);
    }

    if (GetModelIndex() == 1)
    {
        CPed::ShoulderBoneRotation((RpClump *)m_pRwObject);
        m_nFlags.bDontUpdateHierarchy = true;
    }

    CVector TestCoors = GetPosition();
    CColPoint TestColPoint;
    CEntity *TestEntity;
    bool ReturnValue;

    TestCoors.z += 0.5f;
    ReturnValue = CWorld::ProcessVerticalLine(TestCoors, TestCoors.z - 5.0f, TestColPoint, TestEntity, true, false,
                                              false, false, false, false, NULL);
    if (ReturnValue)
    {
        uint8 lighting = TestColPoint.GetLightingB();
        float fLighting = CColTriangle::CalculateLighting(lighting, 0.5f);
        float fChangeRate = CTimer::GetTimeStep() * 0.1f;
        m_lightingFromCollision = m_lightingFromCollision * (1.0f - fChangeRate) + fChangeRate * fLighting;
    }
}
