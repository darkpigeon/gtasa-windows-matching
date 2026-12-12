// Pad.h first, then WeaponInfo.h ahead of PedGroup.h: the original's run has WeaponInfo.h's copies (61c110-61c180)
// after the precompiled CVector::Magnitude2DSqr (61c0f0) and ahead of ColModel.h's CBoundingBox::SetBoundOffset
// (61c1a0), so its unit read WeaponInfo.h after that much IL of its own (#4885) and before ColModel.h. Which header gave
// the IL isn't known; Pad.h is one the unit uses.
#include "../Core/Pad.h"
#include "../Weapons/WeaponInfo.h"
#include "../Peds/PedGroup.h"
#include "TaskAttack.h"
#include <float.h>
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Control/gamelogic.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/glass.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCar.h"
#include "TaskCarUtils.h"
#include "TaskGangs.h"
#include "TaskGoTo.h"
#include "TaskJumpFall.h"
#include "TaskSecondary.h"
#include "../Core/LoadMonitor.h"
#include "TaskSeekEntity.h"
#include "cover.h"

tMeleeComboSet CTaskSimpleFight::m_aComboData[MCOMBO_NUM - MCOMBO_UNARMED_1];
CVector CTaskSimpleFight::m_aHitOffset[MHIT_LEVEL_NUM];
CColModel CTaskSimpleFight::m_sStrikeColModel;
CCollisionData CTaskSimpleFight::m_sStrikeColData;
CColSphere CTaskSimpleFight::m_sStrikeSpheres[1];

// In .data here (8d2e3c), so not const as in Android
static uint32 AE_DOUBLE_HIT_DELAYS_MS[3] = {300, 400, 500};

// libGTASA's DWARF declares it on line 1517, ahead of FIGHT_CONTROL_TIME_TO_IDLE (1972), and the original's .data has it
// ahead of DEFAULT_FIGHT_ATTACK_PERIOD (8d2e48)
int CHAIN_COUNT_LIMIT = 2;

uint32 CTaskSimpleFightingControl::DEFAULT_FIGHT_ATTACK_PERIOD = 2000;

float FIGHT_CONTROL_TIME_TO_IDLE = 60000.0f;
float FIGHT_CONTROL_BLOCK_CHANCE = 2.0f;
int FIGHT_CONTROL_BLOCK_MINTIME = 500;
int FIGHT_CONTROL_BLOCK_MAXTIME = 2000;

float FIGHTING_MAX_HEADING_DIFF = PI / 12.0f;

float CTaskSimpleUseGun::WEAPON_RE_AIM_RATE = 0.96f;

float USE_GUN_REQ_PISTOL_WHIP_RANGE = 1.0f;
float USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN = 0.5773f;

// the pistol aim limits ahead of FIRE_GUN_TWEAK_SHOTPOS_Z, as libGTASA's DWARF declares them (PISTOL_AIM_LEFT_LIMIT on
// line 2302, FIRE_GUN_TWEAK_SHOTPOS_Z on 3296), which is the original's .rdata order (86d61c-86d628)
static const float PISTOL_AIM_LEFT_LIMIT = DEGTORAD(115.0f);
static const float PISTOL_AIM_RIGHT_LIMIT = -DEGTORAD(130.0f);
static const float PISTOL_AIM_DEAD_TARGET = DEGTORAD(40.0f);

// .rdata, among this file's vtables: Android's is a TweakFloat
static const float FIRE_GUN_TWEAK_SHOTPOS_Z = 0.15f;

float ARM_IK_AIM_RATE = 0.5f;
int32 ARM_IK_AIM_BLEND_TIME = 250;

uint32 CTaskSimpleGunControl::DEFAULT_GUN_ATTACK_PERIOD = 2000;

float CTaskSimpleGangDriveBy::ANIM_LOOP_START = 0.2667f;
float CTaskSimpleGangDriveBy::ANIM_LOOP_END = 0.4333f;
float CTaskSimpleGangDriveBy::ANIM_LOOP_FIRE = 0.3f;

static const uint32 GANG_DRIVEBY_LOS_CHECK_TIME = 2000;

const uint32 CTaskComplexKillPedOnFoot::ms_iCheckRoomToLeaveCarFreq = 2000;

static const float STEALTH_KILL_RANGE_OFFSET = 1.0f;
static const float STEALTH_KILL_RANGE_ERROR = 0.02f;
static const float STEALTH_KILL_RANGE_MOVERATE = 0.05f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TaskAttack.cpp has 147 of their 147 values as literals too, and no
// name is known for them, so they stay numbers (#4452). Named since: the instant blends
// (AnimBlendAssociation.h's ANIM_INSTANT_BLEND_DELTA), the time steps a second (Timer.h's TIMER_STEPS_PER_SECOND)
// and the gun's IK blend time (TaskAttack.h's USE_GUN_IK_BLEND_TIME).

CTaskSimpleFight::CTaskSimpleFight(CEntity *pTargetEntity, int nCommand, uint32 nIdlePeriod)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bIsInControl(true),
      m_bAnimsReferenced(false),
      m_nRequiredAnimGroup(ANIM_MELEE_UNARMED_1),
      m_nComboSet(-1),
      m_nCurrentMove(-1),
      m_nLastCommand(MCOMMAND_IDLE),
      m_nNextCommand(nCommand),
      m_nIdleCounter(0),
      m_nContinueStrike(0),
      m_nChainCounter(0),
      m_pTargetEntity(pTargetEntity),
      m_pAnim(NULL),
      m_pIdleAnim(NULL)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_nIdlePeriod = nIdlePeriod > FIGHT_MAX_IDLE_PERIOD ? FIGHT_MAX_IDLE_PERIOD : nIdlePeriod;
}

CTaskSimpleFight::~CTaskSimpleFight()
{
    TIDYREF(m_pTargetEntity, &m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pIdleAnim)
        m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_bAnimsReferenced && m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
        m_bAnimsReferenced = false;
    }
}

bool CTaskSimpleFight::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && (pEvent->GetEventPriority() <= E_PRIORITY_POTENTAIL_WALK_INTO_FIRE ||
                       pEvent->GetEventPriority() == E_PRIORITY_PED_COLLISION_WITH_PED))
            return false;
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
            {
                if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 ANIM_INSTANT_BLEND_DELTA);
                else
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                                 16.0f);
            }
            m_pIdleAnim = NULL;
        }
        if (pPed && pPed->IsPlayer())
        {
            pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
            SetPlayerMoveAnim((CPlayerPed *)pPed);
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = MCOMMAND_END_SLOW;
    return false;
}

// Matched with two forms Android doesn't have (was FAKEMATCH #3008): currentCombo worked out once ahead of the chainsaw
// test, and the double hit's command reset written in both arms of its test. cl 13 colours before the cross-jumper
// merges the two identical resets, so the second copy's references are what move pPed and m_pAnim's piece to the
// original's registers (symptom 2026-11-13-1204; the drafts' notes are in git history before this change).
bool CTaskSimpleFight::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
    {
        if (m_pIdleAnim)
        {
            m_pIdleAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            if (m_pIdleAnim->GetBlendAmount() > 0.0f && m_pIdleAnim->GetBlendDelta() >= 0.0f)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             8.0f);
            m_pIdleAnim = NULL;
        }
        return true;
    }

    if (m_nComboSet == MCOMBO_IDLE || !m_bIsInControl)
        m_nIdleCounter += CTimer::GetTimeElapsedInMilliseconds();
    else
        m_nIdleCounter = 0;

    if (!m_bIsInControl &&
        (m_nNextCommand < MCOMMAND_END_SLOW || (m_pAnim && m_pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)))
        return false;

    if (m_pIdleAnim == NULL && (m_nLastCommand == MCOMMAND_END_SLOW || m_nLastCommand == MCOMMAND_END_QUICK ||
                                m_nLastCommand == MCOMMAND_END_RUNAWAY || m_nLastCommand == MCOMMAND_END_SPRINTAWAY))
    {
        m_bIsFinished = true;
    }
    else if (m_pIdleAnim == NULL && m_pAnim == NULL && (pPed->GetMoveState() <= PEDMOVE_WALK || !pPed->IsPlayer()))
    {
        m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
        m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                   m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                   ANIM_MELEE_IDLE, 4.0f);
        m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
        pPed->SetMoveState(PEDMOVE_STILL);
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = MCOMMAND_IDLE;
    }

    if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        GetAvailableComboSet(pPed, -1);

    if (m_pAnim == NULL)
    {
        // A fix of PC's own bug (strip1). The player's fight stance only ends here, after PLAYER_FIGHT_IDLE_PERIOD
        // (2 s) of idle, or from the player's own controls. Meanwhile CTaskSimplePlayerOnFoot::MakeAbortable refuses
        // a script command's event while a secondary attack task runs, so a script that takes the controls away and
        // gives the player a task (the strip club's tip: SET_PLAYER_CONTROL off, TASK_TURN_CHAR_TO_FACE_CHAR, then
        // the PUN_CASH anim) leaves CJ frozen in the stance until the idle period runs out. At high frame rates PC's
        // idle counter, whole milliseconds a frame, runs slower still, and above 1000 fps it never moves (#4950
        // fixes the count). The stance now also ends at once when the player's controls are disabled
        CPad *pPad = pPed->IsPlayer() ? ((CPlayerPed *)pPed)->GetPadFromPlayer() : NULL;
        if (pPed->IsPlayer() && (m_nIdleCounter > m_nIdlePeriod || (pPad && pPad->IsDisabled())) &&
            m_nNextCommand == MCOMMAND_IDLE && m_nComboSet == MCOMBO_IDLE)
            m_nNextCommand = MCOMMAND_END_SLOW;

        if ((m_nNextCommand != MCOMMAND_IDLE || m_nComboSet != MCOMBO_IDLE) && m_nLastCommand != MCOMMAND_END_RUNAWAY)
        {
            m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
            if (pPed->IsPlayer())
            {
                if (m_nNextCommand >= MCOMMAND_MOVE_FWD && m_nNextCommand <= MCOMMAND_MOVE_RIGHT)
                    SetPlayerMoveAnim((CPlayerPed *)pPed);
                else
                    StartAnim(pPed, ChooseAttackPlayer(pPed));
            }
            else
                StartAnim(pPed, ChooseAttackAI(pPed));
        }
    }
    else
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3008).
        // one currentCombo, worked out here as the original does; Android and libGTASA's DWARF declare it
        // in the block arm and in the attack arm (lines 383 and 414), which cl 13 computes inside each arm
        // A fix of PC's own pointer (#4427, ubF; GTA_FIXES: the wiki's Fixes page): with the idle or move set (0, 1)
        // PC forms a reference to entry -4 or -3, before the table, which is undefined even unread. Only the arms
        // below for the attack sets read it, so the others take entry 0, which they don't read either
        tMeleeComboSet &currentCombo =
            m_aComboData[m_nComboSet < MCOMBO_UNARMED_1 ? 0 : m_nComboSet - MCOMBO_UNARMED_1];
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_ACTIVE);

        if (m_nComboSet < MCOMBO_UNARMED_1)
        {
            static float SHUFFLE_SIDE_END_TIME = 0.4f;
            if ((m_nLastCommand == MCOMMAND_SHUFFLE_LEFT || m_nLastCommand == MCOMMAND_SHUFFLE_RIGHT) &&
                m_pAnim->GetCurrentTime() / m_pAnim->GetTotalTime() > SHUFFLE_SIDE_END_TIME &&
                m_pAnim->GetBlendDelta() > -4.0f)
                m_pAnim->SetBlendDelta(-4.0f);
            else if (m_nLastCommand == MCOMMAND_MOVE_FWD)
            {
                if (m_nNextCommand == MCOMMAND_MOVE_FWD)
                    m_nNextCommand = MCOMMAND_IDLE;
                else if (m_pAnim->GetBlendDelta() > -4.0f)
                    m_pAnim->SetBlendDelta(-4.0f);
            }
        }
        else if (m_nLastCommand == MCOMMAND_BLOCK)
        {
            if (m_nNextCommand == MCOMMAND_BLOCK && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if ((m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopStart &&
                     m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopStart) ||
                    (m_pAnim->GetCurrentTime() < currentCombo.aBlockLoopEnd &&
                     m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= currentCombo.aBlockLoopEnd))
                {
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_pAnim->SetCurrentTime(currentCombo.aBlockLoopStart);
                }
            }
            else if (m_nNextCommand != MCOMMAND_BLOCK)
            {
                if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
                        m_pAnim->SetBlendDelta(-4.0f);
                }

                if (m_nNextCommand >= MCOMMAND_ATTACK_1)
                {
                    m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                    m_pAnim = NULL;
                }
            }

            if (m_nNextCommand == MCOMMAND_BLOCK)
                m_nNextCommand = MCOMMAND_IDLE;
        }
        else if (m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f)
        {
            if (m_pAnim->GetCurrentTime() > currentCombo.aFireTime[m_nCurrentMove] &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[m_nCurrentMove])
            {
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0,
                                                     currentCombo.aHitSound[m_nCurrentMove], 0);
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3008).
                // the command reset in both arms, where Android has it once after the test; cl merges the
                // two copies, but registers are handed out before that, and the second copy's references move pPed and
                // m_pAnim's piece to the original's registers (symptom 2026-11-13-1204)
                if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
                {
                    pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWING, 0.0f, 1.0f, NULL, 0,
                                                         currentCombo.aHitSound[m_nCurrentMove],
                                                         AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
                    if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                        m_nNextCommand = MCOMMAND_IDLE;
                }
                else if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                    m_nNextCommand = MCOMMAND_IDLE;

                // MHIT_LEVEL_NUM: a move that doesn't strike
                if (currentCombo.aHitLevel[m_nCurrentMove] != MHIT_LEVEL_NUM)
                {
                    CVector vec = pPed->GetMatrix() * m_aHitOffset[currentCombo.aHitLevel[m_nCurrentMove]];
                    if (m_nCurrentMove == MATTACK_MOVING)
                        vec += pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
                    FightStrike(pPed, vec);
                }
            }
            else if (m_pAnim->GetCurrentTime() >= currentCombo.aComboTime[m_nCurrentMove] &&
                     m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
            {
                if (m_nCurrentMove == MATTACK_1 || m_nCurrentMove == MATTACK_2)
                {
                    m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                    if (pPed->IsPlayer())
                        StartAnim(pPed, ChooseAttackPlayer(pPed));
                    else
                        StartAnim(pPed, m_nCurrentMove + 1);
                }
                else if (m_nCurrentMove == MATTACK_GROUND)
                {
                    if (pPed->IsPlayer() && ChooseAttackPlayer(pPed) == MATTACK_GROUND)
                        StartAnim(pPed, MATTACK_GROUND);
                }
                else if (m_nCurrentMove == MATTACK_MOVING)
                {
                    if (m_nComboSet == MCOMBO_CHAINSAW && pPed->IsPlayer())
                        m_pAnim->SetCurrentTime(currentCombo.aFireTime[m_nCurrentMove] - FIGHT_CHAINSAW_REWIND_TIME);
                    else
                    {
                        m_nComboSet = GetAvailableComboSet(pPed, m_nNextCommand);
                        if (pPed->IsPlayer())
                            StartAnim(pPed, ChooseAttackPlayer(pPed));
                        else
                            StartAnim(pPed, m_nCurrentMove + 1);
                    }
                }
            }
        }
    }

    if (m_pTargetEntity)
    {
        CVector vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    else if (pPed->IsPlayer() && CCamera::m_bUseMouse3rdPerson &&
             ((CPlayerPed *)pPed)->GetPadFromPlayer()->GetTarget())
    {
        CVector vecCamFwd = TheCamera.Cams[0].Front;
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFwd.x, vecCamFwd.y);
    }

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleFight::ControlFight(CEntity *pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (pTargetEntity != m_pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (nCommand > m_nNextCommand)
        m_nNextCommand = nCommand;
    return true;
}

float CTaskSimpleFight::GetRange() const
{
    return GetAttackRange();
}

bool CTaskSimpleFight::BeHitWhileBlocking(CPed *pPed, CPed *pAttacker, int8 nAttackCombo, int8 nAttackMove)
{
    if (m_nLastCommand == MCOMMAND_BLOCK && m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
        m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        bool bBreakBlock = false;
        if (DotProduct(pAttacker->GetPosition() - pPed->GetPosition(),
                       pPed->m_pMat->GetForward()) < FIGHT_BLOCK_MIN_FACING_DOT)
            bBreakBlock = true;
        if (nAttackCombo == MCOMBO_BBALLBAT || nAttackCombo == MCOMBO_GOLFCLUB || nAttackCombo == MCOMBO_SWORD ||
            nAttackCombo == MCOMBO_CHAINSAW)
        {
            if (m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW || m_nComboSet == MCOMBO_KNIFE)
                return false;
        }
        if (nAttackCombo == MCOMBO_KNIFE)
        {
            if (m_nComboSet < MCOMBO_BBALLBAT || m_nComboSet > MCOMBO_CHAINSAW)
                bBreakBlock = true;
        }
        else if (nAttackCombo == MCOMBO_UNARMED_4 && nAttackMove == MATTACK_2)
            bBreakBlock = true;
        if (!bBreakBlock)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            return true;
        }
    }
    return false;
}

float CTaskSimpleFight::GetStrikeDamage(CPed *pPed)
{
    float fStrikeDamage = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aDamage[m_nCurrentMove];
    if (pPed->IsPlayer())
    {
        if (pPed->GetPlayerData()->m_bAdrenaline)
            fStrikeDamage = FIGHT_ADRENALINE_STRIKE_DAMAGE;
        else
            fStrikeDamage *= CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_DAMAGE);
    }
    else if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_BRASSKNUCKLE)
        fStrikeDamage *= FIGHT_BRASSKNUCKLE_DAMAGE_MULT;
    else if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
        fStrikeDamage *= pPed->m_pPedStats->m_fAttackMult;
    return fStrikeDamage;
}

void CTaskSimpleFight::StartAnim(CPed *pPed, int nNewMove)
{
    if (nNewMove < 0)
    {
        m_nNextCommand = MCOMMAND_IDLE;
        return;
    }

    if (m_pAnim)
    {
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
    case MCOMMAND_ATTACK_1:
    case MCOMMAND_ATTACK_2:
    case MCOMMAND_ATTACK_3:
    case MCOMMAND_ATTACK_4:
        m_nCurrentMove = nNewMove;
        m_nContinueStrike = 1;
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                               m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                               (AnimationId)(ANIM_MELEE_ATTACK_1 + m_nCurrentMove), 8.0f);
        m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
        if (m_nCurrentMove == MATTACK_GROUND && m_pAnim->GetCurrentTime() != 0.0f)
            m_pAnim->SetCurrentTime(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aGroundLoopStart);
        if (pPed->GetPlayerData())
        {
            m_pAnim->SetSpeed(CStats::GetFatAndMuscleModifier(STAT_MODIFIER_FIGHT_SPEED));
            if (m_nCurrentMove < MATTACK_MOVING)
                pPed->SetMoveState(PEDMOVE_STILL);
        }
        break;
    case MCOMMAND_IDLE:
        m_nComboSet = MCOMBO_IDLE;
        m_nCurrentMove = 0;
        m_nContinueStrike = 0;
        if (pPed->GetMoveState() < PEDMOVE_WALK || !pPed->IsPlayer())
        {
            m_nComboSet = GetAvailableComboSet(pPed, MCOMMAND_IDLE);
            if (!m_pIdleAnim)
            {
                m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                           m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                           ANIM_MELEE_IDLE, 8.0f);
                m_pIdleAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
            }
            else if (m_pIdleAnim->GetBlendAmount() < 1.0f && m_pIdleAnim->GetBlendDelta() <= 0.0f)
            {
                m_pIdleAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                                           m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                                           ANIM_MELEE_IDLE, 8.0f);
            }
            if (pPed->IsPlayer())
            {
                pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
                SetPlayerMoveAnim((CPlayerPed *)pPed);
            }
            m_nComboSet = MCOMBO_IDLE;
        }
        else
            m_bIsFinished = true;
        break;
    case MCOMMAND_MOVE_FWD:
    case MCOMMAND_MOVE_LEFT:
    case MCOMMAND_MOVE_BACK:
    case MCOMMAND_MOVE_RIGHT:
    case MCOMMAND_SHUFFLE_FWD:
    case MCOMMAND_SHUFFLE_LEFT:
    case MCOMMAND_SHUFFLE_BACK:
    case MCOMMAND_SHUFFLE_RIGHT:
        if (!pPed->IsPlayer())
        {
            m_nContinueStrike = 0;
            m_nComboSet = MCOMBO_MOVE;
            // m_nCurrentMove indexes the step anims here: 0 forward, 1 left, 2 back, 3 right (ANIM_STD_MELEE_FWD + n).
            // A right shuffle gets 2, the back step (original bug, probably: right would be 3)
            if (m_nNextCommand == MCOMMAND_SHUFFLE_FWD)
            {
                m_nCurrentMove = 0;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       ANIM_STD_FIGHT_SHUFFLE_F, 8.0f);
            }
            else if (m_nNextCommand == MCOMMAND_SHUFFLE_BACK)
            {
                m_nCurrentMove = 2;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       ANIM_STD_FIGHT_SHUFFLE_B, 8.0f);
            }
            else
            {
                if (m_nNextCommand == MCOMMAND_SHUFFLE_LEFT)
                    m_nCurrentMove = 1;
                else if (m_nNextCommand == MCOMMAND_SHUFFLE_RIGHT)
                    m_nCurrentMove = 2;
                else
                    m_nCurrentMove = m_nNextCommand - MCOMMAND_MOVE_FWD;
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                       (AnimationId)(ANIM_STD_MELEE_FWD + m_nCurrentMove), 8.0f);
            }
            if (m_nNextCommand == MCOMMAND_MOVE_FWD)
            {
                m_pAnim->SetDeleteCallback(FinishMeleeAnimCB, this);
                m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            }
            else
            {
                m_pAnim->ClearFlag(ABA_FLAG_ISLOOPED);
                m_pAnim->ClearFlag(ABA_FLAG_ISSYNCRONISED);
                m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
            }
        }
        break;
    case MCOMMAND_BLOCK:
        m_nCurrentMove = 0;
        m_nContinueStrike = 0;
        if (!(m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_BLOCK))
            m_nComboSet = MCOMBO_UNARMED_1;
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject,
                                               m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nAnimGroup,
                                               ANIM_MELEE_BLOCK, 8.0f);
        m_pAnim->SetFinishCallback(FinishMeleeAnimCB, this);
        break;
    case MCOMMAND_END_SLOW:
    case MCOMMAND_END_QUICK:
    case MCOMMAND_END_RUNAWAY:
    case MCOMMAND_END_SPRINTAWAY:
    case MCOMMAND_END_DUCK:
    {
        int8 nStoredCommand = m_nNextCommand;
        if (pPed->GetPlayerData())
        {
            pPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
            SetPlayerMoveAnim((CPlayerPed *)pPed);
            if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                pPed->GetPlayerData()->m_moveBlendRatio = 2.0f;
            else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
                pPed->SetMoveState(PEDMOVE_RUN);
            else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
                pPed->SetMoveState(PEDMOVE_WALK);
            else
                pPed->SetMoveState(PEDMOVE_STILL);
            pPed->m_eMoveStateAnim = pPed->GetMoveState();
        }
        if (nStoredCommand == MCOMMAND_END_SPRINTAWAY)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_RUN, 8.0f);
        else if (nStoredCommand == MCOMMAND_END_RUNAWAY)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f);
        else if (nStoredCommand == MCOMMAND_END_QUICK)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 4.0f);
        else if (nStoredCommand == MCOMMAND_END_DUCK && pPed->m_nPedFlags.bIsDucking &&
                 pPed->GetPedIntelligence()->GetTaskDuck(true))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_CROUCH, 4.0f);
        else
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 2.0f);
        if (m_pIdleAnim)
            m_pIdleAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        else
            m_bIsFinished = true;
        m_nNextCommand = MCOMMAND_END_RUNAWAY;
        break;
    }
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

int8 CTaskSimpleFight::GetAvailableComboSet(CPed *pPed, int8 nNextCommand)
{
    int32 blockIndex;
    CAnimBlock *pAnimBlock;
    if (nNextCommand < MCOMMAND_IDLE)
    {
        if (m_nRequiredAnimGroup != ANIM_MELEE_UNARMED_1 && !m_bAnimsReferenced)
        {
            pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
            if (pAnimBlock == NULL)
                pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
            blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
            if (pAnimBlock->m_loaded)
            {
                CAnimManager::AddAnimBlockRef(blockIndex);
                m_bAnimsReferenced = true;
            }
        }
        return MCOMBO_IDLE;
    }
    if (nNextCommand != MCOMMAND_BLOCK && nNextCommand != MCOMMAND_IDLE &&
        (nNextCommand < MCOMMAND_ATTACK_1 || nNextCommand > MCOMMAND_ATTACK_4))
        return MCOMBO_IDLE;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    int8 nComboSet = pWeaponInfo->GetMeleeCombo();
    if (nNextCommand == MCOMMAND_ATTACK_2)
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand != MCOMMAND_ATTACK_2 && nComboSet == MCOMBO_UNARMED_1 &&
        (nNextCommand == MCOMMAND_BLOCK || nNextCommand == MCOMMAND_IDLE))
        nComboSet = pPed->m_nExtraMeleeCombo;
    if (nNextCommand == MCOMMAND_IDLE && !(m_aComboData[nComboSet - MCOMBO_UNARMED_1].nFlags & MCOMBO_FLAG_IDLE))
        return MCOMBO_UNARMED_1;
    if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != ANIM_MELEE_UNARMED_1)
    {
        if (m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup != m_nRequiredAnimGroup)
        {
            if (m_bAnimsReferenced)
            {
                CAnimManager::RemoveAnimBlockRef((int32)(CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock() -
                                                 CAnimManager::ms_aAnimBlocks));
                m_bAnimsReferenced = false;
            }
            m_nRequiredAnimGroup = m_aComboData[nComboSet - MCOMBO_UNARMED_1].nAnimGroup;
        }
        else if (m_bAnimsReferenced)
            return nComboSet;
        pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
        blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        if (pAnimBlock->m_loaded)
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
        else
        {
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
            if (m_nNextCommand >= MCOMMAND_ATTACK_1 && m_nNextCommand <= MCOMMAND_ATTACK_4)
                m_nNextCommand = MCOMMAND_ATTACK_1;
            return MCOMBO_UNARMED_1;
        }
    }
    return nComboSet;
}

void CTaskSimpleFight::SetPlayerMoveAnim(CPlayerPed *pPlayerPed)
{
    CAnimBlendAssociation *pAnimFwd =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_FWD);
    CAnimBlendAssociation *pAnimLeft =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_LEFT);
    CAnimBlendAssociation *pAnimBack =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_BACK);
    CAnimBlendAssociation *pAnimRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_MELEE_RIGHT);
    if ((m_nNextCommand == MCOMMAND_IDLE && m_nComboSet == MCOMBO_IDLE) ||
        pPlayerPed->GetPlayerData()->m_vecFightMovement.Magnitude() < FIGHT_PLAYER_MIN_MOVE)
    {
        if (pAnimFwd) pAnimFwd->SetBlendDelta(-8.0f);
        if (pAnimLeft) pAnimLeft->SetBlendDelta(-8.0f);
        if (pAnimBack) pAnimBack->SetBlendDelta(-8.0f);
        if (pAnimRight) pAnimRight->SetBlendDelta(-8.0f);
        m_nComboSet = MCOMBO_IDLE;
        m_nLastCommand = m_nNextCommand = MCOMMAND_IDLE;
        return;
    }
    float fBlendLength = CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x) +
                         CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y);
    float fBlendX = pPlayerPed->GetPlayerData()->m_vecFightMovement.x / fBlendLength;
    float fBlendY = pPlayerPed->GetPlayerData()->m_vecFightMovement.y / fBlendLength;
    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
            pAnimLeft->SetBlendAmount(0.0f);
        if (pAnimRight == NULL)
            pAnimRight =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
            pAnimRight->SetBlendAmount(0.0f);
        if (pAnimLeft == NULL)
            pAnimLeft =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
    }
    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
            pAnimBack->SetBlendAmount(0.0f);
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
            pAnimFwd->SetBlendAmount(0.0f);
        if (pAnimBack == NULL)
            pAnimBack =
                CAnimManager::AddAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_MELEE_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
    }
    m_nComboSet = MCOMBO_MOVE;
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = MCOMMAND_IDLE;
}

CPed *CTaskSimpleFight::FightHitPed(CPed *pPed, CPed *pHitPed, CVector &vecHitPoint, CVector &vecDelta,
                                    int16 nColPieceType)
{
    if (pHitPed->IsPlayer() &&
        pHitPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP)
        return NULL;

    if (pHitPed->GetPedIntelligence()->GetTaskFighting() &&
        pHitPed->GetPedIntelligence()->GetTaskFighting()->BeHitWhileBlocking(pHitPed, pPed, m_nComboSet,
                                                                             m_nCurrentMove))
    {
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], -FIGHT_BLOCKED_HIT_VOLUME_DROP,
                                             1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove],
                                                 -FIGHT_BLOCKED_HIT_VOLUME_DROP, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        return NULL;
    }

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
    int32 nStrikeDamage = GetStrikeDamage(pPed);
    // Android's (its DWARF has it with no location): unused, but it reads vecDelta, so FightStrike keeps vecDelta's
    // stores and its frame (cl records how a function in the file uses each pointer or reference parameter)
    CVector vecStrikePos = vecHitPoint + vecDelta;
    m_nContinueStrike = -1;

    int nDirn = CPedGeometryAnalyser::ComputePedShotSide(*pHitPed, pPed->GetPosition());
    bool bHitPed = CWeapon::GenerateDamageEvent(pHitPed, pPed, pPed->GetWeapon()->GetWeaponType(), nStrikeDamage,
                                                (ePedPieceTypes)nColPieceType, nDirn);

    if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
        pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);

    // nDirn: the side hit, 0 the front (then 1 left, 2 back, 3 right)
    if (nDirn == 0)
    {
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
        }
        else if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2)
        {
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove] *
                                                     FIGHT_DOUBLE_HIT_SECOND_DELAY_MULT);
        }
        else
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
    }
    else
    {
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0, 0);
        if (m_nComboSet == MCOMBO_UNARMED_2 && m_nCurrentMove >= MATTACK_1 && m_nCurrentMove <= MATTACK_3)
            pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aAltHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitPed, 0, 0,
                                                 AE_DOUBLE_HIT_DELAYS_MS[m_nCurrentMove]);
    }

    if (pPed->IsPlayer())
        pPed->Say(CONTEXT_GLOBAL_FIGHT, 0, 1.0f, false, false, false);

    CEventSoundQuiet eventNoise(pPed, FIGHT_HIT_NOISE_LEVEL, -1, CVector(0.0f, 0.0f, 0.0f));
    GetEventGlobalGroup()->Add(eventNoise, false);

    int32 bloodChance;
    if (m_nComboSet == MCOMBO_BBALLBAT || m_nComboSet == MCOMBO_KNIFE || m_nComboSet == MCOMBO_GOLFCLUB ||
        m_nComboSet == MCOMBO_SWORD || m_nComboSet == MCOMBO_CHAINSAW)
        bloodChance = 100;
    else if (m_nComboSet == MCOMBO_UNARMED_1 && m_nCurrentMove == MATTACK_MOVING)
        bloodChance = -1;
    else
        bloodChance = 100.0f - pHitPed->GetHealth();

    if (CGeneral::GetRandomNumberInRange(0, 100) < bloodChance)
    {
        CVector bloodPos = vecHitPoint;
        CVector bloodDir = pPed->GetPosition() - pHitPed->GetPosition();
        bloodDir.Normalise();
        if (!pHitPed->IsAlive())
        {
            bloodDir.x = 0.0f;
            bloodDir.y = 0.0f;
            bloodDir.z = 2.0f;
        }
        int32 numBlood = FIGHT_NUM_BLOOD;
        if (m_nComboSet == MCOMBO_BBALLBAT || m_nComboSet == MCOMBO_KNIFE || m_nComboSet == MCOMBO_GOLFCLUB ||
            m_nComboSet == MCOMBO_SWORD || m_nComboSet == MCOMBO_CHAINSAW)
        {
            numBlood = FIGHT_NUM_BLOOD_WEAPON;
            if (pHitPed->IsAlive())
                bloodDir *= FIGHT_BLOOD_WEAPON_SPEED_MULT;
        }
        g_fx.AddBlood(bloodPos, bloodDir, numBlood, pHitPed->m_lightingFromCollision);
    }

    if (bHitPed)
        return pHitPed;
    return NULL;
}

void CTaskSimpleFight::FightHitCar(CPed *pPed, CVehicle *pHitCar, CVector &vecHitPoint, CVector &vecDelta,
                                   int16 nColPieceType, UInt8 nColSurfaceType)
{
    float HealthBefore = pHitCar->m_nHealth, HealthAfter;
    float fStrikeDamage = GetStrikeDamage(pPed);
    eWeaponType weaponType = pPed->GetWeapon()->GetWeaponType();
    if (weaponType == WEAPONTYPE_CHAINSAW)
    {
        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        // bone 24: the right hand
        RwMatrix *boneMat = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND)];
        CVector sparkDir(boneMat->at);
        float sparkSpeed = 5.0f;
        g_fx.AddSparks(vecHitPoint, sparkDir, sparkSpeed, FIGHT_CHAINSAW_NUM_SPARKS, vecMoveSpeed, true,
                       FIGHT_CHAINSAW_SPARK_SPREAD, 1.0f);
        // The original's operands, in its order: libGTASA's rows for both calls (TaskAttack.cpp:1164 and 1168) are the
        // columns of `.00075f * pHitCar->pHandling->fMass * fStrikeDamage` and `.01f * ...` at two tabs, the constant
        // first; cl moves it last.
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2055).
        // the parentheses round the mass (here and below) put it first, as the original loads it;
        // a bare member through a pointer always comes after the fStrikeDamage local, the original's order included
        // (opx, 2026-11-13) The commute log shows it is the float lowering's swap (`mul lower [pHandling+4]
        // fStrikeDamage -> fStrikeDamage [...]`), which goes by kind, not by symbol number, so no numbering replaces the
        // brackets; Android's `fStrikeDamage * (fMass * 0.00075f)` folds the constant first (20 bytes off)
        pHitCar->VehicleDamage(FIGHT_CHAINSAW_CAR_DAMAGE_MULT * (pHitCar->pHandling->fMass) * fStrikeDamage,
                               nColPieceType, pPed,
                               &vecHitPoint, &vecDelta, WEAPONTYPE_CHAINSAW);
    }
    else
        pHitCar->VehicleDamage(FIGHT_CAR_DAMAGE_MULT * (pHitCar->pHandling->fMass) * fStrikeDamage, nColPieceType,
                               pPed, &vecHitPoint,
                               &vecDelta, weaponType);
    CCrime::ReportCrime(CRIME_DAMAGE_TO_PROPERTY, pHitCar, pPed);
    if (pHitCar->pDriver)
    {
        CEventVehicleDamageWeapon eventVehicleDamage(pHitCar, pPed, WEAPONTYPE_BASEBALLBAT);
        pHitCar->pDriver->GetPedIntelligence()->AddEvent(eventVehicleDamage, false);
    }
    int i;
    for (i = 0; i < pHitCar->m_nMaxPassengers; i++)
    {
        CPed *pPassenger = pHitCar->pPassengers[i];
        if (pPassenger)
        {
            CEventVehicleDamageWeapon eventVehicleDamage(pHitCar, pPed, WEAPONTYPE_BASEBALLBAT);
            pPassenger->GetPedIntelligence()->AddEvent(eventVehicleDamage, false);
        }
    }
    HealthAfter = pHitCar->m_nHealth;
    if (HealthAfter < HealthBefore)
    {
        pHitCar->LastDamagedWeaponType = weaponType;
        pHitCar->pLastDamageEntity = pPed;
        REGREF(pPed, &pHitCar->pLastDamageEntity);
    }
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitCar,
                                             nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecDelta, FIGHT_NUM_PUNCH_IMPACTS);
}

