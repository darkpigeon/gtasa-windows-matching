#include <new>
#include "IKChain.h"
#include "BoneNode.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/World.h"
#include "../Effects/fxManager.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../RwStuff/handy.h"
#include "../Task/TaskBasic.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851a90-851b30, #383)
#include "../Vehicles/handlingMgr.h"

// Android calls it where the source has it, and it leaves nothing behind
#define TestMatrix(m)

// The numbers left bare in this file (#4452) are Android's literals too: the near-zero lengths (0.00001f), the
// radians to degrees (180 / PI), the facing and reach tests (0.997f, 0.95f, a blend past 0.98f), CanAccept's 999 for no
// range and the look ats' 20-unit range

IKChain_c::IKChain_c()
{
}

IKChain_c::~IKChain_c()
{
}

bool8 IKChain_c::Init(char *idString, int32 slotId, CPed *pPed, int32 effectorBoneTag, RwV3d effectorVec,
                      int32 pivotBoneTag, CEntity *pEntity, int32 offsetBoneTag, RwV3d offsetPos, float speed,
                      int32 priority)
{
    m_pPed = pPed;

    CAnimBlendClumpData *pAnimBlendClump = *RWPLUGINOFFSET(CAnimBlendClumpData *, m_pPed->GetRwObject(), ClumpOffset);
    AnimBlendFrameData *frameData = pAnimBlendClump->GetFrameDataArray();

    if ((frameData->Flags & ANIMFRAME_UPDATED_OFFSCREEN) || !(frameData->Flags & ANIMFRAME_UPDATED) ||
        !m_pPed->m_nPedFlags.bHasBeenRendered)
        return false;

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->GetRwObject());
    int32 boneId = RpHAnimIDGetIndex(pHierarchy, effectorBoneTag);
    if (frameData[boneId].pStdKeyFrame->t.x == 0.0f && frameData[boneId].pStdKeyFrame->t.y == 0.0f &&
        frameData[boneId].pStdKeyFrame->t.z == 0.0f)
        return false;

    REGREF(m_pPed, (CEntity **)&m_pPed);

    m_ppBoneNodes = NULL;
    SetupBones(effectorBoneTag, effectorVec, pivotBoneTag, frameData);

    m_blend = 0.0f;

    m_effectorBoneTag = effectorBoneTag;
    m_effectorVec = effectorVec;

    m_pEntity = pEntity;
    if (m_pEntity)
        REGREF(m_pEntity, &m_pEntity);

    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
    m_speed = speed;
    m_updateTarget = true;
    m_slotId = slotId;
    m_priority = priority;

    return true;
}

void IKChain_c::Exit()
{
    for (int32 i = 0; i < m_numBoneNodes; i++)
        g_boneNodeMan.ReturnBoneNode(m_ppBoneNodes[i]);

    delete[] m_ppBoneNodes;
    m_ppBoneNodes = NULL;
}

void IKChain_c::Update(float deltaTime)
{
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)GetParentPed()->m_pRwObject);
    m_pPivotWldMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, m_pivotBoneTag)];

    m_ppBoneNodes[m_numBoneNodes - 1]->CalcWldMat(m_pPivotWldMat);

    MoveBonesToTarget();

    for (int32 i = 0; i < m_numBoneNodes; i++)
        m_ppBoneNodes[i]->BlendKeyframe(m_blend);
}

