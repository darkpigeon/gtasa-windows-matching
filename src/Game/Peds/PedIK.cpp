#include "PedIK.h"
#include "Ped.h"
#include "PedIntelligence.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Renderer/HierarchyIds.h"
#include "../RwStuff/handy.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../Weapons/WeaponInfo.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851360-851400, #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: the limbs' and the slope's angles, named in
// place as their statics' first values (DEGTORAD(45.0f) and the like), the 0.01 under which a slope or roll counts as
// none and the 0.9 blend past which a limb counts as at its target

LimbMovementInfo CPedIK::ms_headInfo = {DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(15.0f),
                                        DEGTORAD(45.0f), DEGTORAD(-45.0f), DEGTORAD(8.0f)};
LimbMovementInfo CPedIK::ms_headRestoreInfo = {DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(10.0f),
                                               DEGTORAD(45.0f), DEGTORAD(-45.0f), DEGTORAD(5.0f)};
LimbMovementInfo CPedIK::ms_torsoInfo = {DEGTORAD(50.0f), DEGTORAD(-50.0f), DEGTORAD(3.0f),
                                         DEGTORAD(60.0f), DEGTORAD(-55.0f), DEGTORAD(5.0f)};
LimbMovementInfo CPedIK::ms_upperArmInfo = {DEGTORAD(5.0f),  DEGTORAD(-120.0f), DEGTORAD(20.0f),
                                            DEGTORAD(70.0f), DEGTORAD(-70.0f),  DEGTORAD(20.0f)};
LimbMovementInfo CPedIK::ms_lowerArmInfo = {DEGTORAD(60.0f), DEGTORAD(0.0f),   DEGTORAD(15.0f),
                                            DEGTORAD(90.0f), DEGTORAD(-90.0f), DEGTORAD(10.0f)};

RwV3d CPedIK::XaxisIK = {1.0f, 0.0f, 0.0f};
RwV3d CPedIK::YaxisIK = {0.0f, 1.0f, 0.0f};
RwV3d CPedIK::ZaxisIK = {0.0f, 0.0f, 1.0f};

float fTempTestTorsoRoll = 1.0f;

CPedIK::CPedIK(CPed *pPed) : m_pPed(pPed)
{
    m_flags = 0;
    m_torsoOrien.yaw = 0.0f;
    m_torsoOrien.pitch = 0.0f;
    m_fSlopePitch = 0.0f;
    m_fSlopePitchLimitMult = 0.0f;
    m_fSlopeRoll = 0.0f;
    m_fBodyRoll = 0.0f;
}

RwMatrix *CPedIK::GetWorldMatrix(RwFrame *pFrame, RwMatrix *pMatrix)
{
    *pMatrix = *RwFrameGetMatrix(pFrame);

    for (pFrame = RwFrameGetParent(pFrame); pFrame; pFrame = RwFrameGetParent(pFrame))
    {
        RwMatrixTransform(pMatrix, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);
    }

    return pMatrix;
}

void CPedIK::ExtractYawAndPitchWorld(RwMatrix *pMatrix, float &yaw, float &pitch)
{
    float dotp = DotProduct(CVector(pMatrix->up), CVector(0.0f, 1.0f, 0.0f));
    if (dotp < -1.0f)
        dotp = -1.0f;
    else if (dotp > 1.0f)
        dotp = 1.0f;

    yaw = CMaths::ACos(dotp);
    if (pMatrix->up.x > 0.0f)
        yaw = -yaw;

    dotp = DotProduct(CVector(pMatrix->right), CVector(0.0f, 0.0f, 1.0f));
    if (dotp < -1.0f)
        dotp = -1.0f;
    else if (dotp > 1.0f)
        dotp = 1.0f;

    pitch = CMaths::ACos(dotp);
    if (pMatrix->up.z > 0.0f)
        pitch = -pitch;
}

