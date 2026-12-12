#include "BulletInfo.h"
#include "../Core/Timer.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855860-855900, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "Weapon.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Crime.h"
#include "../Core/Fire.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Objects/Object.h"
#include "../Objects/ObjectData.h"
#include "../Peds/Ped.h"
#include "../Peds/PedType.h"
#include "../Renderer/glass.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"

// The numbers left bare in this file (#4452) are Android's literals too: the blood's and impacts' 8 particles, the
// hit anims' 8.0f blend delta, the 99.9f collision damage multiplier from which an object doesn't move when shot, and
// the shot's 7.5f push

// Update's fAngleOfIncidence is Maths.h's RADTODEG: libGTASA's row 393:33 puts every operation at the right-hand side's
// first column (was `CMaths::ASin(-fDotP) * 180.0f / PI`)

static CBulletInfo gaBulletInfo[MAX_BULLETS];
// Android's (BulletInfo.cpp:28), the original's .data at 8d60e8 with its strings at 872b18-872b4c; nothing on PC reads it
char *pTempStrings[7] = {"Head", "Chest", "MidSection", "UArmL", "UArmR", "LegL", "LegR"};
CVector PlayerSniperBulletStart;
CVector PlayerSniperBulletEnd;

void CBulletInfo::Initialise()
{
    int32 i;
    for (i = 0; i < MAX_BULLETS; i++)
    {
        gaBulletInfo[i].m_bBulletActive = false;
        gaBulletInfo[i].m_eBulletType = WEAPONTYPE_PISTOL;
        gaBulletInfo[i].m_fTimeExpires = 0;
        gaBulletInfo[i].m_pEntBulletOwner = NULL;
    }
}

void CBulletInfo::Shutdown()
{
}

bool CBulletInfo::AddBullet(CEntity *pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition,
                            CVector vecInitialVelocity)
{
    int32 i = 0;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The slot is read before the bound is tested, so
    // with every bullet in use the loop reads gaBulletInfo[MAX_BULLETS], past the table. That read is undefined
    // behaviour, and clang 22 and 23 (-O2, -O3) take it as proof that a free slot is always found: they drop the bound
    // and the full table's return, and the new bullet is written over whatever follows the table (#5338's cause was the
    // same in CMenuSystem::SwitchOffMenu). The bound first
    while (i < MAX_BULLETS && gaBulletInfo[i].m_bBulletActive)
    {
        i++;
    }

    if (i == MAX_BULLETS)
        return false;

    gaBulletInfo[i].m_pEntBulletOwner = pEntBulletOwner;
    gaBulletInfo[i].m_eBulletType = BulletType;
    gaBulletInfo[i].m_nBulletDamage = CWeaponInfo::GetWeaponInfo(BulletType, WEAPONSKILL_STD)->GetWeaponDamage();
    gaBulletInfo[i].m_vecPosition = vecInitialPosition;
    gaBulletInfo[i].m_vecVelocity = vecInitialVelocity;
    // A fix of PC's own (#4427, wrapA). PC keeps the end as a float, `(int32)(clock + BULLET_LIFETIME)`, and Update
    // ends the bullet once the clock is past it. From 2^31 ms of game clock (24.9 days, which a save carries on) that
    // int32 is negative, so every sniper bullet ended on its first update, a step from the barrel; and one fired in
    // the last second before the clock wraps at 2^32 flew on until it hit something. The end is now the clock's own
    // time, compared as the signed difference. It's PC's float's own value (the sum rounded to a float), and Update
    // rounds the clock as PC's float compare did, so below 2^31 ms every bullet ends on PC's frame
    gaBulletInfo[i].m_fTimeExpires =
        CTimer::FloatTimeToClock((float)(CTimer::GetTimeInMilliseconds() + BULLET_LIFETIME));
    gaBulletInfo[i].m_bBulletActive = true;

    return true;
}

