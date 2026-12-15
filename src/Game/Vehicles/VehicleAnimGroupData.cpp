// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "VehicleAnimGroupData.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimBlendHierarchy.h"
#include "../Animation/AnimManager.h"
#include "../Maths/Maths.h"

CVehicleAnimGroup CVehicleAnimGroupData::m_vehicleAnimGroups[NUM_VEHICLE_ANIM_GROUPS];

int CVehicleAnimGroup::GetGroup(const int index)
{
    int compressedIndex;
    switch (index)
    {
    case ANIM_VEH_ALIGN_LHS:
    case ANIM_VEH_ALIGN_RHS:
    case ANIM_VEH_ALIGNHI_LHS:
    case ANIM_VEH_ALIGNHI_RHS:
        compressedIndex = ANIM_VEH_TYPE_ALIGN;
        break;
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
        compressedIndex = ANIM_VEH_TYPE_OPEN_OUTSIDE_FRONT;
        break;
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
        compressedIndex = ANIM_VEH_TYPE_OPEN_OUTSIDE_REAR;
        break;
    case ANIM_VEH_GETIN_FRONT_LHS:
    case ANIM_VEH_GETIN_FRONT_RHS:
    case ANIM_VEH_GETIN_WINDOW:
        compressedIndex = ANIM_VEH_TYPE_TYPE_GETIN_FRONT;
        break;
    case ANIM_VEH_GETIN_REAR_LHS:
    case ANIM_VEH_GETIN_REAR_RHS:
        compressedIndex = ANIM_VEH_TYPE_TYPE_GETIN_REAR;
        break;
    case ANIM_VEH_PULLOUT_LHS:
    case ANIM_VEH_PULLOUT_RHS:
    case ANIM_VEH_PULLOUT_WINDOW:
        compressedIndex = ANIM_VEH_TYPE_PULLOUT;
        break;
    case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
        compressedIndex = ANIM_VEH_TYPE_CLOSE_INSIDE_FRONT;
        break;
    case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
        compressedIndex = ANIM_VEH_TYPE_CLOSE_INSIDE_REAR;
        break;
    case ANIM_VEH_SHUFFLE_LHS:
    case ANIM_VEH_SHUFFLE_RHS:
        compressedIndex = ANIM_VEH_TYPE_SHUFFLE;
        break;
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
        compressedIndex = ANIM_VEH_TYPE_GETOUT_FRONT;
        break;
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        compressedIndex = ANIM_VEH_TYPE_GETOUT_REAR;
        break;
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        compressedIndex = ANIM_VEH_TYPE_JACKED;
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
        compressedIndex = ANIM_VEH_TYPE_CLOSE_OUTSIDE_FRONT;
        break;
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
        compressedIndex = ANIM_VEH_TYPE_CLOSE_OUTSIDE_REAR;
        break;
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        compressedIndex = ANIM_VEH_TYPE_JUMPOUT;
        break;
    case ANIM_VEH_CLOSE_DOOR_ROLLING:
        compressedIndex = ANIM_VEH_TYPE_CLOSE_DOOR_ROLLING;
        break;
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        compressedIndex = ANIM_VEH_TYPE_FALL_OUT;
        break;
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
        compressedIndex = ANIM_VEH_TYPE_OPEN_OUTSIDE_LOCKED;
        break;
    }

    // libGTASA's DWARF names the switch's value compressedIndex (12) and the bit k (const int, 95); its column 95:14
    // puts the call right after `k(`, as here (an unspaced `k=` gives the same rows, `k = (int)` doesn't)
    const int k(CMaths::Pow(2.0f, compressedIndex));
    return (m_flags & k) ? m_secondGroup : m_firstGroup;
}