void CTaskSimpleFight::FightHitObj(CPed *pPed, CObject *pHitObj, CVector &vecHitPoint, CVector &vecDelta,
                                   int16 nColPieceType, UInt8 nColSurfaceType)
{
    CVector vecNormal = vecDelta;
    float fStrikeDamage = GetStrikeDamage(pPed);
    if (pHitObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
    {
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    else if (!pHitObj->m_nPhysicalFlags.bInfiniteMass &&
             pHitObj->m_pObjectInfo->m_fCollisionDamageMultiplier < FIGHT_OBJECT_UNPUSHABLE_DAMAGE_MULT)
    {
        if (pHitObj->GetIsStatic() && pHitObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
        {
            pHitObj->SetIsStatic(false);
            pHitObj->AddToMovingList();
        }
        if (!pHitObj->GetIsStatic())
        {
            float fShootForce = -FIGHT_OBJECT_PUSH_FORCE;
            if (pHitObj->m_nPhysicalFlags.bPoolBallPhysics)
                fShootForce = -FIGHT_POOL_BALL_PUSH_FORCE;
            pHitObj->ApplyForce(fShootForce * vecNormal, vecHitPoint - pHitObj->GetPosition(), true);
        }
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    else
    {
        pHitObj->ObjectDamage(fStrikeDamage * FIGHT_OBJECT_DAMAGE_MULT, &vecHitPoint, &vecNormal, pPed,
                              pPed->GetWeapon()->GetWeaponType());
    }
    {
        if (pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW)
            pPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_CHAINSAW_CUTTING);
        tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];
        pPed->m_PedAudioEntity.AddAudioEvent(currentCombo.aHitSound[m_nCurrentMove], 0.0f, 1.0f, pHitObj,
                                             nColSurfaceType, 0, 0);
    }
    g_fx.AddPunchImpact(vecHitPoint, vecNormal, FIGHT_NUM_PUNCH_IMPACTS);
}

// The sphere loop's vecDelta is stored (through a temporary, copied with integer moves) and the two GetBoundCentre
// temporaries get slots of their own only because FightHitPed above reads vecDelta (its vecStrikePos, Android's): with
// FightHitPed leaving that parameter unused, cl drops vecDelta's stores here and the frame is 0x18 bytes smaller.
uint8 CTaskSimpleFight::FightStrike(CPed *pPed, CVector &vec)
{
    CVector vecDelta;
    CVector vecPed2HitPed, vecTemp;
    float fTempDist;
    uint8 nHit = false;
    uint8 nColPieceType = 0;
    uint8 nSwingMissed = true;
    float fSphereDist = 0.0f, fBoundCentreDist = 0.0f;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    tMeleeComboSet &currentCombo = m_aComboData[m_nComboSet - MCOMBO_UNARMED_1];

    CMatrix matTestPoint;

    if (pPed == FindPlayerPed() && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_UNARMED)
        CGlass::BreakGlassPhysically(vec, currentCombo.aRadius[m_nCurrentMove]);

    CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    CEntity **ppCloseCars = pPed->GetPedIntelligence()->GetNearbyVehicles();
    CEntity *ppCloseObjects[FIGHT_MAX_CLOSE_OBJECTS];
    int16 nNumObj = 0;
    CPed *pConnectWithPed = NULL;
    if (pPed->IsPlayer())
        CWorld::FindObjectsInRange(vec, FIGHT_CLOSE_OBJECTS_RANGE, true, &nNumObj, FIGHT_MAX_CLOSE_OBJECTS,
                                   ppCloseObjects, false, false, false, true, false);

    FightSetUpCol(currentCombo.aRadius[m_nCurrentMove]);
    CMatrix matTestStrike(pPed->GetMatrix());
    matTestStrike.SetTranslateOnly(vec);

    for (int i = 0; i < 2 * CEntityScanner::MAX_NUM_ENTITIES + nNumObj; i++)
    {
        CEntity *pCloseEntity;
        CPed *pHitPed = NULL;
        CVehicle *pHitCar = NULL;
        CObject *pHitObj = NULL;
        if (i < CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppClosePeds[i];
            pHitPed = (CPed *)pCloseEntity;
        }
        else if (i < 2 * CEntityScanner::MAX_NUM_ENTITIES)
        {
            pCloseEntity = ppCloseCars[i - CEntityScanner::MAX_NUM_ENTITIES];
            pHitCar = (CVehicle *)pCloseEntity;
        }
        else
        {
            pCloseEntity = ppCloseObjects[i - 2 * CEntityScanner::MAX_NUM_ENTITIES];
            pHitObj = (CObject *)pCloseEntity;
        }

        if (pCloseEntity == NULL)
            continue;

        fTempDist = currentCombo.aRadius[m_nCurrentMove] + pCloseEntity->GetBoundRadius();
        if (pHitPed && currentCombo.aHitLevel[m_nCurrentMove] >= MHIT_LEVEL_HIGH_LONG)
            fTempDist += currentCombo.aRadius[m_nCurrentMove] * 0.5f;

        if ((pHitPed && (pHitPed->GetUsesCollision() || !pHitPed->IsAlive() ||
                         (pHitPed->m_nPedFlags.bInVehicle && pHitPed->m_pMyVehicle &&
                          pHitPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))) ||
            (pHitCar && pHitCar->GetBaseVehicleType() == VEHICLE_TYPE_CAR) || (pHitObj && pHitObj->GetUsesCollision()))
        {
            if (pHitPed)
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).Magnitude2DSqr();
            else
                fBoundCentreDist = (pCloseEntity->GetBoundCentre() - vec).MagnitudeSqr();

            if (fBoundCentreDist < fTempDist * fTempDist)
            {
                if (pHitPed)
                {
                    int nCountLoops = 0;
                    CColModel *pColModel = ((CPedModelInfo *)CModelInfo::GetModelInfo(pHitPed->m_nModelIndex))
                                               ->AnimatePedColModelSkinnedWorld((RpClump *)pHitPed->m_pRwObject);
                    CCollisionData *pColData = pColModel->GetCollisionData();
                    nHit = false;
                    while (nCountLoops < 2)
                    {
                        for (int j = 0; j < pColData->m_nNoOfSpheres; j++)
                        {
                            vecDelta = pColData->m_pSphereArray[j].m_vecCentre - vec;
                            fSphereDist = vecDelta.MagnitudeSqr();
                            fTempDist = pColData->m_pSphereArray[j].m_fRadius + currentCombo.aRadius[m_nCurrentMove];
                            fTempDist *= fTempDist;
                            if (fSphereDist < fTempDist)
                            {
                                nColPieceType = PED_SPHERE_CHEST;
                                CPed *pTempPed = FightHitPed(pPed, pHitPed, vec, vecDelta, nColPieceType);
                                if (pTempPed)
                                    pConnectWithPed = pTempPed;
                                nSwingMissed = false;
                                nHit = true;
                                break;
                            }
                        }
                        if (!nHit && currentCombo.aHitLevel[m_nCurrentMove] >= MHIT_LEVEL_HIGH_LONG)
                        {
                            vec += pPed->GetMatrix().GetForward() * FIGHT_LONG_STRIKE_STEP *
                                currentCombo.aRadius[m_nCurrentMove];
                            nCountLoops++;
                        }
                        else
                            nCountLoops = 10;
                    }
                }
                else
                {
                    int32 nNumCols = CCollision::ProcessColModels(
                        matTestStrike, m_sStrikeColModel, pCloseEntity->GetMatrix(), pCloseEntity->GetColModel(),
                        CWorld::m_aTempColPts, NULL, NULL, false);
                    if (nNumCols > 0)
                    {
                        if (pHitCar)
                            FightHitCar(pPed, pHitCar, CWorld::m_aTempColPts[0].GetPosition(),
                                        CWorld::m_aTempColPts[0].GetNormal(), CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                        else if (pHitObj)
                            FightHitObj(pPed, pHitObj, CWorld::m_aTempColPts[0].GetPosition(),
                                        CWorld::m_aTempColPts[0].GetNormal(), CWorld::m_aTempColPts[0].GetPieceTypeB(),
                                        CWorld::m_aTempColPts[0].GetSurfaceTypeB());
                    }
                }
            }
        }
    }

    if (nSwingMissed)
    {
        if (pPed->IsPlayer())
        {
            CEventSoundQuiet eventNoise(pPed, FIGHT_MISS_NOISE_LEVEL, -1, CVector(0.0f, 0.0f, 0.0f));
            GetEventGlobalGroup()->Add(eventNoise, false);
        }
    }

    if (m_nComboSet == MCOMBO_UNARMED_4 && m_nCurrentMove == MATTACK_2 && m_pAnim)
    {
        CAnimBlendAssociation *pBeKneedAnim = NULL;
        if (pConnectWithPed)
            pBeKneedAnim = RpAnimBlendClumpGetAssociation((RpClump *)pConnectWithPed->m_pRwObject, ANIM_MELEE_HIT_2);
        if (pBeKneedAnim == NULL)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }

    pPed->m_vecWeaponPrevPos = vec;
    return false;
}

void CTaskSimpleFight::FightSetUpCol(float fRadius)
{
    if (m_sStrikeColModel.m_pColData == NULL)
    {
        m_sStrikeColModel.m_pColData = &m_sStrikeColData;
        m_sStrikeColData.m_pSphereArray = m_sStrikeSpheres;
        m_sStrikeColData.m_nNoOfSpheres = 1;
    }
    m_sStrikeColData.m_pSphereArray[0].Set(fRadius, CVector(0.0f, 0.0f, 0.0f), 0, 0, COL_LIGHTING_FULL);
    m_sStrikeColModel.SetBoundRadius(fRadius);
    m_sStrikeColModel.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
    m_sStrikeColModel.SetBoundBoxMin(CVector(-fRadius, -fRadius, -fRadius));
    m_sStrikeColModel.SetBoundBoxMax(CVector(fRadius, fRadius, fRadius));
}

int16 CTaskSimpleFight::ChooseAttackPlayer(CPed *pPed)
{
    int16 nChosenMove = -1;
    bool bLookForTarget = true;
    if (m_pTargetEntity)
        bLookForTarget = false;
    if (m_nNextCommand < MCOMMAND_ATTACK_1 || m_nNextCommand > MCOMMAND_ATTACK_4 || m_nComboSet < MCOMBO_UNARMED_1)
        nChosenMove = MATTACK_2;

    // A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): with the idle or move set PC reads the
    // flags of entry -4 or -3, before the table (characters of DefaultPCSaveFileName on PC), which is undefined.
    // They're unused then (nChosenMove is already MATTACK_2), so they're 0 there, as Android has it
    uint8 nCurrentComboFlags =
        m_nComboSet >= MCOMBO_UNARMED_1 ? m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags : 0;
    if (m_nComboSet > MCOMBO_UNARMED_1 && m_nComboSet <= MCOMBO_UNARMED_4)
        nCurrentComboFlags &= pPed->m_nExtraMeleeComboFlags;

    if (nChosenMove < 0)
    {
        if (m_pAnim && m_nCurrentMove != MATTACK_GROUND && m_nCurrentMove != MATTACK_MOVING)
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            int16 nMaxMove = 0;
            if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_3)
                nMaxMove = MATTACK_3;
            else if (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2)
                nMaxMove = MATTACK_2;
            if (FindTargetOnGround(pPed))
                nChosenMove = -1;
            else if (m_nNextCommand == m_nLastCommand || m_nChainCounter > CHAIN_COUNT_LIMIT)
            {
                nChosenMove = m_nCurrentMove + 1;
                if (nChosenMove > nMaxMove)
                    nChosenMove = -1;
            }
            else
            {
                m_nChainCounter++;
                int nSumStuff = m_nNextCommand - m_nLastCommand + m_nCurrentMove;
                if (nSumStuff & 1)
                    nChosenMove = MATTACK_1;
                else if (nSumStuff & 2)
                    nChosenMove = MATTACK_2;
                else
                    nChosenMove = MATTACK_3;
                if (nChosenMove > nMaxMove)
                    nChosenMove = MATTACK_1;
            }
        }
        else
        {
            if (pPed->GetMoveState() > PEDMOVE_WALK)
            {
                if (!(nCurrentComboFlags & MCOMBO_FLAG_MOVING_ATTACK))
                    m_nComboSet = MCOMBO_UNARMED_1;
                nChosenMove = MATTACK_MOVING;
            }
            else if (FindTargetOnGround(pPed))
            {
                if (m_pAnim && m_nNextCommand != m_nLastCommand)
                    nChosenMove = -1;
                else
                {
                    if (nCurrentComboFlags & MCOMBO_FLAG_GROUND_ATTACK)
                    {
                        if (m_pTargetEntity && m_pTargetEntity->GetIsTypePed() &&
                            ((CPed *)m_pTargetEntity)->m_nPedFlags.bIsDucking)
                            m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                    else
                    {
                        m_nComboSet = MCOMBO_UNARMED_1;
                        nChosenMove = MATTACK_GROUND;
                    }
                }
                // libGTASA has one return (its epilogue on 1647:2, the last line), so this arm clears the flag where
                // Android's text returns; bLookForTarget stays the DWARF's const 1 either way
                bLookForTarget = false;
            }
            else
            {
                nChosenMove = MATTACK_1;
                m_nChainCounter = 0;
            }
        }
    }

    static float PLAYER_MELEE_SNAP_DISTANCE = 2.0f;
    if (bLookForTarget)
    {
        float fBestHeading = -1000.0f, fHeading;
        float fBestHeadingDiff = 1000.0f, fHeadingDiff;
        CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            if (ppClosePeds[i] && ((CPed *)ppClosePeds[i])->IsAlive() &&
                (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).MagnitudeSqr() <
                    PLAYER_MELEE_SNAP_DISTANCE * PLAYER_MELEE_SNAP_DISTANCE)
            {
                fHeading = CMaths::ATan2(-(ppClosePeds[i]->GetPosition() - pPed->GetPosition()).x,
                                         (ppClosePeds[i]->GetPosition() - pPed->GetPosition()).y);
                fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                if (fHeadingDiff > PI)
                    fHeadingDiff -= TWOPI;
                else if (fHeadingDiff < -PI)
                    fHeadingDiff += TWOPI;
                if (CMaths::Abs(fHeadingDiff) < fBestHeadingDiff)
                {
                    fBestHeadingDiff = CMaths::Abs(fHeadingDiff);
                    fBestHeading = fHeading;
                }
            }
        }
        if (fBestHeading > -10.0f)
            pPed->m_fDesiredHeading = fBestHeading;
    }
    return nChosenMove;
}

int16 CTaskSimpleFight::ChooseAttackAI(CPed *pPed)
{
    // A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): a fighter's step or shuffle command comes
    // here with the idle or move set, and PC reads the flags of entry -4 or -3, before the table, which is undefined.
    // PC's bytes there are characters of DefaultPCSaveFileName, so the move chosen depended on the user's folder, but
    // StartAnim only tests it for < 0 with those commands, and every move here is >= 0. The flags are 0 there, as
    // Android has them
    uint8 nCurrentComboFlags =
        m_nComboSet >= MCOMBO_UNARMED_1 ? m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].nFlags : 0;
    if (m_nComboSet > MCOMBO_UNARMED_1 && m_nComboSet <= MCOMBO_UNARMED_4)
        nCurrentComboFlags &= pPed->m_nExtraMeleeComboFlags;
    float fRandAttack = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
    if (fRandAttack > FIGHT_PLAYER_ATTACK_3_ROLL && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_3))
    {
        // an attack 3 that knocks down isn't used on a wanted player with health left
        if (nCurrentComboFlags & (MCOMBO_FLAG_HIT_FALL << MATTACK_3))
        {
            // RV (#3296): libGTASA has no pTargetPed and one wrapped test (rows 1666-1668, Android's text), but that
            // form gives other bytes: cl reloads m_pTargetEntity after the out-of-line GetWantedLevel (spl, 2026-11-21)
            CPed *pTargetPed = (CPed *)m_pTargetEntity;
            if (pTargetPed && pTargetPed->GetIsTypePed() && pTargetPed->GetPlayerData() &&
                ((CPlayerPed *)pTargetPed)->GetWantedLevel() > 0 && pTargetPed->m_nHealth > FIGHT_KNOCKDOWN_MIN_TARGET_HEALTH)
            {
                if (fRandAttack > 0.5f && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2))
                    return MATTACK_2;
                return MATTACK_1;
            }
        }
        return MATTACK_3;
    }
    else if (FindTargetOnGround(pPed) && (nCurrentComboFlags & MCOMBO_FLAG_GROUND_ATTACK))
        return MATTACK_GROUND;
    if (fRandAttack > 0.5f && (nCurrentComboFlags & MCOMBO_FLAG_ATTACK_2))
        return MATTACK_2;
    return MATTACK_1;
}

bool CTaskSimpleFight::FindTargetOnGround(CPed *pPed)
{
    if (!CLocalisation::KickingWhenDown())
        return false;

    CVector vecTorsoPos(0.0f, 0.0f, 0.0f);
    // A fix of PC's own read (#4427, ubF; GTA_FIXES: the wiki's Fixes page): ChooseAttackAI calls this with the idle
    // or move set too, and PC reads the radius of entry -4 or -3, before the table, which is undefined. For the idle
    // set PC's bytes are CGenericGameStorage::ms_WorkBufferPos, a byte count that reads as a float of about 0, so the
    // radius is 0 for both. The answer is unused then (the flags are 0), and for a ped that isn't the player nothing
    // here has an effect
    float fGroundRangeFwd =
        m_aHitOffset[MHIT_LEVEL_GROUND].y +
        (m_nComboSet >= MCOMBO_UNARMED_1 ? m_aComboData[m_nComboSet - MCOMBO_UNARMED_1].aRadius[MATTACK_GROUND] : 0.0f);
    float fGroundRangeSide = fGroundRangeFwd + FIGHT_GROUND_TARGET_SIDE_MARGIN;
    fGroundRangeFwd += FIGHT_GROUND_TARGET_FWD_MARGIN;

    if (m_pTargetEntity)
    {
        if (m_pTargetEntity->GetIsTypePed())
        {
            ((CPed *)m_pTargetEntity)->GetBonePosition((RwV3d &)vecTorsoPos, BONETAG_SPINE1, false);

            bool bPedOnGround = false;
            if (!((CPed *)m_pTargetEntity)->IsAlive() ||
                vecTorsoPos.z < pPed->GetPosition().z - FIGHT_GROUND_TARGET_TORSO_DROP)
                bPedOnGround = true;
            else if (((CPed *)m_pTargetEntity)->m_nPedFlags.bIsDucking)
            {
                // the subtract first: libGTASA's row for it (1707) is two lines past the else if's (1705), and only this
                // order gives bPedOnGround libGTASA's const 0 DIE under r15c (the store's dbg.value is then dropped)
                fGroundRangeFwd -= FIGHT_GROUND_TARGET_FWD_MARGIN;
                bPedOnGround = true;
            }

            if (bPedOnGround)
            {
                CTask *pTaskSimplest = ((CPed *)m_pTargetEntity)->GetPedIntelligence()->GetTaskActiveSimplest();
                if (pTaskSimplest && pTaskSimplest->GetTaskType() == CTaskTypes::TASK_SIMPLE_FALL &&
                    ((CTaskSimpleFall *)pTaskSimplest)->GetAnim() &&
                    ((CTaskSimpleFall *)pTaskSimplest)->GetAnim()->GetCurrentTime() <
                        ((CTaskSimpleFall *)pTaskSimplest)->GetAnim()->GetTotalTime())
                    return false;

                if (CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(),
                                           m_pTargetEntity->GetMatrix().GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(m_pTargetEntity->GetPosition() - pPed->GetPosition(),
                                           m_pTargetEntity->GetMatrix().GetRight())) < fGroundRangeSide)
                    return true;
            }
        }
        else if (m_pTargetEntity == pPed->m_pGroundPhysical)
            return true;
    }

    if (m_pTargetEntity == NULL && pPed->IsPlayer())
    {
        // bDeadPed and bLivePed are unused: libGTASA's DWARF (1734/1735, const 0)
        bool8 bDeadPed = false;
        bool8 bLivePed = false;
        float fHeading = 0.0f;
        float fHeadingDiff = 0.0f;
        CVector vecDelta;
        CPed *pTestPed;
        CPed *pStoredPed = NULL;
        float fStoredHeading = 0.0f;
        float fStoredHeadingDiff = PI;
        CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
        for (int32 i = 0; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
        {
            pTestPed = (CPed *)ppClosePeds[i];
            if (pTestPed == NULL)
                continue;

            pTestPed->GetBonePosition((RwV3d &)vecTorsoPos, BONETAG_SPINE1, false);
            if (pTestPed->GetPedState() == PED_DEAD ||
                vecTorsoPos.z < pPed->GetPosition().z - FIGHT_GROUND_TARGET_TORSO_DROP)
            {
                vecDelta = pTestPed->GetPosition() - pPed->GetPosition();
                if (CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetForward())) < fGroundRangeFwd &&
                    CMaths::Abs(DotProduct(vecDelta, pTestPed->m_pMat->GetRight())) < fGroundRangeSide)
                {
                    fHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
                    fHeadingDiff = fHeading - pPed->GetCurrentHeading();
                    if (fHeadingDiff < -PI)
                        fHeadingDiff += TWOPI;
                    else if (fHeadingDiff > PI)
                        fHeadingDiff -= TWOPI;
                    if (fHeadingDiff < 0.0f)
                        fHeadingDiff *= -1.0f;

                    if (fHeadingDiff < PI / 3.0f)
                    {
                        if (pStoredPed == NULL || (pStoredPed->m_nHealth <= 0.0f && pTestPed->m_nHealth > 0.0) ||
                            fHeadingDiff < fStoredHeadingDiff)
                        {
                            pStoredPed = pTestPed;
                            fStoredHeading = fHeading;
                            fStoredHeadingDiff = fHeadingDiff;
                        }
                    }
                }
            }
        }

        if (pStoredPed)
        {
            pPed->SetDesiredHeading(fStoredHeading);
            return true;
        }
        if (pPed->m_pGroundPhysical && pPed->m_pGroundPhysical->GetIsTypeVehicle() &&
            ((CVehicle *)pPed->m_pGroundPhysical)->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return true;
    }
    return false;
}

void CTaskSimpleFight::FinishMeleeAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleFight *pFightTask = (CTaskSimpleFight *)pData;
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
    else if (pFightTask->m_pIdleAnim == pAnim)
        pFightTask->m_pIdleAnim = NULL;
    if (pAnim->GetAnimId() == ANIM_STD_FIGHT_2IDLE)
        pFightTask->m_bIsFinished = true;
    if (pFightTask->m_pIdleAnim == NULL &&
        (pFightTask->m_nLastCommand == MCOMMAND_END_RUNAWAY || pFightTask->m_nLastCommand == MCOMMAND_END_SPRINTAWAY ||
         pFightTask->m_nLastCommand == MCOMMAND_END_QUICK || pFightTask->m_nLastCommand == MCOMMAND_END_SLOW))
        pFightTask->m_bIsFinished = true;
}

eMeleeCombo CTaskSimpleFight::GetComboType(char *pComboName)
{
    if (!strcmp(pComboName, "UNARMED"))
        return MCOMBO_UNARMED_1;
    if (!strcmp(pComboName, "BBALLBAT"))
        return MCOMBO_BBALLBAT;
    if (!strcmp(pComboName, "KNIFE"))
        return MCOMBO_KNIFE;
    if (!strcmp(pComboName, "GOLFCLUB"))
        return MCOMBO_GOLFCLUB;
    if (!strcmp(pComboName, "SWORD"))
        return MCOMBO_SWORD;
    if (!strcmp(pComboName, "CHAINSAW"))
        return MCOMBO_CHAINSAW;
    if (!strcmp(pComboName, "DILDO"))
        return MCOMBO_DILDO;
    if (!strcmp(pComboName, "FLOWERS"))
        return MCOMBO_FLOWERS;
    return MCOMBO_UNARMED_1;
}

CTaskSimpleFightingControl::CTaskSimpleFightingControl(CEntity *pTargetEntity, float fAngle, float fRange)
    : CTaskSimple()
{
    m_bIsFinished = false;
    m_nComboSet = 0;
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_fAttackAngle = fAngle;
    m_fAttackRange = fRange;
    m_fAttackFreq = 1.0f;
    m_nNextAttackTime = 0;
    m_nBlockCounter = 0;
}

CTaskSimpleFightingControl::~CTaskSimpleFightingControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

// The collision block is written out for each of the three event types, each reading its own class's normal (all at
// the same offset), where Android has one `if` with the tests joined by `||` and one body that casts to
// CEventVehicleCollision. With one body `this` is referenced once after entry, the allocator colours it last (-5
// against pPed's 12) and it gets ebp; the original has it in edi, iPriority in ebp and pPed in ebx, which three bodies
// give (three times the references: `this` 7, pPed 2, iPriority -43 in the allocator's log), and cross-jumping merges
// the copies into the one the original has. Two bodies (1+2 or 2+1) are 37 bytes off, so the bytes decide the split.
// One body with Android's pEventVeh/vNorm locals is 36 bytes off, a switch on the type 195 (fmy, #2219).
// Not Android's either, and not tagged: the dot product negated and compared with 0.707 (`fchs`, then the compare).
bool CTaskSimpleFightingControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_LEISURE)
        return false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return true;
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent)
    {
        if (pEvent->GetEventPriority() < E_PRIORITY_PED_LIKE)
            return false;
        if (pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PED ||
            pEvent->GetEventType() == CEventTypes::EVENT_PED_COLLISION_WITH_PLAYER ||
            pEvent->GetEventType() == CEventTypes::EVENT_PLAYER_COLLISION_WITH_PED)
            return false;
        else if (pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(((CEventVehicleCollision *)pEvent)->GetNormal(), vDiff);
            if (fDot < FIGHT_CONTROL_COLLISION_ABORT_DOT)
                return false;
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_OBJECT_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(((CEventObjectCollision *)pEvent)->GetNormal(), vDiff);
            if (fDot < FIGHT_CONTROL_COLLISION_ABORT_DOT)
                return false;
        }
        else if (pEvent->GetEventType() == CEventTypes::EVENT_BUILDING_COLLISION)
        {
            if (m_pTargetEntity == NULL)
                return true;
            CVector vDiff;
            vDiff.FromSubtract(m_pTargetEntity->GetPosition(), pPed->GetPosition());
            vDiff.Normalise();
            const float fDot = -DotProduct(((CEventBuildingCollision *)pEvent)->GetNormal(), vDiff);
            if (fDot < FIGHT_CONTROL_COLLISION_ABORT_DOT)
                return false;
        }
    }
    if (pPed->GetPedIntelligence()->GetTaskFighting())
        return pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

bool CTaskSimpleFightingControl::ProcessPed(CPed *pPed)
{
    if (!m_pTargetEntity)
        return true;
    CTaskSimpleFight *pTaskFight;
    eMeleeCommand nCommand = MCOMMAND_IDLE;
    if (m_bIsFinished)
        return true;
    float fShootRate = pPed->m_nShootRate;
    if (pPed->GetCharCreatedBy() != MISSION_CHAR && pPed->GetPedType() != PEDTYPE_COP &&
        pPed->m_nShootRate == FIGHT_CONTROL_DEFAULT_SHOOT_RATE)
        fShootRate = pPed->m_pPedStats->m_nStatFlags;
    pPed->GiveWeaponAtStartOfFight();
    if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
    {
        pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
            new CTaskSimpleFight(m_pTargetEntity, MCOMMAND_IDLE, FIGHT_CONTROL_TIME_TO_IDLE));
        m_nNextAttackTime = 0;
    }
    else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_FIGHT)
    {
        pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }
    // A fix of PC's own (#4427, wrapA): PC tests `m_nNextAttackTime <= now` here and the other times of this file the
    // same way (`now > t`, `now < t`, `now > start + length`), so once the game clock (saved with the game) wrapped to
    // 0 after 2^32 ms (49.7 days) a time from before the wrap stayed ahead of it (a fighter or shooter that never
    // attacked, strafed or ducked again, a drive-by's line of sight never checked again) and one that overflowed was
    // behind it at once. Times go by CTimer::HasReachedOrUnset/HasPassedOrUnset, the clock's signed difference; lengths
    // from a start by the time since it, the clock's unsigned difference
    else if (CTimer::HasReachedOrUnset(m_nNextAttackTime))
    {
        m_nNextAttackTime = 0;
        nCommand = MCOMMAND_ATTACK_1;
        if (pPed->m_nExtraMeleeCombo != MCOMBO_UNARMED_1 && pPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_UNARMED)
            nCommand = MCOMMAND_ATTACK_2;
    }
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). Between its attacks a melee
    // ped draws the chance of starting a 0.5-2 s block (2 in 100 at the default shoot rate) every frame, so the faster
    // the frame rate the more it blocks: an unarmed ped fighting CJ asked to block for 39% of the time at 25 fps, 86%
    // at 300 and 98% uncapped. Here the chance is drawn once every 40 ms of the game clock, PC's frame at its 25 fps
    // (and CalcMoveCommand's shuffle and side step chances the same)
    else if (m_pTargetEntity->GetIsTypePed() && m_nBlockCounter == 0 &&
             CTimer::IsNewStep(FIGHT_CONTROL_ROLL_FRAME_MS) &&
             CGeneral::GetRandomNumberInRange(0.0f,
                                              100.0f) < fShootRate * FIGHT_CONTROL_BLOCK_CHANCE /
                                                  FIGHT_CONTROL_SHOOT_RATE_SCALE)
    {
        m_nBlockCounter =
            CGeneral::GetRandomNumberInRange((int32)FIGHT_CONTROL_BLOCK_MINTIME, (int32)FIGHT_CONTROL_BLOCK_MAXTIME);
        nCommand = MCOMMAND_BLOCK;
    }
    else if (m_nBlockCounter > 0)
    {
        if (m_nBlockCounter > CTimer::GetTimeElapsedInMilliseconds())
            m_nBlockCounter -= CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nBlockCounter = 0;
        nCommand = MCOMMAND_BLOCK;
    }
    pTaskFight = (CTaskSimpleFight *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
    m_fAttackRange = pTaskFight->GetRange();
    if (m_nNextAttackTime == 0)
    {
        float fAttackTimeMult =
            CGeneral::GetRandomNumberInRange(FIGHT_CONTROL_ATTACK_TIME_RAND_MIN, FIGHT_CONTROL_ATTACK_TIME_RAND_MAX) /
            (FIGHT_CONTROL_ATTACK_TIME_BASE +
             FIGHT_CONTROL_ATTACK_TIME_RATE_MULT * (fShootRate * m_fAttackFreq / FIGHT_CONTROL_SHOOT_RATE_SCALE));
        m_nNextAttackTime = DEFAULT_FIGHT_ATTACK_PERIOD;
        m_nNextAttackTime *= fAttackTimeMult;
        m_nNextAttackTime += CTimer::GetTimeInMilliseconds();
    }
    // libGTASA tests pTaskFight on the combo test's line (2052:16, the combo's compare at 2052:5) and its NULL path
    // skips ControlFight, which is one level in (2063:28). cl drops both tests: the NULL case returned above
    if (pTaskFight && pTaskFight->GetCurrentCombo() <= MCOMBO_MOVE)
    {
        int16 nMoveCommand = CalcMoveCommand(pPed);
        if (nMoveCommand > -1)
            nCommand = (eMeleeCommand)nMoveCommand;
    }
    if (pTaskFight)
        pTaskFight->ControlFight(m_pTargetEntity, nCommand);
    return false;
}

int16 CTaskSimpleFightingControl::CalcMoveCommand(CPed *pPed)
{
    if (m_pTargetEntity == NULL)
        return -1;
    CVector vecDiff = m_pTargetEntity->GetPosition() - pPed->GetPosition();
    float fRangeDiff = vecDiff.Magnitude();
    float fAngleDiff = CMaths::ATan2(-vecDiff.x, vecDiff.y) - pPed->GetCurrentHeading();
    if (fAngleDiff > PI)
        fAngleDiff -= 2.0f * PI;
    else if (fAngleDiff < -PI)
        fAngleDiff += 2.0f * PI;
    float fHeadingDiff = CMaths::Abs(fAngleDiff);
    if (fHeadingDiff > FIGHTING_MAX_HEADING_DIFF)
    {
        m_nNextAttackTime += CTimer::GetTimeElapsedInMilliseconds();
        return MCOMMAND_IDLE;
    }
    else if (m_pTargetEntity->GetIsTypePed())
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page): the shuffle (1 in 16) and
        // side step (1 in 64 each way) chances below are drawn once every 40 ms of the game clock, PC's frame at its
        // 25 fps, not every frame (ProcessPed's block chance has the same fix)
        bool bRollFrame = CTimer::IsNewStep(FIGHT_CONTROL_ROLL_FRAME_MS);
        bool bNecessaryMoveFwd = bRollFrame && (CGeneral::GetRandomNumber() & FIGHT_CONTROL_SHUFFLE_ROLL_MASK) == 0;
        if (fRangeDiff - m_fAttackRange > FIGHT_CONTROL_RANGE_TOLERANCE)
            return MCOMMAND_MOVE_FWD;
        else if (fRangeDiff - m_fAttackRange > -FIGHT_CONTROL_RANGE_TOLERANCE)
        {
            if (bNecessaryMoveFwd)
                return MCOMMAND_SHUFFLE_FWD;
        }
        else if (fRangeDiff < FIGHT_CONTROL_MIN_RANGE)
        {
            if (bNecessaryMoveFwd)
                return MCOMMAND_SHUFFLE_BACK;
        }
        else if (bRollFrame && (CGeneral::GetRandomNumber() & FIGHT_CONTROL_SIDESTEP_ROLL_MASK) == 0)
            return MCOMMAND_SHUFFLE_LEFT;
        else if (bRollFrame && (CGeneral::GetRandomNumber() & FIGHT_CONTROL_SIDESTEP_ROLL_MASK) == 0)
            return MCOMMAND_SHUFFLE_RIGHT;
    }
    else if (m_pTargetEntity->GetIsTypeVehicle())
    {
        CVector normals[FIGHT_CONTROL_NUM_BOX_PLANES];
        float dists[FIGHT_CONTROL_NUM_BOX_PLANES];
        CPedGeometryAnalyser::ComputeEntityBoundingBoxPlanes(m_pTargetEntity->GetPosition().z, *m_pTargetEntity,
                                                             normals, dists);
        int iSide = CPedGeometryAnalyser::ComputeEntityHitSide(pPed->GetPosition(), *m_pTargetEntity);
        float fDist = DotProduct(normals[iSide], pPed->GetPosition());
        fDist += dists[iSide];
        if (fDist > FIGHT_CONTROL_VEHICLE_RANGE)
            return MCOMMAND_MOVE_FWD;
    }
    else
    {
        if (fRangeDiff - m_fAttackRange > FIGHT_CONTROL_OBJECT_RANGE_TOLERANCE)
            return MCOMMAND_MOVE_FWD;
    }
    return -1;
}

