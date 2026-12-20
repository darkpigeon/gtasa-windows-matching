#include "../Peds/PedGroup.h"
#include "TaskPlayer.h"
#include "../Animation/AnimBlendAssocGroup.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "TaskSecondary.h"
#include "../Core/Stats.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fxManager.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Event/EventTypes.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Maths/matrix.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/handy.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Peds/PlayerPed.h"
#include "TaskAttack.h"
#include "TaskJumpFall.h"
#include "../Control/gamelogic.h"
#include "../Maths/Maths.h"
#include "../Weapons/WeaponEffects.h"
#include "../Vehicles/WaterLevel.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/localisation.h"
#include "TaskBasic.h"
#include "../Ragdoll/IKChain.h"

// Android's (TaskPlayer.cpp:49-55), unread on PC as on mobile: the file's .data opens with them (8d2f94)
float CTaskSimplePlayerOnFoot::FIGHTER_HEADING_CHANGE_RATE = -0.05f;
float CTaskSimplePlayerOnFoot::DUCK_HEADING_CHANGE_RATE = 0.05f;
float CTaskSimplePlayerOnFoot::SPRINT_THRESHOLD = 5.0f;
float CTaskSimplePlayerOnFoot::SPRINT_MAX = 11.0f;
float CTaskSimplePlayerOnFoot::SPRINT_TAPADD = 4.0f;
float CTaskSimplePlayerOnFoot::SPRINT_HOLDSUB = 0.7f;
float CTaskSimplePlayerOnFoot::SPRINT_RELEASESUB = 0.2f;

// Android's, ahead of PlayerControlFighter (its TaskPlayer.cpp:810-811; libGTASA's DWARF :1015-1016), unread on PC as on
// mobile: the exe's .data has them between the statics above and the swim ones (8d2fb0)
float FIGHTER_STICK_BACKWARD_LIMIT = 0.75f;
float FIGHTER_STICK_TURNONSPOT_LIMIT = 0.4f;

// Android's, right before CTaskSimpleSwim's constructor (its TaskPlayer.cpp:1280-1291): they follow in the file's .data
// (8d2fb8), in definition order
float CTaskSimpleSwim::SWIM_BREAST_FORCE = 0.1f;
float CTaskSimpleSwim::SWIM_CRAWL_FORCE = 0.3f;
float CTaskSimpleSwim::SWIM_STOP_TIME = 15.0f;
float CTaskSimpleSwim::SWIM_DIVE_UNDER_ANGLE = -35.0f;
float CTaskSimpleSwim::SWIM_CRAWL_THRESHOLD = 5.0f;
float CTaskSimpleSwim::SWIM_CRAWL_TAPADD = 4.0f;
float CTaskSimpleSwim::SWIM_CRAWL_HOLDSUB = 0.7f;
float CTaskSimpleSwim::SWIM_CRAWL_RELEASESUB = 0.2f;
float CTaskSimpleSwim::SWIM_UWATER_THRESHOLD = 1.0f;
float CTaskSimpleSwim::SWIM_UWATER_TAPADD = 4.0f;
float CTaskSimpleSwim::SWIM_UWATER_HOLDSUB = 0.5f;
float CTaskSimpleSwim::SWIM_UWATER_RELEASESUB = 0.5f;

// .rdata, before the swim ranges
const float FIGHTER_LOCKON_BREAKFIGHT_DISTSQR = 16.0f;
const float FIGHTER_NOLOCK_BREAKFIGHT_COUNTER = 2000.0f;

// .rdata, by this file's vtables: Android's are TweakFloats
static const float SWIM_AI_TARGET_RANGE = 1.0f;
static const float SWIM_PLAYER_TARGET_RANGE = 0.5f;

// .rdata: the DWARF's tweak values, declared before ProcessControlInput in this order (Android's TweakFloats)
static const float SWIM_HEADING_RATE = -0.03f;
static const float SWIM_HEADING_RATE_2PLAYER = 0.08f;
static const float SWIM_PITCH_RATE = 0.02f;
static const float SWIM_ROLL_RATE = 0.04f;
static const float SWIM_TORSO_ROLL_RATE = 0.08f;
static const float SWIM_TORSO_PITCH_RATE = -0.08f;
static const float SURFACE_ROLL_RATE = 0.04f;
static const float SURFACE_TORSO_ROLL_RATE = 0.08f;
static const float SURFACE_TORSO_PITCH_RATE = 0.04f;
static const float SURFACE_DIVE_ANGLE_MULT = 1.0f;
static const float SWIM_PITCHROLL_SCALE_MAX = 0.5f;
static const float SWIM_ROLL_RETURN_RATE = 0.95f;
static const float SWIM_TORSO_RETURN_RATE = 0.92f;
static const float SWIM_TRANSITION_RETURN_RATE = 0.95f;
static const float SWIM_DIVE_GO_VERT = 0.001f;

// .rdata (Android's TweakFloats)
static const float SWIM_JUMP_LAUNCH_FORCE = 8.0f;
static const float SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM = 0.25f;

// .rdata, the swim heights and resistance tweaks (Android's TweakFloats)
static const float SWIM_IDLE_HEIGHT_BELOW_WATER = 0.55f;
static const float SWIM_BREAST_HEIGHT_BELOW_WATER = 0.4f;
static const float SWIM_CRAWL_HEIGHT_BELOW_WATER = 0.2f;
// Android's is 0.0075f
static const float SWIM_UWATER_FLOAT_UP = 0.01f;
// libGTASA's DWARF gap at :2607, where PC's own .rdata copy sits (not a __real@): a TweakFloat mobile doesn't read
// real name unknown: named from its use in CTaskSimpleSwim::ProcessSwimmingResistance (was unk_8708d0)
static const float SWIM_WATER_RESISTANCE_BASE = 0.9f;
static const float SWIM_BUOYANCY_BOB_SPEED_LIMIT = 0.1f;
static const float SWIM_BUOYANCY_BOB_RATE = 0.02f;
static const float SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE = 0.3f;
static const float SWIM_SURFACE_ROT_MULT = 0.002f;
static const float SWIM_SURFACE_ROT_CAP = 0.05f;
static const float SWIM_SURFACE_UWATER_HEIGHT = 0.65f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TaskPlayer.cpp has 33 of their 33 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

CTaskSimplePlayerOnFoot::CTaskSimplePlayerOnFoot()
    : CTaskSimple(),
      m_nPlayerIdlesAnimBlock(CAnimManager::GetAnimationBlockIndex("playidles")),
      m_fControlSprint(0.0f)
{
    m_nLastFrameProcessed = CTimer::m_FrameCounter;
    m_nFightIdleMoveCount = 0;
    m_lastLookAtEntity = NULL;
}

CTaskSimplePlayerOnFoot::~CTaskSimplePlayerOnFoot()
{
}

bool CTaskSimplePlayerOnFoot::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    bool bReturn = false;
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        bReturn = true;
    }
    else if (iPriority == ABORT_PRIORITY_URGENT)
    {
        if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (pEvent && pEvent->GetEventPriority() < E_PRIORITY_IN_AIR)
                bReturn = false;
            else if (pEvent && pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE)
            {
                if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() ==
                        CTaskTypes::TASK_SIMPLE_THROW ||
                    ((CEventDamage *)pEvent)->GetFallDown())
                    pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(pPed, ABORT_PRIORITY_URGENT,
                                                                                        pEvent);
                bReturn = true;
            }
            else if (pPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                bReturn = pPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                    pPed, ABORT_PRIORITY_URGENT, pEvent);
            else
                bReturn = true;
        }
        else
            bReturn = true;
    }

    if (bReturn == true)
    {
        if (pPed->GetWeaponLockOnTarget() || pPed->GetPlayerData()->m_bFreeAiming ||
            TheCamera.Using1stPersonWeaponMode())
        {
            if (pEvent && (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE ||
                           pEvent->GetEventType() == CEventTypes::EVENT_IN_WATER))
            {
                CEventDamage *pDamageEvent = (CEventDamage *)pEvent;
                if (pEvent->GetEventType() != CEventTypes::EVENT_DAMAGE ||
                    (pDamageEvent->HasKilledPed() && pDamageEvent->m_bWitnessedFirstHand) ||
                    (!pPed->m_pAttachToEntity &&
                     (pDamageEvent->GetFallDown() || (pDamageEvent->GetWeaponUsed() > WEAPONTYPE_LAST_WEAPONTYPE &&
                                                      pDamageEvent->GetWeaponUsed() != WEAPONTYPE_UZI_DRIVEBY))))
                {
                    TheCamera.ClearPlayerWeaponMode();
                    CWeaponEffects::ClearCrossHair(pPed->GetPedType());
                    pPed->SetWeaponLockOnTarget(NULL);
                }
            }
        }
    }
    return bReturn;
}

// TheCamera's byte at 0x20 (_pad1f[1]) is unnamed: a new declaration in the headers moves Stats.cpp's #1259 pad and
// Init_overlay.cpp's #1600 pad
// ProcessSwimAnims' dive-angle conversion is Maths.h's DEGTORAD: libGTASA's row 2475:22 puts the multiply and the
// divide in one column (was `SWIM_DIVE_UNDER_ANGLE * PI / 180.0f`)