void IKChain_c::MoveBonesToTarget()
{
    BoneNode_c *pEffectorNode = m_ppBoneNodes[0];

    if (m_updateTarget)
    {
        if (m_pEntity)
        {
            RwMatrix *pEntityMatrix = m_pEntity->GetRwMatrix();
            TestMatrix(pEntityMatrix);

            if (m_offsetBoneTag != -1)
            {
                ((CPed *)m_pEntity)->GetBonePosition(m_targetPos, m_offsetBoneTag, false);
                if (pEntityMatrix)
                {
                    TestMatrix(pEntityMatrix);
                    RwV3d vecOffset;
                    RwV3dTransformVector(&vecOffset, &m_offsetPos, pEntityMatrix);
                    RwV3dAdd(&m_targetPos, &m_targetPos, &vecOffset);
                }
            }
            else
            {
                if (pEntityMatrix)
                    RwV3dTransformPoint(&m_targetPos, &m_offsetPos, pEntityMatrix);
            }
        }
        else
        {
            m_targetPos = m_offsetPos;
        }
    }

    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        BoneNode_c *pCurrNode = m_ppBoneNodes[i];

        RwV3d bonePos = pCurrNode->m_wldMat.pos;

        RwV3d boneToEffector;
        RwV3d effectorPos = pEffectorNode->m_wldMat.pos;
        RwV3d effectorVec;
        RwV3dTransformVector(&effectorVec, &m_effectorVec, &pEffectorNode->m_wldMat);
        RwV3dAdd(&effectorPos, &effectorPos, &effectorVec);
        RwV3dSub(&boneToEffector, &effectorPos, &bonePos);
        float len = RwV3dLength(&boneToEffector);
        if (len > 0.00001f)
            RwV3dNormalize(&boneToEffector, &boneToEffector);
        else
            continue;

        RwV3d boneToTarget;
        RwV3dSub(&boneToTarget, &m_targetPos, &bonePos);
        len = RwV3dLength(&boneToTarget);
        if (len > 0.00001f)
            RwV3dNormalize(&boneToTarget, &boneToTarget);
        else
            continue;

        float dot = RwV3dDotProduct(&boneToTarget, &boneToEffector);
        if (dot < 0.997f)
        {
            // A fix of PC's own bug (#4843): RwV3dNormalize's square root table leaves the two vectors up to 1.2e-4 off
            // unit length, so when the target is within a degree or so of straight behind the bone (opposite the
            // effector) their dot product can be below -1, and acos gives a NaN. The NaN angle makes the bone node's
            // quaternion NaN, and nothing sets it again while the chain lives (BoneNode_c::Init): each frame
            // BlendKeyframe copies it into the animation, so the arm's bone matrices are NaN, and so is any shot fired
            // from the hand (CWeapon::FireInstantHit's line of sight from NaN to NaN, which hung the game before
            // #4845). The dot is held at -1, as CPedIK::ExtractYawAndPitchWorld holds its own
            float angle = CMaths::ACos(MAX(dot, -1.0f)) * (180.0f / PI) * m_speed * pCurrNode->GetSpeed();

            RwV3d rotAxis;
            RwV3dCrossProduct(&rotAxis, &boneToEffector, &boneToTarget);

            RtQuat parentQuat, invParentQuat;
            if (pCurrNode->m_parent)
                RtQuatConvertFromMatrix(&parentQuat, &pCurrNode->m_parent->m_wldMat);
            else
                RtQuatConvertFromMatrix(&parentQuat, m_pPivotWldMat);

            RtQuatReciprocal(&invParentQuat, &parentQuat);

            RwV3d relativeAxis;
            RtQuatTransformVectors(&relativeAxis, &rotAxis, 1, &invParentQuat);

            RtQuatRotate(&pCurrNode->m_keyFrameQuat, &relativeAxis, angle, rwCOMBINEPOSTCONCAT);

            // libGTASA's DWARF lists it before `this`: a function-local static (L311, its use 312-313 in this block)
            static bool testClampStuff = true;
            if (testClampStuff)
                pCurrNode->Limit(m_blend);

            if (pCurrNode->m_parent)
                pCurrNode->CalcWldMat(&pCurrNode->m_parent->m_wldMat);
            else
                pCurrNode->CalcWldMat(m_pPivotWldMat);
        }
    }
}

void IKChain_c::SetBlend(float blend)
{
    m_blend = blend;
}

void IKChain_c::SetOffsetBoneTag(int32 offsetBoneTag)
{
    m_offsetBoneTag = offsetBoneTag;
}