float CVehicleAnimGroup::ComputeCriticalBlendTime(const int index)
{
    switch (index)
    {
    case ANIM_VEH_ALIGN_LHS:
    case ANIM_VEH_ALIGN_RHS:
    case ANIM_VEH_ALIGNHI_LHS:
    case ANIM_VEH_ALIGNHI_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_REAR_RHS:
    case ANIM_VEH_GETIN_FRONT_LHS:
    case ANIM_VEH_GETIN_FRONT_RHS:
    case ANIM_VEH_GETIN_REAR_LHS:
    case ANIM_VEH_GETIN_REAR_RHS:
    case ANIM_VEH_GETIN_WINDOW:
        return m_criticalBlendTimes[GET_IN];
    case ANIM_VEH_JUMPOUT_LHS:
    case ANIM_VEH_JUMPOUT_RHS:
        return m_criticalBlendTimes[JUMP_OUT];
    case ANIM_VEH_GETOUT_FRONT_LHS:
    case ANIM_VEH_GETOUT_FRONT_RHS:
    case ANIM_VEH_GETOUT_REAR_LHS:
    case ANIM_VEH_GETOUT_REAR_RHS:
        return m_criticalBlendTimes[GET_OUT];
    case ANIM_VEH_JACKED_LHS:
    case ANIM_VEH_JACKED_RHS:
        return m_criticalBlendTimes[JACKED_OUT];
    case ANIM_VEH_FALL_OUT_LHS:
    case ANIM_VEH_FALL_OUT_RHS:
        return m_criticalBlendTimes[FALL_OUT];
    case ANIM_VEH_PULLOUT_LHS:
    case ANIM_VEH_PULLOUT_RHS:
    case ANIM_VEH_PULLOUT_WINDOW:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_INSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_INSIDE_REAR_RHS:
    case ANIM_VEH_SHUFFLE_LHS:
    case ANIM_VEH_SHUFFLE_RHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_FRONT_RHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_LHS:
    case ANIM_VEH_CLOSE_OUTSIDE_REAR_RHS:
    case ANIM_VEH_CLOSE_DOOR_ROLLING:
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_LHS:
    case ANIM_VEH_OPEN_OUTSIDE_LOCKED_RHS:
        return 0.0f;
    }

    return 0.0f;
}

CVector CVehicleAnimGroup::ComputeAnimDoorOffsets(const int offsetType)
{
    if (m_offsets[offsetType].MagnitudeSqr() == 0.0f)
    {
        int animID;
        switch (offsetType)
        {
        case ANIM_OFFSET_GET_IN_FRONT_DOOR:
            animID = ANIM_VEH_GETIN_FRONT_LHS;
            break;
        case ANIM_OFFSET_GET_IN_REAR_DOOR:
            animID = ANIM_VEH_GETIN_REAR_LHS;
            break;
        case ANIM_OFFSET_GET_IN_WINDOW:
            animID = ANIM_VEH_GETIN_WINDOW;
            break;
        case ANIM_OFFSET_GET_OUT_FRONT_DOOR:
            animID = ANIM_VEH_GETOUT_FRONT_LHS;
            break;
        case ANIM_OFFSET_GET_OUT_REAR_DOOR:
            animID = ANIM_VEH_GETOUT_REAR_LHS;
            break;
        case ANIM_OFFSET_JACKED_LHS:
            animID = ANIM_VEH_JACKED_LHS;
            break;
        case ANIM_OFFSET_JACKED_RHS:
            animID = ANIM_VEH_JACKED_RHS;
            break;
        }

        const int animGroup = GetGroup(animID);
        CAnimBlendStaticAssociation *pAnim =
            CAnimManager::GetAnimAssociation((AssocGroupId)animGroup, (AnimationId)animID);
        CAnimBlendHierarchy *pAnimBlendHierarchy = pAnim->GetAnimHierarchy();
        CAnimBlendSequence *pAnimBlendSequence = pAnimBlendHierarchy->GetAnimSequence(0);
        CAnimManager::UncompressAnimation(pAnimBlendHierarchy);

        if (pAnimBlendSequence->GetNumKeyFrames() > 0)
        {
#ifdef PLATFORM_PSP
            m_offsets[offsetType] = pAnimBlendSequence->GetEndTranslation();
#else
            CAnimBlendKeyFrame *pKF = &pAnimBlendSequence->GetKeyFrame(pAnimBlendSequence->GetNumKeyFrames() - 1);
            m_offsets[offsetType] = pKF->m_vecTranslation;
#endif
        }
    }

    return m_offsets[offsetType];
}
