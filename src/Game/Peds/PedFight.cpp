#include "../Task/TaskAttack.h"
#include <stdio.h>
#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include "Ped.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColPoint.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851030-8510d0, #383)
#include "../Core/localisation.h"
// for KillPedWithCar
#include "../Vehicles/handlingMgr.h"
#include "PedIntelligence.h"
#include "../Collision/ColModel.h"
#include "../Core/Crime.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/player.h"
#include "../Core/Timer.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Maths/Maths.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Vehicle.h"

#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#ifdef PLATFORM_PSP
#include "../Objects/Object.h"
#include "../Objects/CutsceneObject.h"
#include "../Core/World.h"
#include "../Core/Camera.h"
#include "../Core/Pools.h"
#include "../Core/Game.h"
#include "../Effects/fx.h"
#include "../ModelInfo/ModelInfo.h"
#include "../../../port/psp/platform/psptune.h"
#endif

// nothing in the original refers to c09898-c0989b, after pNastyClump in .bss: a placeholder for what's there, defined
// first so that it comes last
int32 unk_c09898;
RpClump *pNastyClump;
// The file's .data (8d21f8, 8-aligned as cl aligns an array), ahead of KillPedWithCar's statics. LINK lays out an
// object's .data in one run, and the original has these between Ped.cpp's and PedGeometryAnalyser.cpp's, around
// gArse1, so they're this file's. Nothing reads the two arrays, and neither Android nor libGTASA has them.
// real name unknown: named from its place among PedFight.cpp's unread globals (was aSs_33s_33)
float gaUnusedFightFloats[5] = {1.2f, 0.95f, 1.4f, 2.0f, 2.7f};
// Android's (PedFight.cpp:34-36, libGTASA's DWARF with the same values), unread on PC as on mobile
float gArse1 = 0.35f;
float gOldArse = 300.0f;
float gArse2 = 30.0f;
// real name unknown: named from its values, the fight and weapon group anims and the fight and weapon moves, without
// ANIM_STD_DETONATE and ANIM_STD_WEAPON_2IDLE (was unk_8d2218). One array: the second row has no padding ahead of it
int32 gaUnusedFightAnims[2][17] = {
    {ANIM_MELEE_ATTACK_1, ANIM_MELEE_ATTACK_2, ANIM_MELEE_ATTACK_3, ANIM_MELEE_GROUND, ANIM_MELEE_RUNNING,
     ANIM_MELEE_HIT_1, ANIM_MELEE_HIT_2, ANIM_MELEE_HIT_3, ANIM_MELEE_BLOCK, ANIM_MELEE_IDLE, ANIM_WEAPON_ATTACK,
     ANIM_WEAPON_ATTACK_CROUCH, ANIM_WEAPON_RELOAD, ANIM_WEAPON_RELOAD_CROUCH, ANIM_WEAPON_THROW_START,
     ANIM_WEAPON_THROW_LO, ANIM_WEAPON_THROW_HI},
    {ANIM_STD_MELEE_FWD, ANIM_STD_MELEE_LEFT, ANIM_STD_MELEE_BACK, ANIM_STD_MELEE_RIGHT, ANIM_STD_FIGHT_SHUFFLE_F,
     ANIM_STD_FIGHT_SHUFFLE_B, ANIM_STD_FIGHT_2IDLE, ANIM_STD_WEAPON_STANCE, ANIM_STD_WEAPON_FWD, ANIM_STD_WEAPON_LEFT,
     ANIM_STD_WEAPON_BACK, ANIM_STD_WEAPON_RIGHT, ANIM_STD_WEAPON_CROUCH, ANIM_STD_WEAPON_CROUCH_FWD,
     ANIM_STD_WEAPON_CROUCH_LEFT, ANIM_STD_WEAPON_CROUCH_BACK, ANIM_STD_WEAPON_CROUCH_RIGHT},
};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's PedFight.cpp has 39 of their 39 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

// PC-only stub with no name or use in any source (was FAKEMATCH #2921; closed as unimprovable, maintainer 2026-11-19)
// nullsub_388 is written as a free function with its placeholder name: nothing in the
// exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void __stdcall nullsub_388(int)
{
}

RwObject *SetPedAtomicVisibilityCB(RwObject *pObject, void *pData)
{
    if (pData == NULL)
        rwObjectSetFlags(pObject, 0);
    return pObject;
}

RwFrame *RecurseFrameChildrenVisibilityCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllObjects(pFrame, SetPedAtomicVisibilityCB, pData);
    RwFrameForAllChildren(pFrame, RecurseFrameChildrenVisibilityCB, NULL);
    return pFrame;
}

RwObject *CloneAtomicToFrameCB(RwObject *pObject, void *pData)
{
    RpAtomic *pCurrentAtomic;
    pCurrentAtomic = RpAtomicClone((RpAtomic *)pObject);
    RpAtomicSetFrame(pCurrentAtomic, (RwFrame *)pData);
    RpClumpAddAtomic(pNastyClump, pCurrentAtomic);
    CVisibilityPlugins::SetAtomicRenderCallback(pCurrentAtomic, NULL);
    return pObject;
}

