// CustomBuildingDNPipeline.h (nvc, nvcClump) and the two inlines that call them come first: the original's layout
// places them. Their copies (5327c0, 5327d0) are the original's first two, ahead of Entity.h's (Placeable.h's
// HasFullTransform)
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Entity.cpp has 88 of their 88 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

// PC-only, with no name anywhere: this file's first two copies (5327c0, 5327d0) are bare jumps to nvc and nvcClump,
// so the original called those through inlines taking the same arguments
// The inlines are written from their copies; their real names, owner, header and which calls went through them
// aren't known (was FAKEMATCH #2870; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on
// #3296)
// real name unknown: named from what it does: an invented inline that calls nvc (was sub_5327C0)
inline void UpdateAtomicDNColours(RpAtomic *pAtomic, RwBool bForce)
{
    nvc(pAtomic, bForce);
}

// real name unknown: named from what it does: an invented inline that calls nvcClump (was sub_5327D0)
inline void UpdateClumpDNColours(RpClump *pClump, RwBool bForce)
{
    nvcClump(pClump, bForce);
}

// Placeable.h and Rect.h ahead of Entity.h: the original's layout places them. Its copy run has Placeable.h's
// HasFullTransform (5327e0), then CRect::Add (5327f0), then ColModel.h's GetBoundOffset (532850), which Entity.h brings
#include "Placeable.h"
#include "../Maths/Rect.h"
#include "Entity.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColModel.h"
#include "../Control/entryexits.h"
#include "../Control/pickups.h"
#include "../Control/replay.h"
#include "../Control/script.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/CustomRoadsignMgr.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/fluff.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/windmodifiers.h"
#include "../Vehicles/WaterLevel.h"
#include "Camera.h"
#include "Clock.h"
#include "Physical.h"
#include "PtrList.h"
#include "World.h"
#include "General.h"
#include "ModelIndices.h"
#include "Timer.h"
#include "../Control/tag.h"
#include "../Control/trafficlights.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#ifdef PLATFORM_PSP
#include "../Peds/copped.h"
#include "Pools.h"
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../Peds/PedAttractor.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/glass.h"
#include "TimeCycle.h"
#include "../Renderer/weather.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Vehicle.h"
#include "../Buildings/Building.h"
#include "Dummy.h"
#include "ModelIds.h"

// RenderWare's UV animation and MatFX plugins
#include <rpuvanim.h>
#include <rpmatfx.h>

CEntity::CEntity()
{
    SetType(ENTITY_TYPE_NOTHING);
    m_info.nStatus = STATUS_ABANDONED;
    m_nFlags.bUsesCollision = false;
    m_nFlags.bCollisionProcessed = false;
    m_nFlags.bIsStatic = false;
    m_nFlags.bHasContacted = false;
    m_nFlags.bIsStuck = false;
    m_nFlags.bIsInSafePosition = false;
    m_nFlags.bWasPostponed = false;
    m_nFlags.bIsVisible = true;
    m_nFlags.bIsBIGBuilding = false;
    m_nFlags.bRenderDamaged = false;
    m_nFlags.bStreamingDontDelete = false;
    m_nFlags.bRemoveFromWorld = false;
    m_nFlags.bHasHitWall = false;
    m_nFlags.bImBeingRendered = false;
    m_nFlags.bDrawLast = false;
    m_nFlags.bDistanceFade = false;
    m_nFlags.bDontCastShadowsOn = false;
    m_nFlags.bOffscreen = false;
    m_nFlags.bIsStaticWaitingForCollision = false;
    m_nFlags.bDontStream = false;
    m_nFlags.bUnderwater = false;
    m_nFlags.bHasPreRenderEffects = false;
    m_nFlags.bIsTempBuilding = false;
    m_nFlags.bDontUpdateHierarchy = false;
    m_nFlags.bHasRoadsignText = false;
    m_nFlags.bDisplayedSuperLowLOD = false;
    m_nFlags.bIsProcObject = false;
    m_nFlags.bBackfaceCulled = true;
    m_nFlags.bLightObject = false;
    m_nFlags.bUnimportantStream = false;
    m_nFlags.bTunnel = false;
    m_nFlags.bTunnelTransition = false;

    m_nScanCode = 0;
    m_nModelIndex = -1;
    m_pRwObject = NULL;
    m_areaCode = 0;
    m_iplIndex = 0;
    RandomSeed = CGeneral::GetRandomNumber();
    pReferences = NULL;
    m_pLastRenderedLink = NULL;
    numLodChildren = 0;
    numLodChildrenRendered = 0;
    m_pLod = NULL;
}

CEntity::~CEntity()
{
    if (m_pLod)
        m_pLod->RemoveLodChild();
    DeleteRwObject();
    ResolveReferences();
}

void CEntity::SetModelIndex(uint32 index)
{
    SetModelIndexNoCreate(index);
    CreateRwObject();
}

void CEntity::SetModelIndexNoCreate(uint32 index)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(index);

    m_nModelIndex = index;

    m_nFlags.bHasPreRenderEffects = HasPreRenderEffects();

    if (pModelInfo->GetDrawLast())
        m_nFlags.bDrawLast = true;

    if (!pModelInfo->GetIsBackFaceCulled())
        m_nFlags.bBackfaceCulled = false;

    if (pModelInfo->AsAtomicModelInfoPtr() && !pModelInfo->AsAtomicModelInfoPtr()->GetIsUpgrade() &&
        pModelInfo->AsAtomicModelInfoPtr()->GetIsTag())
        CTagManager::AddTag(this);
}

float WindTabel[16] = {1.0f, 0.5f, 0.2f, 0.7f, 0.4f, 1.0f, 0.5f, 0.3f, 0.2f, 0.1f, 0.7f, 0.6f, 0.3f, 1.0f, 0.5f, 0.2f};

float BannerWindTabel[32] = {0.0f,  0.3f,  0.6f,  0.85f, 0.99f, 0.97f, 0.65f, 0.15f, -0.1f,  0.0f,  0.35f,
                             0.57f, 0.55f, 0.35f, 0.45f, 0.67f, 0.73f, 0.45f, 0.25f, 0.35f,  0.35f, 0.11f,
                             0.13f, 0.21f, 0.28f, 0.28f, 0.22f, 0.1f,  0.0f,  -0.1f, -0.17f, -0.12f};

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
int32 numBBfailed;
int32 gBuildings;

// Maths.h's RADTODEG: libGTASA's rows 352:79 and 354:51 put both operations of each heading conversion in
// CreateEffects in one column, and its outer brackets are what cl 13 needs: without them it adds the rotations right
// after the fmuls instead of just before each is stored (was `(GetHeading() * 180.0f / PI)`)