// Written from Android's source and the asm. PC has no crosshair test, no target vehicle and no magnetize target: the
// melee code finds its target from the lock-on target, or the mouse's recruit ped. Android's GetEnterTargeting is
// TargetJustDown() or TheCamera's byte at 0x20, its keyboard tests are CCamera::m_bUseMouse3rdPerson, and its
// CheckForTargetToPutHandsUp is inline in the aiming branch. Three of PC's forms aren't Android's: the reloads pass
// GetAnimGroup() where Android reads m_animGroup (with the member, the crouched reload loads the group after its call
// and pWeaponInfo stays in edi), the ducking stealth path's GetFirstAssociation reads GetRwObject() as Android does
// (m_pRwObject turned the scratch registers round from there on), and WeaponJustDown returns bool, as Android's does
// (Bool8 converted it for ControlThrow with `test al, al; setne al`)
void CTaskSimplePlayerOnFoot::ProcessPlayerWeapon(CPlayerPed *pPlayerPed)
{
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CWeaponInfo *pWeaponInfo =
        CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), pPlayerPed->GetWeaponSkill());
    // RV (#3296): PC reads the weapon type again at each test, and libGTASA's WeaponType local (Android's, read once
    // after pWeaponInfo) gives other bytes here (rvn2, 2026-11-21)

    if (pPlayerPed->GetPlayerData()->m_bHaveTargetSelected && !pPlayerPed->m_pEntLockOnTarget)
    {
        TheCamera.ClearPlayerWeaponMode();
        CWeaponEffects::ClearCrossHair(pPlayerPed->GetPedType());
    }

    if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM))
        pPlayerPed->SetShootingAccuracy(PLAYER_CANAIM_SHOOTING_ACCURACY);
    else
        pPlayerPed->SetShootingAccuracy(PLAYER_SHOOTING_ACCURACY);

    if (pPad->WeaponJustDown(pPlayerPed) &&
        (pPlayerPed->GetWeaponLockOnTarget() ||
         (CCamera::m_bUseMouse3rdPerson && pPlayerPed->m_pMouseLockOnRecruitPed)))
        pPlayerPed->PlayerHasJustAttackedSomeone();

    if (!pPlayerPed->m_pFire && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON))
    {
        if (pPad->TargetJustDown() || TheCamera._pad1f[1] ||
            (pPad->GetTarget() && m_nLastFrameProcessed < CTimer::m_FrameCounter - 1))
        {
            if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER)
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER, 0, 0);
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
            {
                CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();
                pPlayerPedData->m_FireHSMissilePressedTime = CTimer::GetTimeInMilliseconds();
                pPlayerPedData->m_LastHSMissileTarget = NULL;
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_ROCKETLAUNCHER_HS, 0, 0);
            }
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SNIPERRIFLE)
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_SNIPER, 0, 0);
            else if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CAMERA)
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_CAMERA, 0, 0);
            else
                TheCamera.SetNewPlayerWeaponMode(CCam::MODE_M16_1STPERSON, 0, 0);
            pPlayerPed->SetPedState(PED_SNIPER_MODE);
            return;
        }
        else if (!TheCamera.Using1stPersonWeaponMode() &&
                 (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER ||
                  pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS ||
                  pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_SNIPERRIFLE ||
                  pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CAMERA))
        {
            if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();
            pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = false;
            return;
        }
    }
    else if (!pPad->GetTarget() && pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
    {
        CPlayerPedData *pPlayerPedData = pPlayerPed->GetPlayerData();
        pPlayerPedData->m_FireHSMissilePressedTime = 0;
        pPlayerPedData->m_LastHSMissileTarget = NULL;
    }

    if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
    {
        int8 nAttackCombo = 0;
        bool bTargeting = false;
        CPed *pTargetPed = NULL;
        CAnimBlendAssociation *pStealthReadyAnim;

        if (pPlayerPed->GetWeaponLockOnTarget() || pPad->GetTarget() ||
            pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
        {
            if (pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetWeaponLockOnTarget()->GetIsTypePed())
                pTargetPed = (CPed *)pPlayerPed->GetWeaponLockOnTarget();
            if (!pPlayerPed->GetWeaponLockOnTarget() && CCamera::m_bUseMouse3rdPerson &&
                pPlayerPed->m_pMouseLockOnRecruitPed)
                pTargetPed = pPlayerPed->m_pMouseLockOnRecruitPed;

            if (pTargetPed && pPad->GetTarget() &&
                pPlayerPed->GetPlayerData()->m_moveBlendRatio < PLAYER_STEALTH_MAX_MOVE_BLEND &&
                pPlayerPed->GetMoveState() != PEDMOVE_SPRINT &&
                !pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() && pWeaponInfo->GetStealthAnimGroup() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock() &&
                CAnimManager::GetAnimBlendAssoc(pWeaponInfo->GetStealthAnimGroup())->GetAnimBlock()->m_loaded &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, false))
            {
                if (pPlayerPed->m_nPedFlags.bIsDucking)
                {
                    if (pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) &&
                        pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
                        pStealthReadyAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject());
                    else
                        pStealthReadyAnim =
                            CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject,
                                                         pWeaponInfo->GetStealthAnimGroup(), ANIM_STEALTH_READY, 8.0f);
                }
                else
                    pStealthReadyAnim =
                        CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject,
                                                     pWeaponInfo->GetStealthAnimGroup(), ANIM_STEALTH_READY, 8.0f);
            }
            else
            {
                pStealthReadyAnim =
                    RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
                if (pStealthReadyAnim)
                    pStealthReadyAnim->SetBlendAmount(-2.0f);
            }

            if (pPlayerPed->GetWeaponLockOnTarget() || pPad->GetTarget())
                bTargeting = true;
            int8 nButtonPress = pPad->MeleeAttackJustDown(bTargeting);
            if (nButtonPress && pStealthReadyAnim &&
                pStealthReadyAnim->GetBlendAmount() > PLAYER_STEALTH_READY_MIN_BLEND && pTargetPed &&
                pPlayerPed->GetPedIntelligence()->TestForStealthKill(pTargetPed, true))
                nAttackCombo = MCOMMAND_STEALTH_KILL;
            else if (nButtonPress == PAD_MELEE_ATTACK_CIRCLE)
                nAttackCombo = MCOMMAND_ATTACK_1;
            else if (nButtonPress == PAD_MELEE_ATTACK_TRIANGLE)
                nAttackCombo = MCOMMAND_ATTACK_2;
            else if (nButtonPress == PAD_MELEE_ATTACK_SQUARE)
                nAttackCombo = MCOMMAND_BLOCK;
            else if (pPad->GetMeleeAttack() && pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW &&
                     pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                nAttackCombo = MCOMMAND_ATTACK_1;

            if (nAttackCombo == MCOMMAND_ATTACK_2 &&
                CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY))
                nAttackCombo = MCOMMAND_ATTACK_1;
        }
        else
        {
            // ME (#3296): libGTASA's bCarryingItem is mobile's guard on this melee press (held entity, crane, first
            // person; Android's text, with a HID choice of attack); PC takes the press alone (rvn2, 2026-11-21)
            if (pPad->MeleeAttackJustDown())
                nAttackCombo = MCOMMAND_ATTACK_1;
            pStealthReadyAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STEALTH_READY);
            if (pStealthReadyAnim)
                pStealthReadyAnim->SetBlendAmount(-2.0f);
        }

        if (nAttackCombo)
        {
            if (nAttackCombo == MCOMMAND_STEALTH_KILL)
            {
                CTask *pTaskKill = new CTaskSimpleStealthKill(true, pTargetPed, pWeaponInfo->GetStealthAnimGroup());
                pPlayerPed->GetPedIntelligence()->AddTaskPrimary(pTaskKill, false);

                // libGTASA's DWARF local (386); its columns read it in the event's constructor (389:139/160)
                CPed *pHitPed = pTargetPed;
                CPedDamageResponseCalculator damageResponseCalculator(
                    pPlayerPed, 0.0f, pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, false);
                CEventDamage event(pPlayerPed, CTimer::GetTimeInMilliseconds(),
                                   pPlayerPed->GetWeapon()->GetWeaponType(), PED_SPHERE_CHEST, 0, false,
                                   pHitPed->m_nPedFlags.bInVehicle);
                if (event.AffectsPed(pHitPed))
                {
                    damageResponseCalculator.ComputeDamageResponse(pHitPed, event.GetDamageResponseData(), false);
                    pHitPed->GetPedIntelligence()->AddEvent(event, false);
                    CCrime::ReportCrime(CRIME_STAB_PED, pHitPed, pPlayerPed);
                    pPlayerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_STEALTH_KILL);
                }
                pPlayerPed->ClearWeaponTarget();
            }
            else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                    new CTaskSimpleFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo, PLAYER_FIGHT_IDLE_PERIOD));
            else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
                ((CTaskSimpleFight *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                    ->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), nAttackCombo);
        }
        else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting())
        {
            CTaskSimpleFight *pFightTask =
                (CTaskSimpleFight *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack();
            if (pPlayerPed->GetMoveState() == PEDMOVE_STILL && pPad->GetSprint())
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_QUICK);
            else if (pPlayerPed->GetPlayerData()->m_nChosenWeapon != pPlayerPed->m_nCurrentWeapon)
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_END_SLOW);
            else
                pFightTask->ControlFight(pPlayerPed->GetWeaponLockOnTarget(), MCOMMAND_IDLE);
        }
    }
    else if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE)
    {
        if (pPad->WeaponJustDown(NULL))
        {
            switch (pPlayerPed->GetWeapon()->GetWeaponType())
            {
            case WEAPONTYPE_DETONATOR:
                pPlayerPed->GetWeapon()->Fire(pPlayerPed, &pPlayerPed->GetPosition(), &pPlayerPed->GetPosition(), NULL,
                                              NULL, NULL);
                break;
            case WEAPONTYPE_NIGHTVISION:
            case WEAPONTYPE_INFRARED:
                if (!pPlayerPed->GetPedIntelligence()->GetTaskPrimary())
                {
                    pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexUseGoggles(), false);
                    pPlayerPed->GetPlayerData()->m_bDontAllowWeaponChange = true;
                }
                break;
            default:
                break;
            }
        }
    }
    else if (pPad->GetWeapon(pPlayerPed))
    {
        if (pPlayerPed->GetMoveState() != PEDMOVE_SPRINT &&
            pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon)
        {
            switch (pWeaponInfo->GetWeaponFireType())
            {
            case FIRETYPE_INSTANT_HIT:
            case FIRETYPE_AREA_EFFECT:
            {
                int8 nCommand = GCOMMAND_FIRE;
                if (CTaskSimpleUseGun::RequirePistolWhip(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget()))
                    nCommand = GCOMMAND_PISTOLWHIP;
                else if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                {
                    if (!pPad->GetTarget() && !pPlayerPed->GetWeaponLockOnTarget() &&
                        !pPlayerPed->GetPlayerData()->m_bFreeAiming)
                        break;
                    nCommand = GCOMMAND_AIM;
                }

                if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                {
                    pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                        pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                    pPlayerPed->GetPlayerData()->m_fAttackButtonCounter = 0.0f;
                }
                else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                         CTaskTypes::TASK_SIMPLE_USE_GUN)
                    pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                        pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                    ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);

                if (!pPad->GetTarget())
                {
                    if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_EXTINGUISHER)
                        pPlayerPed->GetPlayerData()->m_fLookPitch = -CWeapon::ms_fExtinguisherAimAngle;
                    else
                        pPlayerPed->GetPlayerData()->m_fLookPitch = 0.0f;
                }
                break;
            }
            case FIRETYPE_PROJECTILE:
                if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER ||
                    pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_ROCKETLAUNCHER_HS)
                {
                    int8 nCommand = GCOMMAND_FIRE;
                    if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING)
                        nCommand = GCOMMAND_AIM;
                    if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                            pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), nCommand, 1, false));
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                             CTaskTypes::TASK_SIMPLE_USE_GUN)
                        pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                            pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                    else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
                        ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                            ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), nCommand);
                }
                else if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() &&
                         pPad->WeaponJustDown(pPlayerPed))
                    pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(
                        new CTaskSimpleThrowProjectile(NULL, CVector(0.0f, 0.0f, 0.0f)));
                else if (pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack() &&
                         pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->GetTaskType() !=
                             CTaskTypes::TASK_SIMPLE_THROW)
                    pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack()->MakeAbortable(
                        pPlayerPed, ABORT_PRIORITY_URGENT, NULL);
                else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
                    ((CTaskSimpleThrowProjectile *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                        ->ControlThrow(pPad->WeaponJustDown(pPlayerPed), NULL, NULL);
                break;
            case FIRETYPE_CAMERA:
                if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA &&
                    // PC: now > m_nTimer (#4427, wrapA): a reload time from before the game clock's wrap past
                    // 2^32 ms kept the camera from taking a photo for 49.7 days
                    CTimer::HasPassedOrUnset(pPlayerPed->GetWeapon()->m_nTimer))
                {
                    CVector offset(0.0f, 0.0f, PLAYER_CAMERA_SHOT_HEIGHT);
                    offset = pPlayerPed->GetMatrix() * offset;
                    pPlayerPed->GetWeapon()->Fire(pPlayerPed, &offset, NULL, NULL, NULL, NULL);
                }
                break;
            default:
                break;
            }
        }
    }
    else if (pPlayerPed->GetPedIntelligence()->GetTaskThrow())
        ((CTaskSimpleThrowProjectile *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            ->ControlThrow(true, NULL, NULL);

    if (pPlayerPed->GetWeapon()->GetWeaponState() == WEAPONSTATE_RELOADING &&
        pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_RELOAD))
    {
        CAnimBlendAssociation *pReloadAnim;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_RELOAD);
        else if (pPlayerPed->m_nPedFlags.bIsDucking)
        {
            // libGTASA's DWARF lists it before `this`: a function-local static (L573)
            static bool FORCE_CROUCH_RELOAD_ANIMS = true;
            if (pWeaponInfo->GetCrouchReloadAnim() && FORCE_CROUCH_RELOAD_ANIMS &&
                pPlayerPed->GetPedIntelligence()->GetTaskDuck(true) &&
                !pPlayerPed->GetPedIntelligence()->GetTaskDuck(true)->StopAimGun())
            {
                pReloadAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject,
                                                             pWeaponInfo->GetCrouchReloadAnim());
                if (!pReloadAnim)
                    CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                                 pWeaponInfo->GetCrouchReloadAnim(), 4.0f);
            }
        }
        else
        {
            pReloadAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->GetReloadAnim());
            if (!pReloadAnim)
                CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pWeaponInfo->GetAnimGroup(),
                                             pWeaponInfo->GetReloadAnim(), 4.0f);
        }
    }

    if (pPad->GetTarget() && pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
        (pPlayerPed->GetMoveState() != PEDMOVE_SPRINT || pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE) &&
        !TheCamera.Using1stPersonWeaponMode())
    {
        if (pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) && !pPlayerPed->GetPlayerData()->m_bFreeAiming)
        {
            if (!pPlayerPed->GetWeaponLockOnTarget())
            {
                if (!CCamera::m_bUseMouse3rdPerson)
                {
                    // ME (#3296): libGTASA's nTargeting holds mobile's CPad::GetEnterTargeting() (touch and joypad
                    // lock-on widgets); PC tests the target press and the camera's byte here (lds9, 2026-11-21)
                    if (pPad->TargetJustDown() || TheCamera._pad1f[1] ||
                        m_nLastFrameProcessed < CTimer::m_FrameCounter - 1)
                        pPlayerPed->FindWeaponLockOnTarget();
                }
                else
                    pPlayerPed->ClearWeaponTarget();
            }
            else
            {
                if (((CMaths::Abs(pPad->AimWeaponLeftRight(pPlayerPed)) > PLAYER_LOCKON_BREAK_AIM_STICK ||
                      CMaths::Abs(pPad->AimWeaponUpDown(pPlayerPed)) > PLAYER_LOCKON_BREAK_AIM_STICK) &&
                     !CGameLogic::IsCoopGameGoingOn()) ||
                    !pPlayerPed->GetWeaponLockOnTarget() || CCamera::m_bUseMouse3rdPerson == true ||
                    (pPlayerPed->GetWeaponLockOnTarget() && pPlayerPed->GetWeaponLockOnTarget()->GetIsTypePed() &&
                     (!CPlayerPed::PedCanBeTargettedVehicleWise((CPed *)pPlayerPed->GetWeaponLockOnTarget()) ||
                      (!CLocalisation::KickingWhenDown() &&
                       (((CPed *)pPlayerPed->GetWeaponLockOnTarget())->GetPedState() == PED_DIE ||
                        ((CPed *)pPlayerPed->GetWeaponLockOnTarget())->GetPedState() == PED_DEAD)))) ||
                    pPlayerPed->DoesTargetHaveToBeBroken(pPlayerPed->GetWeaponLockOnTarget(),
                                                         pPlayerPed->GetWeapon()) ||
                    (!pPlayerPed->m_nPedFlags.bCanPointGunAtTarget &&
                     !CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(),
                                                 pPlayerPed->GetWeaponSkill())
                          ->IsWeaponFlagSet(WEAPONINFO_CANAIM)))
                {
                    pPlayerPed->ClearWeaponTarget();
                    pPlayerPed->GetPlayerData()->m_bFreeAiming = true;
                }

                if (pPlayerPed->GetWeaponLockOnTarget())
                {
                    if (pPad->ShiftTargetLeftJustDown())
                        pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), true);
                    if (pPad->ShiftTargetRightJustDown())
                        pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), false);
                }

                // Android's CheckForTargetToPutHandsUp, inline (its own function doesn't inline)
                if (CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)
                        ->GetWeaponFireType() == FIRETYPE_INSTANT_HIT)
                {
                    CPed *pTargetPed = (CPed *)pPlayerPed->GetWeaponLockOnTarget();
                    if (pTargetPed && pTargetPed->GetIsTypePed() &&
                        pTargetPed->GetPedIntelligence()->IsInSeeingRange(pPlayerPed->GetPosition()))
                    {
                        CTask *task = pTargetPed->GetPedIntelligence()->GetTaskEventResponse();
                        if (!task || task->GetTaskType() != CTaskTypes::TASK_COMPLEX_REACT_TO_GUN_AIMED_AT)
                        {
                            if (pPlayerPed->GetWeapon()->GetWeaponType() != WEAPONTYPE_PISTOL_SILENCED)
                                pPlayerPed->Say(CONTEXT_GLOBAL_PULL_GUN, 0, 1.0f, false, false, false);
                            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pTargetPed);
                            if (pPedGroup)
                            {
                                if (!CPedGroups::AreInSameGroup(pTargetPed, pPlayerPed))
                                {
                                    CEventGroupEvent groupEvent(pTargetPed, new CEventGunAimedAt(pPlayerPed));
                                    pPedGroup->GetGroupIntelligence()->AddEvent(groupEvent);
                                }
                            }
                            else
                            {
                                CEventGunAimedAt event(pPlayerPed);
                                pTargetPed->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                }
            }

            if (!pPlayerPed->GetWeaponLockOnTarget())
                pPlayerPed->GetPlayerData()->m_bFreeAiming = true;
        }
        else if (pPlayerPed->GetPlayerData()->m_bFreeAiming && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM) &&
                 (pPad->ShiftTargetLeftJustDown() || pPad->ShiftTargetRightJustDown()) &&
                 !CCamera::m_bUseMouse3rdPerson)
        {
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                if (pPad->ShiftTargetLeftJustDown())
                    pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), true);
                if (pPad->ShiftTargetRightJustDown())
                    pPlayerPed->FindNextWeaponLockOnTarget(pPlayerPed->GetWeaponLockOnTarget(), false);
            }
            else
                pPlayerPed->FindNextWeaponLockOnTarget(NULL, pPad->ShiftTargetLeftJustDown());
        }
        else if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_ONLYFREEAIM) || pPlayerPed->GetWeaponLockOnTarget() ||
                 pPlayerPed->GetPlayerData()->m_bFreeAiming)
        {
            if (CCamera::m_bUseMouse3rdPerson && pPlayerPed->GetPlayerData()->m_bFreeAiming)
            {
                bool bUseCrosshair = true;
                if (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE)
                    bUseCrosshair = false;
                pPlayerPed->Compute3rdPersonMouseTarget(bUseCrosshair);
            }
        }
        else
            pPlayerPed->GetPlayerData()->m_bFreeAiming = true;

        if (!pPlayerPed->GetWeaponLockOnTarget() && (pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE ||
                                                     pWeaponInfo->GetWeaponFireType() == FIRETYPE_PROJECTILE ||
                                                     pWeaponInfo->GetWeaponFireType() == FIRETYPE_USE))
            goto LOOK_AT;

        if (pPlayerPed->GetWeaponLockOnTarget() &&
            (pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE || pPlayerPed->m_nPedFlags.bIsDucking))
            pPlayerPed->GetPlayerData()->m_bFreeAiming = false;

        TheCamera.SetNewPlayerWeaponMode(CCam::MODE_AIMWEAPON, 0, 0);
        if (pPlayerPed->GetWeaponLockOnTarget())
            TheCamera.UpdateAimingCoors(pPlayerPed->GetWeaponLockOnTarget()->GetPosition());
        else
        {
            CVector vecTarget = pPlayerPed->GetMatrix().GetForward();
            vecTarget.z += CMaths::Sin(pPlayerPed->GetPlayerData()->m_fLookPitch);
            vecTarget *= PLAYER_FREE_AIM_DIST;
            vecTarget += pPlayerPed->GetPosition();
            TheCamera.UpdateAimingCoors(vecTarget);
        }

        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else if ((pPad->GetTarget() || pPlayerPed->m_pAttachToEntity) &&
             pPlayerPed->GetPlayerData()->m_nChosenWeapon == pPlayerPed->m_nCurrentWeapon &&
             pPlayerPed->GetMoveState() != PEDMOVE_SPRINT && TheCamera.Using1stPersonWeaponMode())
    {
        if (!pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
            pPlayerPed->GetPedIntelligence()->AddTaskSecondaryAttack(new CTaskSimpleUseGun(
                pPlayerPed->GetWeaponLockOnTarget(), CVector(0.0f, 0.0f, 0.0f), GCOMMAND_AIM, 1, false));
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
            ((CTaskSimpleUseGun *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryAttack())
                ->ControlGun(pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_AIM);
    }
    else
    {
        if ((pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming) &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting())
        {
            if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < -FIGHTER_RUNAWAY_STICK)
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_RUNAWAY);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskFighting()->ControlFight(NULL, MCOMMAND_END_QUICK);
        }

        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun())
        {
            if (!pPad->GetWeapon(NULL) &&
                (pPad->GetPedWalkUpDown() > PLAYER_GUN_END_WALK_STICK ||
                 pPad->GetPedWalkUpDown() < -PLAYER_GUN_END_WALK_STICK ||
                 pPad->GetPedWalkLeftRight() > PLAYER_GUN_END_WALK_STICK ||
                 pPad->GetPedWalkLeftRight() < -PLAYER_GUN_END_WALK_STICK))
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGun(
                    pPlayerPed, pPlayerPed->GetWeaponLockOnTarget(), GCOMMAND_END_NOW);
            else
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->PlayerPassiveControlGun();

            if (!pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM) && TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FOLLOWPED)
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                                              TheCamera.Cams[TheCamera.ActiveCam].Front.y);

            if (pPlayerPed->GetWeaponLockOnTarget() || pPlayerPed->GetPlayerData()->m_bFreeAiming)
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->AbortIK(pPlayerPed);
        }

        if (pPlayerPed->GetWeaponLockOnTarget())
            pPlayerPed->ClearWeaponTarget();
        pPlayerPed->Clear3rdPersonMouseTarget();
        pPlayerPed->GetPlayerData()->m_bFreeAiming = false;
    }

