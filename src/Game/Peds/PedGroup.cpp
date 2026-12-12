// CPedGroupDefaultTaskAllocatorChat::AllocateDefaultTasks (5f8180) reloads iNoOfPeds and pPedGroup at its second loop's
// exit in the original's order only while CTaskComplexSequence's constructor (TaskBasic.h) is in buckets 0-5 of C2's
// constant table, that is its symbol number mod 64. With its locals in the DWARF's order (membership and
// pGroupIntelligence first) iNoOfPeds takes the live-range id of the first unused constant let go, so the constructor
// has to go before the constants 5, 6 and 7, which the unrolled first loop always has. That's six numbers wide and no
// source can widen it. The includes are Android's PedGroup.cpp's, in its order, ModelIndices.h too since Vehicle.h
// includes VehicleModelInfo.h as Android's does. TaskAttack.h, Events.h and PedIntelligence.h first: Events.h brought
// the other two in until it stopped including them (evh3), and TaskAttack.h's symbols put the constructor in that range
// under the real precompiled header (pay9, 2026-11-21; before it, TaskGoTo.h stood ahead of TaskBasic.h here for the
// same reason), so a header change ahead of TaskBasic.h in this
// unit had -4..+1 of room after pay9 and has -3..+2 by crU's cwprobe on main 85dc4753c after #3777
// (docs/symptoms/2026-11-17-0148). Ours names Android's MI_GANG_DRINK and MI_GANG_SMOKE otherwise: the two externs
// below stand in. VehicleModelInfo.h right after Events.h, where Vehicle.h brought it in before it stopped including
// it (the original's copy order, cpo3): that keeps every symbol number the constructor's window depends on.
// PedAttractor.h ahead of Events.h, where the original's layout places it: CPedTaskPair() (5f6150) is PedGroup.obj's
// first copy, ahead of Events.h's (5f6170-5f6410). TaskAttack.h, which the file uses (CTaskComplexKillPedOnFoot), is
// first for its IL, where Android's file has it after TaskCarUtils.h (it has no copies here): it reaches Placeable.h
// (PedModelInfo.h to Camera.h) ahead of PedAttractor.h's <vector>, which keeps 5f8180 and GetClosestGroupPed in cl's
// later round, as in the original. Which header gave the original's unit that IL isn't known
#include "../Task/TaskAttack.h"
#include "PedAttractor.h"
#include "../Event/Events.h"
#include "PedIntelligence.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "PedGroup.h"
// TaskAnims.h here, where the original's layout places it: CTaskSimpleChat's copies (5f65a0-5f6650) come after
// PedGroup.h's (to 5f6590) and ahead of TaskBasic.h's (from 5f6660). It moves AllocateDefaultTasks' (5f8180)
// constructor -7, paid by Events.h's queue declarations (+6): net -1, inside PedGroup's -1..+4 room (now -0..+5)
#include "../Task/TaskAnims.h"
// World.h, fxSystem.h, Pools.h and TaskBasic.h after PedGroup.h and TaskAnims.h, in Android's order of the four, where
// Android's file has them after Camera.h, population.h, ModelIndices.h and taskallocator.h: with #4061's header bodies
// and declarations (cmk, cmk2, hdr) that keeps AllocateDefaultTasks' (5f8180) CTaskComplexSequence constructor in its
// window (hdr: of the includes moved up to just ahead of TaskBasic.h, only fxSystem.h and TaskCarAccessories.h keep it;
// of TaskBasic.h's own places, only the file's last). PedGroup.h brought Pools.h in through PedAttractor.h until
// PedAttractor.h stopped including it (evh5); since then the constructor needs Pools.h and World.h ahead of it too.
// PedGroup.obj has no copies from World.h or Pools.h, so their place doesn't move one
#include "../Core/World.h"
#include "../Effects/fxSystem.h"
#include "../Core/Pools.h"
#include "../Task/TaskBasic.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Core/Camera.h"
#include "../ModelInfo/ModelInfo.h"
#include "pedplacement.h"
#include "population.h"
#include "../Control/script.h"
#include "../Event/EventTypes.h"
#include "../EventHandler/EventHandler.h"
#include "../Core/ModelIndices.h"
#include "../FrontEnd/Radar.h"
#include "Ped.h"
#include "copped.h"
#include "../Ragdoll/IKChain.h"
#include "../Weapons/Weapon.h"
#include "../Task/TaskAllocator/formation.h"
#include "../Task/TaskAllocator/taskallocator.h"
// VisibilityPlugins.h after taskallocator.h, where Android's file has it after population.h: with Entity.h's
// GetCollisionProcessed body that keeps AllocateDefaultTasks' (5f8180) symbol numbers in its window
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskFlee.h"
#include "../Task/TaskGangs.h"
#include "../Task/TaskGoTo.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskSeekEntity.h"
#include "../Vehicles/Vehicle.h"
#include "../Audio/PC/GlobalSpeechContexts.h"

const float CPedGroupMembership::ms_fMaxSeparation = 60.0f;
const float CPedGroupMembership::ms_fPlayerGroupMaxSeparation = 120.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PedGroup.cpp has 22 of their 22 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// The bare ints: the member subscripts in CPedGroupIntelligence::Process are the members 0 to 7 written out one by
// one, and the rest are task arguments (durations in milliseconds, wander directions out of 8, the passenger wait's
// count) and random chances, each used once and written as literals by Android too.

CPedGroupMembership::CPedGroupMembership()
{
    for (int i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        m_pMembers[i] = NULL;
    }
    m_fMaxSeparation = ms_fMaxSeparation;
}

CPedGroupMembership::CPedGroupMembership(const CPedGroupMembership &src)
{
    From(src);
}

CPedGroupMembership::~CPedGroupMembership()
{
    Flush();
}

void CPedGroupMembership::Flush()
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i])
            RemoveMember(i);
    }
}

void CPedGroupMembership::RemoveAllFollowers(bool bLeaveMissionPeds)
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i] && i != LEADER)
        {
            if (bLeaveMissionPeds && m_pMembers[i]->GetCharCreatedBy() == MISSION_CHAR)
                continue;
            RemoveMember(i);
        }
    }
}

void CPedGroupMembership::RemoveNFollowers(Int32 N)
{
    int i;
    for (i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i] && N > 0 && m_pMembers[i]->GetCharCreatedBy() != MISSION_CHAR)
        {
            RemoveMember(i);
            N--;
        }
    }
}

void CPedGroupMembership::From(const CPedGroupMembership &src)
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        AddMember(src.m_pMembers[i], i);
    }
    m_pPedGroup = src.m_pPedGroup;
    m_fMaxSeparation = src.m_fMaxSeparation;
}

int32 CPedGroupMembership::GetObjectForPedToHold()
{
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);

    if (randNum < 33)
    {
        return MI_GANG_SMOKE;
    }
    else if (randNum < 66)
    {
        return MI_GANG_DRINK;
    }

    return -1;
}

void CPedGroupMembership::SetLeader(CPed *pLeader)
{
    if (IsFollower(pLeader))
    {
        RemoveMember(pLeader);
    }

    if (m_pMembers[LEADER])
    {
        RemoveMember(LEADER);
    }

    AddMember(pLeader, LEADER);

    if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
    {
        CWeapon *currWeapon = pLeader->GetWeapon();
        if (currWeapon->GetWeaponType() == WEAPONTYPE_UNARMED)
        {
            int32 modelIndex = GetObjectForPedToHold();
            if (modelIndex != -1)
            {
                pLeader->GiveObjectToPedToHold(modelIndex, true);
            }
        }
    }
}

void CPedGroupMembership::AddFollower(CPed *pFollower)
{
    pFollower->m_nPedFlags.bHasGroupDriveTask = false;

    if (GetLeader() && GetLeader()->GetPlayerData())
    {
        pFollower->m_nPedFlags.bDrownsInWater = false;
    }

    if (!IsMember(pFollower))
    {
        int iSlot = -1;
        int i;
        for (i = 0; i < LEADER; i++)
        {
            if (m_pMembers[i] == NULL)
            {
                iSlot = i;
                break;
            }
        }

        if (iSlot != -1)
        {
            AddMember(pFollower, iSlot);
            if (m_pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                CWeapon *currWeapon = pFollower->GetWeapon();
                if (currWeapon->GetWeaponType() == WEAPONTYPE_UNARMED)
                {
                    int32 modelIndex = GetObjectForPedToHold();
                    if (modelIndex != -1)
                    {
                        pFollower->GiveObjectToPedToHold(modelIndex, true);
                    }
                }
            }
        }
    }
}

void CPedGroupMembership::RemoveMember(CPed *pMember)
{
    int iSlot = -1;
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (pMember == m_pMembers[i])
        {
            iSlot = i;
            break;
        }
    }
    if (iSlot != -1)
        RemoveMember(iSlot);
}

CPed *CPedGroupMembership::GetLeader() const
{
    return m_pMembers[LEADER];
}

CPed *CPedGroupMembership::GetMember(const int i) const
{
    return m_pMembers[i];
}

bool CPedGroupMembership::IsLeader(const CPed *pLeader) const
{
    return pLeader && m_pMembers[LEADER] == pLeader;
}

bool CPedGroupMembership::IsFollower(const CPed *pFollower) const
{
    // Accepted as the original's: VL, Android's own unused declaration
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
    // libGTASA's b has no location (declared, unused): Android's early returns, which are 41 bytes
    // off with cl (and move the three functions that inline this). Its i is at function scope, as here (fmrn: same
    // bytes). That mobile's text declares an unused b at all hints that an earlier revision used it as the result
    bool b = false;
    int i;
    if (pFollower)
    {
        for (i = 0; i < LEADER; i++)
        {
            if (m_pMembers[i] == pFollower)
            {
                b = true;
                break;
            }
        }
    }
    return b;
}

bool CPedGroupMembership::IsMember(const CPed *pMember) const
{
    return IsFollower(pMember) || IsLeader(pMember);
}

int CPedGroupMembership::CountMembers() const
{
    int iCountResult = 0;
    for (int i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i])
            iCountResult++;
    }
    return iCountResult;
}

int CPedGroupMembership::CountMembersExcludingLeader() const
{
    int iCountResult = 0;
    for (int i = 0; i < LEADER; i++)
    {
        if (m_pMembers[i])
            iCountResult++;
    }
    return iCountResult;
}

void CPedGroupMembership::Process()
{
    int i;
    for (i = 0; i < MAX_NUM_MEMBERS; i++)
    {
        if (m_pMembers[i] && !m_pMembers[i]->IsAlive())
        {
            if (i == LEADER && m_pMembers[i]->IsPlayer())
            {
            }
            else
            {
                RemoveMember(i);
            }
        }
    }

    if (GetLeader() == NULL)
    {
        AppointNewLeader();
    }

    if (GetLeader())
    {
        for (i = 0; i < LEADER; i++)
        {
            CPed *pFollower = m_pMembers[i];
            if (pFollower && !pFollower->m_nPedFlags.bNeverLeavesGroup)
            {
                CVector vDiff;
                vDiff.FromSubtract(pFollower->GetPosition(), GetLeader()->GetPosition());
                if (vDiff.MagnitudeSqr() > m_fMaxSeparation * m_fMaxSeparation &&
                    pFollower->GetAreaCode() == GetLeader()->GetAreaCode())
                {
                    RemoveMember(i);
                }
            }
        }
    }
}

void CPedGroupMembership::AppointNewLeader()
{
    if (m_pMembers[LEADER] == NULL)
    {
        int i;
        int iSlot = -1;
        for (i = 0; i < LEADER; i++)
        {
            if (m_pMembers[i])
            {
                iSlot = i;
                break;
            }
        }

        if (iSlot != -1)
        {
            CPed *pNewLeader = m_pMembers[iSlot];
            RemoveMember(iSlot);
            AddMember(pNewLeader, LEADER);
        }
    }
}

void CPedGroupMembership::RemoveMember(const int iSlot)
{
    CPed *pPed = m_pMembers[iSlot];
    if (pPed)
        CLEAN_UP_REFERENCE(pPed, (CEntity **)&m_pMembers[iSlot]);

    if (!m_pMembers[iSlot]->IsPlayer())
    {
        if (m_pMembers[iSlot]->m_nPedFlags.bClearRadarBlipOnDeath)
        {
            CRadar::ClearBlipForEntity(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(m_pMembers[iSlot]));
            m_pMembers[iSlot]->m_nPedFlags.bClearRadarBlipOnDeath = false;
        }
        m_pMembers[iSlot]->GetPedIntelligence()->RestorePedDecisionMakerType();

        if (GetLeader() && GetLeader()->GetPlayerData())
        {
            m_pMembers[iSlot]->m_nPedFlags.bDrownsInWater = true;
        }
    }
    m_pMembers[iSlot] = NULL;
}

void CPedGroupMembership::AddMember(CPed *pPed, const int iSlot)
{
    m_pMembers[iSlot] = pPed;
    REGREF(pPed, (CEntity **)&m_pMembers[iSlot]);

    // the original looks through the player group's followers and does nothing with the result: probably an assert
    if (this != CPedGroups::ms_groups[0].GetGroupMembership())
        CPedGroups::ms_groups[0].GetGroupMembership()->IsFollower(pPed);

    if (!m_pMembers[iSlot]->IsPlayer())
    {
        m_pMembers[iSlot]->GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_GROUPMEMBER);
    }
}

void CPedGroupDefaultTaskAllocatorFollowAnyMeans::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexFollowLeaderAnyMeans(
                    pPedGroup, membership.GetLeader(), CVector(vOffset.x, vOffset.y, 0.0f));
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexWanderGang(
                PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true, CTaskComplexWander::ms_fTargetRadius);
    }
}

