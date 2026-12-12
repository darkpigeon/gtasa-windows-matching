#include "ProjectileInfo.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first (c89190)
#include "../Core/Camera.h"
#include "explosion.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Placeable.h"
#include "../Core/Pools.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/ObjectData.h"
#include "../Objects/Projectile.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/MemoryMgr.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "Weapon.h"
#include "../Core/ModelIds.h"
#include "../Control/replay.h"

CProjectileInfo gaProjectileInfo[MAX_PROJECTILES];
CProjectile *CProjectileInfo::ms_apProjectile[MAX_PROJECTILES];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's ProjectileInfo.cpp has 30 of their 30 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

void CProjectileInfo::Initialise()
{
    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        ms_apProjectile[i] = NULL;

        gaProjectileInfo[i].m_eProjectileType = WEAPONTYPE_GRENADE;
        gaProjectileInfo[i].m_pEntProjectileOwner = NULL;
        gaProjectileInfo[i].m_fTimeExpires = 0;
        gaProjectileInfo[i].m_bProjectileActive = false;

        gaProjectileInfo[i].m_fxSystem = NULL;
    }
}

void CProjectileInfo::RemoveFXSystem(bool8 instantly)
{
    if (m_fxSystem)
    {
        if (instantly)
            g_fxMan.DestroyFxSystem(m_fxSystem);
        else
            m_fxSystem->Kill();

        m_fxSystem = NULL;
    }
}

void CProjectileInfo::Shutdown()
{
    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        if (gaProjectileInfo[i].m_fxSystem)
        {
            g_fxMan.DestroyFxSystem(gaProjectileInfo[i].m_fxSystem);
            gaProjectileInfo[i].m_fxSystem = NULL;
        }
    }
}

CProjectileInfo *CProjectileInfo::GetProjectileInfo(int32 i)
{
    return &gaProjectileInfo[i];
}

void CProjectileInfo::RemoveNotAdd(CEntity *pProjOwner, eWeaponType ProjType, CVector vecPosn)
{
    if (ProjType == WEAPONTYPE_GRENADE || ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_GRENADE, vecPosn, 0, true, -1.0f, false);
    else if (ProjType == WEAPONTYPE_MOLOTOV)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_MOLOTOV, vecPosn, 0, true, -1.0f, false);
    else if (ProjType == WEAPONTYPE_ROCKET || ProjType == WEAPONTYPE_ROCKET_HS)
        CExplosion::AddExplosion(NULL, pProjOwner, EXP_TYPE_ROCKET, vecPosn, 0, true, -1.0f, false);
}

