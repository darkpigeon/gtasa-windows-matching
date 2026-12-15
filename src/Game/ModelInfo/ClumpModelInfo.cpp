#include "../Renderer/2DEffect.h"
#include "ClumpModelInfo.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Core/General.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include <rtanim.h>
#include <string.h>

#include "../RwStuff/NodeNamePlugin.h"

void CheckBones(RpHAnimHierarchy *pHier)
{
}

void CClumpModelInfo::Init()
{
    CBaseModelInfo::Init();

    m_animFileIndex = -1;
}

void CClumpModelInfo::Shutdown()
{
    CBaseModelInfo::Shutdown();
}

void CClumpModelInfo::DeleteRwObject()
{
    if (m_pRwObject)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic((RpClump *)m_pRwObject);
        if (pAtomic)
        {
            RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }

        RpClumpDestroy((RpClump *)m_pRwObject);
        m_pRwObject = NULL;

        RemoveTexDictionaryRef();
        if (GetAnimFileIndex() != -1)
            CAnimManager::RemoveAnimBlockRef(GetAnimFileIndex());

        if (GetWasCollisionStreamedWithModel())
            DeleteCollisionModel();
    }
}

static RpAtomic *SetHierarchyForSkinAtomic(RpAtomic *pAtomic, void *data)
{
    if (data)
    {
        RpSkinAtomicSetHAnimHierarchy(pAtomic, (RpHAnimHierarchy *)data);
        return NULL;
    }

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromFrame(RpAtomicGetFrame(pAtomic));

    RpSkinAtomicSetHAnimHierarchy(pAtomic, pHierarchy);

    return pAtomic;
}

static RpAtomic *SetAtomicPipeCB(RpAtomic *pAtomic, void *data)
{
    CClumpModelInfo *clumpMI = (CClumpModelInfo *)data;

    if (CCustomBuildingRenderer::IsCBPCPipelineAttached(pAtomic))
    {
        CCustomBuildingRenderer::AtomicSetup(pAtomic);
    }
    else if (CCarFXRenderer::IsCCPCPipelineAttached(pAtomic))
    {
        CCarFXRenderer::CustomCarPipeAtomicSetup(pAtomic);
    }

    return pAtomic;
}

void CClumpModelInfo::SetClump(RpClump *pClump)
{
    RpGeometry *pGeom;

    if (m_pRwObject)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic((RpClump *)m_pRwObject);
        if (pAtomic)
        {
            pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }
    }

    m_pRwObject = (RwObject *)pClump;

    if (pClump)
    {
        RpAtomic *pAtomic = Get2DEffectAtomic(pClump);
        if (pAtomic)
        {
            pGeom = RpAtomicGetGeometry(pAtomic);

            m_num2dEffects += RpGeometryGetNum2dEffects(pGeom);
        }
    }

    CVisibilityPlugins::SetClumpModelInfo((RpClump *)m_pRwObject, this);

    AddTexDictionaryRef();
    if (GetAnimFileIndex() != -1)
        CAnimManager::AddAnimBlockRef(GetAnimFileIndex());

    RpClumpForAllAtomics(pClump, SetAtomicPipeCB, this);

    if (IsClumpSkinned(pClump))
    {
        if (GetHasComplexHierarchy())
        {
            RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, NULL);
            return;
        }

        RwFrame *pFrame;  // unused

        RpAtomic *pAtomic = GetFirstAtomic(pClump);
        RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
        RpGeometryGetMorphTarget(pGeom, 0)->boundingSphere.radius *= MI_SKINNED_BOUND_SPHERE_SCALE;

        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, pHierarchy);

        pAtomic = GETATOMICFROMCLUMP(pClump);
        RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
        pGeom = RpAtomicGetGeometry(pAtomic);
#ifdef PLATFORM_PSP
        if (RpSkinGetVertexBoneWeights(pSkin))
#endif
        for (int32 i = 0; i < pGeom->numVertices; i++)
        {
            // the PC SDK's RpSkinGetVertexBoneWeights returns a const pointer
            RwMatrixWeights *pW = (RwMatrixWeights *)&RpSkinGetVertexBoneWeights(pSkin)[i];
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #628).
            // Android sums the four with no parentheses, which cl reorders as w2, w0, w3, w1
            const float w = (pW->w0 + pW->w1 + pW->w2) + pW->w3;
            pW->w0 /= w;
            pW->w1 /= w;
            pW->w2 /= w;
            pW->w3 /= w;
        }

        pHierarchy->flags = rpHANIMHIERARCHYUPDATEMODELLINGMATRICES | rpHANIMHIERARCHYUPDATELTMS;
    }
}

RwObject *CClumpModelInfo::CreateInstance(RwMatrix *pMatrix)
{
    if (m_pRwObject == NULL)
        return NULL;

    RpClump *pClump = (RpClump *)CreateInstance();
    RwFrame *pFrame = RpClumpGetFrame(pClump);
    *RwFrameGetMatrix(pFrame) = *pMatrix;

    return (RwObject *)pClump;
}