void CPedGroupDefaultTaskAllocatorFollowLimited::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexFollowLeaderInFormation(
                    pPedGroup, membership.GetLeader(), CVector(vOffset.x, vOffset.y, 0.0f), 10.0f);
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexWanderGang(
                PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true, CTaskComplexWander::ms_fTargetRadius);
    }
}

void CPedGroupDefaultTaskAllocatorStandStill::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed &&
            (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed))
        {
            pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexBeStill;
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed &&
        (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed))
    {
        pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = new CTaskComplexBeStill;
    }
}

void CPedGroupDefaultTaskAllocatorChat::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    int pedSlots[CPedGroupMembership::MAX_NUM_MEMBERS];
    int iNoOfPeds = 0;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (membership.GetMember(i))
        {
            pedSlots[iNoOfPeds] = i;
            iNoOfPeds++;
        }
    }

    // each member walks back to where it stands now and faces its current heading, then the members take turns:
    // one chats while the others stand still, for as many turns as there are members (the sequence repeats)
    CTaskComplexSequence tasks[CPedGroupMembership::MAX_NUM_MEMBERS];

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iSlot = pedSlots[i];
        const CPed *pMember = membership.GetMember(iSlot);
        tasks[iSlot].AddTask(new CTaskComplexGoToPointAndStandStill(
            PEDMOVE_WALK, pMember->GetPosition(), CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
            CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
        tasks[iSlot].AddTask(new CTaskSimpleAchieveHeading(pMember->GetCurrentHeading(),
                                                           CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                           CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        tasks[iSlot].SetRepeatMode(CTaskComplexSequence::REPEAT_FOREVER);
    }

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iTalker = CGeneral::GetRandomNumberInRange(0, iNoOfPeds);
        const int iTime = CGeneral::GetRandomNumberInRange(3000, 6000);
        int j;
        for (j = 0; j < iNoOfPeds; j++)
        {
            const int iSlot = pedSlots[j];
            if (iTalker == j)
            {
                tasks[iSlot].AddTask(new CTaskSimpleChat(iTime));
            }
            else
            {
                tasks[iSlot].AddTask(new CTaskSimpleStandStill(iTime, false, false, 8.0f));
            }
        }
    }

    for (i = 0; i < iNoOfPeds; i++)
    {
        const int iSlot = pedSlots[i];
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[iSlot].m_pPed == pPed)
        {
            pGroupIntelligence->m_defaultPedTaskPairs[iSlot].m_pTask = tasks[iSlot].Clone();
        }
    }
}

void CPedGroupDefaultTaskAllocatorRandom::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed)
        {
            if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[i].m_pPed == pPed)
            {
                const CVector2D &vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask = new CTaskComplexGangFollower(
                    pPedGroup, membership.GetLeader(), i, CVector(vOffset.x, vOffset.y, 0.0f), 10.0f);

                CTaskComplexGangFollower *pFollowTask =
                    (CTaskComplexGangFollower *)pGroupIntelligence->m_defaultPedTaskPairs[i].m_pTask;
                if (pPedGroup->m_followLeader)
                {
                    pFollowTask->SetFollowLeader(true);
                }
                else
                {
                    pFollowTask->SetFollowLeader(false);
                }
            }
        }
    }

    if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed)
    {
        if (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed)
            pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask =
                new CTaskComplexGangLeader(pPedGroup);
    }
}

void CPedGroupDefaultTaskAllocatorSitInLeaderCar::AllocateDefaultTasks(CPedGroup *pPedGroup, CPed *pPed) const
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = pPedGroup->GetGroupIntelligence();

    CPed *pLeader = membership.GetLeader();
    if (pLeader)
    {
        CVehicle *pVehicle = pLeader->m_pMyVehicle;
        if (pVehicle)
        {
            CTaskComplexSequence *pLeaderTask = new CTaskComplexSequence;
            pLeaderTask->AddTask(new CTaskComplexEnterCarAsDriver(pVehicle));
            pLeaderTask->AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, false));
            if (pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed &&
                (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pPed == pPed))
            {
                pGroupIntelligence->m_defaultPedTaskPairs[CPedGroupMembership::LEADER].m_pTask = pLeaderTask;
            }
            else
            {
                delete pLeaderTask;
            }

            const int iNoOfSeats = pVehicle->m_nMaxPassengers;
            int iSeat = 0;
            int iMember;
            for (iMember = 0; iMember < CPedGroupMembership::LEADER; iMember++)
            {
                CPed *pFollower = membership.GetMember(iMember);
                if (pFollower && iSeat < iNoOfSeats)
                {
                    const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, iSeat);
                    CTaskComplexSequence *pFollowerTask = new CTaskComplexSequence;
                    pFollowerTask->AddTask(new CTaskComplexEnterCarAsPassenger(pVehicle, iTargetDoor, false));
                    pFollowerTask->AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, false));
                    if (pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pPed &&
                        (pPed == NULL || pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pPed == pPed))
                    {
                        pGroupIntelligence->m_defaultPedTaskPairs[iMember].m_pTask = pFollowerTask;
                    }
                    else
                    {
                        delete pFollowerTask;
                    }
                    iSeat++;
                }
            }
        }
    }
}

CPedGroupDefaultTaskAllocatorFollowAnyMeans CPedGroupDefaultTaskAllocators::ms_followAnyMeansAllocator;
CPedGroupDefaultTaskAllocatorFollowLimited CPedGroupDefaultTaskAllocators::ms_followLimitedAllocator;
CPedGroupDefaultTaskAllocatorStandStill CPedGroupDefaultTaskAllocators::ms_standStillAllocator;
CPedGroupDefaultTaskAllocatorChat CPedGroupDefaultTaskAllocators::ms_chatAllocator;
CPedGroupDefaultTaskAllocatorRandom CPedGroupDefaultTaskAllocators::ms_randomAllocator;
CPedGroupDefaultTaskAllocatorSitInLeaderCar CPedGroupDefaultTaskAllocators::ms_sitInLeaderCarAllocator;

const CPedGroupDefaultTaskAllocator *CPedGroupDefaultTaskAllocators::Get(const int iType)
{
    const CPedGroupDefaultTaskAllocator *p = NULL;
    switch (iType)
    {
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS:
        p = &ms_followAnyMeansAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED:
        p = &ms_followLimitedAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL:
        p = &ms_standStillAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_CHAT:
        p = &ms_chatAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM:
        p = &ms_randomAllocator;
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_SIT_IN_LEADER_CAR:
        p = &ms_sitInLeaderCarAllocator;
        break;
    }
    return p;
}

CPedGroupIntelligence::CPedGroupIntelligence()
    : m_iDecisionMaker(CDecisionMakerTypes::DEFAULT_DECISION_MAKER),
      m_iSequenceTaskID(-1)
{
    for (int i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_pedTaskPairs[i].m_pPed = NULL;
        m_pedTaskPairs[i].m_pTask = NULL;

        m_secondaryPedTaskPairs[i].m_pPed = NULL;
        m_secondaryPedTaskPairs[i].m_pTask = NULL;

        m_scriptCommandPedTaskPairs[i].m_pPed = NULL;
        m_scriptCommandPedTaskPairs[i].m_pTask = NULL;

        m_defaultPedTaskPairs[i].m_pPed = NULL;
        m_defaultPedTaskPairs[i].m_pTask = NULL;
    }
    m_pDefaultTaskAllocator = &CPedGroupDefaultTaskAllocators::ms_standStillAllocator;
    m_pPrimaryTaskAllocator = NULL;
    m_pEventResponseTaskAllocator = NULL;
}

CPedGroupIntelligence::~CPedGroupIntelligence()
{
    Flush();
}

void CPedGroupIntelligence::SetGroupDecisionMakerType(const int iDecisionMaker)
{
    m_iDecisionMaker = iDecisionMaker;
}

void CPedGroupIntelligence::Flush()
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_pedTaskPairs[i].Flush();
        m_secondaryPedTaskPairs[i].Flush();
        m_defaultPedTaskPairs[i].Flush();
        m_scriptCommandPedTaskPairs[i].Flush();
    }

    if (m_pHighestPriorityEvent == m_pCurrentEvent)
    {
        delete m_pHighestPriorityEvent;
        m_pCurrentEvent = m_pHighestPriorityEvent = NULL;
    }
    else
    {
        delete m_pCurrentEvent;
        m_pCurrentEvent = NULL;
        delete m_pHighestPriorityEvent;
        m_pHighestPriorityEvent = NULL;
    }

    delete m_pPrimaryTaskAllocator;
    m_pPrimaryTaskAllocator = NULL;
    delete m_pEventResponseTaskAllocator;
    m_pEventResponseTaskAllocator = NULL;
    m_iDecisionMaker = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    m_iSequenceTaskID = -1;
}

void CPedGroupIntelligence::SetDefaultTaskAllocatorType(const int iType)
{
    SetDefaultTaskAllocator(CPedGroupDefaultTaskAllocators::Get(iType));
}

void CPedGroupIntelligence::SetDefaultTaskAllocator(const CPedGroupDefaultTaskAllocator *p)
{
    m_pDefaultTaskAllocator = p;
    ComputeDefaultTasks(NULL);
}

void CPedGroupIntelligence::SetPrimaryTaskAllocator(CTaskAllocator *p)
{
    delete m_pPrimaryTaskAllocator;
    m_pPrimaryTaskAllocator = p;
}

void CPedGroupIntelligence::SetEventResponseTaskAllocator(CTaskAllocator *p)
{
    delete m_pEventResponseTaskAllocator;
    m_pEventResponseTaskAllocator = p;
}

// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
// libGTASA has no else here: its DWARF has rEventGroupEvent (868), pSourceEntity (893), pBaseEvent
// (910) and pReporter (911) at function scope, with no lexical block, and the tests are at depth 1 (rows 862:5, 871:5,
// 880:5, 894:5, 912:5, an `if(` spelling); an r15c splice of the flat form gives its code and every scope (nst2). The
// `else` after the first test's `return false` keeps that test's copy of the return, which the tests before the
// `push ebx` jump back to, as the original has it. Flat, cl keeps the IsMember test's copy instead: 72 bytes off from
// +12, and four other functions of this file move; `!= true`/`== false` tests, nested pSourceEntity tests, a braced
// IsMember return, `!(... == ...)`, and Android's one `||` block for the two Clone arms (127 bytes) don't change that
bool CPedGroupIntelligence::AddEvent(CEvent &rEvent)
{
    if (rEvent.GetEventType() != CEventTypes::EVENT_GROUP_EVENT)
        return false;
    else
    {
        CEventGroupEvent &rEventGroupEvent = (CEventGroupEvent &)rEvent;
        if (!rEventGroupEvent.AffectsPedGroup(m_pPedGroup))
            return false;
        if (!rEventGroupEvent.GetBaseEvent()->AffectsPedGroup(m_pPedGroup))
            return false;

        CEntity *pSourceEntity = rEventGroupEvent.GetBaseEvent()->GetSourceEntity();
        if (pSourceEntity && pSourceEntity->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pSourcePed = (CPed *)pSourceEntity;
            if (m_pPedGroup->GetGroupMembership()->IsMember(pSourcePed))
                return false;
        }

        CEvent *pBaseEvent = rEventGroupEvent.GetBaseEvent();
        CPed *pReporter;
        if (pBaseEvent->HasEditableResponse())
        {
            CEventEditableResponse *pEventEditableResponse = (CEventEditableResponse *)pBaseEvent;
            pEventEditableResponse->ComputeResponseTaskType(m_pPedGroup);
            if (!pEventEditableResponse->WillRespond())
                return false;
        }

        if (m_pHighestPriorityEvent == NULL)
        {
            m_pHighestPriorityEvent = (CEventGroupEvent *)rEvent.Clone();
            return true;
        }
        if (rEventGroupEvent.BaseEventTakesPriorityOverBaseEvent(*m_pHighestPriorityEvent))
        {
            delete m_pHighestPriorityEvent;
            m_pHighestPriorityEvent = (CEventGroupEvent *)rEvent.Clone();
            return true;
        }
        return false;
    }
}

void CPedGroupIntelligence::SetEventResponseTask(CPed *pPed, const bool bMain, const CTask &TaskMain,
                                                 const bool bSecondary, const CTask &TaskSecondary, const int iSlot)
{
    if (bMain)
    {
        SetTask(pPed, TaskMain, m_pedTaskPairs, -1, false);
    }
    if (bSecondary)
    {
        SetTask(pPed, TaskSecondary, m_secondaryPedTaskPairs, iSlot, false);
    }
}

void CPedGroupIntelligence::SetScriptCommandTask(CPed *pPed, const CTask &Task)
{
    SetTask(pPed, Task, m_scriptCommandPedTaskPairs, -1, true);
}

void CPedGroupIntelligence::SetDefaultTask(CPed *pPed, const CTask &Task)
{
    SetTask(pPed, Task, m_defaultPedTaskPairs, -1, false);
}

void CPedGroupIntelligence::SetTask(CPed *pPed, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce)
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            if (p[i].m_pTask && (bForce || p[i].m_pTask->GetTaskType() != Task.GetTaskType()))
            {
                CTask *pTask = p[i].m_pTask;
                p[i].m_pTask = Task.Clone();
                p[i].m_iSlot = iSlot;
                delete pTask;
            }
            else if (p[i].m_pTask == NULL)
            {
                p[i].m_pTask = Task.Clone();
                p[i].m_iSlot = iSlot;
            }
            return;
        }
    }
}