void CEntity::CreateEffects()
{
    m_nFlags.bHasRoadsignText = false;

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    const int32 numEffects = pBaseModel->GetNum2dEffects();
    for (int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        switch (pEffect->m_type)
        {
        case ET_PEDQUEUE:
            if (pEffect->attr.q.m_type == QT_TRIGGER_SCRIPT)
                CTheScripts::ScriptsForBrains.RequestAttractorScriptBrainWithThisName(pEffect->attr.q.m_scriptName);
            break;
        case ET_PARTICLE:
        {
            FxSystem_c *fxSysPtr;
            g_fx.CreateEntityFx(this, pEffect->attr.p.m_name, &pEffect->m_posn, GetRwMatrix());
            break;
        }
        case ET_ROADSIGN:
        {
            m_nFlags.bHasRoadsignText = true;

            char *textTabPtr = pEffect->attr.rs.textTabPtr;

            char *pText1 = textTabPtr;
            char *pText2 = textTabPtr + 16;
            char *pText3 = textTabPtr + 32;
            char *pText4 = textTabPtr + 48;

            RpAtomic *rsAtomic = CCustomRoadsignMgr::CreateRoadsignAtomic(
                pEffect->attr.rs.width, pEffect->attr.rs.height,
                C2dEffect::Roadsign_GetNumLinesFromFlags(pEffect->attr.rs.rsFlags), pText1, pText2, pText3, pText4,
                C2dEffect::Roadsign_GetNumLettersFromFlags(pEffect->attr.rs.rsFlags),
                C2dEffect::Roadsign_GetPaletteIDFromFlags(pEffect->attr.rs.rsFlags));

            RwFrame *rsFrame = RpAtomicGetFrame(rsAtomic);

            RwFrameSetIdentity(rsFrame);

            // RV (#3296): libGTASA's axisX/axisY/axisZ are function-local statics (DW_OP_addr, 313-315), but PC builds
            // them on the stack, and `static const RwV3d` gives other bytes (sta, rvn, 2026-11-21)
            const RwV3d axisX = {1.0f, 0.0f, 0.0f};
            const RwV3d axisY = {0.0f, 1.0f, 0.0f};
            const RwV3d axisZ = {0.0f, 0.0f, 1.0f};

            RwFrameRotate(rsFrame, &axisZ, pEffect->attr.rs.rotZ, rwCOMBINEREPLACE);
            RwFrameRotate(rsFrame, &axisX, pEffect->attr.rs.rotX, rwCOMBINEPOSTCONCAT);
            RwFrameRotate(rsFrame, &axisY, pEffect->attr.rs.rotY, rwCOMBINEPOSTCONCAT);

            RwV3d trans;
            trans.x = pEffect->m_posn.x;
            trans.y = pEffect->m_posn.y;
            trans.z = pEffect->m_posn.z;
            RwFrameTranslate(rsFrame, &trans, rwCOMBINEPOSTCONCAT);

            RwFrameUpdateObjects(rsFrame);

            pEffect->attr.rs.m_rsAtomic = rsAtomic;
            break;
        }
        case ET_ENTRYEXIT:
        {
            CEntryExitAttr &ee = pEffect->attr.e;
            CVector posn;
            CVector spawn = CVector(ee.spawnx, ee.spawny, ee.spawnz) + pEffect->m_posn;
            TransformIntoWorldSpace(posn, pEffect->m_posn);
            spawn = TransformIntoWorldSpace(spawn);

            if (ee.extraFlags & (EEFLAG_RANDOMLY_CLOSED >> 8))
            {
                uint32 day = CClock::GetGameClockDays();
                if (ee.openTime > ee.shutTime && CClock::GetGameClockHours() < ee.shutTime)
                    day--;
                CGeneral::SetRandomSeed(day + (s_native)this);
            }

            int32 eeIndex = CEntryExitManager::AddOne(
                posn.x, posn.y, posn.z, ee.prot + RADTODEG(GetHeading()), ee.wx, ee.wy, 0.0f, spawn.x, spawn.y,
                spawn.z, ee.spawnrot + RADTODEG(GetHeading()), ee.areacode, ee.flags + (ee.extraFlags << 8),
                ee.extracol, ee.openTime, ee.shutTime, 0, ee.cTitle);

            if (eeIndex != -1)
            {
                CEntryExit *pEE = CEntryExitManager::GetEntryExit(eeIndex);
                if (pEE->pLink && !(pEE->pLink->flags & EEFLAG_ENABLED))
                    pEE->flags &= ~EEFLAG_ENABLED;
            }
            break;
        }
        case ET_ESCALATOR:
        {
            CVector vCrs1, vCrs2, vCrs3, vCrs4;
            TransformIntoWorldSpace(vCrs1, pEffect->m_posn);
            TransformIntoWorldSpace(
                vCrs2, CVector(pEffect->attr.es.Coors1X, pEffect->attr.es.Coors1Y, pEffect->attr.es.Coors1Z));
            TransformIntoWorldSpace(
                vCrs3, CVector(pEffect->attr.es.Coors2X, pEffect->attr.es.Coors2Y, pEffect->attr.es.Coors2Z));
            TransformIntoWorldSpace(
                vCrs4, CVector(pEffect->attr.es.Coors3X, pEffect->attr.es.Coors3Y, pEffect->attr.es.Coors3Z));
            CEscalators::AddOne(vCrs1, vCrs2, vCrs3, vCrs4, !pEffect->attr.es.bGoingUp, this);
            break;
        }
        case ET_LIGHT:
            m_nFlags.bHasPreRenderEffects = true;
            break;
        }
    }
}

void CEntity::DestroyEffects()
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    const int32 numEffects = pBaseModel->GetNum2dEffects();
    for (int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        if (pEffect->m_type == ET_PEDQUEUE)
        {
            if (pEffect->attr.q.m_type == QT_TRIGGER_SCRIPT)
                CTheScripts::ScriptsForBrains.MarkAttractorScriptBrainWithThisNameAsNoLongerNeeded(
                    pEffect->attr.q.m_scriptName);
        }
        else if (pEffect->m_type == ET_PARTICLE)
        {
            g_fx.DestroyEntityFx(this);
        }
        else if (pEffect->m_type == ET_ROADSIGN)
        {
            RpAtomic *pAtomic = pEffect->attr.rs.m_rsAtomic;
            if (pAtomic)
            {
                DESTROYATOMIC(pAtomic);
                pEffect->attr.rs.m_rsAtomic = NULL;
            }
        }
        else if (pEffect->m_type == ET_ENTRYEXIT)
        {
            CVector posn;
            TransformIntoWorldSpace(posn, pEffect->m_posn);
            int32 eeIndex = CEntryExitManager::FindNearestEntryExit(CVector2D(posn), 1.5f, -1);
            if (eeIndex != -1)
            {
                CEntryExit *pEE = CEntryExitManager::GetEntryExit(eeIndex);
                if (pEE->flags & EEFLAG_IN_USE)
                    pEE->flags |= EEFLAG_DELETE_AFTER_USE;
                else
                    CEntryExitManager::DeleteOne(eeIndex);
            }
        }
    }
}

void CEntity::CreateRwObject()
{
    if (!m_nFlags.bIsVisible)
        return;

    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);

    if (m_nFlags.bRenderDamaged)
    {
        CDamageAtomicModelInfo::SetCreateDamagedVersion(true);
        m_pRwObject = pModel->CreateInstance();
        CDamageAtomicModelInfo::SetCreateDamagedVersion(false);
    }
    else
        m_pRwObject = pModel->CreateInstance();

    if (m_pRwObject)
    {
        if (GetIsTypeBuilding())
            gBuildings++;

        if (HasFullTransform())
            m_pMat->UpdateRwMatrix(&((RwFrame *)m_pRwObject->parent)->modelling);
        else
            m_transform.UpdateRwMatrix(&((RwFrame *)m_pRwObject->parent)->modelling);

        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        {
            if (CTagManager::IsTag(this))
                CTagManager::ResetAlpha(this);
            if (m_pRwObject)
                UpdateAtomicDNColours((RpAtomic *)m_pRwObject, true);
        }
        else if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            if (((CClumpModelInfo *)pModel)->GetIsAnimated())
            {
                if (GetIsTypeObject())
                {
                    if (!((CPhysical *)this)->m_pMovingListNode)
                        ((CPhysical *)this)->AddToMovingList();
                    SetIsStatic(false);
                }
                else
                {
                    CPtrNodeDoubleLink *pMovingListNode = new CPtrNodeDoubleLink(this);
                    pMovingListNode->Add(CWorld::GetMovingEntityPtrList());
                }

                if (m_pLod && m_pLod->m_pRwObject && RwObjectGetType(m_pLod->m_pRwObject) == rpCLUMP)
                {
                    CAnimBlendAssociation *pLodAnim =
                        RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pLod->m_pRwObject);
                    if (pLodAnim)
                    {
                        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject);
                        if (pAnim)
                            pAnim->SetCurrentTime(pLodAnim->GetCurrentTime());
                    }
                }
            }
        }

        pModel->AddRef();

        m_pLastRenderedLink = CStreaming::AddEntity(this);

        CreateEffects();

        RpAtomic *pAtomic;
        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
            pAtomic = (RpAtomic *)m_pRwObject;
        else
            pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);

        if (!CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
            m_nFlags.bLightObject = true;
    }
}

void CEntity::AttachToRwObject(RwObject *pObj, bool bUpdateMatrix)
{
    if (!m_nFlags.bIsVisible)
        return;

    m_pRwObject = pObj;
    if (m_pRwObject)
    {
        if (bUpdateMatrix)
            GetMatrix().UpdateMatrix(&((RwFrame *)m_pRwObject->parent)->modelling);

        // the original tests for rpATOMIC first (cmp al, 1 / je to the end), with nothing to do for it
        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        {
        }
        else if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
            if (pModel->GetIsAnimated())
            {
                if (GetIsTypeObject())
                {
                    if (!((CPhysical *)this)->m_pMovingListNode)
                        ((CPhysical *)this)->AddToMovingList();
                    SetIsStatic(false);
                }
                else
                {
                    CPtrNodeDoubleLink *pMovingListNode = new CPtrNodeDoubleLink(this);
                    pMovingListNode->Add(CWorld::GetMovingEntityPtrList());
                }
            }
        }

        CModelInfo::GetModelInfo(m_nModelIndex)->AddRef();

        m_pLastRenderedLink = CStreaming::AddEntity(this);

        CreateEffects();
    }
}

void CEntity::DetachFromRwObject()
{
    if (m_pRwObject)
    {
        CModelInfo::GetModelInfo(m_nModelIndex)->RemoveRef();

        CStreaming::RemoveEntity(m_pLastRenderedLink);
        m_pLastRenderedLink = NULL;

        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated() &&
            !GetIsTypeObject())
            CWorld::GetMovingEntityPtrList().Remove(this);

        DestroyEffects();
    }
    m_pRwObject = NULL;
}