bool CProjectileInfo::AddProjectile(CEntity *pEntProjOwner, eWeaponType ProjType, CVector vecInitialPosition,
                                    float ThrowForce, CVector *pFireDirn, CEntity *pTargetEntity)
{
    float fHeading;
    float fSpeed;
    CMatrix mat;
    CVector vecMoveSpeed;
    UInt32 TimeExpires;
    float Elasticity = 0.75f;
    bool bDoGravity = true;
    UInt8 CollisionSpecial = 0;

    switch (ProjType)
    {
    case WEAPONTYPE_TEARGAS:
        TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_TEARGAS_LIFETIME;

        if (ThrowForce == 0.0f)
            fSpeed = 0.0f;
        else
            fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

        fHeading = pEntProjOwner->GetHeading();
        mat.SetTranslate(0.0f, 0.0f, 0.0f);
        mat.RotateZ(fHeading);
        mat.Translate(vecInitialPosition);

        vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed,
                               fSpeed * ((ThrowForce + 1.0f) * 0.4f));
        CollisionSpecial = OB_COL_GRENADE;
        Elasticity = 0.5f;
        break;
    case WEAPONTYPE_GRENADE:
    case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
        TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_GRENADE_LIFETIME;

        if (ThrowForce == 0.0f)
            fSpeed = 0.0f;
        else
            fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

        if (ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            fSpeed *= 0.5f;

        fHeading = pEntProjOwner->GetHeading();
        if (pEntProjOwner->GetIsTypeVehicle())
            fHeading = CGeneral::LimitRadianAngle(fHeading + PI);

        mat.SetTranslate(0.0f, 0.0f, 0.0f);
        mat.RotateZ(fHeading);
        mat.Translate(vecInitialPosition);

        vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed,
                               fSpeed * ((ThrowForce + 1.0f) * 0.4f));
        if (pEntProjOwner->GetModelIndex() == MODEL_SENTINEL)
            vecMoveSpeed += ((CPhysical *)pEntProjOwner)->m_vecMoveSpeed;

        CollisionSpecial = OB_COL_GRENADE;
        Elasticity = 0.5f;
        if (ProjType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            Elasticity = 0.03f;
        break;
    case WEAPONTYPE_MOLOTOV:
        TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_GRENADE_LIFETIME;

        fSpeed = ThrowForce * PROJECTILE_THROW_SPEED_MULT + PROJECTILE_THROW_SPEED_BASE;

        if (fSpeed < 0.2f)
            fSpeed = 0.2f;
        fHeading = pEntProjOwner->GetHeading();

        mat.SetTranslate(0.0f, 0.0f, 0.0f);
        mat.RotateZ(fHeading);
        mat.Translate(vecInitialPosition);

        vecMoveSpeed = CVector(CMaths::Sin(fHeading) * fSpeed * -1.0f, CMaths::Cos(fHeading) * fSpeed,
                               (0.4f + 0.2f * ThrowForce) * fSpeed);
        break;
    case WEAPONTYPE_ROCKET:
    case WEAPONTYPE_ROCKET_HS:
        if (ProjType == WEAPONTYPE_ROCKET)
        {
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_ROCKET_LIFETIME;
            fSpeed = PROJECTILE_ROCKET_SPEED;
        }
        else
        {
            TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_ROCKET_HS_LIFETIME;
            fSpeed = PROJECTILE_ROCKET_HS_SPEED;
        }

        if (pEntProjOwner->GetIsTypeVehicle())
        {
            mat = pEntProjOwner->GetMatrix();
            mat.GetTranslate() = vecInitialPosition;
            fSpeed += ((CPhysical *)pEntProjOwner)->m_vecMoveSpeed.Magnitude();
        }
        else if (pEntProjOwner->GetIsTypePed() && ((CPed *)pEntProjOwner)->IsPlayer())
        {
            int TempActiveCam;
            CVector Right;
            TempActiveCam = TheCamera.ActiveCam;
            mat.xy = TheCamera.Cams[TempActiveCam].Front.x;
            mat.xz = TheCamera.Cams[TempActiveCam].Up.x;
            mat.yy = TheCamera.Cams[TempActiveCam].Front.y;
            mat.yz = TheCamera.Cams[TempActiveCam].Up.y;
            mat.zy = TheCamera.Cams[TempActiveCam].Front.z;
            mat.zz = TheCamera.Cams[TempActiveCam].Up.z;
            Right = CrossProduct(TheCamera.Cams[TempActiveCam].Up, TheCamera.Cams[TempActiveCam].Front);
            mat.xx = Right.x;
            mat.yx = Right.y;
            mat.zx = Right.z;
            mat.GetTranslate() = vecInitialPosition;
        }
        else if (pFireDirn)
        {
            mat.GetForward() = *pFireDirn;
            mat.GetRight() = pEntProjOwner->GetMatrix().GetRight();
            mat.GetUp() = CrossProduct(mat.GetRight(), mat.GetForward());
            mat.GetTranslate() = vecInitialPosition;
        }
        else
            mat = pEntProjOwner->GetMatrix();

        vecMoveSpeed = Multiply3x3(mat, CVector(0.0f, fSpeed, 0.0f));
        bDoGravity = false;
        break;
    case WEAPONTYPE_FREEFALL_BOMB:
        TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_FREEFALL_BOMB_LIFETIME;
        if (pEntProjOwner->GetIsPhysical())
            vecMoveSpeed = ((CPhysical *)pEntProjOwner)->m_vecMoveSpeed;
        else
            vecMoveSpeed.x = vecMoveSpeed.y = vecMoveSpeed.z = 0.0f;
        mat = pEntProjOwner->GetMatrix();
        mat.GetTranslate() = vecInitialPosition;
        break;
    case WEAPONTYPE_FLARE:
        CStreaming::RequestModel(MI_FLARE, 0);
        TimeExpires = CTimer::GetTimeInMilliseconds() + PROJECTILE_FLARE_LIFETIME;
        if (pEntProjOwner->GetIsPhysical())
            vecMoveSpeed = ((CPhysical *)pEntProjOwner)->m_vecMoveSpeed;
        else
            vecMoveSpeed.x = vecMoveSpeed.y = vecMoveSpeed.z = 0.0f;
        mat = pEntProjOwner->GetMatrix();
        mat.GetTranslate() = vecInitialPosition;
        break;
    default:
        break;
    }

    // libGTASA's DWARF has i and physical in one block (449-554) that no test row opens
    {
        // original bug: tests the slot before the bound, so a full table reads gaProjectileInfo[MAX_PROJECTILES]
        int32 i = 0;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as CBulletInfo::AddBullet's: clang 22 and 23
        // (-O2, -O3) take the read past a full table as proof that a slot is always free, drop the bound and the return
        // below, and write the new projectile over whatever follows gaProjectileInfo. The bound first
        while (i < MAX_PROJECTILES && gaProjectileInfo[i].m_bProjectileActive)
        {
            i++;
        }

        if (i == MAX_PROJECTILES)
            return false;

        switch (ProjType)
        {
        case WEAPONTYPE_GRENADE:
        case WEAPONTYPE_TEARGAS:
        case WEAPONTYPE_MOLOTOV:
        case WEAPONTYPE_REMOTE_SATCHEL_CHARGE:
            ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
            if (ms_apProjectile[i])
            {
                CColModel &colModel = CModelInfo::GetColModel(ms_apProjectile[i]->GetModelIndex());
                CCollisionData *pColData = colModel.GetCollisionData();
                // a thrown weapon collides as one sphere, three quarters of its model's bounding sphere
                if (!pColData)
                {
                    colModel.AllocateData(1, 0, 0, 0, 0, false);
                    colModel.GetCollisionData()->m_pSphereArray[0].Set(colModel.GetBoundSphere().m_fRadius * 0.75f,
                                                                       colModel.GetBoundSphere().m_vecCentre,
                                                                       SURFACE_TYPE_GIRDER, 0, COL_LIGHTING_FULL);
                }
                else if (pColData->m_nNoOfSpheres == 0 && pColData->m_pSphereArray == NULL)
                {
                    pColData->m_nNoOfSpheres = 1;
                    pColData->m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(sizeof(CColSphere), 0);
                    pColData->m_pSphereArray[0].Set(colModel.GetBoundSphere().m_fRadius * 0.75f,
                                                    colModel.GetBoundSphere().m_vecCentre, SURFACE_TYPE_GIRDER, 0,
                                                    COL_LIGHTING_FULL);
                }
            }
            break;
        case WEAPONTYPE_ROCKET:
        case WEAPONTYPE_ROCKET_HS:
            ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
            break;
        case WEAPONTYPE_FREEFALL_BOMB:
            ms_apProjectile[i] = new CProjectile(CWeaponInfo::GetWeaponInfo(ProjType, WEAPONSKILL_STD)->GetModelId());
            break;
        case WEAPONTYPE_FLARE:
            ms_apProjectile[i] = new CProjectile(MI_FLARE);
            if (ms_apProjectile[i])
                ms_apProjectile[i]->SetAirResistance(0.9f);
            break;
        }

        if (!ms_apProjectile[i])
            return false;

        gaProjectileInfo[i].m_eProjectileType = ProjType;
        gaProjectileInfo[i].m_pEntProjectileOwner = pEntProjOwner;
        REGREF(pEntProjOwner, &gaProjectileInfo[i].m_pEntProjectileOwner);
        ms_apProjectile[i]->SetMatrix(mat);
        ms_apProjectile[i]->SetMoveSpeed(vecMoveSpeed);
        ms_apProjectile[i]->m_nPhysicalFlags.bDoGravity = bDoGravity;
        gaProjectileInfo[i].m_fTimeExpires = TimeExpires;
        ms_apProjectile[i]->m_fElasticity = Elasticity;

        if (CollisionSpecial == OB_COL_GRENADE)
            ms_apProjectile[i]->m_pObjectInfo = &CObjectData::ms_aObjectInfo[OBJECT_INFO_GRENADE];

        gaProjectileInfo[i].m_pTargetEntity = pTargetEntity;
        if (pTargetEntity)
            REGREF(pTargetEntity, &gaProjectileInfo[i].m_pTargetEntity);

        gaProjectileInfo[i].m_bProjectileActive = true;
        CWorld::Add(ms_apProjectile[i]);
        REGREF(ms_apProjectile[i], (CEntity **)&ms_apProjectile[i]);
        gaProjectileInfo[i].OldCoors = ms_apProjectile[i]->GetPosition();

        if (ProjType == WEAPONTYPE_ROCKET || ProjType == WEAPONTYPE_ROCKET_HS)
        {
        }
        else if (ProjType == WEAPONTYPE_TEARGAS)
        {
            RwV3d offset = {0.0f, 0.0f, 0.0f};
            RwMatrix *pParentMat = ms_apProjectile[i]->GetRwMatrix();
            if (pParentMat)
            {
                gaProjectileInfo[i].m_fxSystem = g_fxMan.CreateFxSystem("teargasAD", &offset, pParentMat, false);
                if (gaProjectileInfo[i].m_fxSystem)
                    gaProjectileInfo[i].m_fxSystem->Play();
            }
        }

        CPhysical *physical = ms_apProjectile[i];
        physical->m_pNOCollisionVehicle = pEntProjOwner;
        physical->SetUsesCollisionRecords(true);

        // original bug (probably): the owner is made to ignore collisions with itself rather than with the projectile
        if (pEntProjOwner)
            switch (pEntProjOwner->GetType())
            {
            case ENTITY_TYPE_OBJECT:
                if (!((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle)
                    ((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                break;
            case ENTITY_TYPE_VEHICLE:
                if (!((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle)
                    ((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                break;
            case ENTITY_TYPE_PED:
                if (!((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle)
                    ((CPhysical *)pEntProjOwner)->m_pNOCollisionVehicle = pEntProjOwner;
                break;
            default:
                break;
            }

        if (ProjType == WEAPONTYPE_ROCKET_HS)
        {
            Int32 Blip = CRadar::SetEntityBlip(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(ms_apProjectile[i]),
                                               0xff0000ff, BLIPDISPLAY_BLIPONLY, "CODEPRJ");
            CRadar::ChangeBlipScale(Blip, 1);
            if (pEntProjOwner == FindPlayerPed() || pEntProjOwner == FindPlayerVehicle())
                CRadar::ChangeBlipColour(Blip, 0xffffffff);
            else
                CRadar::ChangeBlipColour(Blip, 0xff0000ff);
        }

        AudioEngine.ReportWeaponEvent(AUDIO_EVENT_PROJECTILE_FIRE, ProjType, ms_apProjectile[i]);

        return true;
    }
}

void CProjectileInfo::RemoveDetonatorProjectiles()
{
    int32 i;

    for (i = 0; i < MAX_PROJECTILES; i++)
    {
        if (gaProjectileInfo[i].m_bProjectileActive)
        {
            CProjectile *pProj = ms_apProjectile[i];
            CProjectileInfo *pProjInfo = &gaProjectileInfo[i];

            if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
            {
                CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(),
                                         0, true, -1.0f, false);

                pProjInfo->m_bProjectileActive = false;
                pProjInfo->RemoveFXSystem(false);

                pProj->m_nFlags.bRemoveFromWorld = true;
            }
        }
    }
}

void CProjectileInfo::RemoveProjectile(CProjectileInfo *pProjInfo, CProjectile *pProj)
{
    // an if chain, where Android has a switch: the original tests the types one by one
    if (pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE)
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(), 0,
                                 true, -1.0f, false);
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV)
    {
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_MOLOTOV, pProj->GetPosition(), 0,
                                 true, -1.0f, false);
        if (pProj)
            AudioEngine.ReportObjectDestruction(pProj);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET)
    {
        if (pProjInfo->m_pEntProjectileOwner && pProjInfo->m_pEntProjectileOwner->GetType() == ENTITY_TYPE_VEHICLE)
            CExplosion::AddExplosion(NULL, ((CVehicle *)pProjInfo->m_pEntProjectileOwner)->pDriver, EXP_TYPE_ROCKET,
                                     pProj->GetPosition(), 0, true, -1.0f, false);
        else
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET, pProj->GetPosition(), 0,
                                     true, -1.0f, false);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
    {
        if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed())
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET, pProj->GetPosition(), 0,
                                     true, -1.0f, false);
        else
            CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_ROCKET_WEAK, pProj->GetPosition(),
                                     0, true, -1.0f, false);
    }
    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_FREEFALL_BOMB)
        CExplosion::AddExplosion(NULL, pProjInfo->m_pEntProjectileOwner, EXP_TYPE_GRENADE, pProj->GetPosition(), 0,
                                 true, -1.0f, false);

    pProjInfo->m_bProjectileActive = false;
    pProjInfo->RemoveFXSystem(false);

    CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

    CWorld::Remove(pProj);

    delete pProj;
}

// a rocket's trail, particles a metre of a 25 fps frame's flight (#4956): PC's one a metre of a frame's, at least one
#define ROCKET_TRAIL_PARTICLES_PER_METRE 1.0f

// Updates every active projectile: the elasticity damping, the teargas, the rockets' smoke trail, the timeout and each
// type's own movement and collision tests (an if chain where Android has a switch; PC's heat seeker is a projectile
// type of its own with flare decoys). Matched with three invented parts (the first two accepted as readable on
// 2026-11-24, the third FAKEMATCH #2820):
// - the active test is Android's `pProjInfo->m_bProjectileActive`, which gives the loop top's i * 9 scaled by 4 in
//   both addresses, but pProjInfo only gets its home slot at [esp+30h] (stored before the je, reloaded in the heat
//   seeker's part) when the water test's FX removal also goes through pProjInfo, not Android's gaProjectileInfo[i];
// - vecTestPos is only line 819's inlined GetPosition, without the DWARF's `+ m_vecMoveSpeed` (column 56), and the
//   teargas arm's fx, fy and fz are declared without their constant 0 locations: with the sum, or any of the three
//   values, moveVec's Magnitude sums z, y, x where the original sums x, z, y, a count lever. A plain copy of either
//   operand matches; only the sum's arithmetic and the float values count (2026-11-17: Android's full form matches
//   with 7 to 15 or 24 dead `int` probes ahead of it, the tagged form with 0, 19 or 28 to 31; const, chained, `+=` and
//   one-line spellings are all 7 off);
// - the teargas arm's body is in an `if (1)`, a C1 constant test (cfa's class L, gone before layout): one more 50/50
//   halving of the call's inliner frequency (f 0.3125 -> 0.156, weight 56 -> 76 against 74), so
//   CGeneral::GetRandomNumberInRange(0, 100) stays out of line as in the original (tg738, inl2). Rows leave no level
//   for it: the body's 847:10, 849:11, 850:8 are one tab below the type test (839:8), as the rocket's are (v2820).
//   Closest readable form: no level, 2659 bytes off; the `continue` top is neutral, and no readable code-less form
//   halves the whole loop body either (c13). Other stand-ins: `bool b = true; if (b)` (class V, moves the layout),
//   2479, and r4c's smaller `if (true && ...)` on the random test (it renumbers scopes, renaming statics A/D). See
//   https://github.com/Almamu/gtasa-pc-matching/issues/2820#issuecomment-7206765099
// The rest is backed: the active test wraps the loop body, where Android has `if (!...) continue;` (libGTASA's 778:7
// and 778:18 put the member 11 columns after the condition's start, no `!`, and the rows after it are a tab deeper
// than Android's text), the super missiles' `Accel = A;` ahead of D's Pow call copies the static through edx as the
// original does (wl10), the molotov's `!(... < 2.0f)` test, and bSuperMissiles set by an `if`.
void CProjectileInfo::Update()
{
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile *pProj = ms_apProjectile[i];
        CProjectileInfo *pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            if (pProj->m_nPhysicalFlags.bIsInWater)
                // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2820). Android
                // reads gaProjectileInfo[i]; libGTASA works the element's address out again for this line (780:57) as it
                // does for pProjInfo-> reads (785:19), so its rows can't tell the two spellings of one address apart,
                // and Android's spelling leaves pProjInfo in ebx with no home slot (196 masked lines off)
                pProjInfo->RemoveFXSystem(false);

            if (pProjInfo->m_pEntProjectileOwner)
            {
                if (pProjInfo->m_pEntProjectileOwner->GetType() == ENTITY_TYPE_PED && !((CPed *)pProjInfo->m_pEntProjectileOwner)->IsPointerValid())
                    pProjInfo->m_pEntProjectileOwner = NULL;
            }

            if ((pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE ||
                 pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE || pProjInfo->m_eProjectileType == WEAPONTYPE_TEARGAS) &&
                pProj->m_fElasticity > 0.1f && CMaths::Abs(pProj->m_vecMoveSpeed.x) < 0.05f &&
                CMaths::Abs(pProj->m_vecMoveSpeed.y) < 0.05f && CMaths::Abs(pProj->m_vecMoveSpeed.z) < 0.05f)
                pProj->m_fElasticity = 0.03f;

            {
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2820).
                // the DWARF has vecTestPos = GetPosition() + m_vecMoveSpeed (line 819's column 56), and
                // fx, fy, fz = 0
                CVector vecTestPos = pProj->GetPosition();

                if (pProjInfo->m_eProjectileType == WEAPONTYPE_TEARGAS)
                {
                    if (1) // FAKEMATCH (#2820): a constant test that halves the call's inliner frequency once more, so
                           // GetRandomNumberInRange is called as in the original (the function's notes above)
                    {
                        float fx, fy, fz;

                        // the gas chokes peds once the canister has been out 2.5 s (it lasts 20 s, AddProjectile)
                        // PC: `GetTimeInMilliseconds() > m_fTimeExpires - PROJECTILE_TEARGAS_GAS_TIME_LEFT`, which
                        // goes wrong across the clock's wrap at 2^32 (#4427: the end's test below)
                        if (CTimer::HasPassed(pProjInfo->m_fTimeExpires - PROJECTILE_TEARGAS_GAS_TIME_LEFT))
                        {
                            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The
                            // 1 in 10 chance of a choking damage event (1 health each, CWorld::SetPedsChoking) is
                            // drawn every frame, so the gas hurts faster the higher the frame rate: a ped 1.5 m from a
                            // canister lost 25-37 health at 25 fps and died in 8.3 s at 140 fps, 2.8 s uncapped. Here
                            // it's drawn once every 40 ms of the game clock, PC's frame at its 25 fps
                            if (CTimer::IsNewStep(PROJECTILE_TEARGAS_FRAME_MS) &&
                                CGeneral::GetRandomNumberInRange(0, 100) < 10)
                                CWorld::SetPedsChoking(pProj->GetPosition().x, pProj->GetPosition().y,
                                                       pProj->GetPosition().z, PROJECTILE_TEARGAS_RADIUS,
                                                       pProjInfo->m_pEntProjectileOwner);
                        }
                    }
                }

                if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET ||
                    pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
                {
                    FxPrtMult_c fxMults(0.3f, 0.3f, 0.3f, 0.3f, 0.5f, 1.0f, 0.08f);
                    CVector moveVec = pProj->m_vecMoveSpeed * CTimer::GetTimeStep();
                    float rocketSpeed = moveVec.Magnitude();
                    // A fix of PC's own frame-rate dependence (#4956): a rocket's trail, one particle a metre of this
                    // frame's flight and at least one a frame in PC, is PC's count for a 25 fps frame's flight here,
                    // shared out by the game clock (fx.h)
                    int32 numParticles = FxParticlesThisFrameAlong(ROCKET_TRAIL_PARTICLES_PER_METRE,
                                                                   pProj->m_vecMoveSpeed, pProj->RandomSeed);

                    for (int32 i = 0; i < numParticles; i++)
                    {
                        fxMults.m_red = fxMults.m_green = fxMults.m_blue = CGeneral::GetRandomNumberInRange(0.25f, 0.5f);
                        fxMults.m_life = CGeneral::GetRandomNumberInRange(0.08f, 0.12f);

                        CVector pos = pProj->GetPosition() - moveVec * (1.0f - (float)i / numParticles);

                        CVector vecRand;
                        vecRand.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
                        vecRand.Normalise();
                        CVector projVel = pProj->m_vecMoveSpeed;
                        projVel.Normalise();

                        CVector vel;
                        vel = CrossProduct(projVel, vecRand);
                        vel *= 1.5f;

                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                           FX_LIGHT_MULT_LIMIT, 0);
                    }
                }

                // A fix of PC's own (#4427, wrapA). PC tests `GetTimeInMilliseconds() > m_fTimeExpires`, the end as
                // a time on the clock, which wraps to 0 after 2^32 ms (49.7 days, which a save carries on): a grenade,
                // molotov, tear gas canister or rocket in flight when it wrapped never reached its end (a grenade lying
                // still never went off, a rocket flew on until it hit something), and one thrown in the last seconds
                // before it, whose end passed 2^32, went off at once, in the thrower's hand. The time left is now the
                // signed difference, PC's answer for any end within 24.8 days; 0 is still "no end" (a satchel charge)
                if (pProjInfo->m_fTimeExpires > 0 &&
                    CTimer::HasPassed(pProjInfo->m_fTimeExpires))
                {
                    // a satchel charge never goes off by itself: past its time it waits for the detonator, and when the
                    // player has no detonator left its time is cleared, so it's updated as a plain projectile again
                    if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                    {
                        if (pProjInfo->m_pEntProjectileOwner->GetIsTypePed() &&
                            ((CPed *)pProjInfo->m_pEntProjectileOwner)->IsPlayer())
                        {
                            CPed *pDetonatorPed = (CPed *)pProjInfo->m_pEntProjectileOwner;

                            if (pDetonatorPed->m_WeaponSlots[pDetonatorPed->GetWeaponSlot(WEAPONTYPE_DETONATOR)]
                                        .m_eWeaponType != WEAPONTYPE_DETONATOR ||
                                pDetonatorPed->m_WeaponSlots[pDetonatorPed->GetWeaponSlot(WEAPONTYPE_DETONATOR)]
                                        .m_nAmmoTotal == 0)
                                pProjInfo->m_fTimeExpires = 0;
                        }
                    }
                    else
                        RemoveProjectile(pProjInfo, pProj);
                }
                else
                {
                    // an if chain, where Android has a switch: the original tests rocket, flare, molotov and bomb, heat
                    // seeker, satchel
                    if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET)
                    {
                        pProj->m_vecMoveSpeed +=
                            CTimer::GetTimeStep() * PROJECTILE_ROCKET_ACCEL * pProj->GetMatrix().GetForward();

                        float Speed = pProj->m_vecMoveSpeed.Magnitude();
                        if (Speed > PROJECTILE_ROCKET_MAX_SPEED)
                            pProj->m_vecMoveSpeed *= PROJECTILE_ROCKET_MAX_SPEED / Speed;

                        bool bCollided = pProj->m_nPhysicalFlags.bCollidedThisFrame;
                        if (!bCollided)
                        {
                            CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                            pProj->SetUsesCollision(false);

                            bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true,
                                                                       true, true, true, false, false, false);

                            CWorld::pIgnoreEntity = NULL;
                            pProj->SetUsesCollision(true);
                            pProj->m_pNOCollisionVehicle = pProjInfo->m_pEntProjectileOwner;
                        }

                        if (bCollided)
                        {
                            if (!pProj->m_nNoOfCollisionRecords || !pProj->m_aCollisionRecordPtrs[0] ||
                                (pProj->m_aCollisionRecordPtrs[0] != pProjInfo->m_pEntProjectileOwner &&
                                 pProj->m_aCollisionRecordPtrs[0]->GetModelIndex() != MODEL_MISSILE))
                                RemoveProjectile(pProjInfo, pProj);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_FLARE)
                    {
                        pProj->SetUsesCollision(false);
                        CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;

                        bool bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true,
                                                                        true, true, true, false, false, false);

                        pProj->SetUsesCollision(true);
                        CWorld::pIgnoreEntity = NULL;

                        if (bCollided)
                        {
                            pProj->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
                            pProj->SetPosition(pProjInfo->OldCoors);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV ||
                             pProjInfo->m_eProjectileType == WEAPONTYPE_FREEFALL_BOMB)
                    {
                        CVector Temp = pProj->GetPosition();

                        CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                        pProj->SetUsesCollision(false);

                        if (!pProjInfo->m_pEntProjectileOwner ||
                            !((pProjInfo->OldCoors - pProjInfo->m_pEntProjectileOwner->GetPosition()).MagnitudeSqr() <
                              2.0f))
                        {
                            if (pProj->m_nPhysicalFlags.bCollidedThisFrame ||
                                !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, Temp, true, true, true, true, false,
                                                               false, false))
                                RemoveProjectile(pProjInfo, pProj);
                        }

                        CWorld::pIgnoreEntity = NULL;
                        pProj->SetUsesCollision(true);
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS)
                    {
                        if (pProjInfo->m_pTargetEntity)
                        {
                            if (pProjInfo->m_pTargetEntity == FindPlayerVehicle())
                                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_MISSILE_LOCK, 0.0f, 1.0f);

                            CVector vAimingVector = pProj->GetMatrix().GetForward();
                            CVector vOrigin = pProj->GetPosition();
                            vOrigin += vAimingVector * 1.0f;

                            float fTargetValue = CWeapon::EvaluateTargetForHeatSeekingMissile(
                                pProjInfo->m_pTargetEntity, vOrigin, vAimingVector, HEATSEEK_TARGET_TOLERANCE, true,
                                NULL);
                            float fBestFlareValue = 0.0f;
                            CEntity *pBestFlare = NULL;

                            for (int32 f = 0; f < MAX_PROJECTILES; f++)
                            {
                                CProjectile *pFlare = ms_apProjectile[f];
                                CProjectileInfo *pFlareInfo = &gaProjectileInfo[f];

                                if (pFlareInfo->m_eProjectileType == WEAPONTYPE_FLARE && pFlareInfo->m_bProjectileActive)
                                {
                                    float fFlareValue = CWeapon::EvaluateTargetForHeatSeekingMissile(
                                        pFlare, vOrigin, vAimingVector, HEATSEEK_TARGET_TOLERANCE, true, NULL);
                                    if (fFlareValue >= fBestFlareValue)
                                    {
                                        fBestFlareValue = fFlareValue;
                                        pBestFlare = pFlare;
                                    }
                                }
                            }

                            CEntity *pMissileTarget;
                            if (pBestFlare && fBestFlareValue > fTargetValue)
                                pMissileTarget = pBestFlare;
                            else
                                pMissileTarget = pProjInfo->m_pTargetEntity;

                            // the player's heat seekers fired at a plane steer hard and aim straight at it
                            bool bSuperMissiles = false;
                            if (pMissileTarget->GetIsTypeVehicle())
                            {
                                CVehicle *pVeh = (CVehicle *)pMissileTarget;

                                if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed() ||
                                    pProjInfo->m_pEntProjectileOwner == FindPlayerVehicle())
                                {
                                    if (pVeh->GetVehicleType() == VEHICLE_TYPE_PLANE)
                                        bSuperMissiles = true;
                                }
                            }

                            CVector OurPosInFuture = pProj->GetPosition() + 100.0f * pProj->m_vecMoveSpeed;
                            if (bSuperMissiles)
                                OurPosInFuture = pProj->GetPosition();

                            float Dist = (pProj->GetPosition() - pMissileTarget->GetPosition()).Magnitude();
                            float PredictTarget = CMaths::Min(Dist, 50.0f);
                            if (bSuperMissiles)
                                PredictTarget = CMaths::Min(Dist, 1.5f);

                            CVector PredictedTargetPos = pMissileTarget->GetPosition() +
                                                         PredictTarget * ((CPhysical *)pMissileTarget)->m_vecMoveSpeed;
                            CVector Forward = PredictedTargetPos - OurPosInFuture;

                            CVector VisualForward = pProj->m_vecMoveSpeed;
                            VisualForward.Normalise();
                            float DotPr = DotProduct(VisualForward, Forward);
                            if (DotPr < 0.0f)
                                Forward -= VisualForward * DotPr;
                            Forward.Normalise();

                            float Accel = PROJECTILE_ROCKET_HS_ACCEL;
                            float Friction = 1.0f;
                            if (pProjInfo->m_pEntProjectileOwner == FindPlayerPed() ||
                                pProjInfo->m_pEntProjectileOwner == FindPlayerVehicle())
                                Accel *= 1.3f;

                            if (((CPhysical *)pMissileTarget)->m_vecMoveSpeed.Magnitude() > 0.8f)
                                Accel *= 1.2f;
                            if (bSuperMissiles)
                            {
                                // statics in .data (unk_8d6108 and unk_8d6104, last declared first), Android's unused A
                                // and D
                                static float A = 0.15f;
                                static float D = 0.95f;
                                Accel = A;
                                Friction = CMaths::Pow(D, CTimer::GetTimeStep());
                            }

                            pProj->m_vecMoveSpeed *= Friction;
                            pProj->m_vecMoveSpeed += Forward * (Accel * CTimer::GetTimeStep());

                            float Speed = pProj->m_vecMoveSpeed.Magnitude();
                            if (Speed > PROJECTILE_ROCKET_MAX_SPEED)
                                pProj->m_vecMoveSpeed *= PROJECTILE_ROCKET_MAX_SPEED / Speed;

                            pProj->GetMatrix().xy = VisualForward.x;
                            pProj->GetMatrix().yy = VisualForward.y;
                            pProj->GetMatrix().zy = VisualForward.z;
                        }

                        bool bCollided = pProj->m_nPhysicalFlags.bCollidedThisFrame;
                        if (!bCollided)
                        {
                            CWorld::pIgnoreEntity = pProjInfo->m_pEntProjectileOwner;
                            pProj->SetUsesCollision(false);

                            bCollided = !CWorld::GetIsLineOfSightClear(pProjInfo->OldCoors, pProj->GetPosition(), true,
                                                                       true, true, true, false, false, false);

                            CWorld::pIgnoreEntity = NULL;
                            pProj->SetUsesCollision(true);
                            pProj->m_pNOCollisionVehicle = pProjInfo->m_pEntProjectileOwner;
                        }

                        if (bCollided)
                        {
                            if (!pProj->m_nNoOfCollisionRecords || !pProj->m_aCollisionRecordPtrs[0] ||
                                (pProj->m_aCollisionRecordPtrs[0] != pProjInfo->m_pEntProjectileOwner &&
                                 pProj->m_aCollisionRecordPtrs[0]->GetModelIndex() != MODEL_MISSILE))
                                RemoveProjectile(pProjInfo, pProj);
                        }
                    }
                    else if (pProjInfo->m_eProjectileType == WEAPONTYPE_REMOTE_SATCHEL_CHARGE)
                    {
                        if (pProj->GetDamageImpulseMagnitude() > 0.0f && pProj->GetDamageEntity() &&
                            !pProj->m_pAttachToEntity)
                        {
                            pProj->AttachEntityToEntity(pProj->GetDamageEntity(), NULL, NULL);
                            pProj->SetUsesCollision(false);
                        }
                    }

                }

                pProjInfo->OldCoors = pProj->GetPosition();
            }
        }
    }
}