LOOK_AT:
    pPlayerPed->GetPlayerData()->m_bHaveTargetSelected = pPlayerPed->GetWeaponLockOnTarget() ? true : false;

    CEntity *currTarget = pPlayerPed->GetWeaponLockOnTarget();
    bool targetOnGround = false;
    if (currTarget && currTarget->GetIsTypePed())
        targetOnGround =
            ((CPed *)currTarget)->m_nPedFlags.bFallenDown || ((CPed *)currTarget)->GetPedState() == PED_DEAD;

    bool8 abortIK = false;  // unused: libGTASA's DWARF (853, const 0)
    if (currTarget && ((pWeaponInfo->GetWeaponFireType() == FIRETYPE_MELEE &&
                        (!pPlayerPed->GetPedIntelligence()->GetTaskFighting() || targetOnGround)) ||
                       (!pPlayerPed->m_nPedFlags.bIsDucking && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))))
    {
        CVector playerToTarget = currTarget->GetPosition() - pPlayerPed->GetPosition();
        float dotProd = DotProduct(playerToTarget, pPlayerPed->GetForward());
        if (dotProd > 0.0f)
        {
            if (!g_ikChainMan.IsLooking(pPlayerPed) || g_ikChainMan.GetLookAtEntity(pPlayerPed) != currTarget)
            {
                int32 boneTag = -1;
                if (currTarget->GetIsTypePed())
                    boneTag = BONETAG_HEAD;
                g_ikChainMan.LookAt("ProcPlyrWeapon", pPlayerPed, currTarget, PLAYER_WEAPON_LOOK_TIME, boneTag, NULL,
                                    false, LOOK_AT_DEFAULT_SPEED, LOOK_AT_DEFAULT_BLEND_TIME, LOOK_AT_DEFAULT_PRIORITY,
                                    false);
            }
            // the original's goto, not Android's `m_lastLookAtEntity = currTarget; return;` (an r15c splice): libGTASA
            // has one store row, on a real line (895:21), which a single store gives; Android's two stores merge into
            // a line-0 row. Android's form is also 3 bytes longer under cl
            goto SET_LAST;
        }
    }

    if (m_lastLookAtEntity && g_ikChainMan.IsLooking(pPlayerPed) &&
        g_ikChainMan.GetLookAtEntity(pPlayerPed) == m_lastLookAtEntity)
        g_ikChainMan.AbortLookAt(pPlayerPed);
SET_LAST:
    m_lastLookAtEntity = currTarget;
}

// The search for a playing idle is a while loop: written as a for loop, cl inlines CGeneral::GetRandomNumberInRange(0,
// 4) after it (weighted 45 against inlT 74), where the original calls its copy at 407180 (89 as a while).
void CTaskSimplePlayerOnFoot::PlayIdleAnimations(CPlayerPed *pPlayerPed)
{
    CAnimBlendAssociation *pAnim;
    CPad *pPad = pPlayerPed->GetPadFromPlayer();

    if (CWorld::Players[0].pPed && CWorld::Players[1].pPed)
        return;

    if (TheCamera.m_WideScreenOn || pPlayerPed->m_nPedFlags.bIsDucking || pPlayerPed->m_nPedFlags.bUsingMobilePhone ||
        pPlayerPed->GetPedIntelligence()->GetTaskHold(false) || pPad->IsDisabled() ||
        pPlayerPed->GetMoveState() > PEDMOVE_STILL ||
        (pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_PED && pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_FAT_PED &&
         pPlayerPed->m_motionAnimGroup != ANIM_PLAYER_MUSCLE_PED))
        pPad->SetInputOccured();

    // RV (#3296): libGTASA's aIdleAnims is a function-local static (DW_OP_addr, 933), but PC builds it on the stack,
    // and `static const` gives other bytes (sta, rvn, 2026-11-21)
    const int32 aIdleAnims[PLAYER_NUM_IDLE_ANIMS][2] = {{ANIM_PLAYER_IDLE1, ANIM_PLAYER_IDLES_PED},
                              {ANIM_PLAYER_IDLE2, ANIM_PLAYER_IDLES_PED},
                              {ANIM_PLAYER_IDLE3, ANIM_PLAYER_IDLES_PED},
                              {ANIM_PLAYER_IDLE4, ANIM_PLAYER_IDLES_PED}};
    static int32 timeLastIdlePlayed = 0;
    static int32 lastIdlePlayed = -1;
    CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[m_nPlayerIdlesAnimBlock];
    bool bFoundAnim;
    int32 howLongAgo = pPad->InputHowLongAgo();

    if (howLongAgo > PLAYER_IDLES_INPUT_TIME)
    {
        CStreaming::RequestAnimations(m_nPlayerIdlesAnimBlock, STRFLAG_DONTDELETE);
        if (pAnimBlock->m_loaded)
        {
            bFoundAnim = false;
            pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject());
            while (pAnim)
            {
                CAnimBlendHierarchy *pHier = pAnim->GetAnimHierarchy();
                int32 index = (int32)(pHier - CAnimManager::ms_aAnimations);
                if (index >= pAnimBlock->m_animIndex && index < pAnimBlock->m_animIndex + pAnimBlock->m_numAnims)
                {
                    bFoundAnim = true;
                    break;
                }
                pAnim = RpAnimBlendGetNextAssociation(pAnim);
            }
            if (!bFoundAnim)
            {
                if (!pPlayerPed->m_nPedFlags.bIsLooking && !pPlayerPed->m_nPedFlags.bIsRestoringLook &&
                    howLongAgo - timeLastIdlePlayed > PLAYER_IDLE_ANIM_INTERVAL)
                {
                int32 anim;
                do
                {
                    anim = CGeneral::GetRandomNumberInRange(0, PLAYER_NUM_IDLE_ANIMS);
                } while (lastIdlePlayed == anim);
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->GetRwObject(),
                                                     (AssocGroupId)aIdleAnims[anim][1],
                                                     (AnimationId)aIdleAnims[anim][0], 8.0f);
                pAnim->SetFlag(ABA_FLAG_USER2);
                timeLastIdlePlayed = howLongAgo;
                lastIdlePlayed = anim;
                // PASSED_STRAP3, CONTEXT_GLOBAL_SINGING
                if (CStats::GetStatValue(PASSED_STRAP3) != 0.0f &&
                    CTimer::GetTimeInMilliseconds() > PLAYER_SING_MIN_GAME_TIME)
                    pPlayerPed->Say(CONTEXT_GLOBAL_SINGING, 0, PLAYER_SING_PROBABILITY, false, false, false);
                }
            }
        }
    }
    else
    {
        if (pAnimBlock->m_loaded)
        {
            CStreaming::SetAnimationsAreDeletable(m_nPlayerIdlesAnimBlock);
            for (pAnim = RpAnimBlendClumpGetFirstAssociation((RpClump *)pPlayerPed->GetRwObject()); pAnim;
                 pAnim = RpAnimBlendGetNextAssociation(pAnim))
            {
                if (pAnim->IsFlagSet(ABA_FLAG_USER2))
                    pAnim->SetBlendDelta(-8.0f);
            }
        }
        timeLastIdlePlayed = 0;
    }
}

