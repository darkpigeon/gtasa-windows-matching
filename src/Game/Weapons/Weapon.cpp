#include "../Peds/PedIntelligence.h"
#include <string.h>
#include "Weapon.h"
#include "BulletInfo.h"
#include "ShotInfo.h"
#include "ProjectileInfo.h"
#include "WeaponEffects.h"
#include "WeaponInfo.h"
#include "explosion.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/Collision.h"
#include "../Collision/ColTriangle.h"
#include "../RwStuff/handy.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Core/Crime.h"
#include "../Core/Fire.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Task/TaskTypes.h"
#include "../Task/TaskAttack.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#include "../Vehicles/WaterLevel.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Core/General.h"
#include "../Core/Stats.h"
#include "../Core/SurfaceTable.h"
#include "../Core/World.h"
#include "../Effects/fxUtils.h"
#include "../Renderer/birds.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Sprite.h"
#include "../Control/pickups.h"
#include "../Objects/Object.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/ObjectData.h"
#include "../Renderer/glass.h"
#include "../Peds/PedGroup.h"
#include "../Core/LoadMonitor.h"
#include "../Renderer/Shadows.h"
#include "../skeleton/skeleton.h"
#include "../Core/Camera.h"
#include "../Core/Pools.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/copped.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Animation/RpAnimBlend.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

bool CWeapon::ms_bTakePhoto;
bool CWeapon::ms_bPhotographHasBeenTaken;
CColModel CWeapon::ms_PelletTestCol;
float CWeapon::ms_fExtinguisherAimAngle = -0.34906587f;
float fPlayerAimScale = 0.75f;
float fPlayerAimScaleDist = 5.0f;
float fPlayerAimRotRate = 0.0062831854f;
float SHOTGUN_SPREAD_RATE = 0.05f;
int SHOTGUN_NUM_PELLETS = 15;
int SPAS_NUM_PELLETS = 8;
float PELLET_COL_SCALE_RATIO_MULT = 1.3f;
// Android's (Weapon.cpp:99), the original's at 8d612c with these values; nothing on PC reads it
float fReloadAnimSampleFraction[5] = {0.5f, 0.7f, 0.75f, 0.75f, 0.7f};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Weapon.cpp has 188 of their 188 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

CWeapon::CWeapon(eWeaponType WeaponType, int32 nAmmoTotal)
{
    m_eWeaponType = WeaponType;
    m_eState = WEAPONSTATE_READY;
    // stored, then clamped in place, as in Initialise
    m_nAmmoTotal = nAmmoTotal;
    m_nAmmoTotal = MIN(WEAPON_MAX_AMMO, m_nAmmoTotal);
    m_nAmmoInClip = 0;
    Reload(NULL);
    m_nTimer = 0;
    SetFirstPersonWeaponMode(false);
    m_pWeaponFxSys = NULL;
    m_bDontPlaceInHand = false;
}

void CWeapon::InitialiseWeapons()
{
    CWeaponInfo::Initialise();
    CShotInfo::Initialise();
    CExplosion::Initialise();
    CProjectileInfo::Initialise();
    CBulletInfo::Initialise();
    ms_bPhotographHasBeenTaken = false;
    ms_bTakePhoto = false;
}

void CWeapon::ShutdownWeapons()
{
    CWeaponInfo::Shutdown();
    CShotInfo::Shutdown();
    CExplosion::Shutdown();
    CProjectileInfo::Shutdown();
    CBulletInfo::Shutdown();

    ms_PelletTestCol.RemoveCollisionVolumes();
}

void CWeapon::UpdateWeapons()
{
    CShotInfo::Update();
    CExplosion::Update();
    CProjectileInfo::Update();
    CBulletInfo::Update();
}

void CWeapon::Initialise(eWeaponType WeaponType, int32 nAmmoTotal, CPed *pOwnerPed)
{
    m_eWeaponType = WeaponType;
    m_eState = WEAPONSTATE_READY;
    // stored, then clamped in place: the original stores m_nAmmoTotal twice, and cl adds no store the source lacks
    m_nAmmoTotal = nAmmoTotal;
    m_nAmmoTotal = MIN(WEAPON_MAX_AMMO, m_nAmmoTotal);
    m_nAmmoInClip = 0;
    Reload(pOwnerPed);
    m_nTimer = 0;

    int32 id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
    int32 id2 = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
    if (id != -1)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id);
        pModelInfo->AddRef();
    }
    if (id2 != -1)
    {
        // the original looks the model up again and leaves pModelInfo unused (no location in the DWARF)
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id2);
        CModelInfo::GetModelInfo(id2)->AddRef();
    }

    m_pWeaponFxSys = NULL;
    m_bDontPlaceInHand = false;
}

void CWeapon::Shutdown()
{
    int32 id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId();
    if (id != -1)
        CModelInfo::GetModelInfo(id)->RemoveRef();
    id = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetModelId2();
    if (id != -1)
        CModelInfo::GetModelInfo(id)->RemoveRef();

    m_eWeaponType = WEAPONTYPE_UNARMED;
    m_eState = WEAPONSTATE_READY;
    m_nAmmoTotal = 0;
    m_nAmmoInClip = 0;
    m_nTimer = 0;
}

// the flamethrower, the spray can and the extinguisher (FIRETYPE_AREA_EFFECT): a shot and a round at most every
// AREA_WEAPON_SHOT_INTERVAL_MS (#4956)
static bool IsAreaEffectWeapon(eWeaponType WeaponType)
{
    return WeaponType == WEAPONTYPE_FLAMETHROWER || WeaponType == WEAPONTYPE_SPRAYCAN ||
           WeaponType == WEAPONTYPE_EXTINGUISHER;
}

// A fix of our own frame-rate fix (#4956, ext2; GTA_FIXES: the wiki's Fixes page). An area weapon's shot is due when
// the clock is in another AREA_WEAPON_SHOT_INTERVAL_MS than the last shot's, which Fire keeps in m_nTimer for them.
// #5000 made a shot only on a frame that starts a new 40 ms, but CTaskSimpleUseGun fires these weapons on its anim's
// loop, not on every frame: at 25 or 30 fps that's every frame, at 300 fps about 60 frames a second, so few of the
// frames that start a new 40 ms fired. A player's extinguisher made about 10 shots a second at 140 fps and 5 at 300,
// not 25, and took 3 s and 9-11 s, not PC's 1.3-1.6, to put out a fire of strength 3 (Burning Desire's big ones).
// Due since the last shot, the first firing frame in each new 40 ms makes it: 25 a second at every rate
bool CWeapon::IsAreaEffectShotDue() const
{
    return CTimer::IsNewStepSince(CTimer::GetTimeInMilliseconds(), m_nTimer, AREA_WEAPON_SHOT_INTERVAL_MS);
}

// PC's differs from Android's where the asm shows it: no haptics, a test for a weapon that's reloading, bUseTimer set
// again after the shotgun and FireM16_1stPerson, and bWeaponFired set by the detonator and not before the switch (the
// default case returns whatever its stack slot holds)
bool CWeapon::Fire(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                   CVector *pTargetPosn, CVector *pAltPosn)
{
    bool bWeaponFired;
    bool bUseTimer = true;
    CVector offset(0.0f, 0.0f, 0.6f);
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CPed *pThisPed = NULL;

    if (pEntity && pEntity->GetIsTypePed())
    {
        pThisPed = (CPed *)pEntity;
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, pThisPed->GetWeaponSkill(m_eWeaponType));
    }

    if (pStartPosn == NULL)
    {
        offset = pEntity->GetMatrix() * offset;
        pStartPosn = &offset;
        pBarrelPosn = &offset;
    }

    if (m_bFirstPersonWeaponModeSelected)
    {
        float fShotHeading = RADTODEG(pEntity->GetHeading());
        pStartPosn->x -= sinf(fShotHeading * 0.017453216f) * 0.15f;
        pStartPosn->y += cosf(fShotHeading * 0.017453216f) * 0.15f;
    }

    if (m_eState == WEAPONSTATE_READY || m_eState == WEAPONSTATE_FIRING)
    {
        if (m_nAmmoInClip <= 0)
        {
            if (m_nAmmoTotal <= 0 || m_eState == WEAPONSTATE_RELOADING)
                return false;
            Reload(NULL);
        }
    }
    else
        return false;

    switch (m_eWeaponType)
    {
    case WEAPONTYPE_SHOTGUN:
    case WEAPONTYPE_SAWNOFF_SHOTGUN:
    case WEAPONTYPE_SPAS12_SHOTGUN:
        bWeaponFired = FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, pAltPosn, false, true);
        bUseTimer = true;
        break;
    case WEAPONTYPE_SNIPERRIFLE:
        if (pThisPed && pThisPed->GetPedType() == PEDTYPE_PLAYER1 &&
            TheCamera.PlayerWeaponMode.Mode == CCam::MODE_SNIPER)
            bWeaponFired = FireSniper((CPed *)pEntity, pTargetEnt, pTargetPosn);
        else
            bWeaponFired = FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, NULL, false, true);
        break;
    case WEAPONTYPE_PISTOL:
    case WEAPONTYPE_PISTOL_SILENCED:
    case WEAPONTYPE_DESERT_EAGLE:
    case WEAPONTYPE_MICRO_UZI:
    case WEAPONTYPE_MP5:
    case WEAPONTYPE_AK47:
    case WEAPONTYPE_M4:
    case WEAPONTYPE_TEC9:
    case WEAPONTYPE_COUNTRYRIFLE:
    case WEAPONTYPE_MINIGUN:
        if (pThisPed && pThisPed->GetPedType() == PEDTYPE_PLAYER1 &&
            (TheCamera.PlayerWeaponMode.Mode == CCam::MODE_M16_1STPERSON ||
             TheCamera.PlayerWeaponMode.Mode == CCam::MODE_HELICANNON_1STPERSON))
        {
            bWeaponFired = FireM16_1stPerson((CPed *)pEntity);
            bUseTimer = true;
        }
        else
        {
            bWeaponFired =
                FireInstantHit(pEntity, pStartPosn, pBarrelPosn, pTargetEnt, pTargetPosn, pAltPosn, false, true);
            if (pThisPed &&
                (!pThisPed->m_nPedFlags.bInVehicle || (pThisPed->GetPedIntelligence()->GetTaskActive() &&
                                                       pThisPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() ==
                                                           CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY)))
                bUseTimer = false;
        }
        break;
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_ROCKETLAUNCHER_HS:
        if (pEntity->GetIsTypePed() && (pTargetEnt || pTargetPosn))
        {
            CVector vecDiff;
            if (pTargetEnt)
                vecDiff = pTargetEnt->GetPosition() - pEntity->GetPosition();
            else
                vecDiff = *pTargetPosn - pEntity->GetPosition();

            if (vecDiff.Magnitude() > WEAPON_ROCKET_MIN_TARGET_DIST || ((CPed *)pEntity)->IsPlayer())
                bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, 0.0f);
            else
                bWeaponFired = false;
        }
        else
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, 0.0f);
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_TEARGAS:
    case WEAPONTYPE_MOLOTOV:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        if (pTargetPosn)
        {
            CVector vecDiff = *pTargetPosn - pEntity->GetPosition();
            float fForce = (vecDiff.Magnitude() - 10.0f) * 0.1f;
            // Two one-line ifs: libGTASA's rows 381 and 382 have the same two columns each (a MAX has one), and
            // cl threads the 0.2 arm past the second test itself
            if (fForce < 0.2f) fForce = 0.2f;
            if (fForce > 1.0f) fForce = 1.0f;
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn, fForce);
        }
        else if (pEntity == FindPlayerPed())
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, NULL,
                                          ((CPed *)pEntity)->GetPlayerData()->m_fAttackButtonCounter / 26.666666f);
        else
            bWeaponFired = FireProjectile(pEntity, pBarrelPosn, pTargetEnt, NULL, 0.3f);
        break;
    case WEAPONTYPE_FLAMETHROWER:
    case WEAPONTYPE_SPRAYCAN:
    case WEAPONTYPE_EXTINGUISHER:
        bWeaponFired = FireAreaEffect(pEntity, pBarrelPosn, pTargetEnt, pTargetPosn);
        bUseTimer = false;
        break;
    case WEAPONTYPE_DETONATOR:
        CWorld::UseDetonator(pEntity);
        m_nAmmoInClip = m_nAmmoTotal = 1;
        bWeaponFired = true;
        break;
    case WEAPONTYPE_CAMERA:
        bWeaponFired = TakePhotograph(pEntity, pBarrelPosn);
        break;
    default:
        break;
    }

    if (bWeaponFired)
    {
        bool bPlayerFired = false;

        if (pEntity->GetIsTypePed())
        {
            if (m_eWeaponType != WEAPONTYPE_CAMERA)
            {
                ((CPed *)pEntity)->m_nPedFlags.bFiringWeapon = true;

                if (((CPed *)pEntity)->IsPlayer())
                    bPlayerFired = true;
            }

            ((CPed *)pEntity)->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);

            // Fix from SilentPatch (MIT, by Silent): CJ's shooting lines play on mouse and keyboard too. They need a
            // ped as the target, and only the gamepad's lock-on gives Fire one: aiming with the mouse is free aim, so
            // pTargetEnt is NULL and CJ never said them. With no target, the ped under the mouse crosshair
            // (CPlayerPed::Compute3rdPersonMouseTarget's) is the one shot at
            CEntity *pShotAt = pTargetEnt;
            if (bPlayerFired && pShotAt == NULL)
                pShotAt = ((CPlayerPed *)pEntity)->m_pMouseLockOnRecruitPed;
            if (bPlayerFired && pShotAt && pShotAt->GetIsTypePed() && m_eWeaponType != WEAPONTYPE_PISTOL_SILENCED)
                ((CPed *)pEntity)->Say(CONTEXT_GLOBAL_SHOOT, 200, 1.0f, false, false, false);
        }

        if (m_eWeaponType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
        {
            ((CPed *)pEntity)->GiveWeapon(WEAPONTYPE_DETONATOR, 1, true);
            if (((CPed *)pEntity)
                    ->m_WeaponSlots[((CPed *)pEntity)->GetWeaponSlot(WEAPONTYPE_REMOTE_SATCHEL_CHARGE)]
                    .m_nAmmoTotal <= 1)
            {
                ((CPed *)pEntity)->m_WeaponSlots[((CPed *)pEntity)->GetWeaponSlot(WEAPONTYPE_DETONATOR)].m_eState =
                    WEAPONSTATE_READY;
                ((CPed *)pEntity)->SetCurrentWeapon(WEAPONTYPE_DETONATOR);
            }
        }

        if (bPlayerFired)
        {
            switch (m_eWeaponType)
            {
            case WEAPONTYPE_PISTOL:
            case WEAPONTYPE_PISTOL_SILENCED:
            case WEAPONTYPE_DESERT_EAGLE:
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_SAWNOFF_SHOTGUN:
            case WEAPONTYPE_SPAS12_SHOTGUN:
            case WEAPONTYPE_MICRO_UZI:
            case WEAPONTYPE_MP5:
            case WEAPONTYPE_AK47:
            case WEAPONTYPE_M4:
            case WEAPONTYPE_TEC9:
            case WEAPONTYPE_COUNTRYRIFLE:
            case WEAPONTYPE_SNIPERRIFLE:
            case WEAPONTYPE_MINIGUN:
                CStats::IncrementStat(ROUNDS_FIRED, 1.0f);
                break;
            case WEAPONTYPE_GRENADE:
            case WEAPONTYPE_MOLOTOV:
            case WEAPONTYPE_ROCKET:
            case WEAPONTYPE_ROCKETLAUNCHER:
            case WEAPONTYPE_ROCKETLAUNCHER_HS:
            case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
            case WEAPONTYPE_DETONATOR:
                CStats::IncrementStat(EXPLOSIVES_USED, 1.0f);
                break;
            default:
                break;
            }
        }

        // the flamethrower's, spray can's and extinguisher's round only with their shot, when one is due: 25 a second
        // (IsAreaEffectShotDue, FireAreaEffect)
        if (!CCheat::IsCheatActive(CCheat::AMMO_CHEAT) &&
            (!IsAreaEffectWeapon(m_eWeaponType) || IsAreaEffectShotDue()))
        {
            if (m_nAmmoInClip > 0)
                m_nAmmoInClip--;
            if (m_nAmmoTotal > 0 && (m_nAmmoTotal < WEAPON_UNLIMITED_AMMO || bPlayerFired))
                if (!bPlayerFired || CStats::GetPercentageProgress() < 100.0f || m_eWeaponType == WEAPONTYPE_DETONATOR)
                    m_nAmmoTotal--;
        }

        m_eState = WEAPONSTATE_FIRING;

        if (m_nAmmoInClip == 0)
        {
            if (m_nAmmoTotal == 0)
            {
                if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA)
                    CPad::GetPad(0)->Clear(false, true);
                return true;
            }
            m_eState = WEAPONSTATE_RELOADING;
            m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponReloadTime();
            if (pEntity == FindPlayerPed() && CWorld::Players[CWorld::PlayerInFocus].FastReload)
                m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponReloadTime() / 4;
            return true;
        }

        if (bUseTimer)
        {
            if (m_eWeaponType == WEAPONTYPE_CAMERA)
                m_nTimer = CTimer::GetTimeInMilliseconds() + WEAPON_CAMERA_FIRE_TIME;
            else
                m_nTimer = CTimer::GetTimeInMilliseconds() + pWeaponInfo->GetWeaponFiringRate();
        }
        // the flamethrower's, spray can's and extinguisher's only with their shot: it's the last shot's time, which
        // the next is due after (IsAreaEffectShotDue)
        else if (!IsAreaEffectWeapon(m_eWeaponType) || IsAreaEffectShotDue())
            m_nTimer = CTimer::GetTimeInMilliseconds();
    }

    if (m_eWeaponType == WEAPONTYPE_UNARMED || m_eWeaponType == WEAPONTYPE_BASEBALLBAT)
        return true;
    return bWeaponFired;
}