bool CProjectileInfo::IsProjectileInRange(float MinX, float MaxX, float MinY, float MaxY, float MinZ, float MaxZ,
                                          bool bRemoveThem)
{
    bool bReturnVal = false;

    for (int32 i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile *pProj = ms_apProjectile[i];
        CProjectileInfo *pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            // the types one by one, from the last, where Android tests a range: the original compares 19, 20, 18, 17, 16
            if (pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET || pProjInfo->m_eProjectileType == WEAPONTYPE_ROCKET_HS ||
                pProjInfo->m_eProjectileType == WEAPONTYPE_MOLOTOV || pProjInfo->m_eProjectileType == WEAPONTYPE_TEARGAS ||
                pProjInfo->m_eProjectileType == WEAPONTYPE_GRENADE)
            {
                if (pProj->GetPosition().x >= MinX && pProj->GetPosition().x <= MaxX &&
                    pProj->GetPosition().y >= MinY && pProj->GetPosition().y <= MaxY &&
                    pProj->GetPosition().z >= MinZ && pProj->GetPosition().z <= MaxZ)
                {
                    bReturnVal = true;

                    if (bRemoveThem)
                    {
                        pProjInfo->m_bProjectileActive = false;
                        pProjInfo->RemoveFXSystem(false);

                        CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

                        CWorld::Remove(pProj);

                        delete pProj;
                    }
                }
            }
        }
    }

    return bReturnVal;
}