// The constructors (with their destructors) are at libGTASA's places, after the previous class's functions that wait
// for a later pass: here after CalcMoveCommand (:2070, :2166). Each constructor is where its class's ??_E is written,
// so the ??_E copies interleave with the held functions as the original's do (624b30-624dc0). The same holds for the
// KillPedOnFoot*, DestroyCar*, RoadRage and KillAllThreats constructors below.
CTaskSimpleUseGun::CTaskSimpleUseGun(CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength,
                                     bool8 bAimImmediate)
    : CTaskSimple()
{
    m_bIsFinished = false;
    m_bIsInControl = true;
    m_bMoveControl = false;
    m_bFiredGun = false;
    m_bBlockedLOS = false;
    m_nFireGunThisFrame = 0;
    m_bSkipAim = false;
    m_nNextCommand = nCommand;
    m_nLastCommand = -1;
    m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_vecCoords = vecTarget;
    m_pAnim = NULL;
    m_pWeaponInfo = NULL;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    m_armIkInUse = false;
    m_lookIkInUse = false;
    m_bAimImmediate = bAimImmediate;
}

CTaskSimpleUseGun::~CTaskSimpleUseGun()
{
    TIDYREF(m_pTargetEntity, &m_pTargetEntity);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

void CTaskSimpleUseGun::Reset(CPed *pPed, CEntity *pTargetEntity, CVector vecTarget, int8 nCommand, int16 nBurstLength)
{
    m_vecCoords = vecTarget;
    m_nBurstLength = nBurstLength;
    m_nBurstShots = 0;
    m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    m_bBlockedLOS = false;
    AbortIK(pPed);
    m_armIkInUse = false;
    m_lookIkInUse = false;
    if (pTargetEntity != m_pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
}

void CTaskSimpleUseGun::AbortIK(CPed *pPed)
{
    if (m_armIkInUse)
    {
        if (g_ikChainMan.IsArmPointing(USE_GUN_RIGHT_ARM, pPed))
            g_ikChainMan.AbortPointArm(USE_GUN_RIGHT_ARM, pPed, USE_GUN_IK_BLEND_TIME);
        if (g_ikChainMan.IsArmPointing(USE_GUN_LEFT_ARM, pPed))
            g_ikChainMan.AbortPointArm(USE_GUN_LEFT_ARM, pPed, USE_GUN_IK_BLEND_TIME);
        m_armIkInUse = false;
    }
    if (m_lookIkInUse)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        m_lookIkInUse = false;
    }
    pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
}

bool CTaskSimpleUseGun::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        RemoveStanceAnims(pPed, -4.0f);
        if (iPriority == ABORT_PRIORITY_IMMEDIATE)
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                         ANIM_INSTANT_BLEND_DELTA);
        if (m_pAnim)
        {
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}


// the minigun's shortest time between shots (#4956): PC's 25 fps frame, 40 ms
#define MINIGUN_SHOT_INTERVAL_MS 40

// CWeaponInfo::GetAnimLoopEnd for fLoopEnd is the original's out-of-line call to its copy (608f20, as
// GetAnimLoopStart's 608f00)
bool CTaskSimpleUseGun::ProcessPed(CPed *pPed)
{
    if (m_lookIkInUse)
    {
        if (!g_ikChainMan.IsLooking(pPed))
            m_lookIkInUse = false;
    }
    if (m_armIkInUse)
    {
        if (!g_ikChainMan.IsArmPointing(USE_GUN_RIGHT_ARM, pPed))
            m_armIkInUse = false;
    }

    m_nFireGunThisFrame = 0;

    if (m_pWeaponInfo == NULL)
    {
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_nChosenWeapon != pPed->m_nCurrentWeapon)
            return false;
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
        if (m_pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE || m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
        {
            m_bIsFinished = true;
            m_pWeaponInfo = NULL;
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
    }
    else if (m_pWeaponInfo != CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);

    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) || !pPed->GetPlayerData())
        pPed->m_nPedFlags.bTestForBlockedPositions = true;

    if (m_bIsFinished)
    {
        RemoveStanceAnims(pPed, -4.0f);
        AbortIK(pPed);
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
        return true;
    }

    if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_fAttackButtonCounter > 0.0)
        pPed->GetPlayerData()->m_fAttackButtonCounter *= CMaths::Pow(WEAPON_RE_AIM_RATE, CTimer::GetTimeStep());

    if (m_bIsInControl)
    {
        m_nCountDownFrames = USE_GUN_NO_COUNTDOWN;
    }
    else
    {
        m_bFiredGun = false;
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        if (m_nCountDownFrames-- == 0)
        {
            m_bIsFinished = true;
            RemoveStanceAnims(pPed, -4.0f);
            AbortIK(pPed);
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
            return true;
        }
        return false;
    }

    // the flag starts false, is set on the blocked path and cleared for a pistol whip: the original's DWARF location list
    // has it const 0, then const 1 (#2145, #2436)
    bool bPositionBlocked = false;

    if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) ||
        (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked &&
         !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM)))
    {
        bPositionBlocked = true;
        if (m_nLastCommand == GCOMMAND_PISTOLWHIP || (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_pAnim == NULL))
            bPositionBlocked = false;
    }
    else if (m_nNextCommand == GCOMMAND_PISTOLWHIP && m_nLastCommand <= GCOMMAND_FIREBURST)
    {
        if (m_pAnim)
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        AbortIK(pPed);
    }

    if (bPositionBlocked == true &&
        (m_pAnim != NULL || (m_nNextCommand >= GCOMMAND_AIM && m_nNextCommand <= GCOMMAND_FIREBURST)))
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
        AbortIK(pPed);
        m_bBlockedLOS = true;
        if (m_nLastCommand == GCOMMAND_FIREBURST)
            m_nLastCommand = GCOMMAND_AIM;
    }
    else if (m_pAnim == NULL)
    {
        StartAnim(pPed);
        if (m_pAnim == NULL)
            AbortIK(pPed);
    }
    else
    {
        if (m_nLastCommand == GCOMMAND_RELOAD)
        {
            if (m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD && m_pAnim->GetAnimId() != ANIM_WEAPON_RELOAD_CROUCH &&
                m_pAnim->GetBlendDelta() >= 0.0f)
                m_pAnim->SetBlendDelta(-4.0f);
        }
        else if (m_nLastCommand == GCOMMAND_PISTOLWHIP)
        {
            tMeleeComboSet &currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
            int32 nAttack = pPed->m_nPedFlags.bIsDucking;

            if (m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f &&
                m_pAnim->GetCurrentTime() > currentCombo.aFireTime[nAttack] &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < currentCombo.aFireTime[nAttack])
            {
                CVector vec = pPed->GetMatrix() * CTaskSimpleFight::m_aHitOffset[currentCombo.aHitLevel[nAttack]];

                CTaskSimpleFight tempFightTask(m_pTargetEntity, MCOMMAND_ATTACK_1, USE_GUN_WHIP_IDLE_PERIOD);
                tempFightTask.m_nComboSet = MCOMBO_PISTOL_WHIP;
                tempFightTask.m_nCurrentMove = nAttack;
                tempFightTask.m_nLastCommand = MCOMMAND_ATTACK_1;
                tempFightTask.m_pAnim = m_pAnim;
                tempFightTask.FightStrike(pPed, vec);

                tempFightTask.m_pAnim = NULL;
            }

            CVector vecDir;
            if (m_pTargetEntity)
            {
                vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
                pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
            }
        }
        else if (m_nLastCommand > GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD &&
                 m_pAnim->GetBlendDelta() >= 0.0f)
        {
            float fLoopStart = m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking);
            float fLoopEnd = m_pWeaponInfo->GetAnimLoopEnd(pPed->m_nPedFlags.bIsDucking);
            float fLoopFire = m_pWeaponInfo->GetAnimFireTime(pPed->m_nPedFlags.bIsDucking);
            float fLoopFire2 = fLoopFire + 0.5f * (fLoopEnd - fLoopStart);

            if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
            {
                if (m_pAnim->GetBlendAmount() < USE_GUN_FIRE_ANIM_BLENDED_IN ||
                    pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                {
                    if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() >= fLoopStart &&
                        m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart)
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetCurrentTime(fLoopStart);
                    }
                }
                else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() == fLoopStart)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            }

            if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CONTINUOUSFIRE))
            {
                if ((m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST) &&
                    m_pAnim->GetCurrentTime() > fLoopStart && m_pAnim->GetCurrentTime() < fLoopEnd &&
                    m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                {
                    if (!m_bFiredGun || (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0) ||
                        m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        m_nFireGunThisFrame |= 1;
                        m_bFiredGun = true;

                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;

                        m_nNextCommand = GCOMMAND_NONE;

                        if (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)
                            m_nBurstShots -= 1;
                        else
                            m_nBurstShots = 0;
                    }
                    else
                    {
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                        m_pAnim->SetBlendDelta(-4.0f);
                    }
                }
            }
            else
            {
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A gun fires when
                // its anim passes the fire time, once a loop, but the minigun's loop (weapon.dat's 11-12) is shorter
                // than a 25 fps frame, so it fires on every frame up to about 70 a second: 25 rounds a second at
                // 25 fps, 30 at 30, 60 at 60 and about 70 from 140 fps, each 140 damage. Here the minigun fires at
                // most once in each 40 ms (PC's 25 fps frame) of the game clock: not in the 40 ms its last shot was in
                // (CWeapon::Fire leaves m_nTimer at that shot's time, as it sets a ped's minigun no timer), so 25 a
                // second at every rate, as at 25 fps; the other guns' loops are longer than a frame, and they're
                // untouched
                if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > fLoopFire &&
                    m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire &&
                    (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST) &&
                    (pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_MINIGUN ||
                     CTimer::IsNewStepSince(CTimer::GetTimeInMilliseconds(), pPed->GetWeapon()->m_nTimer,
                                            MINIGUN_SHOT_INTERVAL_MS)))
                {
                    m_nFireGunThisFrame |= 1;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }

                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked &&
                    m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > fLoopFire2 &&
                    m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopFire2 &&
                    (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
                {
                    m_nFireGunThisFrame |= 2;
                    m_bFiredGun = true;
                    if (m_nBurstShots > 0)
                        m_nBurstShots -= 1;
                }
            }

            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                (m_nLastCommand != GCOMMAND_AIM || m_nNextCommand > GCOMMAND_AIM) &&
                (m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() || m_pAnim->GetBlendDelta() >= 0.0f))
            {
                if (m_nLastCommand > GCOMMAND_RELOAD || m_nNextCommand > GCOMMAND_RELOAD)
                {
                    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_PLAYS_ANIM_OUT))
                        m_pAnim->SetBlendDelta(-4.0f);
                    else
                    {
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                        if (m_pAnim->GetCurrentTime() <= fLoopStart)
                            m_pAnim->SetCurrentTime(fLoopEnd);
                    }
                }
                else if (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f &&
                         pPed->GetWeapon()->GetWeaponState() != WEAPONSTATE_RELOADING)
                    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                {
                    m_nLastCommand = m_nNextCommand;
                    m_nNextCommand = GCOMMAND_NONE;
                    if (m_nLastCommand == GCOMMAND_FIREBURST)
                        m_nBurstShots = m_nBurstLength;
                }
                else if (m_nLastCommand == GCOMMAND_AIM && m_nNextCommand != GCOMMAND_AIM)
                    m_nLastCommand = GCOMMAND_NONE;
            }
            else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                     ((m_pAnim->GetCurrentTime() >= fLoopStart &&
                       m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() < fLoopStart) ||
                      m_pAnim->GetCurrentTime() + m_pAnim->GetTimeStep() >= fLoopStart))
            {
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_pAnim->SetCurrentTime(fLoopStart);
            }

            if (m_pAnim->GetCurrentTime() > fLoopEnd && m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fLoopEnd)
            {
                if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST ||
                    (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0 && m_nNextCommand != GCOMMAND_RELOAD))
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                        m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    else
                        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);

                    if (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST)
                    {
                        if (m_nNextCommand > m_nLastCommand)
                            m_nLastCommand = m_nNextCommand;
                        if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots == 0)
                            m_nBurstShots = m_nBurstLength;
                        m_nNextCommand = GCOMMAND_NONE;
                    }
                }
                else if (m_nNextCommand == GCOMMAND_AIM)
                {
                    m_pAnim->SetCurrentTime(fLoopStart);
                    m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                    m_nLastCommand = GCOMMAND_AIM;
                    m_nNextCommand = GCOMMAND_NONE;
                }
            }

            if (m_pAnim->GetCurrentTime() > m_pWeaponInfo->m_animBreakoutTime && m_nNextCommand == GCOMMAND_END_NOW)
            {
                m_bIsFinished = true;
                if (!m_pAnim->IsFlagSet(ABA_FLAG_USER3))
                    m_pAnim->SetBlendDelta(-4.0f);
                else
                    m_pAnim->SetBlendDelta(-1.0f);
            }
        }
        else if (m_nLastCommand == GCOMMAND_NONE && m_pAnim->GetBlendAmount() > 0.0f &&
                 m_pAnim->GetBlendDelta() >= 0.0f)
            m_pAnim->SetBlendDelta(-4.0f);

        bool targetDead = false;
        m_bSkipAim = false;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            CVector vecTempTarget, vecTempStart;
            if (m_pTargetEntity)
            {
                if (m_pTargetEntity->GetIsTypePed())
                {
                    ((CPed *)m_pTargetEntity)->GetBonePosition((RwV3d &)vecTempTarget, BONETAG_SPINE1, false);
                    if (((CPed *)m_pTargetEntity)->m_nHealth <= 0.0f)
                        targetDead = true;
                }
                else
                    vecTempTarget = m_pTargetEntity->GetPosition();
            }
            else if (pPed->IsPlayer() && TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON)
                TheCamera.Find3rdPersonCamTargetVector(ATTACK_CAM_TARGET_RANGE,
                                                       pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT),
                                                       vecTempStart, vecTempTarget);
            else
                vecTempTarget = m_vecCoords;

            if (vecTempTarget.x != 0.0f || vecTempTarget.y != 0.0f)
            {
                vecTempTarget -= pPed->GetPosition();
                vecTempTarget.Normalise();

                float fTargetHeading = CMaths::ATan2(-vecTempTarget.x, vecTempTarget.y);
                fTargetHeading -= pPed->GetCurrentHeading();
                if (fTargetHeading > PI)
                    fTargetHeading -= TWOPI;
                else if (fTargetHeading < -PI)
                    fTargetHeading += TWOPI;

                // too far round to the left or right (a dead target narrows the arc): don't aim
                if (fTargetHeading > PISTOL_AIM_LEFT_LIMIT - targetDead * PISTOL_AIM_DEAD_TARGET ||
                    fTargetHeading < PISTOL_AIM_RIGHT_LIMIT + targetDead * PISTOL_AIM_DEAD_TARGET)
                    m_bSkipAim = true;

                float dotProd = DotProduct(pPed->GetUp(), vecTempTarget);
                if (targetDead && dotProd < -USE_GUN_DEAD_TARGET_BELOW_DOT)
                    m_bSkipAim = true;
            }

            if (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked)
                m_bSkipAim = true;
        }

        if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD && !m_bSkipAim)
            AimGun(pPed);
        else
            AbortIK(pPed);
    }

    if (!m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) || pPed->m_nPedFlags.bIsDucking || m_bMoveControl)
        SetMoveAnim(pPed);

    if (m_nNextCommand < GCOMMAND_END_LEISURE &&
        !(m_nNextCommand == GCOMMAND_RELOAD &&
          (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)))
        m_nNextCommand = GCOMMAND_NONE;

    m_bIsInControl = false;
    return false;
}

bool CTaskSimpleUseGun::ControlGun(CPed *pPed, CEntity *pTargetEntity, int8 nCommand)
{
    m_bIsInControl = true;
    if (pTargetEntity != m_pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        if (m_pTargetEntity)
            REGREF(m_pTargetEntity, &m_pTargetEntity);
        AbortIK(pPed);
        m_armIkInUse = false;
        m_lookIkInUse = false;
    }
    if (nCommand > m_nNextCommand)
        m_nNextCommand = nCommand;
    return true;
}

bool CTaskSimpleUseGun::PlayerPassiveControlGun()
{
    m_bIsInControl = true;
    if (m_nLastCommand < GCOMMAND_FIRE && m_nNextCommand < GCOMMAND_FIRE)
    {
        m_nNextCommand = GCOMMAND_END_LEISURE;
        return true;
    }
    return false;
}

// the smallest ramp a frame while the move command is under USE_GUN_MIN_MOVE (#4956): PC's ramp in a 25 fps frame,
// USE_GUN_MOVE_MAX_ACCEL (0.07) a time step over a frame of 2.0 of time step
#define USE_GUN_MOVE_MIN_RAMP 0.14f

bool CTaskSimpleUseGun::ControlGunMove(CVector2D *pMoveVec)
{
    float maxAccel = USE_GUN_MOVE_MAX_ACCEL * CTimer::GetTimeStep();
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The move command ramps up
    // by USE_GUN_MOVE_MAX_ACCEL a time step, but SetMoveAnim zeroes it again while it's under USE_GUN_MIN_MOVE, so
    // unless a frame's first step reaches that, the ped never moves: aiming, CJ can't walk forward above 35 fps
    // (0.07 a time step: 0.1 needs a time step of 1.43) nor diagonally above about 70. Here a command still under
    // the minimum ramps by at least a 25 fps frame's ramp (USE_GUN_MOVE_MIN_RAMP, 0.14), as at 25 fps; a stick
    // under the minimum still gives no move, and at 25 fps nothing changes
    if (CMaths::Abs(m_vecMoveCommand.x) + CMaths::Abs(m_vecMoveCommand.y) < USE_GUN_MIN_MOVE)
        maxAccel = CMaths::Max(maxAccel, USE_GUN_MOVE_MIN_RAMP);
    float diff = pMoveVec->y - m_vecMoveCommand.y;
    if (diff > maxAccel)
        m_vecMoveCommand.y += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.y -= maxAccel;
    else
        m_vecMoveCommand.y = pMoveVec->y;
    diff = pMoveVec->x - m_vecMoveCommand.x;
    if (diff > maxAccel)
        m_vecMoveCommand.x += maxAccel;
    else if (diff < -maxAccel)
        m_vecMoveCommand.x -= maxAccel;
    else
        m_vecMoveCommand.x = pMoveVec->x;
    m_bMoveControl = true;
    return true;
}

bool CTaskSimpleUseGun::SetPedPosition(CPed *pPed)
{
    if (m_pWeaponInfo == CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill()))
    {
        if (m_nFireGunThisFrame & 1)
            FireGun(pPed, false);
        if (m_nFireGunThisFrame & 2)
            FireGun(pPed, true);
        m_nFireGunThisFrame = 0;
    }
    return false;
}

// CTaskSimpleUseGun's StartCountDown (sub_61E160): CTaskSimpleGunControl inlines it, so its body comes first
void CTaskSimpleUseGun::StartCountDown(uint8 nNumIdleFrames, bool bMax)
{
    if (bMax)
        m_nCountDownFrames = m_nCountDownFrames < nNumIdleFrames ? m_nCountDownFrames : nNumIdleFrames;
    else
        m_nCountDownFrames = nNumIdleFrames;
    m_bFiredGun = false;
}

void CTaskSimpleUseGun::ClearAnim(CPed *pPed)
{
    if (m_pAnim && m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)
        m_pAnim->SetBlendDelta(-8.0f);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    m_pAnim = NULL;
    if (m_nLastCommand < GCOMMAND_END_LEISURE)
        m_nLastCommand = GCOMMAND_NONE;
    AbortIK(pPed);
}

bool CTaskSimpleUseGun::RequirePistolWhip(CPed *pPed, CEntity *pTargetEnt)
{
    CPed *pTestPed = NULL;
    CEntity **ppClosePeds = pPed->GetPedIntelligence()->GetNearbyPeds();
    int i = 0;
    if (pTargetEnt && pTargetEnt->GetIsTypePed())
    {
        // only the given target: one pass of the loop
        pTestPed = (CPed *)pTargetEnt;
        i = CEntityScanner::MAX_NUM_ENTITIES - 1;
    }

    CTaskSimpleUseGun *pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_PISTOLWHIP)
        return false;

    for (; i < CEntityScanner::MAX_NUM_ENTITIES; i++)
    {
        if (pTestPed == NULL && ppClosePeds[i])
            pTestPed = (CPed *)ppClosePeds[i];
        if (pTestPed)
        {
            CVector vecHeadPos;
            pTestPed->GetBonePosition(vecHeadPos, BONETAG_HEAD, false);
            if (pTestPed->IsAlive() && vecHeadPos.z > pPed->GetPosition().z &&
                vecHeadPos.z < pPed->GetPosition().z + USE_GUN_PISTOL_WHIP_MAX_HEAD_HEIGHT &&
                (!pTestPed->m_nPedFlags.bFallenDown ||
                 pPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GET_UP))
            {
                // the target must be in front (fFwd) and within the whip's range and angle
                float fFwd = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetForward());
                if (fFwd > 0.0f &&
                    (pTestPed->GetPosition() - pPed->GetPosition()).Magnitude2D() < USE_GUN_REQ_PISTOL_WHIP_RANGE)
                {
                    float fRight = DotProduct(pTestPed->GetPosition() - pPed->GetPosition(), pPed->m_pMat->GetRight());
                    if (CMaths::Abs(fRight) / fFwd < USE_GUN_REQ_PISTOL_WHIP_ANGLE_TAN)
                        return true;
                }
            }
        }
        pTestPed = NULL;
    }
    return false;
}

void CTaskSimpleUseGun::StartAnim(CPed *pPed)
{
    CTaskSimpleDuck *pDuck = NULL;
    if (pPed->m_nPedFlags.bIsDucking)
        pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);

    if (m_pAnim)
    {
        if (m_nNextCommand == GCOMMAND_END_NOW && m_pAnim->GetBlendDelta() > -8.0f &&
            m_pAnim->GetBlendAmount() > 0.0f && m_nLastCommand < GCOMMAND_RELOAD)
            m_pAnim->SetBlendDelta(-8.0f);
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }

    switch (m_nNextCommand)
    {
    case GCOMMAND_AIM:
    case GCOMMAND_FIRE:
    case GCOMMAND_FIREBURST:
        if (m_nNextCommand == GCOMMAND_AIM)
        {
            if (((m_vecMoveCommand.x != 0.0f || m_vecMoveCommand.y != 0.0f) &&
                 !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)) ||
                (pDuck && pDuck->StopAimGun()))
            {
                if (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST)
                    m_nLastCommand = GCOMMAND_AIM;
                return;
            }
        }
        else
        {
            if (pDuck && pDuck->StopFireGun())
                return;
        }
        if (m_nNextCommand == GCOMMAND_FIREBURST)
            m_nBurstShots = m_nBurstLength;
        if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                   ANIM_WEAPON_ATTACK_CROUCH, 8.0f);
        else
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                   ANIM_WEAPON_ATTACK, 8.0f);
        if (m_nLastCommand == GCOMMAND_RELOAD && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD2START))
        {
            m_pAnim->SetCurrentTime(m_pWeaponInfo->GetAnimLoopStart(pPed->m_nPedFlags.bIsDucking));
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
        }
        m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
        break;
    case GCOMMAND_RELOAD:
        if (pDuck && pDuck->StopFireGun())
            return;
        if (m_nLastCommand != GCOMMAND_RELOAD)
            m_nBurstShots = m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) ? 2 : 1;
        if (m_nBurstShots > 0)
        {
            if (pPed->m_nPedFlags.bIsDucking && m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CROUCHFIRE))
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                       ANIM_WEAPON_RELOAD_CROUCH, 8.0f);
            else
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_pWeaponInfo->GetAnimGroup(),
                                                       ANIM_WEAPON_RELOAD, 8.0f);
            m_pAnim->Start(0.0f);
            m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
            m_nBurstShots--;
        }
        else
            m_nNextCommand = GCOMMAND_NONE;
        break;
    case GCOMMAND_PISTOLWHIP:
    {
        if (pDuck && pDuck->StopAimGun())
            return;
        tMeleeComboSet &currentCombo = CTaskSimpleFight::m_aComboData[MCOMBO_PISTOL_WHIP - MCOMBO_UNARMED_1];
        AnimationId animId = pPed->m_nPedFlags.bIsDucking ? ANIM_MELEE_ATTACK_2 : ANIM_MELEE_ATTACK_1;
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, currentCombo.nAnimGroup, animId, 8.0f);
        m_pAnim->SetFinishCallback(FinishGunAnimCB, this);
    }
    break;
    case GCOMMAND_NONE:
    case GCOMMAND_END_LEISURE:
        RemoveStanceAnims(pPed, 4.0f);
        m_bIsFinished = true;
        break;
    case GCOMMAND_END_NOW:
        RemoveStanceAnims(pPed, 8.0f);
        m_bIsFinished = true;
        break;
    }
    m_nLastCommand = m_nNextCommand;
    m_nNextCommand = GCOMMAND_NONE;
}

// Android's code with PC's differences (the duck test's three commands, the 0.16 and 0.02 multiplies, the reciprocal
// of fMoveLength). The blend amount's clamp is Maths.h's CLAMP macro: CMaths::Max stays a call, and across it cl
// spills fMoveLength, which the original keeps on the FP stack.
void CTaskSimpleUseGun::SetMoveAnim(CPed *pPed)
{
    float fMoveLength, fRealMoveLength;
    CAnimBlendAssociation *pAnimStance =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE);
    CAnimBlendAssociation *pAnimFwd = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD);
    CAnimBlendAssociation *pAnimLeft =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT);
    CAnimBlendAssociation *pAnimBack =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK);
    CAnimBlendAssociation *pAnimRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT);

    if (pPed->m_nPedFlags.bIsDucking)
    {
        CTaskSimpleDuck *pDuck = pPed->GetPedIntelligence()->GetTaskDuck(true);
        if (pDuck && (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST ||
                      m_nLastCommand == GCOMMAND_RELOAD))
            pDuck->ForceStopMove();
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        m_bMoveControl = false;
        return;
    }
    if (m_bMoveControl && (m_nLastCommand != GCOMMAND_FIRE || m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE)))
    {
        fMoveLength = CMaths::Abs(m_vecMoveCommand.x) + CMaths::Abs(m_vecMoveCommand.y);
        fRealMoveLength = m_vecMoveCommand.Magnitude();
    }
    else
    {
        fMoveLength = 0.0f;
        fRealMoveLength = 0.0f;
    }

    float fBlendAmountForMovement = 1.0f;
    if (fMoveLength < USE_GUN_MIN_MOVE)
    {
        if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            pPed->SetMoveState(PEDMOVE_STILL);
            // Fix from SilentPatch (MIT, by Silent): cops don't hold a one-handed gun tilted like a gangster (by
            // iFarbod). PC gave the gang stance to gangs 1 to 9 and the cops; the ten gangs, the dealers and the
            // criminals get it, as SilentPatch has it (CTaskSimpleGunControl::ProcessPed has the same test)
            if ((pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_DEALER) ||
                pPed->GetPedType() == PEDTYPE_CRIMINAL)
                pAnimStance = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                           ANIM_STD_GANG_WEAPON_IDLE, 4.0f);
            else
                pAnimStance = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup,
                                                           ANIM_STD_IDLE, 8.0f);
        }
        else
            pAnimStance =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_STANCE, 8.0f);

        if (pAnimFwd)
            pAnimFwd->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimLeft)
            pAnimLeft->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimBack)
            pAnimBack->ClearFlag(ABA_FLAG_ISPLAYING);
        if (pAnimRight)
            pAnimRight->ClearFlag(ABA_FLAG_ISPLAYING);

        if (pAnimStance && pAnimStance->GetBlendAmount() > USE_GUN_STANCE_BLENDED_IN)
        {
            if (pAnimFwd)
                pAnimFwd->SetCurrentTime(0.0f);
            if (pAnimLeft)
                pAnimLeft->SetCurrentTime(0.0f);
            if (pAnimBack)
                pAnimBack->SetCurrentTime(0.0f);
            if (pAnimRight)
                pAnimRight->SetCurrentTime(0.0f);
        }
        m_vecMoveCommand = CVector2D(0.0f, 0.0f);
        m_bMoveControl = false;
        return;
    }
    else if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        // pAnimFwd holds whichever move anim is blended in (its location list and the line table's columns)
        if (m_vecMoveCommand.x > USE_GUN_SIDE_MOVE)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT, 8.0f);
        else if (m_vecMoveCommand.x < -USE_GUN_SIDE_MOVE)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT, 8.0f);
        else if (m_vecMoveCommand.y > 0.0f)
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK, 8.0f);
        else
            pAnimFwd =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD, 8.0f);
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
        pPed->SetMoveState(PEDMOVE_NONE);
        return;
    }
    if (pAnimStance)
    {
        if (pAnimStance->GetBlendDelta() >= 0.0f)
        {
            pAnimStance->SetBlendDelta(0.0f);
            // libGTASA's DWARF has CMaths::Max inlined here (3138), but PC's text didn't call it: this block is under
            // five tests (C2's frequency 1/32), where CMaths::Max scores weighted=92 against inlT=74 and stays a call,
            // as PC's other cold sites do (54 calls of its copy at 420800), and PC's SetMoveAnim has none
            pAnimStance->SetBlendAmount(
                MAX(0.0f, pAnimStance->GetBlendAmount() + -8.0f * CTimer::GetTimeStep() / TIMER_STEPS_PER_SECOND));
        }
        fBlendAmountForMovement =
            1.0f - CLAMP(pAnimStance->GetBlendAmount() +
                             pAnimStance->GetBlendDelta() * CTimer::GetTimeStep() / TIMER_STEPS_PER_SECOND,
                         0.0f, 1.0f);
    }

    float fBlendX = fBlendAmountForMovement * m_vecMoveCommand.x / fMoveLength;
    float fBlendY = fBlendAmountForMovement * m_vecMoveCommand.y / fMoveLength;

    if (fBlendX > 0.0f)
    {
        if (pAnimLeft)
        {
            pAnimLeft->SetBlendAmount(0.0f);
            pAnimLeft->SetBlendDelta(0.0f);
        }
        if (pAnimRight == NULL)
            pAnimRight = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_RIGHT);
        pAnimRight->SetBlendAmount(fBlendX);
        pAnimRight->SetBlendDelta(0.0f);
        pAnimRight->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimRight->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendX < 0.0f)
    {
        if (pAnimRight)
        {
            pAnimRight->SetBlendAmount(0.0f);
            pAnimRight->SetBlendDelta(0.0f);
        }
        if (pAnimLeft == NULL)
            pAnimLeft = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_LEFT);
        pAnimLeft->SetBlendAmount(-fBlendX);
        pAnimLeft->SetBlendDelta(0.0f);
        pAnimLeft->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimLeft->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (fBlendY < 0.0f)
    {
        if (pAnimBack)
        {
            pAnimBack->SetBlendAmount(0.0f);
            pAnimBack->SetBlendDelta(0.0f);
        }
        if (pAnimFwd == NULL)
            pAnimFwd = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_FWD);
        pAnimFwd->SetBlendAmount(-fBlendY);
        pAnimFwd->SetBlendDelta(0.0f);
        pAnimFwd->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimFwd->SetFlag(ABA_FLAG_ISPLAYING);
    }
    else if (fBlendY > 0.0f)
    {
        if (pAnimFwd)
        {
            pAnimFwd->SetBlendAmount(0.0f);
            pAnimFwd->SetBlendDelta(0.0f);
        }
        if (pAnimBack == NULL)
            pAnimBack = CAnimManager::AddAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_BACK);
        pAnimBack->SetBlendAmount(fBlendY);
        pAnimBack->SetBlendDelta(0.0f);
        pAnimBack->SetSpeed(m_pWeaponInfo->GetMoveSpeed() * fRealMoveLength);
        pAnimBack->SetFlag(ABA_FLAG_ISPLAYING);
    }

    if (m_nLastCommand == GCOMMAND_AIM && m_pAnim && m_pAnim->GetBlendAmount() > 0.0f &&
        m_pAnim->GetBlendDelta() >= 0.0f && !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEAIM))
        m_pAnim->SetBlendDelta(-4.0f);
    m_bMoveControl = false;
}

void CTaskSimpleUseGun::RemoveStanceAnims(CPed *pPed, float fBlendDelta)
{
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime())
    {
        if (m_pWeaponInfo && m_pWeaponInfo->m_animLoopStart == m_pAnim->GetCurrentTime())
            m_pAnim->SetCurrentTime(m_pWeaponInfo->m_animLoopEnd);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    }

    // each association is fetched in its `if` test, as libGTASA has it: pAnim's and bFoundAnim's declaration lines
    // (DWARF 3233, 3234) have no code, and rows 3236/3240/3244/3248/3252 each hold the call (:14) and m_pRwObject's
    // load (:61) on the test's own row (:5), the call `(pAnim = ` after the test's column
    CAnimBlendAssociation *pAnim;
    bool bFoundAnim = false;

    if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_STANCE)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_FWD)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_LEFT)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_BACK)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_WEAPON_RIGHT)))
    {
        pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        bFoundAnim = true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    pPed->m_eMoveStateAnim = PEDMOVE_STILL;

    if (bFoundAnim)
    {
        CPad *pPad;
        if (pPed->IsPlayer() && (pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer()) &&
            (pPad->GetPedWalkUpDown() > USE_GUN_PAD_WALK_THRESHOLD ||
             pPad->GetPedWalkUpDown() < -USE_GUN_PAD_WALK_THRESHOLD ||
             pPad->GetPedWalkLeftRight() > USE_GUN_PAD_WALK_THRESHOLD || pPad->GetPedWalkLeftRight() <
                 -USE_GUN_PAD_WALK_THRESHOLD))
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_WALK, 8.0f)
                ->SetFlag(ABA_FLAG_ISPLAYING);
            pPed->SetMoveState(PEDMOVE_WALK);
            pPed->m_eMoveStateAnim = PEDMOVE_WALK;
            if (pPed->GetPlayerData())
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f)
                ->SetFlag(ABA_FLAG_ISPLAYING);
            if (m_nNextCommand == GCOMMAND_END_LEISURE && pPed->m_motionAnimGroup != ANIM_PLAYER_ROCKET_PED &&
                pPed->m_motionAnimGroup != ANIM_PLAYER_FAT_ROCKET_PED &&
                pPed->m_motionAnimGroup != ANIM_PLAYER_MUSCLE_ROCKET_PED)
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WEAPON_2IDLE, 8.0f);
        }
    }
}

void CTaskSimpleUseGun::FireGun(CPed *pPed, bool bLHand)
{
    CVector vecShotPos(0.0f, 0.0f, 0.0f);
    CVector vecBarrelPos = m_pWeaponInfo->GetWeaponFireOffset();
    if (!pPed->m_nPedFlags.bCalledPreRender)
    {
        vecShotPos = pPed->GetPosition();
        vecShotPos.z += ATTACK_GUN_HEIGHT;
        vecBarrelPos = vecShotPos;
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
            pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    }
    else if (bLHand)
    {
        pPed->GetBonePosition(vecShotPos, BONETAG_L_HAND, false);
        vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
        pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_L_HAND, false);

        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (g_ikChainMan.IsFacingTarget(pPed, 2))
                pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
            else
                pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
        }
    }
    else
    {
        pPed->GetBonePosition(vecShotPos, BONETAG_R_HAND, false);
        vecShotPos.z += vecBarrelPos.z + FIRE_GUN_TWEAK_SHOTPOS_Z;
        pPed->GetTransformedBonePosition(vecBarrelPos, BONETAG_R_HAND, false);

        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (g_ikChainMan.IsFacingTarget(pPed, 1))
                pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
            else
                pPed->m_ik.ClearFlag(PEDIK_GUN_REACHED_TARGET);
        }
    }

    // Fix from SilentPatch (MIT, by Silent): the muzzle flash shows on a clip's last bullet too. PC asked for the
    // weapon's state after the shot, and a clip's last bullet leaves it RELOADING, not FIRING, so that shot had no
    // flash; whether Fire fired is what counts
    bool bFired;
    if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        bFired = pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, &m_vecCoords, NULL);
    else
        bFired = pPed->GetWeapon()->Fire(pPed, &vecShotPos, &vecBarrelPos, m_pTargetEntity, NULL, NULL);

    if (!bFired)
        return;
    // in .data here (8d2e88)
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, bLHand);
}