RwFrame *RecurseFrameChildrenToCloneCB(RwFrame *pFrame, void *pData)
{
    RwFrame *pParentCloneFrame = (RwFrame *)pData;
    RwFrame *pNewCloneFrame = RwFrameCreate();
    RwFrameAddChild(pParentCloneFrame, pNewCloneFrame);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    RwFrameTransform(pNewCloneFrame, pMatrix, rwCOMBINEREPLACE);
    RwFrameForAllObjects(pFrame, CloneAtomicToFrameCB, pNewCloneFrame);
    RwFrameForAllChildren(pFrame, RecurseFrameChildrenToCloneCB, pNewCloneFrame);
    return pNewCloneFrame;
}

#ifdef PLATFORM_PSP
// m_pspLostParts' bit for a ped frame (0: none of the parts that come off)
static uint8 PspLostBit(int32 index)
{
    switch (index)
    {
    case PED_HEAD: return PSP_LOST_HEAD;
    case PED_UPPERARML: return PSP_LOST_ARM_L;
    case PED_UPPERARMR: return PSP_LOST_ARM_R;
    case PED_UPPERLEGL: return PSP_LOST_LEG_L;
    case PED_UPPERLEGR: return PSP_LOST_LEG_R;
    default: return 0;
    }
}

// each arm's and leg's bones, from the shoulder or hip out (the first is where it comes off)
static const int32 *PspLimbBones(uint8 bit, int32 &count)
{
    static const int32 armL[] = {BONETAG_L_UPPERARM, BONETAG_L_FOREARM, BONETAG_L_HAND, BONETAG_L_FINGERS,
                                 BONETAG_L_FINGER01};
    static const int32 armR[] = {BONETAG_R_UPPERARM, BONETAG_R_FOREARM, BONETAG_R_HAND, BONETAG_R_FINGERS,
                                 BONETAG_R_FINGER01};
    static const int32 legL[] = {BONETAG_L_THIGH, BONETAG_L_CALF, BONETAG_L_FOOT, BONETAG_L_TOE};
    static const int32 legR[] = {BONETAG_R_THIGH, BONETAG_R_CALF, BONETAG_R_FOOT, BONETAG_R_TOE};
    switch (bit)
    {
    case PSP_LOST_ARM_L: count = 5; return armL;
    case PSP_LOST_ARM_R: count = 5; return armR;
    case PSP_LOST_LEG_L: count = 4; return legL;
    case PSP_LOST_LEG_R: count = 4; return legR;
    default: count = 0; return NULL;
    }
}
#endif

void CPed::RemoveBodyPart(int32 index, int8 dirn)
{
    if (m_aPedFrames[index]->pFrame == NULL)
    {
        printf("Trying to remove ped component");
        return;
    }

    if (CLocalisation::ShootLimbs())
    {
#ifdef PLATFORM_PSP
        // PC picks an arm or a leg for a killing shot from a heavy gun or an explosion (CEventDamage::
        // ComputeBodyPartToRemove) and keeps it here, but draws only a lost head. gore 2 draws the others gone too
        // (PreRenderAfterTest) and throws them off as pieces (SpawnFlyingComponent), not the player's. A lost head
        // stays lost when another part comes off after it (PC's next part took its place, and the head came back)
        uint8 bit = PspLostBit(index);
        bool headGone = m_nPedFlags.bRemoveHead && m_nLimbRemoveIndex == PED_HEAD;
        if (pspTune.gore >= 2 && (bit & PSP_LOST_LIMBS) && !IsPlayer())
        {
            if (m_pspLostParts & bit)
                return;
            m_pspLostParts |= bit;
            SpawnFlyingComponent(index, dirn);
        }
        m_pspLostParts |= bit & PSP_LOST_HEAD;
        m_nPedFlags.bRemoveHead = true;
        if (!headGone)
            m_nLimbRemoveIndex = index;
        return;
#endif
        m_nPedFlags.bRemoveHead = true;
        m_nLimbRemoveIndex = index;
    }
}

#ifdef PLATFORM_PSP
// Flying limbs, as GTA III's (from darkpigeon's reVC-psp, its gore branch). III's peds had a model per part, cloned
// for a lost one; SA's are one skinned model. So the piece is another instance of the ped's model whose bones are all
// shrunk to nothing but the limb's, posed as they were when it came off and carried by the piece as it flies
// (PspFlyingLimbPose, from CObject::Render). A temporary object with III's body part collision (SA still has both:
// MODELID_BODYPART_1 for a leg, _2 for an arm), gone after 15 s like a car's flying door
#define PSP_MAX_LIMBS 8
struct PspLimb
{
    CObject *pObj;
    int32 numBones;
    int32 bone[5];    // in the skeleton
    RwMatrix rel[5];  // each bone as it was, from the limb's first bone
};
static PspLimb pspLimbs[PSP_MAX_LIMBS];