bool CWeapon::FireFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes)
{
    if (m_eState != WEAPONSTATE_READY && m_eState != WEAPONSTATE_FIRING)
        return false;

    bool bWeaponFired = true;  // unused: libGTASA's DWARF (653, const 1)
    if (m_nAmmoInClip <= 0)
        return false;

    // PC's FireInstantHitFromCar says whether it fired, and nothing else happens when it didn't (no haptics either)
    if (!FireInstantHitFromCar(pVehicle, LeftIsTrue_FalseIsRight, RightIsTrue_ForceForBikes))
        return true;

    if (pVehicle->pDriver)
        pVehicle->pDriver->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_FIRE);

    if (!CCheat::IsCheatActive(CCheat::AMMO_CHEAT))
    {
        if (m_nAmmoInClip > 0)
            m_nAmmoInClip--;
        if (m_nAmmoTotal < WEAPON_UNLIMITED_AMMO && m_nAmmoTotal > 0 &&
            (pVehicle->GetStatus() != STATUS_PLAYER || CStats::GetPercentageProgress() < 100.0f))
            m_nAmmoTotal--;
    }

    m_eState = WEAPONSTATE_FIRING;
    if (m_nAmmoInClip == 0)
    {
        if (m_nAmmoTotal == 0)
            return true;
        m_eState = WEAPONSTATE_RELOADING;
        m_nTimer = CTimer::GetTimeInMilliseconds() +
                   CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponReloadTime();
        return true;
    }
    m_nTimer = CTimer::GetTimeInMilliseconds() + WEAPON_CAR_FIRE_TIME;
    return true;
}

bool CWeapon::FireInstantHit(CEntity *pEntity, CVector *pStartPosn, CVector *pBarrelPosn, CEntity *pTargetEnt,
                             CVector *pTargetPosn, CVector *pAltPosn, bool bCrossHairGun, bool bCreateGunFx)
{
    CWeaponInfo *pWeaponInfo;
    if (pEntity && pEntity->GetIsTypePed())
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, ((CPed *)pEntity)->GetWeaponSkill(m_eWeaponType));
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    CVector vecShotVector(0.0f, 0.0f, 0.0f);
    CVector vecShotOrigin;
    CVector vecShotGunBarrel = *pBarrelPosn;
    // A fix of PC's own bug (#4427): fxShotVector, the gun's direction for its shell, starts as the shooter's forward,
    // as the untargeted shot's below. A ped firing at a target before its arm has reached it (no
    // PEDIK_GUN_REACHED_TARGET and not a crosshair gun) sets nothing and fires no bullet, but the gun's flash and shell
    // are still made, and PC placed the shell back along whatever the stack slot held (Android's is unset too)
    CVector fxShotVector = pEntity->GetMatrix().GetForward();
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;

    vecShotOrigin = *pStartPosn;
    if (pAltPosn)
        vecShotOrigin = *pAltPosn;

    float fAccuracy = 0.0f;
    CPed *pThisPed = NULL;
    CTaskSimpleUseGun *pUseGunTask = NULL;
    if (pEntity->GetIsTypePed())
    {
        pThisPed = (CPed *)pEntity;
        fAccuracy = 100.0f - pThisPed->m_nShootingAccuracy;
        fAccuracy /= pWeaponInfo->GetAccuracy();
        if (pThisPed->GetPlayerData() && pThisPed->m_nPedFlags.bIsDucking)
            fAccuracy *= 0.5f;
        pUseGunTask = pThisPed->GetPedIntelligence()->GetTaskUseGun();
    }

    if (m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SAWNOFF_SHOTGUN ||
        m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        CWorld::fWeaponSpreadRate = SHOTGUN_SPREAD_RATE / pWeaponInfo->GetAccuracy();
        fAccuracy = 0.0f;
    }

    if (pUseGunTask && pUseGunTask->GetSkipAim())
    {
        vecShotVector = CVector(pWeaponInfo->GetWeaponRange(), 0.0f, 0.0f);

        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pEntity->m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, ((CPed *)pEntity)->m_aPedFrames[PED_HANDR]->boneTag);
        RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

        RwV3dTransformPoints(&vecShotVector, &vecShotVector, 1, pMatrix);

        fxShotVector = vecShotVector - vecShotOrigin;
        fxShotVector.Normalise();

        if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle())
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;

        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }
    else if (pThisPed && (pTargetEnt || pTargetPosn))
    {
        if (pThisPed->m_ik.IsFlagSet(PEDIK_GUN_REACHED_TARGET) || bCrossHairGun)
        {
            if (pTargetPosn)
                vecShotVector = *pTargetPosn;
            else if (pTargetEnt->GetIsTypePed())
            {
                if (pThisPed->GetPlayerData())
                {
                    vecShotVector = pThisPed->GetPlayerData()->m_vecTargetBoneOffset;
                    ((CPed *)pTargetEnt)
                        ->GetTransformedBonePosition(vecShotVector, pThisPed->GetPlayerData()->m_nTargetBone, false);
                }
                else
                    ((CPed *)pTargetEnt)->GetBonePosition(vecShotVector, BONETAG_SPINE1, false);
            }
            else
                vecShotVector = pTargetEnt->GetPosition();

            vecShotVector -= vecShotOrigin;
            float fShotLength = MAX(0.01f, vecShotVector.Magnitude());
            vecShotVector /= fShotLength;
            fxShotVector = vecShotVector;

            float WeaponRange = pWeaponInfo->GetWeaponRange();
            WeaponRange *= TargetWeaponRangeMultiplier(pTargetEnt, pThisPed);
            vecShotVector *= WeaponRange;

            vecShotVector += vecShotOrigin;

            if (pThisPed->GetPlayerData() && fAccuracy != 0.0f)
            {
                fAccuracy *= MIN(1.0f, fPlayerAimScaleDist / pWeaponInfo->GetWeaponRange());
                fAccuracy *= fPlayerAimScale * pThisPed->GetPlayerData()->m_fAttackButtonCounter;

                fAccuracy = CGeneral::GetRandomNumberInRange(CMaths::Min(0.2f, fAccuracy * 0.5f), fAccuracy);

                CVector vecRight, vecUp;
                if (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON ||
                    TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
                {
                    vecUp = TheCamera.Cams[0].Up;
                    vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                    vecRight.Normalise();
                }
                else
                {
                    vecRight = CrossProduct(vecShotVector, CVector(0.0f, 0.0f, 1.0f));
                    vecRight.Normalise();
                    vecUp = CrossProduct(vecRight, vecShotVector);
                    vecUp.Normalise();
                }

                // the clock's low 24 bits (#4956, CTimer::GetTimeInMillisecondsForPhase): the shots' circle around the
                // aim held one place for up to 256 ms late in the game
                vecShotVector +=
                    fAccuracy * vecRight * CMaths::Sin(CTimer::GetTimeInMillisecondsForPhase() * fPlayerAimRotRate);
                vecShotVector +=
                    fAccuracy * vecUp * CMaths::Cos(CTimer::GetTimeInMillisecondsForPhase() * fPlayerAimRotRate);

                pThisPed->GetPlayerData()->m_fAttackButtonCounter += pWeaponInfo->GetWeaponDamage() / 25.0f;
            }
            else if (fAccuracy > 0.0f)
            {
                if (pTargetEnt && pTargetEnt->GetIsTypePed() && ((CPed *)pTargetEnt)->IsPlayer())
                    fAccuracy *= 0.8f + 0.3f * MIN(0.33f, ((CPed *)pTargetEnt)->m_vecMoveSpeed.Magnitude()) / 0.33f;

                vecShotVector += fAccuracy * CVector(CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                     CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                     CGeneral::GetRandomNumberInRange(-0.1f, 0.1f));
            }

            if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle &&
                !pThisPed->m_pMyVehicle->m_nVehicleFlags.bVehicleCanBeTargetted)
                CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
            else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                     !((CVehicle *)pThisPed->m_pAttachToEntity)->m_nVehicleFlags.bVehicleCanBeTargetted)
                CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;

            if (pThisPed->IsPlayer())
                CWorld::bIncludeDeadPeds = true;
            CWorld::bIncludeBikers = true;
            ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true,
                               true, true, true, false, false);
        }
    }
    else if (pThisPed && pThisPed->IsPlayer() &&
             (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_FROMCAR ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_AIMWEAPON_ATTACHED ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING))
    {
        CVector vecStartPos;
        if (pTargetPosn == NULL)
            TheCamera.Find3rdPersonCamTargetVector(pWeaponInfo->GetWeaponRange() * 3.0f, vecShotOrigin, vecStartPos,
                                                   vecShotVector);
        else
            vecShotVector = *pTargetPosn;

        fxShotVector = vecShotVector - vecShotOrigin;
        fxShotVector.Normalise();

        if (fAccuracy != 0.0f)
        {
            fAccuracy *= MIN(1.0f, 3.0f * fPlayerAimScaleDist / pWeaponInfo->GetWeaponRange());
            fAccuracy *= fPlayerAimScale * pThisPed->GetPlayerData()->m_fAttackButtonCounter;

            CVector vecRight, vecUp;
            if (TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON ||
                TheCamera.Cams[0].Mode == CCam::MODE_AIMWEAPON_FROMCAR)
            {
                vecUp = TheCamera.Cams[0].Up;
                vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                vecRight.Normalise();
            }
            else if (TheCamera.Cams[0].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
            {
                CVector vecTempFront;
                TheCamera.Cams[0].Get_TwoPlayer_AimVector(vecTempFront);
                vecUp = TheCamera.Cams[0].Up;
                vecRight = CrossProduct(TheCamera.Cams[0].Front, vecUp);
                vecRight.Normalise();
            }
            else
            {
                vecRight = CrossProduct(vecShotVector, CVector(0.0f, 0.0f, 1.0f));
                vecRight.Normalise();
                vecUp = CrossProduct(vecRight, vecShotVector);
                vecUp.Normalise();
            }

            vecShotVector +=
                fAccuracy * vecRight * CMaths::Sin(CTimer::GetTimeInMillisecondsForPhase() * fPlayerAimRotRate);
            vecShotVector +=
                fAccuracy * vecUp * CMaths::Cos(CTimer::GetTimeInMillisecondsForPhase() * fPlayerAimRotRate);

            pThisPed->GetPlayerData()->m_fAttackButtonCounter += pWeaponInfo->GetWeaponDamage() / 25.0f;
        }

        if (pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle &&
            !pThisPed->m_pMyVehicle->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle() &&
                 !((CVehicle *)pThisPed->m_pAttachToEntity)->m_nVehicleFlags.bVehicleCanBeTargetted)
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;
        else
            CWorld::pIgnoreEntity = pEntity;

        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecStartPos, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);

        if (pHitEntity)
        {
            if ((colPoint.GetPosition() - vecStartPos).Magnitude2D() >
                TargetWeaponRangeMultiplier(pHitEntity, pThisPed) * pWeaponInfo->GetWeaponRange())
                pHitEntity = NULL;
        }

        if (pHitEntity)
            CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, m_eWeaponType, vecStartPos, vecShotVector);
    }
    else if (pEntity->GetIsTypeVehicle())
    {
        float fHunterGunAccuracy = 0.6f;
        vecShotVector = pEntity->GetMatrix().GetForward();

        fxShotVector = vecShotVector;

        if (pEntity->GetStatus() == STATUS_PLAYER || pEntity->GetStatus() == STATUS_PLAYER_REMOTE)
        {
            vecShotVector *= pWeaponInfo->GetWeaponRange();
            vecShotVector += vecShotOrigin;

            bool bDoVehicles = ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                               ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_HELI;

            DoDriveByAutoAiming(pEntity->GetStatus() == STATUS_PLAYER_REMOTE ? FindPlayerPed()
                                                                             : ((CVehicle *)pEntity)->pDriver,
                                (CVehicle *)pEntity, &vecShotOrigin, &vecShotVector, bDoVehicles);

            vecShotVector -= vecShotOrigin;
            vecShotVector.Normalise();
            if (pEntity->GetModelIndex() == MODEL_SEASPAR || pEntity->GetModelIndex() == MODEL_SPARROW || pEntity->GetModelIndex() == MODEL_RCTIGER)
                fHunterGunAccuracy = 0.1f;
            else
                fHunterGunAccuracy = 0.3f;
        }

        vecShotVector += fHunterGunAccuracy * CVector(CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                      CGeneral::GetRandomNumberInRange(-0.2f, 0.2f),
                                                      CGeneral::GetRandomNumberInRange(-0.1f, 0.1f));
        vecShotVector.Normalise();
        vecShotVector *= pWeaponInfo->GetWeaponRange();
        vecShotVector += vecShotOrigin;

        CWorld::pIgnoreEntity = pEntity;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }
    else
    {
        vecShotVector = pEntity->GetMatrix().GetForward() * pWeaponInfo->GetWeaponRange() + vecShotGunBarrel;
        fxShotVector = pEntity->GetMatrix().GetForward();

        if (pThisPed && pThisPed->m_nPedFlags.bDoomAim &&
            !(pThisPed->IsPlayer() && pWeaponInfo->IsWeaponFlagSet(WEAPONINFO_CANAIM)))
            DoDoomAiming(pEntity, &vecShotOrigin, &vecShotVector);

        if (pThisPed && pThisPed->m_nPedFlags.bInVehicle && pThisPed->m_pMyVehicle)
            CWorld::pIgnoreEntity = pThisPed->m_pMyVehicle;
        else if (pThisPed && pThisPed->m_pAttachToEntity && pThisPed->m_pAttachToEntity->GetIsTypeVehicle())
            CWorld::pIgnoreEntity = pThisPed->m_pAttachToEntity;
        else
            CWorld::pIgnoreEntity = pEntity;

        CWorld::bIncludeBikers = true;
        ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false);
    }

    CEventGunShot eventGunShot(pEntity, vecShotOrigin, vecShotVector,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    CEventGunShotWhizzedBy eventGunShotWhizzedBy(pEntity, vecShotOrigin, vecShotVector,
                                                 m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED);
    GetEventGlobalGroup()->Add(eventGunShotWhizzedBy, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);

    // PC asks IsPlayer here and does nothing with the answer
    if (pThisPed && pThisPed->IsPlayer())
    {
    }

    vecShotOrigin = *pStartPosn;

    if (bCreateGunFx)
    {
        float fGunShellSize = 0.0f;
        float fGunShellPosAdd = 0.0f;

        switch (m_eWeaponType)
        {
        case WEAPONTYPE_AK47:
        case WEAPONTYPE_M4:
        case WEAPONTYPE_MINIGUN:
        {
            static uint8 counter = 0;
            if (pWeaponInfo->GetWeaponFiringRate() < 50)
            {
                if (++counter & 1)
                    break;
            }
            fGunShellPosAdd = 0.65f;
            fGunShellSize = 0.25f;
            break;
        }
        case WEAPONTYPE_MICRO_UZI:
        case WEAPONTYPE_MP5:
        case WEAPONTYPE_TEC9:
            fGunShellPosAdd = 0.2f;
            fGunShellSize = 0.3f;
            break;
        case WEAPONTYPE_PISTOL:
        case WEAPONTYPE_PISTOL_SILENCED:
        case WEAPONTYPE_DESERT_EAGLE:
        case WEAPONTYPE_SNIPERRIFLE:
            fGunShellPosAdd = 0.2f;
            fGunShellSize = 0.25f;
            break;
        case WEAPONTYPE_SHOTGUN:
        case WEAPONTYPE_SAWNOFF_SHOTGUN:
        case WEAPONTYPE_SPAS12_SHOTGUN:
            fGunShellPosAdd = 0.3f;
            fGunShellSize = 0.45f;
            break;
        default:
            break;
        }

        if (fGunShellSize > 0.0f)
        {
            CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecShotGunBarrel, CVector(0.0f, 0.0f, 0.0f), 3.0f,
                                   0.25f, 0.22f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);

            bool bDoGunFlash = true;
            if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->m_pWeaponFlashFrame)
                bDoGunFlash = false;

            g_fx.TriggerGunshot(pEntity, vecShotGunBarrel, fxShotVector, bDoGunFlash);

            CVector gunshellPos = vecShotGunBarrel;
            gunshellPos.x -= fxShotVector.x * fGunShellPosAdd;
            gunshellPos.y -= fxShotVector.y * fGunShellPosAdd;
            gunshellPos.z -= fxShotVector.z * fGunShellPosAdd;
            AddGunshell(pEntity, gunshellPos, CVector2D::ConvertTo2D(pEntity->GetMatrix().GetRight()), fGunShellSize);
        }
    }

    if (pTargetEnt ? (pTargetEnt->GetIsPhysical() && ((CPhysical *)pTargetEnt)->m_nPhysicalFlags.bIsInWater)
                   : ((pThisPed && pThisPed->IsPlayer() && vecShotVector.z < vecShotOrigin.z) ||
                      ((pEntity->GetStatus() == STATUS_PLAYER || pEntity->GetStatus() == STATUS_PLAYER_REMOTE) &&
                       vecShotVector.z < vecShotOrigin.z)))
    {
        CVector waterPos;
        if ((pHitEntity && CWaterLevel::TestLineAgainstWater(vecShotOrigin, colPoint.GetPosition(), &waterPos)) ||
            (!pHitEntity && CWaterLevel::TestLineAgainstWater(vecShotOrigin, vecShotVector, &waterPos)))
        {
            g_fx.TriggerBulletSplash(waterPos);

            AudioEngine.ReportBulletHit(NULL, SURFACE_TYPE_WATER_SHALLOW, waterPos, 0.0f);
        }
    }

    int nLookSpreadShots = 0;
    if (CWorld::fWeaponSpreadRate > 0.0f && pHitEntity &&
        !(pHitEntity->GetIsTypeVehicle() && colPoint.GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
          colPoint.GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL))
    {
        while (pHitEntity)
        {
            nLookSpreadShots++;
            int p;
            int nNumPellets = SHOTGUN_NUM_PELLETS;
            if (m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN)
                nNumPellets = SPAS_NUM_PELLETS;

            CMatrix hitPointMatrix;
            SetUpPelletCol(nNumPellets, pEntity, pHitEntity, vecShotOrigin, colPoint, hitPointMatrix);

            float aPelletLineRatios[MAX_NUM_PELLETS];
            for (p = 0; p < MAX_NUM_PELLETS; p++)
                aPelletLineRatios[p] = 1.0f;

            CColModel *pHitCol;
            if (pHitEntity->GetIsTypePed())
                pHitCol = ((CPedModelInfo *)CModelInfo::GetModelInfo(pHitEntity->GetModelIndex()))
                              ->AnimatePedColModelSkinned((RpClump *)pHitEntity->m_pRwObject);
            else
                pHitCol = &pHitEntity->GetColModel();

            CCollision::ProcessColModels(hitPointMatrix, ms_PelletTestCol, pHitEntity->GetMatrix(), *pHitCol,
                                         CWorld::m_aTempColPts, CWorld::m_aTempColPts, aPelletLineRatios, false);

            int nCountHits = 0;
            int nLastHit = 0;
            for (p = 0; p < nNumPellets; p++)
            {
                if (aPelletLineRatios[p] < 1.0f)
                {
                    nCountHits++;
                    nLastHit = p;
                }
            }

            for (p = 0; p < nNumPellets; p++)
            {
                if (aPelletLineRatios[p] < 1.0f)
                {
                    if (p == nLastHit)
                        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &CWorld::m_aTempColPts[p].GetPosition(),
                                       &CWorld::m_aTempColPts[p], -nCountHits);
                    else
                        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &CWorld::m_aTempColPts[p].GetPosition(),
                                       &CWorld::m_aTempColPts[p], 1);
                }
            }

            if (pHitEntity->GetIsTypePed() || pHitEntity->GetIsTypeVehicle())
            {
                if ((aPelletLineRatios[0] == 1.0f || (float)nCountHits / (float)nNumPellets < 0.5f) &&
                    nLookSpreadShots < 2)
                {
                    CWorld::pIgnoreEntity = pHitEntity;
                    pHitEntity = NULL;
                    vecShotOrigin = colPoint.GetPosition();
                    ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, m_eWeaponType, pEntity, true,
                                       true, true, true, true, false, false);
                }
                else
                    pHitEntity = NULL;
            }
            else
            {
                DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &vecShotVector, &colPoint, 0);
                pHitEntity = NULL;
            }
        }
    }
    else
        DoBulletImpact(pEntity, pHitEntity, &vecShotGunBarrel, &vecShotVector, &colPoint, 0);

    CWorld::ResetLineTestOptions();

    return true;
}