void CPedGroupIntelligence::SetTask(Int32 Index, const CTask &Task, CPedTaskPair *p, const int iSlot, const bool bForce)
{
    if (p[Index].m_pTask && (bForce || p[Index].m_pTask->GetTaskType() != Task.GetTaskType()))
    {
        CTask *pTask = p[Index].m_pTask;
        p[Index].m_pTask = Task.Clone();
        p[Index].m_iSlot = iSlot;
        delete pTask;
    }
    else if (p[Index].m_pTask == NULL)
    {
        p[Index].m_pTask = Task.Clone();
        p[Index].m_iSlot = iSlot;
    }
}

const CTask *CPedGroupIntelligence::GetTaskMain(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_scriptCommandPedTaskPairs);
    if (pTask == NULL)
        pTask = GetTask(pPed, m_pedTaskPairs);
    if (pTask == NULL)
        pTask = GetTask(pPed, m_defaultPedTaskPairs);
    return pTask;
}

const CTask *CPedGroupIntelligence::GetTaskSecondary(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_secondaryPedTaskPairs);
    return pTask;
}

int CPedGroupIntelligence::GetTaskSecondarySlot(CPed *pPed) const
{
    const int iSlot = GetTaskSlot(pPed, m_secondaryPedTaskPairs);
    return iSlot;
}

const CTask *CPedGroupIntelligence::GetTaskScriptCommand(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_scriptCommandPedTaskPairs);
    return pTask;
}

const CTask *CPedGroupIntelligence::GetTaskDefault(CPed *pPed) const
{
    CTask *pTask = GetTask(pPed, m_defaultPedTaskPairs);
    return pTask;
}

CTask *CPedGroupIntelligence::GetTask(CPed *pPed, const CPedTaskPair *p) const
{
    CTask *pTask = NULL;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            pTask = p[i].m_pTask;
            break;
        }
    }
    return pTask;
}

int CPedGroupIntelligence::GetTaskSlot(CPed *pPed, const CPedTaskPair *p) const
{
    int iSlot = -1;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (p[i].m_pPed == pPed)
        {
            iSlot = p[i].m_iSlot;
            break;
        }
    }
    return iSlot;
}

bool CPedGroupIntelligence::ReportFinishedTask(const CPed *pPed, const CTask &finishedTask)
{
    bool b;
    b = ReportFinishedTask(pPed, finishedTask, m_scriptCommandPedTaskPairs);
    if (!b)
    {
        b = ReportFinishedTask(pPed, finishedTask, m_pedTaskPairs);
    }
    if (!b)
    {
        ReportFinishedTask(pPed, finishedTask, m_secondaryPedTaskPairs);
        ReportFinishedTask(pPed, finishedTask, m_defaultPedTaskPairs);
    }
    return b;
}

bool CPedGroupIntelligence::ReportFinishedTask(const CPed *pPed, const CTask &finishedTask, CPedTaskPair *pPedTaskPairs)
{
    bool bFoundTask = false;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPedTaskPairs[i].m_pPed == pPed && pPedTaskPairs[i].m_pTask &&
            finishedTask.GetTaskType() == pPedTaskPairs[i].m_pTask->GetTaskType())
        {
            delete pPedTaskPairs[i].m_pTask;
            pPedTaskPairs[i].m_pTask = NULL;
            bFoundTask = true;
            break;
        }
    }
    return bFoundTask;
}

void CPedGroupIntelligence::ReportAllTasksFinished()
{
    ReportAllTasksFinished(m_pedTaskPairs);
    ReportAllTasksFinished(m_scriptCommandPedTaskPairs);
    ReportAllTasksFinished(m_secondaryPedTaskPairs);
}

void CPedGroupIntelligence::ReportAllBarScriptTasksFinished()
{
    ReportAllTasksFinished(m_pedTaskPairs);
    ReportAllTasksFinished(m_secondaryPedTaskPairs);
}

void CPedGroupIntelligence::ReportAllTasksFinished(CPedTaskPair *pPedTaskPairs)
{
    for (Int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPedTaskPairs[i].m_pTask)
        {
            delete pPedTaskPairs[i].m_pTask;
            pPedTaskPairs[i].m_pTask = NULL;
        }
    }
}

bool CPedGroupIntelligence::IsGroupResponding() const
{
    bool bResult = false;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (m_pedTaskPairs[i].m_pPed && m_pedTaskPairs[i].m_pTask)
        {
            bResult = true;
            break;
        }
        if (m_secondaryPedTaskPairs[i].m_pPed && m_secondaryPedTaskPairs[i].m_pTask)
        {
            bResult = true;
            break;
        }
    }
    return bResult;
}

bool CPedGroupIntelligence::IsCurrentEventValid() const
{
    if (m_pCurrentEvent && m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP)
    {
        CEventPlayerCommandToGroupAttack *p = (CEventPlayerCommandToGroupAttack *)m_pCurrentEvent->GetBaseEvent();
        if (p->GetSourceEntity() && p->GetSourceEntity()->GetIsTypePed())
        {
            CPed *pTarget = (CPed *)p->GetSourceEntity();
            if (m_pPedGroup->GetGroupMembership()->IsMember(pTarget))
            {
                return false;
            }
        }
    }
    return true;
}

void CPedGroupIntelligence::ComputeScriptCommandTasks()
{
    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

    CPedTaskPair scriptCommandPedTaskPairs[CPedGroupMembership::MAX_NUM_MEMBERS];
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        scriptCommandPedTaskPairs[i].m_pPed = m_scriptCommandPedTaskPairs[i].m_pPed;
        scriptCommandPedTaskPairs[i].m_pTask = m_scriptCommandPedTaskPairs[i].m_pTask;

        if (membership.GetMember(i) != m_scriptCommandPedTaskPairs[i].m_pPed)
        {
            scriptCommandPedTaskPairs[i].m_pPed = membership.GetMember(i);

            scriptCommandPedTaskPairs[i].m_pTask = GetTask(membership.GetMember(i), m_scriptCommandPedTaskPairs);
        }
    }

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (m_scriptCommandPedTaskPairs[i].m_pTask)
        {
            if (GetTask(m_scriptCommandPedTaskPairs[i].m_pPed, scriptCommandPedTaskPairs) == NULL)
            {
                delete m_scriptCommandPedTaskPairs[i].m_pTask;
                m_scriptCommandPedTaskPairs[i].m_pPed = NULL;
                m_scriptCommandPedTaskPairs[i].m_pTask = NULL;
            }
        }
    }

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        m_scriptCommandPedTaskPairs[i].m_pPed = scriptCommandPedTaskPairs[i].m_pPed;
        m_scriptCommandPedTaskPairs[i].m_pTask = scriptCommandPedTaskPairs[i].m_pTask;
    }
}

void CPedGroupIntelligence::ProcessIgnorePlayerGroup()
{
    if (FindPlayerWanted()->m_EverybodyBackOff)
    {
        const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

        bool bInvolvesPlayer = false;

        if (m_pCurrentEvent && m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTRY_EXIT)
        {
            return;
        }
        if (m_pCurrentEvent && m_pCurrentEvent->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER)
        {
            return;
        }

        if (FindPlayerPed() == membership.GetLeader())
        {
            bInvolvesPlayer = true;
        }
        else if (m_pCurrentEvent)
        {
            CEntity *pSource = m_pCurrentEvent->GetBaseEvent()->GetSourceEntity();
            if (pSource && pSource->GetIsTypePed())
            {
                CPed *pSourcePed = (CPed *)pSource;
                CPedGroup *pSourcePedGroup = CPedGroups::GetPedsGroup(pSourcePed);
                if (pSourcePedGroup && pSourcePedGroup->GetGroupMembership()->GetLeader() == FindPlayerPed())
                {
                    bInvolvesPlayer = true;
                }
            }
        }

        if (bInvolvesPlayer && m_pCurrentEvent)
        {
            delete m_pCurrentEvent;
            m_pCurrentEvent = NULL;
            delete m_pEventResponseTaskAllocator;
            m_pEventResponseTaskAllocator = NULL;
            FlushTasks(m_pedTaskPairs, NULL);
            FlushTasks(m_secondaryPedTaskPairs, NULL);
        }
    }
}

// The resync loop is written out member by member: as an 8-pass `for`, which cl unrolls into the same stores, the
// last pass sets bResync and falls into its test (`mov al, 1`) where the original jumps straight to the true side
// (fin, 2026-11-13; as AdditionalOptionInput's loops, symptom 2026-11-13-0356). libGTASA's rows are Android's loop
// (1497-1502); Android's text with `int i;` ahead of it, a Bool8 or MAX_NUM_MEMBERS as the bound is still 2 bytes off
void CPedGroupIntelligence::Process()
{
    ProcessIgnorePlayerGroup();

    const CPedGroupMembership &membership = *m_pPedGroup->GetGroupMembership();

    if (m_pCurrentEvent && m_pPrimaryTaskAllocator == NULL && (!IsGroupResponding() || !IsCurrentEventValid()))
    {
        delete m_pCurrentEvent;
        m_pCurrentEvent = NULL;
        delete m_pEventResponseTaskAllocator;
        m_pEventResponseTaskAllocator = NULL;
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
    // libGTASA's DWARF has a loop counter i here and bResync constant 1 where it's live: Android's
    // for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++) loop. cl unrolls that loop into these same eight
    // tests, but after the last store it tests bResync again (mov al, 1; cmp al, bl) where the original jumps past
    // the test: 11 bytes at +164
    bool bResync = false;
    if (membership.GetMember(0) != m_pedTaskPairs[0].m_pPed)
    {
        m_pedTaskPairs[0].m_pPed = membership.GetMember(0);
        m_secondaryPedTaskPairs[0].m_pPed = membership.GetMember(0);
        m_defaultPedTaskPairs[0].m_pPed = membership.GetMember(0);
        bResync = true;
    }
    if (membership.GetMember(1) != m_pedTaskPairs[1].m_pPed)
    {
        m_pedTaskPairs[1].m_pPed = membership.GetMember(1);
        m_secondaryPedTaskPairs[1].m_pPed = membership.GetMember(1);
        m_defaultPedTaskPairs[1].m_pPed = membership.GetMember(1);
        bResync = true;
    }
    if (membership.GetMember(2) != m_pedTaskPairs[2].m_pPed)
    {
        m_pedTaskPairs[2].m_pPed = membership.GetMember(2);
        m_secondaryPedTaskPairs[2].m_pPed = membership.GetMember(2);
        m_defaultPedTaskPairs[2].m_pPed = membership.GetMember(2);
        bResync = true;
    }
    if (membership.GetMember(3) != m_pedTaskPairs[3].m_pPed)
    {
        m_pedTaskPairs[3].m_pPed = membership.GetMember(3);
        m_secondaryPedTaskPairs[3].m_pPed = membership.GetMember(3);
        m_defaultPedTaskPairs[3].m_pPed = membership.GetMember(3);
        bResync = true;
    }
    if (membership.GetMember(4) != m_pedTaskPairs[4].m_pPed)
    {
        m_pedTaskPairs[4].m_pPed = membership.GetMember(4);
        m_secondaryPedTaskPairs[4].m_pPed = membership.GetMember(4);
        m_defaultPedTaskPairs[4].m_pPed = membership.GetMember(4);
        bResync = true;
    }
    if (membership.GetMember(5) != m_pedTaskPairs[5].m_pPed)
    {
        m_pedTaskPairs[5].m_pPed = membership.GetMember(5);
        m_secondaryPedTaskPairs[5].m_pPed = membership.GetMember(5);
        m_defaultPedTaskPairs[5].m_pPed = membership.GetMember(5);
        bResync = true;
    }
    if (membership.GetMember(6) != m_pedTaskPairs[6].m_pPed)
    {
        m_pedTaskPairs[6].m_pPed = membership.GetMember(6);
        m_secondaryPedTaskPairs[6].m_pPed = membership.GetMember(6);
        m_defaultPedTaskPairs[6].m_pPed = membership.GetMember(6);
        bResync = true;
    }
    if (membership.GetMember(7) != m_pedTaskPairs[7].m_pPed)
    {
        m_pedTaskPairs[7].m_pPed = membership.GetMember(7);
        m_secondaryPedTaskPairs[7].m_pPed = membership.GetMember(7);
        m_defaultPedTaskPairs[7].m_pPed = membership.GetMember(7);
        bResync = true;
    }

    if (bResync)
    {
        if (m_pPrimaryTaskAllocator)
        {
            m_pPrimaryTaskAllocator->AllocateTasks(this);
        }
        else
        {
            ComputeDefaultTasks(NULL);
            ComputeScriptCommandTasks();
            if (m_pCurrentEvent)
            {
                if (m_pEventResponseTaskAllocator)
                {
                    FlushTasks(m_pedTaskPairs, NULL);
                    m_pEventResponseTaskAllocator->AllocateTasks(this);
                }
                else
                {
                    m_pEventResponseTaskAllocator = ComputeEventResponseTasks();
                }
            }
        }
    }

    CEvent *pNewEvent = NULL;
    if (m_pHighestPriorityEvent)
    {
        if (m_pCurrentEvent == NULL ||
            ((m_pHighestPriorityEvent->GetBaseEvent()->GetEventType() !=
                  m_pCurrentEvent->GetBaseEvent()->GetEventType() ||
              m_pHighestPriorityEvent->GetBaseEvent()->CanBeInterruptedBySameEvent()) &&
             m_pHighestPriorityEvent->BaseEventTakesPriorityOverBaseEvent(*m_pCurrentEvent)))
        {
            delete m_pCurrentEvent;
            m_pCurrentEvent = m_pHighestPriorityEvent;
            m_pHighestPriorityEvent = NULL;
            delete m_pEventResponseTaskAllocator;
            m_pEventResponseTaskAllocator = NULL;
            m_pEventResponseTaskAllocator = ComputeEventResponseTasks();
        }
        else if (m_pHighestPriorityEvent->GetBaseEvent()->GetEventType() ==
                     m_pCurrentEvent->GetBaseEvent()->GetEventType() &&
                 m_pHighestPriorityEvent->GetBaseEvent()->CanBeInterruptedBySameEvent())
        {
            pNewEvent = m_pHighestPriorityEvent->Clone();
        }
    }

    if (m_pPrimaryTaskAllocator && m_pPrimaryTaskAllocator->ProcessGroup(this) == NULL)
    {
        delete m_pPrimaryTaskAllocator;
        m_pPrimaryTaskAllocator = NULL;
    }

    if (m_pHighestPriorityEvent && m_pCurrentEvent != m_pHighestPriorityEvent)
    {
        delete m_pHighestPriorityEvent;
        m_pHighestPriorityEvent = NULL;
    }

    if (m_pPrimaryTaskAllocator == NULL && m_pCurrentEvent && m_pEventResponseTaskAllocator)
    {
        m_pEventResponseTaskAllocator->ProcessGroup(this);
    }

    if (pNewEvent)
    {
        AddEvent(*pNewEvent);
        delete pNewEvent;
    }
}

CTaskAllocator *CPedGroupIntelligence::ComputeEventResponseTasks()
{
    FlushTasks(m_pedTaskPairs, NULL);
    FlushTasks(m_secondaryPedTaskPairs, NULL);

    return CGroupEventHandler::ComputeEventResponseTasks(*m_pCurrentEvent, m_pPedGroup);
}

void CPedGroupIntelligence::ComputeDefaultTasks(CPed *pPed)
{
    FlushTasks(m_defaultPedTaskPairs, pPed);
    m_pDefaultTaskAllocator->AllocateDefaultTasks(m_pPedGroup, pPed);
}

void CPedGroupIntelligence::FlushTasks(CPedTaskPair *a, CPed *pPed)
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        if (pPed == NULL || a[i].m_pPed == pPed)
        {
            if (a[i].m_pTask)
            {
                delete a[i].m_pTask;
            }
            a[i].m_pTask = NULL;
        }
    }
}