static PspLimb *PspFindLimb(const CObject *pObj)
{
    for (int32 i = 0; i < PSP_MAX_LIMBS; i++)
        if (pspLimbs[i].pObj == pObj)
            return &pspLimbs[i];
    return NULL;
}

bool PspIsFlyingLimb(const CEntity *pEntity)
{
    if (!pEntity->GetIsTypeObject())
        return false;
    uint32 mi = pEntity->GetModelIndex();
    return (mi == MODELID_BODYPART_1 || mi == MODELID_BODYPART_2) &&
           ((const CObject *)pEntity)->ObjectCreatedBy == TEMP_OBJECT;
}

// ~CObject: the slot is free again
void PspForgetFlyingLimb(CObject *pObj)
{
    PspLimb *pLimb = PspFindLimb(pObj);
    if (pLimb)
        pLimb->pObj = NULL;
}

// CObject::Render: the limb's bones where the piece is now (world space, as CClumpModelInfo::CreateInstance's
// hierarchy has them), every other bone shrunk to nothing at the piece's origin, the limb's start
void PspFlyingLimbPose(CObject *pObj)
{
    PspLimb *pLimb = PspFindLimb(pObj);
    if (pLimb == NULL || pObj->GetRwObject() == NULL || RwObjectGetType(pObj->GetRwObject()) != rpCLUMP)
        return;
    RpClump *pClump = (RpClump *)pObj->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);
    if (pHierarchy == NULL || RpHAnimHierarchyGetMatrixArray(pHierarchy) == NULL)
        return;
    RwMatrix *pMatrices = RpHAnimHierarchyGetMatrixArray(pHierarchy);
    RwMatrix *pLtm = RwFrameGetLTM(RpClumpGetFrame(pClump));
    for (int32 i = 0; i < pHierarchy->numNodes; i++)
    {
        RwMatrix *m = &pMatrices[i];
        m->right.x = m->right.y = m->right.z = 0.0f;
        m->up.x = m->up.y = m->up.z = 0.0f;
        m->at.x = m->at.y = m->at.z = 0.0f;
        m->pos = pLtm->pos;
        m->flags = 0;
    }
    for (int32 k = 0; k < pLimb->numBones; k++)
        RwMatrixMultiply(&pMatrices[pLimb->bone[k]], &pLimb->rel[k], pLtm);  // (the bone: rel, then the piece's)
}

// PreRenderAfterTest: the lost arms and legs shrunk to nothing at the shoulder or hip
void CPed::PspHideLostLimbs(RpHAnimHierarchy *pHierarchy)
{
    if (pHierarchy == NULL || RpHAnimHierarchyGetMatrixArray(pHierarchy) == NULL)
        return;
    RwV3d vZero = {0.0f, 0.0f, 0.0f};
    for (uint8 bit = PSP_LOST_ARM_L; bit <= PSP_LOST_LEG_R; bit <<= 1)
    {
        if (!(m_pspLostParts & bit))
            continue;
        int32 count;
        const int32 *tags = PspLimbBones(bit, count);
        for (int32 i = 0; i < count; i++)
        {
            int32 nBone = RpHAnimIDGetIndex(pHierarchy, tags[i]);
            if (nBone >= 0)
                RwMatrixScale(&RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone], &vZero, rwCOMBINEPRECONCAT);
        }
    }
}

// PreRenderAfterTest, while the ped dies: blood from each lost arm's shoulder or leg's hip, as from the neck
void CPed::PspBleedFromLostLimbs()
{
    if (m_pRwObject == NULL || RwObjectGetType(m_pRwObject) != rpCLUMP)
        return;
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    if (pHierarchy == NULL || RpHAnimHierarchyGetMatrixArray(pHierarchy) == NULL)
        return;
    for (uint8 bit = PSP_LOST_ARM_L; bit <= PSP_LOST_LEG_R; bit <<= 1)
    {
        if (!(m_pspLostParts & bit))
            continue;
        int32 count;
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, PspLimbBones(bit, count)[0]);
        if (nBone < 0)
            continue;
        CVector pos(RpHAnimHierarchyGetMatrixArray(pHierarchy)[nBone].pos);
        CVector vel = 0.3f * GetMatrix().GetUp();
        g_fx.AddBlood(pos, vel, 8, m_lightingFromCollision);
    }
}
#endif