void CWeapon::AddGunshell(CEntity *pEntity, const CVector &posGunshell, const CVector2D &dirGunshell,
                          float fGunshellSize)
{
    if (pEntity == NULL)
        return;

    if (!pEntity->GetIsOnScreen())
        return;

    CVector vec = TheCamera.GetPosition() - pEntity->GetPosition();
    if (vec.MagnitudeSqr() > 100.0f)
        return;

    CVector gunshellSpeed;
    gunshellSpeed.x = dirGunshell.x * 20.0f * 0.05f;
    gunshellSpeed.y = dirGunshell.y * 20.0f * 0.05f;
    gunshellSpeed.z = 20.0f * CGeneral::GetRandomNumberInRange(0.02f, 0.08f);

    const int32 rot_spd = CGeneral::GetRandomNumberInRange(-20, 20);

    FxPrtMult_c fxMults(0.5f, 0.5f, 0.5f, 1.0f, fGunshellSize, 1.0f, 1.0f);
    if (m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN)
    {
        fxMults.m_red = 0.6f;
        fxMults.m_green = 0.1f;
        fxMults.m_blue = 0.1f;
    }

    g_fx.m_fxSysGunshell->AddParticle((RwV3d *)&posGunshell, (RwV3d *)&gunshellSpeed, 0.0f, &fxMults, FX_NO_ZROT,
                                      FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
}

bool8 CWeapon::GenerateDamageEvent(CPed *pHitPed, CEntity *pEntity, eWeaponType WeaponType, Int32 WeaponDamage,
                                   ePedPieceTypes PieceType, Int32 dir)
{
    bool8 bReturnVal = true;

    CPedDamageResponseCalculator damageResponseCalculator(pEntity, (float)WeaponDamage, WeaponType, PieceType, false);
    CEventDamage event(pEntity, CTimer::GetTimeInMilliseconds(), WeaponType, PieceType, dir, false,
                       pHitPed->m_nPedFlags.bInVehicle);

    // one return of bReturnVal at the end here, where Android returns true from the first two branches
    if (pHitPed->m_nHealth <= 0.0f && CLocalisation::Blood() && CLocalisation::KickingWhenDown() &&
        pHitPed->GetPedIntelligence()->GetTaskActiveSimplest() &&
        pHitPed->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_DEAD)
    {
        CAnimBlendAssociation *pNewAnim;
        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pHitPed->m_pRwObject, ABA_FLAG_USER4))
            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                    ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
        else
            pNewAnim =
                CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_HIT_FLOOR, 8.0f);
        if (pNewAnim)
        {
            pNewAnim->SetCurrentTime(0.0f);
            pNewAnim->SetFlag(ABA_FLAG_ISPLAYING);
            pNewAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
        }
    }
    else if (pHitPed->IsAlive())
    {
        if (!event.AffectsPed(pHitPed))
            return false;

        if (pEntity == FindPlayerPed())
            CCrime::ReportCrime(CRIME_HIT_PED, pHitPed, (CPed *)pEntity);

        damageResponseCalculator.ComputeDamageResponse(pHitPed, event.GetDamageResponseData(), true);

        if (CWeaponInfo::GetWeaponInfo(WeaponType, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_MELEE ||
            (WeaponType == WEAPONTYPE_FALL && pEntity && pEntity->GetIsTypeObject()))
        {
            if (!pHitPed->m_nPedFlags.bInVehicle)
            {
                if (pHitPed->m_nHealth <= 0.0f)
                    event.ComputeDeathAnim(pHitPed, true);
                else
                    event.ComputeDamageAnim(pHitPed, true);

                CAnimBlendAssociation *pAnim;
                if (event.GetAnimId() >= ANIM_STD_HITBYGUN_FRONT && event.GetAnimId() <= ANIM_STD_HITBYGUN_RIGHT)
                {
                    pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pHitPed->m_pRwObject, event.GetAnimId());
                    if (pAnim == NULL)
                        pAnim = CAnimManager::AddAnimation((RpClump *)pHitPed->m_pRwObject, event.GetAnimGroup(),
                                                           event.GetAnimId());
                    pAnim->SetBlendAmount(0.0f);
                    pAnim->SetBlendDelta(event.GetAnimBlend());
                    pAnim->SetSpeed(event.GetAnimSpeed());
                    pAnim->SetCurrentTime(0.0f);
                    event.SetAnimAdded();
                }
                // ANIM_STD_NUM: no animation; ANIM_DOOR_OPENLEFT: ComputeDamageAnim's marker for an active task that
                // refused to abort (the damage isn't taken)
                else if (event.GetAnimId() != ANIM_STD_NUM)
                {
                    if (event.GetAnimId() != ANIM_DOOR_OPENLEFT)
                    {
                        pAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, event.GetAnimGroup(),
                                                             event.GetAnimId(), event.GetAnimBlend());
                        pAnim->SetSpeed(event.GetAnimSpeed());
                        event.SetAnimAdded();
                    }
                    else
                        bReturnVal = false;
                }
            }
        }

        {
            bool bIsStealthKill = false;
            if (pEntity && pEntity->GetType() == ENTITY_TYPE_PED)
            {
                CPed *pInflictorPed = (CPed *)pEntity;
                CTask *pTaskActive = pInflictorPed->GetPedIntelligence()->GetTaskActive();
                if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_SIMPLE_STEALTH_KILL)
                    bIsStealthKill = true;
                else if (WeaponType == WEAPONTYPE_PISTOL_SILENCED)
                    bIsStealthKill = true;
            }
            event.SetIsStealthMode(bIsStealthKill);
        }

        if (!(pHitPed->m_nPedFlags.bInVehicle && pHitPed->m_nHealth > 0.0f &&
              pHitPed->GetPedIntelligence()->GetTaskActive() &&
              pHitPed->GetPedIntelligence()->GetTaskActive()->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY))
            pHitPed->GetPedIntelligence()->AddEvent(event, false);
    }

    return bReturnVal;
}