void CTaskSimpleUseGun::AimGun(CPed *pPed)
{
    float armIKAimRate = ARM_IK_AIM_RATE;
    int32 armIKBlendTime = ARM_IK_AIM_BLEND_TIME;
    if (m_bAimImmediate)
    {
        armIKAimRate = 1.0f;
        armIKBlendTime = 0;
        m_bAimImmediate = false;
    }
    if (pPed->m_nPedFlags.bIsDucking || !m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
    {
        if (!pPed->m_ik.IsFlagSet(PEDIK_EVERYTHING_USED))
            AbortIK(pPed);
        pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
        pPed->m_ik.SetFlag(PEDIK_EVERYTHING_USED);
    }
    else
    {
        pPed->m_ik.SetFlag(PEDIK_USE_ARM);
        pPed->m_ik.ClearFlag(PEDIK_EVERYTHING_USED);
    }
    if (m_pTargetEntity)
    {
        CVector posn;
        if (m_pTargetEntity->GetIsTypePed())
        {
            if (pPed->GetPlayerData())
            {
                posn = pPed->GetPlayerData()->m_vecTargetBoneOffset;
                ((CPed *)m_pTargetEntity)
                    ->GetTransformedBonePosition((RwV3d &)posn, pPed->GetPlayerData()->m_nTargetBone, false);
            }
            else
                ((CPed *)m_pTargetEntity)->GetBonePosition((RwV3d &)posn, BONETAG_SPINE1, false);
        }
        else
            posn = m_pTargetEntity->GetPosition();
        if (!pPed->IsPlayer())
            pPed->Say(CONTEXT_GLOBAL_TARGET, 0, 1.0f, false, false, false);
        if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
        {
            if (!m_armIkInUse || !m_lookIkInUse)
            {
                int32 offsetBoneTag = -1;
                if (m_pTargetEntity->GetIsTypePed())
                {
                    if (pPed->IsPlayer())
                        offsetBoneTag = pPed->GetPlayerData()->m_nTargetBone;
                    else
                        offsetBoneTag = BONETAG_SPINE1;
                }
                if (!m_lookIkInUse && m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, m_pTargetEntity, USE_GUN_LOOK_TIME, offsetBoneTag, NULL,
                                        true, LOOK_AT_DEFAULT_SPEED,
                                        USE_GUN_IK_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                    m_lookIkInUse = true;
                }
                if (!m_armIkInUse)
                {
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, m_pTargetEntity, offsetBoneTag,
                                          NULL,
                                          armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                    if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                        g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, m_pTargetEntity,
                                              offsetBoneTag, NULL,
                                              armIKAimRate, armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                    m_armIkInUse = true;
                }
            }
            pPed->m_ik.RotateTorsoForArm(m_pTargetEntity->GetPosition());
        }
        else
            pPed->m_ik.PointGunAtPosition(posn, m_pAnim->GetBlendAmount());
    }
    else if (pPed->m_ik.IsFlagSet(PEDIK_USE_ARM))
    {
        if (pPed->GetPlayerData() && pPed->GetPlayerData()->m_bFreeAiming && m_vecCoords.x == 0.0f &&
            m_vecCoords.y == 0.0f &&
            (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON || TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_ATTACHED))
        {
            CVector vecStart, vecTarget;
            TheCamera.Find3rdPersonCamTargetVector(ATTACK_CAM_TARGET_RANGE,
                                                   pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT),
                                                   vecStart, vecTarget);
            if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
            {
                g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, USE_GUN_LOOK_TIME, -1, (RwV3d *)&vecTarget, true,
                                    LOOK_AT_DEFAULT_SPEED, USE_GUN_IK_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                m_lookIkInUse = true;
            }
            g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, NULL, -1, (RwV3d *)&vecTarget,
                                  armIKAimRate,
                                  armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, NULL, -1, (RwV3d *)&vecTarget,
                                      armIKAimRate,
                                      armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            m_armIkInUse = true;
            pPed->m_ik.RotateTorsoForArm(vecTarget);
        }
        else if (!m_armIkInUse || !m_lookIkInUse)
        {
            if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
            {
                if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN)
                    g_ikChainMan.LookAt("TaskUseGun", pPed, NULL, USE_GUN_LOOK_TIME, -1, (RwV3d *)&m_vecCoords, true,
                                        LOOK_AT_DEFAULT_SPEED, USE_GUN_IK_BLEND_TIME,
                                        LOOK_AT_DEFAULT_PRIORITY, false);
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, NULL, -1, (RwV3d *)&m_vecCoords,
                                      armIKAimRate,
                                      armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, NULL, -1, (RwV3d *)&m_vecCoords,
                                          armIKAimRate,
                                          armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            }
            else
            {
                RwV3d offset = {0.0f, 2.0f, 0.0f};
                if (m_pAnim->GetBlendAmount() > USE_GUN_IK_ANIM_BLENDED_IN && !m_lookIkInUse)
                {
                    g_ikChainMan.LookAt("TaskUseGun", pPed, pPed, USE_GUN_LOOK_TIME, BONETAG_R_UPPERARM, &offset, true,
                                        LOOK_AT_DEFAULT_SPEED,
                                        USE_GUN_IK_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY, false);
                    m_lookIkInUse = true;
                }
                g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_RIGHT_ARM, pPed, pPed, BONETAG_R_UPPERARM, &offset,
                                      armIKAimRate,
                                      armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
                if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && !pPed->m_nPedFlags.bLeftArmBlocked)
                    g_ikChainMan.PointArm("CTaskSimpleUseGun", USE_GUN_LEFT_ARM, pPed, pPed, BONETAG_R_UPPERARM,
                                          &offset, armIKAimRate,
                                          armIKBlendTime, USE_GUN_POINT_ARM_CULL_DIST);
            }
            m_armIkInUse = true;
        }
    }
    else if (m_vecCoords.x != 0.0f && m_vecCoords.y != 0.0f)
        pPed->m_ik.PointGunAtPosition(m_vecCoords, m_pAnim->GetBlendAmount());
    else if (pPed->IsPlayer())
        pPed->m_ik.PointGunInDirection(pPed->m_fCurrentHeading, pPed->GetPlayerData()->m_fLookPitch, false,
                                       m_pAnim->GetBlendAmount());
    else
        pPed->m_ik.PointGunInDirection(pPed->m_fLookHeading, 0.0f, false, m_pAnim->GetBlendAmount());
    if (m_pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_TWIN_PISTOL) && pPed->m_nPedFlags.bLeftArmBlocked &&
        g_ikChainMan.IsArmPointing(USE_GUN_LEFT_ARM, pPed))
        g_ikChainMan.AbortPointArm(USE_GUN_LEFT_ARM, pPed, USE_GUN_IK_BLEND_TIME);
}

void CTaskSimpleUseGun::FinishGunAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleUseGun *pFightTask = (CTaskSimpleUseGun *)pData;
    if (pFightTask->m_nBurstShots > 0 &&
        (pAnim->GetAnimId() == ANIM_WEAPON_RELOAD || pAnim->GetAnimId() == ANIM_WEAPON_RELOAD_CROUCH) &&
        pFightTask->m_nLastCommand == GCOMMAND_RELOAD)
    {
        if (pFightTask->m_nNextCommand < GCOMMAND_END_LEISURE)
            pFightTask->m_nNextCommand = GCOMMAND_RELOAD;
    }
    if (pFightTask->m_pAnim == pAnim)
        pFightTask->m_pAnim = NULL;
}

CTaskSimpleGunControl::CTaskSimpleGunControl(CEntity *pTargetEntity, const CVector *pTargetPos,
                                             const CVector *pMoveTarget, int8 nFiringTask, int16 nBurstLength,
                                             int32 nMaxDuration)
    : CTaskSimple(),
      m_pTargetEntity(NULL),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_vecMoveTarget(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_pTargetEntity = pTargetEntity;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
    m_nFiringTask = nFiringTask;
    m_nBurstLength = nBurstLength;
    m_fAttackFreq = 1.0f;
    m_nNextAttackTime = 0;
    m_nDuration = nMaxDuration;
    m_bFirstTime = true;
    m_bBlockedLOS = false;
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_bAimImmediate as the task pool's
    // slot held it (Android's constructor too); only CTaskComplexKillPedOnFootArmed sets it, through SetAimImmediate.
    // ProcessPed's first frame passes it to the CTaskSimpleUseGun it makes, and Clone copies it, so a script's gun task
    // (TASK_SHOOT_AT_COORD: Ammu-Nation's shooting-range shooters) aimed at once or with the gun blended up by the
    // slot's old byte, and its shots left the muzzle at another place. It starts unset
    m_bAimImmediate = false;
}

CTaskSimpleGunControl::~CTaskSimpleGunControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleGunControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent &&
        (pEvent->GetEventPriority() < E_PRIORITY_PED_LIKE ||
         (pEvent->GetEventType() >= CEventTypes::EVENT_VEHICLE_COLLISION &&
                                             pEvent->GetEventType() <= CEventTypes::EVENT_BUILDING_COLLISION)))
        return false;
    if (pPed->GetPedIntelligence()->GetTaskUseGun())
    {
        uint8 nFrames = GUN_CONTROL_ABORT_COUNTDOWN_FRAMES;
        if (iPriority == ABORT_PRIORITY_URGENT)
            nFrames = GUN_CONTROL_URGENT_COUNTDOWN_FRAMES;
        ((CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->StartCountDown(nFrames, false);
    }
    if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
        pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
    return true;
}

bool CTaskSimpleGunControl::ProcessPed(CPed *pPed)
{
    CTaskSimpleUseGun *pTaskUseGun;
    if (m_bIsFinished)
    {
        if ((pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun()))
            pTaskUseGun->StartCountDown(GUN_CONTROL_FINISH_COUNTDOWN_FRAMES, true);
        if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
            pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
        return true;
    }
    pPed->SetMoveState(PEDMOVE_STILL);
    int16 nCommand = GCOMMAND_NONE;
    bool bMonitorFiring = false;
    if (m_nFiringTask < FTASK_END)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
        {
            pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                new CTaskSimpleUseGun(m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength, m_bAimImmediate));
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            m_bAimImmediate = false;
        }
        else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_USE_GUN)
        {
            pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
            return false;
        }
        else if (m_bFirstTime)
        {
            m_nNextAttackTime = 0;
            m_bFirstTime = false;
            CTaskSimpleUseGun *pTaskUseGun = (CTaskSimpleUseGun *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack();
            pTaskUseGun->Reset(pPed, m_pTargetEntity, m_vecTargetPos, GCOMMAND_AIM, m_nBurstLength);
        }
    }
    pTaskUseGun = pPed->GetPedIntelligence()->GetTaskUseGun();
    // Fix from SilentPatch (MIT, by Silent): cops don't hold a one-handed gun tilted like a gangster (by iFarbod).
    // The gang stance (ANIM_STD_GANG_WEAPON_IDLE) goes to the ten gangs, the dealers and, standing still with a gun
    // aimed with the arm, the criminals, where PC had gangs 1 to 9 and the cops (as in CTaskSimpleUseGun::SetMoveAnim)
    if ((pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_DEALER) ||
        (pPed->GetPedType() == PEDTYPE_CRIMINAL && pPed->GetMoveState() == PEDMOVE_STILL &&
         pPed->m_eMoveStateAnim == PEDMOVE_STILL && pTaskUseGun && pTaskUseGun->GetWeaponInfo() &&
         pTaskUseGun->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM)))
    {
        CAnimBlendAssociation *pSpecialIdle =
            RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_GANG_WEAPON_IDLE);
        if (!pSpecialIdle || (pSpecialIdle->GetBlendAmount() < 1.0f && pSpecialIdle->GetBlendDelta() <= 0.0f))
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_GANG_WEAPON_IDLE, 4.0f);
    }
    if (pTaskUseGun)
        m_bBlockedLOS = pTaskUseGun->IsLineOfSightBlocked();
    CWeaponInfo *pWeaponInfo;
    if (pTaskUseGun && pTaskUseGun->GetWeaponInfo())
        pWeaponInfo = pTaskUseGun->GetWeaponInfo();
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    // GetWeaponState() as Android and libGTASA (inlined at 3743) have it, and the flag test through GetReloadAnim()
    // where Android reads `m_nFlags & WEAPONINFO_RELOAD`: the original has CWeaponInfo::GetReloadAnim's copy (61c180)
    // among this file's, so this file used it, and this is the one test of that flag here (#3751). With the flag read
    // as IsWeaponFlagSet, the getter was 6 bytes off (was FAKEMATCH #2814)
    if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && pWeaponInfo->GetReloadAnim())
        nCommand = GCOMMAND_RELOAD;
    else
    {
        switch (m_nFiringTask)
        {
        case FTASK_AIM:
            nCommand = GCOMMAND_AIM;
            break;
        case FTASK_FIRE_1_BURST:
        case FTASK_FIRE_1_THEN_AIM:
            if (m_nNextAttackTime == 0)
                nCommand = GCOMMAND_FIREBURST;
            else
            {
                nCommand = GCOMMAND_AIM;
                if (m_nFiringTask == FTASK_FIRE_1_BURST)
                    bMonitorFiring = true;
            }
            break;
        case FTASK_FIRE_RANDOM_BURSTS:
            // PC: now >= m_nNextAttackTime (#4427, wrapA; the fight's note above). GUN_CONTROL_NO_ATTACK_TIME is
            // never reached, as in PC's test
            if (m_nNextAttackTime != GUN_CONTROL_NO_ATTACK_TIME && CTimer::HasReachedOrUnset(m_nNextAttackTime))
            {
                nCommand = GCOMMAND_FIREBURST;
                m_nNextAttackTime = GUN_CONTROL_NO_ATTACK_TIME;
                m_nBurstLength = pWeaponInfo->GetWeaponAmmo();
                if (m_nBurstLength > 1 && pPed->m_nShootRate < GUN_CONTROL_MAX_SHOOT_RATE)
                {
                    m_nBurstLength = MIN(m_nBurstLength,
                                         pPed->m_nShootRate * GUN_CONTROL_BURST_SHOOT_RATE_MULT /
                                             GUN_CONTROL_BURST_SHOOT_RATE_DIV);
                    m_nBurstLength = MAX(1, m_nBurstLength - CGeneral::GetRandomNumberInRange(0, 2));
                }
                if (pTaskUseGun)
                    pTaskUseGun->SetBurstLength(m_nBurstLength);
            }
            else
            {
                if (m_nNextAttackTime == GUN_CONTROL_NO_ATTACK_TIME && pTaskUseGun &&
                    pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST)
                    m_nNextAttackTime = 0;
                nCommand = GCOMMAND_AIM;
            }
            break;
        case FTASK_FIRE_CLIP:
            if (pTaskUseGun && pTaskUseGun->GetCurrentCommand() == GCOMMAND_RELOAD)
            {
                nCommand = GCOMMAND_END_LEISURE;
                m_nFiringTask = FTASK_END;
            }
            else
                nCommand = GCOMMAND_FIREBURST;
            break;
        case FTASK_FIRE_CONTINUOUS:
            nCommand = GCOMMAND_FIREBURST;
            break;
        case FTASK_END:
            nCommand = GCOMMAND_END_LEISURE;
            bMonitorFiring = true;
            break;
        }
    }
    if (m_nDuration > -1)
        m_nDuration = MAX(0, m_nDuration - (int32)CTimer::GetTimeElapsedInMilliseconds());
    if (bMonitorFiring || m_nDuration == 0)
    {
        if (pTaskUseGun == NULL)
            m_bIsFinished = true;
        else if (m_nFiringTask == FTASK_END && pTaskUseGun->GetIsFinished())
            m_bIsFinished = true;
        else if (pTaskUseGun->GetDoneFiring())
        {
            pTaskUseGun->StartCountDown(2, false);
            m_bIsFinished = true;
        }
        if (m_bIsFinished)
        {
            if (pPed->m_nPedFlags.bIsDucking && pPed->GetPedIntelligence()->GetTaskDuck(true))
                pPed->GetPedIntelligence()->GetTaskDuck(true)->ForceStopMove();
            return true;
        }
        if (m_nDuration == 0 && pTaskUseGun)
        {
            m_nFiringTask = FTASK_END;
            pTaskUseGun->ControlGun(pPed, m_pTargetEntity, GCOMMAND_END_LEISURE);
        }
    }
    if (m_nNextAttackTime == 0)
    {
        m_nNextAttackTime = DEFAULT_GUN_ATTACK_PERIOD;
        if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE)
            m_nNextAttackTime *= 2;
        m_nNextAttackTime = m_nNextAttackTime * CGeneral::GetRandomNumberInRange(GUN_CONTROL_ATTACK_TIME_RAND_MIN,
                                                                                 GUN_CONTROL_ATTACK_TIME_RAND_MAX) /
                            (m_fAttackFreq * pPed->m_nShootRate / GUN_CONTROL_SHOOT_RATE_SCALE);
        m_nNextAttackTime += CTimer::GetTimeInMilliseconds();
    }
    bool bMoveBackBecauseOfBlockedPoint = false;
    if (nCommand == GCOMMAND_FIREBURST && CTaskSimpleUseGun::RequirePistolWhip(pPed, m_pTargetEntity))
        nCommand = GCOMMAND_PISTOLWHIP;
    else if ((pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bDuckRightArmBlocked) ||
             (!pPed->m_nPedFlags.bIsDucking && pPed->m_nPedFlags.bRightArmBlocked))
    {
        nCommand = GCOMMAND_AIM;
        bMoveBackBecauseOfBlockedPoint = true;
    }
    if (pTaskUseGun)
        pTaskUseGun->ControlGun(pPed, m_pTargetEntity, nCommand);
    if (m_pTargetEntity || m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f)
    {
        CVector vecDir;
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
        float fDistSqr = vecDir.MagnitudeSqr();
        if (pTaskUseGun &&
            ((fDistSqr < GUN_CONTROL_MOVE_BACK_RANGE_SQR && (pTaskUseGun->GetCurrentCommand() != GCOMMAND_FIREBURST ||
                                  pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_MOVEFIRE))) ||
             bMoveBackBecauseOfBlockedPoint) &&
            !pPed->m_nPedFlags.bStayInSamePlace)
        {
            CVector2D vecMove(0.0f, 1.0f);
            pTaskUseGun->ControlGunMove(&vecMove);
        }
        else if (m_pTargetEntity && !pPed->m_nPedFlags.bIgnoreWeaponRange &&
                 fDistSqr > pWeaponInfo->GetWeaponRange() * pWeaponInfo->GetWeaponRange())
            m_nDuration = 0;
    }
    return false;
}

void CTaskSimpleGunControl::ChangeFiringTask(int8 nFiringTask, CEntity *pTargetEntity, CVector *pTargetPos,
                                             CVector *pMoveTarget)
{
    if (nFiringTask != m_nFiringTask)
    {
        m_nFiringTask = nFiringTask;
        m_nNextAttackTime = 0;
    }
    if (pTargetEntity)
    {
        if (m_pTargetEntity && m_pTargetEntity != pTargetEntity)
            m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
        m_pTargetEntity = pTargetEntity;
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (pMoveTarget)
        m_vecMoveTarget = *pMoveTarget;
}

CTaskSimpleThrowProjectile::CTaskSimpleThrowProjectile(CEntity *pTargetEntity, CVector vecTargetPos)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bStartThrowFinished(false),
      m_bButtonReleased(false),
      m_pTargetEntity(pTargetEntity),
      m_vecTargetPos(vecTargetPos),
      m_pAnim(NULL)
{
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    m_nButtonCounter = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleThrowProjectile::~CTaskSimpleThrowProjectile()
{
    if (m_pAnim)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowProjectile::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim = NULL;
        }
        return true;
    }
    if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
    {
        if (((CEventDamage *)pEvent)->HasKilledPed() || ((CEventDamage *)pEvent)->GetFallDown())
        {
            if (m_pAnim)
            {
                m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim->SetBlendDelta(-4.0f);
                m_pAnim = NULL;
            }
            m_bIsFinished = true;
        }
    }
    return true;
}

bool CTaskSimpleThrowProjectile::ProcessPed(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    if (m_bIsFinished)
        return true;

    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
        return true;

    if (m_pAnim == NULL)
        StartAnim(pPed);
    else if (m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_LO || m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI)
    {
        {
            // the original loads the first set's time and then replaces it (fld, then fstp st(0) and fld), where Android
            // passes the test to GetAnimFireTime; the second set's time is read through GetAnim2FireTime, whose copy
            // this file emits (61c170)
            float fFireTime = pWeaponInfo->GetAnimFireTime(false);
            if (m_pAnim->GetAnimId() == ANIM_WEAPON_THROW_HI)
                fFireTime = pWeaponInfo->GetAnim2FireTime();
            if (m_pAnim->GetCurrentTime() > fFireTime &&
                m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= fFireTime &&
                m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
            {
                if (pPed->IsPlayer())
                {
                    if (!m_bButtonReleased)
                        m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
                    if (m_nButtonCounter > THROW_MAX_BUTTON_TIME)
                        m_nButtonCounter = THROW_MAX_BUTTON_TIME;
                    pPed->GetPlayerData()->m_fAttackButtonCounter = m_nButtonCounter * TIMER_STEPS_PER_SECOND / 1000.0f;
                }

                if (m_pTargetEntity)
                    m_vecTargetPos = m_pTargetEntity->GetPosition();

                CVector vec = pWeaponInfo->GetWeaponFireOffset();
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
                int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HANDR]->boneTag);
                RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;
                RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

                if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, &m_vecTargetPos, NULL);
                else
                    pPed->GetWeapon()->Fire(pPed, &vec, &vec, NULL, NULL, NULL);
            }
        }
    }
    return false;
}

bool CTaskSimpleThrowProjectile::ControlThrow(bool bButtonReleased, CEntity *pEntity, CVector *pVecCoords)
{
    if (m_bIsFinished)
        return true;
    if (bButtonReleased && !m_bButtonReleased)
    {
        m_nButtonCounter = CTimer::GetTimeInMilliseconds() - m_nButtonCounter;
        m_bButtonReleased = true;
    }
    if (pEntity && pEntity != m_pTargetEntity)
    {
        TIDYREF(m_pTargetEntity, &m_pTargetEntity);
        m_pTargetEntity = pEntity;
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    }
    if (pVecCoords)
        m_vecTargetPos = *pVecCoords;
    return false;
}

void CTaskSimpleThrowProjectile::StartAnim(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);

    if (!m_bStartThrowFinished)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_START, 16.0f);
    else if ((m_pTargetEntity &&
              (m_pTargetEntity->GetPosition() - pPed->GetPosition()).MagnitudeSqr() > THROW_HIGH_RANGE_SQR) ||
             (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f) &&
              (m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > THROW_HIGH_RANGE_SQR) ||
             (!m_bButtonReleased && pPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_REMOTE_SATCHEL_CHARGE))
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_HI, ANIM_INSTANT_BLEND_DELTA);
    else
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                               ANIM_WEAPON_THROW_LO, ANIM_INSTANT_BLEND_DELTA);

    m_pAnim->SetFinishCallback(FinishAnimThrowProjectileCB, this);
}

void CTaskSimpleThrowProjectile::FinishAnimThrowProjectileCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleThrowProjectile *pTask = (CTaskSimpleThrowProjectile *)pData;
    if (!pTask->m_bStartThrowFinished)
        pTask->m_bStartThrowFinished = true;
    else
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskSimpleThrowControl::CTaskSimpleThrowControl(CEntity *pTargetEntity, const CVector *pTargetPos)
    : CTaskSimple(),
      m_pTargetEntity(pTargetEntity),
      m_vecTargetPos(0.0f, 0.0f, 0.0f)
{
    m_bIsFinished = false;
    m_bStartedThrowTask = false;

    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
}

CTaskSimpleThrowControl::~CTaskSimpleThrowControl()
{
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleThrowControl::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (pPed->GetPedIntelligence()->GetTaskThrow())
        return pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, iPriority, pEvent);
    return true;
}

bool CTaskSimpleThrowControl::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    pPed->SetMoveState(PEDMOVE_STILL);

    if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack() == NULL)
    {
        if (m_bStartedThrowTask)
            return true;

        pPed->GetPedIntelligence()->AddTaskSecondaryAttack(
            new CTaskSimpleThrowProjectile(m_pTargetEntity, m_vecTargetPos));
        m_bStartedThrowTask = true;
    }
    else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() != CTaskTypes::TASK_SIMPLE_THROW)
    {
        pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return false;
    }

    CTaskSimpleThrowProjectile *pTaskThrow = pPed->GetPedIntelligence()->GetTaskThrow();
    CVector *pVecTarget = NULL;
    if (m_vecTargetPos != CVector(0.0f, 0.0f, 0.0f))
        pVecTarget = &m_vecTargetPos;

    CVector vecDir;
    if (m_pTargetEntity || pVecTarget)
    {
        if (m_pTargetEntity)
            vecDir = m_pTargetEntity->GetPosition() - pPed->GetPosition();
        else
            vecDir = m_vecTargetPos - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }

    // Android returns ControlThrow's result; the original's shared return true comes after its epilogue
    if (m_bStartedThrowTask && pTaskThrow->ControlThrow(false, NULL, pVecTarget))
        return true;
    return false;
}

CTaskSimpleBeKickedOnGround::CTaskSimpleBeKickedOnGround()
    : CTaskSimple(),
      m_pAnim(NULL),
      m_bIsFinished(false)
{
}

CTaskSimpleBeKickedOnGround::~CTaskSimpleBeKickedOnGround()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleBeKickedOnGround::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeKickedOnGround::FinishAnimBeKickedOnGroundCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeKickedOnGround *pTask = (CTaskSimpleBeKickedOnGround *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeKickedOnGround::StartAnim(CPed *pPed)
{
    int iCurrentAnimId;
    if (!CLocalisation::KickingWhenDown())
    {
        m_bIsFinished = true;
        return;
    }
    iCurrentAnimId = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPed->m_pRwObject, ABA_FLAG_USER4) == NULL
                         ? ANIM_STD_HIT_FLOOR
                         : ANIM_STD_HIT_FLOOR_FRONT;
    m_pAnim =
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, (AnimationId)iCurrentAnimId, 8.0f);
    m_pAnim->SetCurrentTime(0.0f);
    m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
    m_pAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    // the head's position is computed and not used
    if (CLocalisation::KickingWhenDown())
    {
        CVector vec(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HEAD]->boneTag);
        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];
        RwV3dTransformPoints(&vec, &vec, 1, pMatrix);
    }
    m_pAnim->SetFinishCallback(FinishAnimBeKickedOnGroundCB, this);
}

bool CTaskSimpleBeKickedOnGround::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

CTaskSimpleBeHitWhileMoving::CTaskSimpleBeHitWhileMoving(int nHitLevel, int nDir)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_nHitLevel(nHitLevel),
      m_nDirn(nDir),
      m_pAnim(NULL)
{
}

CTaskSimpleBeHitWhileMoving::~CTaskSimpleBeHitWhileMoving()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
}

bool CTaskSimpleBeHitWhileMoving::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeHitWhileMoving::FinishAnimBeHitWhileMovingCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeHitWhileMoving *pTask = (CTaskSimpleBeHitWhileMoving *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeHitWhileMoving::StartAnim(CPed *pPed)
{
    AnimationId nAnim;
    int iCurrentAnimId;
    if ((m_nHitLevel == MHIT_LEVEL_HIGH_LONG || m_nHitLevel == MHIT_LEVEL_GROUND) &&
        ((!pPed->IsPlayer() && (CGeneral::GetRandomNumber() & 1)) ||
         (CGeneral::GetRandomNumber() & BE_HIT_WHILE_MOVING_PLAYER_FALL_ROLL_MASK) == 0))
    {
        bool bFall = true;
        switch (m_nDirn)
        {
        case 1:
            nAnim = ANIM_STD_HIGHIMPACT_LEFT;
            break;
        case 2:
            if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_BACK;
                bFall = false;
            }
            else
                nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 3:
            nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
            break;
        default:
            if (m_nHitLevel == MHIT_LEVEL_GROUND)
                nAnim = ANIM_STD_KO_SHOT_STOMACH;
            else if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_WALK;
                bFall = false;
            }
            else if (CGeneral::GetRandomNumber() & 1)
            {
                nAnim = ANIM_STD_HIT_FRONT;
                bFall = false;
            }
            else
                nAnim = ANIM_STD_KO_SHOT_FACE;
            break;
        }
        if (bFall)
        {
            CAnimBlendAssociation *pAnim = NULL;
            if (!pPed->m_pAttachToEntity)
            {
                pPed->ClearLookFlag();
                pPed->ClearAimFlag();
                if (nAnim != ANIM_STD_NUM)
                {
                    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, nAnim);
                    if (pAnim)
                    {
                        pAnim->SetCurrentTime(0.0f);
                        pAnim->SetBlendAmount(0.0f);
                        pAnim->SetBlendDelta(8.0f);
                        pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                    }
                    else
                        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
                }
                else if (pPed->IsPlayer())
                {
                    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_ROLLOUT_LHS);
                    if (pAnim == NULL)
                        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_ROLLOUT_RHS);
                }
                if (pPed->IsPlayer() && pAnim)
                {
                    if (pAnim->GetAnimId() == ANIM_STD_ROLLOUT_LHS || pAnim->GetAnimId() == ANIM_STD_ROLLOUT_RHS)
                        pPed->m_nUnconsciousTimer = CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f -
                                                    pAnim->GetCurrentTime() * 1000.0f +
                                                        BE_HIT_WHILE_MOVING_ROLLOUT_EXTRA_TIME;
                    else
                        pPed->m_nUnconsciousTimer =
                            CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f +
                                BE_HIT_WHILE_MOVING_FALL_EXTRA_TIME;
                }
                else if (pAnim)
                    pPed->m_nUnconsciousTimer = CTimer::GetTimeInMilliseconds() + pAnim->GetTotalTime() * 1000.0f +
                                                BE_HIT_WHILE_MOVING_FALL_EXTRA_TIME +
                                                (pPed->RandomSeed + CTimer::m_FrameCounter) %
                                                    BE_HIT_WHILE_MOVING_FALL_RAND_TIME;
                else
                    pPed->m_nUnconsciousTimer =
                        CTimer::GetTimeInMilliseconds() +
                        (pPed->RandomSeed + CTimer::m_FrameCounter) % BE_HIT_WHILE_MOVING_FALL_RAND_TIME +
                        BE_HIT_WHILE_MOVING_NO_ANIM_FALL_TIME;
            }
        }
        else
        {
            m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, nAnim);
            if (!m_pAnim || m_pAnim->GetBlendDelta() < 0.0f)
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
            m_pAnim->SetCurrentTime(0.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
    }
    else if (!pPed->IsPlayer() && (CGeneral::GetRandomNumber() & 1) == 0)
    {
        // nTime is never used, so only the rand() call is left
        uint32 nTime = CGeneral::GetRandomNumberInRange(1000, 3000);
    }
    else
    {
        switch (m_nDirn)
        {
        case 1:
            iCurrentAnimId = ANIM_STD_HITBYGUN_LEFT;
            break;
        case 2:
            iCurrentAnimId = ANIM_STD_HITBYGUN_BACK;
            break;
        case 3:
            iCurrentAnimId = ANIM_STD_HITBYGUN_RIGHT;
            break;
        default:
            iCurrentAnimId = ANIM_STD_HITBYGUN_FRONT;
            break;
        }
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, iCurrentAnimId);
        if (!m_pAnim || m_pAnim->GetBlendDelta() < 0.0f)
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED,
                                                   (AnimationId)iCurrentAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        m_pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
    }
    m_pAnim->SetFinishCallback(FinishAnimBeHitWhileMovingCB, this);
}

bool CTaskSimpleBeHitWhileMoving::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAnim)
        return false;
    StartAnim(pPed);
    return false;
}

CTaskSimpleChoking::CTaskSimpleChoking(CPed *pAttacker, bool8 isTeargas)
    : CTaskSimple(),
      m_pAttacker(pAttacker),
      m_pAnim(NULL),
      m_bIsFinished(false),
      m_bIsTeargas(isTeargas)
{
    if (m_pAttacker)
        REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
    m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
    m_nTimeStarted = CTimer::GetTimeInMilliseconds();
}

CTaskSimpleChoking::~CTaskSimpleChoking()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity **)&m_pAttacker);
}

bool CTaskSimpleChoking::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_BUILDING_COLLISION)
            return false;
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim)
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
    }
    return true;
}

void CTaskSimpleChoking::DeleteAnimChokeCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleChoking *pTask = (CTaskSimpleChoking *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

bool CTaskSimpleChoking::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_pAttacker && !pPed->IsPlayer() && !m_bIsTeargas)
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        if (DotProduct(vecDir, pPed->m_pMat->GetForward()) > 0.0f)
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    if (m_nTimeRemaining > CTimer::GetTimeElapsedInMilliseconds())
        m_nTimeRemaining -= CTimer::GetTimeElapsedInMilliseconds();
    else
        m_nTimeRemaining = 0;
    if (m_pAnim == NULL)
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(CHOKING_ANIM_MIN_SPEED, 1.0f));
    }
    else if (m_nTimeRemaining == 0)
    {
        if (m_pAnim->GetAnimId() == ANIM_STD_CHOKING_GAS)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim =
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_TIRED, 4.0f);
            m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
            m_nTimeRemaining = CTimer::GetTimeInMilliseconds() - m_nTimeStarted;
            m_nTimeRemaining = m_nTimeRemaining < CGeneral::GetRandomNumberInRange(CHOKING_TIRED_MIN_TIME,
                                                                                   CHOKING_TIRED_MAX_TIME)
                                   ? m_nTimeRemaining
                                   : CGeneral::GetRandomNumberInRange(CHOKING_TIRED_MIN_TIME, CHOKING_TIRED_MAX_TIME);
        }
        else
        {
            m_pAnim->SetBlendDelta(-4.0f);
            m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        }
    }
    pPed->Say(CONTEXT_GLOBAL_PAIN_COUGH, 0, 1.0f, false, false, false);
    return false;
}

void CTaskSimpleChoking::UpdateChoke(CPed *pPed, CPed *pAttacker, bool8 isTeargas)
{
    m_bIsTeargas = isTeargas;
    if (pAttacker != m_pAttacker)
    {
        TIDYREF(m_pAttacker, (CEntity **)&m_pAttacker);
        m_pAttacker = pAttacker;
        if (m_pAttacker)
            REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
    }
    if (m_bIsFinished)
        m_bIsFinished = false;
    if (m_pAnim && m_pAnim->GetAnimId() != ANIM_STD_CHOKING_GAS)
    {
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CHOKING_GAS, 4.0f);
        m_pAnim->SetFinishCallback(DeleteAnimChokeCB, this);
        m_pAnim->SetSpeed(CGeneral::GetRandomNumberInRange(CHOKING_RESTART_ANIM_MIN_SPEED,
                                                           CHOKING_RESTART_ANIM_MAX_SPEED));
        m_nTimeStarted = CTimer::GetTimeInMilliseconds() - m_nTimeRemaining;
        m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
    }
    else
        m_nTimeRemaining = CGeneral::GetRandomNumberInRange(CHOKING_MIN_TIME, CHOKING_MAX_TIME);
}