void CProjectileInfo::RemoveAllProjectiles()
{
    int32 i;

    for (i = 0; i < MAX_PROJECTILES; i++)
    {
        CProjectile *pProj = ms_apProjectile[i];
        CProjectileInfo *pProjInfo = &gaProjectileInfo[i];

        if (pProjInfo->m_bProjectileActive)
        {
            pProjInfo->m_bProjectileActive = false;
            pProjInfo->RemoveFXSystem(true);

            CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(pProj));

            CWorld::Remove(pProj);

            delete pProj;
        }
    }
}

bool CProjectileInfo::RemoveIfThisIsAProjectile(CObject *pObject)
{
    for (Int32 C = 0; C < MAX_PROJECTILES; C++)
    {
        if (ms_apProjectile[C] == pObject && gaProjectileInfo[C].m_bProjectileActive)
        {
            gaProjectileInfo[C].m_bProjectileActive = false;
            gaProjectileInfo[C].RemoveFXSystem(false);

            CRadar::ClearBlipForEntity(BLIPTYPE_OBJECT, CPools::GetObjectPool().GetIndex(ms_apProjectile[C]));

            CWorld::Remove(ms_apProjectile[C]);
            delete ms_apProjectile[C];
            ms_apProjectile[C] = NULL;

            return true;
        }
    }

    return false;
}