// (solo23, 2026-11-14) With exception handling, every call refers to an alias built from the last block that declares
// a local whose address is taken, which keeps that block's escaping locals live from the first call to the last
// (docs/symptoms/2026-11-14-0515-with-exception-handling-the-last-block-with-an-address-taken-local-decides-what-every-call-keeps-live.md).
// VecTarget's inline constructor makes the else block that one, and VecTarget itself never escapes, so the second
// vBulletPath shares its slot as in the original (0x6c frame). With Android's `CVector VecTarget;` it's the second
// vBulletPath's block, which costs vBulletPath a slot of its own (0x7c).
void CWeapon::DoBulletImpact(CEntity *pEntity, CEntity *pHitEntity, CVector *pShotOrigin, CVector *pShotTarget,
                             CColPoint *pColPoint, int nIncrementalHit)
{
    CVector Temp;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    if (pEntity && pEntity->GetIsTypePed())
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, ((CPed *)pEntity)->GetWeaponSkill());

    CPlayerPed *pPlayerPed = NULL;
    if (pEntity && pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer())
    {
        pPlayerPed = (CPlayerPed *)pEntity;
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pHitEntity, pPlayerPed);
    }

    if (pHitEntity)
    {
        if (nIncrementalHit)
        {
            Temp = pColPoint->GetPosition() - *pShotOrigin;
            Temp = 0.4f * Temp + *pShotOrigin;
        }
        else
            Temp = *pShotOrigin;

        CBulletTraces::AddTrace(&Temp, &pColPoint->GetPosition(), m_eWeaponType, pEntity);

        if ((pPlayerPed && pHitEntity != pEntity) || pEntity->GetStatus() == STATUS_PLAYER)
        {
            if (pHitEntity->GetIsTypePed() || pHitEntity->GetIsTypeVehicle() || pHitEntity->GetIsTypeObject())
            {
                if (CStats::GetStatValue(BULLETS_HIT) <= CStats::GetStatValue(ROUNDS_FIRED))
                {
                    CStats::IncrementStat(BULLETS_HIT, 1.0f);
                }
            }

            if (m_eWeaponType >= WEAPONTYPE_PISTOL && m_eWeaponType <= WEAPONTYPE_TEC9)
            {
                bool8 bValidShot = false;
                if (pEntity->GetIsTypePed())
                {
                    CPed *pPed = (CPed *)pEntity;
                    CEntity *pTestEntityHealth;
                    if (pPed->GetWeaponLockOnTarget())
                        pTestEntityHealth = pPed->GetWeaponLockOnTarget();
                    else
                        pTestEntityHealth = pHitEntity;

                    if (pTestEntityHealth->GetIsTypePed() && ((CPed *)pTestEntityHealth)->m_nHealth > 0.0f)
                        bValidShot = true;
                    else if (pTestEntityHealth->GetIsTypeVehicle() &&
                             ((CVehicle *)pTestEntityHealth)->m_nHealth > 0.0f &&
                             pTestEntityHealth->GetStatus() != STATUS_WRECKED)
                        bValidShot = true;
                    else if (pTestEntityHealth->GetIsTypeObject() && ((CObject *)pTestEntityHealth)->m_fHealth > 0.0f &&
                             ((CObject *)pTestEntityHealth)->m_nCollisionDamageEffect &&
                             ((CObject *)pTestEntityHealth)->m_pObjectInfo->m_fCollisionDamageMultiplier >= 0.5f)
                        bValidShot = true;

                    if (pTestEntityHealth->GetIsTypeVehicle() &&
                        (!((CVehicle *)pTestEntityHealth)->m_nVehicleFlags.bCanBeDamaged ||
                         ((CPhysical *)pTestEntityHealth)->m_nPhysicalFlags.bNotDamagedByBullets))
                        bValidShot = false;

                    if (pTestEntityHealth->GetIsTypeVehicle() &&
                        pColPoint->GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                        pColPoint->GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL &&
                        ((CVehicle *)pTestEntityHealth)->BurstTyre(pColPoint->GetPieceTypeB(), true) == false)
                        bValidShot = false;

                    if (pTestEntityHealth->GetIsTypePed() &&
                        CPedGroups::AreInSameGroup((CPed *)pTestEntityHealth, pPed))
                        bValidShot = false;
                }

                if (bValidShot)
                    CStats::UpdateStatsWhenWeaponHit(m_eWeaponType);
            }
        }

        if (pHitEntity->GetIsTypePed())
        {
            CPed *pHitPed = (CPed *)pHitEntity;
            CPed *pThisPed = NULL;
            if (pEntity->GetIsTypePed())
                pThisPed = (CPed *)pEntity;

            if (pThisPed && pThisPed->GetPedType() == pHitPed->GetPedType() &&
                pThisPed->GetPedType() != PEDTYPE_CIVMALE && pThisPed->GetPedType() != PEDTYPE_CIVFEMALE &&
                !pThisPed->IsPlayer())
                return;

            if (pHitPed == pThisPed)
                return;

            bool8 damageEventAccepted = true;
            if (nIncrementalHit <= 0)
            {
                CVector vBulletPath = *pShotTarget - *pShotOrigin;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, pColPoint->GetNormal());
                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = RADTODEG(CMaths::ASin(-fDotP));
                    AudioEngine.ReportBulletHit(pHitEntity, pColPoint->GetSurfaceTypeB(), pColPoint->GetPosition(),
                                                fAngleOfIncidence);
                }

                CVector vecTarget = pHitEntity->GetPosition();
                CVector2D vec2DPedDist(pShotOrigin->x - vecTarget.x, pShotOrigin->y - vecTarget.y);
                int32 dir = pHitPed->GetLocalDirection(vec2DPedDist);

                Int32 DamageDone = pWeaponInfo->m_nDamage;
                if (nIncrementalHit < 0)
                    DamageDone *= -nIncrementalHit;

                if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer() &&
                    (pHitEntity->GetPosition() - *pShotOrigin).Magnitude() < 1.0f &&
                    !pHitPed->m_nPedFlags.bNoCriticalHits && m_eWeaponType != WEAPONTYPE_SHOTGUN &&
                    m_eWeaponType != WEAPONTYPE_SPAS12_SHOTGUN)
                    DamageDone = WEAPON_POINT_BLANK_DAMAGE;

                damageEventAccepted = GenerateDamageEvent(pHitPed, pEntity, m_eWeaponType, DamageDone,
                                                          (ePedPieceTypes)pColPoint->GetPieceTypeB(), dir);
            }

            if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer())
            {
                CCrime::ReportCrime(CRIME_SHOOT_PED, pHitEntity, (CPed *)pEntity);
            }

            if (CLocalisation::Blood() && damageEventAccepted)
            {
                uint8 magBlood = 8;
                if (nIncrementalHit)
                    magBlood = 4;

                if (pColPoint->GetPieceTypeB() == PED_SPHERE_HEAD)
                {
                    magBlood = 16;
                    if (pHitPed->m_nHealth < 0.0f)
                        magBlood = 32;
                }

                g_fx.AddBlood(pColPoint->GetPosition(), pColPoint->GetNormal(), magBlood,
                              pHitPed->m_lightingFromCollision);
            }
        }
        else
        {
            CGlass::WasGlassHitByBullet(pHitEntity, pColPoint->GetPosition());
            uint8 nNumParticles = 8;
            if (nIncrementalHit)
                nNumParticles = 2;

            switch (pHitEntity->GetType())
            {
            case ENTITY_TYPE_VEHICLE:
                if (pColPoint->GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                    pColPoint->GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                {
                    ((CVehicle *)pHitEntity)->BurstTyre(pColPoint->GetPieceTypeB(), true);
                    g_fx.AddTyreBurst(pColPoint->GetPosition(), pColPoint->GetNormal());

                    if (pEntity && pEntity->GetType() == ENTITY_TYPE_PED)
                    {
                        CVehicle *pVeh = (CVehicle *)pHitEntity;
                        if (pVeh->pDriver)
                        {
                            CEventVehicleDamageWeapon event(pVeh, pEntity, m_eWeaponType);
                            pVeh->pDriver->GetPedIntelligence()->AddEvent(event, false);
                        }
                        for (int loop = 0; loop < pVeh->m_nMaxPassengers; loop++)
                        {
                            if (pVeh->pPassengers[loop])
                            {
                                CEventVehicleDamageWeapon event(pVeh, pEntity, m_eWeaponType);
                                pVeh->pPassengers[loop]->GetPedIntelligence()->AddEvent(event, false);
                            }
                        }
                    }
                }
                else
                {
                    float fDamage = pWeaponInfo->GetWeaponDamage();
                    if (pPlayerPed &&
                        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
                        fDamage *= 2.0f;

                    ((CVehicle *)pHitEntity)->InflictDamage(pEntity, m_eWeaponType, fDamage, pColPoint->GetPosition());

                    if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f))
                    {
                        float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                        g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(),
                                             pColPoint->GetSurfaceTypeB(), nNumParticles, lightMult);
                    }

                    float fShootForce = -10.0f;
                    switch (m_eWeaponType)
                    {
                    case WEAPONTYPE_SHOTGUN:
                    case WEAPONTYPE_SPAS12_SHOTGUN:
                        fShootForce = -4.0f;
                        break;
                    case WEAPONTYPE_DESERT_EAGLE:
                    case WEAPONTYPE_MINIGUN:
                        fShootForce = -20.0f;
                        break;
                    default:
                        break;
                    }

                    if (g_LoadMonitor.GetProcLevel() < eProcLevelHigh)
                    {
                        fShootForce *= CMaths::Min(1.0f, ((CPhysical *)pHitEntity)->m_fMass / 1000.0f);
                        ((CPhysical *)pHitEntity)
                            ->ApplyForce(fShootForce * pColPoint->GetNormal(),
                                         pColPoint->GetPosition() - pHitEntity->GetPosition(), true);
                    }
                }
                break;
            case ENTITY_TYPE_BUILDING:
                if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f))
                {
                    float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(), pColPoint->GetSurfaceTypeB(),
                                         nNumParticles, lightMult);
                }
                if (pPlayerPed)
                {
                    if (pPlayerPed->GetPlayerData())
                        pPlayerPed->GetPlayerData()->m_nModelIndexOfLastBuildingShot = pHitEntity->GetModelIndex();
                }
                break;
            case ENTITY_TYPE_OBJECT:
            {
                if (TheCamera.IsSphereVisible(pColPoint->GetPosition(), 1.0f))
                {
                    float lightMult = CColTriangle::CalculateLighting(pColPoint->GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(pColPoint->GetPosition(), pColPoint->GetNormal(), pColPoint->GetSurfaceTypeB(),
                                         nNumParticles, lightMult);
                }

                CObject *pObj = (CObject *)pHitEntity;
                if (pObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
                {
                    if (pObj->m_pObjectInfo->m_gunBreakMode == 1)
                        pObj->ObjectDamage(WEAPON_SMASH_DAMAGE, &pColPoint->GetPosition(), &pColPoint->GetNormal(),
                                           pEntity, m_eWeaponType);
                    else if (pObj->m_pObjectInfo->m_gunBreakMode == 2)
                        pObj->ObjectDamage(WEAPON_SMASH_DAMAGE * pObj->m_pObjectInfo->m_smashMult,
                                           &pColPoint->GetPosition(), &pColPoint->GetNormal(), pEntity, m_eWeaponType);
                    else
                        pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &pColPoint->GetPosition(), &pColPoint->GetNormal(),
                                           pEntity, m_eWeaponType);
                }
                else if (!pObj->m_nPhysicalFlags.bInfiniteMass &&
                         pObj->m_pObjectInfo->m_fCollisionDamageMultiplier < 99.9f)
                {
                    if (pObj->GetIsStatic() && pObj->m_pObjectInfo->m_fUprootLimit <= 0.0f)
                    {
                        pObj->SetIsStatic(false);
                        pObj->AddToMovingList();
                    }
                    if (!pObj->GetIsStatic())
                    {
                        float fShootForce = -2.0f;
                        if (pObj->m_nPhysicalFlags.bPoolBallPhysics || pObj->m_nPhysicalFlags.bDoorPhysics)
                            fShootForce = -0.2f;
                        if (nIncrementalHit)
                            fShootForce *= 0.2f;
                        pObj->ApplyForce(fShootForce * pColPoint->GetNormal(),
                                         pColPoint->GetPosition() - pObj->GetPosition(), true);
                    }
                    pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &pColPoint->GetPosition(), &pColPoint->GetNormal(),
                                       pEntity, m_eWeaponType);
                }
                else
                    pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &pColPoint->GetPosition(), &pColPoint->GetNormal(),
                                       pEntity, m_eWeaponType);
                break;
            }
            default:
                break;
            }

            if (nIncrementalHit <= 0)
            {
                CVector vBulletPath = *pShotTarget - *pShotOrigin;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, pColPoint->GetNormal());
                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = RADTODEG(CMaths::ASin(-fDotP));
                    AudioEngine.ReportBulletHit(pHitEntity, pColPoint->GetSurfaceTypeB(), pColPoint->GetPosition(),
                                                fAngleOfIncidence);
                }
            }
        }
    }
    else
    {
        // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2403).
        // An inline constructor's call is needed (see above), its arguments are a guess
        CVector VecTarget(0.0f, 0.0f, 0.0f);
        CBulletTraces::AddTrace(pShotOrigin, pShotTarget, m_eWeaponType, pEntity);
    }

    if (pEntity && pEntity->GetIsTypePed())
    {
        CPed *pPed = (CPed *)pEntity;
        if (pPed->GetPedType() == PEDTYPE_PLAYER1 || pPed->GetPedType() == PEDTYPE_PLAYER2)
        {
            CPad::GetPad(pPed->GetPedType())
                ->StartShake_Distance(240, 128, FindPlayerPed()->GetPosition().x, FindPlayerPed()->GetPosition().y,
                                      FindPlayerPed()->GetPosition().z);
        }
    }
}

bool CWeapon::FireProjectile(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn,
                             float fThrowForce)
{
    CVector vecStart;
    CVector vecEnd;
    eWeaponType FireWeaponType;

    FireWeaponType = m_eWeaponType;

    if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER || m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
    {
        vecStart = *pPosn;

        if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS)
        {
            FireWeaponType = WEAPONTYPE_ROCKET_HS;
        }
        else
        {
            FireWeaponType = WEAPONTYPE_ROCKET;
        }

        if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->IsPlayer())
        {
            if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
                  TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
                return false;

            *pPosn += TheCamera.Cams[TheCamera.ActiveCam].Front;
        }
        else
            *pPosn += pEntity->GetMatrix().GetForward();

        if (pEntity->GetIsTypePed())
        {
            if (((CPed *)pEntity)->IsPlayer())
            {
                CPlayerPedData *pPlayerPedData = ((CPed *)pEntity)->GetPlayerData();

                if (m_eWeaponType == WEAPONTYPE_ROCKETLAUNCHER_HS && CWeaponEffects::IsLockedOn(0) &&
                    pPlayerPedData->m_FireHSMissilePressedTime)
                {
                    CEntity *pTargetEntity = PickTargetForHeatSeekingMissile(
                        pEntity->GetPosition(), pEntity->GetMatrix().GetForward(), HEATSEEK_TARGET_TOLERANCE, pEntity,
                        false, pPlayerPedData->m_LastHSMissileTarget);

                    uint32 delta_ms = CTimer::GetTimeInMilliseconds() - pPlayerPedData->m_FireHSMissilePressedTime;
                    if (pTargetEntity && pTargetEntity == pPlayerPedData->m_LastHSMissileTarget &&
                        delta_ms > HEATSEEK_LOCK_ON_TIME)
                    {
                        gCrossHair[0].m_red = 255;
                        gCrossHair[0].m_green = 0;
                        gCrossHair[0].m_blue = 0;
                        gCrossHair[0].m_bLockedOn = true;
                        gCrossHair[0].clearTargetTimer = 0;

                        pTargetEnt = pTargetEntity;
                    }
                    else
                    {
                        FireWeaponType = WEAPONTYPE_ROCKET;
                        pTargetEnt = NULL;
                    }
                }
                else
                {
                    FireWeaponType = WEAPONTYPE_ROCKET;
                    pTargetEnt = NULL;
                }
            }
            else if (pTargetEnt || pTargetPosn)
            {
                CVector vecDirn;
                if (pTargetEnt)
                    vecDirn = pTargetEnt->GetPosition() - vecStart;
                else
                    vecDirn = *pTargetPosn - vecStart;

                vecDirn.Normalise();
                vecDirn *= 8.0f;
                vecDirn += vecStart;

                CWorld::pIgnoreEntity = pEntity;
                if (!CWorld::GetIsLineOfSightClear(vecStart, vecDirn, true, false, false, false, false, false, false))
                {
                    CWorld::pIgnoreEntity = NULL;
                    return false;
                }
                CWorld::pIgnoreEntity = NULL;
            }
        }

        vecEnd = *pPosn;
    }
    else
    {
        float fIniForwardPos = DotProduct(*pPosn - pEntity->GetPosition(), pEntity->GetMatrix().GetForward());
        if (fIniForwardPos < 0.3f)
            *pPosn += (0.3f - fIniForwardPos) * pEntity->GetMatrix().GetForward();

        vecEnd = *pPosn;

        if (pPosn->z - pEntity->GetPosition().z > 0.0f)
            vecEnd += 0.6f * pEntity->GetMatrix().GetForward();

        vecStart = *pPosn - pEntity->GetPosition();
        float fDotForward = DotProduct(vecStart, pEntity->GetMatrix().GetForward());
        vecStart = *pPosn - fDotForward * pEntity->GetMatrix().GetForward();
    }

    CWorld::pIgnoreEntity = pEntity;

    if (!CWorld::GetIsLineOfSightClear(vecStart, vecEnd, true, true, false, true, false, false, false))
    {
        if (FireWeaponType != WEAPONTYPE_GRENADE && FireWeaponType != WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            CProjectileInfo::RemoveNotAdd(pEntity, FireWeaponType, *pPosn);
        else if (pEntity->GetIsTypePed())
        {
            vecStart = pEntity->GetPosition() - pEntity->GetMatrix().GetForward();
            vecStart.z -= 0.4f;
            if (!CWorld::TestSphereAgainstWorld(vecStart, 0.3f, NULL, false, false, true, false, false, false))
                CProjectileInfo::AddProjectile(pEntity, FireWeaponType, vecStart, 0.0f, NULL, pTargetEnt);
            else
                CProjectileInfo::RemoveNotAdd(pEntity, FireWeaponType, *pPosn);
        }
    }
    else if (FireWeaponType == WEAPONTYPE_ROCKET && (pTargetEnt || pTargetPosn))
    {
        CVector vecDirn;
        if (pTargetEnt)
            vecDirn = pTargetEnt->GetPosition() - vecStart;
        else
            vecDirn = *pTargetPosn - vecStart;

        vecDirn.Normalise();
        CProjectileInfo::AddProjectile(pEntity, WEAPONTYPE_ROCKET, *pPosn, fThrowForce, &vecDirn, pTargetEnt);
    }
    else
    {
        CProjectileInfo::AddProjectile(pEntity, FireWeaponType, *pPosn, fThrowForce, NULL, pTargetEnt);
    }

    CWorld::pIgnoreEntity = NULL;

    if (pEntity->GetIsTypePed())
    {
        CCrime::ReportCrime(CRIME_CAUSE_EXPLOSION, pEntity, (CPed *)pEntity);
        g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);
    }
    else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->pDriver)
    {
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, ((CVehicle *)pEntity)->pDriver);
        g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, ((CVehicle *)pEntity)->pDriver);
    }

    CVector vecShotVector;
    if (pTargetEnt)
        vecShotVector = pTargetEnt->GetPosition();
    else if (pTargetPosn)
        vecShotVector = *pTargetPosn;
    else
        vecShotVector = *pPosn;

    CEventGunShot eventGunShot(pEntity, *pPosn, vecShotVector,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    return true;
}

// Maths.h's RADTODEG: libGTASA puts every operation of FireAreaEffect's fShotHeading (2204:18), of the
// fAngleOfIncidence lines (FireOneInstantHitRound, DoBulletImpact's two) and of Fire's fShotHeading at the right-hand
// side's first column, so the original wrote them through a macro. In DoBulletImpact its outer brackets are the
// scheduler node that puts the fmul ahead of the argument's push ecx (FireAreaEffect's was Maths.h's old constant,
// pEntity->GetHeading() * RADTODEG). DoDriveByAutoAiming's fDistanceLimit is Maths.h's DEGTORAD, its multiply and
// divide at one column too (3178:32), the argument's start (was fAutoAimAngle * PI / 180.0f)

bool CWeapon::FireAreaEffect(CEntity *pEntity, CVector *pPosn, CEntity *pTargetEnt, CVector *pTargetPosn)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CVector vecShotVector, vecShotDestination;

    CVector vecShotOrigin = *pPosn;

    float fShotHeading = 0.0f;
    if (pTargetEnt)
        fShotHeading = CGeneral::GetAngleBetweenPoints(pTargetEnt->GetPosition().x, pTargetEnt->GetPosition().y,
                                                       vecShotOrigin.x, vecShotOrigin.y);
    else if (pTargetPosn)
        fShotHeading =
            CGeneral::GetAngleBetweenPoints(pTargetPosn->x, pTargetPosn->y, vecShotOrigin.x, vecShotOrigin.y);
    else
        fShotHeading = RADTODEG(pEntity->GetHeading());

    if (pTargetPosn || pTargetEnt)
    {
        vecShotDestination = CVector(0.0f, 0.0f, 0.0f);

        if (pTargetPosn)
            vecShotDestination = *pTargetPosn;
        else if (pTargetEnt->GetIsTypePed())
            ((CPed *)pTargetEnt)->GetBonePosition(vecShotDestination, BONETAG_SPINE1, false);
        else
            vecShotDestination = pTargetEnt->GetPosition();

        vecShotVector = vecShotDestination - vecShotOrigin;
        vecShotVector.Normalise();
    }
    else if (pEntity == FindPlayerPed() && TheCamera.Cams[0].Using3rdPersonMouseCam())
    {
        CVector vecStartPos;
        TheCamera.Find3rdPersonCamTargetVector(pWeaponInfo->GetWeaponRange(), vecShotOrigin, vecStartPos,
                                               vecShotDestination);

        vecShotVector = vecShotDestination - vecStartPos;
        vecShotVector = vecShotVector / pWeaponInfo->GetWeaponRange();
    }
    else
    {
        // the original's degrees-to-radians factor is 0x3c8efa0c, a few ULPs below PI / 180.0f
        vecShotVector.x = -sinf(fShotHeading * 0.017453216f);
        vecShotVector.y = cosf(fShotHeading * 0.017453216f);
        vecShotVector.z = 0.0f;

        if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->GetPlayerData())
        {
            vecShotVector.z = -CMaths::Tan(((CPed *)pEntity)->GetPlayerData()->m_fLookPitch);
            vecShotVector.Normalise();
        }

        vecShotDestination = vecShotOrigin + vecShotVector;
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The flamethrower, the spray
    // can and the extinguisher fire every frame they're held (CWeapon::Fire sets no timer for them), each frame a
    // shot (its damage to peds, a tag's paint, a fire put out) and a round of ammo, so the faster the frame rate, the
    // more of all of it a second: the spray can went through 24 rounds a second at 25 fps, 120 at 140 fps and 500
    // uncapped, emptying in a second or two. Here a shot (and in Fire, the round) is only made when one is due
    // (IsAreaEffectShotDue: the clock in another AREA_WEAPON_SHOT_INTERVAL_MS, 40 ms, PC's 25 fps frame, than the last
    // shot's), so every rate fires 25 a second, as 25 fps does; the effect still follows the aim every frame
    bool bShotThisFrame = IsAreaEffectShotDue();
    if (bShotThisFrame)
        CShotInfo::AddShot(pEntity, m_eWeaponType, vecShotOrigin, vecShotDestination);

    DoWeaponEffect(vecShotOrigin, vecShotVector);

    if (bShotThisFrame && m_eWeaponType == WEAPONTYPE_FLAMETHROWER && (CGeneral::GetRandomNumber() & 3) == 2)
    {
        if (CCreepingFire::TryToStartFireAtCoors(vecShotVector * CGeneral::GetRandomNumberInRange(3.5f, 6.0f) +
                                                     vecShotOrigin + CVector(0.0f, 0.0f, 0.5f),
                                                 0, true, false, 2.3f))
        {
            CStats::IncrementStat(FIRES_STARTED, 1.0f);
        }
    }

    CCrime::ReportCrime(CRIME_POSSESSION_GUN, NULL, (CPed *)pEntity);

    return true;
}