CTaskSimpleBeHit::CTaskSimpleBeHit(CPed *pAttacker, const ePedPieceTypes eHitZone, const int nDir, const int nHitPower)
    : CTaskSimple(),
      m_pAttacker(pAttacker),
      m_bIsFinished(false),
      m_bAnimAdded(false),
      m_nAnimId(ANIM_STD_NUM),
      m_nAnimGroup(ANIM_STD_PED),
      m_eHitZone(eHitZone),
      m_nHitPower(nHitPower),
      m_nDirn(nDir),
      m_pAnim(NULL)
{
    if (m_pAttacker)
        REGREF(m_pAttacker, (CEntity **)&m_pAttacker);
}

CTaskSimpleBeHit::~CTaskSimpleBeHit()
{
    if (m_pAnim)
    {
        m_pAnim->SetBlendDelta(-4.0f);
        m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    }
    if (m_pAttacker)
        m_pAttacker->CleanUpOldReference((CEntity **)&m_pAttacker);
}

bool CTaskSimpleBeHit::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_WATER)
            return false;
        if (m_pAnim)
        {
            m_pAnim->SetFinishCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    if (m_pAnim && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
        m_pAnim->SetBlendDelta(-4.0f);
    }
    return false;
}

void CTaskSimpleBeHit::FinishAnimBeHitCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleBeHit *pTask = (CTaskSimpleBeHit *)pData;
    pTask->m_pAnim = NULL;
    pTask->m_bIsFinished = true;
}

void CTaskSimpleBeHit::StartAnim(CPed *pPed)
{
    CTaskSimpleFight *pTaskFight;
    if (m_nAnimId == ANIM_STD_NUM)
    {
        if (m_nDirn == 0 && m_pAttacker &&
            (pTaskFight = m_pAttacker->GetPedIntelligence()->GetTaskFighting()) != NULL &&
            pTaskFight->GetCurrentCombo() >= MCOMBO_UNARMED_1 && pTaskFight->GetCurrentMove() <= MATTACK_3)
        {
            tMeleeComboSet &MeleeData =
                CTaskSimpleFight::m_aComboData[pTaskFight->GetCurrentCombo() - MCOMBO_UNARMED_1];
            m_nAnimId = (AnimationId)(ANIM_MELEE_HIT_1 + pTaskFight->GetCurrentMove());
            m_nAnimGroup = MeleeData.nAnimGroup;
        }
        else
        {
            switch (m_eHitZone)
            {
            case PED_SPHERE_CHEST:
                m_nAnimId = ANIM_STD_HIT_FRONT;
                break;
            default:
                switch (m_nDirn)
                {
                case 1:
                    m_nAnimId = ANIM_STD_HIT_LEFT;
                    break;
                case 2:
                    m_nAnimId = ANIM_STD_HIT_BACK;
                    break;
                case 3:
                    m_nAnimId = ANIM_STD_HIT_RIGHT;
                    break;
                default:
                    if (m_nHitPower > BE_HIT_HARD_HIT_POWER)
                        m_nAnimId = ANIM_STD_HIT_WALK;
                    else
                        m_nAnimId = ANIM_STD_HIT_FRONT;
                    break;
                }
                break;
            }
        }
    }
    if (!m_bAnimAdded)
    {
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, m_nAnimId, 8.0f);
        m_pAnim->SetCurrentTime(0.0f);
        m_bAnimAdded = true;
    }
    else
    {
        m_pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nAnimId);
        if (m_pAnim == NULL)
        {
            m_bIsFinished = true;
            return;
        }
    }
    m_pAnim->SetFinishCallback(FinishAnimBeHitCB, this);
}

bool CTaskSimpleBeHit::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished)
        return true;
    if (m_nDirn == 0 && m_pAttacker && !pPed->IsPlayer())
    {
        CVector vecDir = m_pAttacker->GetPosition() - pPed->GetPosition();
        pPed->m_fDesiredHeading = CMaths::ATan2(-vecDir.x, vecDir.y);
    }
    if (m_pAnim == NULL)
    {
        if (m_pAttacker && m_pAttacker->IsPlayer() && pPed->GetPedType() == PEDTYPE_GANG2)
        {
            pPed->DisablePedSpeech(1);
            pPed->EnablePedSpeech();
            if (pPed->Say(CONTEXT_GLOBAL_ATTACK_BY_PLAYER_LIKE, BE_HIT_ATTACKED_SAY_DELAY, 1.0f, false, false,
                          false) < 0)
                pPed->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        }
        else
            pPed->Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        StartAnim(pPed);
    }
    return false;
}

CTaskComplexReactToAttack::CTaskComplexReactToAttack(const eWeaponType eWeaponUsed, CEntity *pInflictor, float fDamage,
                                                     const int iPedHitDir, const ePedPieceTypes eHitZone)
    : CTaskComplex(),
      m_eWeaponUsed(eWeaponUsed),
      m_pInflictor(pInflictor),
      m_fDamage(fDamage),
      m_iPedHitDir(iPedHitDir),
      m_eHitZone(eHitZone),
      m_bNewTarget(false),
      m_bHasAborted(false)
{
    if (m_pInflictor)
        REGREF(m_pInflictor, &m_pInflictor);
}

CTaskComplexReactToAttack::~CTaskComplexReactToAttack()
{
    if (m_pInflictor)
        m_pInflictor->CleanUpOldReference(&m_pInflictor);
}

bool CTaskComplexReactToAttack::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_bHasAborted)
        return true;
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        m_bHasAborted = m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
        return m_bHasAborted;
    }
    return false;
}

CTask *CTaskComplexReactToAttack::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_bHasAborted)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
    case CTaskTypes::TASK_NONE:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED);
        break;
    default:
        break;
    }
    return p;
}

CTask *CTaskComplexReactToAttack::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    CTask *pFirstSubTask = NULL;

    if (pPed->IsPlayer() && m_eWeaponUsed > WEAPONTYPE_CHAINSAW)
    {
        CPad *pPad = CPad::GetPad(0);
        if (!pPad->DisablePlayerControls &&
            (pPad->GetTarget() || pPad->GetLeftStickX() || pPad->GetLeftStickY() || pPad->GetDPadUp() ||
             pPad->GetDPadDown() || pPad->GetDPadLeft() || pPad->GetDPadRight()))
            return CreateSubTask(CTaskTypes::TASK_NONE);
    }

    if (m_eHitZone == PED_SPHERE_CHEST)
    {
        if (pPed->m_nPedFlags.bCanBeShotInVehicle &&
            (m_eWeaponUsed == WEAPONTYPE_SPAS12_SHOTGUN || m_eWeaponUsed == WEAPONTYPE_SHOTGUN ||
             (m_eWeaponUsed == WEAPONTYPE_DESERT_EAGLE && !pPed->IsPlayer())))
        {
            CVector2D vec2DPedDist(m_pInflictor->GetPosition().x - pPed->GetPosition().x,
                                   m_pInflictor->GetPosition().y - pPed->GetPosition().y);
            vec2DPedDist.Normalise();
            pPed->SetIsStanding(false);
            pPed->ApplyMoveForce(CVector(-REACT_TO_ATTACK_KNOCKBACK_FORCE * vec2DPedDist.x,
                                         -REACT_TO_ATTACK_KNOCKBACK_FORCE *
                                             vec2DPedDist.y, REACT_TO_ATTACK_KNOCKBACK_FORCE));
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        }
        else if (m_eWeaponUsed < WEAPONTYPE_CHAINSAW && pPed->m_nHealth < REACT_TO_ATTACK_FALL_HEALTH)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BE_HIT);
    }
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_BE_HIT);

    return pFirstSubTask;
}

CTask *CTaskComplexReactToAttack::CreateSubTask(int iSubTaskType)
{
    CTask *pSubTask;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        if (m_iPedHitDir == 2)
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_HIGHIMPACT_BACK, ANIM_STD_PED,
                                                    REACT_TO_ATTACK_FALL_DOWN_TIME);
        else
            pSubTask = new CTaskComplexFallAndGetUp(ANIM_STD_KO_SHOT_STOMACH, ANIM_STD_PED,
                                                    REACT_TO_ATTACK_FALL_DOWN_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
        if (m_pInflictor && m_pInflictor->GetIsTypePed())
            pSubTask = new CTaskSimpleBeHit((CPed *)m_pInflictor, m_eHitZone, m_iPedHitDir, m_fDamage);
        else
            pSubTask = new CTaskSimpleBeHit(NULL, m_eHitZone, m_iPedHitDir, m_fDamage);
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    // not in Android: the original splits its compare tree at TASK_SIMPLE_BE_HIT (cmp, jg to the default, je), which a
    // fourth case above it with the default's body gives; CreateNextSubTask's TASK_FINISHED is the value it passes
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexReactToAttack::ControlSubTask(CPed *pPed)
{
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    m_pSubTask->GetTaskType();
    return m_pSubTask;
}

CTaskComplexKillPedOnFoot::CTaskComplexKillPedOnFoot(CPed *pTargetPed, int32 nDuration, uint32 nDuckingConditions,
                                                     uint32 nTimeToDuck, uint32 nPercentageDuckChance,
                                                     Int32 nCompetence)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_nDuration(nDuration),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance),
      m_nCompetence(nCompetence),
      m_bRoomToDragPedOutOfCar(true),
      m_bAimImmediate(false),
      m_bWaitForPlayerToBeSafe(false),
      m_bWaitingForPlayerToBeSafe(false)
{
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_bShotFiredByPlayerFlag as the task
    // pool's slot held it (Android's constructor too), and nothing ever sets it: ControlSubTask hands it to the armed
    // or melee subtask, then clears it. With the bit left set, a ped told to duck when the player shoots
    // (DUCK_WHEN_PLAYER_SHOOTING) ducked at once on the attack's first frame, by its duck chance, as if the player had
    // fired. It starts unset
    m_bShotFiredByPlayerFlag = false;
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    m_nStartTime = CTimer::GetTimeInMilliseconds();
    m_bTargetKilled = false;
}

CTaskComplexKillPedOnFoot::~CTaskComplexKillPedOnFoot()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFoot::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    AbortIK(pPed);
    if (!m_pSubTask)
        return true;
    else
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

void CTaskComplexKillPedOnFoot::AbortIK(CPed *pPed)
{
    pPed->m_nPedFlags.bDontAcceptIKLookAts = false;
}

// TASK_COMPLEX_DESTROY_CAR is its own case after TASK_NONE/TASK_SIMPLE_STAND_STILL: sharing their body lets cl merge
// the target-less TASK_FINISHED call with it and rotates the temporaries through the whole function.
CTask *CTaskComplexKillPedOnFoot::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_pTargetPed == NULL)
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        {
            CPlayerPed *pPlayerPed = NULL;
            float fDistanceToTarget;
            if (m_pTargetPed->IsPlayer())
                pPlayerPed = (CPlayerPed *)m_pTargetPed;
            if (pPed->m_nPedFlags.bInVehicle)
            {
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED, pPed);
                break;
            }
            fDistanceToTarget = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
            if (m_pTargetPed &&
                (CCullZones::NoPolice() || (m_pTargetPed->m_pGroundPhysical != NULL) &&
                                               m_pTargetPed->m_pGroundPhysical != pPed->m_pGroundPhysical &&
                                               fDistanceToTarget < KILL_PED_GIVE_PISTOL_RANGE) &&
                pPlayerPed && pPlayerPed->GetPlayerData()->m_bStoppedMoving &&
                (CPedType::IsGangType(pPed->GetPedType()) || pPed->GetPedType() == PEDTYPE_COP) &&
                pPed->GetCharCreatedBy() != MISSION_CHAR)
            {
                pPed->GiveWeapon(WEAPONTYPE_PISTOL, KILL_PED_PISTOL_AMMO, true);
                pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                pPed->SetMoveState(PEDMOVE_STILL);
            }
            if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee())
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
            break;
        }
        case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        {
            if (((CTaskComplexDragPedFromCar *)m_pSubTask)->AchievedDragPedFromCar())
            {
                if (pPed->GetWeapon()->IsTypeMelee())
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE, pPed);
                else
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
            break;
        }
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            if (pPed->GetPedType() == PEDTYPE_COP && ((CCopPed *)pPed)->m_bRoadBlockCop)
            {
                if (FindPlayerWanted()->m_nChanceOnRoadBlock <= 0)
                    p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
                else
                    p = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
            }
            else if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe &&
                     !FindPlayerWanted()->m_EverybodyBackOff)
            {
                m_bWaitingForPlayerToBeSafe = false;
                p = CreateFirstSubTask(pPed);
            }
            else
                p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_NONE:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
            break;
        case CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED:
            p = NULL;
            break;
        }
    }
    return p;
}

CTask *CTaskComplexKillPedOnFoot::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    CPlayerPed *pPlayerPed = NULL;
    m_bNewTarget = false;
    m_bRoomToDragPedOutOfCar = true;
    if (m_pTargetPed == NULL)
    {
        AbortIK(pPed);
        return NULL;
    }
    if (m_pTargetPed->m_nHealth <= 0.0f)
        m_bTargetKilled = true;
    float fDistanceToTarget = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
    if (m_pTargetPed->IsPlayer())
        pPlayerPed = (CPlayerPed *)m_pTargetPed;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else
    {
        if (pPlayerPed &&
            (CCullZones::NoPolice() || (m_pTargetPed->m_pGroundPhysical != NULL) &&
                                           m_pTargetPed->m_pGroundPhysical != pPed->m_pGroundPhysical &&
                                           fDistanceToTarget < KILL_PED_GIVE_PISTOL_RANGE))
        {
            // an inner if: libGTASA.so's line table puts this condition's last branch at TaskAttack.cpp:5354:7 (an
            // if one level in, testing pPlayerPed again: the m_bStoppedMoving read spans 21-65, the `&&` after it is
            // at 67) and GiveWeapon one level deeper (5358:11)
            if (pPlayerPed && pPlayerPed->GetPlayerData()->m_bStoppedMoving &&
                (CPedType::IsGangType(pPed->GetPedType()) || pPed->GetPedType() == PEDTYPE_COP) &&
                pPed->GetCharCreatedBy() != MISSION_CHAR)
            {
                pPed->GiveWeapon(WEAPONTYPE_PISTOL, KILL_PED_PISTOL_AMMO, true);
                pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                pPed->SetMoveState(PEDMOVE_STILL);
            }
        }
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
             m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed)))
        {
            CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
            m_bRoomToDragPedOutOfCar = true;
            // shoot the vehicle unless the ped can be dragged out (the room check is stored as it's made)
            if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI ||
                m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                pPed->m_nPedFlags.bStayInSamePlace || vec2DCarSpeed.Magnitude() > KILL_PED_CAR_MOVING_SPEED ||
                !m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed) ||
                (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE &&
                 !pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee()) ||
                m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT ||
                (m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                     *m_pTargetPed->m_pMyVehicle,
                     CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed), NULL)) != true)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
            else if (!m_pTargetPed->m_nPedFlags.bDontDragMeOutCar)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        }
        else if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee())
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED, pPed);
    }
    pPed->DropEntityThatThisPedIsHolding(true);
    return pFirstSubTask;
}

CTask *CTaskComplexKillPedOnFoot::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, true);
        break;
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        pSubTask = new CTaskComplexDragPedFromCar(m_pTargetPed, 0);
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
        pSubTask = new CTaskComplexKillPedOnFootMelee(m_pTargetPed);
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
        pSubTask = new CTaskComplexKillPedOnFootArmed(m_pTargetPed, m_nDuckingConditions, m_nTimeToDuck,
                                                      m_nPercentageDuckChance, m_nCompetence);
        // the aim-immediately request is passed on once
        ((CTaskComplexKillPedOnFootArmed *)pSubTask)->SetAimImmediate(m_bAimImmediate);
        m_bAimImmediate = false;
        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
        break;
    case CTaskTypes::TASK_FINISHED:
        AbortIK(pPed);
        pSubTask = NULL;
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(0, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        pSubTask = new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        break;
    case CTaskTypes::TASK_SIMPLE_CAR_DRIVE_TIMED:
        pSubTask = new CTaskSimpleCarDriveTimed(pPed->m_pMyVehicle, KILL_PED_DRIVE_TIME);
        break;
    case CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED:
    {
        if (m_pTargetPed == FindPlayerPed(0))
            pPed->Say(CONTEXT_GLOBAL_PLAYER_WASTED, 0, 1.0f, false, false, false);
        else if (CPedGroups::GetPedsGroup(m_pTargetPed) == NULL ||
                 CPedGroups::GetPedsGroup(m_pTargetPed)->GetGroupMembership()->GetLeader() != FindPlayerPed(0))
            pPed->Say(CONTEXT_GLOBAL_ENEMY_GANG_WASTED, 0, 1.0f, false, false, false);
        int32 time = CGeneral::GetRandomNumberInRange(0, KILL_PED_SIGNAL_MAX_PAUSE);
        pSubTask = new CTaskComplexSignalAtPed(m_pTargetPed, time, true);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        CTaskSimpleStandStill task(0, false, false, 8.0f);
        task.ProcessPed(pPed);
        if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe)
            pSubTask = new CTaskSimplePause(KILL_PED_WAIT_FOR_SAFE_PAUSE_TIME);
        else
            pSubTask = new CTaskSimplePause(KILL_PED_PAUSE_TIME);
        break;
    }
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexKillPedOnFoot::ControlSubTask(CPed *pPed)
{
    int32 newTaskType = CTaskTypes::TASK_NONE;
    CTask *pNewSubTask;
    pPed->m_nPedFlags.bDontAcceptIKLookAts = true;
    if (m_pTargetPed == NULL)
        newTaskType = CTaskTypes::TASK_FINISHED;
    else if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_PAUSE)
    {
        if (m_bWaitForPlayerToBeSafe && m_bWaitingForPlayerToBeSafe && !FindPlayerWanted()->m_EverybodyBackOff)
        {
            CTaskSimplePause *pTaskPause = (CTaskSimplePause *)m_pSubTask;
            pTaskPause->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        }
        return m_pSubTask;
    }
    else
    {
        // PC: now > start + duration (#4427, wrapA; the fight's note above)
        if (m_nDuration > 0 && CTimer::GetTimeInMilliseconds() - m_nStartTime > (uint32)m_nDuration)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        }
        else if (m_bNewTarget)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return CreateFirstSubTask(pPed);
        }
        else
        {
            if (!m_bTargetKilled)
            {
                if (m_pTargetPed->m_nHealth <= 0.0f)
                {
                    if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                    {
                        m_bTargetKilled = true;
                        if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED)
                            return m_pSubTask;
                        if (pPed->GetPedType() == PEDTYPE_COP && !m_pTargetPed->IsPlayer())
                            pPed->Say(CONTEXT_GLOBAL_ARREST_CRIM, 0, 1.0f, false, false, false);
                        if (pPed->m_nPedFlags.bSignalAfterKill)
                            return CreateSubTask(CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED, pPed);
                        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
                    }
                }
                else if (m_pTargetPed->IsPlayer() &&
                         (m_pTargetPed->GetPlayerWanted()->m_EverybodyBackOff ||
                          (pPed->GetPedType() == PEDTYPE_COP && ((CCopPed *)pPed)->m_bRoadBlockCop &&
                           FindPlayerWanted()->m_nChanceOnRoadBlock == 0)) &&
                         m_pSubTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_PAUSE)
                {
                    if (m_bWaitForPlayerToBeSafe)
                    {
                        newTaskType = CTaskTypes::TASK_SIMPLE_PAUSE;
                        if (m_pTargetPed->GetPlayerWanted()->m_EverybodyBackOff)
                            m_bWaitingForPlayerToBeSafe = true;
                    }
                    else
                        newTaskType = CTaskTypes::TASK_SIMPLE_PAUSE;
                }
            }
            // the switch only picks a new subtask when the target isn't making everybody back off (that sets a pause)
            if (newTaskType == CTaskTypes::TASK_NONE)
            {
                switch (m_pSubTask->GetTaskType())
                {
                case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
                    if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                        (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
                         m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed)))
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (vec2DCarSpeed.Magnitude() > KILL_PED_CAR_MOVING_SPEED)
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else if (m_RoomToLeaveCarTimer.IsOutOfTime() && m_pTargetPed->m_pMyVehicle &&
                                 (m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed) ||
                                  m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed)))
                        {
                            m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                *m_pTargetPed->m_pMyVehicle,
                                CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                NULL);
                            if (!m_bRoomToDragPedOutOfCar)
                            {
                                newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                            }
                            m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(), ms_iCheckRoomToLeaveCarFreq);
                        }
                    }
                    break;
                case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE:
                    ((CTaskComplexKillPedOnFootMelee *)m_pSubTask)->SetShotFiredByPlayerFlag(m_bShotFiredByPlayerFlag);
                    if (!pPed->GetWeapon()->IsTypeMelee())
                        newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED;
                    else
                    {
                        if (m_pTargetPed->m_nPedFlags.bInVehicle &&
                            (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                             m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI))
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                                 m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                                 !pPed->m_nPedFlags.bStayInSamePlace &&
                                 m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                        {
                            m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                *m_pTargetPed->m_pMyVehicle,
                                CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                NULL);
                            newTaskType = m_bRoomToDragPedOutOfCar ? CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR
                                                                   : CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        }
                    }
                    break;
                case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED:
                    ((CTaskComplexKillPedOnFootArmed *)m_pSubTask)->SetShotFiredByPlayerFlag(m_bShotFiredByPlayerFlag);
                    if (pPed->GetWeapon()->IsTypeMelee() && !pPed->IsPlayer())
                        newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE;
                    else if (pPed->GetWeapon()->GetWeaponAmmoTotal() == 0 && !pPed->IsPlayer())
                    {
                        int i;
                        for (i = 0; i < NUM_WEAPON_SLOTS; i++)  // every weapon slot (CPed::m_WeaponSlots)
                        {
                            if (pPed->m_WeaponSlots[i].m_nAmmoTotal > 0)
                            {
                                pPed->SetCurrentWeapon(i);
                                break;
                            }
                        }
                        if (i == 13)
                        {
                            pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
                            newTaskType = CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE;
                        }
                    }
                    if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
                        (m_pTargetPed->m_pMyVehicle->IsDriver(m_pTargetPed) ||
                         m_pTargetPed->m_pMyVehicle->IsPassenger(m_pTargetPed)))
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                            m_pTargetPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
                            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                        else
                        {
                            if (m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                                m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT &&
                                !pPed->m_nPedFlags.bStayInSamePlace &&
                                vec2DCarSpeed.Magnitude() <= KILL_PED_CAR_MOVING_SPEED &&
                                m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                            {
                                m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                    *m_pTargetPed->m_pMyVehicle,
                                    CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle, *m_pTargetPed),
                                    NULL);
                                newTaskType = m_bRoomToDragPedOutOfCar ? CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR
                                                                       : CTaskTypes::TASK_COMPLEX_DESTROY_CAR;
                            }
                        }
                    }
                    break;
                case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
                    if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                        newTaskType = pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee()
                                          ? CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_MELEE
                                          : CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT_ARMED;
                    else if (m_pTargetPed->m_pMyVehicle &&
                             !CCarEnterExit::IsVehicleHealthy(*m_pTargetPed->m_pMyVehicle))
                        newTaskType = CTaskTypes::TASK_COMPLEX_SIGNAL_AT_PED;
                    else if (!m_pTargetPed->m_nPedFlags.bDontDragMeOutCar)
                    {
                        CVector2D vec2DCarSpeed = CVector2D::ConvertTo2D(m_pTargetPed->m_pMyVehicle->m_vecMoveSpeed);
                        if (m_pTargetPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_PLANE &&
                            m_pTargetPed->m_pMyVehicle->GetVehicleType() != VEHICLE_TYPE_HELI &&
                            m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE &&
                            m_pTargetPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
                        {
                            if (!pPed->m_nPedFlags.bStayInSamePlace &&
                                vec2DCarSpeed.Magnitude() <= KILL_PED_CAR_MOVING_SPEED &&
                                m_pTargetPed->m_pMyVehicle->CanPedOpenLocks(pPed))
                            {
                                if (!m_bRoomToDragPedOutOfCar)
                                {
                                    if (m_RoomToLeaveCarTimer.IsOutOfTime())
                                    {
                                        m_bRoomToDragPedOutOfCar = CCarEnterExit::IsRoomForPedToLeaveCar(
                                            *m_pTargetPed->m_pMyVehicle,
                                            CCarEnterExit::ComputeTargetDoorToExit(*m_pTargetPed->m_pMyVehicle,
                                                                                   *m_pTargetPed),
                                            NULL);
                                        if (m_bRoomToDragPedOutOfCar)
                                        {
                                            newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                                        }
                                        m_RoomToLeaveCarTimer.Set(CTimer::GetTimeInMilliseconds(),
                                                                  ms_iCheckRoomToLeaveCarFreq);
                                    }
                                }
                                else
                                    newTaskType = CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR;
                            }
                        }
                    }
                    break;
                }
            }
            SetShotFiredByPlayerFlag(false);
        }
    }
    if (m_pTargetPed && m_pTargetPed->m_pEntityStandingOn && pPed->m_pEntityStandingOn &&
        m_pTargetPed->m_pEntityStandingOn->GetAreaCode() != pPed->m_pEntityStandingOn->GetAreaCode())
    {
        CEventAreaCodes event(m_pTargetPed);
        pPed->GetPedIntelligence()->AddEvent(event, false);
    }
    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
    {
        pNewSubTask = CreateSubTask(newTaskType, pPed);
        return pNewSubTask;
    }
    if (m_pTargetPed)
        CTaskComplexGangLeader::DoGangAttackSpeech(pPed, m_pTargetPed);
    return m_pSubTask;
}

CTaskComplexKillPedOnFootStealth::CTaskComplexKillPedOnFootStealth(CPed *pTargetPed)
    : CTaskComplexKillPedOnFoot(pTargetPed, -1, 0, 0, 0, 1),
      m_vecLastPositionSeen(0.0f, 0.0f, -KILL_PED_STEALTH_NOT_SEEN_Z),
      m_iCantSeePedStartTime(-1)
{
    if (pTargetPed)
        m_vecLastPositionSeen = pTargetPed->GetPosition();
}

CTaskComplexKillPedOnFootStealth::~CTaskComplexKillPedOnFootStealth()
{
}

CTask *CTaskComplexKillPedOnFootStealth::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask &&
        (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE ||
         m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE) &&
        m_iCantSeePedStartTime == -1)
        return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth < 1.0f)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
    return CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
}

CTask *CTaskComplexKillPedOnFootStealth::CreateFirstSubTask(CPed *pPed)
{
    pPed->Say(CONTEXT_GLOBAL_STEALTH_DEF_SIGHTING, 0, 1.0f, false, false, false);
    return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
}

CTask *CTaskComplexKillPedOnFootStealth::ControlSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return CTaskComplexKillPedOnFoot::ControlSubTask(pPed);
    const bool bLineOfSight = CPedGeometryAnalyser::CanPedTargetPed(*pPed, *m_pTargetPed, true);
    if (m_iCantSeePedStartTime == -1)
    {
        if (bLineOfSight)
        {
            m_iCantSeePedStartTime = -1;
            m_vecLastPositionSeen = m_pTargetPed->GetPosition();
        }
        else
            m_iCantSeePedStartTime = CTimer::GetTimeInMilliseconds();
    }
    else if (bLineOfSight)
    {
        CVector vDiff;
        vDiff.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
        vDiff.Normalise();
        const CVector &vForward = pPed->GetMatrix().GetForward();
        const float fDot = DotProduct(vForward, vDiff);
        if (pPed->GetPedIntelligence()->CanSeeEntityWithLights(m_pTargetPed, true) > 0.0f &&
            fDot > CPedAcquaintanceScanner::ms_fThresholdDotProduct)
        {
            m_iCantSeePedStartTime = -1;
            m_vecLastPositionSeen = m_pTargetPed->GetPosition();
        }
    }
    if (m_iCantSeePedStartTime != -1 &&
        CTimer::GetTimeSince(m_iCantSeePedStartTime) > KILL_PED_STEALTH_LOST_TIME)
    {
        pPed->Say(CONTEXT_GLOBAL_STEALTH_NOTHING_THERE, 0, 1.0f, false, false, false);
        if (m_vecLastPositionSeen.z > -KILL_PED_STEALTH_NOT_SEEN_Z && m_pSubTask &&
            m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            CTaskComplexInvestigateDisturbance *p =
                new CTaskComplexInvestigateDisturbance(m_vecLastPositionSeen, m_pTargetPed);
            return p;
        }
        if (m_vecLastPositionSeen.z <= -KILL_PED_STEALTH_NOT_SEEN_Z && m_pSubTask &&
            m_pSubTask->GetTaskType() != CTaskTypes::TASK_COMPLEX_SEQUENCE &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            CTaskComplexSequence *p = new CTaskComplexSequence();
            p->AddTask(new CTaskSimpleStandStill(KILL_PED_STEALTH_STAND_STILL_TIME, false, false, 8.0f));
            p->AddTask(new CTaskSimpleRunAnim(pPed->m_motionAnimGroup, ANIM_STD_ROADCROSS, 4.0f, false));
            p->AddTask(new CTaskSimpleScratchHead());
            return p;
        }
    }
    else if (m_iCantSeePedStartTime == -1 && m_pSubTask &&
             (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_INVESTIGATE_DISTURBANCE ||
              m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE) &&
             m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        return CTaskComplexKillPedOnFoot::CreateFirstSubTask(pPed);
    return m_pSubTask;
}

CTaskComplexKillPedOnFootMelee::CTaskComplexKillPedOnFootMelee(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fArriveRange(0.0f),
      m_fAttackRange(0.0f),
      m_fAttackAngle(0.0f),
      m_nAttackPointIndex(-1),
      m_nLastAttackTime(0),
      m_bShotFiredByPlayerFlag(false),
      m_bNewTarget(false),
      m_pauseTimer(-1)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedOnFootMelee::~CTaskComplexKillPedOnFootMelee()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFootMelee::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexKillPedOnFootMelee::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;
    CTask *pNewTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
                pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            else
                pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        else
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
        {
            if (!pPed->m_nPedFlags.bStayInSamePlace)
                pNewTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            else if (m_pauseTimer != -1 && CTimer::GetTimeInMilliseconds() - m_pauseTimer > ATTACK_MELEE_GIVE_UP_TIME)
                pNewTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);  // paused 3 s: finish
            else
                pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        else
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
            pNewTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_STAND_STILL, pPed);
        else
            pNewTask = CreateFirstSubTask(pPed);
        break;
    case CTaskTypes::TASK_FINISHED:
        pNewTask = NULL;
        break;
    }
    return pNewTask;
}

void CTaskComplexKillPedOnFootMelee::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_fAttackRange = KILL_PED_MELEE_ATTACK_RANGE;
    if (pPed->GetPedIntelligence()->GetTaskFighting())
        m_fArriveRange = ((CTaskSimpleFight *)pPed->GetPedIntelligence()->GetTaskSecondaryAttack())->GetRange();
    else
        m_fArriveRange = CTaskSimpleFight::GetBaseAttackRange();
    if (m_pTargetPed)
        m_vecTargetPos = m_pTargetPed->GetPosition();
}

CTask *CTaskComplexKillPedOnFootMelee::CreateFirstSubTask(CPed *pPed)
{
    g_InterestingEvents.Add(CInterestingEvents::EFistFight, pPed);
    m_bNewTarget = false;
    CTask *pFirstSubTask;
    CPlayerPed *pPlayerPed;  // unused: the DWARF has it with no location
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    if (m_pTargetPed == NULL)
        return NULL;
    CalculateSearchPositionAndRanges(pPed);
    if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
    {
        if (!pPed->m_nPedFlags.bStayInSamePlace)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
    return pFirstSubTask;
}

CTask *CTaskComplexKillPedOnFootMelee::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleFightingControl(m_pTargetPed, m_fAttackAngle, m_fAttackRange);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        {
            CTaskSimpleStandStill task(0, false, false, 8.0f);
            task.ProcessPed(pPed);
        }
        if (m_pauseTimer == -1)
            m_pauseTimer = CTimer::GetTimeInMilliseconds();
        pSubTask = new CTaskSimplePause(ATTACK_PAUSE_TIME);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        m_pauseTimer = -1;
        pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, TTaskComplexSeekEntityStandard::ms_fTargetRadius,
                                                      TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                      TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                      true, true);
        break;
    case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        // face the target and shake a fist at it
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexSequence();
        ((CTaskComplexSequence *)pSubTask)
            ->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                              CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        ((CTaskComplexSequence *)pSubTask)->AddTask(new CTaskSimpleShakeFist());
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleStandStill(KILL_PED_MELEE_STAND_STILL_TIME, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_FINISHED:
        m_pauseTimer = -1;
        pSubTask = NULL;
        break;
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3418). Android has
    // no default, but spliced into Android's file under r15c it gives libGTASA's code, location lists and rows (its
    // store has no row of its own), so libGTASA can't tell; without it cl lowers the switch to a sub chain
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexKillPedOnFootMelee::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;
    pPed->Say(CONTEXT_GLOBAL_FIGHT, 0, 1.0f, false, false, false);
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth <= 0.0f)
        pNewSubtask = NULL;
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
            if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
            }
            else
            {
                CalculateSearchPositionAndRanges(pPed);
                if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() > m_fAttackRange * m_fAttackRange &&
                    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                {
                    if (!pPed->m_nPedFlags.bStayInSamePlace)
                        pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
                    else
                        pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
                }
            }
            break;
        case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        case CTaskTypes::TASK_SIMPLE_PAUSE:
            if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
            {
                if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEQUENCE, pPed);
            }
            else
            {
                CalculateSearchPositionAndRanges(pPed);
                if ((m_vecTargetPos - pPed->GetPosition()).MagnitudeSqr() < m_fArriveRange * m_fArriveRange &&
                    m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_SEQUENCE:
        case CTaskTypes::TASK_SIMPLE_STAND_STILL:
            if (!m_pTargetPed->m_nPhysicalFlags.bIsInWater &&
                m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
            break;
        }
    }
    return pNewSubtask;
}