void CEntity::DeleteRwObject()
{
    if (m_pRwObject)
    {
#ifdef PLATFORM_PSP
        PspProfScope pspProf(PSPPROF_DELETERW);
#endif
        // A memory-safety fix of PC's own code (#4427, found by the sanitizer run): effects made on the entity's own
        // matrix (GetRwMatrix: a car's or helicopter's explosion, a gunshot's flash and smoke) would go on reading it
        // after its frame is freed here, as when a blown-up car is deleted while its explosion still plays
        g_fxMan.DetachFromMatrices(GetRwMatrix(), 1);
        if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        {
            RpAtomic *pAtomic = (RpAtomic *)m_pRwObject;
            RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
            RpAtomicDestroy(pAtomic);
            RwFrameDestroy(pFrame);
        }
        else if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            RpClump *pClump = (RpClump *)m_pRwObject;
            // A memory-safety fix of PC's own code (#4427, found by the sanitizer run): effects attached to one of the
            // clump's bones (a gang member's exhale) would go on reading its matrices after they're freed here
            if (IsClumpSkinned(pClump))
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
                if (pHierarchy)
                    g_fxMan.DetachFromMatrices(RpHAnimHierarchyGetMatrixArray(pHierarchy), pHierarchy->numNodes);
            }
            if (IsClumpSkinned(pClump))
                RpClumpForAllAtomics(pClump, AtomicRemoveAnimFromSkinCB, NULL);
            RpClumpDestroy(pClump);
        }

        m_pRwObject = NULL;
        CModelInfo::GetModelInfo(m_nModelIndex)->RemoveRef();

        CStreaming::RemoveEntity(m_pLastRenderedLink);
        m_pLastRenderedLink = NULL;

        if (GetIsTypeBuilding())
            gBuildings--;

        CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_nModelIndex);
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated() &&
            !GetIsTypeObject())
            CWorld::GetMovingEntityPtrList().Remove(this);

        DestroyEffects();

        RemoveEscalatorsForEntity();
    }
}

CRect CEntity::GetBoundRect() const
{
    CRect rect;
    CVector boundBoxMin = CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMin();
    CVector boundBoxMax = CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMax();
    CVector result;
    float TempBuf;

    TransformIntoWorldSpace(result, boundBoxMin);
    rect.Add(result.x, result.y);
    TransformIntoWorldSpace(result, boundBoxMax);
    rect.Add(result.x, result.y);

    TempBuf = boundBoxMin.x;
    boundBoxMin.x = boundBoxMax.x;
    boundBoxMax.x = TempBuf;

    TransformIntoWorldSpace(result, boundBoxMin);
    rect.Add(result.x, result.y);
    TransformIntoWorldSpace(result, boundBoxMax);
    rect.Add(result.x, result.y);

    return rect;
}

CVector CEntity::GetBoundCentre() const
{
    CVector result;
    TransformIntoWorldSpace(result, CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundOffset());
    return result;
}

void CEntity::GetBoundCentre(CVector &centre) const
{
    TransformIntoWorldSpace(centre, CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundOffset());
}

void CEntity::UpdateRwFrame()
{
    if (m_pRwObject)
        RwFrameUpdateObjects((RwFrame *)rwObjectGetParent(m_pRwObject));
}

#ifdef PLATFORM_PSP
// ---- the PSP's crowd mode (reVC-psp's dca3-optimizations, 73bf788, 21ace34, 01b8b49, 5cbbdab) ----
//
// Posing a ped's skeleton (every bone's keyframes interpolated and blended across its animations, then the bone
// matrices) is the biggest part of a ped's frame. A ped far away, or one in a crowd, is posed every 2nd or 4th frame:
// with more than 16 peds every 2nd within 10 m and every 4th beyond, otherwise every 2nd past 30 m and every 4th past
// 60 m; the frames are spread over the peds by their random seed. On the frames between, the animations' clocks and
// keyframe positions advance (RpAnimBlendClumpUpdateAnimations's advance-only path) and the root's movement is
// extracted as usual, so they walk at the same speed and their next pose is where it should be; the bone matrices of
// the last pose are moved with the ped (PspCrowdRebase), so the game's bone positions (hands, head, feet) follow it.
// Never the player, a ped off-screen (posed only when seen again), or one whose animations were last updated
// off-screen. A ped looking or aiming at something (its IK) only past 20 m, and then at least every 2nd frame: its IK
// turns the torso and head from the frame's keyframes, which a frame advanced only doesn't pose (the IK of those
// frames goes into keyframes the next full update writes again). A ped is rebased once a frame however many times
// it's asked to update its matrices that frame (the IK chains' update asks before CPed::PreRender does): a second
// ask posed it in full from stale keyframes. crowd_mode 0 in psp_settings.txt turns it off.
//
// far_bones (gbPspFarSkeleton): a ped past 30 m has its small bones (fingers, toes, jaw, brows, belly, breasts: 12 of
// SA's 32) only advanced in its full updates, not interpolated and blended, but on every 8th frame; they keep their
// last local pose and move with their parents (each bone's matrix is still worked out), so nothing comes apart.
bool gbPspAnimAdvanceOnly;
bool gbPspFarSkeleton;