RwObject *CClumpModelInfo::CreateInstance()
{
    if (m_pRwObject == NULL)
        return NULL;

    AddRef();

    RpClump *pClump = RpClumpClone((RpClump *)m_pRwObject);

    if (IsClumpSkinned(pClump) && !GetHasComplexHierarchy())
    {
        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMCLUMP(pClump);
        RpClumpForAllAtomics(pClump, SetHierarchyForSkinAtomic, pHierarchy);

        RpHAnimAnimation *pAnim = RpAnimBlendCreateAnimationForHierarchy(pHierarchy);

        RtAnimInterpolatorSetCurrentAnim(pHierarchy->currentAnim, pAnim);
        // Fix from SilentPatch (MIT, by Silent): the "streaming memory bug", ped animation artefacts once the game uses
        // a lot of memory. SetCurrentAnim interpolates every frame (the identity, from RpAnimBlendKeyFrameInterpolate)
        // and then links each to its two key frames, writing RenderWare's header of two pointers at the frame's start.
        // The animation blending's frames (RpHAnimBlendInterpFrame) have no such header, so the key frames' addresses
        // land on the rotation's q.imag.x and y. Low heap addresses are tiny floats (1e-30 or so) and the identity
        // survives; the higher the heap reaches (a larger streaming memory, a long session), the larger those floats,
        // until a new ped's or object's first hierarchy matrices are skewed. SilentPatch calls a SetCurrentAnim without
        // the links; here each frame is interpolated again after it, which leaves the same frames
        {
            RtAnimInterpolator *pInterp = pHierarchy->currentAnim;
            for (int32 i = 0; i < pInterp->numNodes; i++)
            {
                pInterp->keyFrameInterpolateCB(
                    rtANIMGETINTERPFRAME(pInterp, i), (RwUInt8 *)pAnim->pFrames + i * pInterp->currentAnimKeyFrameSize,
                    (RwUInt8 *)pAnim->pFrames + (i + pInterp->numNodes) * pInterp->currentAnimKeyFrameSize, 0.0f,
                    pAnim->customData);
            }
        }
        // (With GTA_FIXES the frames are the identity already, interpolated again above)
        // The ports' (#4843): SetCurrentAnim links each interpolated frame to its two key frames, RenderWare's header
        // of two pointers at the frame's start, but the animation blending's frames (RpHAnimBlendInterpFrame) have no
        // header, so the pointers land on q's x and y (and z and w with 8-byte pointers). On PC they're low heap
        // addresses, 1e-30 or so as floats: the rotation stays the identity the dummy animation gives. On the i386
        // ports they're 0x5d000000 and up, 1e18 to 1e24 as floats, and the ped's first hierarchy matrices
        // (CPed::SetModelIndex's UpdateRpHAnim) come out NaN; until the ped is first drawn, CPedIK::PointGunInDirection reads its spine's (a
        // cop aiming without the arm IK) and its torso, head and hands go NaN (the NaN lines of sight from
        // CTaskComplexKillPedOnFootArmed::LineOfSightClearForAttack and CWeapon::FireInstantHit). The rotations are
        // set back to the identity PC has
        for (int32 i = 0; i < pHierarchy->numNodes; i++)
        {
            RpHAnimBlendInterpFrame *pFrame =
                (RpHAnimBlendInterpFrame *)rtANIMGETINTERPFRAME(pHierarchy->currentAnim, i);
            pFrame->q.imag.x = 0.0f;
            pFrame->q.imag.y = 0.0f;
            pFrame->q.imag.z = 0.0f;
            pFrame->q.real = 1.0f;
        }

        pHierarchy->flags = rpHANIMHIERARCHYUPDATEMODELLINGMATRICES | rpHANIMHIERARCHYUPDATELTMS;
    }

    if (GetIsAnimated())
    {
        RpAnimBlendClumpInit(pClump);

        CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock((int32)m_animFileIndex);

        CAnimBlendHierarchy *pHier = CAnimManager::GetAnimation(GetHashKey(), pAnimBlock);

        if (pHier)
            CAnimManager::BlendAnimation(pClump, pHier, ABA_FLAG_ISLOOPED, 1.0f);
    }

    RemoveRef();

    return (RwObject *)pClump;
}

void CClumpModelInfo::SetAnimFile(const char *pName)
{
    if (!stricmp(pName, "null"))
        return;

    m_animFileIndex = (s_native) new char[strlen(pName) + 1];
    strcpy((char *)m_animFileIndex, pName);
}

void CClumpModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == -1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex((char *)m_animFileIndex);

    delete[] (char *)m_animFileIndex;
    m_animFileIndex = index;
}