CTaskComplexKillPedOnFootArmed::CTaskComplexKillPedOnFootArmed(CPed *pTargetPed, uint32 nDuckingConditions,
                                                               uint32 nTimeToDuck, uint32 nPercentageDuckChance,
                                                               Int32 nCompetence)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed),
      m_nShootTimer(0),
      m_nLastAttackTime(0),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance),
      m_nDuckTimer(0),
      m_bShotFiredByPlayerFlag(false),
      m_bStrafeBack(false),
      m_nStrafeTimer(0),
      m_bNewTarget(false),
      m_nCompetence(nCompetence),
      m_nTimeOfLastRoll(0),
      m_bAimImmediate(false),
      m_vecLosBlockedOurPos(0.0f, 0.0f, -KILL_PED_ARMED_NO_LOS_POS_Z),
      m_nLosBlockedTime(0),
      m_vecLosBlockedTargetPos(0.0f, 0.0f, -KILL_PED_ARMED_NO_LOS_POS_Z),
      m_nLosClearTime(0),
      m_iNeedToMoveInCloserTime(0)
{
    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). PC leaves m_StrafeDirection as the task pool's
    // slot held it (Android's constructor too), and ControlSubTask reads it for a ducking ped before any strafe has
    // set it: left or right made the ped's duck moves (backing off a target that's too close) rolls, one each roll
    // interval with no move between them, where any other value moves it every frame. No strafe has been chosen, so it
    // starts at forward, which only the strafe code sets and doesn't roll
    m_StrafeDirection = STRAFEDIR_FORWARD;
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedOnFootArmed::~CTaskComplexKillPedOnFootArmed()
{
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskComplexKillPedOnFootArmed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT && pEvent && pEvent->GetEventType() == CEventTypes::EVENT_GUN_AIMED_AT &&
        ((CEventGunAimedAt *)pEvent)->GetAggressorPed() == m_pTargetPed)
        return false;
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTask *CTaskComplexKillPedOnFootArmed::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    CTask *pFirstSubTask = NULL;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (m_pTargetPed == NULL)
        return pFirstSubTask;
    CVector vecToTarget = m_pTargetPed->GetPosition() - pPed->GetPosition();
    float CurrentDist = vecToTarget.Magnitude();
    bool bPlayerHasRangeWeapon = !m_pTargetPed->GetWeapon()->IsTypeMelee();
    float WeaponRange;  // unused: the DWARF has it with no location
    if (!pPed->m_nPedFlags.bStayInSamePlace && (CGeneral::GetRandomNumber() & 1) &&
        m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP &&
        (CurrentDist > KILL_PED_ARMED_COVER_RANGE || (CurrentDist > KILL_PED_ARMED_COVER_RANGE_VS_GUN &&
                                                      bPlayerHasRangeWeapon)))
    {
        pPed->ReleaseCoverPoint();
        pPed->m_pCoverPoint = CCover::FindAndReserveCoverPoint(pPed, m_pTargetPed->GetPosition(), false);
        if (pPed->m_pCoverPoint)
        {
            // unlike Android, the original doesn't test isCover
            CVector CoverCoors;
            bool isCover =
                CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed, m_pTargetPed->GetPosition(), CoverCoors);
            CoverCoors.z += 1.0f;
            // A fix of PC's own bug (#4843): FindCoordinatesCoverPoint fails for a vehicle without two points behind
            // it (or an object or vehicle that's gone) and leaves CoverCoors as it was, uninitialised: PC then tests a
            // line to whatever the stack held (7e13 in the Linux port: a sector walk of minutes before the line
            // guard above, see CWorld::GetIsLineOfSightClear) and, when it passes,
            // sends the ped running there, which takes its position, matrix and bones to infinity and NaN (the NaN
            // lines of sight from CTaskComplexKillPedOnFootArmed::LineOfSightClearForAttack and FireInstantHit).
            // The result is tested, as Android does
            if (isCover && CWorld::GetIsLineOfSightClear(CoverCoors, pPed->GetPosition(), true, true, false, false,
                                                         false, false, false))
            {
                pPed->GetPedIntelligence()->SetTaskDuckSecondary(KILL_PED_ARMED_DUCK_TIME);
                pFirstSubTask = new CTaskSimpleGoToPoint(PEDMOVE_RUN, CoverCoors, 0.5f, true, false);
            }
            else
                pPed->ReleaseCoverPoint();
        }
    }
    if (pFirstSubTask)
        return pFirstSubTask;
    if (!(vecToTarget.MagnitudeSqr() > pWeaponInfo->GetTargetRange() * pWeaponInfo->GetTargetRange() *
          KILL_PED_ARMED_ATTACK_RANGE_FRAC_SQR) &&
        LineOfSightClearForAttack(pPed))
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
    else if (pPed->m_nPedFlags.bStayInSamePlace || pPed->m_nPedFlags.bKindaStayInSamePlace)
    {
        if (!LineOfSightClearForAttack(pPed) && !pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
    return pFirstSubTask;
}

// Fix from SilentPatch (MIT, by Silent): cops order CJ to give up and ask the others to cover them. The armed
// attack says COVER_ME and SURROUNDED only for a ped in a group (someone to shout to), and a cop isn't in one, so
// their COVER_ME and SURROUNDED lines were never heard. A cop has someone to shout to when more than one cop is after
// the player, as SilentPatch has it
static bool HasPedsToShoutTo(CPed *pPed)
{
    if (pPed->GetPedType() == PEDTYPE_COP)
        return FindPlayerWanted()->m_nCopsInPursuit > 1;
    return CPedGroups::GetPedsGroup(pPed) != NULL;
}

// Also the only emitter of CTaskSimpleGunControl::IsLineOfSightBlocked's out-of-line copy (61c270). The final test
// written as `if (!bNeedToMoveInCloser) ... else if (...)` is what lets cl thread each case's known flag into its own
// `m_iNeedToMoveInCloserTime = 0` (Android tests the flag the other way round with a nested if). The TASK_FINISHED case
// and the untested cover coordinates (as in CreateFirstSubTask) are as the original has them
CTask *CTaskComplexKillPedOnFootArmed::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;
    CTask *p = NULL;
    bool bPlayerHasRangeWeapon = !m_pTargetPed->GetWeapon()->IsTypeMelee();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    float WeaponRange = pWeaponInfo->GetTargetRange();
    float CurrentDist = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
    bool bLOSBlocked = false;
    bool bNeedToMoveInCloser = false;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_SHOOTING:
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            float SeekDist;
            if (CurrentDist < KILL_PED_ARMED_POINT_BLANK_RANGE)
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else if (CurrentDist > MIN(WeaponRange * KILL_PED_ARMED_SEEK_RANGE_FRAC, KILL_PED_ARMED_MAX_SEEK_RANGE))
            {
                if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                {
                    SeekDist = MIN(WeaponRange * KILL_PED_ARMED_SEEK_DIST_FRAC, KILL_PED_ARMED_MAX_SEEK_DIST);
                    p = new TTaskComplexSeekEntityStandard(m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, SeekDist,
                                                       TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                       TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                       true, true);
                }
            }
            else
            {
                if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GUN_CTRL &&
                    ((CTaskSimpleGunControl *)m_pSubTask)->IsLineOfSightBlocked() &&
                    !pPed->m_nPedFlags.bStayInSamePlace && !pPed->m_nPedFlags.bKindaStayInSamePlace)
                {
                    pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
                    p = new TTaskComplexSeekEntityStandard(m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, 2.0f, TTaskComplexSeekEntityStandard::ms_fSlowDownDistance, TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
                }
                else if (bPlayerHasRangeWeapon)
                {
                    if (pPed->m_pCoverPoint && CCover::DoesCoverPointStillProvideCover(
                                                   pPed->m_pCoverPoint, m_pTargetPed->GetPosition()))
                    {
                        CVector CoverCoors;
                        if (CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed, m_pTargetPed->GetPosition(),
                                                              CoverCoors))
                        {
                            if ((pPed->GetPosition() - CoverCoors).Magnitude2D() < KILL_PED_ARMED_AT_COVER_DIST)
                            {
                                if (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_LOWCOVER)
                                {
                                    if (CurrentDist < KILL_PED_ARMED_COVER_DUCK_RANGE &&
                                        !pPed->m_nPedFlags.bNotAllowedToDuck)
                                    {
                                        if ((CGeneral::GetRandomNumber() & KILL_PED_ARMED_ROLL_MASK) == 0 &&
                                            pPed->GetPedIntelligence()->GetTaskSecondaryDuck() == NULL)
                                        {
                                            pPed->Say(CONTEXT_GLOBAL_DUCK, 0, 1.0f, false, false, false);
                                            p = new CTaskSimpleDuck(DUCK_STANDALONE, KILL_PED_ARMED_COVER_DUCK_TIME,
                                                                    -1);
                                        }
                                    }
                                }
                                else if ((CGeneral::GetRandomNumber() & 1) == 0)
                                {
                                    if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
                                    {
                                        p = new CTaskSimpleGunControl(m_pTargetPed, NULL, NULL,
                                                                      FTASK_FIRE_RANDOM_BURSTS,
                                                                      ATTACK_BURST_LENGTH, -1);
                                        ((CTaskSimpleGunControl *)p)->SetAimImmediate(m_bAimImmediate);
                                        m_bAimImmediate = false;
                                        m_nShootTimer = CTimer::GetTimeInMilliseconds() +
                                            KILL_PED_ARMED_COVER_SHOOT_TIME;
                                        m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
                                        m_nStrafeTimer = CTimer::GetTimeInMilliseconds() +
                                            KILL_PED_ARMED_STRAFE_BACK_TIME;
                                        m_StrafeDirection = STRAFEDIR_RIGHT;
                                        m_bStrafeBack = true;
                                        if (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTOLEFT)
                                            m_StrafeDirection = STRAFEDIR_LEFT;
                                        pPed->GetPedIntelligence()->ClearTaskDuckSecondary();
                                    }
                                }
                            }
                            if (p == NULL)
                                pPed->ReleaseCoverPoint();
                        }
                    }
                }
                if (p == NULL && m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP &&
                    CurrentDist > KILL_PED_ARMED_COVER_RANGE_VS_GUN &&
                    bPlayerHasRangeWeapon)
                {
                    if (CGeneral::GetRandomNumber() & 1)
                    {
                        pPed->ReleaseCoverPoint();
                        pPed->m_pCoverPoint = CCover::FindAndReserveCoverPoint(
                            pPed, m_pTargetPed->GetPosition(),
                            m_nCompetence == CTaskComplexKillPedOnFoot::COMPETENCE_GOOD);
                        if (pPed->m_pCoverPoint)
                        {
                            CVector CoverCoors;
                            // unlike Android, the original doesn't test isCover
                            bool isCover = CCover::FindCoordinatesCoverPoint(pPed->m_pCoverPoint, pPed,
                                                                             m_pTargetPed->GetPosition(), CoverCoors);
                            CoverCoors.z += 1.0f;
                            // as in CreateFirstSubTask (#4843): CoverCoors is uninitialised when isCover is false
                            if (isCover &&
                                (CoverCoors - m_pTargetPed->GetPosition()).Magnitude2D() < WeaponRange *
                                KILL_PED_ARMED_COVER_RANGE_FRAC &&
                                CWorld::GetIsLineOfSightClear(CoverCoors, pPed->GetPosition(), true, true, false, false,
                                                              false, false, false))
                            {
                                if (HasPedsToShoutTo(pPed))
                                    pPed->Say(CONTEXT_GLOBAL_COVER_ME, 0, 1.0f, false, false, false);
                                pPed->GetPedIntelligence()->SetTaskDuckSecondary(KILL_PED_ARMED_DUCK_TIME);
                                p = new CTaskSimpleGoToPoint(PEDMOVE_RUN, CoverCoors, 0.5f, true, false);
                            }
                            else
                                pPed->ReleaseCoverPoint();
                        }
                    }
                }
                if (p == NULL)
                {
                    if (CurrentDist > KILL_PED_ARMED_MOVE_IN_RANGE)
                    {
                        switch (CGeneral::GetRandomNumber() & KILL_PED_ARMED_ROLL_MASK)
                        {
                        case 0:
                            if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                            {
                                SeekDist = CurrentDist - KILL_PED_ARMED_MOVE_IN_DIST;
                                pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
                                p = new TTaskComplexSeekEntityStandard(
                                    m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, SeekDist, TTaskComplexSeekEntityStandard::ms_fSlowDownDistance, TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
                            }
                            break;
                        case 1:
                            if (!pPed->m_nPedFlags.bKindaStayInSamePlace)
                            {
                                m_StrafeDirection = STRAFEDIR_FORWARD;
                                m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + KILL_PED_ARMED_STRAFE_TIME;
                                m_bStrafeBack = false;
                            }
                            break;
                        }
                    }
                    if (CurrentDist > KILL_PED_ARMED_STRAFE_MIN_RANGE &&
                        (CGeneral::GetRandomNumber() & KILL_PED_ARMED_ROLL_MASK) == 0)
                    {
                        m_StrafeDirection = STRAFEDIR_LEFT;
                        if (CGeneral::GetRandomNumber() & 1)
                            m_StrafeDirection = STRAFEDIR_RIGHT;
                        CVector VecStart = pPed->GetPosition();
                        CVector VecEnd = pPed->GetMatrix().GetRight() * KILL_PED_ARMED_STRAFE_CHECK_DIST;
                        if (m_StrafeDirection == STRAFEDIR_RIGHT)
                        {
                            VecEnd = VecStart + VecEnd;
                            if (!CWorld::GetIsLineOfSightClear(VecStart, VecEnd, true, true, false, true, false, false,
                                                               false))
                                m_StrafeDirection = STRAFEDIR_LEFT;
                        }
                        else
                        {
                            VecEnd = VecStart - VecEnd;
                            if (!CWorld::GetIsLineOfSightClear(VecStart, VecEnd, true, true, false, true, false, false,
                                                               false))
                                m_StrafeDirection = STRAFEDIR_RIGHT;
                        }
                        m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + KILL_PED_ARMED_STRAFE_TIME;
                        m_bStrafeBack = false;
                    }
                    if (p == NULL)
                    {
                        if (LineOfSightClearForAttack(pPed))
                            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
                        else if ((CGeneral::GetRandomNumber() & KILL_PED_ARMED_ROLL_MASK) == 0)
                        {
                            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
                            // contradicted: libGTASA's DWARF has CGeneral::GetRandomTrueFalse inlined
                            // here (7129); with it the function differs from +19d
                            m_StrafeDirection = CGeneral::GetRandomNumber() < RAND_MAX / 2;  // STRAFEDIR_LEFT or _RIGHT
                            m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + KILL_PED_ARMED_STRAFE_TIME;
                            m_bStrafeBack = false;
                        }
                    }
                }
            }
        }
        if (p == NULL)
        {
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
        }
        if ((CGeneral::GetRandomNumber() & 1) && m_nCompetence > CTaskComplexKillPedOnFoot::COMPETENCE_CRAP &&
            !pPed->m_nPedFlags.bNotAllowedToDuck &&
            !(pPed->m_pCoverPoint && (pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTOLEFT ||
                                      pPed->m_pCoverPoint->m_Usage == CCoverPoint::COVUSE_WALLTORIGHT)))
            pPed->GetPedIntelligence()->SetTaskDuckSecondary(KILL_PED_ARMED_DUCK_TIME);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (!pPed->m_nPedFlags.bStayInSamePlace && !pPed->m_nPedFlags.bKindaStayInSamePlace)
        {
            pPed->Say(CONTEXT_GLOBAL_MOVE_IN, 0, 1.0f, false, false, false);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            bNeedToMoveInCloser = true;
        }
        else
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
            CVector vecToTarget = m_pTargetPed->GetPosition() - pPed->GetPosition();
            if (vecToTarget.MagnitudeSqr() < pWeaponInfo->GetTargetRange() * pWeaponInfo->GetTargetRange() &&
                LineOfSightClearForAttack(pPed))
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (LineOfSightClearForAttack(pPed))
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
        {
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
            bNeedToMoveInCloser = true;
        }
        break;
    case CTaskTypes::TASK_SIMPLE_DUCK:
        if (LineOfSightClearForAttack(pPed))
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        pPed->m_nPedFlags.bIsDucking = false;
        break;
    case CTaskTypes::TASK_SIMPLE_GO_TO_POINT:
        if (LineOfSightClearForAttack(pPed))
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    // not in Android: the original's compare tree has a TASK_FINISHED case above TASK_SIMPLE_THROW_CTRL
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    }
    if (!bNeedToMoveInCloser)
        m_iNeedToMoveInCloserTime = 0;
    else if (m_iNeedToMoveInCloserTime == 0)
        m_iNeedToMoveInCloserTime = CTimer::GetTimeInMilliseconds();
    return p;
}

bool CTaskComplexKillPedOnFootArmed::IsPedInLeaderFiringLine(CPed *pPed) const
{
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup == NULL)
        return false;
    CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
    if (pLeader == NULL || !pLeader->IsPlayer() || pLeader->GetWeaponLockOnTarget() == NULL ||
        pLeader->GetWeapon()->IsTypeMelee())
        return false;
    const CVector &v = pLeader->GetPosition();
    CVector w;
    w.FromSubtract(pLeader->GetWeaponLockOnTarget()->GetPosition(), v);
    w.z = 0.0f;
    w.Normalise();
    CVector pv;
    pv.FromSubtract(pPed->GetPosition(), v);
    const float t = DotProduct(pv, w);
    CVector vPos = w;
    vPos *= t;
    vPos += v;
    w.FromSubtract(vPos, pPed->GetPosition());
    w.z = 0.0f;
    const float f2 = w.MagnitudeSqr();
    if (f2 < KILL_PED_ARMED_FIRING_LINE_WIDTH_SQR)
    {
        CVector w1;
        w1.FromSubtract(pLeader->GetWeaponLockOnTarget()->GetPosition(), v);
        CVector w2;
        w2.FromSubtract(pPed->GetPosition(), v);
        if (DotProduct(w1, w2) > 0.0f)
        {
            CVector w3;
            w3.FromSubtract(pPed->GetPosition(), pLeader->GetPosition());
            const float f3 = w3.MagnitudeSqr();
            if (f3 < KILL_PED_ARMED_FIRING_LINE_RANGE_SQR)
                return true;
        }
    }
    return false;
}

// Where it differs from Android's text: `pNewSubtask = NULL` for a missing or dead target with the rest in the else (the
// original stores 0 in pNewSubtask's slot and falls into the shared return), the seek case's three creations as an
// else-if chain that each assign pNewSubtask (one test for all three puts the creation after the group's Say; Android's
// three `return CreateSubTask(...)` have no store to pNewSubtask), and the zero vector stored again for a target in
// the water (the original has both pairs of stores).
// The gun-control case calls ChangeFiringTask(FTASK_END) from two ifs, the three range tests and then the line of
// sight, where Android has one `||` (#2217). The original's line table (libGTASA.so) has the three range tests on
// consecutive lines (TaskAttack.cpp:7396-7398), LineOfSightClearForAttack four lines on (7402) and the inlined call two
// after that (7404), and the call's `this` load at line 0, which r15c clang gives a load merged from two calls on
// different lines and not one call's: so two calls, split 3+1. Here the original keeps a zero in ebx from the duck
// task's test to the inlined `m_nNextAttackTime = 0`, which one call doesn't give (the store is then the constant's
// only counted reference, weight 0 in the allocator's log), and cross-jumping merges the two copies into one.
CTask *CTaskComplexKillPedOnFootArmed::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetPed == NULL || m_pTargetPed->m_nHealth <= 0.0f)
        pNewSubtask = NULL;
    else
    {
        if ((m_nDuckingConditions & CTaskComplexKillPedOnFoot::DUCK_RANDOMLY) &&
            CTimer::GetTimeInMilliseconds() - m_nDuckTimer > m_nTimeToDuck + KILL_PED_ARMED_DUCK_INTERVAL &&
            !pPed->m_nPedFlags.bIsDucking)  // PC: now > duck + time + interval (#4427, wrapA; the fight's note)
        {
            if ((m_pTargetPed->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < KILL_PED_ARMED_DUCK_RANGE_SQR &&
                CGeneral::GetRandomNumberInRange(0, 100) < m_nPercentageDuckChance)
                pPed->GetPedIntelligence()->SetTaskDuckSecondary(m_nTimeToDuck);
            m_nDuckTimer = CTimer::GetTimeInMilliseconds();
        }
        else if ((m_nDuckingConditions & CTaskComplexKillPedOnFoot::DUCK_WHEN_PLAYER_SHOOTING) && m_bShotFiredByPlayerFlag)
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) < m_nPercentageDuckChance)
            {
                if (pPed->GetPedIntelligence()->GetTaskDuck(true))
                    pPed->GetPedIntelligence()->GetTaskDuck(true)->SetDuckTimer(m_nTimeToDuck);
                else
                    pPed->GetPedIntelligence()->SetTaskDuckSecondary(m_nTimeToDuck);
            }
        }
        CTaskSimpleDuck *pDuckTask = pPed->GetPedIntelligence()->GetTaskDuck(true);
        if (pDuckTask)
            pDuckTask->PassiveControlDuck();
        if (pNewSubtask == m_pSubTask)
        {
            switch (m_pSubTask->GetTaskType())
            {
            case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
            {
                bool bStopAndAttack = false;
                bool bInLeaderFiringLine = false;  // unused: libGTASA's DWARF (7350, const 0)
                if (!pPed->m_nPedFlags.bStayInSamePlace &&
                    (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude() < pWeaponInfo->GetTargetRange() * 0.5f)
                {
                    if (DotProduct(m_pTargetPed->m_vecMoveSpeed, pPed->GetMatrix().GetForward()) < 0.0f)
                        bStopAndAttack = true;
                    else if (CTimer::GetTimeInMilliseconds() - m_nLastAttackTime > KILL_PED_ARMED_STOP_TO_ATTACK_TIME)
                        bStopAndAttack = true;
                }
                if (IsPedInLeaderFiringLine(pPed))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
                else if ((bStopAndAttack || pPed->m_nPedFlags.bStayInSamePlace) && LineOfSightClearForAttack(pPed))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
                else if (m_pTargetPed->m_nPhysicalFlags.bIsInWater && LineOfSightClearForAttack(pPed))
                    pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
                else if (HasPedsToShoutTo(pPed))
                    pPed->Say(CONTEXT_GLOBAL_COVER_ME, 0, 1.0f, false, false, false);
                break;
            }
            case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
            {
                float fRange2Target = (m_pTargetPed->GetPosition() - pPed->GetPosition()).Magnitude();
                if (fRange2Target > pWeaponInfo->GetTargetRange() ||
                    (fRange2Target > pWeaponInfo->GetTargetRange() * 0.5f && !pPed->m_nPedFlags.bStayInSamePlace &&
                     CTimer::GetTimeInMilliseconds() - m_nLastAttackTime > KILL_PED_ARMED_CHASE_ATTACK_TIME) ||
                    (fRange2Target > KILL_PED_ARMED_MIN_RANGE && !pPed->m_nPedFlags.bStayInSamePlace &&
                     CTimer::HasPassedOrUnset(m_nShootTimer)))  // PC: now > last + time, now > m_nShootTimer (#4427)
                    ((CTaskSimpleGunControl *)m_pSubTask)->ChangeFiringTask(FTASK_END, NULL, NULL, NULL);
                else if (!LineOfSightClearForAttack(pPed))
                    ((CTaskSimpleGunControl *)m_pSubTask)->ChangeFiringTask(FTASK_END, NULL, NULL, NULL);
                CTaskSimpleUseGun *pGunTask = pPed->GetPedIntelligence()->GetTaskUseGun();
                if (pGunTask)
                {
                    if (HasPedsToShoutTo(pPed))
                        pPed->Say(CONTEXT_GLOBAL_SURROUNDED, 0, 1.0f, false, false, false);
                    CVector2D MoveDir(0.0f, 0.0f);
                    if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
                        MoveDir = CVector2D(0.0f, 0.0f);
                    else
                    {
                        // PC: now < m_nStrafeTimer (#4427, wrapA; the fight's note above)
                        if (!CTimer::HasReachedOrUnset(m_nStrafeTimer) && !pPed->m_nPedFlags.bStayInSamePlace)
                        {
                            switch (m_StrafeDirection)
                            {
                            case STRAFEDIR_LEFT:
                                MoveDir = CVector2D(-1.0f, 0.0f);
                                break;
                            case STRAFEDIR_RIGHT:
                                MoveDir = CVector2D(1.0f, 0.0f);
                                break;
                            case STRAFEDIR_FORWARD:
                                MoveDir = CVector2D(0.0f, -1.0f);
                                break;
                            case STRAFEDIR_BACK:
                                MoveDir = CVector2D(0.0f, 1.0f);
                                break;
                            }
                        }
                        else if (fRange2Target < KILL_PED_ARMED_MIN_RANGE && !pPed->m_nPedFlags.bStayInSamePlace)
                            MoveDir = CVector2D(0.0f, 1.0f);
                        else if (m_bStrafeBack)
                        {
                            switch (m_StrafeDirection)
                            {
                            case STRAFEDIR_LEFT:
                                m_StrafeDirection = STRAFEDIR_RIGHT;
                                break;
                            case STRAFEDIR_RIGHT:
                                m_StrafeDirection = STRAFEDIR_LEFT;
                                break;
                            case STRAFEDIR_FORWARD:
                                m_StrafeDirection = STRAFEDIR_BACK;
                                break;
                            case STRAFEDIR_BACK:
                                m_StrafeDirection = STRAFEDIR_FORWARD;
                                break;
                            }
                            m_bStrafeBack = false;
                            m_nStrafeTimer = CTimer::GetTimeInMilliseconds() + KILL_PED_ARMED_STRAFE_BACK_TIME;
                        }
                    }
                    if (pDuckTask)
                    {
                        if (m_StrafeDirection == STRAFEDIR_LEFT || m_StrafeDirection == STRAFEDIR_RIGHT)
                        {
                            // PC: now > last + interval (#4427, wrapA; the fight's note above)
                            if (CTimer::GetTimeInMilliseconds() - m_nTimeOfLastRoll > KILL_PED_ARMED_ROLL_INTERVAL)
                            {
                                pDuckTask->ControlDuckMove(MoveDir);
                                m_nTimeOfLastRoll = CTimer::GetTimeInMilliseconds();
                            }
                            else
                                pDuckTask->ControlDuckMove(CVector2D(0.0f, 0.0f));
                        }
                        else
                            pDuckTask->ControlDuckMove(MoveDir);
                    }
                    else
                        pGunTask->ControlGunMove(&MoveDir);
                }
                break;
            }
            }
        }
    }
    return pNewSubtask;
}

CTask *CTaskComplexKillPedOnFootArmed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    CTask *pSubTask;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
            pSubTask = new CTaskSimpleThrowControl(m_pTargetPed, NULL);
        else
        {
            uint8 nTask = FTASK_FIRE_RANDOM_BURSTS;
            if (!LineOfSightClearForAttack(pPed))
                nTask = FTASK_AIM;
            pSubTask = new CTaskSimpleGunControl(m_pTargetPed, NULL, NULL, nTask, ATTACK_BURST_LENGTH, -1);
            ((CTaskSimpleGunControl *)pSubTask)->SetAimImmediate(m_bAimImmediate);
            m_bAimImmediate = false;
            m_nShootTimer = CTimer::GetTimeInMilliseconds() +
                CGeneral::GetRandomNumberInRange(KILL_PED_ARMED_SHOOT_TIME_MIN, KILL_PED_ARMED_SHOOT_TIME_MAX);
            if (HasPedsToShoutTo(pPed))
                pPed->Say(CONTEXT_GLOBAL_SURROUNDED, 0, 1.0f, false, false, false);
        }
        m_nLastAttackTime = CTimer::GetTimeInMilliseconds();
        m_nLosBlockedTime = 0;
        break;
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pSubTask = new CTaskSimpleStandStill(CTaskSimpleStandStill::ms_iStandStillTime, false, false, 8.0f);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        {
            CTaskSimpleStandStill taskStandStill(0, false, false, 8.0f);
            taskStandStill.ProcessPed(pPed);
        }
        pSubTask = new CTaskSimplePause(ATTACK_PAUSE_TIME);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_DUCK:
        pSubTask = new CTaskSimpleDuck(DUCK_STANDALONE, m_nTimeToDuck, -1);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
    {
        const float fMaxRadius = 6.0f;
        const float fMinRadius = 1.0f;
        const float fMinTime = 3000.0f;
        const float fMaxTime = 8000.0f;
        float fTimeLapsed = 0.0f;
        if (m_iNeedToMoveInCloserTime)
            fTimeLapsed = CTimer::GetTimeInMilliseconds() - m_iNeedToMoveInCloserTime;
        float fRadius;
        if (fTimeLapsed < fMinTime)
            pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD,
                                                          fMaxRadius,
                                                          TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                          TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                          true, true);
        else if (fTimeLapsed > fMaxTime)
        {
            CVector vDir;
            vDir.FromSubtract(m_pTargetPed->GetPosition(), pPed->GetPosition());
            vDir.z = 0.0f;
            vDir.Normalise();
            CVector vNorm(-vDir.y, vDir.x, 0.0f);
            vNorm *= KILL_PED_ARMED_FLANK_DIST;
            CVector v1;
            v1.FromAdd(m_pTargetPed->GetPosition(), vNorm);
            CVector v2;
            v2.FromSubtract(m_pTargetPed->GetPosition(), vNorm);
            if (CWorld::GetIsLineOfSightClear(m_pTargetPed->GetPosition(), v1, true, true, false, false, true, false,
                                              false))
                pSubTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, v1, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            else if (CWorld::GetIsLineOfSightClear(m_pTargetPed->GetPosition(), v2, true, true, false, false, true,
                                                   false, false))
                pSubTask = new CTaskComplexGoToPointAndStandStill(
                    PEDMOVE_RUN, v2, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false);
            else
                pSubTask = new TTaskComplexSeekEntityStandard(
                    m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, fMinRadius,
                    TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                    TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange, true, true);
        }
        else
        {
            fRadius = fMaxRadius + (fMinRadius - fMaxRadius) * (fTimeLapsed - fMinTime) / (fMaxTime - fMinTime);
            pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, fRadius,
                                                          TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                          TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                          true, true);
        }
        if (m_pTargetPed && m_pTargetPed->IsPlayer())
        {
            if (pPed->GetPedType() == PEDTYPE_COP)
            {
                if (FindPlayerWanted()->m_nCopsInPursuit > 1)
                {
                    if (pPed->Say(CONTEXT_GLOBAL_CHASE_FOOT, 0, 1.0f, false, false, false) >= 0)
                        m_pTargetPed->Say(CONTEXT_GLOBAL_CHASED, KILL_PED_ARMED_CHASED_SAY_DELAY, 1.0f, false, false,
                                          false);
                }
                else
                {
                    if (pPed->Say(CONTEXT_GLOBAL_SOLO, 0, 1.0f, false, false, false) >= 0)
                        m_pTargetPed->Say(CONTEXT_GLOBAL_CHASED, KILL_PED_ARMED_CHASED_SAY_DELAY, 1.0f, false, false,
                                          false);
                }
            }
            else if (CPedGroups::GetPedsGroup(pPed))
                pPed->Say(CONTEXT_GLOBAL_CHASE_FOOT, 0, 1.0f, false, false, false);
        }
        break;
    }
    // not in Android: the original splits its compare tree at TASK_COMPLEX_SEEK_ENTITY (cmp, jg, je), which a sixth
    // case above it with the default's body gives
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

bool CTaskComplexKillPedOnFootArmed::LineOfSightClearForAttack(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    uint32 nTimePeriod = KILL_PED_ARMED_LOS_CHECK_PERIOD;
    float fMoveDistSqr = KILL_PED_ARMED_LOS_MOVE_DIST_SQR;
    if (pPed->GetAreaCode() != AREA_MAIN_MAP ||
        (m_pTargetPed && m_pTargetPed->IsPlayer() &&
         (CGame::currArea != AREA_MAIN_MAP || pPed->GetCharCreatedBy() == MISSION_CHAR)))
    {
        nTimePeriod = KILL_PED_ARMED_LOS_CHECK_PERIOD_INTERIOR;
        if (g_LoadMonitor.GetProcLevel() < eProcLevelHigh)
            fMoveDistSqr = KILL_PED_ARMED_LOS_MOVE_DIST_SQR_LOW;
    }
    if (CTimer::GetTimeInMilliseconds() - m_nLosClearTime < nTimePeriod)
        return true;
    if (CTimer::GetTimeInMilliseconds() - m_nLosBlockedTime <= nTimePeriod &&
        !(m_pTargetPed && (m_pTargetPed->GetPosition() - m_vecLosBlockedTargetPos).MagnitudeSqr() > fMoveDistSqr) &&
        !((pPed->GetPosition() - m_vecLosBlockedOurPos).MagnitudeSqr() > fMoveDistSqr))
        return false;
    {
        CVector vecGunPos(KILL_PED_ARMED_LOS_HEAD_OFFSET, 0.0f, 0.0f);
        if (pPed->m_nPedFlags.bIsDucking)
            vecGunPos = pPed->GetPosition() + CVector(0.0f, 0.0f, KILL_PED_ARMED_LOS_DUCK_HEIGHT);
        else
            pPed->GetTransformedBonePosition(vecGunPos, BONETAG_HEAD, false);
        CVector vecTargetPos(KILL_PED_ARMED_LOS_HEAD_OFFSET, 0.0f, 0.0f);
        m_pTargetPed->GetTransformedBonePosition(vecTargetPos, BONETAG_HEAD, false);
        bool bColl;
        bool bTargetPedInVehicle = m_pTargetPed && m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle;
        if (bTargetPedInVehicle)
        {
            bColl = m_pTargetPed->m_pMyVehicle->GetUsesCollision();
            m_pTargetPed->m_pMyVehicle->SetUsesCollision(false);
        }
        bool bRet;
        if (CWorld::GetIsLineOfSightClear(vecGunPos, vecTargetPos, true, true, false, true, false, true, false))
        {
            m_nLosClearTime = CTimer::GetTimeInMilliseconds();
            m_nLosBlockedTime = 0;
            bRet = true;
        }
        else
        {
            m_nLosClearTime = 0;
            m_nLosBlockedTime = CTimer::GetTimeInMilliseconds();
            m_vecLosBlockedTargetPos = m_pTargetPed->GetPosition();
            m_vecLosBlockedOurPos = pPed->GetPosition();
            bRet = false;
        }
        if (bTargetPedInVehicle)
            m_pTargetPed->m_pMyVehicle->SetUsesCollision(bColl);
        return bRet;
    }
}

CTaskSimpleGangDriveBy::CTaskSimpleGangDriveBy(CEntity *pTargetEntity, const CVector *pVecTarget, float fAbortRange,
                                               int8 FrequencyPercentage, int8 nDrivebyStyle, bool bSeatRHS)
    : CTaskSimple(),
      m_bIsFinished(false),
      m_bAnimsReferenced(false),
      m_bSeatRHS(bSeatRHS),
      m_bInRangeToShoot(false),
      m_bInWeaponRange(false),
      m_bReachedAbortRange(false),
      m_bFromScriptCommand(false),
      m_fAbortRange(fAbortRange),
      m_nFrequencyPercentage(FrequencyPercentage),
      m_nDrivebyStyle(nDrivebyStyle),
      m_pTargetEntity(pTargetEntity),
      m_vecCoords(0.0f, 0.0f, 0.0f)
{
    m_nLastCommand = GCOMMAND_NONE;
    m_nNextCommand = GCOMMAND_AIM;
    m_nBurstShots = -1;
    m_nFakeShootDirn = -1;
    m_nAttackTimer = -1;
    m_nLOSCheckTime = 0;
    m_nLOSBlocked = true;
    m_pAnim = NULL;
    m_nRequiredAnim = ANIM_STD_NUM;
    m_nRequiredAnimGroup = ANIM_STD_PED;
    m_pWeaponInfo = NULL;
    if (m_pTargetEntity)
        REGREF(m_pTargetEntity, &m_pTargetEntity);
    if (pVecTarget)
        m_vecCoords = *pVecTarget;
}

CTaskSimpleGangDriveBy::~CTaskSimpleGangDriveBy()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
    if (m_pTargetEntity)
        m_pTargetEntity->CleanUpOldReference(&m_pTargetEntity);
}