namespace {
const int PSP_CROWD_MAX = 256;
RwMatrix pspCrowdLtm[PSP_CROWD_MAX];
uint8 pspCrowdState[PSP_CROWD_MAX];  // 0 none, 1 posed (its LTM kept)
uint32 pspCrowdAdvanced[PSP_CROWD_MAX];  // the frame (CTimer's count + 1) its animations were advanced only
uint32 pspCrowdRebased[PSP_CROWD_MAX];   // the frame its matrices were moved with it
int32 pspCrowdHandle[PSP_CROWD_MAX];  // whose (the pool's handle: a slot used again has another)
uint32 pspCrowdFrame = 0xffffffff;
int32 pspCrowdPeds;

int32 PspCrowdIndex(CEntity *pEntity)
{
    if (!pEntity->GetIsTypePed())
        return -1;
    int32 index = CPools::GetPedPool().GetJustIndex_NoFreeAssert((CPed *)pEntity);
    return index >= 0 && index < PSP_CROWD_MAX ? index : -1;
}

bool PspCrowdSkip(CEntity *pEntity)
{
    if (!pspTune.crowdMode || !pEntity->GetIsTypePed())
        return false;
    CPed *pPed = (CPed *)pEntity;
    if (pPed->IsPlayer())
        return false;
    bool ik = pPed->m_nPedFlags.bIsLooking || pPed->m_nPedFlags.bIsRestoringLook || pPed->m_nPedFlags.bIsAimingGun ||
              pPed->m_nPedFlags.bIsRestoringGun;
    int32 index = PspCrowdIndex(pEntity);
    if (index < 0 || pspCrowdState[index] == 0 ||
        pspCrowdHandle[index] != CPools::GetPedPool().GetIndex((CPed *)pEntity))
        return false;
    if (pspCrowdFrame != CTimer::m_FrameCounter)
    {
        pspCrowdFrame = CTimer::m_FrameCounter;
        pspCrowdPeds = CPools::GetPedPool().GetNoOfUsedSpaces();
    }
    CVector d = pEntity->GetPosition() - TheCamera.GetPosition();
    float dist2 = d.x * d.x + d.y * d.y + d.z * d.z;
    if (ik && dist2 < 20.0f * 20.0f)
        return false;
    uint32 every;
    if (pspCrowdPeds > 16)
        every = dist2 > 10.0f * 10.0f ? 4 : 2;
    else
        every = dist2 > 60.0f * 60.0f ? 4 : dist2 > 30.0f * 30.0f ? 2 : 1;
    if (ik && every == 1)
        every = 2;
    if (every == 1)
        return false;
    return ((CTimer::m_FrameCounter + pEntity->RandomSeed) & (every - 1)) != 0;
}

// a frame the ped wasn't posed: its last pose's bone matrices (the hierarchy's, in world space) moved by how far its
// root moved since; one matrix product a bone instead of the pose
bool PspCrowdRebase(CEntity *pEntity)
{
    int32 index = PspCrowdIndex(pEntity);
    uint32 frame = CTimer::m_FrameCounter + 1;
    if (index < 0 || pspCrowdAdvanced[index] != frame)
        return false;
    if (pspCrowdRebased[index] == frame)
        return true;  // moved already this frame
    pspCrowdRebased[index] = frame;
    RwMatrix *pLtm = RwFrameGetLTM(RpClumpGetFrame((RpClump *)pEntity->m_pRwObject));
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP((RpClump *)pEntity->m_pRwObject);
    // (a hierarchy whose matrices are the root's local space moves with the ped as they are: nothing to do)
    if (pHierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
    {
        pspCrowdLtm[index] = *pLtm;
        return true;
    }
    RwMatrix inverse, delta, moved;
    RwMatrixInvert(&inverse, &pspCrowdLtm[index]);
    RwMatrixMultiply(&delta, &inverse, pLtm);
    RwMatrix *pMatrices = RpHAnimHierarchyGetMatrixArray(pHierarchy);
    for (int32 i = 0; i < pHierarchy->numNodes; i++)
    {
        RwMatrixMultiply(&moved, &pMatrices[i], &delta);
        pMatrices[i] = moved;
    }
    pspCrowdLtm[index] = *pLtm;
    return true;
}

// far_bones: a ped (not the player) past 30 m, posed before (its small bones have had a full update), and not on its
// every 8th frame, when they're brought up to date (a ped that stays far still moves its fingers now and then)
bool PspFarSkeleton(CEntity *pEntity)
{
    if (!pspTune.farBones || !pEntity->GetIsTypePed() || ((CPed *)pEntity)->IsPlayer() ||
        !IsClumpSkinned((RpClump *)pEntity->m_pRwObject))
        return false;
    int32 index = PspCrowdIndex(pEntity);
    if (index < 0 || pspCrowdState[index] == 0 ||
        pspCrowdHandle[index] != CPools::GetPedPool().GetIndex((CPed *)pEntity))
        return false;
    if (((CTimer::m_FrameCounter + pEntity->RandomSeed) & 7) == 0)
        return false;
    CVector d = pEntity->GetPosition() - TheCamera.GetPosition();
    return d.x * d.x + d.y * d.y + d.z * d.z > 30.0f * 30.0f;
}

void PspCrowdPosed(CEntity *pEntity)
{
    int32 index = PspCrowdIndex(pEntity);
    if (index < 0)
        return;
    pspCrowdLtm[index] = *RwFrameGetLTM(RpClumpGetFrame((RpClump *)pEntity->m_pRwObject));
    pspCrowdState[index] = 1;
    pspCrowdHandle[index] = CPools::GetPedPool().GetIndex((CPed *)pEntity);
}
}  // namespace
#endif

void CEntity::UpdateRpHAnim()
{
    if (IsClumpSkinned((RpClump *)m_pRwObject))
    {
#ifdef PLATFORM_PSP
        unsigned int pspT = pspTimeUs();
        if (PspCrowdRebase(this))
        {
            pspCount[PSPCOUNT_REBASED]++;
            pspProf[PSPPROF_POSE] += pspTimeUs() - pspT;
            return;
        }
#endif
        if (!m_nFlags.bDontUpdateHierarchy)
        {
            RpHAnimHierarchyUpdateMatrices(GETANIMHIERARCHYFROMSKINCLUMP((RpClump *)m_pRwObject));
#ifdef PLATFORM_PSP
            PspCrowdPosed(this);
            pspCount[PSPCOUNT_POSED]++;
#endif
        }
#ifdef PLATFORM_PSP
        pspProf[PSPPROF_POSE] += pspTimeUs() - pspT;
#endif
    }
}

void CEntity::UpdateAnim()
{
    m_nFlags.bDontUpdateHierarchy = false;

    if (m_pRwObject)
    {
        if (RwObjectGetType(m_pRwObject) == rpCLUMP)
        {
            if (RpAnimBlendClumpGetFirstAssociation((RpClump *)m_pRwObject))
            {
                if (GetIsTypeObject() && ((CObject *)this)->ObjectCreatedBy == CUTSCENE_OBJECT)
                    RpAnimBlendClumpUpdateAnimations((RpClump *)m_pRwObject, CTimer::GetTimeStepInSecondsNonClipped(),
                                                     true);
                else
                {
                    if (!m_nFlags.bOffscreen)
                        m_nFlags.bOffscreen = !GetIsOnScreen();
#ifdef PLATFORM_PSP
                    if (!m_nFlags.bOffscreen && PspCrowdSkip(this))
                    {
                        gbPspAnimAdvanceOnly = true;
                        RpAnimBlendClumpUpdateAnimations((RpClump *)m_pRwObject, CTimer::GetTimeStepInSeconds(), true);
                        // (false when it ran the full update after all: its keyframes were stale). Advanced only, its
                        // skeleton is rebased, not posed, this frame (UpdateRpHAnim). This was the wrong way round: a
                        // ped advanced only was posed in full from its old keyframes, which saved the blend but not
                        // the pose, and one updated in full was rebased instead of posed
                        if (gbPspAnimAdvanceOnly)
                            pspCrowdAdvanced[PspCrowdIndex(this)] = CTimer::m_FrameCounter + 1;
                        pspCount[gbPspAnimAdvanceOnly ? PSPCOUNT_ANIM_ADVANCED : PSPCOUNT_ANIM_FULL]++;
                        gbPspAnimAdvanceOnly = false;
                        return;
                    }
                    if (GetIsTypePed())
                        pspCount[PSPCOUNT_ANIM_FULL]++;
                    gbPspFarSkeleton = PspFarSkeleton(this);
                    if (gbPspFarSkeleton)
                        pspCount[PSPCOUNT_ANIM_FAR]++;
#endif
                    RpAnimBlendClumpUpdateAnimations((RpClump *)m_pRwObject, CTimer::GetTimeStepInSeconds(),
                                                     !m_nFlags.bOffscreen);
#ifdef PLATFORM_PSP
                    gbPspFarSkeleton = false;
#endif
                }
            }
        }
    }
}

bool CEntity::HasPreRenderEffects()
{
    if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsAnyTree() ||
        ((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsCrane())
        return true;

    if (m_nModelIndex == MI_COLLECTABLE1 || m_nModelIndex == MI_MONEY || m_nModelIndex == MI_CARMINE ||
        m_nModelIndex == MI_NAUTICALMINE || m_nModelIndex == MI_BRIEFCASE || m_nModelIndex == MODEL_MISSILE ||
        m_nModelIndex == MODEL_GRENADE || m_nModelIndex == MODEL_MOLOTOV || m_nModelIndex == MI_BEACHBALL ||
        m_nModelIndex == miMagnocrane5SFS || m_nModelIndex == MI_WRECKING_BALL || m_nModelIndex == MI_CRANE_MAGNET ||
        m_nModelIndex == MI_MINI_MAGNET || m_nModelIndex == MI_CRANE_HARNESS || m_nModelIndex == miBonyrdwindsock ||
        m_nModelIndex == MI_FLARE || CGlass::IsObjectGlass(this) ||
        (GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bIsPickUp) ||
        CTrafficLights::IsMITrafficLight(m_nModelIndex) || m_nModelIndex == miLamppost1 ||
        m_nModelIndex == miLamppost2 || m_nModelIndex == miLamppost3 || m_nModelIndex == miDoublestreetlight1)
        return true;

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    for (Int32 C = 0; C < pBaseModel->GetNum2dEffects(); C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        if (pEffect->m_type == ET_LIGHT)
            return true;
    }

    return false;
}

bool CEntity::DoesNotCollideWithFlyers()
{
    // libGTASA: two one-line `if (...) return true;` tests (rows 995:7 and 996:7, an `if (`'s column as in
    // HasPreRenderEffects' 945:7); the ret's row is the closing brace (more than one return); r15c gives its code
    if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetIsAnyTree())
        return true;
    if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex))->GetDontCollideWithFlyer())
        return true;
    return false;
}

RpMaterial *MaterialUpdateUVAnimCB(RpMaterial *material, void *data)
{
    if (RpMaterialUVAnimExists(material))
    {
        RpMaterialUVAnimAddAnimTime(material, CTimer::GetTimeStepInSeconds());
        RpMaterialUVAnimApplyUpdate(material);
    }
    return material;
}