// This file's copy of CTaskSimpleFight::GetCurrentCommand (685740) is emitted for this function.
// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2193).
// public members read directly (m_pPedIntelligence, m_pEntLockOnTarget) where Android has
// GetPedIntelligence() and GetWeaponLockOnTarget(): each inline getter's result is one more symbol in C2's tables, and
// those numbers order the terms of the three-term sums here (the dot products and the break-fight distance's
// MagnitudeSqr), so with the getters the sums come out in other orders. m_pPlayerData is protected, and keeps its
// getter. With that, Android's constructors and DotProduct operand orders are the original's.
// (s24, 2026-11-13) Of the 128 getter/member subsets of the seven reads, two match: all seven members, and the same
// with the getter for the break-fight test's `->GetPosition()` read.
// (fmw) Android's line table puts every load of the three members on Ped.h's getter lines, none on TaskPlayer.cpp's.
// (tagm, 2026-11-16) So that read is Android's GetWeaponLockOnTarget() (libGTASA's 1118 keeps one inlined getter for
// the line's two reads, the second CSE'd away); the tag covers the other six reads.
// (gpd, 2026-11-16) libGTASA has an inlined getter entry at each of the six: GetPedIntelligence at 1022 (the fight
// task) and 1219 (the duck), GetWeaponLockOnTarget at 1072, 1093, 1118 (the break-fight test's first read) and 1203
// (the idle count's test). So the original called the getters there too. Not exact: a getter at either of the first
// two is 1100+ bytes off (from +20), and with those direct any getter among the other four is 6 bytes off (+56c);
// Android's ternary steps, its LimitRadianAngle(fStickAngle - Orientation), MIN and idle-test order don't help.
void CTaskSimplePlayerOnFoot::PlayerControlFighter(CPlayerPed *pPlayerPed)
{
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA reads this through GetPedIntelligence() (inlined record at 1022; its only row is
    // GetTaskFighting's, 1022:67, where an r15c splice of the member adds the load at 45; its DWARF declares
    // CPed::m_pPedIntelligence protected, Ped.h:670); with the getter cl 13 is 1131 bytes off from +20
    CTaskSimpleFight *pFightTask = pPlayerPed->m_pPedIntelligence->GetTaskFighting();
    if (pFightTask == NULL)
        return;

    bool bForceEndFight = false;
    if (CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->GetWeaponFireType() !=
        FIRETYPE_MELEE)
        bForceEndFight = true;
    float fStickX, fStickY, fStickAngle;
    float moveBlendRatio, diff;
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    fStickX = pPad->GetPedWalkLeftRight();
    fStickY = pPad->GetPedWalkUpDown();
    CVector2D vec2dStickVector(fStickX, fStickY);
    vec2dStickVector /= PAD_STICK_RANGE;
    float maxAccel = CTimer::GetTimeStep() * PLAYER_MOVE_BLEND_ACCEL;
    uint32 nBreakOutCommand = 0;

    if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
    {
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
            {
                vec2dStickVector.x =
                    moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                vec2dStickVector.y =
                    -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            }
            else
                vec2dStickVector = CVector2D(0.0f, 0.0f);
        }
    }
    // PC's mouse aiming where Android tests for a keyboard
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA calls GetWeaponLockOnTarget() here (inlined record at 1072, no main-file row at the
    // member's column; an r15c splice of the member adds one); with the getter cl 13 is 1151 bytes off from +20
    else if (pPlayerPed->m_pEntLockOnTarget || (CCamera::m_bUseMouse3rdPerson && pPad->GetTarget()))
    {
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            if (moveBlendRatio > 1.0f)
                moveBlendRatio = 1.0f;
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            vec2dStickVector.x = moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
            vec2dStickVector.y =
                -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
        }
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA calls GetWeaponLockOnTarget() here (inlined record at 1093, no main-file row at the
    // member's column; an r15c splice of the member adds one); with the getter here, or at any one, any pair or all
    // of the three tagged reads below, cl 13 is 6 bytes off at +56c: the break-fight MagnitudeSqr sum loads its
    // terms in another order
    if (pPlayerPed->m_pEntLockOnTarget || (CCamera::m_bUseMouse3rdPerson && pPad->GetTarget()))
    {
        diff = vec2dStickVector.y - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
        if (CMaths::Abs(diff) > maxAccel)
        {
            if (diff > 0.0f)
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y -= maxAccel;
        }
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = vec2dStickVector.y;
        diff = vec2dStickVector.x - pPlayerPed->GetPlayerData()->m_vecFightMovement.x;
        if (CMaths::Abs(diff) > maxAccel)
        {
            if (diff > 0.0f)
                pPlayerPed->GetPlayerData()->m_vecFightMovement.x += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.x -= maxAccel;
        }
        else
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = vec2dStickVector.x;

        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
        // libGTASA calls GetWeaponLockOnTarget() for the first test (inlined record at 1118; our
        // text's r15c compile has none, as clang folds the second call into this read; no row at the member's
        // column); see the tag on the first lock-on test
        if ((pPlayerPed->m_pEntLockOnTarget &&
             (pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition()).MagnitudeSqr() >
                 FIGHTER_LOCKON_BREAKFIGHT_DISTSQR &&
             pFightTask->GetCurrentCommand() < MCOMMAND_ATTACK_1) ||
            pPad->GetSprint() || bForceEndFight)
        {
            // PC has no block test for the quick end
            if (pPad->GetSprint())
                nBreakOutCommand = MCOMMAND_END_SPRINTAWAY;
            else if (vec2dStickVector.y < -FIGHTER_RUNAWAY_STICK)
                nBreakOutCommand = MCOMMAND_END_RUNAWAY;
            else
                nBreakOutCommand = MCOMMAND_END_QUICK;
        }
    }
    else
    {
        fStickAngle = CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY);
        moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 1.0f)
            moveBlendRatio = 1.0f;
        if (moveBlendRatio == 0.0f)
        {
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.y = 0.0f;
        }
        else if (vec2dStickVector.y <= 0.0f)
        {
            diff = -moveBlendRatio - pPlayerPed->GetPlayerData()->m_vecFightMovement.y;
            if (CMaths::Abs(diff) > maxAccel)
            {
                if (diff > 0.0f)
                    pPlayerPed->GetPlayerData()->m_vecFightMovement.y += maxAccel;
                else
                    pPlayerPed->GetPlayerData()->m_vecFightMovement.y -= maxAccel;
            }
            else
                pPlayerPed->GetPlayerData()->m_vecFightMovement.y = -moveBlendRatio;
            pPlayerPed->GetPlayerData()->m_vecFightMovement.x = 0.0f;
            fStickAngle -= TheCamera.Orientation;
            pPlayerPed->m_fDesiredHeading = CGeneral::LimitRadianAngle(fStickAngle);
        }

        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
        // libGTASA calls GetWeaponLockOnTarget() here (inlined record at 1203, rows 1203:6/43 as a
        // splice of the getter gives them; the member adds a row at its column); see the tag on the first lock-on test
        if (!pPlayerPed->m_pEntLockOnTarget && vec2dStickVector.y <= 0.0f &&
            pFightTask->GetCurrentCommand() < MCOMMAND_ATTACK_1)
            m_nFightIdleMoveCount += CTimer::GetTimeElapsedInMilliseconds();
        else
            m_nFightIdleMoveCount = 0;

        if (pPad->GetSprint() || pPad->GetDuck() || bForceEndFight || vec2dStickVector.y > 0.0f ||
            m_nFightIdleMoveCount >= FIGHTER_NOLOCK_BREAKFIGHT_COUNTER)
        {
            // libGTASA's rows: an `if(` calls GetSprint (1210:13) and the select sits on the next if's condition (1212:7).
            // A splice gives that only with a store in the first if (an empty one moves the select to the arm), which the
            // second overwrites.
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3759).
            // the stored value is in neither binary (both compilers drop the dead store, and any value
            // gives the same rows and bytes); SPRINTAWAY is invented, from the lock-on block's sprint test
            if (pPad->GetSprint())
                nBreakOutCommand = MCOMMAND_END_SPRINTAWAY;
            if (moveBlendRatio > FIGHTER_RUNAWAY_STICK)
                nBreakOutCommand = MCOMMAND_END_RUNAWAY;
            else
                nBreakOutCommand = MCOMMAND_END_QUICK;
            if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed))
            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
                // libGTASA reads this through GetPedIntelligence() (inlined record at 1219, only
                // SetTaskDuckSecondary's row 1219:39; the member adds a load row at 17); see the tag on the first
                // lock-on test
                pPlayerPed->m_pPedIntelligence->SetTaskDuckSecondary(0);
                nBreakOutCommand = MCOMMAND_END_DUCK;
            }
        }
    }

    if (nBreakOutCommand > 0)
        pFightTask->ControlFight(NULL, nBreakOutCommand);
    // PC tests the absolute value against 0
    else if (CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y) > 0.0f &&
             CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.y) >
                 CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x))
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.y < 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_FWD);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_BACK);
    }
    else if (CMaths::Abs(pPlayerPed->GetPlayerData()->m_vecFightMovement.x) > 0.0f)
    {
        if (pPlayerPed->GetPlayerData()->m_vecFightMovement.x > 0.0f)
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_RIGHT);
        else
            pFightTask->ControlFight(NULL, MCOMMAND_MOVE_LEFT);
    }
}

// Its first-person flag read (`shr ecx, 2; test cl, 1`) is Android's IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON). The
// 2-player heading branch builds its own vecDesiredDirection: cl keeps the sine and cosine in memory for it and
// reuses the outer one's slot.
void CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon(CPlayerPed *pPlayerPed)
{
    CTaskSimpleUseGun *pGunTask = pPlayerPed->GetPedIntelligence()->GetTaskUseGun();
    if (pGunTask == NULL)
        return;
    if (pPlayerPed->m_pAttachToEntity)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector(0.0f, 0.0f);
    if (pGunTask->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_FIRSTPERSON) &&
        !CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
    {
        // Android leaves the stick at 0 here
        if (TheCamera.Using1stPersonWeaponMode())
            vec2dStickVector = CVector2D(pPad->SniperModeMoveLeftRight(pPlayerPed), pPad->SniperModeMoveUpDown(pPlayerPed));
    }
    else
        vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= PAD_STICK_RANGE;

    if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
    {
        float moveBlendRatio = vec2dStickVector.Magnitude();
        if (moveBlendRatio > 0.0f)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                    moveBlendRatio = 0.0f;
                vec2dStickVector.x =
                    moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                vec2dStickVector.y =
                    -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            }
            else
            {
                pPlayerPed->m_fDesiredHeading = fStickAngle;
                CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
                if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                    moveBlendRatio = 0.0f;
                vec2dStickVector.x = 0.0f;
                vec2dStickVector.y = -moveBlendRatio;
            }
        }
        if (pPlayerPed->GetWeaponLockOnTarget())
        {
            CVector vecToTarget = pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition();
            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecToTarget.x, vecToTarget.y);
        }
    }

    float fTempMag = vec2dStickVector.Magnitude();
    if (fTempMag > 1.0f)
        vec2dStickVector /= fTempMag;
    pGunTask->ControlGunMove(&vec2dStickVector);

    if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed))
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);
}

void CTaskSimplePlayerOnFoot::PlayerControlDucked(CPlayerPed *pPlayerPed)
{
    // .data: PC's blend delta for standing up, where Android has 4.0f. A function-local static: the original has it
    // (8d2ff0) among this file's function statics in function order, after ProcessPlayerWeapon's and
    // PlayIdleAnimations', not in the file's own .data with the CTaskSimpleSwim statics (8d2fb8-8d2fe8). Where in the
    // function it's declared nothing shows
    // real name unknown: named from its use in CTaskSimplePlayerOnFoot::PlayerControlDucked (was unk_8d2ff0)
    static float fStandUpBlendDelta = 4.0f;
    CTaskSimpleDuck *pDuckTask = (CTaskSimpleDuck *)pPlayerPed->GetPedIntelligence()->GetTaskSecondaryDuck();
    if (pDuckTask == NULL)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2dStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown());
    vec2dStickVector /= PAD_STICK_RANGE;
    float moveBlendRatio = vec2dStickVector.Magnitude();
    if (pPlayerPed->m_pAttachToEntity)
        moveBlendRatio = 0.0f;
    else if (moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (pDuckTask->GetIsFinished() || pDuckTask->GetIsAborting())
        return;

    // PC also stands up on sprint, and its pad calls take no arguments
    if (pPad->DuckJustDown() || pPad->GetSprint() || pPad->JumpJustDown() || pPad->ExitVehicleJustDown() ||
        !CTaskSimpleDuck::CanPedDuck(pPlayerPed))
    {
        CAnimBlendAssociation *pAnim;
        pPlayerPed->GetPedIntelligence()->ClearTaskDuckSecondary();
        // RV (#3296): libGTASA's TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED is a function-local static (DIE order), but PC
        // stores the 1.5f as an immediate, and `static float` gives other bytes (nol5, rvn2, 2026-11-21)
        float TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED = 1.5f;
        if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() &&
            !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
        {
            if (moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, ANIM_STD_PED,
                                                     ANIM_STD_WEAPON_FWD, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
                CVector2D vecTempGunMove(1.0f, 0.0f);
                pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->ControlGunMove(&vecTempGunMove);
            }
        }
        else
        {
            if (pPad->GetSprint() && moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup,
                                                     ANIM_STD_RUN, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveState = PEDMOVE_RUN;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_RUN;
            }
            else if (moveBlendRatio > PLAYER_DUCK_STAND_UP_STICK)
            {
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, pPlayerPed->m_motionAnimGroup,
                                                     ANIM_STD_WALK, fStandUpBlendDelta);
                pAnim->SetFlag(ABA_FLAG_ISPLAYING);
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = TEST_PLAYER_BLEND_RUN_FROM_DUCK_SPEED;
                pPlayerPed->m_eMoveState = PEDMOVE_WALK;
                pPlayerPed->m_eMoveStateAnim = PEDMOVE_WALK;
            }
        }
    }
    // PC aims only with the target button
    else if (pPad->GetTarget() && !pPlayerPed->GetWeapon()->IsTypeMelee())
    {
        if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);
            if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                moveBlendRatio = 0.0f;
            vec2dStickVector.x = moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
            vec2dStickVector.y =
                -(moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward()));
            if (pPlayerPed->GetWeaponLockOnTarget())
            {
                CVector vecToTarget = pPlayerPed->GetWeaponLockOnTarget()->GetPosition() - pPlayerPed->GetPosition();
                pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecToTarget.x, vecToTarget.y);
            }
            else
                pPlayerPed->m_fDesiredHeading = fStickAngle;
        }
#if defined(PLATFORM_PSP)
        // aiming in first person (a scope, the camera, a rocket launcher) the analog stick looks (CPad::
        // SniperModeLookUpDown: the larger stick), so it doesn't crawl the ducked player about as well; standing, first
        // person doesn't move either (SniperModeMove*: bSniperAllowMovement)
        if (TheCamera.Using1stPersonWeaponMode())
            vec2dStickVector = CVector2D(0.0f, 0.0f);
#endif
        pDuckTask->ControlDuckMove(vec2dStickVector);
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
    }
    else
    {
        if (moveBlendRatio > 0.0)
        {
            float fStickAngle =
                CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2dStickVector.x, vec2dStickVector.y) -
                TheCamera.Orientation;
            fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
            pPlayerPed->m_fDesiredHeading = fStickAngle;
            if (!CGameLogic::IsPlayerAllowedToGoInThisDirection(
                    pPlayerPed, CVector(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f), 0.0f))
                moveBlendRatio = 0.0f;
        }
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        pDuckTask->ControlDuckMove(CVector2D(0.0f, -moveBlendRatio));
    }
}