bool CTaskSimpleGangDriveBy::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
            (!((const CEventDamage *)pEvent)->HasKilledPed() || !((const CEventDamage *)pEvent)->m_bWitnessedFirstHand))
            return false;
        m_nNextCommand = GCOMMAND_END_NOW;
        if (ManageAnim(pPed))
        {
            m_nLastCommand = m_nNextCommand;
            if (iPriority == ABORT_PRIORITY_IMMEDIATE)
                m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        }
        if (pPed->GetPlayerData())
            pPed->GetPlayerData()->m_bFreeAiming = true;
        if (pPed->IsPlayer())
            ((CPlayerPed *)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = true;
        if (m_pAnim)
        {
            if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                (m_pAnim->GetBlendDelta() > 0.0f ||
                 (m_pAnim->GetBlendAmount() > 0.0f && m_pAnim->GetBlendDelta() >= 0.0f)))
                m_pAnim->SetBlendDelta(-8.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    m_nNextCommand = GCOMMAND_END_LEISURE;
    return false;
}

bool CTaskSimpleGangDriveBy::ProcessPed(CPed *pPed)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (pWeaponInfo && pWeaponInfo->GetWeaponFireType() != FIRETYPE_INSTANT_HIT)
        return true;
    if (pPed->m_pMyVehicle && !pPed->m_pMyVehicle->CanPedLeanOut(pPed))
        return true;
    if (m_bIsFinished)
        return true;
    if (m_nLOSCheckTime == 0)
        m_nLOSCheckTime =
            CTimer::GetTimeInMilliseconds() + CGeneral::GetRandomNumberInRange(0, GANG_DRIVEBY_LOS_CHECK_START_TIME);
    if (m_pWeaponInfo == NULL)
        m_pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle || pPed->m_nHealth < 1.0f)
    {
        MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL);
        return true;
    }
    if (!pPed->IsPlayer())
        pPed->m_nPedFlags.bTestForShotInVehicle = true;
    if (m_nRequiredAnimGroup == ANIM_STD_PED)
    {
        if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            m_nRequiredAnimGroup = ANIM_QUAD_DRIVEBY;
            m_bSeatRHS = false;
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            if (((CBike *)pPed->m_pMyVehicle)->RideAnimData.m_animGroup == ANIM_BIKE_PED &&
                pPed->m_pMyVehicle->pDriver == pPed)
                m_nRequiredAnimGroup = ANIM_COP_DRIVEBY;
            else
                m_nRequiredAnimGroup = ANIM_BIKE_DRIVEBY;
            m_bSeatRHS = false;
        }
        else
        {
            if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
            {
                uint8 nDoor = 0;
                if (pPed == pPed->m_pMyVehicle->pPassengers[0])
                {
                    nDoor = CAR_DOOR_RF;
                    m_bSeatRHS = true;
                }
                else if (pPed == pPed->m_pMyVehicle->pPassengers[1])
                {
                    nDoor = CAR_DOOR_LR;
                    m_bSeatRHS = false;
                }
                else if (pPed == pPed->m_pMyVehicle->pPassengers[2])
                {
                    nDoor = CAR_DOOR_RR;
                    m_bSeatRHS = true;
                }
                if (nDoor != CAR_NULL)
                    pPed->m_pMyVehicle->SetWindowOpenFlag(nDoor);
            }
            m_nRequiredAnimGroup = ANIM_GANG_DRIVEBY;
        }
        if (!pPed->IsPlayer() && pPed->m_pWeaponClump == NULL)
            pPed->AddWeaponModel(
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetModelId());
    }
    if (pPed->IsPlayer())
        PlayerTarget(pPed);
    else
        LookForTarget(pPed);
    if (m_nRequiredAnimGroup == ANIM_COP_DRIVEBY && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        ((CBike *)pPed->m_pMyVehicle)->m_nFixLeftHand = true;
    if (ManageAnim(pPed))
    {
        if (m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetCurrentTime() > ANIM_LOOP_FIRE &&
            m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_FIRE &&
            (m_nLastCommand == GCOMMAND_FIRE || m_nLastCommand == GCOMMAND_FIREBURST))
            FireGun(pPed);
        if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nAttackTimer <= 0 &&
            (m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST) &&
            (m_pAnim->GetCurrentTime() < m_pAnim->GetTotalTime() || m_pAnim->GetBlendDelta() >= 0.0f))
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nBurstShots = CGeneral::GetRandomNumberInRange(1, (int32)(m_pWeaponInfo->GetWeaponAmmo() * 0.5f));
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_NONE;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_nNextCommand == GCOMMAND_END_NOW)
        {
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_END_NOW;
        }
        else if (!m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && m_pAnim->GetAnimId() != m_nRequiredAnim)
            m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
        else if (m_nLastCommand == GCOMMAND_AIM && m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) &&
                 m_pAnim->GetAnimId() == m_nRequiredAnim && m_pAnim->GetCurrentTime() > ANIM_LOOP_START &&
                 m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_START)
        {
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_pAnim->SetCurrentTime(ANIM_LOOP_START);
        }
        if (m_pAnim->GetAnimId() == m_nRequiredAnim && m_pAnim->GetCurrentTime() > ANIM_LOOP_END &&
            m_pAnim->GetCurrentTime() - m_pAnim->GetTimeStep() <= ANIM_LOOP_END)
        {
            if (pPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING && m_nNextCommand <= GCOMMAND_FIRE)
            {
                m_nNextCommand = GCOMMAND_FIRE;
                m_nAttackTimer = GANG_DRIVEBY_RELOAD_ATTACK_TIME;
            }
            else if ((m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST ||
                      (m_nLastCommand == GCOMMAND_FIREBURST && m_nBurstShots > 0)) &&
                     m_bInRangeToShoot)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                if (m_nNextCommand > m_nLastCommand)
                    m_nLastCommand = m_nNextCommand;
                m_nNextCommand = GCOMMAND_NONE;
                if (m_nLastCommand == GCOMMAND_FIREBURST)
                    m_nBurstShots -= 1;
                else
                    m_nBurstShots = 0;
            }
            else if (m_nNextCommand == GCOMMAND_AIM)
            {
                m_pAnim->SetCurrentTime(ANIM_LOOP_START);
                m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
                m_nLastCommand = GCOMMAND_AIM;
                m_nNextCommand = GCOMMAND_NONE;
                m_nAttackTimer = -1;
            }
        }
    }
    if (m_nLastCommand != GCOMMAND_NONE && m_nLastCommand < GCOMMAND_RELOAD && m_pAnim &&
        (m_pAnim->GetBlendAmount() > 0.5f ||
         (m_pAnim->GetBlendDelta() > 0.0f && !m_pAnim->IsFlagSet(ABA_FLAG_ISPLAYING))))
        AimGun(pPed);
    if (m_nAttackTimer < 0)
        m_nAttackTimer = CGeneral::GetRandomNumberInRange(GANG_DRIVEBY_MIN_ATTACK_TIME,
                                                          (100 - m_nFrequencyPercentage) *
                                                              GANG_DRIVEBY_ATTACK_TIME_PER_PERCENT);
    else
        m_nAttackTimer -= CTimer::GetTimeElapsedInMilliseconds();
    if (pPed->IsPlayer() && m_nNextCommand < GCOMMAND_RELOAD)
    {
        m_nAttackTimer = 0;
        CPad *pPad = ((CPlayerPed *)pPed)->GetPadFromPlayer();
        if (pPad->GetWeapon((CPlayerPed *)pPed))
            m_nNextCommand = GCOMMAND_FIRE;
        else
            m_nNextCommand = GCOMMAND_AIM;
    }
    else if (m_nNextCommand == GCOMMAND_NONE)
    {
        switch (m_nLastCommand)
        {
        case GCOMMAND_NONE:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        case GCOMMAND_AIM:
            if (m_nFrequencyPercentage == 0 && m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            else if (m_bInRangeToShoot)
                m_nNextCommand = GCOMMAND_FIREBURST;
            else if (m_nAttackTimer <= 0)
                m_nAttackTimer = 2 * CTimer::GetTimeElapsedInMilliseconds();
            break;
        case GCOMMAND_END_LEISURE:
        case GCOMMAND_END_NOW:
            m_nNextCommand = GCOMMAND_END_NOW;
            break;
        case GCOMMAND_FIRE:
        case GCOMMAND_FIREBURST:
        case GCOMMAND_RELOAD:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        default:
            if (m_bInWeaponRange)
                m_nNextCommand = GCOMMAND_AIM;
            break;
        }
    }
    if (m_nLastCommand != GCOMMAND_RELOAD && m_pAnim == NULL &&
        (m_nLastCommand == GCOMMAND_END_NOW || m_nNextCommand == GCOMMAND_END_NOW))
        m_bIsFinished = true;
    if (pPed->IsPlayer())
        pPed->GetWeapon()->Update(pPed);
    const float fSpeedSqr = pPed->m_pMyVehicle->m_vecMoveSpeed.x * pPed->m_pMyVehicle->m_vecMoveSpeed.x +
                            pPed->m_pMyVehicle->m_vecMoveSpeed.y * pPed->m_pMyVehicle->m_vecMoveSpeed.y;
    if (fSpeedSqr > GANG_DRIVEBY_TOO_FAST_SPEED_SQR)
        pPed->Say(CONTEXT_GLOBAL_CAR_DRIVEBY_TOO_FAST, 0, 1.0f, false, false, false);
    else if (fSpeedSqr < GANG_DRIVEBY_BURN_RUBBER_SPEED_SQR)
        pPed->Say(CONTEXT_GLOBAL_CAR_DRIVEBY_BURN_RUBBER, 0, 1.0f, false, false, false);
    return false;
}

// The two abort-range tests and the single END_NOW condition are the original's (it tests m_bReachedAbortRange again
// after the first test fails), which Android's nested form doesn't give. The three side styles fall through into each
// other, each with its own test of m_nRequiredAnim (the original has three `cmp [esi + 24h], edi; jne` to one shared
// side test, with ANIM_STD_NUM in edi), and the side test is two ifs (`== 1`, then `== 3`); Android's text for them is
// 83 to 93 masked instructions off. The DWARF inlines CPed::GetHealth at the ped's health test, and the second
// switch's anims are if/else, as libGTASA's rows have them.
// The original keeps DRIVEBY_FIXED_RHS's own `mov al, 3; jmp` right after the table jump, which needs its jump to be
// the first in the switch end's jump list, ahead of START_FROM_RHS's and the AI_SIDE `nChooseLR == 1` arm's copies,
// with FIXED_LHS's copy merged before it (docs/symptoms/2026-11-14-2316-*, 2026-11-15-2022-*): see #2686.
void CTaskSimpleGangDriveBy::LookForTarget(CPed *pPed)
{
    float GANG_DRIVEBY_RANGE = m_pWeaponInfo->GetWeaponRange();
    CVector vecDelta;
    if (m_pTargetEntity)
        vecDelta = m_pTargetEntity->GetMatrix() * m_vecCoords - pPed->GetPosition();
    else
        vecDelta = m_vecCoords - pPed->GetPosition();
    float fRangeToTarget = vecDelta.Magnitude();
    float fAngleToTarget = CMaths::ATan2(-vecDelta.x, vecDelta.y);
    fAngleToTarget -= pPed->m_pMyVehicle->GetHeading();
    if (fAngleToTarget > PI)
        fAngleToTarget -= TWOPI;
    else if (fAngleToTarget < -PI)
        fAngleToTarget += TWOPI;
    m_bInRangeToShoot = false;
    m_bInWeaponRange = fRangeToTarget < GANG_DRIVEBY_RANGE;
    if (!m_bReachedAbortRange && fRangeToTarget < m_fAbortRange)
        m_bReachedAbortRange = true;
    else if (m_bReachedAbortRange && fRangeToTarget > m_fAbortRange)
    {
        m_nNextCommand = GCOMMAND_END_NOW;
        return;
    }
    if (m_pTargetEntity &&
        ((m_pTargetEntity->GetIsTypePed() && ((CPed *)m_pTargetEntity)->GetHealth() <= 0.0f) ||
         (m_pTargetEntity->GetIsTypeVehicle() && ((CVehicle *)m_pTargetEntity)->m_nHealth <= 0.0f)))
    {
        m_nNextCommand = GCOMMAND_END_NOW;
        return;
    }
    CVector vecTempTarget = vecDelta + pPed->GetPosition();
    if (!LineOfSightClearForAttack(pPed, vecTempTarget))
    {
        m_bInRangeToShoot = false;
        return;
    }
    int8 nChooseSide = -1;
    int8 nChooseLR = 0;
    int8 nChooseFB = 0;
    if (m_nDrivebyStyle != DRIVEBY_FIXED_LHS && m_nDrivebyStyle != DRIVEBY_FIXED_RHS &&
        m_nDrivebyStyle != DRIVEBY_FIXED_FWD && m_nDrivebyStyle != DRIVEBY_FIXED_BAK)
    {
        float fAngle = fAngleToTarget + PI / 4.0f;
        if (fAngle < 0.0f)
            fAngle += TWOPI;
        nChooseSide = (int32)(fAngle / HALFPI);
        if (fAngleToTarget > PI / 12.0f && fAngleToTarget < 11.0f * (PI / 12.0f))
            nChooseLR = -1;
        else if (fAngleToTarget < -(PI / 12.0f) && fAngleToTarget > -11.0f * (PI / 12.0f))
            nChooseLR = 1;
        if (fAngleToTarget < 5.0f * (PI / 12.0f) && fAngleToTarget > -5.0f * (PI / 12.0f))
            nChooseFB = -1;
        else if (fAngleToTarget > 7.0f * (PI / 12.0f) && fAngleToTarget < -7.0f * (PI / 12.0f))
            nChooseFB = 1;
    }
    int8 nChosenFireDirection = -1;
    switch (m_nDrivebyStyle)
    {
    // FAKEMATCH (#2686): FIXED_RHS written ahead of FIXED_LHS, and leaving by a goto to AI_SIDE's break. cl 13's
    // cross-jumper keeps FIXED_RHS's `= 3` copy (the original's 62793c) only when its jump is first in the switch
    // end's list; a copy right after the table jump is deleted as the later jump of a pair, and a direct break always
    // comes behind the threaded groups, so only a jump written at AI_SIDE's join gets there (cfl, c13). Plain breaks
    // in any order, braces, a block local or do/while(0) (inert in cl 13) are 393 bytes off from +32a; a `return`
    // case only works where the switch ends the function, and a second switch follows. libGTASA's rows can't show the
    // fixed cases (clang merged them): #2686 7206765567
    case DRIVEBY_FIXED_RHS:
        nChosenFireDirection = 3;
        goto rhs_join;
    case DRIVEBY_FIXED_LHS:
        nChosenFireDirection = 1;
        break;
    case DRIVEBY_START_FROM_LHS:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            nChosenFireDirection = 1;
            break;
        }
        // falls through: with an anim already chosen all three styles share the side test below
    case DRIVEBY_START_FROM_RHS:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            nChosenFireDirection = 3;
            break;
        }
        // falls through
    case DRIVEBY_AI_SIDE:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            if (nChooseLR == -1)
                nChosenFireDirection = 1;
            else if (nChooseLR == 1)
                nChosenFireDirection = 3;
        }
        else if (nChooseSide == 1)
            nChosenFireDirection = nChooseSide;
        else if (nChooseSide == 3)
            nChosenFireDirection = nChooseSide;
    rhs_join: // FAKEMATCH (#2686)
        break;
    case DRIVEBY_FIXED_FWD:
        nChosenFireDirection = 0;
        break;
    case DRIVEBY_FIXED_BAK:
        nChosenFireDirection = 2;
        break;
    case DRIVEBY_AI_FWD_BAK:
        if (m_nRequiredAnim == ANIM_STD_NUM)
        {
            if (nChooseFB == -1)
                nChosenFireDirection = 0;
            else if (nChooseFB == 1)
                nChosenFireDirection = 2;
        }
        else if (nChooseSide == 0)
            nChosenFireDirection = nChooseSide;
        else if (nChooseSide == 2)
            nChosenFireDirection = nChooseSide;
        break;
    case DRIVEBY_AI_ALL_DIRN:
        nChosenFireDirection = nChooseSide;
        break;
    }
    switch (nChosenFireDirection)
    {
    case 0:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_FWD_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_FWD_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= -PI / 4.0f && fAngleToTarget <= PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    case 1:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_ROOF_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_WINDOW_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= PI / 4.0f && fAngleToTarget <= 3.0f * PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    case 2:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_BAK_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_BAK_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE &&
            (fAngleToTarget >= -3.0f * PI / 4.0f || fAngleToTarget <= 3.0f * PI / 4.0f))
            m_bInRangeToShoot = true;
        break;
    case 3:
        if (m_bSeatRHS)
            m_nRequiredAnim = ANIM_GANGDB_WINDOW_RHS;
        else
            m_nRequiredAnim = ANIM_GANGDB_ROOF_LHS;
        if (fRangeToTarget < GANG_DRIVEBY_RANGE && fAngleToTarget >= -3.0f * PI / 4.0f && fAngleToTarget <= -PI / 4.0f)
            m_bInRangeToShoot = true;
        break;
    }
}

void CTaskSimpleGangDriveBy::PlayerTarget(CPed *pPed)
{
    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        m_bInRangeToShoot = true;
        m_bInWeaponRange = true;
        int8 nChosenFireDirection = -1;
        CVector vecFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            TheCamera.Cams[TheCamera.ActiveCam].Get_TwoPlayer_AimVector(vecFront);
        float fCameraAngle = CMaths::ATan2(-vecFront.x, vecFront.y);
        float fAngle = fCameraAngle - pPed->m_pMyVehicle->GetHeading();
        if (fAngle > PI)
            fAngle -= TWOPI;
        else if (fAngle < -PI)
            fAngle += TWOPI;
        fAngle += PI / 4.0f;
        if (fAngle < 0.0f)
            fAngle += TWOPI;
        nChosenFireDirection = (int32)(fAngle / HALFPI);
        switch (nChosenFireDirection)
        {
        case 0:
            if (m_bSeatRHS)
                m_nRequiredAnim = ANIM_GANGDB_FWD_RHS;
            else
                m_nRequiredAnim = ANIM_GANGDB_FWD_LHS;
            break;
        case 1:
            if (m_bSeatRHS)
                m_nRequiredAnim = ANIM_GANGDB_ROOF_RHS;
            else
                m_nRequiredAnim = ANIM_GANGDB_WINDOW_LHS;
            break;
        case 2:
            if (m_bSeatRHS)
                m_nRequiredAnim = ANIM_GANGDB_BAK_RHS;
            else
                m_nRequiredAnim = ANIM_GANGDB_BAK_LHS;
            break;
        case 3:
            if (m_bSeatRHS)
                m_nRequiredAnim = ANIM_GANGDB_WINDOW_RHS;
            else
                m_nRequiredAnim = ANIM_GANGDB_ROOF_LHS;
            break;
        }
    }
    else
    {
        m_bInRangeToShoot = false;
        m_bInWeaponRange = true;
    }
    if (!CGameLogic::IsCoopGameGoingOn())
        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON_FROMCAR, 0, 0);
    if (pPed->GetPlayerData())
        pPed->GetPlayerData()->m_bFreeAiming = true;
    if (pPed->IsPlayer())
        ((CPlayerPed *)pPed)->GetPlayerInfoForThisPlayerPed()->bCanDoDriveBy = false;
}

bool CTaskSimpleGangDriveBy::ManageAnim(CPed *pPed)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nRequiredAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL)
        pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(m_nRequiredAnimGroup));
    int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
    if (pAnimBlock->m_loaded != true)
    {
        CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        return false;
    }
    if (!m_bAnimsReferenced)
    {
        CAnimManager::AddAnimBlockRef(blockIndex);
        m_bAnimsReferenced = true;
    }
    if (m_nRequiredAnim == ANIM_STD_NUM && m_pAnim == NULL)
        return false;
    if ((m_pAnim == NULL && m_nAttackTimer <= 0 && m_bInWeaponRange) ||
        (m_pAnim && m_pAnim->GetAnimId() != m_nRequiredAnim &&
         (m_nNextCommand == GCOMMAND_AIM || m_nNextCommand == GCOMMAND_FIRE || m_nNextCommand == GCOMMAND_FIREBURST) &&
         m_nLastCommand < GCOMMAND_RELOAD))
    {
        bool bStraightToStart = false;
        if (m_pAnim)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            bStraightToStart = true;
        }
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nRequiredAnimGroup, m_nRequiredAnim, 4.0f);
        m_pAnim->SetDeleteCallback(FinishAnimGangDriveByCB, this);
        if (m_nNextCommand == GCOMMAND_FIREBURST && m_nBurstShots <= 1)
            m_nBurstShots = CGeneral::GetRandomNumberInRange(2, m_pWeaponInfo->m_nAmmo);
        if (bStraightToStart)
        {
            m_pAnim->SetCurrentTime(ANIM_LOOP_START);
            m_pAnim->ClearFlag(ABA_FLAG_ISPLAYING);
            m_nLastCommand = GCOMMAND_AIM;
            m_nNextCommand = GCOMMAND_NONE;
            if (!pPed->IsPlayer())
                m_nAttackTimer = GANG_DRIVEBY_AIM_ATTACK_TIME;
        }
        else
        {
            m_nLastCommand = m_nNextCommand;
            m_nNextCommand = GCOMMAND_NONE;
        }
    }
    if (m_pAnim && m_pAnim->GetBlendAmount() > ATTACK_ANIM_BLENDED_IN && m_pAnim->GetBlendDelta() >= 0.0f)
        return true;
    return false;
}

void CTaskSimpleGangDriveBy::FireGun(CPed *pPed)
{
    CVector vec = m_pWeaponInfo->GetWeaponFireOffset();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
    int32 nBone = RpHAnimIDGetIndex(pHierarchy, pPed->m_aPedFrames[PED_HANDR]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);
    CColModel &colModel = CModelInfo::GetColModel(pPed->m_pMyVehicle->GetModelIndex());
    float fOffset, fSideFrac;
    CVector vecShot, vecOffset;
    vecOffset = vec - pPed->m_pMyVehicle->GetPosition();
    if (pPed->IsPlayer())
    {
        float fRange = ATTACK_CAM_TARGET_RANGE;
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            fRange += (pPed->GetPosition() - TheCamera.Cams[TheCamera.ActiveCam].Source).Magnitude();
        else if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_AIMWEAPON_FROMCAR)
            return;
        CVector vecStart;
        TheCamera.Find3rdPersonCamTargetVector(fRange, vec, vecStart, vecShot);
        vecShot -= vec;
        pPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
    }
    else if (m_pTargetEntity)
        vecShot = m_pTargetEntity->GetMatrix() * m_vecCoords - vec;
    else
        vecShot = m_vecCoords - vec;
    vecShot.Normalise();
    if ((m_pAnim && (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_RHS)) ||
        m_nFakeShootDirn == 1)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMin().x - fOffset - GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim &&
              (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_RHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_LHS)) ||
             m_nFakeShootDirn == 3)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetRight());
        fOffset = colModel.GetBoundBoxMax().x - fOffset + GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetRight());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else if ((m_pAnim &&
              (m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_RHS)) ||
             m_nFakeShootDirn == 2)
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMin().y - fOffset - GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = -DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    else
    {
        fOffset = DotProduct(vecOffset, pPed->m_pMyVehicle->GetMatrix().GetForward());
        fOffset = colModel.GetBoundBoxMax().y - fOffset + GANG_DRIVEBY_SHOT_CLEARANCE;
        fSideFrac = DotProduct(vecShot, pPed->m_pMyVehicle->GetMatrix().GetForward());
        if (fSideFrac > GANG_DRIVEBY_MIN_SHOT_SIDE_FRAC)
        {
            fOffset = fOffset / fSideFrac;
            vecOffset = vec + fOffset * vecShot;
        }
        else
            vecOffset = vec;
    }
    pPed->m_ik.SetFlag(PEDIK_GUN_REACHED_TARGET);
    if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
    {
        CVector tempTargetPos = m_vecCoords;
        if (m_pTargetEntity)
            tempTargetPos = m_pTargetEntity->GetMatrix() * tempTargetPos;
        pPed->GetWeapon()->Fire(pPed, &vec, &vec, m_pTargetEntity, &tempTargetPos, &vecOffset);
    }
    else
        pPed->GetWeapon()->Fire(pPed, &vec, &vec, m_pTargetEntity, NULL, &vecOffset);
    // libGTASA's nDuration (TaskAttack.cpp:8623; Android's `uint16 nDuration = 250;` at this spot) is a static of this
    // function, as its DIE comes ahead of the parameters (#3549): clang folded it, PC reads it (8d2e90)
    static uint16 nDuration = 250;
    pPed->DoGunFlash(nDuration, false);
}

void CTaskSimpleGangDriveBy::AimGun(CPed *pPed)
{
    pPed->m_ik.ClearFlag(PEDIK_USE_ARM);
    CVector vecAimAt(0.0f, 0.0f, 0.0f);
    if (pPed->IsPlayer())
    {
        float fRange = ATTACK_CAM_TARGET_RANGE;
        if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            fRange += (pPed->GetPosition() - TheCamera.Cams[TheCamera.ActiveCam].Source).Magnitude();
        else if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_AIMWEAPON_FROMCAR)
            return;
        CVector vecStart;
        TheCamera.Find3rdPersonCamTargetVector(fRange, pPed->GetPosition() + CVector(0.0f, 0.0f, ATTACK_GUN_HEIGHT),
                                               vecStart,
                                               vecAimAt);
    }
    else if (m_pTargetEntity)
    {
        if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
            vecAimAt = m_pTargetEntity->GetMatrix() * m_vecCoords;
        else if (m_pTargetEntity->GetIsTypePed())
            ((CPed *)m_pTargetEntity)->GetBonePosition(vecAimAt, BONETAG_SPINE1, false);
        else
            vecAimAt = m_pTargetEntity->GetPosition();
    }
    else if (m_vecCoords.x != 0.0f || m_vecCoords.y != 0.0f || m_vecCoords.z != 0.0f)
        vecAimAt = m_vecCoords;
    CVector vecAimFrom(0.0f, 0.0f, 0.0f);
    pPed->GetBonePosition(vecAimFrom, BONETAG_R_UPPERARM, false);
    vecAimFrom.x = pPed->GetPosition().x;
    vecAimFrom.y = pPed->GetPosition().y;
    float desiredYaw = CGeneral::GetRadianAngleBetweenPoints(vecAimAt.x, vecAimAt.y, vecAimFrom.x, vecAimFrom.y);
    float desiredPitch = 0.0f;
    if (pPed->m_pMyVehicle && pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        float xD = vecAimFrom.x - vecAimAt.x;
        float yD = vecAimFrom.y - vecAimAt.y;
        float xyMag = CMaths::Sqrt(xD * xD + yD * yD);
        desiredPitch = CGeneral::GetRadianAngleBetweenPoints(vecAimAt.z, xyMag, vecAimFrom.z, 0.0f);
        // libGTASA's rows and fSideAngle's location list: the angle on 8679 (its subtraction at 33, `\t\t\tfloat
        // fSideAngle = desiredYaw - `), Sin inlined at 8680, the lean product at 8682 (`*` at 30, the lean at 76), the
        // angle again at 8684 (27) and Cos at 8685; fSideAngle holds both differences (from 4e5b94 and 4e5bd0) and the
        // cosine (D10, the multiply's s20 at 8686). The DWARF has no other local in the block.
        float fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Sin(fSideAngle);
        desiredPitch += fSideAngle * ((CBike *)pPed->m_pMyVehicle)->RideAnimData.m_fLeanAngle;
        fSideAngle = desiredYaw - pPed->m_pMyVehicle->GetHeading();
        fSideAngle = CMaths::Cos(fSideAngle);
        desiredPitch += fSideAngle * CMaths::ASin(MIN(1.0f, MAX(-1.0f, pPed->m_pMyVehicle->GetMatrix().GetForward().z)));
    }
    bool bApplyPitchToRoll = false;
    if (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_RHS)
    {
        desiredYaw -= HALFPI;
        desiredPitch *= -1.0f;
        bApplyPitchToRoll = true;
    }
    else if (m_pAnim->GetAnimId() == ANIM_GANGDB_WINDOW_RHS || m_pAnim->GetAnimId() == ANIM_GANGDB_ROOF_LHS)
    {
        desiredYaw += HALFPI;
        bApplyPitchToRoll = true;
    }
    else if (m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_LHS || m_pAnim->GetAnimId() == ANIM_GANGDB_BAK_RHS)
    {
        desiredYaw -= PI;
        desiredPitch *= -1.0f;
    }
    pPed->m_ik.PointGunInDirection(desiredYaw, desiredPitch, bApplyPitchToRoll, -1.0f);
}

bool CTaskSimpleGangDriveBy::LineOfSightClearForAttack(CPed *pPed, CVector &vecTarget)
{
    if (CTimer::HasPassedOrUnset(m_nLOSCheckTime))  // PC: now > m_nLOSCheckTime (#4427, wrapA; the fight's note above)
    {
        m_nLOSBlocked = false;
        if (m_pTargetEntity)
        {
            CVector vecGunPos = pPed->GetPosition() + CVector(0.0f, 0.0f, GANG_DRIVEBY_LOS_GUN_HEIGHT);
            CWorld::pIgnoreEntity = m_pTargetEntity;
            if (!CWorld::GetIsLineOfSightClear(vecGunPos, vecTarget, true, false, false, false, false, true, false))
                m_nLOSBlocked = true;
            CWorld::pIgnoreEntity = NULL;
        }
        m_nLOSCheckTime =
            CTimer::GetTimeInMilliseconds() + GANG_DRIVEBY_LOS_CHECK_TIME +
                CGeneral::GetRandomNumberInRange(-GANG_DRIVEBY_LOS_CHECK_JITTER, GANG_DRIVEBY_LOS_CHECK_JITTER);
    }
    return !m_nLOSBlocked;
}

void CTaskSimpleGangDriveBy::FinishAnimGangDriveByCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleGangDriveBy *pTaskDriveBy = (CTaskSimpleGangDriveBy *)pData;
    if (pTaskDriveBy->m_pAnim == pAnim)
        pTaskDriveBy->m_pAnim = NULL;
}

CTaskComplexDestroyCar::CTaskComplexDestroyCar(CVehicle *pTargetVehicle, uint32 nDuckingConditions, uint32 nTimeToDuck,
                                               uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCar::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

CTaskComplexDestroyCar::~CTaskComplexDestroyCar()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

CTask *CTaskComplexDestroyCar::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR:
        if (pPed->GetWeapon()->IsTypeMelee())
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE, NULL);
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee())
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE, NULL);
        else
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
    case CTaskTypes::TASK_SIMPLE_BE_HIT:
        p = CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
        break;
    }
    return p;
}

CTask *CTaskComplexDestroyCar::CreateFirstSubTask(CPed *pPed)
{
    m_bNewTarget = false;
    CTask *pFirstSubTask;
    float fDistanceToTarget;  // unused: the DWARF has it with no location
    if (m_pTargetVehicle == NULL)
        return CreateSubTask(CTaskTypes::TASK_FINISHED, NULL);
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    else if (pPed->m_WeaponSlots[pPed->m_nCurrentWeapon].IsTypeMelee())
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE, NULL);
    else
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED, NULL);
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCar::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        pSubTask = new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
        pSubTask = new CTaskComplexDestroyCarMelee(m_pTargetVehicle);
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
        pSubTask = new CTaskComplexDestroyCarArmed(m_pTargetVehicle, m_nDuckingConditions, m_nTimeToDuck,
                                                   m_nPercentageDuckChance);
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3418). Android has
    // no default, but spliced into Android's file under r15c it gives libGTASA's code, location lists and rows (its
    // store has no row of its own), so libGTASA can't tell; without it cl lowers the switch to a sub chain
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexDestroyCar::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubTask;
    if (m_pTargetVehicle == NULL || m_pTargetVehicle->m_nHealth <= 0.0f)
        return NULL;
    CTaskTypes::eTaskType newTaskType = CTaskTypes::TASK_NONE;
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE:
        if (!pPed->GetWeapon()->IsTypeMelee())
            newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED;
        break;
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR_ARMED:
        if (pPed->GetWeapon()->GetWeaponAmmoTotal() == 0 && !pPed->IsPlayer())
        {
            int i;
            for (i = 0; i < NUM_WEAPON_SLOTS; i++)  // every weapon slot (CPed::m_WeaponSlots)
            {
                if (pPed->m_WeaponSlots[i].m_nAmmoTotal > 0)
                {
                    pPed->SetCurrentWeapon(i);
                    break;
                }
            }
            if (i == 13)
            {
                pPed->SetCurrentWeapon(0);
                newTaskType = CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE;
            }
        }
        break;
    }
    if (newTaskType != CTaskTypes::TASK_NONE && m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
    {
        pNewSubTask = CreateSubTask(newTaskType, pPed);
        return pNewSubTask;
    }
    return m_pSubTask;
}

CTaskComplexDestroyCarMelee::CTaskComplexDestroyCarMelee(CVehicle *pTargetVehicle)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fAttackRange(0.0f),
      m_fArriveRange(0.0f),
      m_nLastAttackTime(0),
      m_bAbortAtLeisure(false),
      m_bNewTarget(false),
      m_pauseTimer(-1)
{
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexDestroyCarMelee::~CTaskComplexDestroyCarMelee()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCarMelee::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_IMMEDIATE, pEvent);
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        // don't stop for the target car bumping into the ped, unless it's moving slowly towards it
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_VEHICLE_COLLISION)
        {
            CEventVehicleCollision *pEventVehCol = (CEventVehicleCollision *)pEvent;
            if (m_pTargetVehicle && pEventVehCol->GetVehicle() == m_pTargetVehicle)
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #4010).
                // libGTASA's minSpeed is a function-local static of 0.15 (DIE order, Android's
                // text), read as `minSpeed * minSpeed`, which gives other bytes (rvn, 2026-11-21); PC reads a copy of
                // 0.0225 of this unit's own (86d9c0), which a static of the square gives
                static const float minSpeedSqr = 0.15f * 0.15f;
                CVector moveSpeed = m_pTargetVehicle->m_vecMoveSpeed;
                float m2 = moveSpeed.MagnitudeSqr();
                if (m2 == 0.0f)
                    return false;
                if (m2 < minSpeedSqr)
                {
                    moveSpeed.Normalise();
                    CVector vDiff = pPed->GetPosition() - m_pTargetVehicle->GetPosition();
                    if (DotProduct(moveSpeed, vDiff) > 0.0f)
                        return false;
                }
            }
        }
        // nor for walking into it
        if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_POTENTIAL_WALK_INTO_VEHICLE)
        {
            CEventPotentialWalkIntoVehicle *pEventPotVehCol = (CEventPotentialWalkIntoVehicle *)pEvent;
            if (m_pTargetVehicle && pEventPotVehCol->GetThreatVehicle() == m_pTargetVehicle)
                return false;
        }
        return m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, pEvent);
    }
    else
    {
        m_bAbortAtLeisure = true;
        return false;
    }
}

CTask *CTaskComplexDestroyCarMelee::CreateFirstSubTask(CPed *pPed)
{
    CTask *pFirstSubTask;
    m_bNewTarget = false;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD);
    CalculateSearchPositionAndRanges(pPed);
    if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() > m_fArriveRange * m_fArriveRange)
    {
        if (!pPed->m_nPedFlags.bStayInSamePlace)
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }
    else
    {
        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(m_vecTargetPos.x, m_vecTargetPos.y,
                                                                        pPed->GetPosition().x, pPed->GetPosition().y);
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCarMelee::CreateNextSubTask(CPed *pPed)
{
    CTask *p = NULL;
    if (m_bAbortAtLeisure)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else if (m_pauseTimer != -1 && CTimer::GetTimeInMilliseconds() - m_pauseTimer > ATTACK_MELEE_GIVE_UP_TIME)
            p = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);  // paused 3 s: finish
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        CalculateSearchPositionAndRanges(pPed);
        if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() < m_fAttackRange * m_fAttackRange)
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        else if (!pPed->m_nPedFlags.bStayInSamePlace)
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
        break;
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    }
    return p;
}