void CPed::SpawnFlyingComponent(int32 index, int8 dirn)
{
#ifdef PLATFORM_PSP
    // (on screen and near: a far or crowded ped's bones can be a few frames old, crowd_mode)
    const char *why = NULL;
    if (pspTune.gore < 2)
        why = "gore isn't 2";
    else if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS)
        why = "too many temporary objects";
    else if (CGame::currArea != AREA_MAIN_MAP)
        why = "indoors";
    else if (m_pRwObject == NULL || RwObjectGetType(m_pRwObject) != rpCLUMP || !IsClumpSkinned((RpClump *)m_pRwObject))
        why = "no skinned model";
    else if (!GetIsOnScreen())
        why = "off screen";
    else if ((TheCamera.GetPosition() - GetPosition()).MagnitudeSqr() > 40.0f * 40.0f)
        why = "over 40 m away";
    static int logged;
    if (logged < 20)
    {
        logged++;
        uint8 b = PspLostBit(index);
        const char *part = b == PSP_LOST_ARM_L   ? "left arm"
                           : b == PSP_LOST_ARM_R ? "right arm"
                           : b == PSP_LOST_LEG_L ? "left leg"
                           : b == PSP_LOST_LEG_R ? "right leg"
                                                 : "part";
        pspLog("gore: a ped's %s came off%s%s\n", part, why ? ", no flying piece: " : "", why ? why : "");
    }
    if (why)
        return;
    uint8 bit = PspLostBit(index);
    int32 numTags;
    const int32 *tags = PspLimbBones(bit, numTags);
    if (tags == NULL)
        return;
    PspLimb *pSlot = PspFindLimb(NULL);
    if (pSlot == NULL)
        return;  // (8 flying already)
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    if (pHierarchy == NULL || RpHAnimHierarchyGetMatrixArray(pHierarchy) == NULL ||
        (pHierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES))
        return;
    RwMatrix *pMatrices = RpHAnimHierarchyGetMatrixArray(pHierarchy);
    int32 bones[5], numBones = 0;
    for (int32 i = 0; i < numTags; i++)
    {
        int32 nBone = RpHAnimIDGetIndex(pHierarchy, tags[i]);
        if (nBone >= 0)
            bones[numBones++] = nBone;
        else if (i == 0)
            return;
    }
    // the limb's first bone, as it is now (last frame's pose), is where the piece starts
    RwMatrix root = pMatrices[bones[0]];
    if (root.right.x * root.right.x + root.right.y * root.right.y + root.right.z * root.right.z < 0.01f)
        return;  // (shrunk already)
    RwMatrixOrthoNormalize(&root, &root);

    CPools::GetObjectPool().SetCanDealWithNoMemory(true);
    CObject *pObj = new CObject();
    CPools::GetObjectPool().SetCanDealWithNoMemory(false);
    if (pObj == NULL)
        return;
    RpClump *pClump = (RpClump *)CModelInfo::GetModelInfo(GetModelIndex())->CreateInstance();
    if (pClump == NULL)
    {
        delete pObj;
        return;
    }
    RwFrame *pFrame = RpClumpGetFrame(pClump);
    *RwFrameGetMatrix(pFrame) = root;
    RwMatrixUpdate(RwFrameGetMatrix(pFrame));
    RwFrameUpdateObjects(pFrame);

    RwMatrix invRoot;
    RwMatrixInvert(&invRoot, &root);
    pSlot->pObj = pObj;
    pSlot->numBones = numBones;
    for (int32 i = 0; i < numBones; i++)
    {
        pSlot->bone[i] = bones[i];
        RwMatrixMultiply(&pSlot->rel[i], &pMatrices[bones[i]], &invRoot);  // (rel: the bone, then the root's inverse)
    }

    bool arm = (bit & (PSP_LOST_ARM_L | PSP_LOST_ARM_R)) != 0;
    pObj->SetModelIndexNoCreate(arm ? MODELID_BODYPART_2 : MODELID_BODYPART_1);
    pObj->SetCentreOfMass(arm ? 0.25f : 0.4f, 0.0f, 0.0f);
    // the ped's model stays loaded while the piece is there: CreateInstance's reference, given back by ~CObject
    // (m_nParentModelIndex)
    pObj->RefModelInfo(GetModelIndex());
    CModelInfo::GetModelInfo(GetModelIndex())->RemoveRef();
    pObj->AttachToRwObject((RwObject *)pClump, true);
    pObj->m_nFlags.bDontStream = true;
    pObj->m_nFlags.bDontUpdateHierarchy = true;
    pObj->m_nFlags.bLightObject = true;
    pObj->SetMass(15.0f);
    pObj->SetTurnMass(5.0f);
    pObj->SetAirResistance(0.99f);
    pObj->SetElasticity(0.03f);
    pObj->SetBuoyancyConstant(0.008f * 15.0f / 0.75f);
    pObj->ObjectCreatedBy = TEMP_OBJECT;
    pObj->SetIsStatic(false);
    pObj->m_nObjectFlags.bIsPickUp = false;
    CObject::nNoTempObjects++;
    pObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 15000;

    // thrown the way the shot went (III's), with what the ped was doing
    CVector vecDir = dirn == 2 ? GetMatrix().GetForward() : -GetMatrix().GetForward();
    pObj->m_vecMoveSpeed = m_vecMoveSpeed + 0.03f * vecDir;
    pObj->m_vecMoveSpeed.z = (CGeneral::GetRandomNumber() & 0x3F) * 0.001f;
    pObj->m_vecTurnSpeed = CVector(CGeneral::GetRandomNumberInRange(-0.05f, 0.05f),
                                   CGeneral::GetRandomNumberInRange(-0.05f, 0.05f), 0.0f);
    PspFlyingLimbPose(pObj);
    CWorld::Add(pObj);