CTaskAllocator *CGroupEventHandler::ComputeEventResponseTasks(const CEventGroupEvent &rEventGroupEvent,
                                                              CPedGroup *pPedGroup)
{
    CTaskAllocator *pAllocator = NULL;
    const CEvent &rEvent = *rEventGroupEvent.GetBaseEvent();
    CPed *pOriginatorPed = rEventGroupEvent.GetDistressedPed();
    switch (rEvent.GetEventType())
    {
    case CEventTypes::EVENT_LEADER_ENTERED_CAR_AS_DRIVER:
        pAllocator = ComputeResponseLeaderEnteredCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_EXITED_CAR_AS_DRIVER:
        pAllocator = ComputeResponseLeaderExitedCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_QUIT_ENTERING_CAR_AS_DRIVER:
        pAllocator = ComputeResponsLeaderQuitEnteringCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEADER_ENTRY_EXIT:
        pAllocator = ComputeResponseLeaderEnterExit(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_HATE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_DISLIKE:
        pAllocator = ComputeResponsePedThreat(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_ACQUAINTANCE_PED_LIKE:
    case CEventTypes::EVENT_ACQUAINTANCE_PED_RESPECT:
        pAllocator = ComputeResponsePedFriend(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SEEN_COP:
        pAllocator = ComputeResponseSeenCop(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DAMAGE:
        pAllocator = ComputeResponseDamage(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SEXY_PED:
        pAllocator = ComputeResponseSexyPed(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_GUN_AIMED_AT:
        pAllocator = ComputeResponseGunAimedAt(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_SHOT_FIRED:
        pAllocator = ComputeResponseShotFired(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DRAGGED_OUT_CAR:
        pAllocator = ComputeResponseDraggedOutCar(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_VEHICLE_DAMAGE_WEAPON:
    case CEventTypes::EVENT_VEHICLE_DAMAGE_COLLISION:
        pAllocator = ComputeResponseVehicleDamage(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_NEW_GANG_MEMBER:
        pAllocator = ComputeResponseNewGangMember(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP:
    case CEventTypes::EVENT_PLAYER_COMMAND_TO_GROUP_GATHER:
        pAllocator = ComputeResponsePlayerCommand(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_DANGER:
        pAllocator = ComputeResponseDanger(rEvent, pPedGroup, pOriginatorPed);
        break;
    case CEventTypes::EVENT_LEAN_ON_CAR:
        pAllocator = ComputeLeanOnVehicleResponse(rEvent, pPedGroup, pOriginatorPed);
        break;
    default:
        break;
    }
    return pAllocator;
}

// (cfirst, 2026-11-17) Matches with the first loop's bound written constant-first (was FAKEMATCH #2707, below), which
// numbers the inlined SetTask's temporaries so its compare calls Task.GetTaskType() first, as the original does, where
// the out-of-line copy (5f7540) calls m_pTask's first; the dead debug-flag block wl12b had there is gone.
// (wl12b, 2026-11-15) Matched with a dead debug-flag block ahead of the followers' SetDefaultTask. KeepIt round either
// call or m_pTask, the `!=` written the other way round, a task pointer local and 1-48 unused locals didn't; the other
// notes are in #2707 (closed).
// (frm, 2026-11-13) Both bForceFront locals are set to true in an `if`, not as `a && b` (whose false-path store of
// 0 counts a fifth frame reference), which gives the original's stack slots.
// The matching build also compiles it for CPedGroupIntelligence::GetGroupSequenceTaskID's out-of-line copy (5f6580),
// which only it emits.
CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderEnteredCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                    CPed *pOriginatorPed)
{
    const CEventLeaderEnteredCarAsDriver &rEventLeaderEnteredCar = (const CEventLeaderEnteredCarAsDriver &)rEvent;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const int iGroupTaskType = rEventLeaderEnteredCar.GetResponseTaskType();
    const int iSequenceTaskID = pIntelligence->GetGroupSequenceTaskID();

    const int iNoOfMembers = membership.CountMembersExcludingLeader();
    CPed *pLeader = membership.GetLeader();
    if (pLeader == NULL)
    {
        return NULL;
    }

    CVehicle *pVehicle = rEventLeaderEnteredCar.GetVehicle();
    if (pVehicle == NULL)
    {
        return NULL;
    }

    const int iNoOfSeats = pVehicle->m_nMaxPassengers;

    // the followers in seat order: mission peds first
    CPed *orderedMembership[CPedGroupMembership::LEADER];
    int i;
    int iNumPeds = 0;
    // Accepted as the original's under class U (#3296, 2026-11-20; was FAKEMATCH #2707): libGTASA's rows have nothing
    // for any of the three loop headers (each loop is unrolled: 1765's stores, 1770/1772's tests), so the bound's
    // spelling can't be seen, and cl rejects Android's in all three. The bound constant-first, where Android has `i <
    // CPedGroupMembership::LEADER` (libGTASA unrolls the loop, so no row decides): no code of its own, it numbers the
    // inlined SetTask's temporaries so its compare calls Task.GetTaskType() first, as the original does. One or two of
    // the three loops written so match; all three or none don't (an invented dead debug-flag block stood in for it
    // before)
    for (i = 0; CPedGroupMembership::LEADER > i; i++)
    {
        orderedMembership[i] = NULL;
    }
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && pFollower->GetCharCreatedBy() == MISSION_CHAR)
        {
            orderedMembership[iNumPeds] = pFollower;
            iNumPeds++;
        }
    }
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && pFollower->GetCharCreatedBy() != MISSION_CHAR)
        {
            orderedMembership[iNumPeds] = pFollower;
            iNumPeds++;
        }
    }

    int iSeat = 0;
    int iMember = 0;
    // a second GetLeader(), not pLeader: GVN removes the load only after LoopSimplify, and the block it keeps
    // before the while loop places the split outer header where the original's latch compares `cmp #6; blt`
    CPed *pLastFollower = membership.GetLeader();
    while (iMember < CPedGroupMembership::LEADER)
    {
        CPed *pFollower = orderedMembership[iMember];
        iMember++;
        if (pFollower)
        {
            if (iSeat < iNoOfSeats)
            {
                if (iGroupTaskType == CTaskTypes::TASK_GROUP_ENTER_CAR_AND_PERFORM_SEQUENCE && iSequenceTaskID >= 0 &&
                    iSequenceTaskID < CTaskSequences::MAX_NUM_SEQUENCE_TASKS &&
                    !CTaskSequences::ms_taskSequence[iSequenceTaskID].IsEmpty())
                {
                    // a lone follower takes the front passenger seat of a car (not of a bike or quad) unless another
                    // group member or a ped that can't be dragged out already sits there
                    bool bForceFront = false;
                    if (membership.CountMembersExcludingLeader() == 1 &&
                        pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                        pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE)
                    {
                        bForceFront = true;
                    }
                    if (bForceFront)
                    {
                        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pFollower &&
                            (membership.IsMember(pVehicle->pPassengers[0]) ||
                             pVehicle->pPassengers[0]->m_nPedFlags.bDontDragMeOutCar))
                        {
                            bForceFront = false;
                        }
                    }

                    CTaskComplexSequence taskEventResponse;
                    taskEventResponse.AddTask(
                        new CTaskComplexEnterCarAsPassengerWait(pVehicle, pLastFollower, bForceFront, 6));
                    taskEventResponse.AddTask(new CTaskComplexUseSequence(iSequenceTaskID));
                    pIntelligence->SetEventResponseTask(pFollower, true, taskEventResponse, false, CTaskSimpleNone(),
                                                        -1);
                }
                else
                {
                    bool bForceFront = false;
                    if (membership.CountMembersExcludingLeader() == 1 &&
                        pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                        pVehicle->GetVehicleType() != VEHICLE_TYPE_QUADBIKE)
                    {
                        bForceFront = true;
                    }
                    if (bForceFront)
                    {
                        if (pVehicle->pPassengers[0] && pVehicle->pPassengers[0] != pFollower &&
                            (membership.IsMember(pVehicle->pPassengers[0]) ||
                             pVehicle->pPassengers[0]->m_nPedFlags.bDontDragMeOutCar))
                        {
                            bForceFront = false;
                        }
                    }

                    CTaskComplexEnterCarAsPassengerWait taskEnterCar(pVehicle, pLastFollower, bForceFront, 6);
                    pIntelligence->SetEventResponseTask(pFollower, true, taskEnterCar, false, CTaskSimpleNone(), -1);

                    if (!pFollower->m_nPedFlags.bHasGroupDriveTask)
                    {
                        pFollower->m_nPedFlags.bHasGroupDriveTask = true;

                        CTaskComplexSequence taskSequence;
                        taskSequence.AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, true));
                        const CTask *pTaskDefault = pIntelligence->GetTaskDefault(pFollower);
                        if (pTaskDefault)
                        {
                            taskSequence.AddTask(pTaskDefault->Clone());
                        }
                        pIntelligence->SetDefaultTask(pFollower, taskSequence);
                    }
                }
                pLastFollower = pFollower;
                iSeat++;
            }
            else
            {
                CTaskComplexLeaveAnyCar taskLeaveAnyCar(0, true, false);
                pIntelligence->SetEventResponseTask(pFollower, true, taskLeaveAnyCar, false, CTaskSimpleNone(), -1);
            }
        }
    }

    if (!pLeader->IsPlayer() && !pLeader->m_nPedFlags.bHasGroupDriveTask)
    {
        pLeader->m_nPedFlags.bHasGroupDriveTask = true;

        CTaskComplexSequence taskSequence;
        taskSequence.AddTask(new CTaskSimpleCarDrive(pVehicle, NULL, true));
        const CTask *pTaskDefault = pIntelligence->GetTaskDefault(pLeader);
        if (pTaskDefault)
        {
            taskSequence.AddTask(pTaskDefault->Clone());
        }
        pIntelligence->SetDefaultTask(pLeader, taskSequence);
    }

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderExitedCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                   CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            CVehicle *pVeh = pFollower->m_pMyVehicle;
            if (pVeh == NULL || !pFollower->m_nPedFlags.bInVehicle || pVeh != membership.GetLeader()->m_pMyVehicle)
            {
                CTaskComplexEnterCarAsPassengerWait *pEnterTask =
                    (CTaskComplexEnterCarAsPassengerWait *)pFollower->GetPedIntelligence()->FindTaskByType(
                        CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT);
                pVeh = NULL;
                if (pEnterTask)
                {
                    pVeh = pEnterTask->GetTargetVehicle();
                }
                if (pVeh == NULL)
                {
                    CTaskComplexEnterCarAsPassenger *pEnterCarTask =
                        (CTaskComplexEnterCarAsPassenger *)pFollower->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pEnterCarTask)
                    {
                        pVeh = pEnterCarTask->GetTargetVehicle();
                    }
                }
            }

            if (pVeh)
            {
                // The add keeps the compares on i32, so the chain merges without a uxtb (see IsCarSlowJackRequired, TaskCarUtils.cpp).
                if (pVeh->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_COACH ||
                    pVeh->pHandling->AnimGroup + ANIM_VEH_STD == ANIM_VEH_BUS)
                {
                    if (pVeh->m_fxSysEngFire && pVeh->m_fxSysEngFire->GetPlayStatus() == 0)
                    {
                        CTaskComplexSequence task;
                        task.AddTask(new CTaskComplexLeaveCarAsPassengerWait(pVeh));
                        task.AddTask(new CTaskComplexSmartFleeEntity(
                            pVeh, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold));
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                    else
                    {
                        CTaskComplexLeaveCarAsPassengerWait task(pVeh);
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
                else
                {
                    if (pVeh->m_fxSysEngFire && pVeh->m_fxSysEngFire->GetPlayStatus() == 0)
                    {
                        // the range is the DWARF's (the inlined call's min and max are constants); the code
                        // adds i * 500 + 250, so the other 500 is unconfirmed: (i + 1) * 500 and i * 500 + 500
                        // compile alike
                        const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                        CTaskComplexSequence task;
                        task.AddTask(new CTaskComplexLeaveCar(pVeh, 0, iDelay, false, false));
                        task.AddTask(new CTaskComplexSmartFleeEntity(
                            pVeh, false, 15.0f, CTaskComplexSmartFleeEntity::ms_iFleeTime,
                            CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                            CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold));
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                    else
                    {
                        const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                        CTaskComplexLeaveCar task(pVeh, 0, iDelay, false, false);
                        pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsLeaderQuitEnteringCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                        CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower)
        {
            if (pFollower->m_nPedFlags.bInVehicle && pFollower->m_pMyVehicle)
            {
                CTaskComplexLeaveCar task(pFollower->m_pMyVehicle, 0, i * 500, true, false);
                pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
            }
            else
            {
                CVehicle *pVeh = NULL;
                CTaskComplexEnterCarAsPassengerWait *pEnterTask =
                    (CTaskComplexEnterCarAsPassengerWait *)pFollower->GetPedIntelligence()->FindTaskByType(
                        CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_WAIT);
                if (pEnterTask)
                {
                    pVeh = pEnterTask->GetTargetVehicle();
                }

                if (pVeh == NULL)
                {
                    CTaskComplexEnterCarAsPassenger *pEnterCarTask =
                        (CTaskComplexEnterCarAsPassenger *)pFollower->GetPedIntelligence()->FindTaskByType(
                            CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
                    if (pEnterCarTask)
                    {
                        pVeh = pEnterCarTask->GetTargetVehicle();
                    }
                }

                if (pVeh)
                {
                    const int iDelay = (i + 1) * 500 + CGeneral::GetRandomNumberInRange(-250, 250);
                    CTaskComplexLeaveCar task(pVeh, 0, iDelay, false, false);
                    pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseLeaderEnterExit(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                   CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    const CEventLeaderEntryExit &rEventAreaCode = (const CEventLeaderEntryExit &)rEvent;

    CPed *pLeader = membership.GetLeader();
    if (!pLeader)
        return pAllocator;

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = membership.GetMember(i);
        if (pFollower && !pFollower->m_nPedFlags.bInVehicle)
        {
            CTaskSimpleWaitUntilLeaderAreaCodesMatch task(pLeader);
            if (task.ProcessPed(pFollower))
            {
                pFollower->SetUsesCollision(true);
            }
            else
            {
                pIntelligence->SetEventResponseTask(pFollower, true, task, false, CTaskSimpleNone(), -1);
            }
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePedThreat(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventAcquaintancePed &rEventPedThreat = (const CEventAcquaintancePed &)rEvent;
    const int iGroupTaskType = rEventPedThreat.GetResponseTaskType();
    CPed *pThreatPed = rEventPedThreat.GetAcquaintancePed();
    if (pThreatPed)
    {
        if (pPedGroup->GetGroupMembership()->IsMember(pThreatPed))
            return NULL;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_STARE_AT_PED:
            pAllocator = ComputeStareResponse(pPedGroup, pThreatPed, pOriginatorPed, 99999999, 0);
            break;
        case CTaskTypes::TASK_GROUP_HASSLE_THREAT:
            pAllocator = ComputeHassleThreatResponse(pPedGroup, pThreatPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_HASSLE_THREAT_PASSIVE:
            pAllocator = ComputeHassleThreatResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        case CTaskTypes::TASK_GROUP_DRIVEBY:
            pAllocator = ComputeDrivebyResponse(pPedGroup, pThreatPed, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePedFriend(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventAcquaintancePed &rEventPedFriend = (const CEventAcquaintancePed &)rEvent;
    const int iGroupTaskType = rEventPedFriend.GetResponseTaskType();
    CPed *pFriendPed = rEventPedFriend.GetAcquaintancePed();
    if (pFriendPed)
    {
        if (pPedGroup == &CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup])
            return NULL;
        if (CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(pFriendPed))
            return NULL;
        if (pFriendPed == pPedGroup->m_lastPedRespondedTo)
            return NULL;
        if (pPedGroup->GetGroupMembership()->IsMember(pFriendPed))
            return NULL;
            switch (iGroupTaskType)
            {
            case CTaskTypes::TASK_GROUP_PARTNER_DEAL:
                pAllocator = ComputeDoDealResponse(pPedGroup, pFriendPed, pOriginatorPed);
                break;
            case CTaskTypes::TASK_GROUP_PARTNER_GREET:
                pAllocator = ComputeGreetResponse(pPedGroup, pFriendPed, pOriginatorPed);
                break;
            default:
                break;
            }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseSeenCop(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventSeenCop &rEventSeenCop = (const CEventSeenCop &)rEvent;
    const int iGroupTaskType = rEventSeenCop.GetResponseTaskType();
    CPed *pInflictorPed = rEventSeenCop.GetAcquaintancePed();

    switch (iGroupTaskType)
    {
    case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
        pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
        break;
    case CTaskTypes::TASK_GROUP_FLEE_THREAT:
        pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
        break;
    case CTaskTypes::TASK_GROUP_HAND_SIGNAL:
        pAllocator = ComputeHandSignalResponse(pPedGroup, pInflictorPed, pOriginatorPed);
        break;
    default:
        break;
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseSexyPed(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventSexyPed &rEventSexyPed = (const CEventSexyPed &)rEvent;
    const int iGroupTaskType = rEventSexyPed.GetResponseTaskType();
    CPed *pSexyPed = rEventSexyPed.GetSexyPed();
    if (pSexyPed)
    {
        if (pPedGroup->GetGroupMembership()->IsMember(pSexyPed) || pPedGroup == &CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup] || CPedGroups::ms_groups[FindPlayerPed()->GetPlayerData()->m_PlayerGroup].GetGroupMembership()->IsMember(pSexyPed))
            return NULL;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_STARE_AT_PED:
        {
            int32 timeout = CGeneral::GetRandomNumberInRange(3000, 5000);
            pAllocator = ComputeStareResponse(pPedGroup, pSexyPed, pOriginatorPed, timeout, 1000);
            break;
        }
        case CTaskTypes::TASK_GROUP_HASSLE_SEXY_PED:
            pAllocator = ComputeHassleSexyPedResponse(pPedGroup, pSexyPed, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseGunAimedAt(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                              CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEventGunAimedAt &rEventGunAimedAt = (CEventGunAimedAt &)rEvent;
    CEntity *pInflictor = rEventGunAimedAt.GetSourceEntity();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;

        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && pInflictorPed->IsPlayer())
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && !pLeader->GetWeapon()->IsTypeMelee())
            {
                if (!pLeader->GetPedIntelligence()->IsFriendlyWith(*pInflictorPed))
                {
                    rEventGunAimedAt.SetResponseTaskType(CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC);
                }
            }
        }

        const int iGroupTaskType = rEventGunAimedAt.GetResponseTaskType();
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseShotFired(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                             CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventGunShot &rEventGunShot = (const CEventGunShot &)rEvent;
    const int iGroupTaskType = rEventGunShot.GetResponseTaskType();
    CEntity *pInflictor = rEventGunShot.GetFiringEntity();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDraggedOutCar(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventDraggedOutCar &rEventDragged = (const CEventDraggedOutCar &)rEvent;
    const int iGroupTaskType = rEventDragged.GetResponseTaskType();
    CEntity *pInflictor = rEventDragged.GetDraggingPed();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            if (pInflictorPed->IsPlayer() && pOriginatorPed &&
                pOriginatorPed->GetPedIntelligence()->Respects(*pInflictorPed) &&
                pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            }
            else
            {
                pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            }
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, false);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        case CTaskTypes::TASK_GROUP_EXIT_CAR:
            pAllocator = ComputeResponseLeaderExitedCar(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDamage(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEventDamage &rEventDamage = (CEventDamage &)rEvent;
    const int iGroupTaskType = rEventDamage.GetResponseTaskType();
    CEntity *pInflictor = rEventDamage.GetInflictor();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;

        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP && pInflictorPed->IsPlayer())
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && !pLeader->GetWeapon()->IsTypeMelee())
            {
                if (!pLeader->GetPedIntelligence()->IsFriendlyWith(*pInflictorPed))
                {
                    rEventDamage.SetResponseTaskType(CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC);
                }
            }
        }

        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_KILL_PLAYER_BASIC:
            pAllocator = ComputeKillPlayerBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseVehicleDamage(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CTaskAllocator *pAllocator = NULL;
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    const CEventVehicleDamage &rEventDamage = (const CEventVehicleDamage &)rEvent;
    const int iGroupTaskType = rEventDamage.GetResponseTaskType();
    CEntity *pInflictor = rEventDamage.GetInflictor();
    if (pInflictor && pInflictor->GetType() == ENTITY_TYPE_PED)
    {
        CPed *pInflictorPed = (CPed *)pInflictor;
        switch (iGroupTaskType)
        {
        case CTaskTypes::TASK_GROUP_KILL_THREATS_BASIC:
            pAllocator = ComputeKillThreatsBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_KILL_PLAYER_BASIC:
            pAllocator = ComputeKillPlayerBasicResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_FLEE_THREAT:
            pAllocator = ComputeFleePedResponse(pPedGroup, pInflictorPed, pOriginatorPed, true);
            break;
        case CTaskTypes::TASK_GROUP_USE_MEMBER_DECISION:
            pAllocator = ComputeMemberResponses(rEvent, pPedGroup, pOriginatorPed);
            break;
        case CTaskTypes::TASK_GROUP_DRIVEBY:
            pAllocator = ComputeDrivebyResponse(pPedGroup, pInflictorPed, pOriginatorPed);
            break;
        default:
            break;
        }
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseNewGangMember(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CPed *pNewPed = ((const CEventNewGangMember &)rEvent).m_pPed;
    CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (pMembership->IsMember(pNewPed))
    {
        CTaskComplexSequence taskSeq;

        taskSeq.AddTask(new CTaskComplexLeaveAnyCar(0, false, true));
        taskSeq.AddTask(new CTaskComplexGangJoinRespond(true));

        if (pMembership->GetLeader() == FindPlayerPed(0))
        {
            CTaskSimpleGoToPoint *pTask2 =
                new CTaskSimpleGoToPoint(PEDMOVE_RUN, FindPlayerPed(0)->GetPosition(), 3.0f, true, false);
            taskSeq.AddTask(pTask2);
        }

        pIntelligence->SetEventResponseTask(pNewPed, true, taskSeq, false, CTaskSimpleNone(), -1);
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeResponsePlayerCommand(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    const CEventPlayerCommandToGroup &rEventPlyrCommand = (const CEventPlayerCommandToGroup &)rEvent;
    const int iGroupTaskType = rEventPlyrCommand.GetResponseTaskType();
    CPed *pSourcePed = rEventPlyrCommand.GetSourcePed();
    const int iCommandType = rEventPlyrCommand.GetCommandType();

    CTaskAllocator *p = NULL;
    switch (iCommandType)
    {
    case CEventPlayerCommandToGroup::GROUP_COMMAND_ATTACK:
        if (pSourcePed)
        {
            int iOtherGroupID = -1;
            CPedGroup *pOtherGroup = CPedGroups::GetPedsGroup(pSourcePed);
            if (pOtherGroup)
            {
                iOtherGroupID = CPedGroups::GetGroupId(pOtherGroup);
            }
            p = new CTaskAllocatorPlayerCommandAttack(pSourcePed, iOtherGroupID, pSourcePed->GetPedType());
        }
        break;
    case CEventPlayerCommandToGroup::GROUP_COMMAND_GATHER:
        p = ComputeResponseGather(rEvent, pPedGroup, pOriginatorPed);
        break;
    default:
        break;
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseGather(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    CTaskAllocator *p = NULL;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            TTaskComplexSeekEntityStandard task(pOriginatorPed, 50000, 1000, 7.5f,
                                                TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true,
                                                true);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeResponseDanger(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                          CPed *pOriginatorPed)
{
    const CEventDanger &eventDanger = (const CEventDanger &)rEvent;
    const int iGroupTaskType = eventDanger.GetResponseTaskType();  // unused: the switch reads it again
    CEntity *pSourceEntity = eventDanger.GetSourceEntity();

    if (!pSourceEntity || !pSourceEntity->GetIsTypePed())
    {
        return NULL;
    }

    CTaskAllocator *p = NULL;

    const int iTaskType = eventDanger.GetResponseTaskType();
    switch (iTaskType)
    {
    case CTaskTypes::TASK_GROUP_FLEE_THREAT:
        p = ComputeFleePedResponse(pPedGroup, (CPed *)pSourceEntity, pOriginatorPed, false);
        break;
    default:
        break;
    }
    return p;
}

CTaskAllocator *CGroupEventHandler::ComputeLeanOnVehicleResponse(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                                 CPed *pOriginatorPed)
{
    CPedGroupMembership *pMembership = pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CPed *pLeader = pMembership->GetLeader();
    if (pLeader)
    {
        CTaskGoToVehicleAndLean task(((const CEventLeanOnVehicle &)rEvent).m_pVehicle,
                                     ((const CEventLeanOnVehicle &)rEvent).m_time);
        pIntelligence->SetEventResponseTask(pLeader, true, task, false, CTaskSimpleNone(), -1);
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeKillThreatsBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                    CPed *pOriginatorPed, bool8 bDamageOriginator)
{
    CTaskAllocator *pAllocator = NULL;
    if (IsKillTaskAppropriate(pPedGroup, pThreatPed))
    {
        if (pPedGroup->GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
        {
            pAllocator = new CTaskAllocatorKillThreatsBasicRandomGroup(pThreatPed);
        }
        else
        {
            pAllocator = new CTaskAllocatorKillThreatsBasic(pThreatPed);
        }
    }
    else
    {
        pAllocator = ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
    }
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeDrivebyResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed)
{
    CTaskAllocatorKillThreatsDriveby *pAllocator = new CTaskAllocatorKillThreatsDriveby(pThreatPed);
    return pAllocator;
}

CTaskAllocator *CGroupEventHandler::ComputeKillPlayerBasicResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                   CPed *pOriginatorPed, bool8 bDamageOriginator)
{
    if (!pThreatPed)
        return NULL;

    if (!IsKillTaskAppropriate(pPedGroup, pThreatPed))
    {
        // Class RV (#3296, 2026-11-20): PC returns the flee response's allocator. The call at 5fb6b5 goes straight to the
        // epilogue with its eax, while libGTASA (and Android's text) discards it and returns NULL.
        return ComputeFleePedResponse(pPedGroup, pThreatPed, pOriginatorPed, false);
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CTaskComplexKillPedOnFoot task(pThreatPed, -1, 0, 0, 0, 1);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeStareResponse(CPedGroup *pPedGroup, CPed *pPedToStareAt,
                                                         CPed *pOriginatorPed, int32 timeout, int32 timeoutBias)
{
    if (pPedToStareAt == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pPedToStareAt->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() > 64.0f)
    {
        return NULL;
    }

    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            int32 timeBias = CGeneral::GetRandomNumberInRange(-timeoutBias, timeoutBias);
            CTaskComplexStareAtPed task(pPedGroup, pPedToStareAt, timeout + timeBias);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHassleThreatResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                                CPed *pOriginatorPed, const bool bBeAggressive)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pThreatPed->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() > 144.0f)
    {
        return NULL;
    }

    if (pThreatPed->m_nPedFlags.bInVehicle && pThreatPed->m_pMyVehicle &&
        pThreatPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        if (!bBeAggressive)
        {
            for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
            {
                CPed *pMember = membership.GetMember(i);
                if (pMember)
                {
                    if (pThreatPed->m_pMyVehicle->GetSpareHasslePosId() != -1)
                    {
                        CTaskGangHassleVehicle task(pThreatPed->m_pMyVehicle, -1, bBeAggressive, 0.25f, 0.65f);
                        pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                    }
                }
            }
        }
    }
    else
    {
        for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember)
            {
                if (bBeAggressive)
                {
                    CTaskGangHasslePed task(pThreatPed, GANG_HASSLE_ATTACK, 12000, 20000);
                    pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
                else
                {
                    CTaskGangHasslePed task(pThreatPed, GANG_HASSLE_ABUSE, 12000, 20000);
                    pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
                }
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHassleSexyPedResponse(CPedGroup *pPedGroup, CPed *pSexyPed,
                                                                 CPed *pOriginatorPed)
{
    if (!pSexyPed)
        return NULL;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        if (CGeneral::GetRandomNumberInRange(0, 100) > 75)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember)
            {
                CTaskGangHasslePed task(pSexyPed, GANG_HASSLE_EYE_UP, 8000, 12000);
                pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeFleePedResponse(CPedGroup *pPedGroup, CPed *pThreatPed, CPed *pOriginatorPed,
                                                           bool8 bDamageOriginator)
{
    if (pThreatPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    if (membership.GetLeader() == NULL ||
        (pThreatPed->GetPosition() - membership.GetLeader()->GetPosition()).MagnitudeSqr() > 64.0f)
    {
        return NULL;
    }
    else
    {
        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = membership.GetMember(i);
            if (pMember)
            {
                // the result isn't used (the DWARF gives the range: 3000, 6000)
                const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
                CTaskComplexSmartFleeEntity task(pThreatPed, false, 60.0f, 10000,
                                                 CTaskComplexSmartFleeEntity::ms_iEntityPosCheckPeriod,
                                                 CTaskComplexSmartFleeEntity::ms_fEntityPosChangeThreshold);
                pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
            }
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeDoDealResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_WANDER) == NULL)
    {
        return NULL;
    }

    if (pPedGroup->GetGroupMembership()->GetLeader() == NULL ||
        pPedGroup->GetGroupMembership()->GetLeader()->GetMoveState() != PEDMOVE_STILL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedType() == PEDTYPE_PLAYER1 || pFriendPed->GetPedType() == PEDTYPE_PLAYER2)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    if (smallestDistSq < 4.0f * 4.0f || smallestDistSq > 10.0f * 10.0f)
    {
        return NULL;
    }

    // the value is unconfirmed: it's only seen as the task's and the event's 0.0f
    float d = 0.0f;
    CTaskComplexPartnerDeal task("CompDoDealResp", pFriendPed, true, d, CVector(0.0f, 0.0f, 0.0f));
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    CEventCreatePartnerTask event(CTaskComplexPartner::PT_DRUG_DEAL, pMemberClosest, false, d);
    pFriendPed->GetPedIntelligence()->AddEvent(event, false);

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember != pMemberClosest)
        {
            const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
            g_ikChainMan.LookAt("CompDoDealResp", pMember, pMemberClosest, time, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeGreetResponse(CPedGroup *pPedGroup, CPed *pFriendPed, CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_WANDER) == NULL)
    {
        return NULL;
    }

    if (pPedGroup->GetGroupMembership()->GetLeader() == NULL ||
        pPedGroup->GetGroupMembership()->GetLeader()->GetMoveState() != PEDMOVE_STILL)
    {
        return NULL;
    }

    if (pFriendPed->GetPedType() == PEDTYPE_PLAYER1 || pFriendPed->GetPedType() == PEDTYPE_PLAYER2)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    if (smallestDistSq < 4.0f * 4.0f || smallestDistSq > 10.0f * 10.0f)
    {
        return NULL;
    }

    int32 greetType = CGeneral::GetRandomNumberInRange(0, 6);  // one of the six greetings, PT_GREET_A to F
    // the value is unconfirmed: it's only seen as the task's and the event's 0.0f
    float d = 0.0f;
    CTaskComplexPartnerGreet task("CompGreetResp", pFriendPed, true, d, greetType, CVector(0.0f, 0.0f, 0.0f));
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    CEventCreatePartnerTask event(greetType + CTaskComplexPartner::PT_GREET_A, pMemberClosest, false, d);
    pFriendPed->GetPedIntelligence()->AddEvent(event, false);

    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember != pMemberClosest)
        {
            const int32 time = CGeneral::GetRandomNumberInRange(3000, 6000);
            g_ikChainMan.LookAt("CompGreetResp", pMember, pMemberClosest, time, BONETAG_HEAD, NULL, true,
                                LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
        }
    }

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeHandSignalResponse(CPedGroup *pPedGroup, CPed *pThreatPed,
                                                              CPed *pOriginatorPed)
{
    if (!pThreatPed)
        return NULL;

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && !pMember->IsPlayer())
        {
            CTaskComplexSignalAtPed task(pThreatPed, -1, false);
            pIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeWalkAlongsideResponse(CPedGroup *pPedGroup, CPed *pFriendPed,
                                                                 CPed *pOriginatorPed)
{
    if (pFriendPed == NULL)
    {
        return NULL;
    }

    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    int i;
    float smallestDistSq = 999999.0f;
    CPed *pMemberClosest = NULL;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember)
        {
            CVector vec = pFriendPed->GetPosition() - pMember->GetPosition();
            float distSq = vec.MagnitudeSqr();
            if (distSq < smallestDistSq)
            {
                smallestDistSq = distSq;
                pMemberClosest = pMember;
            }
        }
    }

    if (pMemberClosest == NULL)
    {
        return NULL;
    }

    CTaskComplexWalkAlongsidePed task(pFriendPed, 10.0f);
    pIntelligence->SetEventResponseTask(pMemberClosest, true, task, false, CTaskSimpleNone(), -1);

    pPedGroup->m_lastPedRespondedTo = pFriendPed;

    return NULL;
}

CTaskAllocator *CGroupEventHandler::ComputeMemberResponses(const CEvent &rEvent, CPedGroup *pPedGroup,
                                                           CPed *pOriginatorPed)
{
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    CPedGroupIntelligence *pIntelligence = pPedGroup->GetGroupIntelligence();

    CEvent *pClone = rEvent.Clone();

    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember->IsAlive())
        {
            if (pClone->HasEditableResponse())
            {
                ((CEventEditableResponse *)pClone)->SetResponseTaskType(CTaskTypes::TASK_NONE);
                ((CEventEditableResponse *)pClone)->ComputeResponseTaskType(pMember, true);
            }

            CTask *pTask = CEventHandler::ComputeEventResponseTask(*pMember, *pClone);
            if (pTask)
            {
                pIntelligence->SetEventResponseTask(pMember, true, *pTask, false, CTaskSimpleNone(), -1);
                delete pTask;
            }
        }
    }

    delete pClone;
    return NULL;
}

bool CGroupEventHandler::IsKillTaskAppropriate(CPedGroup *pPedGroup, CPed *pOtherPed)
{
    if (pPedGroup->GetGroupCreatedBy() == CPedGroup::MISSION_GROUP)
    {
        return true;
    }

    if (pOtherPed->GetWeapon()->IsTypeMelee())
    {
        return true;
    }

    int i;
    const CPedGroupMembership &membership = *pPedGroup->GetGroupMembership();
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && !pMember->GetWeapon()->IsTypeMelee())
        {
            return true;
        }
    }
    return false;
}

CPedGroup::CPedGroup()
    : m_iGroupCreatedBy(RANDOM_GROUP)
{
    m_membership.SetPedGroup(this);
    m_intelligence.SetPedGroup(this);

    m_lastPedRespondedTo = NULL;
    m_followLeader = true;
}

CPedGroup::~CPedGroup()
{
}

void CPedGroup::Process()
{
    m_membership.Process();
    m_intelligence.Process();
}

void CPedGroup::Flush()
{
    m_membership.Flush();
    m_intelligence.Flush();
    SetGroupCreatedBy(RANDOM_GROUP);
}

void CPedGroup::RemoveAllFollowers()
{
    m_membership.RemoveAllFollowers(false);
}

void CPedGroup::Teleport(const CVector &vNewPos)
{
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        if (pLeader->IsAlive())
        {
            pLeader->Teleport(vNewPos, false);
        }
    }

    if (m_intelligence.GetCurrentEvent() &&
        m_intelligence.GetCurrentEvent()->GetBaseEvent()->GetEventType() == CEventTypes::EVENT_LEADER_ENTRY_EXIT)
    {
        return;
    }

    if (pLeader && !pLeader->m_nPedFlags.bInVehicle)
    {
        int i;
        for (i = 0; i < CPedGroupMembership::LEADER; i++)
        {
            CPed *pFollower = m_membership.GetMember(i);
            if (pFollower && pFollower->m_nPedFlags.bInVehicle && pFollower->GetCharCreatedBy() != MISSION_CHAR)
            {
                if (pFollower->IsAlive())
                {
                    CTaskSimpleCarSetPedOut task(
                        pFollower->m_pMyVehicle,
                        CCarEnterExit::ComputeTargetDoorToExit(*pFollower->m_pMyVehicle, *pFollower), false);
                    task.SetIsWarpingPedOutOfCar();
                    task.ProcessPed(pFollower);
                }
            }
        }
    }

    int i;
    for (i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pFollower = m_membership.GetMember(i);
        if (pFollower && pFollower->IsAlive())
        {
            CVector2D vOffset2D = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
            CVector vNewFollowerPos = vNewPos;
            vNewFollowerPos += CVector(vOffset2D.x, vOffset2D.y, 0.0f);
            pFollower->Teleport(vNewFollowerPos, false);
            pFollower->PositionAnyPedOutOfCollision();
            if (pFollower->GetPedIntelligence()->GetTaskEventResponse())
            {
                pFollower->GetPedIntelligence()->GetTaskEventResponse()->MakeAbortable(
                    pFollower, CTask::ABORT_PRIORITY_LEISURE, NULL);
            }
        }
    }
}

void CPedGroup::PlayerGaveCommand_Attack(CPed *pOriginatorPed, CPed *pAttackedPed)
{
    CEventPlayerCommandToGroup *pEventCommand = new CEventPlayerCommandToGroupAttack(pAttackedPed);
    CEventGroupEvent groupEvent(pOriginatorPed, pEventCommand);
    const bool b = m_intelligence.AddEvent(groupEvent);
    if (b)
    {
        if (pAttackedPed)
        {
            if (pAttackedPed->GetPedType() != PEDTYPE_GANG2)
            {
                if (pAttackedPed->GetPedType() >= PEDTYPE_GANG1 && pAttackedPed->GetPedType() <= PEDTYPE_GANG10)
                    pOriginatorPed->Say(CONTEXT_GLOBAL_ORDER_ATTACK_MANY, 0, 1.0f, false, false, false);
                else
                    pOriginatorPed->Say(CONTEXT_GLOBAL_ORDER_ATTACK_SINGLE, 0, 1.0f, false, false, false);
            }
        }
    }
}

void CPedGroup::PlayerGaveCommand_Gather(CPed *pOriginatorPed)
{
    CPedGroupMembership &membership = *GetGroupMembership();
    CPedGroupIntelligence *pGroupIntelligence = GetGroupIntelligence();
    CPed *pMember;
    CVector TargetCrs;
    CPedList TempPedList;

    TempPedList.BuildListFromGroup_NotInCar_NoLeader(&membership);
    if (pOriginatorPed->GetPedIntelligence()->IsInACarOrEnteringOne() && pOriginatorPed->m_pMyVehicle)
    {
        CFormation::GenerateGatherDestinations_AroundCar(&TempPedList, pOriginatorPed->m_pMyVehicle);
    }
    else
    {
        CFormation::GenerateGatherDestinations(&TempPedList, pOriginatorPed);
    }
    CFormation::DistributeDestinations(&TempPedList);

    for (Int32 i = 0; i < TempPedList.m_nMembers; i++)
    {
        pMember = TempPedList.m_aMembers[i];
        if (CFormation::ReturnDestinationForPed(pMember, TargetCrs))
        {
            CTaskSimpleGoToPoint task(PEDMOVE_SPRINT, TargetCrs, 2.0f, true, false);
            pGroupIntelligence->SetEventResponseTask(pMember, true, task, false, CTaskSimpleNone(), -1);
        }
    }
}

CPed *CPedGroup::GetClosestGroupPed(CPed *pPed, float *retDistSqr)
{
    CPed *pClosestPed = NULL;
    float closestDistSqr = 100000000.0f;
    for (int32 i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pPedThis = m_membership.GetMember(i);
        if (pPedThis && pPedThis != pPed)
        {
            CVector vec = pPed->GetPosition() - pPedThis->GetPosition();
            float distSqr = vec.MagnitudeSqr();
            if (distSqr < closestDistSqr)
            {
                closestDistSqr = distSqr;
                pClosestPed = pPedThis;
            }
        }
    }
    if (retDistSqr)
    {
        *retDistSqr = closestDistSqr;
    }
    return pClosestPed;
}

bool CPedGroup::IsAnyoneUsingCar(const CVehicle &vehicle) const
{
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = m_membership.GetMember(i);
        if (pMember)
        {
            if (pMember->m_pMyVehicle && pMember->m_nPedFlags.bInVehicle && pMember->m_pMyVehicle == &vehicle)
            {
                return true;
            }

            CTaskComplexEnterCarAsDriver *pDriverTask =
                (CTaskComplexEnterCarAsDriver *)pMember->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
            if (pDriverTask && pDriverTask->GetTargetVehicle() == &vehicle)
            {
                return true;
            }

            CTaskComplexEnterCarAsPassenger *pPassengerTask =
                (CTaskComplexEnterCarAsPassenger *)pMember->GetPedIntelligence()->FindTaskByType(
                    CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
            if (pPassengerTask && pPassengerTask->GetTargetVehicle() == &vehicle)
            {
                return true;
            }
        }
    }
    return false;
}

float CPedGroup::FindDistanceToFurthestMember()
{
    float GreatestDistance = 0.0f;
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        for (Int32 M = 0; M < CPedGroupMembership::LEADER; M++)
        {
            CPed *pPed = m_membership.GetMember(M);
            if (pPed)
            {
                GreatestDistance =
                    CMaths::Max(GreatestDistance, (pPed->GetPosition() - pLeader->GetPosition()).Magnitude());
            }
        }
    }
    return GreatestDistance;
}

float CPedGroup::FindDistanceToNearestMember(CPed **ppNearestPed)
{
    float SmallestDistance = 10000000000.0f;
    CPed *pLeader = m_membership.GetLeader();
    if (pLeader)
    {
        for (Int32 M = 0; M < CPedGroupMembership::LEADER; M++)
        {
            CPed *pPed = m_membership.GetMember(M);
            if (pPed)
            {
                SmallestDistance =
                    CMaths::Min(SmallestDistance, (pPed->GetPosition() - pLeader->GetPosition()).Magnitude());
                if (ppNearestPed)
                {
                    *ppNearestPed = pPed;
                }
            }
        }
    }
    return SmallestDistance;
}

// Android's definitions in Android's order. The original's .bss is the plain ones reversed (ScriptReferenceIndex at
// c098d0, ms_activeGroups), then ms_bIsPlayerOnAMission and ms_iNoOfPlayerKills in definition order, then the header
// constants and ms_groups. Those two's zero initialisers stand for that: under /Yu, a zero-initialised global comes
// after the plain ones (docs/symptoms/2026-11-20-1342-*). Android's have none (K, #3296).
CPedGroup CPedGroups::ms_groups[MAX_NUM_GROUPS];
bool CPedGroups::ms_activeGroups[MAX_NUM_GROUPS];
UInt16 CPedGroups::ScriptReferenceIndex[MAX_NUM_GROUPS];
bool CPedGroups::ms_bIsPlayerOnAMission = false;
int CPedGroups::ms_iNoOfPlayerKills = 0;

int32 CPedGroups::AddGroup()
{
    int32 iGroupID = -1;
    int32 i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (!ms_activeGroups[i])
        {
            iGroupID = i;
            ms_activeGroups[i] = true;
            ms_groups[i].Flush();
            // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). Only CPedGroupMembership's constructor
            // sets m_fMaxSeparation (to ms_fMaxSeparation, 60 m); Flush doesn't, nor do Android's. A script's
            // SET_GROUP_SEPARATION_RANGE (MUSIC5 gives its two groups 300 m) stayed in the slot when the mission's
            // cleanup removed the group, so a group made there later by another mission's CREATE_GROUP kept members up
            // to 300 m from their leader before they left it, rather than 60. A new group starts at the default, as one
            // the constructor made does (the player's still gets ms_fPlayerGroupMaxSeparation when he recruits)
            ms_groups[i].GetGroupMembership()->SetMaxSeparation(CPedGroupMembership::ms_fMaxSeparation);
            break;
        }
    }
    return iGroupID;
}

void CPedGroups::RemoveGroup(const int iGroupID)
{
    if (ms_activeGroups[iGroupID])
    {
        ms_activeGroups[iGroupID] = false;
        ms_groups[iGroupID].Flush();
    }
}

void CPedGroups::RemoveAllFollowersFromGroup(const int iGroupID)
{
    if (ms_activeGroups[iGroupID])
    {
        ms_groups[iGroupID].RemoveAllFollowers();
    }
}

void CPedGroups::Init()
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        RemoveGroup(i);
        ScriptReferenceIndex[i] = 1;
    }
}

void CPedGroups::CleanUpForShutDown()
{
    UInt32 i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        ms_groups[i].Flush();
    }
}

void CPedGroups::Process()
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            r.Process();
            if (r.GetGroupMembership()->CountMembers() == 0)
            {
                RemoveGroup(i);
            }
        }
    }

    // the compiler threads the sentinel away; the DWARF gives its value (iDecisionMakerType's location list and the
    // inlined SetGroupDecisionMakerType's iDecisionMaker: 20, MAX_NUM_DECISION_MAKER_TYPES)
    int iDecisionMakerType = CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES;
    // random gangs turn passive while the player is on a mission, until the player has killed 8 peds in it, and go
    // back to their default decision maker after it
    if (CTheScripts::IsPlayerOnAMission() && !ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
        iDecisionMakerType = CDecisionMakerTypes::DECISION_MAKER_GROUP_RANDOM_PASSIVE;
    }
    else if (!CTheScripts::IsPlayerOnAMission() && ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
        iDecisionMakerType = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    }
    else if (CTheScripts::IsPlayerOnAMission() && ms_iNoOfPlayerKills == 8)
    {
        iDecisionMakerType = CDecisionMakerTypes::DEFAULT_DECISION_MAKER;
    }
    else if (CTheScripts::IsPlayerOnAMission())
    {
        iDecisionMakerType = CDecisionMakerTypes::DECISION_MAKER_GROUP_RANDOM_PASSIVE;
    }

    if (iDecisionMakerType != CDecisionMakerTypes::MAX_NUM_DECISION_MAKER_TYPES)
    {
        for (i = 0; i < MAX_NUM_GROUPS; i++)
        {
            if (ms_activeGroups[i] && ms_groups[i].GetGroupCreatedBy() == CPedGroup::RANDOM_GROUP)
            {
                CPedGroup &r = ms_groups[i];
                r.GetGroupIntelligence()->SetGroupDecisionMakerType(iDecisionMakerType);
            }
        }
    }

    ms_bIsPlayerOnAMission = CTheScripts::IsPlayerOnAMission();
    if (!ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills = 0;
    }
}

void CPedGroups::RegisterKillByPlayer()
{
    if (ms_bIsPlayerOnAMission)
    {
        ms_iNoOfPlayerKills++;
    }
}

bool CPedGroups::IsGroupLeader(CPed *pPed)
{
    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            if (r.GetGroupMembership()->IsLeader(pPed))
            {
                return true;
            }
        }
    }
    return false;
}

CPedGroup *CPedGroups::GetPedsGroup(const CPed *pPed)
{
    for (int32 i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            const CPedGroupMembership *const pGroupMembership = ms_groups[i].GetGroupMembership();
            if (pGroupMembership->IsMember(pPed))
            {
                return &ms_groups[i];
            }
        }
    }
    return NULL;
}

int32 CPedGroups::GetGroupId(CPedGroup *pPedGroup)
{
    for (int32 i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (&ms_groups[i] == pPedGroup)
        {
            return i;
        }
    }
    return -1;
}

bool CPedGroups::IsInPlayersGroup(const CPed *pPed)
{
    if (pPed->GetPlayerData())
    {
        return false;
    }
    const CPedGroupMembership *const pGroupMembership = ms_groups[0].GetGroupMembership();
    if (pGroupMembership->IsMember(pPed))
    {
        return true;
    }
    return false;
}

bool CPedGroups::AreInSameGroup(const CPed *pPed1, const CPed *pPed2)
{
    if (pPed1 == NULL || pPed2 == NULL)
    {
        return false;
    }

    int i;
    for (i = 0; i < MAX_NUM_GROUPS; i++)
    {
        if (ms_activeGroups[i])
        {
            CPedGroup &r = ms_groups[i];
            if (r.GetGroupMembership()->IsMember(pPed1) && r.GetGroupMembership()->IsMember(pPed2))
            {
                return true;
            }
        }
    }
    return false;
}

const int CPedGroupPlacer::ms_minGangSize = 1;
const int CPedGroupPlacer::ms_maxGangSize = 5;

bool CPedGroupPlacer::PlaceGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                                 const int iDefaultTaskAllocatorType) const
{
    bool b;  // uninitialised: the original returns whatever its slot holds for an unknown type
    switch (iDefaultTaskAllocatorType)
    {
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS:
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_LIMITED:
        b = PlaceFormationGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL:
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_CHAT:
        b = PlaceChatGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    case CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM:
        b = PlaceRandomGroup(eGroupType, iGroupSize, vLeaderPos, iDefaultTaskAllocatorType);
        break;
    default:
        break;
    }
    return b;
}

// pedGroup is in a block of its own in libGTASA's DWARF (PedGroup.cpp:4220), the `else` after the spawn test's return
bool CPedGroupPlacer::PlaceFormationGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vLeaderPos,
                                          const int iDefaultTaskAllocatorType) const
{
    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID < 0)
    {
        return false;
    }

    const float fRadius = 3.0f;
    if (TheCamera.IsSphereVisible(vLeaderPos, fRadius))
    {
        if ((vLeaderPos - FindPlayerPed()->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * POP_PED_CREATION_MIN_DIST)
        {
            return false;
        }
    }

    if (!CPedPlacement::IsPositionClearForPed(vLeaderPos, fRadius, -1, NULL, true, true, true))
    {
        return false;
    }

    bool bFoundGround;
    const float fGroundZ =
        CWorld::FindGroundZFor3DCoord(vLeaderPos.x, vLeaderPos.y, vLeaderPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
    if (!bFoundGround)
    {
        return false;
    }

    const float z = MAX(vLeaderPos.z, fGroundZ);

    const int iLeaderOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
    if (CModelInfo::GetModelInfo(iLeaderOccupation)->GetRwObject() == NULL)
    {
        return false;
    }

    CPed *pLeaderPed =
        CPopulation::AddPed(eGroupType, iLeaderOccupation, CVector(vLeaderPos.x, vLeaderPos.y, z), false);
    if (pLeaderPed == NULL)
    {
        return false;
    }

    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    gangMembers[0] = pLeaderPed;
    int iNoOfSuccessfulPedSpawns = 1;

    int i;
    for (i = 1; i < iGroupSize; i++)
    {
        const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
        if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject())
        {
            CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, CVector(vLeaderPos.x, vLeaderPos.y, z), false);
            if (pNewPed)
            {
                const CVector2D &vOffset2D = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(i);
                pNewPed->SetPosition(pLeaderPed->GetPosition() + CVector(vOffset2D.x, vOffset2D.y, 0.0f));

                CVector vPedPos = pNewPed->GetPosition();
                bool bFoundGround;
                const float fGroundZ =
                    CWorld::FindGroundZFor3DCoord(vPedPos.x, vPedPos.y, vPedPos.z + 1.0f, &bFoundGround, NULL) + 1.0f;
                const float fNewPedZ = MAX(vPedPos.z, fGroundZ);
                if (!bFoundGround)
                {
                    CPopulation::RemovePed(pNewPed);
                }
                else if (CMaths::Abs(fNewPedZ - pLeaderPed->GetPosition().z) > 1.0f)
                {
                    CPopulation::RemovePed(pNewPed);
                }
                else if (!CWorld::GetIsLineOfSightClear(CVector(vPedPos.x, vPedPos.y, fNewPedZ),
                                                        pLeaderPed->GetPosition(), true, false, false, false, false,
                                                        false, false))
                {
                    CPopulation::RemovePed(pNewPed);
                }
                else
                {
                    pNewPed->SetPosition(vPedPos.x, vPedPos.y, fNewPedZ);
                    gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                    iNoOfSuccessfulPedSpawns++;
                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
                }
            }
        }
    }

    // the original gives up, and takes away the peds it placed, if fewer than the smallest gang were placed (the
    // constant could be ms_minGangSize's 1 as well); Android only tests for none
    if (iNoOfSuccessfulPedSpawns < 1)
    {
        for (i = 0; i < iNoOfSuccessfulPedSpawns; i++)
        {
            CPopulation::RemovePed(gangMembers[i]);
        }
        return false;
    }
    else
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_FOLLOW_ANY_MEANS);
        pedGroup.GetGroupMembership()->SetLeader(gangMembers[0]);
        pedGroup.Process();
        gangMembers[0]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, true), false);
        for (i = 1; i < iNoOfSuccessfulPedSpawns; i++)
        {
            pedGroup.GetGroupMembership()->AddFollower(gangMembers[i]);
            pedGroup.Process();
            gangMembers[i]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
}

// libGTASA's DWARF has iGroupID to ii at function level and pedGroup in a block of its own (PedGroup.cpp:4431), so the
// group is set up in an `else` after the spawn test's `return false`. That block keeps the iGroupSize test's copy of the
// return in line for AddGroup's failure to jump back to: without it cl keeps the second copy (18 bytes).
bool CPedGroupPlacer::PlaceChatGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                                     const int iDefaultTaskAllocatorType) const
{
    if (iGroupSize < 2)
    {
        return false;
    }

    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID < 0)
    {
        return false;
    }

    const float dTheta = 2.0f * PI / iGroupSize;
    // the formula is unconfirmed: the compiler folds fPedRadius into 0.5f
    const float fPedRadius = 0.5f;
    const float fRadiusSquared = fPedRadius / (1.0f - CMaths::Cos(dTheta));
    const float fRadius = CMaths::Sqrt(fRadiusSquared);

    if (TheCamera.IsSphereVisible(vCentrePos, fRadius))
    {
        if ((vCentrePos - FindPlayerPed()->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * POP_PED_CREATION_MIN_DIST)
        {
            return false;
        }
    }

    if (!CPedPlacement::IsPositionClearForPed(vCentrePos, fRadius, -1, NULL, true, true, true))
    {
        return false;
    }

    int iNoOfSuccessfulPedSpawns = 0;
    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    CVector vZerothGangMemberPos;

    int ii;
    for (ii = 0; ii < iGroupSize; ii++)
    {
        const float fRandomTheta = dTheta * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fRandomRadius = fRadius * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fTheta = ii * dTheta + fRandomTheta;
        const float dx = (fRadius + fRandomRadius) * CMaths::Cos(fTheta);
        const float dy = (fRadius + fRandomRadius) * CMaths::Sin(fTheta);

        bool bFoundGround;
        const float fGroundZ = CWorld::FindGroundZFor3DCoord(vCentrePos.x + dx, vCentrePos.y + dy, vCentrePos.z + 1.0f,
                                                             &bFoundGround, NULL) +
                               1.0f;
        if (bFoundGround)
        {
            const float z = MAX(vCentrePos.z, fGroundZ);
            CVector vPedPos(vCentrePos.x + dx, vCentrePos.y + dy, z);
            if (ii == 0)
            {
                vZerothGangMemberPos = vPedPos;
            }

            const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
            if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject())
            {
                CEntity *pHitObjects[PEDGROUP_PLACER_MAX_HIT_ENTITIES];
                int l;
                for (l = 0; l < PEDGROUP_PLACER_MAX_HIT_ENTITIES; l++)
                {
                    pHitObjects[l] = NULL;
                }
                CPedPlacement::IsPositionClearForPed(vPedPos, CModelInfo::GetColModel(iOccupation).GetBoundRadius(),
                                                     PEDGROUP_PLACER_MAX_HIT_ENTITIES, pHitObjects, true, true, true);

                int k;
                bool bHitObject = false;
                for (k = 0; k < PEDGROUP_PLACER_MAX_HIT_ENTITIES; k++)
                {
                    CEntity *pHitEntity = pHitObjects[k];
                    if (pHitEntity)
                    {
                        bool bIsGangMember = false;
                        for (l = 0; l < iNoOfSuccessfulPedSpawns; l++)
                        {
                            if (pHitEntity == gangMembers[l])
                            {
                                bIsGangMember = true;
                                break;
                            }
                        }
                        if (!bIsGangMember)
                        {
                            bHitObject = true;
                            break;
                        }
                    }
                }

                bool bCanSeeZerothGangMember;
                bool bIsSameHeightAsZerothGangMember;
                if (ii == 0)
                {
                    bCanSeeZerothGangMember = true;
                    bIsSameHeightAsZerothGangMember = true;
                }
                else
                {
                    bCanSeeZerothGangMember = CWorld::GetIsLineOfSightClear(vPedPos, vZerothGangMemberPos, true, false,
                                                                            false, false, false, false, false);
                    bIsSameHeightAsZerothGangMember = CMaths::Abs(vPedPos.z - vZerothGangMemberPos.z) < 1.0f;
                }

                if (!bHitObject && bCanSeeZerothGangMember && bIsSameHeightAsZerothGangMember)
                {
                    CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, vPedPos, false);
                    if (pNewPed)
                    {
                        gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                        iNoOfSuccessfulPedSpawns++;
                        const float fHeading =
                            CGeneral::GetRadianAngleBetweenPoints(vCentrePos.x, vCentrePos.y, vPedPos.x, vPedPos.y);
                        pNewPed->m_fCurrentHeading = fHeading;
                        pNewPed->m_fDesiredHeading = fHeading;
                        CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
                    }
                    else
                    {
                        CPopulation::RemovePed(pNewPed);
                    }
                }
            }
        }
    }

    // the original gives up, and takes away the peds it placed, if fewer than the smallest gang were placed (the
    // constant could be ms_minGangSize's 1 as well); Android only tests for none
    if (iNoOfSuccessfulPedSpawns < 1)
    {
        for (ii = 0; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            CPopulation::RemovePed(gangMembers[ii]);
        }
        return false;
    }
    else
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_STAND_STILL);
        pedGroup.GetGroupMembership()->SetLeader(gangMembers[0]);
        pedGroup.Process();
        gangMembers[0]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, true), false);
        for (ii = 1; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            pedGroup.GetGroupMembership()->AddFollower(gangMembers[ii]);
            pedGroup.Process();
            gangMembers[ii]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
}

// As PlaceChatGroup: pedGroup is in a block of its own in the DWARF (4642), the `else` after the spawn test's
// `return false`, so that AddGroup's failure jumps back to the iGroupSize test's copy of the return.
bool CPedGroupPlacer::PlaceRandomGroup(const ePedType eGroupType, const int iGroupSize, const CVector &vCentrePos,
                                       const int iDefaultTaskAllocatorType) const
{
    if (iGroupSize < 2)
    {
        return false;
    }

    const int iGroupID = CPedGroups::AddGroup();
    if (iGroupID < 0)
    {
        return false;
    }

    const float dTheta = 2.0f * PI / iGroupSize;
    // the formula is unconfirmed: the compiler folds fPedRadius into 0.5f
    const float fPedRadius = 0.5f;
    const float fRadiusSquared = fPedRadius / (1.0f - CMaths::Cos(dTheta));
    const float fRadius = CMaths::Sqrt(fRadiusSquared);

    if (TheCamera.IsSphereVisible(vCentrePos, fRadius))
    {
        if ((vCentrePos - FindPlayerPed()->GetPosition()).Magnitude2D() <
            CPopulation::PedCreationDistMultiplier() * POP_PED_CREATION_MIN_DIST)
        {
            return false;
        }
    }

    if (!CPedPlacement::IsPositionClearForPed(vCentrePos, fRadius, -1, NULL, true, true, true))
    {
        return false;
    }

    int iNoOfSuccessfulPedSpawns = 0;
    CPed *gangMembers[CPedGroupMembership::MAX_NUM_MEMBERS];
    CVector vZerothGangMemberPos;

    int ii;
    for (ii = 0; ii < iGroupSize; ii++)
    {
        const float fRandomTheta = dTheta * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fRandomRadius = fRadius * CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        const float fTheta = ii * dTheta + fRandomTheta;
        const float dx = (fRadius + fRandomRadius) * CMaths::Cos(fTheta);
        const float dy = (fRadius + fRandomRadius) * CMaths::Sin(fTheta);

        bool bFoundGround;
        const float fGroundZ = CWorld::FindGroundZFor3DCoord(vCentrePos.x + dx, vCentrePos.y + dy, vCentrePos.z + 1.0f,
                                                             &bFoundGround, NULL) +
                               1.0f;
        if (bFoundGround)
        {
            const float z = MAX(vCentrePos.z, fGroundZ);
            CVector vPedPos(vCentrePos.x + dx, vCentrePos.y + dy, z);
            if (ii == 0)
            {
                vZerothGangMemberPos = vPedPos;
            }

            const int iOccupation = CPopulation::ChooseGangOccupation(eGroupType - PEDTYPE_GANG1);
            if (CModelInfo::GetModelInfo(iOccupation)->GetRwObject())
            {
                CEntity *pHitObjects[PEDGROUP_PLACER_MAX_HIT_ENTITIES];
                int l;
                for (l = 0; l < PEDGROUP_PLACER_MAX_HIT_ENTITIES; l++)
                {
                    pHitObjects[l] = NULL;
                }
                CPedPlacement::IsPositionClearForPed(vPedPos, CModelInfo::GetColModel(iOccupation).GetBoundRadius(),
                                                     PEDGROUP_PLACER_MAX_HIT_ENTITIES, pHitObjects, true, true, true);

                int k;
                bool bHitObject = false;
                for (k = 0; k < PEDGROUP_PLACER_MAX_HIT_ENTITIES; k++)
                {
                    CEntity *pHitEntity = pHitObjects[k];
                    if (pHitEntity)
                    {
                        bool bIsGangMember = false;
                        for (l = 0; l < iNoOfSuccessfulPedSpawns; l++)
                        {
                            if (pHitEntity == gangMembers[l])
                            {
                                bIsGangMember = true;
                                break;
                            }
                        }
                        if (!bIsGangMember)
                        {
                            bHitObject = true;
                            break;
                        }
                    }
                }

                bool bCanSeeZerothGangMember;
                bool bIsSameHeightAsZerothGangMember;
                if (ii == 0)
                {
                    bCanSeeZerothGangMember = true;
                    bIsSameHeightAsZerothGangMember = true;
                }
                else
                {
                    bCanSeeZerothGangMember = CWorld::GetIsLineOfSightClear(vPedPos, vZerothGangMemberPos, true, false,
                                                                            false, false, false, false, false);
                    bIsSameHeightAsZerothGangMember = CMaths::Abs(vPedPos.z - vZerothGangMemberPos.z) < 1.0f;
                }

                if (!bHitObject && bCanSeeZerothGangMember && bIsSameHeightAsZerothGangMember)
                {
                    CPed *pNewPed = CPopulation::AddPed(eGroupType, iOccupation, vPedPos, false);
                    if (pNewPed)
                    {
                        gangMembers[iNoOfSuccessfulPedSpawns] = pNewPed;
                        iNoOfSuccessfulPedSpawns++;
                        const float fHeading =
                            CGeneral::GetRadianAngleBetweenPoints(vCentrePos.x, vCentrePos.y, vPedPos.x, vPedPos.y);
                        pNewPed->m_fCurrentHeading = fHeading;
                        pNewPed->m_fDesiredHeading = fHeading;
                        CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);
                    }
                    else
                    {
                        CPopulation::RemovePed(pNewPed);
                    }
                }
            }
        }
    }

    // the original gives up, and takes away the peds it placed, if fewer than the smallest gang were placed (the
    // constant could be ms_minGangSize's 1 as well); Android only tests for none
    if (iNoOfSuccessfulPedSpawns < 1)
    {
        for (ii = 0; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            CPopulation::RemovePed(gangMembers[ii]);
        }
        return false;
    }
    else
    {
        CPedGroup &pedGroup = CPedGroups::ms_groups[iGroupID];
        pedGroup.GetGroupIntelligence()->SetDefaultTaskAllocatorType(
            CPedGroupDefaultTaskAllocatorTypes::DEFAULT_TASK_ALLOCATOR_RANDOM);
        for (ii = 0; ii < iNoOfSuccessfulPedSpawns; ii++)
        {
            if (ii == 0)
            {
                pedGroup.GetGroupMembership()->SetLeader(gangMembers[ii]);
            }
            else
            {
                pedGroup.GetGroupMembership()->AddFollower(gangMembers[ii]);
            }
            pedGroup.Process();

            gangMembers[ii]->GetPedIntelligence()->AddTaskDefault(
                new CTaskComplexWanderGang(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8), 5000, true,
                                           CTaskComplexWander::ms_fTargetRadius),
                false);
            gangMembers[ii]->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexBeInGroup(iGroupID, false), false);
        }
        return true;
    }
}