void CTaskSimplePlayerOnFoot::PlayerControlZelda(CPlayerPed *pPlayerPed, const bool bMoveOnly)
{
    // PC reads the camera's orientation before anything else.
    // Accepted as the original's: ME, mobile edited the function here
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
    // libGTASA's DWARF has no fCamOrientation (Android subtracts TheCamera.Orientation in place, as
    // libGTASA's code does); read there, cl's code differs from +1f7. libGTASA's version of this function was edited
    // for mobile (its phone test, bUsingPhone and pTaskPrimary), so PC's text may differ here
    float fCamOrientation = TheCamera.Orientation;
    pPlayerPed->GetPlayerData()->m_vecFightMovement = CVector2D(0.0f, 0.0f);
    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    float moveBlendRatio;
    float fStickX = pPad->GetPedWalkLeftRight();
    float fStickY = pPad->GetPedWalkUpDown();
    // Accepted as the original's, one of equal forms: class T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2933).
    // The bare braces give vec2DStickVector libGTASA's block scope (DWARF 1450); there the block is the attach test's
    // else arm (rows 1446-1451, two tabs in), but PC reads the stick and its magnitude before it tests the
    // attachment, so no arm can hold it. The alternative, vec2DStickVector at function level, gives the same bytes.
    {
        CVector2D vec2DStickVector(fStickX, fStickY);
        moveBlendRatio = vec2DStickVector.Magnitude() / PLAYER_STICK_PER_MOVE_BLEND;
    }
    // PC keeps the stick when attached
    if (pPlayerPed->m_pAttachToEntity)
        moveBlendRatio = 0.0f;
    if (pPad->GetPedWalk() && moveBlendRatio > 1.0f)
        moveBlendRatio = 1.0f;

    if (moveBlendRatio > 0.0f)
    {
        float fStickAngle =
            CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -fStickX, fStickY) - fCamOrientation;
        fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
        pPlayerPed->m_fDesiredHeading = fStickAngle;
        if (CGameLogic::IsPlayerAllowedToGoInThisDirection(
                pPlayerPed, CVector(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f), 0.0f))
        {
            float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
            else if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio < -maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio -= maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        }
        else
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
    }
    else
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;

    if (!CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
        !(pPlayerPed->m_pGroundPhysical && pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMass &&
          !pPlayerPed->m_pGroundPhysical->m_nPhysicalFlags.bInfiniteMassFixed) &&
        !(pPlayerPed->GetPedIntelligence()->GetTaskHold(false) &&
          pPlayerPed->GetPedIntelligence()->GetTaskHold(false)->GetIsAnimPlaying()))
    {
        CAnimBlendAssocGroup *pAssocGroup = CAnimManager::GetAnimBlendAssoc(pPlayerPed->m_motionAnimGroup);
        if (!pPlayerPed->GetPlayerData()->m_bPlayerSprintDisabled &&
            !g_surfaceInfos.CantSprintOn(pPlayerPed->m_LastMaterialToHaveBeenStandingOn) &&
            pAssocGroup->GetAnimation(ANIM_STD_RUN)->GetAnimHierarchy() !=
                pAssocGroup->GetAnimation(ANIM_STD_RUNFAST)->GetAnimHierarchy())
        {
            if (pPlayerPed->ControlButtonSprint(SPRINT_ON_FOOT) >= 1.0f)
                pPlayerPed->m_eMoveState = PEDMOVE_SPRINT;
        }
        else if (pPad->GetSprint())
            pPlayerPed->m_eMoveState = PEDMOVE_RUN;
    }

    pPlayerPed->SetRealMoveAnim();
    // The DWARF's names, both unused: leftovers of a skating move
    CAnimBlendAssociation *pSkateLeft =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->GetRwObject(), PLAYER_SKATE_LEFT_ANIM);
    CAnimBlendAssociation *pSkateRight =
        RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->GetRwObject(), PLAYER_SKATE_RIGHT_ANIM);

    if (pPad->DuckJustDown() && CTaskSimpleDuck::CanPedDuck(pPlayerPed) && !bMoveOnly)
        pPlayerPed->GetPedIntelligence()->SetTaskDuckSecondary(0);

    // one test: libGTASA has the camera modes on a leading-&& line of this if (1523:2, the || chain at 1524:2) and
    // ClearWeaponTarget at depth 2 (1530:15)
    if (!bMoveOnly && !pPlayerPed->m_nPedFlags.bIsInTheAir &&
        !CWeaponInfo::GetWeaponInfo(pPlayerPed->GetWeapon()->GetWeaponType(), WEAPONSKILL_STD)->IsWeaponFlagSet(WEAPONINFO_HEAVY) &&
        pPad->JumpJustDown() && !pPad->GetTarget() && !pPlayerPed->m_pAttachToEntity &&
        !(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA))
    {
        pPlayerPed->ClearWeaponTarget();
        if (pPlayerPed->GetPedIntelligence()->GetTaskActive() &&
            pPlayerPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_COMPLEX_JUMP)
            pPlayerPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexJump(0), false);
    }

    PlayIdleAnimations(pPlayerPed);
    pPlayerPed->m_ik.SetFlag(PEDIK_SLOPE_PITCH);
}

bool CTaskSimplePlayerOnFoot::ProcessPed(CPed *pPed)
{
    CPlayerPed *pPlayerPed = (CPlayerPed *)pPed;
    if (pPlayerPed->GetPadFromPlayer())
    {
        bool bWasMoving = pPlayerPed->GetMoveState() >= PEDMOVE_WALK;
        if (pPlayerPed->GetWeapon()->GetWeaponType() == WEAPONTYPE_CHAINSAW &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting() &&
            pPlayerPed->GetPedIntelligence()->GetTaskFighting()->GetCurrentMove() == MATTACK_MOVING)
            bWasMoving = true;

        pPlayerPed->SetMoveState(PEDMOVE_STILL);

        if (pPlayerPed->m_nPedFlags.bIsDucking)
            PlayerControlDucked(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskFighting() && !bWasMoving)
            PlayerControlFighter(pPlayerPed);
        else if (pPlayerPed->GetPedIntelligence()->GetTaskUseGun() &&
                 pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo() &&
                 !pPlayerPed->GetPedIntelligence()->GetTaskUseGun()->GetWeaponInfo()->IsWeaponFlagSet(WEAPONINFO_AIMWITHARM))
            PlayerControlZeldaWeapon(pPlayerPed);
        else
            PlayerControlZelda(pPlayerPed, false);

        ProcessPlayerWeapon(pPlayerPed);
    }
    m_nLastFrameProcessed = CTimer::m_FrameCounter;
    return false;
}

CTaskSimpleSwim::CTaskSimpleSwim(const CVector *pTargetPos, CPed *pTargetPed)
    : CTaskSimple(),
      m_bAddedIdleAnim(false),
      m_bAnimsReferenced(false),
      m_fControlSpeed(-1.0f),
      m_fDiveAngle(0.0f),
      m_fRollAngle(0.0f),
      m_vecTargetPos(0.0f, 0.0f, 0.0f),
      m_fPitchTorso(0.0f),
      m_fRollTorso(0.0f),
      m_fStopTimer(0.0f),
      m_fDiveSurfaceSpeed(0.0f),
      m_pClimbEnt(NULL),
      m_pTargetPed(pTargetPed),
      m_nSwimTimer(0)
{
    m_nSwimState = SWIM_IDLE;
    m_nSwimAnim = ANIM_STD_NUM;
    if (pTargetPos)
        m_vecTargetPos = *pTargetPos;
    if (m_pTargetPed)
        REGREF(m_pTargetPed, (CEntity **)&m_pTargetPed);
    m_pFxSys = NULL;
    m_playedDiveSplash = false;
    fDistanceOffset = 0.0f;
}

CTaskSimpleSwim::~CTaskSimpleSwim()
{
    if (m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        CAnimManager::RemoveAnimBlockRef(blockIndex);
    }
    TIDYREF(m_pClimbEnt, &m_pClimbEnt);
    if (m_pTargetPed)
        m_pTargetPed->CleanUpOldReference((CEntity **)&m_pTargetPed);
}

bool CTaskSimpleSwim::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 1000.0f);
        // Android calls SetMoveState, which is out of line on PC (CPed::SetMoveState): this stores it directly
        pPed->m_eMoveState = PEDMOVE_STILL;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        if (m_nSwimAnim != ANIM_STD_NUM)
        {
            CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nSwimAnim);
            if (pAnim)
                pAnim->SetBlendDelta(-1000.0f);
        }
        pPed->RestoreHeadingRate();
    }
    else if (pEvent)
    {
        // Android has `> E_PRIORITY_KNOCK_OFF_BIKE`, which cl compiles to `cmp 0x46; jg`: PC's `cmp 0x47; jge` is this
        if (pEvent->GetEventPriority() >= E_PRIORITY_SCRIPT_COMMAND_SP ||
            (pEvent->GetEventType() == CEventTypes::EVENT_DAMAGE && ((CEventDamage *)pEvent)->HasKilledPed() &&
             ((CEventDamage *)pEvent)->m_bWitnessedFirstHand))
        {
            DestroyFxSystem();
            return true;
        }
        return false;
    }
    else
        return false;
    DestroyFxSystem();
    return true;
}

// Returns from each branch as Android does, which gives the original's zero register (ebp). The parentheses round the
// gasp test's product put its fcomp ahead of the call's `add esp, 4`, and the move blend ratio is tested against
// SWIM_PLAYER_TARGET_RANGE (the original reads that constant, not a literal 0.5f).
bool CTaskSimpleSwim::ProcessPed(CPed *pPed)
{
    if (m_pClimbEnt)
    {
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE, 8.0f);
        pPed->m_eMoveState = PEDMOVE_STILL;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        DestroyFxSystem();
        return true;
    }

    if (m_fStopTimer > SWIM_STOP_TIME || pPed->m_nPedFlags.bInVehicle)
    {
        CAnimBlendAssociation *pAnim = NULL;
        if (m_nSwimAnim != ANIM_STD_NUM)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, m_nSwimAnim);
        AnimationId nAddAnimId = ANIM_STD_IDLE;
        pPed->m_eMoveStateAnim = PEDMOVE_STILL;
        pPed->m_eMoveState = PEDMOVE_STILL;
        if (pAnim)
        {
            if (pAnim->GetAnimId() == ANIM_STD_CLIMB_GRAB)
                pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
            else
                pAnim->SetBlendDelta(-4.0f);

            if (m_nSwimAnim == ANIM_SWIM_BREAST)
            {
                nAddAnimId = ANIM_STD_WALK;
                pPed->m_eMoveStateAnim = PEDMOVE_WALK;
                pPed->m_eMoveState = PEDMOVE_WALK;
            }
            else if (m_nSwimAnim == ANIM_SWIM_CRAWL)
            {
                nAddAnimId = ANIM_STD_RUN;
                pPed->m_eMoveStateAnim = PEDMOVE_RUN;
                pPed->m_eMoveState = PEDMOVE_RUN;
            }
        }
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, nAddAnimId, 4.0f);
        pPed->RestoreHeadingRate();
        DestroyFxSystem();
        return true;
    }

    pPed->m_nPedFlags.bIsInTheAir = false;

    if (pPed->IsPlayer())
    {
        if (m_nSwimTimer > 0 && m_nSwimState != SWIM_UNDERWATER)
        {
            ProcessControlAI(pPed);
            if (m_nSwimTimer > CTimer::GetTimeElapsedInMilliseconds())
                m_nSwimTimer -= CTimer::GetTimeElapsedInMilliseconds();
            else
                m_nSwimTimer = 0;
            pPed->GetPlayerData()->m_moveBlendRatio = (m_vecTargetPos - pPed->GetPosition()).Magnitude2D();
            if (pPed->GetPlayerData()->m_moveBlendRatio < SWIM_PLAYER_TARGET_RANGE)
            {
                pPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup, ANIM_STD_IDLE,
                                             4.0f);
                pPed->RestoreHeadingRate();
                DestroyFxSystem();
                return true;
            }
            if (pPed->GetPlayerData()->m_moveBlendRatio > 1.0)
                pPed->GetPlayerData()->m_moveBlendRatio = 1.0f;
        }
        else
        {
            ProcessControlInput((CPlayerPed *)pPed);
            m_nSwimTimer = 0;
        }

        bool bUnderWater = false;
        float fUseBreathRate = 1.0f;
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            bUnderWater = true;
            CAnimBlendAssociation *pAnim =
                RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
            if (pAnim)
                fUseBreathRate = 1.0f + pAnim->GetSpeed() * pAnim->GetBlendAmount();
        }
        ((CPlayerPed *)pPed)->HandlePlayerBreath(bUnderWater, fUseBreathRate);

        // CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP
        if (m_bAddedIdleAnim && m_nSwimState != SWIM_UNDERWATER &&
            pPed->GetPlayerData()->m_fBreath < (CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER) * 0.5f))
            pPed->Say(CONTEXT_GLOBAL_PAIN_CJ_SWIM_GASP, 0, 1.0f, false, false, false);

        pPed->SetMoveState(PEDMOVE_NONE);
    }
    else
    {
        ProcessControlAI(pPed);
        if (m_nSwimState == SWIM_UNDERWATER)
        {
            CPedDamageResponseCalculator damageResponseCalculator(NULL, CTimer::GetTimeStep(), WEAPONTYPE_DROWNING,
                                                                  PED_SPHERE_CHEST, false);
            CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_DROWNING, PED_SPHERE_CHEST, 0, false,
                               pPed->m_nPedFlags.bInVehicle);
            if (event.AffectsPed(pPed))
                damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
            else
                event.GetDamageResponseData().SetDamageCalculated();
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    ProcessSwimAnims(pPed);
    ProcessSwimmingResistance(pPed);
    ProcessEffects(pPed);
    return false;
}