CTask *CTaskComplexDestroyCarMelee::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubtask = m_pSubTask;
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetVehicle->m_nHealth <= 0.0f)
        pNewSubtask = NULL;
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
            CalculateSearchPositionAndRanges(pPed);
            if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).Magnitude() > m_fAttackRange +
                DESTROY_CAR_MELEE_RESEEK_MARGIN)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
            else
                ((CTaskSimpleFightingControl *)m_pSubTask)->SetAttackOffset(m_fAttackAngle, m_fAttackRange);
            break;
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
            CalculateSearchPositionAndRanges(pPed);
            if ((m_pTargetVehicle->GetPosition() - pPed->GetPosition()).MagnitudeSqr() <
                m_fAttackRange * m_fAttackRange)
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_FIGHT_CTRL, pPed);
            break;
        }
    }
    return pNewSubtask;
}

void CTaskComplexDestroyCarMelee::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_vecTargetPos = m_pTargetVehicle->GetPosition();
    CVector vecToTarget = pPed->GetPosition() - m_vecTargetPos;
    m_fAttackRange = CModelInfo::GetColModel(m_pTargetVehicle->GetModelIndex()).GetBoundRadius() +
        DESTROY_CAR_MELEE_RANGE_MARGIN;
    m_fArriveRange = m_fAttackRange;
    m_fAttackAngle = CMaths::ATan2(vecToTarget.x, -vecToTarget.y);
}

CTask *CTaskComplexDestroyCarMelee::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_FIGHT_CTRL:
        m_pauseTimer = -1;
        pSubTask = new CTaskSimpleFightingControl(m_pTargetVehicle, m_fAttackAngle, m_fAttackRange);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
    {
        {
            CTaskSimpleStandStill task(0, false, false, 8.0f);
            task.ProcessPed(pPed);
        }
        if (m_pauseTimer == -1)
            m_pauseTimer = CTimer::GetTimeInMilliseconds();
        pSubTask = new CTaskSimplePause(ATTACK_PAUSE_TIME);
        break;
    }
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        m_pauseTimer = -1;
        pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, m_vecTargetPos, DESTROY_CAR_MELEE_TARGET_RADIUS,
                                                          DESTROY_CAR_MELEE_SLOW_DOWN_DIST, false, false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        m_pauseTimer = -1;
        pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetVehicle, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, TTaskComplexSeekEntityStandard::ms_fTargetRadius,
                                                      TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                      TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                      true, true);
        break;
    case CTaskTypes::TASK_FINISHED:
        m_pauseTimer = -1;
        pSubTask = NULL;
        break;
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3418). Android has
    // no default, but spliced into Android's file under r15c it gives libGTASA's code, location lists and rows (its
    // store has no row of its own), so libGTASA can't tell; without it cl lowers the switch to a sub chain
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTaskComplexDestroyCarArmed::CTaskComplexDestroyCarArmed(CVehicle *pTargetVehicle, uint32 nDuckingConditions,
                                                         uint32 nTimeToDuck, uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_pTargetVehicle(pTargetVehicle),
      m_vecAttackerPos(0.0f, 0.0f, 0.0f),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_vecToTarget(0.0f, 0.0f, 0.0f),
      m_fAttackRange(0.0f),
      m_nShootTimer(0),
      m_fArriveRange(0.0f),
      m_nLastAttackTime(0),
      m_fDistanceToTarget(0.0f),
      m_fDistanceToAttackPoint(0.0f),
      m_bUsingAttackPoint(false),
      m_nAttackPointIndex(-1),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
    // A memory-safety fix of PC's own code (#4427, found by the sanitizer run): PC registers the argument's
    // address, a stack slot that's dead once the constructor returns, so deleting the car later writes NULL into
    // whatever then uses that slot, and the member is left pointing at the deleted car. Register the member, as
    // Android does (and as CTaskComplexDestroyCarMelee does)
    if (m_pTargetVehicle)
        REGREF(m_pTargetVehicle, (CEntity **)&m_pTargetVehicle);
}

CTaskComplexDestroyCarArmed::~CTaskComplexDestroyCarArmed()
{
    if (m_pTargetVehicle)
        m_pTargetVehicle->CleanUpOldReference((CEntity **)&m_pTargetVehicle);
}

bool CTaskComplexDestroyCarArmed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_URGENT || iPriority == ABORT_PRIORITY_IMMEDIATE)
        return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
    return false;
}

// TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL and TASK_COMPLEX_SEEK_ENTITY each have their own copy of the body: sharing
// one moved the ped, the weapon slot and the vector temporary to other registers through the function.
CTask *CTaskComplexDestroyCarArmed::CreateNextSubTask(CPed *pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    CTask *p = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    case CTaskTypes::TASK_SIMPLE_THROW_CTRL:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
            p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            CalculateSearchPositionAndRanges(pPed);
            p = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
        {
            CWeaponInfo *pWeaponInfo =
                CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
            // staying put: shoot when the car is in range, else keep waiting
            CVector vecToTarget = m_pTargetVehicle->GetPosition() - pPed->GetPosition();
            if (vecToTarget.MagnitudeSqr() < pWeaponInfo->GetTargetRange() * pWeaponInfo->GetTargetRange())
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            else
                p = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
        }
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        p = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
        break;
    case CTaskTypes::TASK_FINISHED:
        p = NULL;
        break;
    }
    return p;
}

void CTaskComplexDestroyCarArmed::CalculateSearchPositionAndRanges(CPed *pPed)
{
    m_vecAttackerPos = pPed->GetPosition();
    m_vecTargetPos = m_pTargetVehicle->GetPosition();
    m_vecToTarget = m_vecTargetPos - m_vecAttackerPos;
    m_fDistanceToTarget = m_vecToTarget.Magnitude();
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    m_fAttackRange = pWeaponInfo->GetWeaponRange() * 0.5f;
    m_fArriveRange = MAX(DESTROY_CAR_ARMED_MIN_ARRIVE_RANGE, m_fAttackRange * DESTROY_CAR_ARMED_ARRIVE_RANGE_FRAC);
    m_fAttackRange *= DESTROY_CAR_ARMED_ATTACK_RANGE_MULT;
}

CTask *CTaskComplexDestroyCarArmed::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    m_bNewTarget = false;
    CTask *pFirstSubTask;
    CPlayerPed *pPlayerPed;  // unused: the DWARF has it with no location
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
    CalculateSearchPositionAndRanges(pPed);
    if (m_fDistanceToTarget > m_fArriveRange)
    {
        if (!pPed->m_nPedFlags.bStayInSamePlace)
        {
            if (m_bUsingAttackPoint)
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL, pPed);
            else
                pFirstSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        }
        else
            pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_PAUSE, pPed);
    }
    else
    {
        pPed->m_fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(m_vecTargetPos.x, m_vecTargetPos.y,
                                                                        m_vecAttackerPos.x, m_vecAttackerPos.y);
        pFirstSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
    }
    return pFirstSubTask;
}

CTask *CTaskComplexDestroyCarArmed::CreateSubTask(int iSubTaskType, CPed *pPed)
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_SIMPLE_GUN_CTRL:
    {
        CWeaponInfo *pWeaponInfo =
            CWeaponInfo::GetWeaponInfo(pPed->GetWeapon()->GetWeaponType(), pPed->GetWeaponSkill());
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_THROW))
            pSubTask = new CTaskSimpleThrowControl(m_pTargetVehicle, NULL);
        else
            pSubTask = new CTaskSimpleGunControl(m_pTargetVehicle, NULL, NULL, FTASK_FIRE_RANDOM_BURSTS,
                                                 ATTACK_BURST_LENGTH, DESTROY_CAR_ARMED_FIRE_TIME);
        break;
    }
    case CTaskTypes::TASK_SIMPLE_PAUSE:
        pSubTask = new CTaskSimplePause(ATTACK_PAUSE_TIME);
        break;
    case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
        pSubTask = new CTaskComplexGoToPointAndStandStill(PEDMOVE_RUN, m_vecTargetPos,
                                                          CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                                          CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false,
                                                          false);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        pSubTask = new TTaskComplexSeekEntityStandard(m_pTargetVehicle, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, TTaskComplexSeekEntityStandard::ms_fTargetRadius,
                                                      TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                      TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                      true, true);
        break;
    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3418). Android has
    // no default, but spliced into Android's file under r15c it gives libGTASA's code, location lists and rows (its
    // store has no row of its own), so libGTASA can't tell; without it cl lowers the switch to a sub chain
    default:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CTask *CTaskComplexDestroyCarArmed::ControlSubTask(CPed *pPed)
{
    if (m_pTargetVehicle == NULL)
        return NULL;
    CTask *pNewSubtask = m_pSubTask;
    if (m_bNewTarget)
        return CreateFirstSubTask(pPed);
    if (m_pTargetVehicle->m_nHealth <= 0.0f)
        pNewSubtask = NULL;
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_GO_TO_POINT_AND_STAND_STILL:
            CalculateSearchPositionAndRanges(pPed);
            if (m_fDistanceToTarget < m_fDistanceToAttackPoint || m_fDistanceToTarget < m_fAttackRange ||
                pPed->m_nPedFlags.bStayInSamePlace)
            {
                pPed->SetMoveState(PEDMOVE_STILL);
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
            CalculateSearchPositionAndRanges(pPed);
            if (m_fDistanceToTarget < m_fAttackRange || pPed->m_nPedFlags.bStayInSamePlace)
            {
                pPed->SetMoveState(PEDMOVE_STILL);
                pNewSubtask = CreateSubTask(CTaskTypes::TASK_SIMPLE_GUN_CTRL, pPed);
            }
            break;
        }
    }
    return pNewSubtask;
}

CTaskComplexRoadRage::CTaskComplexRoadRage(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexRoadRage::~CTaskComplexRoadRage()
{
    if (m_pTargetPed)
        CLEAN_UP_REFERENCE(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

bool CTaskComplexRoadRage::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskComplexRoadRage::CreateFirstSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL)
        return NULL;
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle && m_pTargetPed->GetPedType() != PEDTYPE_COP)
    {
        if (pPed->m_nPedType >= PEDTYPE_GANG1 && pPed->m_nPedType <= PEDTYPE_GANG10)
        {
            pPed->GiveDelayedWeapon(WEAPONTYPE_PISTOL, ROAD_RAGE_PISTOL_AMMO);
            pPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }
        else
        {
            int32 rand = CGeneral::GetRandomNumberInRange(0, 100);
            if (rand < ROAD_RAGE_MELEE_WEAPON_CHANCE)
            {
                eWeaponType weaponType;
                rand = CGeneral::GetRandomNumberInRange(0, 100);
                if (rand <= ROAD_RAGE_BAT_ROLL)
                    weaponType = WEAPONTYPE_BASEBALLBAT;
                else if (rand <= ROAD_RAGE_GOLFCLUB_ROLL)
                    weaponType = WEAPONTYPE_GOLFCLUB;
                else
                    weaponType = WEAPONTYPE_SHOVEL;
                pPed->GiveDelayedWeapon(weaponType, 1);
                pPed->SetCurrentWeapon(weaponType);
            }
        }
        g_InterestingEvents.Add(CInterestingEvents::ERoadRage, pPed);
        if (!m_pTargetPed->m_nPedFlags.bInVehicle)
            return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_LEAVE_CAR, pPed);
    }
    return NULL;
}

CTask *CTaskComplexRoadRage::CreateNextSubTask(CPed *pPed)
{
    CTask *pNewSubTask = NULL;
    if (m_pTargetPed == NULL)
        return NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_SHAKE_FIST:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_SEEK_ENTITY, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle &&
            pPed->GetWeapon() && pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_DESTROY_CAR, pPed);
        else
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_SHAKE_FIST, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        if (!pPed->m_nPedFlags.bInVehicle)
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY, pPed);
        else
            pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        if (pPed->m_pMyVehicle)
        {
            pPed->m_pMyVehicle->AutoPilot.Mission = CAutoPilot::MISSION_CRUISE;
            pPed->m_pMyVehicle->AutoPilot.CruiseSpeed = ROAD_RAGE_CRUISE_SPEED;
        }
        pNewSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    }
    return pNewSubTask;
}

CTask *CTaskComplexRoadRage::ControlSubTask(CPed *pPed)
{
    CTask *pNewSubTask = m_pSubTask;
    if (m_pTargetPed == NULL)
    {
        m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_LEISURE, NULL);
    }
    else
    {
        switch (m_pSubTask->GetTaskType())
        {
        case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
            // too far from the target on foot: go back to the car
            if (pPed->m_pMyVehicle)
            {
                CVector targetDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
                float targetDist = targetDir.MagnitudeSqr();
                if (targetDist > ROAD_RAGE_MAX_TARGET_DIST * ROAD_RAGE_MAX_TARGET_DIST)
                    pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
            }
            break;
        case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
            if (!m_pTargetPed->m_nPedFlags.bInVehicle)
                pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
            else if (pPed->m_pMyVehicle)
            {
                CVector targetDir = m_pTargetPed->GetPosition() - pPed->GetPosition();
                float targetDist = targetDir.MagnitudeSqr();
                if (targetDist > ROAD_RAGE_MAX_TARGET_DIST * ROAD_RAGE_MAX_TARGET_DIST)
                    pNewSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER, pPed);
            }
            break;
        }
    }
    return pNewSubTask;
}

CTask *CTaskComplexRoadRage::CreateSubTask(int iSubTaskType, CPed *pPed) const
{
    if (m_pTargetPed == NULL)
        return NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        return new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                             CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    case CTaskTypes::TASK_COMPLEX_LEAVE_CAR:
        return new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false);
    case CTaskTypes::TASK_COMPLEX_TURN_TO_FACE_ENTITY:
        return new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                       CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
    case CTaskTypes::TASK_SIMPLE_SHAKE_FIST:
        return new CTaskSimpleShakeFist();
    case CTaskTypes::TASK_COMPLEX_SEEK_ENTITY:
        if (m_pTargetPed->m_pMyVehicle)
        {
            float inflictorRadius =
                CModelInfo::GetColModel(m_pTargetPed->m_pMyVehicle->GetModelIndex()).GetBoundRadius();
            // Android passes 2.0f twice here; the original reads the template's constants
            return new TTaskComplexSeekEntityStandard(m_pTargetPed->m_pMyVehicle, ROAD_RAGE_SEEK_TIME,
                                                      ATTACK_SEEK_PERIOD, inflictorRadius + 1.0f,
                                                      TTaskComplexSeekEntityStandard::ms_fSlowDownDistance,
                                                      TTaskComplexSeekEntityStandard::ms_fFollowNodeThresholdHeightChange,
                                                      true, true);
        }
        return new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                             CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    case CTaskTypes::TASK_COMPLEX_DESTROY_CAR:
        if (m_pTargetPed->m_pMyVehicle)
            return new CTaskComplexDestroyCar(m_pTargetPed->m_pMyVehicle, 0, 0, 0);
        return new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                             CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    case CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER:
        return new CTaskComplexEnterCarAsDriver(pPed->m_pMyVehicle);
    case CTaskTypes::TASK_FINISHED:
        return NULL;
    }
    return NULL;
}

CTaskComplexKillAllThreats::CTaskComplexKillAllThreats(const uint32 nDuckingConditions, const uint32 nTimeToDuck,
                                                       const uint32 nPercentageDuckChance)
    : CTaskComplex(),
      m_nDuckingConditions(nDuckingConditions),
      m_nTimeToDuck(nTimeToDuck),
      m_nPercentageDuckChance(nPercentageDuckChance)
{
}

CTaskComplexKillAllThreats::~CTaskComplexKillAllThreats()
{
}

CTask *CTaskComplexKillAllThreats::CreateNextSubTask(CPed *pPed)
{
    // the original has the stand-still case (CreateFirstSubTask's fallback) and sets NULL in each branch
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        pNextSubTask = NULL;
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
    {
        CPed *pThreatPed = GetNextThreatPed(*pPed);
        if (pThreatPed)
            pNextSubTask =
                new CTaskComplexKillPedOnFoot(pThreatPed, -1, m_nDuckingConditions, m_nTimeToDuck,
                                              m_nPercentageDuckChance, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        else
            pNextSubTask = NULL;
        break;
    }
    }
    return pNextSubTask;
}

CTask *CTaskComplexKillAllThreats::CreateFirstSubTask(CPed *pPed)
{
    CPed *pThreatPed = GetNextThreatPed(*pPed);
    if (pThreatPed)
        return new CTaskComplexKillPedOnFoot(pThreatPed, -1, m_nDuckingConditions, m_nTimeToDuck,
                                             m_nPercentageDuckChance, CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
    return new CTaskSimpleStandStill(0, false, false, 8.0f);
}

CPed *CTaskComplexKillAllThreats::GetNextThreatPed(CPed &ped) const
{
    CPedIntelligence *pPedIntelligence = ped.GetPedIntelligence();
    CEntity **ppNearbyPeds = pPedIntelligence->GetNearbyPeds();
    const int iMaxNumPeds = 16;
    CPed *pThreatPed = NULL;
    int iThreatPedAcquaintanceType;
    CPedAcquaintanceScanner scanner(true, false, false);
    scanner.FindClosestAcquaintance(ped, ACQUAINTANCE_TYPE_PED_HATE, ppNearbyPeds, iMaxNumPeds, pThreatPed,
                                    iThreatPedAcquaintanceType);
    return pThreatPed;
}

CTask *CTaskComplexKillAllThreats::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTaskComplexKillPedGroupOnFoot::CTaskComplexKillPedGroupOnFoot(const int iGroupID, CPed *pStartPed)
    : CTaskComplex(),
      m_iGroupID(iGroupID),
      m_pCurrentPed(pStartPed)
{
    if (m_pCurrentPed)
        REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
}

CTaskComplexKillPedGroupOnFoot::~CTaskComplexKillPedGroupOnFoot()
{
    if (m_pCurrentPed)
        CLEAN_UP_REFERENCE(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateNextSubTask(CPed *pPed)
{
    if (m_pCurrentPed)
    {
        CLEAN_UP_REFERENCE(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
        m_pCurrentPed = NULL;
    }
    CTask *pNextSubTask = NULL;
    switch (m_pSubTask->GetTaskType())
    {
    case CTaskTypes::TASK_NONE:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        pNextSubTask = CreateSubTask(CTaskTypes::TASK_FINISHED, pPed);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        // the target died: go for the group's next nearest living member, or look about when none is left
        m_pCurrentPed = ComputeNearestLivingGroupPed(*pPed, false);
        if (m_pCurrentPed == NULL)
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_SIMPLE_LOOK_ABOUT, pPed);
        else
        {
            REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
            pNextSubTask = CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
        }
        break;
    }
    return pNextSubTask;
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateFirstSubTask(CPed *pPed)
{
    if (m_pCurrentPed == NULL)
    {
        m_pCurrentPed = ComputeNearestLivingGroupPed(*pPed, false);
        if (m_pCurrentPed == NULL)
            return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
        REGREF(m_pCurrentPed, (CEntity **)&m_pCurrentPed);
        return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
    }
    if (CPedGroups::AreInSameGroup(pPed, m_pCurrentPed))
        return CreateSubTask(CTaskTypes::TASK_NONE, pPed);
    return CreateSubTask(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT, pPed);
}

CTask *CTaskComplexKillPedGroupOnFoot::ControlSubTask(CPed *pPed)
{
    return m_pSubTask;
}

CTask *CTaskComplexKillPedGroupOnFoot::CreateSubTask(const int iSubTaskType, CPed *pPed) const
{
    CTask *pSubTask = NULL;
    switch (iSubTaskType)
    {
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        pSubTask = new CTaskComplexKillPedOnFoot(m_pCurrentPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                 CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_SIMPLE_LOOK_ABOUT:
        pSubTask = new CTaskSimpleLookAbout(CGeneral::GetRandomNumberInRange(KILL_PED_GROUP_LOOK_ABOUT_MIN_TIME,
                                                                             KILL_PED_GROUP_LOOK_ABOUT_MAX_TIME));
        break;
    case CTaskTypes::TASK_NONE:
        pSubTask = new CTaskSimpleNone();
        break;
    case CTaskTypes::TASK_FINISHED:
        pSubTask = NULL;
        break;
    }
    return pSubTask;
}

CPed *CTaskComplexKillPedGroupOnFoot::ComputeNearestLivingGroupPed(const CPed &ped, const bool bFlag) const
{
    CPedGroup &group = CPedGroups::ms_groups[m_iGroupID];
    const CPedGroupMembership &membership = *group.GetGroupMembership();
    CEntity *pLeaderTargetEntity = NULL;
    if (!bFlag)
    {
        CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(&ped);
        if (pPedGroup)
        {
            CPed *pLeader = pPedGroup->GetGroupMembership()->GetLeader();
            if (pLeader && pLeader != &ped)
            {
                pLeaderTargetEntity = pLeader->GetWeaponLockOnTarget();
                if (pLeaderTargetEntity == NULL || !pLeaderTargetEntity->GetIsTypePed())
                    pLeaderTargetEntity = ComputeNearestLivingGroupPed(*pLeader, true);
            }
        }
    }
    CPed *pNearestLiving = NULL;
    float fMinDist2 = FLT_MAX;
    int i;
    for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
    {
        CPed *pMember = membership.GetMember(i);
        if (pMember && pMember != pLeaderTargetEntity && pMember->IsAlive() && pMember->m_nHealth > 0.0f &&
            pMember != &ped && !CPedGroups::AreInSameGroup(pMember, &ped))
        {
            CVector vDiff;
            vDiff.FromSubtract(pMember->GetPosition(), ped.GetPosition());
            const float fDist2 = vDiff.MagnitudeSqr();
            if (fDist2 < fMinDist2)
            {
                bool bCanPursue = true;
                if (pMember->IsPlayer() && pMember->GetPlayerWanted()->m_nCopsInPursuit > 0)
                    bCanPursue = ped.GetPedType() == PEDTYPE_COP || ped.GetCharCreatedBy() != RANDOM_CHAR;
                if (bCanPursue)
                {
                    fMinDist2 = fDist2;
                    pNearestLiving = pMember;
                }
            }
        }
    }
    if (pNearestLiving)
        pLeaderTargetEntity = pNearestLiving;
    return (CPed *)pLeaderTargetEntity;
}

CTaskSimpleStealthKill::CTaskSimpleStealthKill(bool bAttacker, CPed *pPed, AssocGroupId nAnimGroup)
    : CTaskSimple(),
      m_bAttacker(bAttacker),
      m_pOtherPed(pPed),
      m_nAnimGroup(nAnimGroup),
      m_bIsFinished(false),
      m_bAnimAdded(false),
      m_pAnim(NULL),
      m_nWaitForAnimCounter(0)
{
    if (m_pOtherPed)
        REGREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
}

CTaskSimpleStealthKill::~CTaskSimpleStealthKill()
{
    TIDYREF(m_pOtherPed, (CEntity **)&m_pOtherPed);
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

bool CTaskSimpleStealthKill::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-ANIM_INSTANT_BLEND_DELTA);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        m_bIsFinished = true;
        return true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT && !m_bAttacker && m_pAnim &&
             m_pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2 && pEvent &&
             pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE &&
             ((CEventDamage *)pEvent)->GetInflictor() == m_pOtherPed)
    {
        m_bIsFinished = true;
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
        m_pAnim = NULL;
        return true;
    }
    return false;
}

// The body after the anim tests is one block under `if (m_pAnim || !m_bAnimAdded)`, as the original's DWARF has it
// (vecDelta is declared in a lexical block, and line 10260's columns are the `||` and m_bAnimAdded), not an early
// `return false`: that puts the shared `return true` at the end and saves edi after the first test, as the original
// does.
bool CTaskSimpleStealthKill::ProcessPed(CPed *pPed)
{
    if (m_bIsFinished || m_pOtherPed == NULL)
        return true;
    if (m_pAnim == NULL)
    {
        if (!m_bAttacker)
            pPed->SetPedState(PED_DIE_BY_STEALTH);
        ManageAnim(pPed);
    }
    if (m_pAnim || !m_bAnimAdded)
    {
        pPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
        CVector vecDelta = m_pOtherPed->GetPosition() - pPed->GetPosition();
        if (m_bAttacker)
        {
            // the attacker closes in to STEALTH_KILL_RANGE_OFFSET from the victim
            float fDist = vecDelta.Magnitude() - STEALTH_KILL_RANGE_OFFSET;
            if (CMaths::Abs(fDist) > STEALTH_KILL_RANGE_ERROR)
            {
                float fMove = CTimer::GetTimeStep() * STEALTH_KILL_RANGE_MOVERATE;
                if (fDist > fMove)
                    fDist = fMove;
                pPed->m_extractedVelocity.x = 0.0f;
                pPed->m_extractedVelocity.y = fDist;
            }
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
        else if (m_pAnim == NULL || m_pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART1)
        {
            // the victim turns its back on the attacker
            vecDelta *= -1.0f;
            pPed->m_fDesiredHeading = CMaths::ATan2(-vecDelta.x, vecDelta.y);
        }
    }
    return false;
}

void CTaskSimpleStealthKill::ManageAnim(CPed *pPed)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(m_nAnimGroup)->GetAnimBlock();
    if (pAnimBlock == NULL || !pAnimBlock->m_loaded)
    {
        m_nWaitForAnimCounter += CTimer::GetTimeElapsedInMilliseconds();
        if (m_nWaitForAnimCounter > STEALTH_KILL_ANIM_WAIT_TIME)  // give up after 10 s without the anim block
            m_bIsFinished = true;
        return;
    }
    if (m_bAttacker)
        m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_ATTACK, 8.0f);
    else if (!m_bAnimAdded)
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART1, 8.0f);
    else
    {
        m_pAnim =
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f);
        CPedDamageResponseCalculator damageResponseCalculator(
            m_pOtherPed, CPedDamageResponseCalculator::ms_fStealthKillDamage, m_pOtherPed->GetWeapon()->GetWeaponType(),
            PED_SPHERE_CHEST, false);
        CEventDamage event(m_pOtherPed, CTimer::GetTimeInMilliseconds(), m_pOtherPed->GetWeapon()->GetWeaponType(),
                           PED_SPHERE_CHEST, 0, false, pPed->m_nPedFlags.bInVehicle);
        if (event.AffectsPed(pPed))
        {
            damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            event.SetAnimInfo(m_nAnimGroup, ANIM_STEALTH_HIT_PART2, 8.0f, 1.0f);
            event.SetAnimAdded();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }
    m_pAnim->SetFinishCallback(FinishAnimStealthKillCB, this);
    m_bAnimAdded = true;
}

void CTaskSimpleStealthKill::FinishAnimStealthKillCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskSimpleStealthKill *pTask = (CTaskSimpleStealthKill *)pData;
    if (pAnim->GetAnimId() == ANIM_STEALTH_ATTACK || pAnim->GetAnimId() == ANIM_STEALTH_HIT_PART2)
        pTask->m_bIsFinished = true;
    pTask->m_pAnim = NULL;
}

CTaskComplexKillPedFromBoat::CTaskComplexKillPedFromBoat(CPed *pTargetPed)
    : CTaskComplex(),
      m_pTargetPed(pTargetPed)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexKillPedFromBoat::~CTaskComplexKillPedFromBoat()
{
    if (m_pTargetPed)
        CLEAN_UP_REFERENCE(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTask *CTaskComplexKillPedFromBoat::CreateNextSubTask(CPed *pPed)
{
    return new CTaskSimpleStandStill(0, true, false, 8.0f);
}

CTask *CTaskComplexKillPedFromBoat::CreateFirstSubTask(CPed *pPed)
{
    pPed->m_nPedFlags.bStayInSamePlace = true;
    return new CTaskSimpleStandStill(0, true, false, 8.0f);
}

CTask *CTaskComplexKillPedFromBoat::ControlSubTask(CPed *pPed)
{
    CTask *pReturnTask = m_pSubTask;
    switch (pReturnTask->GetTaskType())
    {
    case CTaskTypes::TASK_SIMPLE_STAND_STILL:
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer() &&
            FindPlayerWanted()->m_WantedLevel != WANTED_CLEAN &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pReturnTask = new CTaskComplexKillPedOnFoot(m_pTargetPed, -1, CTaskComplexKillPedOnFoot::NO_DUCKING, 0, 0,
                                                        CTaskComplexKillPedOnFoot::COMPETENCE_AVERAGE);
        break;
    case CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT:
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer())
        {
            if (m_pTargetPed->m_nPedFlags.bInVehicle && m_pTargetPed->m_pMyVehicle)
            {
                if (m_pTargetPed->m_pMyVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.VehicleAudioType == AE_BOAT)
                    AudioEngine.SayPedless(AUDIO_EVENT_SPEECH_PED, CONTEXT_GLOBAL_POLICE_BOAT, pPed, 0, 1.0f, false,
                                           false, false);
            }
            else if (m_pTargetPed->m_nPhysicalFlags.bIsInWater)
                AudioEngine.SayPedless(AUDIO_EVENT_SPEECH_PED, CONTEXT_GLOBAL_POLICE_OVERBOARD, pPed, 0, 1.0f, false,
                                       false, false);
        }
        if (pPed->GetPedType() == PEDTYPE_COP && m_pTargetPed && m_pTargetPed->IsPlayer() &&
            FindPlayerWanted()->m_WantedLevel == WANTED_CLEAN &&
            m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
            pReturnTask = new CTaskSimpleStandStill(0, true, false, 8.0f);
        break;
    }
    return pReturnTask;
}

bool CTaskSimpleSetCharIgnoreWeaponRangeFlag::ProcessPed(CPed *pPed)
{
    pPed->m_nPedFlags.bIgnoreWeaponRange = m_bIgnoreRange;
    return true;
}

CTaskComplexSeekCoverUntilTargetDead::CTaskComplexSeekCoverUntilTargetDead(const int iGroupId)
    : CTaskComplex(),
      m_iGroupId(iGroupId),
      m_pTargetPed(NULL),
      m_pCoverPed(NULL)
{
}

CTaskComplexSeekCoverUntilTargetDead::CTaskComplexSeekCoverUntilTargetDead(CPed *pTargetPed)
    : CTaskComplex(),
      m_iGroupId(-1),
      m_pTargetPed(pTargetPed),
      m_pCoverPed(NULL)
{
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
}

CTaskComplexSeekCoverUntilTargetDead::~CTaskComplexSeekCoverUntilTargetDead()
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    if (m_pCoverPed)
        CLEAN_UP_REFERENCE(m_pCoverPed, (CEntity **)&m_pCoverPed);
}

CTask *CTaskComplexSeekCoverUntilTargetDead::CreateNextSubTask(CPed *pPed)
{
    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_STAND_STILL)
        return NULL;
    return CreateFirstSubTask(pPed);
}

// The condition tests m_pCoverPed first, as Android's does
CTask *CTaskComplexSeekCoverUntilTargetDead::CreateFirstSubTask(CPed *pPed)
{
    TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    TIDYREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
    m_pCoverPed = GetCoverPed(pPed);
    m_pTargetPed = GetTargetPed();
    if (m_pCoverPed && m_pTargetPed)
    {
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        REGREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
        TTaskComplexSeekEntityRadiusAngleOffset *p = new TTaskComplexSeekEntityRadiusAngleOffset(
            m_pCoverPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, 1.0f,
            TTaskComplexSeekEntityRadiusAngleOffset::ms_fSlowDownDistance,
            TTaskComplexSeekEntityRadiusAngleOffset::ms_fFollowNodeThresholdHeightChange, true, true);
        CEntitySeekPosCalculatorRadiusAngleOffset r(SEEK_COVER_RADIUS, PI);
        p->SetEntitySeekPosCalculator(r);
        pTaskSeq->AddTask(p);
        pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(m_pTargetPed,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                  CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
        pTaskSeq->AddTask(new CTaskSimpleStandStill(SEEK_COVER_STAND_STILL_TIME, false, false, 8.0f));
        return pTaskSeq;
    }
    return NULL;
}

CPed *CTaskComplexSeekCoverUntilTargetDead::GetTargetPed() const
{
    // with a group: its leader if alive, else its first living follower; without one, the target ped if alive
    CPed *pTargetPed = NULL;
    if (m_iGroupId >= 0)
    {
        CPed *p = CPedGroups::ms_groups[m_iGroupId].GetGroupMembership()->GetLeader();
        if (p && p->IsAlive())
            pTargetPed = p;
        else
        {
            for (int i = 0; i < CPedGroupMembership::LEADER; i++)
            {
                CPed *pMember = CPedGroups::ms_groups[m_iGroupId].GetGroupMembership()->GetMember(i);
                if (pMember && pMember->IsAlive())
                {
                    pTargetPed = pMember;
                    break;
                }
            }
        }
    }
    else if (m_pTargetPed && m_pTargetPed->IsAlive())
        pTargetPed = m_pTargetPed;
    return pTargetPed;
}

CPed *CTaskComplexSeekCoverUntilTargetDead::GetCoverPed(CPed *pPed) const
{
    float fClosest2 = FLT_MAX;
    CPed *pCoverPed = NULL;
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup)
    {
        int i;
        for (i = 0; i < CPedGroupMembership::MAX_NUM_MEMBERS; i++)
        {
            CPed *pMember = pPedGroup->GetGroupMembership()->GetMember(i);
            if (pMember && pMember != pPed && !pMember->GetWeapon()->IsTypeMelee() && pMember->IsAlive())
            {
                CVector vDiff;
                vDiff.FromSubtract(pPed->GetPosition(), pMember->GetPosition());
                const float f2 = vDiff.MagnitudeSqr();
                if (f2 < fClosest2)
                {
                    fClosest2 = f2;
                    pCoverPed = pMember;
                }
            }
        }
    }
    return pCoverPed;
}

CTask *CTaskComplexSeekCoverUntilTargetDead::ControlSubTask(CPed *pPed)
{
    if (m_pTargetPed == NULL || !m_pTargetPed->IsAlive())
    {
        TIDYREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        m_pTargetPed = GetTargetPed();
        if (m_pTargetPed)
            REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
        if (m_pTargetPed == NULL)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return new CTaskSimpleStandStill(-1, false, false, 8.0f);
        }
    }
    if (m_pCoverPed == NULL || !m_pCoverPed->IsAlive())
    {
        TIDYREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        // original bug: the new cover ped is the target (GetTargetPed), not GetCoverPed(pPed)
        m_pCoverPed = GetTargetPed();
        if (m_pCoverPed)
            REGREF(m_pCoverPed, (CEntity **)&m_pCoverPed);
        if (m_pCoverPed == NULL)
        {
            if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
                return new CTaskSimpleStandStill(-1, false, false, 8.0f);
        }
        else if (m_pSubTask->MakeAbortable(pPed, ABORT_PRIORITY_URGENT, NULL))
        {
            CTaskComplexSequence *pTaskSeq = new CTaskComplexSequence();
            TTaskComplexSeekEntityRadiusAngleOffset *p = new TTaskComplexSeekEntityRadiusAngleOffset(
                m_pCoverPed, ATTACK_SEEK_TIME, ATTACK_SEEK_PERIOD, 1.0f,
                TTaskComplexSeekEntityRadiusAngleOffset::ms_fSlowDownDistance,
                TTaskComplexSeekEntityRadiusAngleOffset::ms_fFollowNodeThresholdHeightChange, true, true);
            CEntitySeekPosCalculatorRadiusAngleOffset r(SEEK_COVER_RADIUS, PI);
            p->SetEntitySeekPosCalculator(r);
            pTaskSeq->AddTask(p);
            pTaskSeq->AddTask(new CTaskComplexTurnToFaceEntityOrCoord(
                m_pTargetPed, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                CTaskSimpleAchieveHeading::ms_fHeadingTolerance));
            pTaskSeq->AddTask(new CTaskSimpleStandStill(SEEK_COVER_STAND_STILL_TIME, false, false, 8.0f));
            return pTaskSeq;
        }
    }
    return m_pSubTask;
}