bool CWeapon::LaserScopeDot(CVector *ScreenCoords, float *fScale)
{
    CVector vecShotVector, vecShotOrigin, vecPos;
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CWeaponInfo *pWeaponInfo;
    float fRange;

    pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    fRange = pWeaponInfo->GetWeaponRange();

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Front * 0.5f + TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotVector = TheCamera.Cams[TheCamera.ActiveCam].Front;
    vecShotVector.Normalise();
    vecShotVector *= fRange;
    vecShotVector += vecShotOrigin;

    if (CWorld::ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, true, true, true, true, false,
                                   false, false, false))
    {
        RwV3d ScreenPos = colPoint.GetPosition();
        float ScaleX, ScaleY;

        if (CSprite::CalcScreenCoors(colPoint.GetPosition(), &ScreenPos, &ScaleX, &ScaleY, true, true))
        {
            ScreenCoords->x = ScreenPos.x;
            ScreenCoords->y = ScreenPos.y;
            ScreenCoords->z = ScreenPos.z;
            *fScale = ScaleX / 20.0f;

            CCoronas::RegisterCorona((u_native)this + LASER_SCOPE_DOT_CORONA_ID_OFFSET, NULL, 128, 0, 0, 255,
                                     colPoint.GetPosition(), 1.2f, 50.0f,
                                     CCoronas::CORONATYPE_SHINYSTAR, CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE,
                                     CCoronas::LOSCHECK_OFF, CCoronas::TRAIL_ON, 0.0f, false,
                                     CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
            return true;
        }
    }
    return false;
}

bool CWeapon::FireSniper(CPed *pEntity, CEntity *pTargetEnt, CVector *pTargetPosn)
{
    CWeaponInfo *pWeaponInfo;
    CVector vecShotVelocity, vecShotOrigin;
    bool bFiredByPlayer = false;

    if (FindPlayerPed() == pEntity)
    {
        bFiredByPlayer = true;

        // PC tests the modes in another order than Android's
        if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
              TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS))
            return false;
    }

    pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotVelocity = TheCamera.Cams[TheCamera.ActiveCam].Front;

    if (DotProduct(TheCamera.Cams[TheCamera.ActiveCam].Front, CVector(0.0f, -0.9894f, 0.145f)) > 0.997f)
    {
        CCoronas::MoonSize = (CCoronas::MoonSize + 1) & 7;
    }

    vecShotVelocity.Normalise();
    // A stand-in for code the PC binary proves was there and neither binary's text recovers (was FAKEMATCH #2269),
    // accepted on class K's footing (#3296, 2026-11-20); libGTASA's 2431-2440 are code-less and its bFiredByPlayer is
    // const 0, so mobile compiled the reader out: the same scale in both arms. The original keeps bFiredByPlayer in bl
    // and nothing reads it, so a test of it was there until its arms were merged, after the registers were given out;
    // that it's this statement is a guess (the player's bullet speed and everyone else's)
    if (bFiredByPlayer)
        vecShotVelocity *= SNIPER_BULLET_SPEED;
    else
        vecShotVelocity *= SNIPER_BULLET_SPEED;

    CBulletInfo::AddBullet(pEntity, m_eWeaponType, vecShotOrigin, vecShotVelocity);

    if (pEntity->GetPedType() == PEDTYPE_PLAYER1 || pEntity->GetPedType() == PEDTYPE_PLAYER2)
    {
        CPad::GetPad(pEntity->GetPedType())
            ->StartShake_Distance(240, 128, FindPlayerPed()->GetPosition().x, FindPlayerPed()->GetPosition().y,
                                  FindPlayerPed()->GetPosition().z);

        CamShakeNoPos(&TheCamera, 0.2f);
    }

    if (pEntity->GetIsTypePed())
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, pEntity);
    else if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->pDriver)
        CCrime::ReportCrime(CRIME_POSSESSION_GUN, pEntity, ((CVehicle *)pEntity)->pDriver);

    CEventGunShot eventGunShot(pEntity, vecShotOrigin, vecShotOrigin + vecShotVelocity * 40.0f,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);
    vecShotVelocity.Normalise();
    CEventGunShotWhizzedBy eventGunShotWhizzedBy(pEntity, vecShotOrigin, vecShotOrigin + vecShotVelocity * 40.0f,
                                                 m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED ||
                                                     m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShotWhizzedBy, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pEntity);

    return true;
}

bool CWeapon::TakePhotograph(CEntity *pEntity, CVector *cameraPos)
{
    CVector vecShotOrigin, vecShotVelocity;

    if (cameraPos)
    {
        CVector offset;
        FxSystem_c *pFxSys = g_fxMan.CreateFxSystem("camflash", (RwV3d *)cameraPos, NULL, false);
        if (pFxSys)
        {
            pFxSys->PlayAndKill();
        }
    }

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA)
        return false;

    CPickups::PictureTaken();

    ms_bPhotographHasBeenTaken = true;
    ms_bTakePhoto = true;

    CStats::IncrementStat(PHOTOS_TAKEN, 1.0f);

    CPedPool &pool = CPools::GetPedPool();
    CPed *pPed;
    int32 i = pool.GetSize();
    float Distance, ScaleX, ScaleY;
    RwV3d ScreenCoors, PedCoors, ObjectCoors;
    CColPoint colPoint;
    CEntity *pHitEntity;

    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #1164).
            // Android's (ped - camera).Magnitude() sums y*y first here
            CVector vecDist = pPed->GetPosition() - TheCamera.GetPosition();
            Distance = CMaths::Sqrt(vecDist.x * vecDist.x + vecDist.y * vecDist.y + vecDist.z * vecDist.z);

            if (Distance < PHOTOGRAPH_RANGE)
            {
                // the head
                pPed->GetBonePosition(PedCoors, BONETAG_HEAD, false);

                if (CSprite::CalcScreenCoors(PedCoors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    if (ScreenCoors.x > RsGlobal.screenWidth * 0.1f && ScreenCoors.x < RsGlobal.screenWidth * 0.9f &&
                        ScreenCoors.y > RsGlobal.screenHeight * 0.1f && ScreenCoors.y < RsGlobal.screenHeight * 0.9f)
                    {
                        CVector PullIn = TheCamera.GetPosition() - CVector(PedCoors);
                        PullIn.Normalise();
                        PullIn *= 1.5f;
                        PedCoors.x += PullIn.x;
                        PedCoors.y += PullIn.y;
                        PedCoors.z += PullIn.z;

                        if (!CWorld::ProcessLineOfSight(TheCamera.GetPosition() +
                                                            TheCamera.m_cameraMatrix.GetForward() * 2.0f,
                                                        CVector(PedCoors), colPoint, pHitEntity, true, true, true, true,
                                                        true, true, false, false) ||
                            pHitEntity == pPed)
                        {
                            pPed->m_nPedFlags.bHasBeenPhotographed = true;
                        }
                    }
                }
            }
        }
    }

    CObjectPool &obj_pool = CPools::GetObjectPool();
    CObject *pObject;

    i = obj_pool.GetSize();
    while (i--)
    {
        pObject = obj_pool.GetSlot(i);
        if (pObject)
        {
            ObjectCoors = pObject->GetPosition();
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
            // libGTASA's DWARF has no vecObjectCoors (Android's `CVector(ObjectCoors) - ...` is a
            // temporary). The original copies the coordinates before it reads the camera's position: cl evaluates
            // operator-'s arguments right to left, so Android's temporary is copied after it (the code differs from
            // +358)
            CVector vecObjectCoors = ObjectCoors;
            Distance = (vecObjectCoors - TheCamera.GetPosition()).Magnitude();

            if (Distance < PHOTOGRAPH_RANGE)
            {
                if (CSprite::CalcScreenCoors(ObjectCoors, &ScreenCoors, &ScaleX, &ScaleY, false, true))
                {
                    if (ScreenCoors.x > RsGlobal.screenWidth * 0.1f && ScreenCoors.x < RsGlobal.screenWidth * 0.9f &&
                        ScreenCoors.y > RsGlobal.screenHeight * 0.1f && ScreenCoors.y < RsGlobal.screenHeight * 0.9f)
                    {
                        if (!CWorld::ProcessLineOfSight(TheCamera.GetPosition() +
                                                            TheCamera.m_cameraMatrix.GetForward() * 2.0f,
                                                        CVector(ObjectCoors), colPoint, pHitEntity, true, true, true,
                                                        true, true, true, false, false) ||
                            pHitEntity == pObject)
                        {
                            pObject->m_nObjectFlags.bHasBeenPhotographed = true;
                        }
                    }
                }
            }
        }
    }

    return true;
}

bool CWeapon::FireM16_1stPerson(CPed *pEntity)
{
    CWeaponInfo *pWeaponInfo;
    CVector vecShotTarget, vecShotOrigin, HeliCollCoors;
    CColPoint colPoint;
    CEntity *pHitEntity;
    CVector2D vec2DShotVector;

    // PC tests the modes in another order than Android's
    if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_CAMERA ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_HS ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_M16_1STPERSON_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_SNIPER_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_ROCKETLAUNCHER_RUNABOUT_HS ||
          TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON))
        return false;

    pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    vecShotOrigin = TheCamera.Cams[TheCamera.ActiveCam].Source;
    vecShotTarget = vecShotOrigin + TheCamera.Cams[TheCamera.ActiveCam].Front * 3.0f * pWeaponInfo->GetWeaponRange();

    CWorld::bIncludeDeadPeds = true;
    CWorld::bIncludeCarTyres = true;
    CWorld::bIncludeBikers = true;
    CWorld::pIgnoreEntity = pEntity;
    if (ProcessLineOfSight(vecShotOrigin, vecShotTarget, colPoint, pHitEntity, m_eWeaponType, pEntity, true, true, true,
                           true, true, false, false))
    {
        CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, m_eWeaponType, vecShotOrigin, vecShotTarget);
    }
    CWorld::bIncludeDeadPeds = false;
    CWorld::bIncludeCarTyres = false;
    CWorld::bIncludeBikers = false;
    CWorld::pIgnoreEntity = NULL;

    if (pHitEntity)
    {
        if ((colPoint.GetPosition() - vecShotOrigin).Magnitude2D() >
            TargetWeaponRangeMultiplier(pHitEntity, pEntity) * pWeaponInfo->GetWeaponRange())
        {
            pHitEntity = NULL;
        }
    }

    DoBulletImpact(pEntity, pHitEntity, &vecShotOrigin, &vecShotTarget, &colPoint, 0);

    int32 nHeliDamage = 4;  // unused: libGTASA's DWARF (2677, const 4)

    if (pEntity->GetPedType() == PEDTYPE_PLAYER1 || pEntity->GetPedType() == PEDTYPE_PLAYER2)
    {
        float fCameraShakeMult = 0.0f;
        // a switch here, where Android has an if chain
        switch (m_eWeaponType)
        {
        case WEAPONTYPE_AK47:
            fCameraShakeMult = 0.00015f;
            break;
        case WEAPONTYPE_M4:
            fCameraShakeMult = 0.0003f;
            break;
        default:
            fCameraShakeMult = 0.0002f;
            break;
        }

        if (FindPlayerPed()->m_nPedFlags.bIsDucking || FindPlayerPed()->m_pAttachToEntity)
            fCameraShakeMult *= 0.3f;

        TheCamera.Cams[TheCamera.ActiveCam].Beta += ((CGeneral::GetRandomNumber() & 127) - 64) * fCameraShakeMult;
        TheCamera.Cams[TheCamera.ActiveCam].Alpha += ((CGeneral::GetRandomNumber() & 127) - 64) * fCameraShakeMult;

        uint8 nFreq = 130 + MIN(1.0, MAX(0.0, (20.0 - pWeaponInfo->GetWeaponFiringRate()) / 80.0)) * 80.0;
        uint16 nLength = CTimer::GetTimeStep() * 20000.0f / nFreq;
        CPad::GetPad(pEntity->GetPedType())->StartShake(nLength, nFreq, 0);
    }

    return true;
}

void CWeapon::SetUpPelletCol(int nNumPellets, CEntity *pEntity, CEntity *pHitEntity, CVector &vecStart,
                             CColPoint &colPoint, CMatrix &testMat)
{
    if (ms_PelletTestCol.GetCollisionData() == NULL)
    {
        ms_PelletTestCol.AllocateData(0, 0, MAX_NUM_PELLETS, 0, 0, false);

        // the original stores the radius, the offset and the level in this order (Android sets the level first)
        ms_PelletTestCol.SetBoundRadius(1.0f);
        ms_PelletTestCol.SetBoundOffset(CVector(0.0f, 0.0f, 0.0f));
        ms_PelletTestCol.m_level = 0;
    }

    CCollisionData *pColData = ms_PelletTestCol.GetCollisionData();
    CVector vecShot = colPoint.GetPosition() - vecStart;

    float fRad = PELLET_COL_SCALE_RATIO_MULT * CWorld::fWeaponSpreadRate * vecShot.Magnitude();

    CVector vecPos(0.0f, -fRad, 0.0f);
    pColData->m_pLineArray[0].m_vecStart = vecPos;
    vecPos.y = fRad;
    pColData->m_pLineArray[0].m_vecEnd = vecPos;

    for (int i = 1; i < nNumPellets; i++)
    {
        float fAngle = CGeneral::GetRandomNumberInRange(-PI, PI);
        float fMag = CGeneral::GetRandomNumberInRange(fRad * 0.2f, fRad);

        vecPos.x = CMaths::Cos(fAngle) * fMag;
        vecPos.y = fRad * -2.0f;
        vecPos.z = CMaths::Sin(fAngle) * fMag;
        pColData->m_pLineArray[i].m_vecStart = vecPos;
        vecPos.y = fRad * 2.0f;
        pColData->m_pLineArray[i].m_vecEnd = vecPos;
    }

    pColData->m_nNoOfLines = nNumPellets;

    ms_PelletTestCol.SetBoundRadius(fRad * 2.5f);
    ms_PelletTestCol.SetBoundBoxMin(CVector(-fRad, fRad * -2.0f, -fRad));
    ms_PelletTestCol.SetBoundBoxMax(CVector(fRad, fRad * 2.0f, fRad));

    if (pHitEntity->GetIsTypeBuilding())
    {
        testMat.GetForward() = -colPoint.GetNormal();
        if (CMaths::Abs(colPoint.GetNormal().x) < 0.9f)
            testMat.GetRight() = CrossProduct(colPoint.GetNormal(), CVector(1.0f, 0.0f, 0.0f));
        else
            testMat.GetRight() = CrossProduct(colPoint.GetNormal(), CVector(0.0f, 1.0f, 0.0f));
    }
    else
    {
        vecShot.Normalise();
        testMat.GetForward() = vecShot;
        if (CMaths::Abs(vecShot.z) > 0.9f)
        {
            if (pEntity->GetIsTypePed())
                testMat.GetRight() = CrossProduct(pEntity->GetMatrix().GetForward(), vecShot);
            else
                testMat.GetRight() = CrossProduct(vecShot, CVector(1.0f, 0.0f, 0.0f));
        }
        else
            testMat.GetRight() = CrossProduct(vecShot, CVector(0.0f, 0.0f, 1.0f));
    }

    testMat.GetRight().Normalise();
    testMat.GetUp() = CrossProduct(testMat.GetRight(), testMat.GetForward());
    testMat.GetTranslate() = colPoint.GetPosition();

    if (!pHitEntity->GetIsTypeBuilding())
        testMat.GetTranslate() += -fRad * testMat.GetForward() * DotProduct(colPoint.GetNormal(), testMat.GetForward());
}