// PC: only idle and breast stroke can jump or dive (with the fire button), the mouse takes the keyboard's place, the
// pitch isn't inverted by a setting, and the roll and dive return at the same rate.
// Where it differs from Android's source, each read off the asm:
// - the torso pitch's clamp is assigned to fTorsoPitchAdd first (the clamped value stays on the x87 stack under the
//   product and is popped after the store);
// - the move blend ratio's acceleration limit is an if and else storing to the player's data, as in
//   PlayerControlFighter (`fadd` of the old ratio onto maxAccel in one arm, an integer copy of moveBlendRatio in the
//   other), where Android assigns moveBlendRatio and stores once. That is what keeps moveBlendRatio in memory and the
//   stick's x on the x87 stack through the surface strokes, and pPad in edi;
// - the ratio's fall-off is MAX(0.0f, ...) (`fld 0.0; fcomp st(1)`);
// - a direction the player may not go in zeroes moveBlendRatio before the stick (the store order).
// The stick is scaled with Android's `CVector2D(...) / 128.0f` on its declaration line (libGTASA inlines operator/ at
// 1944, the declaration's line, where `/= 128.0f` on a line of its own had stood in for it). With it, all fourteen
// player-data reads are Android's GetPlayerData() (libGTASA inlines it at 1938, 1954, 2060, 2124, 2166, 2173 and 2202;
// the other reads' loads are CSE'd), where `/=` needed the first four as direct m_pPlayerData reads (#2193).
void CTaskSimpleSwim::ProcessControlInput(CPlayerPed *pPlayerPed)
{
    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
    {
        pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        return;
    }

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    CVector2D vec2DStickVector = CVector2D(pPad->GetPedWalkLeftRight(), pPad->GetPedWalkUpDown()) / PAD_STICK_RANGE;
    float moveBlendRatio = vec2DStickVector.Magnitude();

    if (m_nSwimState < SWIM_CRAWL)
    {
        if (pPad->JumpJustDown())
            m_nSwimState = SWIM_JUMP;
        else if (pPad->WeaponJustDown(pPlayerPed))
        {
            m_nSwimState = SWIM_DIVE;
            pPlayerPed->GetPlayerData()->m_moveBlendRatio = 0.0f;
        }
    }

    switch (m_nSwimState)
    {
    case SWIM_DIVE:
        if (m_fDiveSurfaceSpeed > 0.0f)
            m_fDiveSurfaceSpeed = 0.0f;
        break;
    case SWIM_UNDERWATER:
        if (CCamera::m_bUseMouse3rdPerson)
        {
            CVector vecCamFront = TheCamera.Cams[TheCamera.ActiveCam].Front;
            if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            {
                vecCamFront *= -1.0f;
                vecCamFront.z = 0.0f;
            }

            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-vecCamFront.x, vecCamFront.y);

            vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
            if (vec2DStickVector.x > PI)
                vec2DStickVector.x -= TWOPI;
            else if (vec2DStickVector.x < -PI)
                vec2DStickVector.x += TWOPI;

            vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * SWIM_MOUSE_STICK_SCALE));

            m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
            m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            float fCameraDiveAngle = CMaths::ASin(vecCamFront.z);
            vec2DStickVector.y = fCameraDiveAngle - m_fDiveAngle;

            vec2DStickVector.y = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.y * SWIM_MOUSE_STICK_SCALE));

            if (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y > 0.0f)
                m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

            float fTorsoPitchAdd = vec2DStickVector.y;
            fTorsoPitchAdd += CLAMP(m_fRollAngle / SWIM_PITCHROLL_SCALE_MAX, -1.0f, 1.0f) * SWIM_TORSO_PITCH_RATE *
                              vec2DStickVector.x;
            fTorsoPitchAdd = CLAMP(fTorsoPitchAdd, -1.0f, 1.0f);
            m_fPitchTorso += CTimer::GetTimeStep() * SWIM_TORSO_PITCH_RATE * fTorsoPitchAdd;
        }
        else if (moveBlendRatio > 0.0f)
        {
            vec2DStickVector /= moveBlendRatio;

            pPlayerPed->m_fDesiredHeading += CTimer::GetTimeStep() * SWIM_HEADING_RATE * vec2DStickVector.x;
            if (pPlayerPed->m_fDesiredHeading > PI)
                pPlayerPed->m_fDesiredHeading -= TWOPI;
            else if (pPlayerPed->m_fDesiredHeading < -PI)
                pPlayerPed->m_fDesiredHeading += TWOPI;

            m_fRollAngle += SWIM_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();
            m_fRollTorso += SWIM_TORSO_ROLL_RATE * vec2DStickVector.x * CTimer::GetTimeStep();

            if (m_fDiveSurfaceSpeed == 0.0f || vec2DStickVector.y > 0.0f)
                m_fDiveAngle += SWIM_PITCH_RATE * vec2DStickVector.y * CTimer::GetTimeStep();

            float fTorsoPitchAdd = vec2DStickVector.y;
            fTorsoPitchAdd += CLAMP(m_fRollAngle / SWIM_PITCHROLL_SCALE_MAX, -1.0f, 1.0f) * SWIM_TORSO_PITCH_RATE *
                              vec2DStickVector.x;
            fTorsoPitchAdd = CLAMP(fTorsoPitchAdd, -1.0f, 1.0f);
            m_fPitchTorso += CTimer::GetTimeStep() * SWIM_TORSO_PITCH_RATE * fTorsoPitchAdd;
        }

        m_fDiveAngle += CTimer::GetTimeStep() * SWIM_DIVE_GO_VERT;

        m_fDiveAngle = CLAMP(m_fDiveAngle, -SWIM_MAX_DIVE_ANGLE * PI / 180.0f, SWIM_MAX_DIVE_ANGLE * PI / 180.0f);

        if (pPlayerPed->GetPlayerData()->m_fSprintEnergy <= 0.0f)
            pPlayerPed->GetPlayerData()->m_fSprintEnergy = SWIM_UWATER_MIN_SPRINT_ENERGY;

        pPlayerPed->ControlButtonSprint(SPRINT_UNDER_WATER);
        break;
    case SWIM_IDLE:
    case SWIM_BREAST:
    case SWIM_CRAWL:
    {
        bool b2PlayerControls = false;
        if (CGameLogic::IsPlayerUse2PlayerControls(pPlayerPed))
        {
            b2PlayerControls = true;
            if (moveBlendRatio > 0.0f)
            {
                float fStickAngle =
                    CGeneral::GetRadianAngleBetweenPoints(0.0f, 0.0f, -vec2DStickVector.x, vec2DStickVector.y);
                fStickAngle = fStickAngle - TheCamera.Orientation;
                fStickAngle = CGeneral::LimitRadianAngle(fStickAngle);
                CVector vecDesiredDirection(-CMaths::Sin(fStickAngle), CMaths::Cos(fStickAngle), 0.0f);

                if (fStickAngle > pPlayerPed->m_fCurrentHeading + PI)
                    fStickAngle -= TWOPI;
                else if (fStickAngle < pPlayerPed->m_fCurrentHeading - PI)
                    fStickAngle += TWOPI;

                fStickAngle -= pPlayerPed->m_fCurrentHeading;
                if (fStickAngle > 1.0f)
                    fStickAngle = 1.0f;
                else if (fStickAngle < -1.0f)
                    fStickAngle = -1.0f;

                pPlayerPed->m_fDesiredHeading =
                    pPlayerPed->m_fCurrentHeading + CTimer::GetTimeStep() * SWIM_HEADING_RATE_2PLAYER * fStickAngle;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                if (CGameLogic::IsPlayerAllowedToGoInThisDirection(pPlayerPed, vecDesiredDirection, 0.0f))
                {
                    vec2DStickVector.x =
                        moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetRight());
                    vec2DStickVector.y =
                        -moveBlendRatio * DotProduct(vecDesiredDirection, pPlayerPed->GetMatrix().GetForward());
                }
                else
                {
                    moveBlendRatio = 0.0f;
                    vec2DStickVector.x = 0.0f;
                    vec2DStickVector.y = 0.0f;
                }
            }
        }

        if (CCamera::m_bUseMouse3rdPerson)
        {
            pPlayerPed->m_fDesiredHeading = CMaths::ATan2(-TheCamera.Cams[TheCamera.ActiveCam].Front.x,
                                                          TheCamera.Cams[TheCamera.ActiveCam].Front.y);
            if (TheCamera.GetLookDirection() != LOOKING_FORWARD)
            {
                pPlayerPed->m_fDesiredHeading += PI;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
            }

            moveBlendRatio = -vec2DStickVector.y;

            float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;

            vec2DStickVector.x = -(pPlayerPed->m_fDesiredHeading - pPlayerPed->m_fCurrentHeading);
            if (vec2DStickVector.x > PI)
                vec2DStickVector.x -= TWOPI;
            else if (vec2DStickVector.x < -PI)
                vec2DStickVector.x += TWOPI;

            vec2DStickVector.x = CMaths::Min(1.0f, CMaths::Max(-1.0f, vec2DStickVector.x * SWIM_MOUSE_STICK_SCALE));
        }
        else if (moveBlendRatio > 0.0f)
        {
            if (!b2PlayerControls)
            {
                pPlayerPed->m_fDesiredHeading += CTimer::GetTimeStep() * SWIM_HEADING_RATE * vec2DStickVector.x;
                if (pPlayerPed->m_fDesiredHeading > PI)
                    pPlayerPed->m_fDesiredHeading -= TWOPI;
                else if (pPlayerPed->m_fDesiredHeading < -PI)
                    pPlayerPed->m_fDesiredHeading += TWOPI;

                if (m_nSwimState == SWIM_IDLE)
                    moveBlendRatio = -vec2DStickVector.y;
                else if (vec2DStickVector.y > 0.0f)
                    moveBlendRatio -= vec2DStickVector.y;

                if (moveBlendRatio < 0.0f)
                    moveBlendRatio = 0.0f;
            }

            float maxAccel = PLAYER_MOVE_BLEND_ACCEL * CTimer::GetTimeStep();
            if (moveBlendRatio - pPlayerPed->GetPlayerData()->m_moveBlendRatio > maxAccel)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio += maxAccel;
            else
                pPlayerPed->GetPlayerData()->m_moveBlendRatio = moveBlendRatio;
        }
        else
        {
            if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > 0.0f)
                pPlayerPed->GetPlayerData()->m_moveBlendRatio =
                    MAX(0.0f, pPlayerPed->GetPlayerData()->m_moveBlendRatio -
                                  SWIM_MOVE_BLEND_FALL_OFF * CTimer::GetTimeStep());
        }

        m_fRollTorso += CTimer::GetTimeStep() * SURFACE_TORSO_ROLL_RATE * vec2DStickVector.x;
        if (m_nSwimState == SWIM_CRAWL)
            m_fRollAngle += CTimer::GetTimeStep() * SURFACE_ROLL_RATE * vec2DStickVector.x;
        else if (m_nSwimState == SWIM_BREAST)
            m_fPitchTorso += CMaths::Abs(vec2DStickVector.x) * CTimer::GetTimeStep() * SURFACE_TORSO_PITCH_RATE;

        if (m_nSwimState == SWIM_CRAWL)
        {
            float fWaterZ1 = 0.0f, fWaterZ2 = 0.0f;
            CVector vec1 = pPlayerPed->GetPosition() + pPlayerPed->GetMatrix().GetForward();
            CVector vec2 = pPlayerPed->GetPosition() - pPlayerPed->GetMatrix().GetForward();
            if (CWaterLevel::GetWaterLevel(vec1.x, vec1.y, vec1.z, &fWaterZ1, true, NULL) &&
                CWaterLevel::GetWaterLevel(vec2.x, vec2.y, vec2.z, &fWaterZ2, true, NULL))
                m_fDiveAngle = CMaths::ATan2(fWaterZ1 - fWaterZ2, 2.0f) * SURFACE_DIVE_ANGLE_MULT;
        }

        if (pPlayerPed->ControlButtonSprint(SPRINT_ON_WATER) >= 1.0f)
            m_nSwimState = SWIM_CRAWL;
        else if (pPlayerPed->GetPlayerData()->m_moveBlendRatio > SWIM_BREAST_MIN_MOVE_BLEND)
            m_nSwimState = SWIM_BREAST;
        else
            m_nSwimState = SWIM_IDLE;
        break;
    }
    }

    float fReturnRate = 0.95f;
    if (m_nSwimState != SWIM_UNDERWATER && m_nSwimState != SWIM_CRAWL)
        fReturnRate = SWIM_TRANSITION_RETURN_RATE;
    else
        fReturnRate = SWIM_ROLL_RETURN_RATE;

    if (m_fRollAngle > SWIM_MIN_RETURN_ANGLE || m_fRollAngle < -SWIM_MIN_RETURN_ANGLE)
        m_fRollAngle *= CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
    else
        m_fRollAngle = 0.0f;

    if (m_nSwimState != SWIM_UNDERWATER && m_nSwimState != SWIM_CRAWL)
    {
        if (m_fDiveAngle > SWIM_MIN_RETURN_ANGLE || m_fDiveAngle < -SWIM_MIN_RETURN_ANGLE)
            m_fDiveAngle *= CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
        else
            m_fDiveAngle = 0.0f;
    }

    if (m_nSwimState != SWIM_DIVE && m_nSwimState != SWIM_JUMP)
        fReturnRate = SWIM_TORSO_RETURN_RATE;
    else
        fReturnRate = SWIM_TRANSITION_RETURN_RATE;

    if (m_fRollTorso > SWIM_MIN_RETURN_ANGLE || m_fRollTorso < -SWIM_MIN_RETURN_ANGLE ||
        m_fPitchTorso > SWIM_MIN_RETURN_ANGLE || m_fPitchTorso < -SWIM_MIN_RETURN_ANGLE)
    {
        fReturnRate = CMaths::Pow(fReturnRate, CTimer::GetTimeStep());
        m_fRollTorso *= fReturnRate;
        m_fPitchTorso *= fReturnRate;
    }
    else
    {
        m_fRollTorso = 0.0f;
        m_fPitchTorso = 0.0f;
    }

    if (m_nSwimState == SWIM_BREAST)
        pPlayerPed->HandleSprintEnergy(false, SWIM_BREAST_SPRINT_RECOVER_RATE);
    else if (m_nSwimState != SWIM_CRAWL)
        pPlayerPed->HandleSprintEnergy(false, 1.0f);
}