// The original's frame and out-of-line calls come from reading the camera's right vector through TheCamera.GetMatrix():
// that raises operator*(CVector, float)'s early inline score from 11 to 14, so it stays a call as in the original (rinl,
// #2053). The missile's branch skips a replay's playback (PC only). The flare's Max takes its arithmetic argument in
// brackets, which schedules the corona's `push 1` after the size's fmul as the original does (tiny7).
void CEntity::PreRender()
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    CAtomicModelInfo *pAtomicModel = pBaseModel->AsAtomicModelInfoPtr();

    if (pBaseModel->GetNum2dEffects())
        ProcessLightsForEntity();

    if (!pBaseModel->GetHasBeenPreRendered())
    {
        pBaseModel->SetHasBeenPreRendered(true);

        if (pAtomicModel)
        {
            RpAtomic *pAtomic = pAtomicModel->GetAtomic();
            if (pAtomic && RpMatFXAtomicQueryEffects(pAtomic))
            {
                RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
                if (pGeom)
                    RpGeometryForAllMaterials(pGeom, MaterialUpdateUVAnimCB, NULL);
            }
        }

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC adds
        // MI_ALPHA_FADE_IN_STEP (16) to a newly streamed model's alpha each frame, so a building's or tree's
        // high-detail model fades in over its LOD in 0.64 s at 25 fps and in 0.05 s at 300 fps, where it pops in.
        // Here the step is taken once for every 40 ms of the game clock the frame starts (PC's 25 fps frame), so at
        // 25 fps, where every frame starts one, nothing changes. IncreaseAlpha's arithmetic, its steps at once. None
        // when the game clock went back (a replay's start sets it to the recording's first frame): a negative count
        // took the alpha below 0, whose uint8 conversion is undefined (UBSan, #4427)
        // Written out, not CTimer::GetStepsElapsed: across the clock's wrap (and when it goes back) this difference is
        // negative and the frame takes no step, where GetStepsElapsed counts the wrap's steps (docs/timers.md)
#if defined(PLATFORM_PSP)
        if (pBaseModel->GetAlpha() < MI_ALPHA_OPAQUE)
        {
            int32 FadeSteps = MAX(0, (int32)(CTimer::GetTimeInMilliseconds() / MI_ALPHA_FADE_IN_FRAME_MS -
                                             CTimer::GetPreviousTimeInMilliseconds() / MI_ALPHA_FADE_IN_FRAME_MS));
            pBaseModel->SetAlpha(
                (uint8)CMaths::Min(MI_ALPHA_OPAQUE, pBaseModel->GetAlpha() + MI_ALPHA_FADE_IN_STEP * FadeSteps));
        }
#else
        int32 FadeSteps = MAX(0, (int32)(CTimer::GetTimeInMilliseconds() / MI_ALPHA_FADE_IN_FRAME_MS -
                                         CTimer::GetPreviousTimeInMilliseconds() / MI_ALPHA_FADE_IN_FRAME_MS));
        pBaseModel->SetAlpha(
            (uint8)CMaths::Min(MI_ALPHA_OPAQUE, pBaseModel->GetAlpha() + MI_ALPHA_FADE_IN_STEP * FadeSteps));
#endif

        if (pAtomicModel)
            UpdateAtomicDNColours(pAtomicModel->GetAtomic(), false);
        else if (pBaseModel->GetModelType() == MI_TYPE_CLUMP)
            UpdateClumpDNColours((RpClump *)pBaseModel->GetRwObject(), false);
    }

    if (!m_nFlags.bHasPreRenderEffects)
        return;

    if (pAtomicModel && pAtomicModel->GetIsAnyTree() &&
        !(GetIsTypeObject() && ((CObject *)this)->m_nObjectFlags.bHasExploded))
    {
#if defined(PLATFORM_PSP)
        float dx = TheCamera.GetPosition().x - GetPosition().x;
        float dy = TheCamera.GetPosition().y - GetPosition().y;
        float distSqr = dx * dx + dy * dy;
        if (distSqr < CObject::fDistToNearestTree * CObject::fDistToNearestTree)
            CObject::fDistToNearestTree = CMaths::Sqrt(distSqr);
        // Only sway nearby trees (< 45 m) and stagger at 15 Hz so distant trees don't thrash sinf + UpdateRwFrame
        if (distSqr < 45.0f * 45.0f && (((CTimer::m_FrameCounter + RandomSeed) & 1) == 0))
            ModifyMatrixForTreeInWind();
#else
        float Distance =
            CMaths::Sqrt((TheCamera.GetPosition().x - GetPosition().x) * (TheCamera.GetPosition().x - GetPosition().x) +
                         (TheCamera.GetPosition().y - GetPosition().y) * (TheCamera.GetPosition().y - GetPosition().y));
        CObject::fDistToNearestTree = MIN(CObject::fDistToNearestTree, Distance);
        ModifyMatrixForTreeInWind();
#endif
    }

    switch (GetType())
    {
    case ENTITY_TYPE_BUILDING:
        if (pAtomicModel && pAtomicModel->GetIsCrane())
            ModifyMatrixForCrane();
        break;

    case ENTITY_TYPE_OBJECT:
        if (m_nModelIndex == MI_COLLECTABLE1)
        {
            CPickups::DoCollectableEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else if (m_nModelIndex == MI_MONEY)
        {
            CPickups::DoMoneyEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else if (m_nModelIndex == MI_CARMINE || m_nModelIndex == MI_NAUTICALMINE || m_nModelIndex == MI_BRIEFCASE)
        {
            if (((CObject *)this)->m_nObjectFlags.bIsPickUp)
            {
                CPickups::DoMineEffects(this);
                UpdateRwMatrix();
                UpdateRwFrame();
            }
        }
        else if (m_nModelIndex == MODEL_MISSILE)  // the missile
        {
            // PC only: nothing during a replay's playback
            if (CReplay::Mode != REPLAY_MODE_PLAYBACK)
            {
                CVector TempCoors = GetPosition();
                float I = (CGeneral::GetRandomNumber() & 15) * 0.0625f;
                CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &TempCoors, 8.0f, 0.0f,
                                                  0.0f, -8.0f, 255, I * 200.0f, I * 160.0f, I * 120.0f, 20.0f, false,
                                                  1.0f, NULL, false);
                CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, TempCoors, CVector(0.0f, 0.0f, 0.0f), 8.0f, I,
                                       I * 0.8f, I * 0.6f, CPointLights::FOGEFF_OFF, true, NULL);
                CCoronas::RegisterCorona((s_native)this, NULL, I * 255.0f, I * 220.0f, I * 190.0f, 255, TempCoors,
                                         I * 6.0f, 300.0f, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR],
                                         CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                         CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                         CORONA_DEFAULT_FADE_SPEED, false, false);
            }
        }
        else if (m_nModelIndex == MI_FLARE)
        {
            CVector TempCoors = GetPosition();
            float I = CMaths::Max(((CGeneral::GetRandomNumber() & 15) * 0.0625f), 0.5f);
            CShadows::StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &TempCoors, 8.0f, 0.0f, 0.0f,
                                              -8.0f, 255, I * 200.0f, I * 200.0f, I * 200.0f, 20.0f, false, 1.0f, NULL,
                                              false);
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, TempCoors, CVector(0.0f, 0.0f, 0.0f), 32.0f, I, I,
                                   I, CPointLights::FOGEFF_OFF, true, NULL);
            CCoronas::RegisterCorona((s_native)this, NULL, I * 255.0f, I * 255.0f, I * 255.0f, 255, TempCoors, I * 6.0f,
                                     300.0f, gpCoronaTexture[CCoronas::CORONATYPE_SHINYSTAR], CCoronas::FLARETYPE_NONE,
                                     CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_OFF, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
        }
        else if (CGlass::IsObjectGlass(this))
        {
            PreRenderForGlassWindow();
        }
        else if (((CObject *)this)->m_nObjectFlags.bIsPickUp)
        {
            CPickups::DoPickUpEffects(this);
            UpdateRwMatrix();
            UpdateRwFrame();
        }
        else
        {
            if (m_nModelIndex == MODEL_GRENADE)  // the grenade
            {
                CVector PointLeft, PointRight;
                PointLeft = GetPosition() - TheCamera.GetMatrix().GetRight() * 0.07f;
                PointRight = GetPosition() + TheCamera.GetMatrix().GetRight() * 0.07f;
                if (((CPhysical *)this)->m_vecMoveSpeed.Magnitude2D() > 0.03f)
                    CMotionBlurStreaks::RegisterStreak((s_native)this, 100, 100, 100, 255, PointLeft, PointRight);
            }
            else if (m_nModelIndex == MODEL_MOLOTOV)  // the molotov
            {
                CVector PointLeft, PointRight;
                PointLeft = GetPosition() - TheCamera.GetMatrix().GetRight() * 0.07f;
                PointRight = GetPosition() + TheCamera.GetMatrix().GetRight() * 0.07f;
                if (((CPhysical *)this)->m_vecMoveSpeed.Magnitude2D() > 0.03f)
                {
                    bool8 doStreak = true;
                    float waterLevel;
                    if (CWaterLevel::GetWaterLevelNoWaves(GetPosition().x, GetPosition().y, GetPosition().z,
                                                          &waterLevel, NULL, NULL))
                    {
                        if (GetPosition().z <= waterLevel)
                            doStreak = false;
                    }
                    if (doStreak)
                        CMotionBlurStreaks::RegisterStreak((s_native)this, 255, 160, 100, 255, PointLeft, PointRight);
                }
            }
            else if (m_nModelIndex == MI_BEACHBALL)
            {
                if ((TheCamera.GetPosition() - GetPosition()).Magnitude() < 50.0f)
                {
                    CVector Temp = GetPosition();
                    CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &Temp, 0.4f, 0.0f, 0.0f, -0.4f,
                                                      CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(),
                                                      CTimeCycle::GetShadowStrength(), CTimeCycle::GetShadowStrength(),
                                                      20.0f, false, 1.0f, NULL, false);
                }
            }
            else if (m_nModelIndex == miMagnocrane5SFS || m_nModelIndex == MI_WRECKING_BALL ||
                     m_nModelIndex == MI_CRANE_MAGNET || m_nModelIndex == MI_MINI_MAGNET ||
                     m_nModelIndex == MI_CRANE_HARNESS)
            {
                if ((TheCamera.GetPosition() - GetPosition()).Magnitude() < 110.0f)
                {
                    CVector Temp = GetPosition();
                    CShadows::StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &Temp, 2.0f, 0.0f, 0.0f, -2.0f,
                                                      128, 128, 128, 128, 50.0f, false, 1.0f, NULL, false);
                }
            }
            else if (m_nModelIndex == miBonyrdwindsock)
            {
                BuildWindSockMatrix();
            }
        }
        // fall through: objects can be traffic lights and street lights too

    case ENTITY_TYPE_DUMMY:
        if (m_nModelIndex == MI_TRAFFICLIGHTS)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 2.957f, 0.147f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_VERTICAL)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_MIAMI)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 4.81f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_TWOVERTICAL)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 7.503f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_3)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_4 || m_nModelIndex == MI_TRAFFICLIGHTS_GAY)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_5)
        {
            CTrafficLights::DisplayActualLight(this);
        }
        else if (m_nModelIndex == miLamppost1)
        {
            CShadows::StoreShadowForPole(this, 0.744f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == miLamppost2)
        {
            CShadows::StoreShadowForPole(this, 0.043f, 0.0f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == miLamppost3)
        {
            CShadows::StoreShadowForPole(this, 1.143f, 0.145f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == miDoublestreetlight1)
        {
            CShadows::StoreShadowForPole(this, 0.0f, -0.048f, 0.0f, 16.0f, 0.4f, 0);
        }
        else if (m_nModelIndex == MI_TRAFFICLIGHTS_VEGAS)
        {
            CTrafficLights::DisplayActualLight(this);
            CShadows::StoreShadowForPole(this, 7.5f, 0.2f, 0.0f, 16.0f, 0.4f, 0);
        }
        break;
    }
}

void CEntity::BuildWindSockMatrix()
{
    CVector Forward = CWeather::WindDir;
    Forward.x += 0.01f;
    Forward.y += 0.01f;
    Forward.z = -0.1f;
    Forward = -Forward;

    Forward.Normalise();

    CVector Side;
    Side = CrossProduct(CVector(0.0f, 0.0f, 1.0f), Forward);
    Side.Normalise();
    CVector Up;
    Up = CrossProduct(Forward, Side);

    GetMatrix().xx = Side.x;
    GetMatrix().yx = Side.y;
    GetMatrix().zx = Side.z;
    GetMatrix().xy = Forward.x;
    GetMatrix().yy = Forward.y;
    GetMatrix().zy = Forward.z;
    GetMatrix().xz = Up.x;
    GetMatrix().yz = Up.y;
    GetMatrix().zz = Up.z;

    UpdateRwMatrix();
    UpdateRwFrame();
}

void CEntity::RenderEffects()
{
    if (m_nFlags.bHasRoadsignText)
    {
        CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
        const int32 numEffects = pBaseModel->GetNum2dEffects();
        if (numEffects > 0)
        {
            for (int32 i = 0; i < numEffects; i++)
            {
                C2dEffect *pEffect = pBaseModel->Get2dEffect(i);
                if (pEffect->m_type == ET_ROADSIGN)
                    CCustomRoadsignMgr::RenderRoadsignAtomic(pEffect->attr.rs.m_rsAtomic, TheCamera.GetPosition());
            }
        }
    }
}

void CEntity::Render()
{
    if (!m_pRwObject)
        return;

    if (RwObjectGetType(m_pRwObject) == rpATOMIC)
    {
        if (CTagManager::IsTag(this))
        {
            CTagManager::RenderTagForPC((RpAtomic *)m_pRwObject);
            return;
        }
    }

    uint32 currAlphaRef = 0;
    if (GetModelIndex() == MI_JELLYFISH || GetModelIndex() == MI_JELLYFISH01)
    {
        RwRenderStateGet(rwRENDERSTATEALPHATESTFUNCTIONREF, &currAlphaRef);
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    }

    m_nFlags.bImBeingRendered = true;
    if (RwObjectGetType(m_pRwObject) == rpATOMIC)
        RpAtomicRender((RpAtomic *)m_pRwObject);
    else
        RpClumpRender((RpClump *)m_pRwObject);

    CStreaming::RenderEntity(m_pLastRenderedLink);

    RenderEffects();

    if (GetModelIndex() == MI_JELLYFISH || GetModelIndex() == MI_JELLYFISH01)
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)currAlphaRef);

    m_nFlags.bImBeingRendered = false;
}