bool CWeapon::FireInstantHitFromCar(CVehicle *pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes)
{
    CVector vecShotVector, vecShotOrigin, vecFlashOrigin;

    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());

    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        if (pVehicle->pDriver)
        {
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset();
            RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pVehicle->pDriver->m_pRwObject);
            int32 nBone = RpHAnimIDGetIndex(pHierarchy, pVehicle->pDriver->m_aPedFrames[PED_HANDR]->boneTag);

            RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

            RwV3dTransformPoints(&vecShotOrigin, &vecShotOrigin, 1, pMatrix);
            vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();

            if (LeftIsTrue_FalseIsRight)
                vecShotVector = vecShotOrigin - pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
            else if (RightIsTrue_ForceForBikes)
                vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
            else
                vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetForward();
        }
        else
        {
            if (LeftIsTrue_FalseIsRight)
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(-pVehicle->GetColModel().GetBoundBoxMax().x - 0.25f,
                                                                pModelInfo->GetFrontSeatPosn().y - 0.05f +
                                                                    (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.63f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector =
                    pVehicle->GetMatrix() * CVector(-pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().y,
                                                    pModelInfo->GetFrontSeatPosn().z + 0.6f);
            }
            else if (RightIsTrue_ForceForBikes)
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(pVehicle->GetColModel().GetBoundBoxMax().x + 0.25f,
                                                                pModelInfo->GetFrontSeatPosn().y - 0.18f +
                                                                    (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.52f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector =
                    pVehicle->GetMatrix() * CVector(pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().y,
                                                    pModelInfo->GetFrontSeatPosn().z + 0.5f);
            }
            else
            {
                vecShotOrigin = pVehicle->GetMatrix() * CVector(-0.4f + (CGeneral::GetRandomNumber() & 255) * 0.001f,
                                                                pModelInfo->GetFrontSeatPosn().y +
                                                                    pVehicle->GetColModel().GetBoundBoxMax().y + 0.2f,
                                                                pModelInfo->GetFrontSeatPosn().z + 0.55f);
                vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();
                vecShotVector = pVehicle->GetMatrix() *
                                CVector(0.0f, pWeaponInfo->GetWeaponRange(), pModelInfo->GetFrontSeatPosn().z + 0.5f);
            }
        }
    }
    else
    {
        if (RightIsTrue_ForceForBikes)
        {
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset() * 1.8f;
            vecShotOrigin.z -= 0.1f;
        }
        else
            vecShotOrigin = pWeaponInfo->GetWeaponFireOffset();

        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pVehicle->pDriver->m_pRwObject);
        const int32 nBone = RpHAnimIDGetIndex(pHierarchy, pVehicle->pDriver->m_aPedFrames[PED_HANDR]->boneTag);

        RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + nBone;

        RwV3dTransformPoints(&vecShotOrigin, &vecShotOrigin, 1, pMatrix);
        vecShotOrigin += pVehicle->m_vecMoveSpeed * CTimer::GetTimeStep();

        if (LeftIsTrue_FalseIsRight)
            vecShotVector = vecShotOrigin - pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
        else if (RightIsTrue_ForceForBikes)
            vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetRight();
        else
            vecShotVector = vecShotOrigin + pWeaponInfo->GetWeaponRange() * pVehicle->GetMatrix().GetForward();

        vecFlashOrigin = vecShotOrigin;
    }

    vecShotVector += CVector((CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
                             (CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f,
                             (CGeneral::GetRandomNumber() & 255) * 0.01f - 1.28f);

    DoDriveByAutoAiming(FindPlayerPed(), pVehicle, &vecShotOrigin, &vecShotVector, false);

    CWeapon::FireInstantHitFromCar2(vecShotOrigin, vecShotVector, pVehicle, pVehicle->pDriver);

    return true;
}

void CWeapon::FireInstantHitFromCar2(CVector vecShotOrigin, CVector vecShotTarget, CVehicle *pVehicle,
                                     CEntity *pShotOwner)
{
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);
    CEntity *pHitEntity = NULL;

    CColPoint colPoint;

    CCrime::ReportCrime(CRIME_POSSESSION_GUN, FindPlayerPed(), FindPlayerPed());

    CEventGunShot eventGunShot(pShotOwner ? pShotOwner : pVehicle, vecShotOrigin, vecShotTarget,
                               m_eWeaponType == WEAPONTYPE_PISTOL_SILENCED || m_eWeaponType == WEAPONTYPE_TEARGAS);
    GetEventGlobalGroup()->Add(eventGunShot, false);

    g_InterestingEvents.Add(CInterestingEvents::EGunshotFired, pShotOwner);

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, vecShotOrigin, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.25f,
                           0.22f, 0.0f, CPointLights::FOGEFF_OFF, false, NULL);

    CWorld::bIncludeBikers = true;
    CWorld::pIgnoreEntity = pVehicle;
    ProcessLineOfSight(vecShotOrigin, vecShotTarget, colPoint, pHitEntity, m_eWeaponType, pShotOwner, true, true, true,
                       true, true, false, false);
    CWorld::ResetLineTestOptions();

    DoBulletImpact(pShotOwner, pHitEntity, &vecShotOrigin, &vecShotTarget, &colPoint, 0);
}

void CWeapon::DoDoomAiming(CEntity *pEntity, CVector *pShotOrigin, CVector *pShotTarget)
{
    CEntity *ppResults[MAX_AUTO_AIM_TARGETS];
    int16 nNum, i, BestOne;
    float BestDist, Dist;
    float ShotDist, TargetDist, TargetZ;
    float HorizontalDist, VerticalDist;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2011).
    // the fRange local and the brackets round its lone Magnitude() call. The DWARF has no such
    // local, and libGTASA's operator- and Magnitude are inlined at 2964, FindObjectsInRange's line, so the original
    // passes the length straight. Passed straight, with or without the brackets, cl 13 computes HorizontalDist's ty
    // product before the tx one and gives the matrix pointers other stack slots; through the local without the
    // brackets it's 20 bytes off (Vector.h's Magnitude goes through the bracketed DotProduct)
    float fRange = ((*pShotTarget - *pShotOrigin).Magnitude());
    CWorld::FindObjectsInRange(*pShotOrigin, fRange, true, &nNum, MAX_AUTO_AIM_TARGETS - 1, ppResults, false, true,
                               true, false, false);

    // the DWARF declares BestDist with Dist (2955), and its constant's range starts after FindObjectsInRange, on the
    // row-less line 2966: assigned here, not initialised where it's declared
    BestDist = 10000.0f;
    for (i = 0; i < nNum; i++)
    {
        if (pEntity != ppResults[i] && ((CPed *)pEntity)->CanSeeEntity(ppResults[i], PI / 8.0f))
        {
            // PC tests the statuses in another order than Android's
            if (ppResults[i]->GetStatus() != STATUS_TRAIN_MOVING && ppResults[i]->GetStatus() != STATUS_TRAIN_NOT_MOVING &&
                ppResults[i]->GetStatus() != STATUS_WRECKED)
            {
                bool bIgnore = false;

                HorizontalDist = CMaths::Sqrt((pEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) *
                                                  (pEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) +
                                              (pEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty) *
                                                  (pEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty));
                VerticalDist = ABS(pEntity->GetMatrix().tz - ppResults[i]->GetMatrix().tz);

                if (VerticalDist * 1.5f < HorizontalDist && !bIgnore)
                {
                    Dist = CMaths::Sqrt(HorizontalDist * HorizontalDist + VerticalDist * VerticalDist);
                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        BestOne = i;
                    }
                }
            }
        }
    }

    if (BestDist < 9000.0f)
    {
        CColPoint colPoint;
        CEntity *pHitEntity;

        if (!CWorld::ProcessLineOfSight(*pShotOrigin, ppResults[BestOne]->GetPosition(), colPoint, pHitEntity, true,
                                        false, false, false, false, false, false, true))
        {
            ShotDist = CMaths::Sqrt((pShotTarget->x - pShotOrigin->x) * (pShotTarget->x - pShotOrigin->x) +
                                    (pShotTarget->y - pShotOrigin->y) * (pShotTarget->y - pShotOrigin->y));
            TargetDist = CMaths::Sqrt((ppResults[BestOne]->GetPosition().x - pShotOrigin->x) *
                                          (ppResults[BestOne]->GetPosition().x - pShotOrigin->x) +
                                      (ppResults[BestOne]->GetPosition().y - pShotOrigin->y) *
                                          (ppResults[BestOne]->GetPosition().y - pShotOrigin->y));
            TargetZ = ppResults[BestOne]->GetPosition().z + 0.3f;

            if (ppResults[BestOne]->GetIsTypePed() && ((CPed *)ppResults[BestOne])->m_nPedFlags.bIsDucking)
                TargetZ -= 0.8f;

            pShotTarget->z = pShotOrigin->z + (TargetZ - pShotOrigin->z) * (ShotDist / TargetDist);
        }
    }
}

// vecShot is kept for the second Magnitude: the original recomputes it from the stack after FindObjectsInRange, so it
// isn't Android's ShotLength. Matches with Vector.h's bracketed sum inside Magnitude (10 bytes off without it)
void CWeapon::DoTankDoomAiming(CEntity *pTankEntity, CEntity *pDriverEntity, CVector *pShotOrigin, CVector *pShotTarget)
{
    CEntity *ppResults[MAX_AUTO_AIM_TARGETS];
    int16 nNum, i, BestOne;
    float BestDist, Dist;
    float ShotDist, TargetDist, TargetZ;
    float HorizontalDist, VerticalDist;
    float ShotGoingUpPerMeter;
    CVector FlatOrigin, FlatTarget, FlatPoint;

    FlatOrigin = *pShotOrigin;
    FlatOrigin.z = 0.0f;
    FlatTarget = *pShotTarget;
    FlatTarget.z = 0.0f;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2808).
    // the DWARF has no vecShot, only ShotLength (Magnitude inlined once, at its own line)
    CVector vecShot = *pShotTarget - *pShotOrigin;

    CWorld::FindObjectsInRange(*pShotOrigin, (*pShotTarget - *pShotOrigin).Magnitude(), true, &nNum,
                               MAX_AUTO_AIM_TARGETS - 1, ppResults, false, true, false, false, false);

    // BestDist is set here, not in its declaration as Android has it: libGTASA's location list gives it the constant
    // from +0x8a, the first instruction after this FindObjectsInRange call, which an r15c splice of this assignment
    // reproduces (Android's initialiser starts it at +0x16)
    BestDist = 10000.0f;
    ShotGoingUpPerMeter = (pShotTarget->z - pShotOrigin->z) / vecShot.Magnitude();

    for (i = 0; i < nNum; i++)
    {
        if (pTankEntity != ppResults[i] && pDriverEntity != ppResults[i] &&
            ppResults[i]->GetStatus() != STATUS_TRAIN_MOVING && ppResults[i]->GetStatus() != STATUS_TRAIN_NOT_MOVING &&
            !(ppResults[i]->GetIsTypeVehicle() && ((CVehicle *)ppResults[i])->m_nPhysicalFlags.bRenderScorched))
        {
            HorizontalDist = CMaths::Sqrt((pTankEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) *
                                              (pTankEntity->GetMatrix().tx - ppResults[i]->GetMatrix().tx) +
                                          (pTankEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty) *
                                              (pTankEntity->GetMatrix().ty - ppResults[i]->GetMatrix().ty));
            VerticalDist = ABS(pTankEntity->GetMatrix().tz -
                               (ppResults[i]->GetMatrix().tz + ShotGoingUpPerMeter * HorizontalDist));

            if (VerticalDist * 3.0f < HorizontalDist)
            {
                FlatPoint = ppResults[i]->GetPosition();
                FlatPoint.z = 0.0f;
                if (CCollision::DistToLine(&FlatOrigin, &FlatTarget, &FlatPoint) <
                    ppResults[i]->GetBoundRadius() * 3.0f)
                {
                    Dist = CMaths::Sqrt(HorizontalDist * HorizontalDist + VerticalDist * VerticalDist);
                    if (Dist < BestDist)
                    {
                        BestDist = Dist;
                        BestOne = i;
                    }
                }
            }
        }
    }

    if (BestDist < 9000.0f)
    {
        ShotDist = CMaths::Sqrt((pShotTarget->x - pShotOrigin->x) * (pShotTarget->x - pShotOrigin->x) +
                                (pShotTarget->y - pShotOrigin->y) * (pShotTarget->y - pShotOrigin->y));
        TargetDist = CMaths::Sqrt((ppResults[BestOne]->GetPosition().x - pShotOrigin->x) *
                                      (ppResults[BestOne]->GetPosition().x - pShotOrigin->x) +
                                  (ppResults[BestOne]->GetPosition().y - pShotOrigin->y) *
                                      (ppResults[BestOne]->GetPosition().y - pShotOrigin->y));
        TargetZ = ppResults[BestOne]->GetPosition().z + 0.3f;
        pShotTarget->z = pShotOrigin->z + (TargetZ - pShotOrigin->z) * (ShotDist / TargetDist);
    }
}

void CWeapon::DoDriveByAutoAiming(CEntity *pEntity, CVehicle *pVehicle, CVector *pShotOrigin, CVector *pShotTarget,
                                  bool bDoVehicles)
{
    CEntity *ppResults[2 * MAX_AUTO_AIM_TARGETS];
    int16 nNum, nNumPeds = 0, nNumVehicles = 0, i, BestOne;
    float BestDist, Dist;
    float fAutoAimAngle, fDistanceLimit, ShotLength, LengthToTarget;

    float radius = (*pShotTarget - *pShotOrigin).Magnitude();

    if (pEntity == NULL)
        return;

    CWorld::FindObjectsInRange(*pShotOrigin, radius, true, &nNumPeds, MAX_AUTO_AIM_TARGETS, ppResults, false, false,
                               true, false, false);

    if (bDoVehicles)
    {
        CWorld::FindObjectsInRange(*pShotOrigin, radius, true, &nNumVehicles, MAX_AUTO_AIM_TARGETS,
                                   &ppResults[nNumPeds], false, true, false, false, false);
    }

    nNum = nNumPeds + nNumVehicles;

    // BestDist is set here, not in its declaration as Android has it: libGTASA's location list gives it the constant
    // from +0xc8, right after the nNum sum, which an r15c splice of this assignment reproduces (Android's initialiser
    // starts it at +0x22)
    BestDist = 10000.0f;
    for (i = 0; i < nNum; i++)
    {
        if (pEntity != ppResults[i])
        {
            if (ppResults[i]->GetType() == ENTITY_TYPE_PED && (((CPed *)ppResults[i])->GetPedState() == PED_DIE ||
                                                               ((CPed *)ppResults[i])->GetPedState() == PED_DEAD ||
                                                               ((CPed *)ppResults[i])->m_pAttachToEntity == pVehicle))
                continue;

            Dist = CCollision::DistToLine(pShotOrigin, pShotTarget, &ppResults[i]->GetPosition());

            // the plane test first, and one division by the larger of 5 and the distance, where Android has two
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE || pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
                Dist /= MAX(5.0f, (ppResults[i]->GetPosition() - pVehicle->GetPosition()).Magnitude());
            else
                Dist += (ppResults[i]->GetPosition() - pEntity->GetPosition()).Magnitude() * 0.15f;

            if (DotProduct(*pShotTarget - *pShotOrigin, ppResults[i]->GetPosition() - *pShotOrigin) > 0.0f &&
                Dist < BestDist)
            {
                BestDist = Dist;
                BestOne = i;
            }
        }
    }

    fAutoAimAngle = pVehicle->GetPlaneGunsAutoAimAngle();

    if (fAutoAimAngle > 0.5f)
        fDistanceLimit = CMaths::Tan(DEGTORAD(fAutoAimAngle));
    else
        fDistanceLimit = 2.5f;

    if (BestDist < fDistanceLimit)
    {
        ShotLength = (*pShotOrigin - *pShotTarget).Magnitude();
        LengthToTarget = (*pShotOrigin - ppResults[BestOne]->GetPosition()).Magnitude();
        *pShotTarget =
            *pShotOrigin + (ppResults[BestOne]->GetPosition() - *pShotOrigin) * (ShotLength / LengthToTarget);
    }
}

void CWeapon::Reload(CPed *pOwnerPed)
{
    if (m_nAmmoTotal == 0)
        return;

    uint32 nClipSize = 0;
    if (pOwnerPed)
        nClipSize =
            CWeaponInfo::GetWeaponInfo(m_eWeaponType, pOwnerPed->GetWeaponSkill(m_eWeaponType))->GetWeaponAmmo();
    else
        nClipSize = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponAmmo();

    if ((uint32)m_nAmmoTotal < nClipSize)
        m_nAmmoInClip = m_nAmmoTotal;
    else
        m_nAmmoInClip = nClipSize;
}