MoveLimbResult CPedIK::MoveLimb(LimbOrientation &limb, float yaw, float pitch, LimbMovementInfo &limbInfo)
{
    MoveLimbResult rt = HAVENT_REACHED_TARGET;

    if (CMaths::Abs(limb.yaw - yaw) < limbInfo.yawD)
    {
        limb.yaw = yaw;
        rt = REACHED_TARGET;
    }
    else if (limb.yaw < yaw)
        limb.yaw += limbInfo.yawD;
    else if (limb.yaw > yaw)
        limb.yaw -= limbInfo.yawD;

    if (limb.yaw > limbInfo.maxYaw)
    {
        limb.yaw = limbInfo.maxYaw;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.yaw < limbInfo.minYaw)
    {
        limb.yaw = limbInfo.minYaw;
        rt = CANT_REACH_TARGET;
    }

    if (CMaths::Abs(limb.pitch - pitch) < limbInfo.pitchD)
        limb.pitch = pitch;
    else if (limb.pitch < pitch)
    {
        limb.pitch += limbInfo.pitchD;
        rt = HAVENT_REACHED_TARGET;
    }
    else if (limb.pitch > pitch)
    {
        limb.pitch -= limbInfo.pitchD;
        rt = HAVENT_REACHED_TARGET;
    }

    if (limb.pitch > limbInfo.maxPitch)
    {
        limb.pitch = limbInfo.maxPitch;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.pitch < limbInfo.minPitch)
    {
        limb.pitch = limbInfo.minPitch;
        rt = CANT_REACH_TARGET;
    }

    return rt;
}

MoveLimbResult CPedIK::MoveLimb(LimbOrientation &limb, float yaw, float pitch, LimbMovementInfo &limbInfo,
                                float fBlendAmount)
{
    MoveLimbResult rt = HAVENT_REACHED_TARGET;

    limb.yaw = yaw * fBlendAmount;
    limb.pitch = pitch * fBlendAmount;

    if (limb.yaw > limbInfo.maxYaw)
    {
        limb.yaw = limbInfo.maxYaw;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.yaw < limbInfo.minYaw)
    {
        limb.yaw = limbInfo.minYaw;
        rt = CANT_REACH_TARGET;
    }

    if (limb.pitch > limbInfo.maxPitch)
    {
        limb.pitch = limbInfo.maxPitch;
        rt = CANT_REACH_TARGET;
    }
    else if (limb.pitch < limbInfo.minPitch)
    {
        limb.pitch = limbInfo.minPitch;
        rt = CANT_REACH_TARGET;
    }

    if (rt != CANT_REACH_TARGET && fBlendAmount > 0.9f)
        rt = REACHED_TARGET;

    return rt;
}