bool CEntity::GetIsTouching(CEntity *pEntity) const
{
    CVector vecCentreA;
    GetBoundCentre(vecCentreA);
    CVector vecCentreB;
    pEntity->GetBoundCentre(vecCentreB);
    float radius = GetBoundRadius() + pEntity->GetBoundRadius();
    return (vecCentreA - vecCentreB).MagnitudeSqr() < radius * radius;
}

bool CEntity::GetIsTouching(const CVector &centre, float radius) const
{
    CVector vecCentreB;
    GetBoundCentre(vecCentreB);
    radius += GetBoundRadius();
    vecCentreB -= centre;
    return vecCentreB.MagnitudeSqr() < radius * radius;
}

bool CEntity::IsVisible()
{
    if (m_pRwObject && m_nFlags.bIsVisible)
        return GetIsOnScreen();
    return false;
}

bool CEntity::GetIsOnScreen()
{
    CVector centre;
    GetBoundCentre(centre);
    return TheCamera.IsSphereVisible(centre, GetBoundRadius());
}

bool CEntity::GetIsBoundingBoxOnScreen()
{
    const int32 NUM_REJECTION_PLANES = 2;

    CVector entitySpaceNormals[NUM_REJECTION_PLANES];
    CVector nearestCorner;
    CVector bbExtents[2] = {CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMin(),
                            CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundBoxMax()};

    if (HasFullTransform())
    {
        CMatrix matInv;
        Invert(*m_pMat, matInv);
        TransformVectors(entitySpaceNormals, NUM_REJECTION_PLANES, matInv, TheCamera.m_vecFrustumWorldNormals);
    }
    else
    {
        CSimpleTransform tInv;
        tInv.Invert(m_transform);
        TransformVectors(entitySpaceNormals, NUM_REJECTION_PLANES, tInv, TheCamera.m_vecFrustumWorldNormals);
    }

    for (int32 i = 0; i < NUM_REJECTION_PLANES; i++)
    {
        CVector &normal = entitySpaceNormals[i];
        // the index is the normal's sign bit, read from its bits
        nearestCorner.x = bbExtents[*(uint32 *)&normal.x >> 31].x;
        nearestCorner.y = bbExtents[*(uint32 *)&normal.y >> 31].y;
        nearestCorner.z = bbExtents[*(uint32 *)&normal.z >> 31].z;

        nearestCorner = TransformIntoWorldSpace(nearestCorner);

        if (DotProduct(TheCamera.GetFrustumWorldNormals()[i], nearestCorner) > TheCamera.GetFrustumPlaneOffsets()[i])
        {
            if (!TheCamera.m_bMirrorActive || DotProduct(TheCamera.GetFrustumWorldNormals_Mirror()[i], nearestCorner) >
                                                  TheCamera.GetFrustumPlaneOffsets_Mirror()[i])
            {
                numBBfailed++;
                return false;
            }
        }
    }
    return true;
}

void CEntity::Add()
{
    CRect rect = GetBoundRect();
    Add(rect);
}

void CEntity::Add(const CRect &unclippedRect)
{
    CRect clippedRect = unclippedRect;

    if (clippedRect.left < -WORLD_HALF_SIZE)
        clippedRect.left = -WORLD_HALF_SIZE;
    if (clippedRect.right >= WORLD_HALF_SIZE)
        clippedRect.right = WORLD_HALF_SIZE - 1.0f;
    if (clippedRect.bottom < -WORLD_HALF_SIZE)
        clippedRect.bottom = -WORLD_HALF_SIZE;
    if (clippedRect.top > WORLD_HALF_SIZE)
        clippedRect.top = WORLD_HALF_SIZE - 1.0f;

    if (m_nFlags.bIsBIGBuilding)
    {
        int32 nLeft = WORLD_TO_LOD_SECTOR(clippedRect.left);
        int32 nBottom = WORLD_TO_LOD_SECTOR(clippedRect.bottom);
        int32 nRight = WORLD_TO_LOD_SECTOR(clippedRect.right);
        int32 nTop = WORLD_TO_LOD_SECTOR(clippedRect.top);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListSingleLink &list = CWorld::GetLodPtrList(x, y);
                list.Add(this);
            }
        }
    }
    else
    {
        int32 nLeft = SECTOR_FROM_COORD(clippedRect.left);
        int32 nBottom = SECTOR_FROM_COORD(clippedRect.bottom);
        int32 nRight = SECTOR_FROM_COORD(clippedRect.right);
        int32 nTop = SECTOR_FROM_COORD(clippedRect.top);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListDoubleLink *pList;
                CPtrListSingleLink *pList2;  // libGTASA's DWARF has the building list in a local of its own

                switch (m_info.nType)
                {
                case ENTITY_TYPE_BUILDING:
                    pList2 = &CWorld::GetSector(x, y).GetOverlapBuildingPtrList();
                    pList2->Add(this);
                    continue;
                case ENTITY_TYPE_VEHICLE:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapVehiclePtrList();
                    break;
                case ENTITY_TYPE_PED:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapPedPtrList();
                    break;
                case ENTITY_TYPE_OBJECT:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList();
                    break;
                case ENTITY_TYPE_DUMMY:
                    pList = &CWorld::GetSector(x, y).GetOverlapDummyPtrList();
                    break;
                }

                pList->Add(this);
            }
        }
    }
}