void CBulletInfo::Update()
{
    bool bHit;
    CColPoint colPoint;
    CEntity *pHitEntity = NULL;
    CVector vecStartCoord, vecEndCoord;
    CPed *pHitPed;

    for (int32 i = 0; i < MAX_BULLETS; i++)
    {
        CBulletInfo *pBullet = &gaBulletInfo[i];

        if (pBullet->m_pEntBulletOwner)
        {
            if (pBullet->m_pEntBulletOwner->GetType() == ENTITY_TYPE_PED && !((CPed *)pBullet->m_pEntBulletOwner)->IsPointerValid())
                pBullet->m_pEntBulletOwner = NULL;
        }

        if (!pBullet->m_bBulletActive)
            continue;

        // an expired bullet still travels this one last step
        // PC: `GetTimeInMilliseconds() > m_fTimeExpires`, the clock as a float (AddBullet, #4427)
        if (CTimer::GetTimeDifference(CTimer::GetTimeInMillisecondsAsFloat(), pBullet->m_fTimeExpires) > 0)
            pBullet->m_bBulletActive = false;

        vecStartCoord = pBullet->m_vecPosition;
        vecEndCoord = pBullet->m_vecPosition + pBullet->m_vecVelocity * (CTimer::GetTimeStep() * 0.5f);

        if (vecEndCoord.x <= -WORLD_HALF_SIZE || vecEndCoord.x >= WORLD_HALF_SIZE ||
            vecEndCoord.y <= -WORLD_HALF_SIZE || vecEndCoord.y >= WORLD_HALF_SIZE)
        {
            pBullet->m_bBulletActive = false;
            continue;
        }

        CWorld::bIncludeDeadPeds = true;
        CWorld::bIncludeCarTyres = true;
        CWorld::bIncludeBikers = true;
        CWorld::pIgnoreEntity = pBullet->m_pEntBulletOwner;
        bHit = CWorld::ProcessLineOfSight(vecStartCoord, vecEndCoord, colPoint, pHitEntity, true, true, true, true,
                                          true, false, false, true);
        if (bHit)
        {
            CWeapon::CheckForShootingVehicleOccupant(&pHitEntity, &colPoint, pBullet->m_eBulletType, vecStartCoord,
                                                     vecEndCoord);

            if (pHitEntity->GetIsTypePed())
            {
                pHitPed = (CPed *)pHitEntity;

                if (pHitPed->GetPedState() != PED_DIE && pHitPed->GetPedState() != PED_DEAD &&
                    pHitPed != pBullet->m_pEntBulletOwner)
                {
                    CVector2D vec2DHit = pHitPed->GetPosition() - colPoint.GetPosition();
                    uint8 nDirn = pHitPed->GetLocalDirection(vec2DHit);

                    CWeapon::GenerateDamageEvent(pHitPed, pBullet->m_pEntBulletOwner, pBullet->m_eBulletType,
                                                 pBullet->m_nBulletDamage, (ePedPieceTypes)colPoint.GetPieceTypeB(),
                                                 nDirn);

                    if (pHitPed->m_nPedType == PEDTYPE_COP)
                        CCrime::ReportCrime(CRIME_SHOOT_COP, pHitEntity, (CPed *)pBullet->m_pEntBulletOwner);
                    else
                        CCrime::ReportCrime(CRIME_SHOOT_PED, pHitEntity, (CPed *)pBullet->m_pEntBulletOwner);

                    vecEndCoord = colPoint.GetPosition();
                }

                if (CLocalisation::Blood())
                {
                    g_fx.AddBlood(colPoint.GetPosition(), colPoint.GetNormal(), 8, pHitPed->m_lightingFromCollision);

                    if (pHitPed->GetPedState() == PED_DEAD)
                    {
                        CAnimBlendAssociation *pNewAnim;
                        if (RpAnimBlendClumpGetFirstAssociation((RpClump *)pHitPed->m_pRwObject, ABA_FLAG_USER4))
                            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                                    ANIM_STD_HIT_FLOOR_FRONT, 8.0f);
                        else
                            pNewAnim = CAnimManager::BlendAnimation((RpClump *)pHitPed->m_pRwObject, ANIM_STD_PED,
                                                                    ANIM_STD_HIT_FLOOR, 8.0f);

                        if (pNewAnim)
                        {
                            pNewAnim->SetCurrentTime(0.0f);
                            pNewAnim->SetFlag(ABA_FLAG_ISPLAYING);
                            pNewAnim->ClearFlag(ABA_FLAG_ISFINISHAUTOREMOVE);
                        }
                    }

                    vecEndCoord = colPoint.GetPosition();
                }
            }
            else if (pHitEntity->GetIsTypeVehicle())
            {
                // a ped doesn't damage the vehicle it's attached to (standing on it)
                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() &&
                      ((CPed *)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (colPoint.GetPieceTypeB() >= COLPOINT_PIECETYPE_FRONTLEFTWHEEL &&
                        colPoint.GetPieceTypeB() <= COLPOINT_PIECETYPE_REARRIGHTWHEEL)
                    {
                        ((CVehicle *)pHitEntity)->BurstTyre(colPoint.GetPieceTypeB(), true);
                        g_fx.AddTyreBurst(colPoint.GetPosition(), colPoint.GetNormal());
                    }
                    else
                    {
                        ((CVehicle *)pHitEntity)
                            ->InflictDamage(pBullet->m_pEntBulletOwner, pBullet->m_eBulletType,
                                            pBullet->m_nBulletDamage, colPoint.GetPosition());

                        if (pBullet->m_eBulletType == WEAPONTYPE_FLAMETHROWER)
                            gFireManager.StartFire(pHitEntity, pBullet->m_pEntBulletOwner, FIRE_DEFAULT_SIZE, 1,
                                                   FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
                        else if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                        {
                            float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                            g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(),
                                                 colPoint.GetSurfaceTypeB(), 8, lightMult);
                        }
                    }
                }
            }
            else
            {
                if (TheCamera.IsSphereVisible(colPoint.GetPosition(), 1.0f))
                {
                    float lightMult = CColTriangle::CalculateLighting(colPoint.GetLightingB(), 0.5f);
                    g_fx.AddBulletImpact(colPoint.GetPosition(), colPoint.GetNormal(), colPoint.GetSurfaceTypeB(), 8,
                                         lightMult);
                }

                if (!(pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed() &&
                      ((CPed *)pBullet->m_pEntBulletOwner)->m_pAttachToEntity == pHitEntity))
                {
                    if (pHitEntity->GetIsTypeObject())
                    {
                        CObject *pObj = (CObject *)pHitEntity;

                        if (pObj->m_nCollisionDamageEffect >= D_EFFECT_BREAKABLE)
                        {
                            if (pObj->m_pObjectInfo->m_gunBreakMode == 1)
                                pObj->ObjectDamage(WEAPON_SMASH_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                                   pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                            else if (pObj->m_pObjectInfo->m_gunBreakMode == 2)
                                pObj->ObjectDamage(pObj->m_pObjectInfo->m_smashMult * WEAPON_SMASH_DAMAGE,
                                                   &colPoint.GetPosition(), &colPoint.GetNormal(),
                                                   pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);

                            // original bug (probably): no `else` as in CWeapon::DoBulletImpact, so an object that
                            // breaks by gun break mode 1 or 2 takes this damage too
                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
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
                                pObj->ApplyMoveForce(-7.5f * colPoint.GetNormal());

                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                        }
                        else
                            pObj->ObjectDamage(WEAPON_OBJECT_HIT_DAMAGE, &colPoint.GetPosition(), &colPoint.GetNormal(),
                                               pBullet->m_pEntBulletOwner, pBullet->m_eBulletType);
                    }
                    else if (pHitEntity->GetIsTypeBuilding())
                    {
                        if (pBullet->m_pEntBulletOwner && pBullet->m_pEntBulletOwner->GetIsTypePed())
                        {
                            if (((CPed *)pBullet->m_pEntBulletOwner)->GetPlayerData())
                                ((CPed *)pBullet->m_pEntBulletOwner)->GetPlayerData()->m_nModelIndexOfLastBuildingShot =
                                    pHitEntity->GetModelIndex();
                        }
                    }
                }
            }

            if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
            {
                CVector vBulletPath = vecEndCoord - vecStartCoord;
                vBulletPath.Normalise();
                float fDotP = DotProduct(vBulletPath, colPoint.GetNormal());

                if (fDotP < 0.0f)
                {
                    float fAngleOfIncidence = RADTODEG(CMaths::ASin(-fDotP));
                    AudioEngine.ReportBulletHit(pHitEntity, colPoint.GetSurfaceTypeB(), colPoint.GetPosition(),
                                                fAngleOfIncidence);
                }
            }

            CGlass::WasGlassHitByBullet(pHitEntity, colPoint.GetPosition());
        }

        CWorld::bIncludeDeadPeds = false;
        CWorld::bIncludeCarTyres = false;
        CWorld::bIncludeBikers = false;
        CWorld::pIgnoreEntity = NULL;

        if (pBullet->m_eBulletType == WEAPONTYPE_SNIPERRIFLE)
        {
            PlayerSniperBulletStart = pBullet->m_vecPosition;
            PlayerSniperBulletEnd = vecEndCoord;
            CHeli::TestSniperCollision(&PlayerSniperBulletStart, &PlayerSniperBulletEnd);
        }

        pBullet->m_vecPosition = vecEndCoord;

        if (pHitEntity)
            pBullet->m_bBulletActive = false;
    }
}