void CWeapon::Update(CPed *pOwnerPed)
{
    CWeaponInfo *pWeaponInfo;
    if (pOwnerPed)
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, pOwnerPed->GetWeaponSkill(m_eWeaponType));
    else
        pWeaponInfo = CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD);

    switch (m_eState)
    {
    case WEAPONSTATE_MELEE_MADECONTACT:
        m_eState = WEAPONSTATE_READY;
        StopWeaponEffect();
        break;
    case WEAPONSTATE_OUT_OF_AMMO:
        StopWeaponEffect();
        break;
    default:
        StopWeaponEffect();
        break;

    case WEAPONSTATE_FIRING:
        if (pOwnerPed && (m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN || m_eWeaponType == WEAPONTYPE_SHOTGUN))
        {
            uint16 SampleTimer = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking);

            if (SampleTimer > 0 && CTimer::GetPreviousTimeInMilliseconds() < m_nTimer + SampleTimer &&
                CTimer::GetTimeInMilliseconds() >= m_nTimer + SampleTimer)
            {
                pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
            }

            SampleTimer = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking);

            if (SampleTimer > 0 && CTimer::GetPreviousTimeInMilliseconds() < m_nTimer + SampleTimer &&
                CTimer::GetTimeInMilliseconds() >= m_nTimer + SampleTimer)
            {
                pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
            }
        }

        // A fix of PC's own (#4427, wrapA). PC tests `GetTimeInMilliseconds() > m_nTimer` here and in RELOADING, the
        // shot's or reload's end as a time on the clock, which wraps to 0 after 2^32 ms (49.7 days, which a save
        // carries on): a weapon firing or reloading when it wrapped stayed so (no more shots) until the clock came back
        // round, and one whose end passed 2^32 was ready at once. The time left is now the signed difference, PC's
        // answer for any end within 24.8 days (m_nTimer is always set as the state starts)
        if (CTimer::HasPassed(m_nTimer))
        {
            if (pWeaponInfo->GetWeaponFireType() != FIRETYPE_MELEE && m_nAmmoTotal == 0)
                m_eState = WEAPONSTATE_OUT_OF_AMMO;
            else
                m_eState = WEAPONSTATE_READY;
        }
        break;

    case WEAPONSTATE_RELOADING:
        if (pOwnerPed && m_eWeaponType < WEAPONTYPE_LAST_WEAPONTYPE)
        {
            bool bForceUseAnim = false;
            CAnimBlendAssociation *pReloadAnim = NULL;

            if (pWeaponInfo->GetReloadAnim() &&
                !(CWorld::Players[CWorld::PlayerInFocus].FastReload && pOwnerPed->IsPlayer()))
            {
                pReloadAnim =
                    RpAnimBlendClumpGetAssociation((RpClump *)pOwnerPed->m_pRwObject, pWeaponInfo->GetReloadAnim());
                if (pReloadAnim == NULL)
                    pReloadAnim = RpAnimBlendClumpGetAssociation((RpClump *)pOwnerPed->m_pRwObject,
                                                                 pWeaponInfo->GetCrouchReloadAnim());

                if (pOwnerPed->GetPedIntelligence()->GetTaskUseGun())
                    bForceUseAnim = true;
            }

            if (pReloadAnim)
            {
                float fSampleTime = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking) * 0.001f;
                if (pReloadAnim->GetCurrentTime() >= fSampleTime &&
                    pReloadAnim->GetCurrentTime() - pReloadAnim->GetTimeStep() < fSampleTime)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
                }

                fSampleTime = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking) * 0.001f;
                if (pReloadAnim->GetCurrentTime() >= fSampleTime &&
                    pReloadAnim->GetCurrentTime() - pReloadAnim->GetTimeStep() < fSampleTime)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
                }

                // PC: `GetTimeInMilliseconds() > m_nTimer` (FIRING's note, #4427)
                if (CTimer::HasPassed(m_nTimer) &&
                    pReloadAnim->GetCurrentTime() / pReloadAnim->GetTotalTime() < 0.9f)
                {
                    m_nTimer = CTimer::GetTimeInMilliseconds();
                }
            }
            else if (bForceUseAnim)
            {
                // PC: `GetTimeInMilliseconds() > m_nTimer` (FIRING's note, #4427)
                if (CTimer::HasPassed(m_nTimer))
                    m_nTimer = CTimer::GetTimeInMilliseconds();
            }
            else
            {
                UInt32 CurrentTimer = m_nTimer - pWeaponInfo->GetWeaponReloadTime();
                uint16 SampleTimer = pWeaponInfo->GetReloadSampleTimeA(pOwnerPed->m_nPedFlags.bIsDucking);

                if (SampleTimer > 0 && CTimer::GetPreviousTimeInMilliseconds() < CurrentTimer + SampleTimer &&
                    CTimer::GetTimeInMilliseconds() >= CurrentTimer + SampleTimer)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_A);
                }

                SampleTimer = pWeaponInfo->GetReloadSampleTimeB(pOwnerPed->m_nPedFlags.bIsDucking);

                if (SampleTimer > 0 && CTimer::GetPreviousTimeInMilliseconds() < CurrentTimer + SampleTimer &&
                    CTimer::GetTimeInMilliseconds() >= CurrentTimer + SampleTimer)
                {
                    pOwnerPed->m_PedWeaponAudioEntity.AddAudioEvent(AUDIO_EVENT_WEAPON_RELOAD_B);
                }
            }
        }

        // PC: `GetTimeInMilliseconds() > m_nTimer` (FIRING's note, #4427)
        if (CTimer::HasPassed(m_nTimer))
        {
            Reload(pOwnerPed);
            m_eState = WEAPONSTATE_READY;
        }
        StopWeaponEffect();
        break;
    }
}


// The original's locals, from its DWARF: Temp unused, vecTarget for the hit ped's position, and vBulletPath
// (`*pEndCoors - *pStartCoors`) declared in the hit block itself, not in a block of its own. Its address escapes (to
// CVector::Normalise), so it's live with everything in that block, and that's what has cl store vecTarget's y before
// it loads its z and push InflictDamage's argument after its vector's z store.
void FireOneInstantHitRound(CVector *pStartCoors, CVector *pEndCoors, Int32 Damage)
{
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CPed *pHitPed;
    CVector Temp;

    CPointLights::AddLight(CPointLights::PLTYPE_POINTLIGHT, *pStartCoors, CVector(0.0f, 0.0f, 0.0f), 3.0f, 0.25f, 0.22f,
                           0.0f, CPointLights::FOGEFF_OFF, false, NULL);

    CWorld::ProcessLineOfSight(*pStartCoors, *pEndCoors, colPoint, pHitEntity, true, true, true, true, true, true,
                               false, false);

    if (pHitEntity)
        CBulletTraces::AddTrace(pStartCoors, &colPoint.GetPosition(), 0.02f, 750, 150);
    else
        CBulletTraces::AddTrace(pStartCoors, pEndCoors, 0.02f, 750, 150);

    if (pHitEntity)
    {
        if (pHitEntity->GetIsTypePed())
        {
            pHitPed = (CPed *)pHitEntity;
            int32 nPedState = pHitPed->GetPedState();
            if (!(nPedState == PED_DIE || nPedState == PED_DEAD))
            {
                CVector vecSpatter;
                CVector vecTarget = pHitPed->GetPosition();
                CVector2D vec2DPedDist(pStartCoors->x - vecTarget.x, pStartCoors->y - vecTarget.y);
                int32 dir = pHitPed->GetLocalDirection(vec2DPedDist);
                CAnimBlendAssociation *pNewAnim;
                AnimationId koBaseAnim = ANIM_STD_KO_FRONT;

                pNewAnim = CAnimManager::AddAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                      (AnimationId)(ANIM_STD_HITBYGUN_FRONT + dir));
                pNewAnim->SetBlendAmount(0.0f);
                pNewAnim->SetBlendDelta(8.0f);

                CWeapon::GenerateDamageEvent(pHitPed, NULL, WEAPONTYPE_UZI_DRIVEBY, Damage,
                                             (ePedPieceTypes)colPoint.GetPieceTypeB(), dir);
            }
        }
        else if (pHitEntity->GetIsTypeVehicle())
        {
            ((CVehicle *)pHitEntity)
                ->InflictDamage(NULL, WEAPONTYPE_MICRO_UZI, (float)Damage, CVector(0.0f, 0.0f, 0.0f));
        }

        CVector vBulletPath = *pEndCoors - *pStartCoors;
        vBulletPath.Normalise();
        float fDotP = DotProduct(vBulletPath, colPoint.GetNormal());
        if (fDotP < 0.0f)
        {
            float fAngleOfIncidence = RADTODEG(CMaths::ASin(-fDotP));
            AudioEngine.ReportBulletHit(pHitEntity, colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                        fAngleOfIncidence);
        }
    }
    else
    {
        float WaterLevel;
        CVector SplashPoint;
        if (CWaterLevel::GetWaterLevel(pEndCoors->x, pEndCoors->y, pEndCoors->z + 10.0f, &WaterLevel, true, NULL))
        {
            SplashPoint = *pEndCoors;
            SplashPoint.z = WaterLevel;
            AudioEngine.ReportBulletHit(NULL, SURFACE_TYPE_WATER_SHALLOW, SplashPoint, 0.0f);
        }
    }
}

bool CWeapon::IsTypeMelee() const
{
    return CWeaponInfo::GetWeaponInfo(m_eWeaponType, WEAPONSKILL_STD)->GetWeaponFireType() == FIRETYPE_MELEE;
}

bool CWeapon::IsType2Handed()
{
    if (m_eWeaponType == WEAPONTYPE_M4 || m_eWeaponType == WEAPONTYPE_AK47 || m_eWeaponType == WEAPONTYPE_SPAS12_SHOTGUN ||
        m_eWeaponType == WEAPONTYPE_SHOTGUN || m_eWeaponType == WEAPONTYPE_SNIPERRIFLE ||
        m_eWeaponType == WEAPONTYPE_FLAMETHROWER || m_eWeaponType == WEAPONTYPE_COUNTRYRIFLE)
        return true;

    return false;
}

bool CWeapon::IsTypeProjectile()
{
    if (m_eWeaponType == WEAPONTYPE_GRENADE || m_eWeaponType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE ||
        m_eWeaponType == WEAPONTYPE_TEARGAS || m_eWeaponType == WEAPONTYPE_MOLOTOV ||
        m_eWeaponType == WEAPONTYPE_FREEFALL_BOMB)
        return true;

    return false;
}

bool CWeapon::CanBeUsedFor2Player()
{
    return CanBeUsedFor2Player(m_eWeaponType);
}

bool CWeapon::CanBeUsedFor2Player(eWeaponType WeaponType)
{
    switch (WeaponType)
    {
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_SNIPERRIFLE:
    case WEAPONTYPE_ROCKETLAUNCHER:
    case WEAPONTYPE_PARACHUTE:
        return false;
    default:
        return true;
    }
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2927; closed as unimprovable, maintainer 2026-11-19)
// nullsub_478 is written as a free function with its placeholder name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void nullsub_478()
{
}

// nAnimIds' slots: the left, right and forward drive-by animations
enum
{
    DB_LHS,
    DB_RHS,
    DB_FWD,
};

void CVehicle::DoDriveByShootings()
{
    bool bLookLeft = false;
    bool bLookRight = false;
    bool bCanShootFwd = false;
    bool bFireWeapon = false;

    CPlayerPed *pPlayerPed = (CPlayerPed *)pDriver;
    if (pPlayerPed == NULL)
        return;

    CPlayerInfo *pPlayer = pPlayerPed->GetPlayerInfoForThisPlayerPed();
    if (pPlayer == NULL || !pPlayer->bCanDoDriveBy)
        return;

    CPad *pPad = pPlayerPed->GetPadFromPlayer();
    if (pPad == NULL)
        return;

    CWeapon *pWeapon = pPlayerPed->GetWeapon();

    if (CWeaponInfo::GetWeaponInfo(pWeapon->m_eWeaponType, WEAPONSKILL_STD)->m_nWeaponSlot != WEAPONSLOT_TYPE_SMG)
        return;

    if (GetVehicleType() == VEHICLE_TYPE_BMX)
    {
        if (pPad->GetCarGunFired() == 1)
            bFireWeapon = true;
    }
    else if (pPad->GetCarGunFired())
        bFireWeapon = true;

    AnimationId nAnimIds[3];
    AssocGroupId nAnimGroup = ANIM_STD_PED;

    if (GetRideAnimData())
    {
        bCanShootFwd = true;
        nAnimGroup = GetRideAnimData()->m_animGroup;
        nAnimIds[DB_LHS] = ANIM_BIKE_DRIVEBY_LHS;
        nAnimIds[DB_RHS] = ANIM_BIKE_DRIVEBY_RHS;
        nAnimIds[DB_FWD] = ANIM_BIKE_DRIVEBY_FORWARD;
    }
    else if (m_nVehicleFlags.bLowVehicle)
    {
        nAnimIds[DB_LHS] = ANIM_STD_CAR_DRIVEBY_LEFT_LO;
        nAnimIds[DB_RHS] = ANIM_STD_CAR_DRIVEBY_RIGHT_LO;
        nAnimIds[DB_FWD] = ANIM_STD_NUM;
    }
    else
    {
        nAnimIds[DB_LHS] = ANIM_STD_CAR_DRIVEBY_LEFT;
        nAnimIds[DB_RHS] = ANIM_STD_CAR_DRIVEBY_RIGHT;
        nAnimIds[DB_FWD] = ANIM_STD_NUM;
    }

    pWeapon->Update(NULL);

    CAnimBlendAssociation *pAnim = NULL;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN || TheCamera.m_bObbeCinematicCarCamOn ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
    {
        if (pPad->GetLookLeft())
            bLookLeft = true;
        if (pPad->GetLookRight())
            bLookRight = true;
    }
    else
    {
        if (TheCamera.Cams[TheCamera.ActiveCam].LookingLeft)
            bLookLeft = true;
        if (TheCamera.Cams[TheCamera.ActiveCam].LookingRight)
            bLookRight = true;
    }

    if (((bCanShootFwd && bFireWeapon) || (!bCanShootFwd && (bLookLeft || bLookRight))) && pWeapon->m_nAmmoTotal > 0)
    {
        if (bLookLeft)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_LHS]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_LHS],
                                                     16.0f);
        }
        else if (bLookRight)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_RHS]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_RHS],
                                                     16.0f);
        }
        else if (bCanShootFwd)
        {
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_FWD]);
            if (pAnim == NULL || pAnim->GetBlendDelta() < 0.0f)
                pAnim = CAnimManager::BlendAnimation((RpClump *)pPlayerPed->m_pRwObject, nAnimGroup, nAnimIds[DB_FWD],
                                                     16.0f);
        }

        if (pAnim == NULL || (!pAnim->IsFlagSet(ABA_FLAG_ISPLAYING) && pAnim->GetBlendAmount() > 0.99f))
        {
            if (bFireWeapon)
            {
                // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > m_nTimer`, so a drive-by fired
                // in the second before the clock wrapped at 2^32 ms (49.7 days) left no more drive-by shots until it
                // came back round. Now the signed difference; 0, a weapon's start, keeps PC's own test
                if (pWeapon->m_nTimer == 0 ? CTimer::GetTimeInMilliseconds() > 0
                                           : CTimer::HasPassed(pWeapon->m_nTimer))
                {
                    pWeapon->FireFromCar(this, bLookLeft, bLookRight);
                    pWeapon->m_nTimer = CTimer::GetTimeInMilliseconds() + DRIVEBY_FIRE_TIME;

                    pPlayerPed->DoGunFlash(250, false);
                }
            }
        }
    }
    else
    {
        pWeapon->Reload(NULL);

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_LHS]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);

        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_RHS]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);

        if (bCanShootFwd)
            pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPlayerPed->m_pRwObject, nAnimIds[DB_FWD]);
        if (pAnim)
            pAnim->SetBlendDelta(-8.0f);
    }
}

void CVehicle::DoFixedMachineGuns()
{
    if (TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking != LOOKING_FORWARD)
        return;

    CPad *pPad = CPad::GetPad(0);
    if (pDriver && pDriver->GetPedType() == PEDTYPE_PLAYER2)
        pPad = CPad::GetPad(1);

    if (pPad->GetCarGunFired() && !m_nVehicleFlags.bGunSwitchedOff)
    {
        FireFixedMachineGuns();
    }
    else
    {
        // A fix of PC's own (#4427, wrapA). PC tests `GetTimeInMilliseconds() > TimeOfLastShotFired + ...` here and in
        // FireFixedMachineGuns, so after the clock wrapped at 2^32 ms (49.7 days, which a save carries on) a vehicle
        // that fired before it couldn't fire or reload its fixed guns until the clock came back round. The time since
        // is now the signed difference (the reload stores a time ahead of the clock); 0, a new vehicle's, keeps PC's
        // own test, which is right past 2^31 too
        if (TimeOfLastShotFired == 0
                ? CTimer::GetTimeInMilliseconds() > FIXED_MACHINE_GUN_RELOAD_TIME
                : CTimer::GetTimeSince(TimeOfLastShotFired) > FIXED_MACHINE_GUN_RELOAD_TIME)
        {
            AmmoInClip = FIXED_MACHINE_GUN_CLIP;
        }
    }
}