RpAtomic *CClumpModelInfo::SetAtomicRendererCB(RpAtomic *pAtomic, void *pData)
{
    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, (RpAtomicCallBackRender)pData);

    return pAtomic;
}

RwFrame *CClumpModelInfo::FindFrameFromNameCB(RwFrame *pFrame, void *pData)
{
    if (CGeneral::faststricmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)) == 0)
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromNameCB, pData);
    if (((RwObjectNameAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

// Fix from SilentPatch (MIT, by Silent): frames that the game's own models name differently from the vehicle frame
// tables (VehicleModelInfo.cpp), so PC never found them: the table's name, then the model's. DFT-30's middle left wheel
// (wheel_lm: no wheel was put there), Dumper's suspension (transmision_f/_r: it didn't move), Uranus's tail lights
// (tailights, tailights2: their coronas were left at the car's origin, inside it), Sweeper's brushes (misca, miscb),
// Predator's and Tropic's radars (boat_moving: not turning) and Dodo's right elevator (elevator)
static const char *const aFrameNameTypos[][2] = {
    {"wheel_lm_dummy", "wheel_lm"},
    {"transmission_f", "transmision_f"},
    {"transmission_r", "transmision_r"},
    {"taillights", "tailights"},
    {"taillights2", "tailights2"},
    {"misc_a", "misca"},
    {"misc_b", "miscb"},
    {"boat_moving_hi", "boat_moving"},
    {"elevator_r", "elevator"},
};

static bool FrameNameMatches(const char *pName, const char *pNodeName)
{
    if (CGeneral::faststricmp(pName, pNodeName) == 0)
        return true;

    for (int32 i = 0; i < (int32)(sizeof(aFrameNameTypos) / sizeof(aFrameNameTypos[0])); i++)
    {
        if (CGeneral::faststricmp(aFrameNameTypos[i][0], pName) == 0 &&
            CGeneral::faststricmp(aFrameNameTypos[i][1], pNodeName) == 0)
            return true;
    }
    return false;
}

RwFrame *CClumpModelInfo::FindFrameFromNameWithoutIdCB(RwFrame *pFrame, void *pData)
{
    if (CVisibilityPlugins::GetFrameHierarchyId(pFrame) == 0 &&
        FrameNameMatches(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)))
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromNameWithoutIdCB, pData);
    if (((RwObjectNameAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

RwFrame *CClumpModelInfo::FindFrameFromIdCB(RwFrame *pFrame, void *pData)
{
    if (((RwObjectIdAssoc *)pData)->id == CVisibilityPlugins::GetFrameHierarchyId(pFrame))
    {
        ((RwObjectIdAssoc *)pData)->pObject = (RwObject *)pFrame;
        return NULL;
    }

    RwFrameForAllChildren(pFrame, FindFrameFromIdCB, pData);
    if (((RwObjectIdAssoc *)pData)->pObject)
        return NULL;

    return pFrame;
}

RwFrame *CClumpModelInfo::FillFrameArrayCB(RwFrame *pFrame, void *pData)
{
    s_native id = CVisibilityPlugins::GetFrameHierarchyId(pFrame);
    if (id > 0)
        ((RwFrame **)pData)[id] = pFrame;

    RwFrameForAllChildren(pFrame, FillFrameArrayCB, pData);

    return pFrame;
}

RwFrame *CClumpModelInfo::GetFrameFromId(RpClump *pClump, int32 id)
{
    RwObjectIdAssoc assoc;

    assoc.pObject = NULL;
    assoc.id = id;

    RwFrameForAllChildren(RpClumpGetFrame(pClump), FindFrameFromIdCB, &assoc);

    return (RwFrame *)assoc.pObject;
}

RwFrame *CClumpModelInfo::GetFrameFromName(RpClump *pClump, const char *pName)
{
    RwObjectNameAssoc assoc;

    assoc.pObject = NULL;
    assoc.pName = pName;

    RwFrameForAllChildren(RpClumpGetFrame(pClump), FindFrameFromNameCB, &assoc);

    return (RwFrame *)assoc.pObject;
}

void CClumpModelInfo::FillFrameArray(RpClump *pClump, RwFrame **ppFrame)
{
    RwFrameForAllChildren(RpClumpGetFrame(pClump), FillFrameArrayCB, ppFrame);
}

void CClumpModelInfo::SetFrameIds(RwObjectNameIdAssocation *pAssocArray)
{
    int32 i;

    for (i = 0; pAssocArray[i].pName != NULL; i++)
    {
        if (!(pAssocArray[i].flags & VEHCOMP_NO_FRAME_ID))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pAssocArray[i].pName;

            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromNameWithoutIdCB, &nameAssoc);

            if (nameAssoc.pObject)
                CVisibilityPlugins::SetFrameHierarchyId((RwFrame *)nameAssoc.pObject, pAssocArray[i].hierId);
        }
    }
}