bool CPedIK::PointGunInDirection(float yaw, float pitch, bool bRollPitch, float fBlendAmount)
{
    bool rt = true;
    MoveLimbResult bodyRt;

    yaw = yaw - m_pPed->GetCurrentHeading();
    yaw = CGeneral::LimitRadianAngle(yaw);

    ClearFlag(PEDIK_GUN_REACHED_TARGET);
    SetFlag(PEDIK_TORSO_USED);

    {
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->m_pRwObject);
        int32 bone = RpHAnimIDGetIndex(pHierarchy, m_pPed->m_aPedFrames[PED_UPPERCLAVICLER]->boneTag);
        RwMatrix *pNeckLTM = RwMatrixCreate();
        *pNeckLTM = RpHAnimHierarchyGetMatrixArray(pHierarchy)[bone];

        RwMatrixDestroy(pNeckLTM);

        if (fBlendAmount >= 0.0f)
            bodyRt = MoveLimb(m_torsoOrien, yaw, pitch, ms_torsoInfo, fBlendAmount);
        else
            bodyRt = MoveLimb(m_torsoOrien, yaw, pitch, ms_torsoInfo);

        if (bodyRt == CANT_REACH_TARGET)
            rt = false;
        else if (bodyRt == REACHED_TARGET)
            SetFlag(PEDIK_GUN_REACHED_TARGET);
    }

    RpHAnimHierarchy *pHierarchy2 = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->m_pRwObject);
    int32 nTestBone = 2;
    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy2)[nTestBone];

    float fHipYaw;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
    // fHipY and fHipX are invented: libGTASA's DWARF has no such locals (only fHipYaw, 297), and
    // Android passes -pMatrix->at.y and -pMatrix->at.x to ATan2 directly. cl evaluates an inline's arguments right to
    // left (x first, as a constructor's, PR #2090), but the original computes y first, so Android's form gives other
    // bytes (PointGunInDirection differs); the locals give y its own statement first
    float fHipY = -pMatrix->at.y;
    float fHipX = -pMatrix->at.x;
    fHipYaw = CMaths::ATan2(fHipY, fHipX);
    fHipYaw = fHipYaw - m_pPed->GetCurrentHeading();
    fHipYaw = CGeneral::LimitRadianAngle(fHipYaw);
    fHipYaw = -fHipYaw;

    RwV3d PitchAxis;
    PitchAxis.x = 0.0f;
    if (bRollPitch)
    {
        PitchAxis.y = CMaths::Cos(fHipYaw);
        PitchAxis.z = CMaths::Sin(fHipYaw);
    }
    else
    {
        PitchAxis.y = -CMaths::Sin(fHipYaw);
        PitchAxis.z = CMaths::Cos(fHipYaw);
    }

    RpHAnimBlendInterpFrame *iFrame = m_pPed->m_aPedFrames[PED_TORSO]->pStdKeyFrame;
    RtQuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_torsoOrien.pitch), rwCOMBINEPOSTCONCAT);
    RtQuatRotate(&iFrame->q, &XaxisIK, RADTODEG(m_torsoOrien.yaw), rwCOMBINEPOSTCONCAT);
    m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;

    return rt;
}

void CPedIK::RotateTorso(AnimBlendFrameData *pFrameData, LimbOrientation &torso, bool bCancelRoll)
{
    RpHAnimBlendInterpFrame *iFrame = pFrameData->pStdKeyFrame;

    if (bCancelRoll)
        RtQuatRotate(&iFrame->q, &XaxisIK, RADTODEG(torso.yaw), rwCOMBINEPRECONCAT);
    else
        RtQuatRotate(&iFrame->q, &XaxisIK, RADTODEG(torso.yaw), rwCOMBINEREPLACE);
    RtQuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(torso.pitch), rwCOMBINEPRECONCAT);
    m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
}

bool CPedIK::PointGunAtPosition(const CVector &pos, float fBlendAmount)
{
    float desiredYaw, desiredPitch;
    float xyMag, xD, yD;
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(m_pPed->GetWeapon()->GetWeaponType(), m_pPed->GetWeaponSkill());

    CVector vecAimFrom = m_pPed->GetPosition();
    vecAimFrom += pWeaponInfo->GetAimOffsetX(m_pPed->m_nPedFlags.bIsDucking) * m_pPed->GetMatrix().GetRight();
    vecAimFrom += pWeaponInfo->GetAimOffsetZ(m_pPed->m_nPedFlags.bIsDucking) * m_pPed->GetMatrix().GetUp();

    desiredYaw = CGeneral::GetRadianAngleBetweenPoints(pos.x, pos.y, vecAimFrom.x, vecAimFrom.y);

    xD = vecAimFrom.x - pos.x;
    yD = vecAimFrom.y - pos.y;
    xyMag = CMaths::Sqrt(xD * xD + yD * yD);
    desiredPitch = CGeneral::GetRadianAngleBetweenPoints(pos.z, xyMag, vecAimFrom.z, 0.0f);

    return PointGunInDirection(desiredYaw, desiredPitch, false, fBlendAmount);
}