void CEntity::Remove()
{
    CRect unclippedRect = GetBoundRect();
    CRect clippedRect = unclippedRect;

    if (clippedRect.left < -WORLD_HALF_SIZE)
        clippedRect.left = -WORLD_HALF_SIZE;
    if (clippedRect.right >= WORLD_HALF_SIZE)
        clippedRect.right = WORLD_HALF_SIZE - 1.0f;
    if (clippedRect.bottom < -WORLD_HALF_SIZE)
        clippedRect.bottom = -WORLD_HALF_SIZE;
    if (clippedRect.top > WORLD_HALF_SIZE)
        clippedRect.top = WORLD_HALF_SIZE - 1.0f;

    if (m_nFlags.bIsBIGBuilding)
    {
        int32 nLeft = WORLD_TO_LOD_SECTOR(clippedRect.left);
        int32 nBottom = WORLD_TO_LOD_SECTOR(clippedRect.bottom);
        int32 nRight = WORLD_TO_LOD_SECTOR(clippedRect.right);
        int32 nTop = WORLD_TO_LOD_SECTOR(clippedRect.top);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListSingleLink &list = CWorld::GetLodPtrList(x, y);
                list.Remove(this);
            }
        }
    }
    else
    {
        int32 nLeft = SECTOR_FROM_COORD(clippedRect.left);
        int32 nBottom = SECTOR_FROM_COORD(clippedRect.bottom);
        int32 nRight = SECTOR_FROM_COORD(clippedRect.right);
        int32 nTop = SECTOR_FROM_COORD(clippedRect.top);

        for (int32 y = nBottom; y <= nTop; y++)
        {
            for (int32 x = nLeft; x <= nRight; x++)
            {
                CPtrListDoubleLink *pList;
                CPtrListSingleLink *pList2;  // libGTASA's DWARF has the building list in a local of its own

                switch (m_info.nType)
                {
                case ENTITY_TYPE_BUILDING:
                    pList2 = &CWorld::GetSector(x, y).GetOverlapBuildingPtrList();
                    pList2->Remove(this);
                    continue;
                case ENTITY_TYPE_VEHICLE:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapVehiclePtrList();
                    break;
                case ENTITY_TYPE_PED:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapPedPtrList();
                    break;
                case ENTITY_TYPE_OBJECT:
                    pList = &CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList();
                    break;
                case ENTITY_TYPE_DUMMY:
                    pList = &CWorld::GetSector(x, y).GetOverlapDummyPtrList();
                    break;
                }

                pList->Remove(this);
            }
        }
    }
}

bool CEntity::LivesInThisNonOverlapSector(Int32 x, Int32 y)
{
    CRect rect = GetBoundRect();

    int32 nLeft = SECTOR_FROM_COORD(rect.left);
    int32 nBottom = SECTOR_FROM_COORD(rect.bottom);
    int32 nRight = SECTOR_FROM_COORD(rect.right);
    int32 nTop = SECTOR_FROM_COORD(rect.top);

    // the macro's bracket round each midpoint is what cl needs (57 bytes off without)
    int32 nMiddleX = SECTOR_FROM_COORD((rect.left + rect.right) * 0.5f);
    int32 nMiddleY = SECTOR_FROM_COORD((rect.bottom + rect.top) * 0.5f);

    return x == nMiddleX && y == nMiddleY;
}

float CEntity::GetDistanceFromCentreOfMassToBaseOfModel()
{
    float LowestZ;

    CColModel &ColMod = GetColModel();
    LowestZ = ColMod.GetBoundBoxMin().z;
    return -LowestZ;
}

void CEntity::SetupBigBuilding()
{
    SetUsesCollision(false);
    m_nFlags.bIsBIGBuilding = true;
    m_nFlags.bDontCastShadowsOn = true;
    CModelInfo::GetModelInfo(m_nModelIndex)->SetIsLod(true);
}

// PC masks the table index with & 15 as well (and ecx, 0Fh), where Android has only the shift
void CEntity::ModifyMatrixForTreeInWind()
{
    if (TIMER_NOT_PAUSED)
    {
        RwMatrix *pRwMatrix = GetRwMatrix();
        if (!pRwMatrix)
            return;

        if (CWeather::Wind < 0.5f)
        {
            if (CWeather::Wind < 0.2f)
                pRwMatrix->at.x =
                    CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (s_native)this) & 4095) * (6.28f / 4096.0f)) * 0.005f;
            else
                pRwMatrix->at.x =
                    CMaths::Sin(((CTimer::GetTimeInMilliseconds() + (s_native)this) & 4095) * (6.28f / 4096.0f)) * 0.008f;
        }
        else
        {
            uint32 TabelEntry65536 = ((CTimer::GetTimeInMilliseconds() << 3) + RandomSeed) & 0xFFFF;
            uint32 TabelEntry16 = (TabelEntry65536 >> 12) & 15;

            float Inter = (TabelEntry65536 & 4095) / 4096.0f;
            float WindValue =
                1.0f + (1.0f - Inter) * WindTabel[TabelEntry16] + Inter * WindTabel[(TabelEntry16 + 1) & 15];

            pRwMatrix->at.x = WindValue * 0.015f * CWeather::Wind;
        }

        if (((CAtomicModelInfo *)CModelInfo::GetModelInfo(GetModelIndex()))->GetIsPalmTree())
            pRwMatrix->at.x += CWeather::Wind * 0.03f;

        pRwMatrix->at.y = pRwMatrix->at.x;

        pRwMatrix->at.x *= CWeather::WindDir.x;
        pRwMatrix->at.y *= CWeather::WindDir.y;

        CWindModifiers::FindWindModifier(GetPosition(), &pRwMatrix->at.x, &pRwMatrix->at.y);

        UpdateRwFrame();
    }
}

void CEntity::ModifyMatrixForCrane()
{
    if (TIMER_NOT_PAUSED)
    {
        RwMatrix *pRwMatrix = GetRwMatrix();
        if (pRwMatrix)
        {
            CMatrix CraneMat(GetRwMatrix(), false);
            CraneMat.SetRotateZOnly((CTimer::GetTimeInMilliseconds() & 1023) * 0.0061328127f);
            CraneMat.UpdateRW();
            UpdateRwFrame();
        }
    }
}

