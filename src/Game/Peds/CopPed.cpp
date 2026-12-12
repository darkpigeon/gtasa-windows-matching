#include "copped.h"
#include "PedIntelligence.h"
#include "PedType.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Renderer/Streaming.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452) are each cop type's tuning, written as literals by Android's CopPed.cpp
// too: 1000 rounds of each weapon, the shoot rate, accuracy and armour, the respect radius and count, the line of
// sight check every 32 frames (staggered by RandomSeed), and the arrested criminal's 5 minutes (300000 ms) at a
// smaller removal range

// Android's (CopPed.cpp:13, libGTASA's DWARF :64 with the same values), unread on PC: the file's .data (8d1334)
float fShootingRange[4] = {30.0f, 35.0f, 40.0f, 40.0f};

// ped model ids: 283 is the rural cop, 284 the bike cop, 285 SWAT, 286 FBI, 287 army
CCopPed::CCopPed(eCopType CopType) : CPed(PEDTYPE_COP)
{
    m_CopType = CopType;
    switch (CopType)
    {
    case COPTYPE_NORMAL:
        SetModelIndex(CStreaming::GetDefaultCopModel());
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_MOTORCYCLE:
        SetModelIndex(MODEL_LAPDM1);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_SWAT:
    case COPTYPE_HELI_SWAT:
        SetModelIndex(MODEL_SWAT);
        GiveDelayedWeapon(WEAPONTYPE_MICRO_UZI, 1000);
        SetCurrentWeapon(WEAPONTYPE_MICRO_UZI);
        m_nArmour = 50.0f;
        m_nShootRate = 70;
        SetShootingAccuracy(68);
        break;
    case COPTYPE_FBI:
        SetModelIndex(MODEL_FBI);
        GiveDelayedWeapon(WEAPONTYPE_MP5, 1000);
        SetCurrentWeapon(WEAPONTYPE_MP5);
        m_nArmour = 100.0f;
        m_nShootRate = 60;
        SetShootingAccuracy(76);
        break;
    case COPTYPE_ARMY:
        SetModelIndex(MODEL_ARMY);
        GiveDelayedWeapon(WEAPONTYPE_M4, 1000);
        SetCurrentWeapon(WEAPONTYPE_M4);
        m_nArmour = 100.0f;
        m_nShootRate = 80;
        SetShootingAccuracy(84);
        break;
    case COPTYPE_RURAL:
        SetModelIndex(MODEL_CSHER);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    case COPTYPE_MIAMIVICE:
    default:
        SetModelIndex(CopType);
        GiveWeapon(WEAPONTYPE_NIGHTSTICK, 1000, true);
        GiveDelayedWeapon(WEAPONTYPE_PISTOL, 1000);
        m_nCurrentWeapon = 0;
        m_nArmour = 0.0f;
        m_nShootRate = 30;
        SetShootingAccuracy(60);
        break;
    }
    m_bRoadBlockCop = false;
    m_nAttackTimer = 0;
    m_bRemoveIfNonVisible = false;
    m_nStuckCounter = 0;
    SetWeaponLockOnTarget(NULL);
    m_PedSpeechAudioEntity.Initialise(this);
    GetPedIntelligence()->SetInformRespectedFriends(60.0f, 8);
    // Android clears m_pPartner after the criminals; here it's stored first
    m_pPartner = NULL;
    for (int32 i = 0; i < NUM_COP_CRIMINALS; i++)
        m_aCriminalsImAfter[i] = NULL;
    m_bIAmDriver = false;
}

// the definitions are in libGTASA's DWARF order (and Android's): the constructor (CopPed.cpp:87), the destructor (275),
// ProcessControl (302), SetPartner (568), AddCriminalToKill (579), RemoveCriminalToKill (640), ClearCriminalsToKill
// (651). The destructor's call to ClearCriminalsToKill holds it a pass, which puts `??_G` after ProcessControl, as in
// the original
CCopPed::~CCopPed()
{
    if (FindPlayerPed())
        FindPlayerWanted()->RemovePursuitCop(this);
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    ClearCriminalsToKill();
}

void CCopPed::ProcessControl()
{
    if (FindPlayerWanted()->GetWantedLevel() &&
        GetPedIntelligence()->GetPedDecisionMakerType() == CDecisionMakerTypes::DECISION_MAKER_PED_INDOORS)
        GetPedIntelligence()->SetPedDecisionMakerType(CDecisionMakerTypes::DECISION_MAKER_PED_COP);
    CPed::ProcessControl();
    if (GetWasPostponed())
        return;
    if (GetPedState() == PED_DEAD)
        return;
    GetWeapon()->Update(this);
    if (GetPedState() == PED_DIE)
        return;
    if (GetWeaponLockOnTarget())
        Say(CONTEXT_GLOBAL_TARGET, 0, 1.0f, false, false, false);
    // A cop flagged to go when unseen is removed once off screen, or (checked every 32 frames) once something blocks
    // the camera's line of sight to it
    if (m_bRemoveIfNonVisible)
    {
        bool bRemove = false;
        if (!GetIsOnScreen())
            FlagToDestroyWhenNextProcessed();
        else
        {
            if ((CTimer::m_FrameCounter + RandomSeed) % 32 == 17)
            {
                CColPoint cColPoint;
                CEntity *pHitEntity = NULL;
                CWorld::ProcessLineOfSight(*TheCamera.GetGameCamPosition(), GetPosition() + CVector(0.0f, 0.0f, 0.7f),
                                           cColPoint, pHitEntity, true, false, false, false, false, false, false,
                                           false);
                if (pHitEntity)
                    bRemove = true;
            }
            if (bRemove)
                FlagToDestroyWhenNextProcessed();
        }
    }
}