void IKChain_c::SetOffsetPos(RwV3d offsetPos)
{
    m_offsetPos = offsetPos;
}

void IKChain_c::ClampLimits(int32 boneTag, bool8 xAxis, bool8 yAxis, bool8 zAxis, int32 current)
{
    BoneNode_c *pBoneNode = GetBoneNodeFromTag(boneTag);

    if (current)
        pBoneNode->ClampLimitsCurrent(xAxis, yAxis, zAxis);
    else
        pBoneNode->ClampLimitsDefault(xAxis, yAxis, zAxis);
}

void IKChain_c::GetLimits(int32 boneTag, int32 axis, float *min, float *max)
{
    BoneNode_c *pBoneNode = GetBoneNodeFromTag(boneTag);
    pBoneNode->GetLimits(axis, min, max);
}

void IKChain_c::SetLimits(int32 boneTag, int32 axis, float min, float max)
{
    BoneNode_c *pBoneNode = GetBoneNodeFromTag(boneTag);
    pBoneNode->SetLimits(axis, min, max);
}

float IKChain_c::GetBoneSpeed(int32 boneTag)
{
    BoneNode_c *pBoneNode = GetBoneNodeFromTag(boneTag);
    return pBoneNode->GetSpeed();
}

void IKChain_c::SetBoneSpeed(int32 boneTag, float speed)
{
    BoneNode_c *pBoneNode = GetBoneNodeFromTag(boneTag);
    pBoneNode->SetSpeed(speed);
}

int32 IKChain_c::GetPriority()
{
    return m_priority;
}

BoneNode_c *IKChain_c::GetBoneNodeFromTag(int32 boneTag)
{
    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        if (m_ppBoneNodes[i]->m_boneTag == boneTag)
            return m_ppBoneNodes[i];
    }

    return NULL;
}

void IKChain_c::SetupBones(int32 effectorBoneTag, RwV3d effectorVec, int32 pivotBoneTag, AnimBlendFrameData *frameData)
{
    BoneNode_c *tempBoneNodes[NUM_BONE_INFOS];  // a bone at most once in a chain

    m_numBoneNodes = 0;

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->GetRwObject());
    int32 currNodeTag = effectorBoneTag;

    int32 boneId = RpHAnimIDGetIndex(pHierarchy, pivotBoneTag);
    m_pPivotWldMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId];
    m_pivotBoneTag = pivotBoneTag;

    while (currNodeTag != pivotBoneTag)
    {
        BoneNode_c *pBoneNode = g_boneNodeMan.GetBoneNode();

        boneId = RpHAnimIDGetIndex(pHierarchy, currNodeTag);
        RpHAnimBlendInterpFrame *pAnimKeyFrame = frameData[boneId].pStdKeyFrame;
        pBoneNode->Init(currNodeTag, pAnimKeyFrame);

        tempBoneNodes[m_numBoneNodes++] = pBoneNode;

        currNodeTag = BoneNodeManager_c::ms_boneInfos[BoneNode_c::GetIdFromBoneTag(currNodeTag)].parentBoneTag;
    }

    m_ppBoneNodes = new BoneNode_c *[m_numBoneNodes];

    for (int32 i = 0; i < m_numBoneNodes; i++)
        m_ppBoneNodes[i] = tempBoneNodes[i];

    for (int32 i = 0; i < m_numBoneNodes; i++)
    {
        int32 parentBoneTag =
            BoneNodeManager_c::ms_boneInfos[BoneNode_c::GetIdFromBoneTag(m_ppBoneNodes[i]->m_boneTag)].parentBoneTag;
        if (parentBoneTag > -1)
        {
            BoneNode_c *parentBoneNode = GetBoneNodeFromTag(parentBoneTag);
            if (parentBoneNode)
                parentBoneNode->AddChild(m_ppBoneNodes[i]);
        }
    }
}