void CTaskSimpleSwim::ProcessControlAI(CPed *pPed)
{
    m_nSwimState = SWIM_IDLE;
    if (m_pTargetPed)
    {
        CVector vecDirn = m_pTargetPed->GetPosition() - pPed->GetPosition();
        vecDirn.Normalise();
        if (fDistanceOffset == 0.0f)
            fDistanceOffset = (CGeneral::GetRandomNumber() & SWIM_FOLLOW_DIST_RANDOM_MASK) * SWIM_FOLLOW_DIST_STEP +
                              SWIM_FOLLOW_DIST_MIN;
        m_vecTargetPos = m_pTargetPed->GetPosition() - fDistanceOffset * vecDirn;
    }

    bool bFollowingPlayer = false;
    if (m_vecTargetPos.x != 0.0f || m_vecTargetPos.y != 0.0f || m_vecTargetPos.z != 0.0f)
    {
        pPed->m_fDesiredHeading =
            CMaths::ATan2(-(m_vecTargetPos - pPed->GetPosition()).x, (m_vecTargetPos - pPed->GetPosition()).y);
        float fTargetRange = SWIM_AI_TARGET_RANGE;
        if (pPed->IsPlayer())
            fTargetRange = SWIM_PLAYER_TARGET_RANGE;
        if ((m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > fTargetRange)
        {
            m_nSwimState = SWIM_BREAST;
            if (m_pTargetPed && CPedGroups::GetPedsGroup(pPed) &&
                CPedGroups::GetPedsGroup(pPed)->GetGroupMembership()->GetLeader() == m_pTargetPed)
            {
                bFollowingPlayer = true;
                if (m_pTargetPed->GetPedIntelligence()->GetTaskSwim() &&
                    m_pTargetPed->GetPedIntelligence()->GetTaskSwim()->m_nSwimState == SWIM_CRAWL &&
                    (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > SWIM_FOLLOW_CRAWL_DIST)
                    m_nSwimState = SWIM_CRAWL;
            }
            else if (m_fControlSpeed > 1.0f &&
                     (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() > SWIM_AI_CRAWL_DIST)
                m_nSwimState = SWIM_CRAWL;
        }
    }

    if (m_pTargetPed && m_pTargetPed->GetIsStanding() && !m_pTargetPed->m_nPhysicalFlags.bIsInWater)
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + SWIM_CLIMB_TEST_FRAME_OFFSET) &
             SWIM_CLIMB_TEST_FRAME_MASK) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }
    else if (pPed->m_nPedFlags.bCanClimbOntoBoat && !m_pTargetPed->m_nPhysicalFlags.bIsInWater &&
             (m_vecTargetPos - pPed->GetPosition()).Magnitude2D() < SWIM_CLIMB_ONTO_BOAT_DIST)
    {
        if (((CTimer::m_FrameCounter + pPed->RandomSeed + SWIM_CLIMB_TEST_FRAME_OFFSET) &
             SWIM_CLIMB_TEST_FRAME_MASK) == 0 &&
            CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true))
            m_nSwimState = SWIM_JUMP;
    }

    m_fRollTorso = 0.0f;
    m_fPitchTorso = 0.0f;
    // libGTASA's DWARF lists it before `this`: a function-local static (L2321)
    static float SWIM_AI_PED_MOVESPEED_MULT = 0.5f;
    if (!bFollowingPlayer && !pPed->IsPlayer() && m_fControlSpeed < 0.0f)
        pPed->m_extractedVelocity *= SWIM_AI_PED_MOVESPEED_MULT;
}

// Each missing anim's `m_nSwimState = SWIM_IDLE` is the else of a test for the anim: written as Android's `if (pAnim ==
// NULL)`, cl stores the register it has just tested (`mov [edi + 0Ah], ax`) and the six stores don't merge.
void CTaskSimpleSwim::ProcessSwimAnims(CPed *pPed)
{
    CAnimBlendAssociation *pIdle = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_IDLE_SWIM);
    if (!m_bAddedIdleAnim)
    {
        if (pIdle == NULL)
            pIdle = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);
        if (pIdle && pIdle->GetBlendAmount() >= 1.0f)
            m_bAddedIdleAnim = true;
        RpAnimBlendClumpSetBlendDeltas((RpClump *)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL, -8.0f);
        if (pPed->GetWeapon()->m_pWeaponFxSys)
        {
            pPed->GetWeapon()->m_pWeaponFxSys->Kill();
            pPed->GetWeapon()->m_pWeaponFxSys = NULL;
        }
        float fWaterZPos = 0.0f;
        if (pPed->IsPlayer() && m_nSwimState == SWIM_IDLE &&
            CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z, &fWaterZPos,
                                       true, NULL))
        {
            if (pPed->GetPosition().z < fWaterZPos - SWIM_START_UWATER_DEPTH)
                m_nSwimState = SWIM_UNDERWATER;
        }
    }
    else if (pIdle && pIdle->GetBlendAmount() < 1.0f && pIdle->GetBlendDelta() <= 0.0f)
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_IDLE_SWIM, 8.0f);

    if (!m_bAnimsReferenced)
    {
        CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(ANIM_SWIM_PED)->GetAnimBlock();
        if (pAnimBlock == NULL)
            pAnimBlock = CAnimManager::GetAnimationBlock(CAnimManager::GetAnimBlockName(ANIM_SWIM_PED));
        int32 blockIndex = (int32)(pAnimBlock - CAnimManager::ms_aAnimBlocks);
        if (pAnimBlock->m_loaded != true)
            CStreaming::RequestAnimations(blockIndex, STRFLAG_FORCE_LOAD);
        else
        {
            CAnimManager::AddAnimBlockRef(blockIndex);
            m_bAnimsReferenced = true;
        }
    }

    if (!m_bAddedIdleAnim || !m_bAnimsReferenced)
        return;

    CAnimBlendAssociation *pAnim;
    switch (m_nSwimState)
    {
    case SWIM_JUMP:
        if (m_nSwimAnim == ANIM_SWIM_JUMP)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP);
            if (pAnim)
            {
                if (pAnim->GetCurrentTime() + pAnim->GetTimeStep() >=
                    pAnim->GetTotalTime() * SWIM_JUMP_TIME_TO_ADD_GRAB_ANIM)
                {
                    pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_CLIMB_GRAB,
                                                         8.0f);
                    pAnim->SetFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                    m_nSwimAnim = ANIM_STD_CLIMB_GRAB;
                }
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        else if (m_nSwimAnim == ANIM_STD_CLIMB_GRAB)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
            if (pAnim)
            {
                float fWaterZPos = 0.0f;
                if (CWaterLevel::GetWaterLevel(pPed->GetPosition().x, pPed->GetPosition().y, pPed->GetPosition().z,
                                               &fWaterZPos, true, NULL) &&
                    fWaterZPos > pPed->GetPosition().z + SWIM_CLIMB_GRAB_MAX_DEPTH)
                    m_nSwimState = SWIM_IDLE;
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        else
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_JUMP, 8.0f);
            m_nSwimAnim = ANIM_SWIM_JUMP;
            pPed->m_vecMoveSpeed.z = SWIM_JUMP_LAUNCH_FORCE / pPed->m_fMass;
            m_pClimbEnt = CTaskSimpleClimb::TestForClimb(pPed, m_vecEdge, m_fEdgeHeading, m_nEdgeSurfaceType, true);
            if (m_pClimbEnt)
                REGREF(m_pClimbEnt, &m_pClimbEnt);
        }
        break;
    case SWIM_DIVE:
        if (m_nSwimAnim != ANIM_SWIM_DIVE)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_DIVE, 8.0f);
            m_nSwimAnim = ANIM_SWIM_DIVE;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE);
            if (pAnim)
            {
                if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                    m_nSwimState = SWIM_UNDERWATER;
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        break;
    case SWIM_UNDERWATER:
        // PC tests the other way round, the not-yet-diving part first
        if ((m_nSwimAnim != ANIM_SWIM_UWATER && m_nSwimAnim != ANIM_SWIM_UWATER_IDLE) || m_fDiveSurfaceSpeed < 0.0f)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
            if (pAnim == NULL)
            {
                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER, 1000.0f);
                // PC tests the idle first
                if (m_nSwimAnim == ANIM_STD_IDLE_SWIM || m_nSwimAnim == ANIM_STD_NUM)
                    m_fDiveSurfaceSpeed = -SWIM_DIVE_FROM_IDLE_SPEED;
                else
                    m_fDiveSurfaceSpeed = -SWIM_DIVE_FROM_STROKE_SPEED;
                m_nSwimAnim = ANIM_SWIM_UWATER;
            }
            else if (m_fDiveSurfaceSpeed < 0.0f && pAnim->GetBlendAmount() >= SWIM_UWATER_BLENDED_IN)
            {
                if (m_fDiveSurfaceSpeed <= -SWIM_DIVE_FROM_IDLE_SPEED)
                    m_fDiveAngle = SWIM_MAX_DIVE_ANGLE * PI / 180.0f;
                else
                    m_fDiveAngle = DEGTORAD(SWIM_DIVE_UNDER_ANGLE);
                m_fDiveSurfaceSpeed = 0.0f;
            }
        }
        else
        {
            if (pPed->GetPlayerData() && ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER) >= 1.0f)
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER);
                if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                    pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER,
                                                         4.0f);
                if (pAnim->GetCurrentTime() == pAnim->GetTotalTime())
                {
                    pAnim->Start(0.0f);
                    pAnim->SetSpeed(
                        CMaths::Max(SWIM_UWATER_MIN_ANIM_SPEED,
                                    ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_UNDER_WATER)));
                }
                m_nSwimAnim = ANIM_SWIM_UWATER;
            }
            else
            {
                pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE);
                if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f || pAnim->GetBlendAmount() == 0.0f)
                    CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_UWATER_IDLE,
                                                 4.0f);
                m_nSwimAnim = ANIM_SWIM_UWATER_IDLE;
            }
        }
        break;
    case SWIM_BREAST:
        if (m_nSwimAnim != ANIM_SWIM_BREAST)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_BREAST, 2.0f);
            m_nSwimAnim = ANIM_SWIM_BREAST;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST);
            if (pAnim)
            {
                if (pPed->IsPlayer())
                    pAnim->SetSpeed(pPed->GetPlayerData()->m_moveBlendRatio);
                else if (m_fControlSpeed > 0.0f && m_fControlSpeed <= 1.0f)
                    pAnim->SetSpeed(m_fControlSpeed);
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        break;
    case SWIM_CRAWL:
        if (m_nSwimAnim != ANIM_SWIM_CRAWL)
        {
            CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_PED, ANIM_SWIM_CRAWL, 2.0f);
            m_nSwimAnim = ANIM_SWIM_CRAWL;
        }
        else
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
            if (pAnim)
            {
                if (pPed->GetPlayerData())
                    pAnim->SetSpeed(CMaths::Max(1.0f, ((CPlayerPed *)pPed)->GetButtonSprintResults(SPRINT_ON_WATER)));
                else if (m_fControlSpeed > 1.0f)
                    pAnim->SetSpeed(CMaths::Min(SWIM_AI_CRAWL_MAX_ANIM_SPEED, m_fControlSpeed - 1.0f));
            }
            else
                m_nSwimState = SWIM_IDLE;
        }
        break;
    case SWIM_IDLE:
        if (m_nSwimAnim != ANIM_STD_IDLE_SWIM)
        {
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST)))
                pAnim->SetBlendDelta(-1.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL)))
                pAnim->SetBlendDelta(-1.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE)))
                pAnim->SetBlendDelta(-4.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER)))
                pAnim->SetBlendDelta(-2.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_UWATER_IDLE)))
                pAnim->SetBlendDelta(-2.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP)))
                pAnim->SetBlendDelta(-4.0f);
            if ((pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB)))
                pAnim->SetBlendDelta(-4.0f);
            m_nSwimAnim = ANIM_STD_IDLE_SWIM;
        }
        break;
    }

    if (pPed->GetPlayerData() &&
        (pPed->GetPlayerData()->m_moveBlendRatio > SWIM_BREAST_MIN_MOVE_BLEND || m_nSwimState == SWIM_UNDERWATER))
        CStats::UpdateStatsWhenSwimming(m_nSwimState == SWIM_UNDERWATER, m_nSwimState == SWIM_CRAWL);
}

#define SWIM_STROKE_TIME_STEP 2.0f  // PC's 25 fps frame in time steps (#4956)