#endif
}

uint8 CPed::DoesLOSBulletHitPed(CColPoint &colPoint)
{
    CVector vec(0.0f, 0.0f, 0.0f);
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_HEAD]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + bone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);

    if (m_nPedState != PED_FALL)
    {
        if (colPoint.GetPosition().z < vec.z)
            return 1;
        else if (colPoint.GetPosition().z < vec.z + 0.2f)
            return 2;
        else
            return 0;
    }
    return 1;
}

void CPed::RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta)
{
    CAnimBlendAssociation *pAnim;
    bool bFoundNonPartial = false;

    for (int32 i = 0; i < 34; i++)
    {
        pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pRwObject, ANIM_WEAPON_ATTACK);
        if (pAnim)
        {
            pAnim->SetFlag(ABA_FLAG_ISBLENDAUTOREMOVE);
            if (pAnim->IsFlagSet(ABA_FLAG_ISPARTIAL))
                pAnim->SetBlendDelta(fBlendDelta);
            else
                bFoundNonPartial = true;
        }
    }

    if (bFoundNonPartial)
        CAnimManager::BlendAnimation((RpClump *)m_pRwObject, m_motionAnimGroup, ANIM_STD_IDLE, -fBlendDelta);
}

uint8 CPed::IsPedHeadAbovePos(float fTestHeight)
{
    CVector vec(0.0f, 0.0f, 0.0f);
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pRwObject);
    int32 bone = RpHAnimIDGetIndex(pHierarchy, m_aPedFrames[PED_HEAD]->boneTag);
    RwMatrix *pMatrix = RpHAnimHierarchyGetMatrixArray(pHierarchy) + bone;
    RwV3dTransformPoints((RwV3d *)&vec, (RwV3d *)&vec, 1, pMatrix);

    if (vec.z > GetPosition().z + fTestHeight)
        return true;
    return false;
}