void CEntity::ModifyMatrixForBannerInWind()
{
    float WindAmplitude, ZMult;
    float Inter, WindValue;
    UInt16 TabelEntry65536, TabelEntry32;
    UInt16 OffsetVal;

    if (TIMER_NOT_PAUSED)
    {
        OffsetVal = GetPosition().x + GetPosition().y;
        TabelEntry65536 = (OffsetVal << 10) + (CTimer::GetTimeInMilliseconds() << 4);
        TabelEntry32 = TabelEntry65536 >> 11;
        Inter = (TabelEntry65536 & 2047) / 2048.0f;
        WindValue = BannerWindTabel[TabelEntry32] * (1.0f - Inter) + BannerWindTabel[(TabelEntry32 + 1) & 31] * Inter;

        if (CWeather::Wind < 0.1f)
            WindAmplitude = 0.2f;
        else if (CWeather::Wind < 0.8f)
            WindAmplitude = 0.43f;
        else
            WindAmplitude = 0.66f;

        ZMult = WindAmplitude * WindValue;

        WindValue = CMaths::Sqrt(1.0f - ZMult * ZMult);

        CVector TempRight = CrossProduct(GetMatrix().GetForward(), GetMatrix().GetUp());
        TempRight.z = 0.0f;
        TempRight.Normalise();
        CVector TempUp = TempRight * ZMult;
        TempUp.z = WindValue;
        TempRight = CrossProduct(GetMatrix().GetForward(), TempUp);

        GetMatrix().xx = TempRight.x;
        GetMatrix().yx = TempRight.y;
        GetMatrix().zx = TempRight.z;

        GetMatrix().xz = TempUp.x;
        GetMatrix().yz = TempUp.y;
        GetMatrix().zz = TempUp.z;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

void CEntity::PreRenderForGlassWindow()
{
    if (!CGlass::GlassObjectKeepsOwnModel(this))
    {
        CGlass::AskForObjectToBeRenderedInGlass(this);
        m_nFlags.bIsVisible = false;
    }
}

static RpMaterial *SetCompAlphaCB(RpMaterial *pMaterial, void *pData)
{
    pMaterial->color.alpha = (RwUInt8)(s_native)pData;
    return pMaterial;
}

static RpAtomic *SetAtomicAlpha(RpAtomic *pAtomic, void *data)
{
    int32 nAlpha = (int32)(s_native)data;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    uint32 flags = RpGeometryGetFlags(pGeom);
    RpGeometrySetFlags(pGeom, flags | rpGEOMETRYMODULATEMATERIALCOLOR);
    RpGeometryForAllMaterials(pGeom, SetCompAlphaCB, (void *)nAlpha);
    return pAtomic;
}

void CEntity::SetRwObjectAlpha(int32 nAlpha)
{
    RwObject *pRwObject = m_pRwObject;
    if (pRwObject)
    {
        switch (RwObjectGetType(pRwObject))
        {
        case rpATOMIC:
            SetAtomicAlpha((RpAtomic *)pRwObject, (void *)nAlpha);
            break;
        case rpCLUMP:
            RpClumpForAllAtomics((RpClump *)pRwObject, SetAtomicAlpha, (void *)nAlpha);
            break;
        }
    }
}

bool IsEntityPointerValid(CEntity *pEntity)
{
    if (pEntity == NULL)
        return false;

    switch (pEntity->GetType())
    {
    case ENTITY_TYPE_BUILDING:
        return IsBuildingPointerValid((CBuilding *)pEntity);
    case ENTITY_TYPE_VEHICLE:
        return IsVehiclePointerValid((CVehicle *)pEntity);
    case ENTITY_TYPE_PED:
        return IsPedPointerValid((CPed *)pEntity);
    case ENTITY_TYPE_OBJECT:
        return IsObjectPointerValid((CObject *)pEntity);
    case ENTITY_TYPE_DUMMY:
        return IsDummyPointerValid((CDummy *)pEntity);
    case ENTITY_TYPE_NOTINPOOLS:
        return true;
    // a case of its own, as the original's jump table starts at 0 (Android leaves it to the default)
    case ENTITY_TYPE_NOTHING:
        return false;
    default:
        return false;
    }
}

// libGTASA's rows give two ifs and two returns: the type test on 2200, the special col model's test on 2202, the
// first return on 2207 and the second on 2211, with both epilogues on the closing brace (2212:1, where one return
// puts it at the return's column). An r15c splice of this text into Android's file reproduces that; Android's
// ternary puts everything on one line, and one `&&` test puts both compares on one line
CColModel &CEntity::GetColModel()
{
    if (m_info.nType == ENTITY_TYPE_VEHICLE)
    {
        if (((CVehicle *)this)->m_nSpecialColModel > -1)
        {
            return CVehicle::m_aSpecialColModel[((CVehicle *)this)->m_nSpecialColModel];
        }
    }

    return CModelInfo::GetColModel(m_nModelIndex);
}

CVector CEntity::FindTriggerPointCoors(Int32 ArgIndex)
{
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);

    Int32 numEffects = pBaseModel->GetNum2dEffects();

    for (Int32 C = 0; C < numEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);
        if (pEffect->m_type == ET_TRIGGERPOINT && pEffect->attr.t.Index == ArgIndex)
            return GetMatrix() * pEffect->m_posn;
    }

    return CVector(0.0f, 0.0f, 0.0f);
}

void CEntity::CalculateBBProjection(CVector *pPoint1, CVector *pPoint2, CVector *pPoint3, CVector *pPoint4)
{
    float LengthXProj = CMaths::Sqrt(GetMatrix().xx * GetMatrix().xx + GetMatrix().yx * GetMatrix().yx);
    float LengthYProj = CMaths::Sqrt(GetMatrix().xy * GetMatrix().xy + GetMatrix().yy * GetMatrix().yy);
    float LengthZProj = CMaths::Sqrt(GetMatrix().xz * GetMatrix().xz + GetMatrix().yz * GetMatrix().yz);

    float SizeBBX = MAX(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x,
                        -CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x);
    float SizeBBY = MAX(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y,
                        -CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y);
    float SizeBBZ = MAX(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z,
                        -CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z);

    float TotalSizeX = LengthXProj * SizeBBX * 2.0f;
    float TotalSizeY = LengthYProj * SizeBBY * 2.0f;
    float TotalSizeZ = LengthZProj * SizeBBZ * 2.0f;

    // The declaration order on each line sets the order of the merge block's phis, and so Reassociate's rank for
    // OffsetLength: declared before its parts, the MainVec.x * OffsetLength product below comes out commuted. The DWARF
    // only gives the lines; parts first on both is one of the orders that match
    float OffsetLength1, OffsetLength2, OffsetLength;
    float OffsetWidth1, OffsetWidth2, OffsetWidth;
    CVector MainVec, MainVecPerp;
    CVector HigherPoint, LowerPoint;

    if (TotalSizeX > TotalSizeY && TotalSizeX > TotalSizeZ)
    {
        MainVec = CVector(GetMatrix().xx, GetMatrix().yx, 0.0f);
        HigherPoint = GetPosition() + SizeBBX * MainVec;
        LowerPoint = GetPosition() - SizeBBX * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBY * (MainVec.y * GetMatrix().yy + MainVec.x * GetMatrix().xy);
        OffsetWidth1 = SizeBBY * (MainVec.x * GetMatrix().yy - MainVec.y * GetMatrix().xy);
        OffsetLength2 = SizeBBZ * (MainVec.y * GetMatrix().yz + MainVec.x * GetMatrix().xz);
        OffsetWidth2 = SizeBBZ * (MainVec.x * GetMatrix().yz - MainVec.y * GetMatrix().xz);
    }
    else if (TotalSizeY > TotalSizeZ)
    {
        MainVec = CVector(GetMatrix().xy, GetMatrix().yy, 0.0f);
        HigherPoint = GetPosition() + SizeBBY * MainVec;
        LowerPoint = GetPosition() - SizeBBY * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBX * (MainVec.y * GetMatrix().yx + MainVec.x * GetMatrix().xx);
        OffsetWidth1 = SizeBBX * (MainVec.x * GetMatrix().yx - MainVec.y * GetMatrix().xx);
        OffsetLength2 = SizeBBZ * (MainVec.y * GetMatrix().yz + MainVec.x * GetMatrix().xz);
        OffsetWidth2 = SizeBBZ * (MainVec.x * GetMatrix().yz - MainVec.y * GetMatrix().xz);
    }
    else
    {
        MainVec = CVector(GetMatrix().xz, GetMatrix().yz, 0.0f);
        HigherPoint = GetPosition() + SizeBBZ * MainVec;
        LowerPoint = GetPosition() - SizeBBZ * MainVec;
        MainVec.Normalise();

        OffsetLength1 = SizeBBX * (MainVec.y * GetMatrix().yx + MainVec.x * GetMatrix().xx);
        OffsetWidth1 = SizeBBX * (MainVec.x * GetMatrix().yx - MainVec.y * GetMatrix().xx);
        OffsetLength2 = SizeBBY * (MainVec.y * GetMatrix().yy + MainVec.x * GetMatrix().xy);
        OffsetWidth2 = SizeBBY * (MainVec.x * GetMatrix().yy - MainVec.y * GetMatrix().xy);
    }

    MainVecPerp = CVector(MainVec.y, -MainVec.x, 0.0f);

    OffsetLength = ABS(OffsetLength1) + ABS(OffsetLength2);
    OffsetWidth = ABS(OffsetWidth1) + ABS(OffsetWidth2);

    *pPoint1 = HigherPoint + OffsetLength * MainVec - OffsetWidth * MainVecPerp;
    *pPoint2 = HigherPoint + OffsetLength * MainVec + OffsetWidth * MainVecPerp;
    *pPoint3 = LowerPoint - OffsetLength * MainVec + OffsetWidth * MainVecPerp;
    *pPoint4 = LowerPoint - OffsetLength * MainVec - OffsetWidth * MainVecPerp;

    pPoint1->z = pPoint2->z = pPoint3->z = pPoint4->z = GetPosition().z;
}

C2dEffect *CEntity::GetRandom2dEffect(int32 effectType, bool8 mustBeFree)
{
    int32 numCandidates = 0;
    C2dEffect *pCandidates[32];

    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(m_nModelIndex);
    for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(j);
        if (pEffect->m_type == effectType)
        {
            if (!mustBeFree || GetPedAttractorManager()->HasEmptySlot(pEffect, this))
            {
                if (numCandidates < 32)
                {
                    pCandidates[numCandidates] = pEffect;
                    numCandidates++;
                }
            }
        }
    }

    if (numCandidates)
        return pCandidates[CGeneral::GetRandomNumberInRange(0, numCandidates)];

    return NULL;
}