void CVehicle::FireFixedMachineGuns()
{
    CVector Temp, StartCoors, EndCoors;

    // PC: `GetTimeInMilliseconds() > TimeOfLastShotFired + FIXED_MACHINE_GUN_FIRE_TIME` (DoFixedMachineGuns' note)
    if (TimeOfLastShotFired == 0
            ? CTimer::GetTimeInMilliseconds() > FIXED_MACHINE_GUN_FIRE_TIME
            : CTimer::GetTimeSince(TimeOfLastShotFired) > FIXED_MACHINE_GUN_FIRE_TIME)
    {
        float ForwardX, ForwardY, Length;

        ForwardX = GetMatrix().GetForward().x;
        ForwardY = GetMatrix().GetForward().y;
        Length = MAX(0.1f, CMaths::Sqrt(ForwardX * ForwardX + ForwardY * ForwardY));
        ForwardX /= Length;
        ForwardY /= Length;

        TimeOfLastShotFired = CTimer::GetTimeInMilliseconds();

        Temp = CVector(2.0f, 2.5f, 1.0f);
        StartCoors = GetMatrix() * Temp;
        EndCoors = StartCoors + CVector(ForwardX * FIXED_MACHINE_GUN_RANGE, ForwardY * FIXED_MACHINE_GUN_RANGE, 0.0f);
        EndCoors += CVector(((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f);
        CWeapon::DoTankDoomAiming(this, pDriver, &StartCoors, &EndCoors);
        FireOneInstantHitRound(&StartCoors, &EndCoors, FIXED_MACHINE_GUN_DAMAGE);

        Temp = CVector(-2.0f, 2.5f, 1.0f);
        StartCoors = GetMatrix() * Temp;
        EndCoors = StartCoors + CVector(ForwardX * FIXED_MACHINE_GUN_RANGE, ForwardY * FIXED_MACHINE_GUN_RANGE, 0.0f);
        EndCoors += CVector(((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.015f,
                            ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f);
        CWeapon::DoTankDoomAiming(this, pDriver, &StartCoors, &EndCoors);
        FireOneInstantHitRound(&StartCoors, &EndCoors, FIXED_MACHINE_GUN_DAMAGE);

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE_PLANE, WEAPONTYPE_M4, this);

        AmmoInClip--;
        if (AmmoInClip == 0)
        {
            AmmoInClip = FIXED_MACHINE_GUN_CLIP;
            TimeOfLastShotFired = CTimer::GetTimeInMilliseconds() + FIXED_MACHINE_GUN_RELOAD_TIME;
        }
    }
}

bool CWeapon::HasWeaponAmmoToBeUsed()
{
    switch (m_eWeaponType)
    {
    case WEAPONTYPE_UNARMED:
    case WEAPONTYPE_BRASSKNUCKLE:
    case WEAPONTYPE_GOLFCLUB:
    case WEAPONTYPE_NIGHTSTICK:
    case WEAPONTYPE_KNIFE:
    case WEAPONTYPE_BASEBALLBAT:
    case WEAPONTYPE_KATANA:
    case WEAPONTYPE_CHAINSAW:
    case WEAPONTYPE_DILDO1:
    case WEAPONTYPE_DILDO2:
    case WEAPONTYPE_VIBE1:
    case WEAPONTYPE_VIBE2:
    case WEAPONTYPE_FLOWERS:
    case WEAPONTYPE_PARACHUTE:
        return true;
    default:
        return m_nAmmoTotal;
    }
}

void CWeapon::CheckForShootingVehicleOccupant(CEntity **ppHitEntity, CColPoint *pColPoint, eWeaponType nWeaponType,
                                              const CVector &vecShotStart, const CVector &vecShotEnd)
{
    CColPoint TempColPoint;

    bool bHitAPedInAVehicle;
    CVehicle *pHitVehicle;

    CColLine BulletLine;
    CColSphere HeadSphere;
    float CollisionRatio;

    UInt16 passenger_loop;

    if (!(*ppHitEntity)->GetIsTypeVehicle())
        return;

    pHitVehicle = (CVehicle *)*ppHitEntity;

    TempColPoint = *pColPoint;

    CollisionRatio = 1.0f;
    bHitAPedInAVehicle = false;

    BulletLine = CColLine(vecShotStart, vecShotEnd);

    if (pHitVehicle->pDriver && pHitVehicle->pDriver->m_nPedFlags.bCanBeShotInVehicle)
    {
        CVector vec(0.0f, 0.0f, 0.0f);
        RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pHitVehicle->pDriver->m_pRwObject);
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, pHitVehicle->pDriver->m_aPedFrames[PED_HEAD]->boneTag);

        RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

        RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

        HeadSphere.Set(0.2f, CVector(vec.x, vec.y, vec.z + 0.1f), 0, PED_SPHERE_HEAD, COL_LIGHTING_FULL);

        if (CCollision::ProcessLineSphere(BulletLine, HeadSphere, *pColPoint, CollisionRatio))
        {
            *ppHitEntity = pHitVehicle->pDriver;
            bHitAPedInAVehicle = true;
        }
    }

    for (passenger_loop = 0; passenger_loop < MAX_PASSENGERS; passenger_loop++)
    {
        if (pHitVehicle->pPassengers[passenger_loop] &&
            pHitVehicle->pPassengers[passenger_loop]->m_nPedFlags.bCanBeShotInVehicle)
        {
            CVector vec(0.0f, 0.0f, 0.0f);
            RpHAnimHierarchy *pHierarchy =
                GetAnimHierarchyFromSkinClump((RpClump *)pHitVehicle->pPassengers[passenger_loop]->m_pRwObject);
            int32 nBone = RpHAnimIDGetIndex(pHierarchy,
                                            pHitVehicle->pPassengers[passenger_loop]->m_aPedFrames[PED_HEAD]->boneTag);

            RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone];

            RwV3dTransformPoints(&vec, &vec, 1, pMatrix);

            HeadSphere.Set(0.2f, CVector(vec.x, vec.y, vec.z + 0.1f), 0, PED_SPHERE_HEAD, COL_LIGHTING_FULL);

            if (CCollision::ProcessLineSphere(BulletLine, HeadSphere, *pColPoint, CollisionRatio))
            {
                *ppHitEntity = pHitVehicle->pPassengers[passenger_loop];
                bHitAPedInAVehicle = true;
            }
        }
    }

    if (pHitVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR &&
        DotProduct(vecShotEnd - vecShotStart, pHitVehicle->GetMatrix().GetForward()) < 0.0f &&
        (DotProduct(vecShotEnd - vecShotStart, pHitVehicle->GetMatrix().GetUp()) <= 0.0f ||
         pHitVehicle->m_nVehicleFlags.bIsBig))
    {
        CColModel &VehicleCol = pHitVehicle->GetColModel();
        CCollisionData *pColData = VehicleCol.GetCollisionData();

        if (pColData->m_nNoOfTriangles > 0)
        {
            bool bHitWindScreen = false;

            CMatrix &matA = pHitVehicle->GetMatrix();
            CMatrix matBA = Invert(matA, matBA);

            BulletLine.m_vecStart = matBA * BulletLine.m_vecStart;
            BulletLine.m_vecEnd = matBA * BulletLine.m_vecEnd;

            CCollision::CalculateTrianglePlanes(&VehicleCol);
            for (int16 i = 0; i < pColData->m_nNoOfTriangles; i++)
            {
                if (g_surfaceInfos.IsGlass(pColData->m_pTriangleArray[i].m_nSurfaceType))
                {
                    if (CCollision::TestLineTriangle(BulletLine, pColData->m_pTriCompressedVectorArray,
                                                     pColData->m_pTriangleArray[i], pColData->m_pTrianglePlaneArray[i]))
                    {
                        bHitWindScreen = true;
                        break;
                    }
                }
            }

            if (bHitWindScreen)
            {
                CAutomobile *pCar = (CAutomobile *)pHitVehicle;
                if (pCar->Damage.ProgressPanelDamage(WINDSCREEN_PANEL))
                {
                    if (pCar->Damage.GetPanelStatus(WINDSCREEN_PANEL) == DT_PANEL_BASHED2)
                        pCar->Damage.ProgressPanelDamage(WINDSCREEN_PANEL);
                    pCar->SetPanelDamage(WINDSCREEN_PANEL, true);
                }
            }
        }
    }

    if (!bHitAPedInAVehicle)
    {
        *ppHitEntity = pHitVehicle;
        *pColPoint = TempColPoint;
    }
}

bool CWeapon::ProcessLineOfSight(const CVector &vecShotOrigin, const CVector &vecShotVector, CColPoint &colPoint,
                                 CEntity *&pHitEntity, eWeaponType WeaponType, CEntity *pOwner, bool bCheckBuildings,
                                 bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies,
                                 bool bSeeThroughStuff, bool bIgnoreSomeObjectsForCamera)
{
    CBirds::HandleGunShot(&vecShotOrigin, &vecShotVector);
    CShadows::GunShotSetsOilOnFire(&vecShotOrigin, &vecShotVector);

    return CWorld::ProcessLineOfSight(vecShotOrigin, vecShotVector, colPoint, pHitEntity, bCheckBuildings,
                                      bCheckVehicles, bCheckPeds, bCheckObjects, bCheckDummies, false,
                                      bIgnoreSomeObjectsForCamera, true);
}

CEntity *CWeapon::FindNearestTargetEntityWithScreenCoors(float ScreenX, float ScreenY, float fRange, CVector vecSource,
                                                         float *pTargetScreenX, float *pTargetScreenY)
{
    CVector ScreenCoords;
    CEntity *pResult = NULL;
    float TestDist = RsGlobal.screenWidth / 15.0f, ScaleX, ScaleY, Distance;

    ScreenX = (ScreenX + 1.0f) * 0.5f * RsGlobal.screenWidth;
    ScreenY = (ScreenY + 1.0f) * 0.5f * RsGlobal.screenHeight;

    CPedPool &PedPool = CPools::GetPedPool();
    CPed *pPed;
    Int32 i = PedPool.GetSize();

    while (i--)
    {
        pPed = PedPool.GetSlot(i);
        if (pPed && pPed->GetPedState() != PED_DEAD && !pPed->m_nPedFlags.bInVehicle)
        {
            if (CDarkel::ThisPedShouldBeKilledForFrenzy(pPed))
            {
                if (CSprite::CalcScreenCoors(pPed->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    Distance = CMaths::Sqrt((ScreenCoords.x - ScreenX) * (ScreenCoords.x - ScreenX) +
                                            (ScreenCoords.y - ScreenY) * (ScreenCoords.y - ScreenY));

                    if (Distance < TestDist && (pPed->GetPosition() - vecSource).MagnitudeSqr() < fRange * fRange)
                    {
                        TestDist = Distance;
                        pResult = pPed;

                        if (pTargetScreenX)
                        {
                            *pTargetScreenX = ScreenCoords.x / (0.5f * RsGlobal.screenWidth) - 1.0f;
                            *pTargetScreenY = ScreenCoords.y / (0.5f * RsGlobal.screenHeight) - 1.0f;
                        }
                    }
                }
            }
        }
    }

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    i = VehiclePool.GetSize();

    while (i--)
    {
        pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle != FindPlayerVehicle())
        {
            if (CDarkel::ThisVehicleShouldBeKilledForFrenzy(pVehicle))
            {
                if (CSprite::CalcScreenCoors(pVehicle->GetPosition(), &ScreenCoords, &ScaleX, &ScaleY, true, true))
                {
                    Distance = CMaths::Sqrt((ScreenCoords.x - ScreenX) * (ScreenCoords.x - ScreenX) +
                                            (ScreenCoords.y - ScreenY) * (ScreenCoords.y - ScreenY));

                    if (Distance < TestDist && (pVehicle->GetPosition() - vecSource).MagnitudeSqr() < fRange * fRange)
                    {
                        TestDist = Distance;
                        pResult = pVehicle;

                        if (pTargetScreenX)
                        {
                            *pTargetScreenX = ScreenCoords.x / (0.5f * RsGlobal.screenWidth) - 1.0f;
                            *pTargetScreenY = ScreenCoords.y / (0.5f * RsGlobal.screenHeight) - 1.0f;
                        }
                    }
                }
            }
        }
    }

    return pResult;
}

CEntity *CWeapon::PickTargetForHeatSeekingMissile(CVector Origin, CVector AimingVector, float Tolerance,
                                                  CEntity *pException, bool bPlanesPriority,
                                                  CEntity *pPreferredExistingTarget)
{
    CEntity *pResult = NULL;
    float BestValSoFar = 99999.9f, TestVal;

    Origin += AimingVector * 5.0f;

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->m_nVehicleFlags.bVehicleCanBeTargettedByHS &&
            pVehicle->m_nHealth > 0.0f)
        {
            TestVal = EvaluateTargetForHeatSeekingMissile(pVehicle, Origin, AimingVector, Tolerance, bPlanesPriority,
                                                          pPreferredExistingTarget);

            if (TestVal >= 0.0f)
            {
                if (TestVal < BestValSoFar)
                {
                    BestValSoFar = TestVal;
                    pResult = pVehicle;
                }
            }
        }
    }
    return pResult;
}

float CWeapon::EvaluateTargetForHeatSeekingMissile(CEntity *pPotentialTarget, CVector &vOrigin, CVector &vAimingVector,
                                                   float fTolerance, bool bPlanesPriority,
                                                   CEntity *pPreferredExistingTarget)
{
    float Distance = (pPotentialTarget->GetPosition() - vOrigin).Magnitude();
    CVector EndOfTestLine = vOrigin + 250.0f * vAimingVector;
    CVector TestPos = pPotentialTarget->GetPosition();
    float DistanceFromLine = CCollision::DistToLine(&vOrigin, &EndOfTestLine, &TestPos);
    float TestVal = DistanceFromLine / Distance + CMaths::Sqrt(Distance) * 0.1f;

    if (DistanceFromLine * fTolerance < Distance)
    {
        if (bPlanesPriority && pPotentialTarget->GetType() == ENTITY_TYPE_VEHICLE)
        {
            CVehicle *pVehicle = (CVehicle *)pPotentialTarget;
            if (pVehicle->GetVehicleType() == VEHICLE_TYPE_HELI || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
            {
                TestVal *= 0.25f;
            }
        }

        if (pPreferredExistingTarget && pPreferredExistingTarget == pPotentialTarget)
        {
            TestVal *= 0.25f;
        }
        return TestVal;
    }
    return -1.0f;
}

void CWeapon::DoWeaponEffect(CVector shotOrigin, CVector shotVector)
{
    char fxName[32];
    bool8 createFx = false;
    eWeaponType weaponType = GetWeaponType();

    if (weaponType == WEAPONTYPE_FLAMETHROWER)
    {
        strcpy(fxName, "flamethrower");
        createFx = true;
    }
    else if (weaponType == WEAPONTYPE_SPRAYCAN)
    {
        strcpy(fxName, "spraycan");
        createFx = true;
    }
    else if (weaponType == WEAPONTYPE_EXTINGUISHER)
    {
        strcpy(fxName, "extinguisher");
        createFx = true;
    }

    if (createFx)
    {
        if (m_pWeaponFxSys == NULL)
        {
            RwMatrix *pAimMat = RwMatrixCreate();
            g_fx.CreateMatFromVec(pAimMat, &shotOrigin, &shotVector);
            CVector offset(0.0f, 0.0f, 0.0f);
            m_pWeaponFxSys = g_fxMan.CreateFxSystem(fxName, (RwV3d *)&offset, pAimMat, false);

            if (m_pWeaponFxSys)
            {
                m_pWeaponFxSys->CopyParentMatrix();
                m_pWeaponFxSys->Play();
                m_pWeaponFxSys->SetMustCreatePrts(true);
                m_pWeaponFxSys->SetConstTime(true, 1.0f);
            }
            RwMatrixDestroy(pAimMat);
        }
        else
        {
            RwMatrix *pAimMat = RwMatrixCreate();
            g_fx.CreateMatFromVec(pAimMat, &shotOrigin, &shotVector);
            m_pWeaponFxSys->SetMatrix(pAimMat);
            m_pWeaponFxSys->SetConstTime(true, 1.0f);
            RwMatrixDestroy(pAimMat);
        }
    }
    else
        StopWeaponEffect();
}

void CWeapon::StopWeaponEffect()
{
    if (m_pWeaponFxSys && GetWeaponType() != WEAPONTYPE_MOLOTOV)
    {
        m_pWeaponFxSys->Kill();
        m_pWeaponFxSys = NULL;
    }
}

float CWeapon::TargetWeaponRangeMultiplier(CEntity *pTarget, CEntity *pOwner)
{
    if (pTarget && pOwner)
    {
        if (pTarget->GetIsTypeVehicle())
        {
            CVehicle *pVeh = (CVehicle *)pTarget;
            if (pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                return 3.0f;
        }
        if (pTarget->GetType() == ENTITY_TYPE_PED)
        {
            CPed *pPed = (CPed *)pTarget;
            // Fix from SilentPatch (MIT, by Silent): enemies became too accurate after the player had been in a car.
            // m_pMyVehicle stays set after the ped gets out (it's the last car), so a ped on foot still counted as in
            // a car and the shooter's range was tripled; only a ped who is in the car counts now
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                    return 3.0f;
            }
            if (pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetIsTypeVehicle())
            {
                CVehicle *pVeh = (CVehicle *)pPed->m_pAttachToEntity;
                if (pVeh->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
                    return 3.0f;
            }
        }

        if (pOwner->GetIsTypePed() && ((CPed *)pOwner)->IsPlayer())
        {
            // two ifs here, where Android has one ?: (and the ped test isn't an else): the 3.0f returns share one block
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TWOPLAYER_IN_CAR_AND_SHOOTING)
                return 2.0f;
            if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_HELICANNON_1STPERSON)
                return 3.0f;
        }
    }
    return 1.0f;
}