// Written from Android's, with what this binary does differently: the task type is read into a local first and tested
// after the if; the knocked-up arm has three cases of the forward vector's z, with the sums built as pos + top * up
// (+ end * forward); nHitType is set before the audio in each run-over arm and not set again where it's still
// RAMMEDBYCAR; rand() & 255; the direction turned with += 2 and -= 4; the side test's ABS and the forward test's fabs
// swapped; a double 1.0 for the play speed; vecTrainMove * dot; the bike's scale as an if; the force's scalar product
// ahead of vecImpact with no brackets. In the knocked-up arm the height the ped must rise to is kept in fVehicleTop and
// the distance in fVehicleRear, where Android keeps them in fPedRelativeHeight and fVehicleFront: the original's stack
// slots say so (docs/symptoms/2026-11-13-0726-a-local-*).
// The share of the car's speed a run-over ped is carried with is a named constant at the top (fmb, 2026-11-24; was
// FAKEMATCH #2518's unused valued local): one symbol more there (1 or 2 match), or the run-over arm's distance loads
// its factors the other way round. The knock-down arm's bAffectsPed is libGTASA's DWARF flag (declared in that arm's
// block, beside event, with a location list of const 0 then const 1), as Android writes it; it doesn't pay for the
// count (jnt2, 2026-11-20: with it, 0 and 3-9 unused locals leave 4 bytes at +df8, 1 and 2 match; Android's `== true`
// test leaves 3 or 7 bytes at +bca whatever the count). The fScale statics are declared in the DWARF's order (741-744, as Android has
// them); same bytes, and without the pad still 4 off.
// (inlop, 2026-11-16) libGTASA inlines Android's overloads at both products: operator*(float, const CVector &) at 746
// (`DotProduct(...) * vecTrainMove`) and operator*(const CVector &, float) at 552 (`vecImpact * (...)`). Here the
// first is an out-of-line call, to operator*(const CVector &, float) (40fec0), so the asm shows this binary's
// `vecTrainMove * dot`; Android's form calls 40fe90 there (27 bytes off). Android's force product is 30 bytes off
// (the scalars' scheduling), with or without the pad.
void CPed::KillPedWithCar(CVehicle *pVehicle, float fImpulse, bool bAddAnims)
{
    const float fCarriedSpeedMult = 0.9f;
    int nActiveTaskType = CTaskTypes::TASK_NONE;
    if (GetPedIntelligence()->GetTaskActiveSimplest())
        nActiveTaskType = GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType();

    if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_FALL || nActiveTaskType == CTaskTypes::TASK_SIMPLE_DIE)
    {
        if (m_pNOCollisionVehicle == NULL || pVehicle->GetStatus() == STATUS_PLAYER)
            m_pNOCollisionVehicle = pVehicle;
        return;
    }
    else if (nActiveTaskType == CTaskTypes::TASK_SIMPLE_DEAD)
        return;

    if (m_pEntityStandingOn && m_pEntityStandingOn->GetIsTypeVehicle())
    {
        if (((CVehicle *)m_pEntityStandingOn)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
            return;
        if (IsPlayer())
            return;
    }
    else if (m_pMyVehicle && m_pMyVehicle == pVehicle &&
             (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT || pVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE))
        return;

    CTaskComplexDestroyCarMelee *taskDestroyCar =
        (CTaskComplexDestroyCarMelee *)GetPedIntelligence()->FindTaskActiveByType(
            CTaskTypes::TASK_COMPLEX_DESTROY_CAR_MELEE);
    if (taskDestroyCar)
    {
        if (taskDestroyCar->GetVehicle() == pVehicle)
        {
            CVector moveSpeed = pVehicle->m_vecMoveSpeed;
            if (moveSpeed.MagnitudeSqr() < 0.0225f)
                return;
        }
    }

    CVector vecDelta = GetPosition() - pVehicle->GetPosition();
    AnimationId nAnim = ANIM_STD_NUM;
    float fAnimBlendSpeed = 8.0f;
    float fAnimPlaySpeed = 1.0f;
    bool bApplyForceToVehicle = false;

    if (fImpulse > 12.0f && !IsPlayer())
    {
        uint8 nUDLR = 0;
        uint8 nForceUD = CGeneral::GetRandomNumber() & 3;
        eWeaponType nHitType = WEAPONTYPE_RAMMEDBYCAR;

        if (pVehicle == FindPlayerVehicle())
        {
            uint8 nFreq = MIN(250.0f, pVehicle->m_vecMoveSpeed.Magnitude() * 100.0f * 2000.0f / pVehicle->m_fMass +
                                          80.0f);
            uint16 nLength = 40000 / nFreq;
            CPad::GetPad(0)->StartShake(nLength, nFreq, 0);
            // Fix from SilentPatch (MIT, by Silent): the player's passengers comment on running a ped over. They only
            // did in CAutomobile::VehicleDamage, when hitting a ped damaged the car (a ped gently pushed against a
            // wall did, running one over mostly didn't). The ped-type voices have no CAR_HIT_PED lines, only
            // TAXI_HIT_PED, so that's their fallback
            CPed *pPassenger = pVehicle->PickRandomPassenger();
            if (pPassenger && pPassenger->Say(CONTEXT_GLOBAL_CAR_HIT_PED, 0, 1.0f, false, false, false) < 0)
                pPassenger->Say(CONTEXT_GLOBAL_TAXI_HIT_PED, 0, 1.0f, false, false, false);
        }

        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fCarRightSize = pVehicle->GetColModel().GetBoundBox().m_vecMax.x;
        float fPedSidePos = DotProduct(vecDelta, pVehicle->GetMatrix().GetRight());
        float fPedRelativeHeight = DotProduct(vecDelta, pVehicle->GetMatrix().GetUp());

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            nUDLR = 2;
            nHitType = WEAPONTYPE_RUNOVERBYCAR;
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
            m_vecMoveSpeed.z = 0.0f;
            if (dirOffset == 1 || dirOffset == 3)
                dirOffset = 2;
            if (CLocalisation::KnockDownPeds())
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
        }
        else if (DotProduct(pVehicle->m_vecMoveSpeed, pVehicle->GetMatrix().GetForward()) < 0.0f)
        {
            if (CLocalisation::KnockDownPeds())
                pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
        }
        else
        {
            if (ABS(fPedSidePos) > fCarRightSize * 0.99f)
            {
                if (fPedSidePos > 0.0f)
                    nUDLR = 4;
                else
                    nUDLR = 3;

                if (CMaths::Abs(DotProduct(vecDelta, pVehicle->GetMatrix().GetForward())) <
                    pVehicle->GetColModel().GetBoundBox().m_vecMax.y * 0.85f)
                {
                    nHitType = WEAPONTYPE_RUNOVERBYCAR;
                    m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
                    m_vecMoveSpeed.z = 0.0f;
                    if (dirOffset == 1 || dirOffset == 3)
                        dirOffset = 2;
                }

                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            }
            else if ((nForceUD == 0 || (fPedRelativeHeight > 0.1f && nForceUD > 1)) &&
                     !(pVehicle->pHandling->mFlags & 8))
            {
                nUDLR = 1;
                float fVehicleFront = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                float fVehicleRear = pVehicle->GetColModel().GetBoundBox().m_vecMin.y;
                float fVehicleTop = pVehicle->GetColModel().GetBoundBox().m_vecMax.z;

                if (pVehicle->GetMatrix().GetForward().z < -0.2f)
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp() +
                                   fVehicleRear * pVehicle->GetMatrix().GetForward())
                                      .z;
                    fVehicleRear = fVehicleFront - fVehicleRear;
                }
                else if (pVehicle->GetMatrix().GetForward().z > 0.1f)
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp() +
                                   fVehicleFront * pVehicle->GetMatrix().GetForward())
                                      .z;
                    fVehicleRear = fVehicleFront;
                    if (fVehicleTop - GetPosition().z > 0.0f)
                    {
                        GetMatrix().tz += (fVehicleTop - GetPosition().z) * 0.5f;
                        fVehicleTop += (fVehicleTop - GetPosition().z) * 0.25f;
                    }
                }
                else
                {
                    fVehicleTop = (pVehicle->GetPosition() + fVehicleTop * pVehicle->GetMatrix().GetUp()).z;
                    fVehicleRear = pVehicle->GetColModel().GetBoundBox().m_vecMax.y;
                }

                float fRiseTime = fVehicleRear / pVehicle->m_vecMoveSpeed.Magnitude();
                float fReqRiseSpeed = (fVehicleTop - GetPosition().z) / fRiseTime;
                fReqRiseSpeed *= (CGeneral::GetRandomNumber() & 255) * 0.002 + 1.5;
                vecDelta = pVehicle->GetMoveSpeed();
                vecDelta.Normalise();
                vecDelta = fReqRiseSpeed * 0.2f * vecDelta;
                vecDelta.z += fReqRiseSpeed;
                m_vecMoveSpeed = vecDelta;

                dirOffset += 2;
                if (dirOffset > 3)
                    dirOffset -= 4;

                if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    CPhysical *pBonnet = ((CAutomobile *)pVehicle)->RemoveBonnetInPedCollision();
                    if (pBonnet)
                    {
                        if (CGeneral::GetRandomNumber() & 1)
                            pBonnet->SetMoveSpeed(GetMoveSpeed() + 0.1f * pVehicle->GetMatrix().GetRight() +
                                                  0.5f * pVehicle->GetMatrix().GetUp());
                        else
                            pBonnet->SetMoveSpeed(GetMoveSpeed() - 0.1f * pVehicle->GetMatrix().GetRight() +
                                                  0.5f * pVehicle->GetMatrix().GetUp());
                        pBonnet->ApplyTurnForce(10.0f * pVehicle->GetMatrix().GetUp(),
                                                pVehicle->GetMatrix().GetForward());
                    }
                }

                vecDelta = GetPosition() - pVehicle->GetPosition();
                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_BOUNCE, 0.0f);
            }
            else
            {
                nUDLR = 2;
                nHitType = WEAPONTYPE_RUNOVERBYCAR;
                m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * fCarriedSpeedMult;
                m_vecMoveSpeed.z = 0.0f;
                if (dirOffset == 1 || dirOffset == 3)
                    dirOffset = 2;
                if (CLocalisation::KnockDownPeds())
                    pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_CRUNCH, 0.0f);
            }
        }

        if (pVehicle->pDriver)
        {
            if (GetPedType() == PEDTYPE_COP)
                CCrime::ReportCrime(CRIME_RUNOVER_COP, this, pVehicle->pDriver);
            else
                CCrime::ReportCrime(CRIME_RUNOVER_PED, this, pVehicle->pDriver);
        }

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, 1000.0f, nHitType, PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), nHitType, PED_SPHERE_CHEST, dirOffset, false,
                           m_nPedFlags.bInVehicle);

        uint8 nRand = CGeneral::GetRandomNumber() & 3;
        switch (dirOffset)
        {
        case 0:
            if (nUDLR == 3 && nRand > 1)
                nAnim = ANIM_STD_HIGHIMPACT_LEFT;
            else if (nUDLR == 4 && nRand > 1)
                nAnim = ANIM_STD_HIGHIMPACT_RIGHT;
            else
                nAnim = ANIM_STD_HIGHIMPACT_FRONT;
            break;
        case 1:
            nAnim = ANIM_STD_SPINFORWARD_LEFT;
            break;
        case 2:
            if (nUDLR == 3 && nRand > 1)
                nAnim = ANIM_STD_SPINFORWARD_LEFT;
            else if (nUDLR == 4 && nRand > 1)
                nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            else
                nAnim = ANIM_STD_HIGHIMPACT_BACK;
            break;
        case 3:
            nAnim = ANIM_STD_SPINFORWARD_RIGHT;
            break;
        }

        if (event.AffectsPed(this))
        {
            if (nHitType == WEAPONTYPE_RAMMEDBYCAR)
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 8.0f + 4.0f;
            else
            {
                fAnimBlendSpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 12.0f + 4.0f;
                fAnimPlaySpeed = pVehicle->m_vecMoveSpeed.Magnitude() * 16.0f + 1.0;
            }

            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, fAnimBlendSpeed, fAnimPlaySpeed);
            if (bAddAnims)
            {
                CAnimBlendAssociation *pAnim =
                    CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, nAnim, fAnimBlendSpeed);
                pAnim->SetSpeed(fAnimPlaySpeed);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (m_pNOCollisionVehicle == NULL)
                m_pNOCollisionVehicle = pVehicle;

            if (nUDLR == 1)
                m_nPedFlags.bKnockedUpIntoAir = true;
            else
                m_nPedFlags.bKnockedUpIntoAir = false;

            GetPedIntelligence()->GetCollisionScanner()->SetHitByCar();
        }
        else
            m_nPedFlags.bKnockedUpIntoAir = false;

        Say(CONTEXT_GLOBAL_PAIN_DEATH_HIGH, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }
    else if ((m_vecDamageNormal.z < -0.8f && fImpulse > 3.0f) || (fImpulse > 6.0f && (!IsPlayer() || fImpulse > 10.0f)))
    {
        SetIsStanding(false);

        CVector2D dir2d(-pVehicle->m_vecMoveSpeed.x, -pVehicle->m_vecMoveSpeed.y);
        int32 dirOffset = GetLocalDirection(dir2d);

        float fDamage = 30.0f;
        if (IsPlayer() && pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
            fDamage = 150.0f;

        CPedDamageResponseCalculator damageResponseCalculator(pVehicle, fDamage, WEAPONTYPE_RAMMEDBYCAR,
                                                              PED_SPHERE_CHEST, false);
        CEventDamage event(pVehicle, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_RAMMEDBYCAR, PED_SPHERE_CHEST,
                           dirOffset, false, m_nPedFlags.bInVehicle);
        nAnim = (AnimationId)(ANIM_STD_HIGHIMPACT_FRONT + dirOffset);

        bool bAffectsPed = false;
        if (event.AffectsPed(this))
        {
            bAffectsPed = true;
            damageResponseCalculator.ComputeDamageResponse(this, event.GetDamageResponseData(), true);
            event.SetAnimInfo(ANIM_STD_PED, nAnim, 8.0f, 1.0f);
            if (bAddAnims)
            {
                CAnimBlendAssociation *pAnim =
                    CAnimManager::BlendAnimation((RpClump *)m_pRwObject, ANIM_STD_PED, nAnim, 8.0f);
                pAnim->SetSpeed(1.0f);
                event.SetAnimAdded();
            }
            GetPedIntelligence()->AddEvent(event, false);

            if (!IsPlayer() || m_nFlags.bHasHitWall || pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN ||
                m_vecDamageNormal.z < -0.8f)
                m_pNOCollisionVehicle = pVehicle;
            GetPedIntelligence()->GetCollisionScanner()->SetHitByCar();
        }

        m_nPedFlags.bKnockedUpIntoAir = false;

        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            if (m_nFlags.bHasHitWall)
                m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
            else
            {
                CVector vecTrainMove = pVehicle->GetMoveSpeed();
                vecTrainMove.Normalise();
                m_vecMoveSpeed -= vecTrainMove * DotProduct(m_vecMoveSpeed, vecTrainMove);
                m_vecMoveSpeed += pVehicle->m_vecMoveSpeed * 0.3f;
            }
        }
        else if (!m_nFlags.bHasHitWall)
            m_vecMoveSpeed = pVehicle->m_vecMoveSpeed * 0.75f;
        m_vecMoveSpeed.z = 0.0f;

        if (CLocalisation::KnockDownPeds())
            pVehicle->m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_PED_KNOCK_DOWN, 0.0f);

        Say(CONTEXT_GLOBAL_PAIN_LOW, 0, 1.0f, false, false, false);
        bApplyForceToVehicle = true;
    }

    static float fScaleMass = 1600.0f;
    static float fScaleImpact = -0.5f;
    static float fScaleImpactBikes = -0.75f;
    static float fScaleOffset = 0.25f;

    if (bApplyForceToVehicle)
    {
        vecDelta -= DotProduct(vecDelta, pVehicle->GetMatrix().GetUp()) * pVehicle->GetMatrix().GetUp();
        CVector vecImpact = vecDelta;
        vecImpact.Normalise();
        float fImpactSpeed = DotProduct(vecImpact, pVehicle->m_vecMoveSpeed);
        if (!m_nPedFlags.bKnockedUpIntoAir)
            vecImpact.z -= 0.2f;

        if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            fImpactSpeed *= fScaleImpactBikes;
        else
            fImpactSpeed *= fScaleImpact;
        pVehicle->ApplyForce(CMaths::Min(pVehicle->m_fMass, fScaleMass) * fImpactSpeed *
                                 CMaths::Min(1.0f, pVehicle->m_fMass / fScaleMass) * vecImpact,
                             vecDelta * fScaleOffset, true);
    }
}