void IKChain_c::UpdateEntity(CEntity *pEntity)
{
    m_pEntity = pEntity;
    if (pEntity)
        REGREF(pEntity, &m_pEntity);
}

void IKChain_c::UpdateOffset(int32 offsetBoneTag, RwV3d offsetPos)
{
    m_offsetBoneTag = offsetBoneTag;
    m_offsetPos = offsetPos;
}

void IKChain_c::UpdateTarget(bool8 update)
{
    m_updateTarget = update;
}

bool8 IKChain_c::IsFacingTarget()
{
    RwV3d bonePos = m_ppBoneNodes[0]->m_wldMat.pos;
    RwV3d effectorVec;
    RwV3dTransformVector(&effectorVec, &m_effectorVec, &m_ppBoneNodes[0]->m_wldMat);
    RwV3dNormalize(&effectorVec, &effectorVec);

    RwV3d boneToTarget;
    RwV3dSub(&boneToTarget, &m_targetPos, &bonePos);
    RwV3dNormalize(&boneToTarget, &boneToTarget);

    float dot = RwV3dDotProduct(&boneToTarget, &effectorVec);

    if (dot >= 0.95f && m_blend > 0.98f)
        return true;

    return false;
}

bool8 IKChain_c::IsAtTarget(float range, float *dist)
{
    RwV3d effectorPos = m_ppBoneNodes[0]->m_wldMat.pos;
    RwV3d effectorToTargetVec;
    RwV3dSub(&effectorToTargetVec, &m_targetPos, &effectorPos);

    float len = RwV3dLength(&effectorToTargetVec);

    if (dist)
        *dist = len;

    if (len <= range && m_blend > 0.98f)
        return true;

    return false;
}

IKChainManager_c g_ikChainMan;

IKChainManager_c::IKChainManager_c()
{
}

IKChainManager_c::~IKChainManager_c()
{
}

bool8 IKChainManager_c::Init()
{
    for (int32 i = 0; i < NUM_IK_CHAINS; i++)
        m_ikChainPool.AddItem(&m_ikChains[i]);

    return true;
}

void IKChainManager_c::Exit()
{
    IKChain_c *pIKChain = (IKChain_c *)m_ikChainList.GetHead();

    while (pIKChain)
    {
        pIKChain->Exit();
        pIKChain = (IKChain_c *)m_ikChainList.GetNext(pIKChain);
    }

    m_ikChainList.RemoveAll();
    m_ikChainPool.RemoveAll();
}

void IKChainManager_c::Reset()
{
    Exit();
    Init();
}

void IKChainManager_c::Update(float deltaTime)
{
    for (int32 i = 0; i < IK_MANAGER_NUM_SLOTS; i++)
    {
        CWorld::AdvanceCurrentScanCode();

        IKChain_c *pIKChain = (IKChain_c *)m_ikChainList.GetHead();
        while (pIKChain)
        {
            if (i == pIKChain->m_slotId)
            {
                if (pIKChain->GetParentPed() && pIKChain->GetParentPed()->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pIKChain->GetParentPed()->UpdateRpHAnim();
                    pIKChain->GetParentPed()->SetScanCode(CWorld::GetCurrentScanCode());
                }

                pIKChain->Update(deltaTime);
            }

            pIKChain = (IKChain_c *)m_ikChainList.GetNext(pIKChain);
        }
    }
}

IKChain_c *IKChainManager_c::AddIKChain(char *idString, int32 slotId, CPed *pPed, int32 effectorBoneTag,
                                        RwV3d effectorVec, int32 pivotBoneTag, CEntity *pEntity, int32 offsetBoneTag,
                                        RwV3d offsetPos, float speed, int32 priority)
{
    IKChain_c *pIKChain = (IKChain_c *)m_ikChainPool.RemoveHead();

    if (pIKChain)
    {
        if (pIKChain->Init(idString, slotId, pPed, effectorBoneTag, effectorVec, pivotBoneTag, pEntity, offsetBoneTag,
                           offsetPos, speed, priority))
        {
            m_ikChainList.AddItem(pIKChain);
            return pIKChain;
        }

        m_ikChainPool.AddItem(pIKChain);
    }

    return NULL;
}