void CTaskSimpleSwim::ProcessSwimmingResistance(CPed *pPed)
{
    CVector vecNewSpeed(0.0f, 0.0f, 0.0f);
    float fHeightBelowWater = -1.0f;
    CAnimBlendAssociation *pAnim;

    // PC doesn't divide the extracted velocity by the time step
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The extracted velocity is how
    // far the swimming animation moved the ped this frame, and PC takes it as a speed (units a time step) without
    // dividing by the time step as CPed::CalculateNewVelocity does on land, so the faster the frame rate, the shorter
    // each frame's move and the slower CJ swims: half as fast at 60 fps as at 30, a fifth at 150. Underwater
    // SWIM_UWATER_FLOAT_UP, a speed, then outweighs the stroke, and CJ can't dive. Here the move is turned into the
    // speed PC gives it at its 25 fps: times a 25 fps frame's time step (SWIM_STROKE_TIME_STEP) over this frame's,
    // so at 25 fps nothing changes (below 0.01 of a time step it is taken as 0.01, as on land)
    const float fExtractedMult = SWIM_STROKE_TIME_STEP / CMaths::Max(0.01f, CTimer::GetTimeStep());
    switch (m_nSwimState)
    {
    case SWIM_IDLE:
    case SWIM_BREAST:
    case SWIM_CRAWL:
    {
        CAnimBlendAssociation *pBreast = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_BREAST);
        CAnimBlendAssociation *pCrawl = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_CRAWL);
        float fIdleBlend = 1.0f;
        fHeightBelowWater = 0.0f;
        if (pBreast)
        {
            fHeightBelowWater = pBreast->GetBlendAmount() * SWIM_BREAST_HEIGHT_BELOW_WATER;
            fIdleBlend -= pBreast->GetBlendAmount();
        }
        if (pCrawl)
        {
            fHeightBelowWater += SWIM_CRAWL_HEIGHT_BELOW_WATER * pCrawl->GetBlendAmount();
            fIdleBlend -= pCrawl->GetBlendAmount();
        }
        fHeightBelowWater += CMaths::Max(0.0f, fIdleBlend) * SWIM_IDLE_HEIGHT_BELOW_WATER;
        vecNewSpeed += pPed->GetMatrix().GetRight() * (pPed->m_extractedVelocity.x * fExtractedMult);
        vecNewSpeed += pPed->GetMatrix().GetForward() * (pPed->m_extractedVelocity.y * fExtractedMult);
        break;
    }
    case SWIM_JUMP:
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_STD_CLIMB_GRAB);
        if (pAnim == NULL)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_JUMP);
        if (pAnim && pAnim->GetCurrentTime() < pAnim->GetTotalTime() &&
            (pAnim->GetBlendAmount() >= 1.0f || pAnim->GetBlendDelta() > 0.0f))
            pPed->ApplyMoveForce(0.0f, 0.0f,
                                 PHYSICAL_GRAVITY * SWIM_IN_AIR_PRETEND_GRAB_UP_FORCE * pPed->m_fMass *
                                     CTimer::GetTimeStep());
        return;
    case SWIM_DIVE:
        vecNewSpeed += pPed->GetMatrix().GetRight() * (pPed->m_extractedVelocity.x * fExtractedMult);
        vecNewSpeed += pPed->GetMatrix().GetForward() * (pPed->m_extractedVelocity.y * fExtractedMult);
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_SWIM_DIVE);
        if (pAnim)
            vecNewSpeed.z = pAnim->GetCurrentTime() / pAnim->GetTotalTime() * -SWIM_DIVE_SINK_SPEED;
        break;
    case SWIM_UNDERWATER:
        vecNewSpeed += pPed->GetMatrix().GetRight() * (pPed->m_extractedVelocity.x * fExtractedMult);
        vecNewSpeed += CMaths::Cos(m_fDiveAngle) * pPed->GetMatrix().GetForward() *
                       (pPed->m_extractedVelocity.y * fExtractedMult);
        vecNewSpeed.z += pPed->m_extractedVelocity.y * fExtractedMult * CMaths::Sin(m_fDiveAngle);
        vecNewSpeed.z += SWIM_UWATER_FLOAT_UP;
        break;
    }

    // PC's water resistance, where Android sets the speed
    float fResistance = CMaths::Pow(SWIM_WATER_RESISTANCE_BASE, CTimer::GetTimeStep());
    pPed->m_vecMoveSpeed = fResistance * pPed->m_vecMoveSpeed + (1.0f - fResistance) * vecNewSpeed;
    CVector vecNewPos = pPed->GetPosition() + pPed->m_vecMoveSpeed * CTimer::GetTimeStep();
    float fWaterZPos = 0.0f;
    if (CWaterLevel::GetWaterLevel(vecNewPos.x, vecNewPos.y, pPed->GetPosition().z, &fWaterZPos, true, NULL))
    {
        if (m_nSwimState == SWIM_UNDERWATER && !(m_fDiveSurfaceSpeed < 0.0f))
        {
            if (fWaterZPos < pPed->GetPosition().z + SWIM_SURFACE_UWATER_HEIGHT && m_fDiveAngle > PI / 4.0f)
            {
                m_nSwimState = SWIM_IDLE;
                m_fDiveSurfaceSpeed = 0.0f;
            }
            else if (m_fDiveAngle < 0.0f)
            {
                float fFootPos = -CMaths::Sin(m_fDiveAngle) + pPed->GetPosition().z;
                if (fWaterZPos < fFootPos + SWIM_SURFACE_UWATER_HEIGHT)
                {
                    m_fDiveSurfaceSpeed += CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT;
                    if (m_fDiveSurfaceSpeed > SWIM_SURFACE_ROT_CAP)
                        m_fDiveSurfaceSpeed = SWIM_SURFACE_ROT_CAP;
                }
                else if (m_fDiveSurfaceSpeed > SWIM_SURFACE_SPEED_MIN)
                    m_fDiveSurfaceSpeed *= SWIM_SURFACE_SPEED_DECAY;
                else
                    m_fDiveSurfaceSpeed = 0.0f;
                m_fDiveAngle += CTimer::GetTimeStep() * m_fDiveSurfaceSpeed;
            }
            else if (fWaterZPos < pPed->GetPosition().z + SWIM_SURFACE_UWATER_HEIGHT)
            {
                // PC's half of the cap, where Android has 0.025f
                float fHalfCap = SWIM_SURFACE_ROT_CAP * 0.5f;
                if (m_fDiveSurfaceSpeed > fHalfCap)
                    m_fDiveSurfaceSpeed *= SWIM_SURFACE_SPEED_DECAY;
                if (m_fDiveSurfaceSpeed < fHalfCap)
                    m_fDiveSurfaceSpeed =
                        CMaths::Min(fHalfCap, m_fDiveSurfaceSpeed + CTimer::GetTimeStep() * SWIM_SURFACE_ROT_MULT);
                m_fDiveAngle += CTimer::GetTimeStep() * m_fDiveSurfaceSpeed;
                fHeightBelowWater = (SWIM_IDLE_HEIGHT_BELOW_WATER - SWIM_CRAWL_HEIGHT_BELOW_WATER) *
                                        (m_fDiveAngle / (PI / 4.0f)) * SWIM_SURFACING_HEIGHT_FRAC +
                                    SWIM_CRAWL_HEIGHT_BELOW_WATER;
            }
            else if (m_fDiveSurfaceSpeed > SWIM_SURFACE_SPEED_MIN)
                m_fDiveSurfaceSpeed *= SWIM_SURFACE_SPEED_DECAY;
            else
                m_fDiveSurfaceSpeed = 0.0f;
        }

        if (fHeightBelowWater > 0.0f)
        {
            fWaterZPos -= fHeightBelowWater + pPed->GetPosition().z;
            float fReqZSpeed = fWaterZPos / CTimer::GetTimeStep();
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_SPEED_LIMIT * CTimer::GetTimeStep(),
                                     CMaths::Min(SWIM_BUOYANCY_BOB_SPEED_LIMIT * CTimer::GetTimeStep(), fReqZSpeed));
            fReqZSpeed -= pPed->m_vecMoveSpeed.z;
            fReqZSpeed = CMaths::Max(-SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(),
                                     CMaths::Min(SWIM_BUOYANCY_BOB_RATE * CTimer::GetTimeStep(), fReqZSpeed));
            pPed->m_vecMoveSpeed.z += fReqZSpeed;
        }
    }

    if (pPed->GetPosition().z < -SWIM_MAX_DEPTH)
    {
        pPed->GetPosition().z = -SWIM_MAX_DEPTH;
        pPed->m_vecMoveSpeed.z = CMaths::Max(0.0f, pPed->m_vecMoveSpeed.z);
    }
}

void CTaskSimpleSwim::ApplyRollAndPitch(CPed *pPed)
{
    LimbOrientation torso;
    torso.yaw = m_fRollTorso;
    torso.pitch = m_fPitchTorso;
    pPed->m_ik.RotateTorso(pPed->m_aPedFrames[PED_TORSO], torso, false);

    CMatrix bodyMat(pPed->GetRwMatrix(), false);
    CMatrix rotMat;
    rotMat.SetTranslate(0.0f, 0.0f, 0.0f);
    rotMat.RotateY(m_fRollAngle);
    rotMat.RotateX(m_fDiveAngle);
    bodyMat *= rotMat;
    bodyMat.UpdateRW();
    pPed->UpdateRwFrame();
}

void CTaskSimpleSwim::CreateFxSystem(CPed *pPed, RwMatrix *pMat)
{
    CVector offset(0.0f, 0.0f, 0.0f);
    m_pFxSys = g_fxMan.CreateFxSystem("water_ripples", &offset, pMat, false);
    if (m_pFxSys)
    {
        m_pFxSys->CopyParentMatrix();
        m_pFxSys->Play();
    }
}

void CTaskSimpleSwim::DestroyFxSystem()
{
    if (m_pFxSys)
    {
        m_pFxSys->Kill();
        m_pFxSys = NULL;
    }
}

// a swimmer's wake, a 25 fps frame (#4956): PC's one a frame (Android holds it back to one every 100 ms instead,
// m_nLastParticleTime, fewer than PC's 25 a second)
#define SWIM_WAKES_PER_FRAME 1

// PC has no m_nLastParticleTime: the wake and the bubbles aren't held back to one every 100ms
void CTaskSimpleSwim::ProcessEffects(CPed *pPed)
{
    CVector ripplePos = pPed->GetPosition() + SWIM_RIPPLE_FWD_OFFSET * pPed->GetForward();
    if (pPed->GetPlayerData())
        ripplePos.z = pPed->GetPlayerData()->m_waterHeight;
    else
        ripplePos.z += SWIM_AI_RIPPLE_HEIGHT;

    if (m_nSwimState == SWIM_IDLE)
    {
        RwMatrix *pMat = RwMatrixCreate();
        pMat->pos.x = ripplePos.x;
        pMat->pos.y = ripplePos.y;
        pMat->pos.z = ripplePos.z;
        RwMatrixUpdate(pMat);
        if (m_pFxSys == NULL)
            CreateFxSystem(pPed, pMat);
        if (m_pFxSys)
        {
            m_pFxSys->SetMatrix(pMat);
            m_pFxSys->SetLocalParticles(true);
        }
        RwMatrixDestroy(pMat);
    }
    else
        DestroyFxSystem();

    // PC tests the dive after the strokes
    if (m_nSwimState != SWIM_DIVE)
        m_playedDiveSplash = false;
    {
        if (m_nSwimState == SWIM_BREAST || m_nSwimState == SWIM_CRAWL)
        {
            CVector forward = pPed->GetMatrix().GetForward();
            float angle = CGeneral::GetAngleBetweenPoints(forward.x, forward.y, 0.0f, 0.0f);
            angle = CGeneral::LimitAngle(angle) + 180.0f;
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, SWIM_WAKE_ALPHA, SWIM_WAKE_SIZE, 0.0f, SWIM_WAKE_LIFE);
            CVector vel(0.0f, 0.0f, 0.0f);
            // A fix of PC's own frame-rate dependence (#4956): the swimming wake, one a frame in PC (25 a second at
            // 25 fps, 120 at 120), comes as often as at 25 fps; so do the crawl's stroke splashes below, made on every
            // frame a hand or foot is near the surface, and the bubbles' chance a frame
            int32 strokeFrames = FxParticlesThisFrame(SWIM_WAKES_PER_FRAME, pPed->RandomSeed);
            for (int32 wakes = strokeFrames; wakes > 0; wakes--)
            g_fx.m_fxSysWake->AddParticle(&ripplePos, &vel, 0.0f, &fxMults, angle, FX_LIGHT_MULT_FULL,
                                          FX_LIGHT_MULT_LIMIT, false);
            pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_WAKE, 0.0f, 1.0f, NULL, 0, 0, 0);

            if (m_nSwimState == SWIM_CRAWL && strokeFrames > 0)
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->GetRwObject());
                int32 boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_HAND);
                RwV3d *pRHandPos = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId].pos;
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_HAND);
                RwV3d *pLHandPos = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId].pos;
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOOT);
                RwV3d *pRFootPos = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId].pos;
                boneId = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOOT);
                RwV3d *pLFootPos = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[boneId].pos;

                float pedZ = pPed->GetPosition().z;
                if (CMaths::Abs(pRHandPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pLHandPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLHandPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pRFootPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pRFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
                if (CMaths::Abs(pLFootPos->z - pedZ) < SWIM_STROKE_SPLASH_HEIGHT)
                {
                    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_swim", pLFootPos, NULL, false);
                    if (fxSysPtr)
                    {
                        fxSysPtr->PlayAndKill();
                        pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_STROKE_SPLASH, 0.0f, 1.0f, NULL, 0, 0,
                                                             0);
                    }
                }
            }
        }
        else if (m_nSwimState == SWIM_DIVE)
        {
            if (!m_playedDiveSplash)
            {
                CVector splashPos = ripplePos;
                g_fx.TriggerWaterSplash(splashPos);
                m_playedDiveSplash = true;
                pPed->m_PedAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_SWIM_DIVE_SPLASH, 0.0f, 1.0f, NULL, 0, 0, 0);
            }
        }
        else if (m_nSwimState == SWIM_UNDERWATER)
        {
            int32 chance = SWIM_AI_BUBBLE_CHANCE;
            if (pPed->IsPlayer())
            {
                float fBreathRatio =
                    pPed->GetPlayerData()->m_fBreath / CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
                chance = (100.0f - fBreathRatio * 100.0f) / SWIM_PLAYER_BUBBLE_CHANCE_DIV;
            }
            for (int32 tries = FxParticlesThisFrame(SWIM_WAKES_PER_FRAME, pPed->RandomSeed); tries > 0; tries--)
            if (CGeneral::GetRandomNumberInRange(0, 100) < chance)
            {
                RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
                // node 3 of the skin hierarchy: the head (headPos), by index, not through RpHAnimIDGetIndex
                RwMatrix *pNodeMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[SWIM_BUBBLE_NODE];
                CVector headPos(pNodeMatrix->pos);
                static FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, SWIM_BUBBLE_ALPHA, SWIM_BUBBLE_SIZE, 0.0f,
                                           SWIM_BUBBLE_LIFE);
                CVector vel(0.0f, 0.0f, SWIM_BUBBLE_RISE_SPEED);
                g_fx.m_fxSysBubble->AddParticle(&headPos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}