void CCopPed::SetPartner(CCopPed *pPed)
{
    TIDYREF(m_pPartner, (CEntity **)&m_pPartner);
    m_pPartner = pPed;
    if (m_pPartner)
        REGREF(m_pPartner, (CEntity **)&m_pPartner);
}

int32 CCopPed::AddCriminalToKill(CPed *pCriminal)
{
    int32 index = -1;
    int32 i;
    // laid out as libGTASA.so's line table has it: one test over six lines (584-589) with an early return, the
    // health test at one tab (603) with only the search loop inside it (608, two tabs), and the index test back at
    // one tab (614) round the rest (616-634, two tabs); Android returns early after each test, which gives the last
    // return an epilogue of its own here
    if (!pCriminal || pCriminal->IsPlayer() || pCriminal->GetPedType() == PEDTYPE_COP ||
        pCriminal->GetPedType() == PEDTYPE_MEDIC || pCriminal->GetPedType() == PEDTYPE_FIRE ||
        pCriminal->GetPedType() >= PEDTYPE_MISSION1 || pCriminal->GetCharCreatedBy() == MISSION_CHAR)
        return -1;
    for (i = 0; i < NUM_COP_CRIMINALS; i++)
    {
        if (m_aCriminalsImAfter[i] && m_aCriminalsImAfter[i]->m_nHealth <= 0.0f)
        {
            CLEAN_UP_REFERENCE(m_aCriminalsImAfter[i], (CEntity **)&m_aCriminalsImAfter[i]);
            m_aCriminalsImAfter[i] = NULL;
        }
    }
    // libGTASA's row 603 has the health load at column 31, 25 after the condition's start (6): `!pCriminal || ` ahead
    // of the member, as here (Android's `> 0.0f` alone is at +11). The pointer test folds in both builds, the failure
    // return has no row (as 590's), and the search loop sits in the else at two tabs (608). With the two-term test
    // cl lays the else first and sends the -1 to the constant exit; `<=` gives PC's jnp (r15c gives libGTASA's code
    // for this text too)
    if (!pCriminal || pCriminal->m_nHealth <= 0.0f)
        return -1;
    else
    {
        for (i = 0; i < NUM_COP_CRIMINALS; i++)
        {
            if (!m_aCriminalsImAfter[i] && index == -1)
                index = i;
            else if (m_aCriminalsImAfter[i] == pCriminal)
                return i;
        }
    }
    if (index != -1)
    {
        m_aCriminalsImAfter[index] = pCriminal;
        REGREF(pCriminal, (CEntity **)&m_aCriminalsImAfter[index]);
        pCriminal->m_nPedFlags.bWantedByPolice = true;
        pCriminal->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 300000;
        pCriminal->m_nPedFlags.bCullExtraFarAway = true;
        pCriminal->fRemoveRangeMultiplier = 0.3f;
        if (pCriminal->m_pMyVehicle)
        {
            pCriminal->m_pMyVehicle->ExtendedRemovalRange = 255;
            pCriminal->m_pMyVehicle->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
        }
        if (m_pPartner)
            m_pPartner->AddCriminalToKill(pCriminal);
    }
    return index;
}

void CCopPed::RemoveCriminalToKill(CPed *pCriminal, int32 i)
{
    if (m_aCriminalsImAfter[i])
    {
        CLEAN_UP_REFERENCE(m_aCriminalsImAfter[i], (CEntity **)&m_aCriminalsImAfter[i]);
        m_aCriminalsImAfter[i] = NULL;
    }
}

void CCopPed::ClearCriminalsToKill()
{
    for (int32 i = 0; i < NUM_COP_CRIMINALS; i++)
    {
        if (m_aCriminalsImAfter[i])
        {
            m_aCriminalsImAfter[i]->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds();
            m_aCriminalsImAfter[i]->m_nPedFlags.bCullExtraFarAway = false;
            m_aCriminalsImAfter[i]->fRemoveRangeMultiplier = 1.0f;
            TIDYREF(m_aCriminalsImAfter[i], (CEntity **)&m_aCriminalsImAfter[i]);
            m_aCriminalsImAfter[i] = NULL;
        }
    }
}