void IKChainManager_c::RemoveIKChain(IKChain_c *pIKChain)
{
    pIKChain->Exit();
    m_ikChainList.RemoveItem(pIKChain);
    m_ikChainPool.AddItem(pIKChain);
}

bool8 IKChainManager_c::CanAccept(CPed *pPed, float range)
{
    if (!pPed->GetRwMatrix())
        return false;
    if (!pPed->IsAlive())
        return false;
    if (!pPed->GetIsOnScreen())
        return false;

    if (TheCamera.PlayerWeaponMode.Mode != CCam::MODE_SNIPER && range < 999.0f)
    {
        float distSqr = (pPed->GetPosition() - TheCamera.GetPosition()).MagnitudeSqr();
        if (distSqr > range * range)
            return false;
    }

    return true;
}

bool8 IKChainManager_c::CanAcceptLookAt(CPed *pPed)
{
    if (!CanAccept(pPed, 20.0f))
        return false;

    if (pPed->m_nPedFlags.bDontAcceptIKLookAts)
    {
        if (IsLooking(pPed))
            AbortLookAt(pPed);
        return false;
    }

    if (pPed->m_ik.IsFlagSet(PEDIK_EVERYTHING_USED))
        return false;

    if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK))
        return false;

    if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE))
        return false;

    if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_DRINK_FAT))
        return false;

    if (RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_GANG_SMOKE_FAT))
        return false;

    return true;
}

// PC tests its bTestReturnFromLookAt global only for a call that isn't from a script
void IKChainManager_c::LookAt(char *idString, CPed *pPed, CEntity *pEntity, int32 time, int32 offsetBoneTag,
                              RwV3d *pOffsetPos, bool8 useTorso, float speed, int32 blendTime, int32 priority,
                              bool8 fromScript)
{
    // Android's local; PC reads it from memory, and the original's .bss has it in a section of its own at c1542c,
    // ahead of the file's (whose g_ikChainMan then falls 8-aligned), as a function's static is
    static bool bTestReturnFromLookAt = false;
    if (!fromScript)
    {
        if (!CanAcceptLookAt(pPed))
            return;
        if (bTestReturnFromLookAt)
            return;
    }

    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    if (!pIKManagerTask)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryIK(new CTaskSimpleIKManager());
        pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    }

    RwV3d offsetPos;
    offsetPos.x = 0.0f;
    offsetPos.y = 0.0f;
    offsetPos.z = 0.0f;
    if (pOffsetPos)
        offsetPos = *pOffsetPos;

    CTaskSimpleIKLookAt *pTaskIKLookAt = (CTaskSimpleIKLookAt *)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
    {
        if (priority < pTaskIKLookAt->m_priority)
            return;

        if (useTorso && !pTaskIKLookAt->m_useTorso)
        {
            useTorso = false;
        }
        else if (!useTorso && pTaskIKLookAt->m_useTorso)
        {
            AbortLookAt(pPed);
            return;
        }
        pTaskIKLookAt->UpdateLookAtInfo(idString, pPed, pEntity, time, offsetBoneTag, offsetPos, useTorso, speed,
                                        blendTime, priority);
    }
    else
    {
        pTaskIKLookAt = new CTaskSimpleIKLookAt(idString, pEntity, time, offsetBoneTag, offsetPos, useTorso, speed,
                                                blendTime, priority);
        pIKManagerTask->AddIKChainTask(pTaskIKLookAt, IK_SLOT_LOOK_AT);
    }
}

bool8 IKChainManager_c::IsLooking(CPed *pPed)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKLookAt *pTaskIKLookAt;

    if (!pIKManagerTask)
        return false;

    pTaskIKLookAt = (CTaskSimpleIKLookAt *)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
        return true;
    return false;
}