// libGTASA's DWARF has these as the file's TweakFloat constants (PedIK.cpp:361-364), the same values in the same order.
// At file scope cl 13 writes them in definition order after the header constants (86c860-86c86c), where a function's
// statics come out in another order
static TweakFloat ROTATE_TORSO_FOR_ARM_START_LEFT = DEGTORAD(45.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_MAX_LEFT = DEGTORAD(45.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_START_RIGHT = DEGTORAD(-60.0f);
static TweakFloat ROTATE_TORSO_FOR_ARM_MAX_RIGHT = DEGTORAD(-20.0f);

void CPedIK::RotateTorsoForArm(const CVector &vecTarget)
{
    float fTargetHeading =
        CMaths::ATan2(-(vecTarget.x - m_pPed->GetPosition().x), vecTarget.y - m_pPed->GetPosition().y);
    if (fTargetHeading > m_pPed->GetCurrentHeading() + PI)
        fTargetHeading -= TWOPI;
    else if (fTargetHeading < m_pPed->GetCurrentHeading() - PI)
        fTargetHeading += TWOPI;

    fTargetHeading -= m_pPed->GetCurrentHeading();

    if (fTargetHeading > ROTATE_TORSO_FOR_ARM_START_LEFT)
    {
        fTargetHeading -= ROTATE_TORSO_FOR_ARM_START_LEFT;
        if (fTargetHeading > ROTATE_TORSO_FOR_ARM_MAX_LEFT)
            fTargetHeading = ROTATE_TORSO_FOR_ARM_MAX_LEFT;
    }
    else if (fTargetHeading < ROTATE_TORSO_FOR_ARM_START_RIGHT)
    {
        fTargetHeading -= ROTATE_TORSO_FOR_ARM_START_RIGHT;
        if (fTargetHeading < ROTATE_TORSO_FOR_ARM_MAX_RIGHT)
            fTargetHeading = ROTATE_TORSO_FOR_ARM_MAX_RIGHT;
    }
    else
        fTargetHeading = 0.0f;

    if (fTargetHeading != 0.0f)
    {
        // libGTASA's DWARF has it as this function's static (its DIE, :393, ahead of the parameter), PC reads it from
        // memory; Android has a local constant
        static bool bTestMoveNeck = true;
        if (bTestMoveNeck)
        {
            fTargetHeading *= 0.5f;
            RpHAnimBlendInterpFrame *iFrame2 = m_pPed->m_aPedFrames[PED_NECK]->pStdKeyFrame;
            RtQuatRotate(&iFrame2->q, &XaxisIK, RADTODEG(fTargetHeading), rwCOMBINEPOSTCONCAT);
        }

        RpHAnimBlendInterpFrame *iFrame = m_pPed->m_aPedFrames[PED_TORSO]->pStdKeyFrame;
        RtQuatRotate(&iFrame->q, &XaxisIK, RADTODEG(fTargetHeading), rwCOMBINEPOSTCONCAT);
    }
}

// libGTASA's DWARF has these as the file's TweakFloat constants (PedIK.cpp:409-426), the same values in the same order,
// written after RotateTorsoForArm's (86c870-86c8a4)
static TweakFloat IK_APPLY_SLOPE_MAX_ANGLE = DEGTORAD(30.0f);
static TweakFloat IK_APPLY_SLOPE_MIN_ANGLE = DEGTORAD(-35.0f);
static TweakFloat IK_APPLY_SLOPE_STD_LIMIT = 1.0f;
static TweakFloat IK_APPLY_SLOPE_WALK_LIMIT = 0.85f;
static TweakFloat IK_APPLY_SLOPE_LIMIT_RATE = 0.9f;
static TweakFloat IK_APPLY_SLOPE_ROLL_LIMIT = DEGTORAD(45.0f);
static TweakFloat IK_APPLY_BODY_ROLL_LIMIT = DEGTORAD(30.0f);
static TweakFloat IK_WAIST_HEIGHT = 0.75f;
static TweakFloat IK_ANKLE_HEIGHT = 0.3f;
static TweakFloat IK_APPLY_ROT_WHOLEBODY_MULT = 0.5f;
static TweakFloat IK_APPLY_ROT_UPPERBODY_MULT = 0.75f;
static TweakFloat IK_APPLY_ROT_KNEES_MULT = -30.0f;
static TweakFloat IK_APPLY_ROT_HIPS_MULT = 30.0f;
static TweakFloat IK_APPLY_ROT_ANKLE_MULT = -30.0f;

void CPedIK::PitchForSlope()
{

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR((RpClump *)m_pPed->m_pRwObject);
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pPed->m_pRwObject);
    bool bOnTheGround = false;

    if (m_pPed->GetPedState() == PED_DIE || m_pPed->GetPedState() == PED_DEAD || m_pPed->m_nPedFlags.bFallenDown)
        bOnTheGround = true;

    if ((m_fSlopePitch > 0.01f || m_fSlopePitch < -0.01f) && m_pPed->GetPedState() != PED_DIE &&
        m_pPed->GetPedState() != PED_DEAD)
    {
        float fDesiredLimit = IK_APPLY_SLOPE_STD_LIMIT;
        if (m_pPed->GetMoveState() == PEDMOVE_WALK)
            fDesiredLimit = IK_APPLY_SLOPE_WALK_LIMIT;

        m_fSlopePitchLimitMult = IK_APPLY_SLOPE_LIMIT_RATE * m_fSlopePitchLimitMult + (1.0f - IK_APPLY_SLOPE_LIMIT_RATE) * fDesiredLimit;

        if (m_fSlopePitch > m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MAX_ANGLE)
            m_fSlopePitch = m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MAX_ANGLE;
        else if (m_fSlopePitch < m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MIN_ANGLE)
            m_fSlopePitch = m_fSlopePitchLimitMult * IK_APPLY_SLOPE_MIN_ANGLE;
    }

    if ((m_fSlopeRoll > 0.01f || m_fSlopeRoll < -0.01f) && m_pPed->GetPedState() != PED_DIE &&
        m_pPed->GetPedState() != PED_DEAD)
    {
        if (m_fSlopeRoll > IK_APPLY_SLOPE_ROLL_LIMIT)
            m_fSlopeRoll = IK_APPLY_SLOPE_ROLL_LIMIT;
        if (m_fSlopeRoll < -IK_APPLY_SLOPE_ROLL_LIMIT)
            m_fSlopeRoll = -IK_APPLY_SLOPE_ROLL_LIMIT;
    }

    if (m_fBodyRoll > 0.01f || m_fBodyRoll < -0.01f)
    {
        if (m_fBodyRoll > IK_APPLY_BODY_ROLL_LIMIT)
            m_fBodyRoll = IK_APPLY_BODY_ROLL_LIMIT;
        if (m_fBodyRoll < -IK_APPLY_BODY_ROLL_LIMIT)
            m_fBodyRoll = -IK_APPLY_BODY_ROLL_LIMIT;
    }

    if (bOnTheGround)
    {
        CMatrix bodyMat(m_pPed->GetRwMatrix(), false);
        CMatrix rotMat;

        rotMat.SetTranslate(0.0f, 0.0f, 1.0f);
        rotMat.RotateX(-m_fSlopePitch);
        rotMat.RotateY(m_fSlopeRoll);
        bodyMat *= rotMat;
        bodyMat.Translate(0.0f, 0.0f, -1.0f);

        bodyMat.UpdateRW();
        m_pPed->UpdateRwFrame();
    }
    else
    {
        if (m_fSlopePitch > 0.01f || m_fSlopePitch < -0.01f)
        {
            int32 boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_SPINE);
            RpHAnimBlendInterpFrame *iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;

            if (m_pPed->GetPedIntelligence()->GetTaskActive() &&
                m_pPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
            {
                RtQuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(m_fSlopePitch), rwCOMBINEPRECONCAT);
                m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
            }
            else
            {
                RtQuatRotate(&iFrame->q, &ZaxisIK, RADTODEG(-m_fSlopePitch) * IK_APPLY_ROT_UPPERBODY_MULT, rwCOMBINEPRECONCAT);
                m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;

                float fHipAngle = 0.0f;
                float fApplyAngle = 0.0f;
                // the DWARF has it as this function's static (its DIE is the function's, its line, :504, in this
                // block), PC reads it from memory; Android has a local constant
                static bool TEST_ABS_FOR_HIPS;

                RwMatrix *pMatrix =
                    &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_THIGH)];
                fHipAngle = CMaths::ASin(pMatrix->up.z);

                if (TEST_ABS_FOR_HIPS)
                    fApplyAngle = CMaths::Abs(fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_HIPS_MULT;
                else
                    fApplyAngle = IK_APPLY_ROT_HIPS_MULT * m_fSlopePitch * fHipAngle;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_THIGH)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, -(fHipAngle * m_fSlopePitch)) * IK_APPLY_ROT_KNEES_MULT;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_CALF)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_ANKLE_MULT;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_L_THIGH)];
                fHipAngle = CMaths::ASin(pMatrix->up.z);

                if (TEST_ABS_FOR_HIPS)
                    fApplyAngle = CMaths::Abs(fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_HIPS_MULT;
                else
                    fApplyAngle = IK_APPLY_ROT_HIPS_MULT * m_fSlopePitch * fHipAngle;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_L_THIGH)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, -(fHipAngle * m_fSlopePitch)) * IK_APPLY_ROT_KNEES_MULT;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_L_CALF)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                fApplyAngle = CMaths::Max(0.0f, fHipAngle) * m_fSlopePitch * IK_APPLY_ROT_ANKLE_MULT;
                iFrame =
                    pAnimBlendClump->GetFrameDataArray()[RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT)].pStdKeyFrame;
                RtQuatRotate(&iFrame->q, &ZaxisIK, fApplyAngle, rwCOMBINEPOSTCONCAT);

                CMatrix bodyMat(m_pPed->GetRwMatrix(), false);
                CMatrix rotMat;

                rotMat.SetTranslate(0.0f, 0.0f, 0.0f);
                rotMat.RotateX(-(IK_APPLY_ROT_WHOLEBODY_MULT * m_fSlopePitch));
                bodyMat *= rotMat;

                bodyMat.Translate(IK_WAIST_HEIGHT * CMaths::Sin(m_fSlopePitch) * m_pPed->GetMatrix().GetForward());
                bodyMat.Translate(0.0f, 0.0f, IK_ANKLE_HEIGHT / CMaths::Cos(m_fSlopeRoll) - IK_ANKLE_HEIGHT);
                bodyMat.UpdateRW();
                m_pPed->UpdateRwFrame();
            }
        }
        else
        {
            m_fSlopePitch = 0.0f;
        }

        if (m_fSlopeRoll > 0.01f || m_fSlopeRoll < -0.01f)
        {
            int32 boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT);
            RpHAnimBlendInterpFrame *iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;
            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneIndex];
            // y computed before x, as in PointGunInDirection
            float fFootY = pMatrix->at.y;
            float fFootX = pMatrix->at.x;
            float fFootYaw = CMaths::ATan2(fFootY, fFootX);
            fFootYaw = fFootYaw - m_pPed->GetCurrentHeading();
            fFootYaw = CGeneral::LimitRadianAngle(fFootYaw);

            RwV3d PitchAxis = {0.0f, CMaths::Cos(fFootYaw), CMaths::Sin(fFootYaw)};
            RtQuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_fSlopeRoll), rwCOMBINEPRECONCAT);

            boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT);
            iFrame = pAnimBlendClump->GetFrameDataArray()[boneIndex].pStdKeyFrame;
            pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneIndex];
            fFootY = pMatrix->at.y;
            fFootX = pMatrix->at.x;
            fFootYaw = CMaths::ATan2(fFootY, fFootX);
            fFootYaw = fFootYaw - m_pPed->GetCurrentHeading();
            fFootYaw = CGeneral::LimitRadianAngle(fFootYaw);

            PitchAxis.y = CMaths::Cos(fFootYaw);
            PitchAxis.z = CMaths::Sin(fFootYaw);
            RtQuatRotate(&iFrame->q, &PitchAxis, RADTODEG(m_fSlopeRoll), rwCOMBINEPRECONCAT);

            m_pPed->m_nPedFlags.bUpdateMatricesRequired = true;
        }
        else
        {
            m_fSlopeRoll = 0.0f;
        }
    }

    ClearFlag(PEDIK_SLOPE_PITCH);
}