CEntity *IKChainManager_c::GetLookAtEntity(CPed *pPed)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (pIKManagerTask == NULL)
        return NULL;

    CTaskSimpleIKLookAt *pTaskIKLookAt = (CTaskSimpleIKLookAt *)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
    if (pTaskIKLookAt)
    {
        return pTaskIKLookAt->GetLookAtEntity();
    }

    return NULL;
}

void IKChainManager_c::GetLookAtOffset(CPed *pPed, CVector *pOffset)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (!pIKManagerTask)
    {
        pOffset->x = pOffset->y = pOffset->z = 0.0f;
    }
    else
    {
        CTaskSimpleIKLookAt *pTaskIKLookAt = (CTaskSimpleIKLookAt *)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);
        if (pTaskIKLookAt)
        {
            *pOffset = pTaskIKLookAt->GetLookAtOffset();
        }
        else
        {
            pOffset->x = pOffset->y = pOffset->z = 0.0f;
        }
    }
}

void IKChainManager_c::AbortLookAt(CPed *pPed, int32 blendTime)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKLookAt *pTaskIKLookAt = (CTaskSimpleIKLookAt *)pIKManagerTask->GetTaskAtSlot(IK_SLOT_LOOK_AT);

    if (pTaskIKLookAt)
        pTaskIKLookAt->BlendOut(blendTime);
}

void IKChainManager_c::PointArm(char *idString, int32 armId, CPed *pPed, CEntity *pEntity, int32 offsetBoneTag,
                                RwV3d *pOffsetPos, float speed, int32 blendTime, float cullDist)
{
    if (!CanAccept(pPed, cullDist))
        return;

    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    if (!pIKManagerTask)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryIK(new CTaskSimpleIKManager());
        pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    }

    RwV3d offsetPos;
    offsetPos.x = 0.0f;
    offsetPos.y = 0.0f;
    offsetPos.z = 0.0f;
    if (pOffsetPos)
        offsetPos = *pOffsetPos;

    CTaskSimpleIKPointArm *pTaskIKArm =
        (CTaskSimpleIKPointArm *)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);
    if (pTaskIKArm)
    {
        pTaskIKArm->UpdatePointArmInfo(idString, pEntity, offsetBoneTag, offsetPos, speed, blendTime);
    }
    else
    {
        pTaskIKArm = new CTaskSimpleIKPointArm(idString, armId, pEntity, offsetBoneTag, offsetPos, speed, blendTime);
        pIKManagerTask->AddIKChainTask(pTaskIKArm, armId + IK_SLOT_POINT_ARM);
    }
}

bool8 IKChainManager_c::IsArmPointing(int32 armId, CPed *pPed)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (!pIKManagerTask)
        return false;

    CTaskSimpleIKPointArm *pTaskIKArm =
        (CTaskSimpleIKPointArm *)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);
    return pTaskIKArm != NULL;
}

void IKChainManager_c::AbortPointArm(int32 armId, CPed *pPed, int32 blendTime)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();
    CTaskSimpleIKPointArm *pTaskIKArm =
        (CTaskSimpleIKPointArm *)pIKManagerTask->GetTaskAtSlot(armId + IK_SLOT_POINT_ARM);

    if (pTaskIKArm)
        pTaskIKArm->BlendOut(blendTime);
}

bool8 IKChainManager_c::IsFacingTarget(CPed *pPed, int32 slotId)
{
    CTaskSimpleIKManager *pIKManagerTask = (CTaskSimpleIKManager *)pPed->GetPedIntelligence()->GetTaskSecondaryIK();

    if (pIKManagerTask == NULL)
        return false;

    CTaskSimpleIKChain *pTaskIKChain = pIKManagerTask->GetTaskAtSlot(slotId);
    if (pTaskIKChain)
    {
        return pTaskIKChain->GetIKChain()->IsFacingTarget();
    }

    return false;
}
