// FAKEMATCH (#4955): handy.h is read after RpClumpGetBoundingSphere, not first as Android has it, so that its inline
// bodies are the unit's own IL there and GETANIMHIERARCHYFROMATOMIC's copy comes ahead of GetSkinHierarchy (734a10),
// as the original's does under the one precompiled header (#4885). Its own includes come first in its place.
#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>
#include "../Core/dma.h"

#include <rtanim.h>
#include <string.h>

#include "../Core/KeyGen.h"
#include "../Core/TimeCycle.h"
#include "../Maths/Vector.h"

// FAKEMATCH (#4955): declared here for Get2DEffectAtomicCallback, which comes ahead of 2DEffect.h
extern RwInt32 g2dEffectPluginOffset;

// The numbers left bare in this file (#4452): the render states' colours as RWRGBALONG literals (opaque black, the sky's
// bottom colour at full alpha) and the alpha test's reference 2, as Android has them

void CreateDebugFont()
{
}

void DestroyDebugFont()
{
}

void ObrsPrintfString(const char *pString, short X, short Y)
{
}

void FlushObrsPrintfs()
{
}

void DefinedState()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)RWRGBALONG(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGCOLOR, (void *)RWRGBALONG(CTimeCycle::m_CurrentColours.m_nSkyBottomRed,
                                                               CTimeCycle::m_CurrentColours.m_nSkyBottomGreen,
                                                               CTimeCycle::m_CurrentColours.m_nSkyBottomBlue, 255));
    RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
}

void DefinedState2d()
{
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEBORDERCOLOR, (void *)RWRGBALONG(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
}

RpAtomic *GetFirstAtomicCallback(RpAtomic *pAtomic, void *pData)
{
    *(RpAtomic **)pData = pAtomic;
    return NULL;
}

RpAtomic *GetFirstAtomic(RpClump *pClump)
{
    RpAtomic *pAtomic = NULL;

    RpClumpForAllAtomics(pClump, GetFirstAtomicCallback, &pAtomic);
    return pAtomic;
}

RpAtomic *Get2DEffectAtomicCallback(RpAtomic *pAtomic, void *pData)
{
    // FAKEMATCH (#4955): RpGeometryGetNum2dEffects (2DEffect.h) written out: 2DEffect.h is read later in the unit, and
    // an inline whose body comes after its caller holds the caller to the end of the unit
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    if ((*RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset)
             ? **RWPLUGINOFFSET(uint32 *, pGeom, g2dEffectPluginOffset)
             : 0) > 0)
    {
        *(RpAtomic **)pData = pAtomic;
        return NULL;
    }

    return pAtomic;
}

RpAtomic *Get2DEffectAtomic(RpClump *pClump)
{
    RpAtomic *pAtomic = NULL;

    RpClumpForAllAtomics(pClump, Get2DEffectAtomicCallback, &pAtomic);
    return pAtomic;
}

RwObject *GetFirstObjectCallback(RwObject *pObject, void *pData)
{
    *(RwObject **)pData = pObject;
    return NULL;
}

RwObject *GetFirstObject(RwFrame *pFrame)
{
    RwObject *pObject = NULL;

    RwFrameForAllObjects(pFrame, GetFirstObjectCallback, &pObject);
    return pObject;
}

RwFrame *GetFirstFrameCallback(RwFrame *pFrame, void *pData)
{
    *(RwFrame **)pData = pFrame;
    return NULL;
}

RwFrame *GetFirstChild(RwFrame *pFrame)
{
    RwFrame *pChild = NULL;

    RwFrameForAllChildren(pFrame, GetFirstFrameCallback, &pChild);
    return pChild;
}

RwTexture *GetFirstTextureCallback(RwTexture *pTexture, void *pData)
{
    *(RwTexture **)pData = pTexture;
    return NULL;
}

RwTexture *GetFirstTexture(RwTexDictionary *pTxd)
{
    RwTexture *pTexture = NULL;

    RwTexDictionaryForAllTextures(pTxd, GetFirstTextureCallback, &pTexture);
    return pTexture;
}

static bool b_cbsUseLTM = true;

// FAKEMATCH (#4955): autopilot.h is read here only for its IL: it puts cbsCalcMeanBSphereCenterCB past the precompiled
// CVector::operator+= it inlines (in place, 734970) and keeps cbsCalcMeanBSphereRadiusCB and RpClumpGetBoundingSphere
// before MagnitudeSqr and operator/= (held to the end, 734ed0 and 734fc0), as the original has them
#include "../Control/autopilot.h"

static RpAtomic *cbsCalcMeanBSphereCenterCB(RpAtomic *pAtomic, void *data)
{
    CVector *pCenter = (CVector *)data;
    RpClump *pClump = pAtomic->clump;
    CVector AtomicCenter;

    if (b_cbsUseLTM)
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetLTM(RpClumpGetFrame(pClump)));
    }
    else
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }

    *pCenter += AtomicCenter;

    return pAtomic;
}

// Definitions in libGTASA's order (its DWARF's decl_lines, as Android's handy.cpp has them). cl holds this function,
// RpClumpGetBoundingSphere and the three Skin*BonePositions* ones for a later pass, so they come out last, where the
// original has them.
static RpAtomic *cbsCalcMeanBSphereRadiusCB(RpAtomic *pAtomic, void *data)
{
    RwSphere *TestSphere = (RwSphere *)data;
    RpClump *pClump = pAtomic->clump;
    RwSphere *AtomicSphere = RpAtomicGetBoundingSphere(pAtomic);
    CVector AtomicCenter;

    if (b_cbsUseLTM)
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetLTM(RpClumpGetFrame(pClump)));
    }
    else
    {
        RwV3dTransformPoints(&AtomicCenter, &RpAtomicGetBoundingSphere(pAtomic)->center, 1,
                             RwFrameGetMatrix(RpClumpGetFrame(pClump)));
    }

    CVector PQ = AtomicCenter - CVector(TestSphere->center);
    const float PQlen = PQ.Magnitude() + AtomicSphere->radius;

    if (TestSphere->radius < PQlen)
    {
        TestSphere->radius = PQlen;
    }

    return pAtomic;
}

RpClump *RpClumpGetBoundingSphere(RpClump *pClump, RwSphere *pSphere, bool bUseLTM)
{
    b_cbsUseLTM = bUseLTM;

    if (pClump == NULL || pSphere == NULL)
        return NULL;

    pSphere->radius = 0.0f;
    pSphere->center = CVector(0.0f, 0.0f, 0.0f);

    float NumAtomics = RpClumpGetNumAtomics(pClump);
    if (NumAtomics < 1.0f)
        return NULL;

    CVector CenterOfSphere(0.0f, 0.0f, 0.0f);
    RpClumpForAllAtomics(pClump, cbsCalcMeanBSphereCenterCB, &CenterOfSphere);
    CenterOfSphere /= NumAtomics;

    RwSphere TestSphere;
    TestSphere.center = CenterOfSphere;
    TestSphere.radius = 0.0f;
    RpClumpForAllAtomics(pClump, cbsCalcMeanBSphereRadiusCB, &TestSphere);

    RwMatrix matW2L;
    if (b_cbsUseLTM)
        RwMatrixInvert(&matW2L, RwFrameGetLTM(RpClumpGetFrame(pClump)));
    else
        RwMatrixInvert(&matW2L, RwFrameGetMatrix(RpClumpGetFrame(pClump)));

    RwV3dTransformPoints(&TestSphere.center, &TestSphere.center, 1, &matW2L);

    pSphere->radius = TestSphere.radius;
    pSphere->center = TestSphere.center;

    return pClump;
}

// FAKEMATCH (#4955): handy.h (and 2DEffect.h, which includes it) read here, see the top of the file
#include "handy.h"
#include "../Renderer/2DEffect.h"

// libGTASA DWARF: handy.cpp:433 (was skinAtomicGetHAnimHierarchCB, the label's name)
static RpAtomic *GetSkinHierarchy(RpAtomic *pAtomic, void *data)
{
    *(RpHAnimHierarchy **)data = RpSkinAtomicGetHAnimHierarchy(pAtomic);
    return NULL;
}

RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump)
{
    RpHAnimHierarchy *pHierarchy = NULL;

    RpClumpForAllAtomics(pClump, GetSkinHierarchy, &pHierarchy);
    return pHierarchy;
}

// libGTASA DWARF: handy.cpp:462 (was frameGetHAnimHierarchyCB, the label's name)
static RwFrame *GetChildFrameHierarchy(RwFrame *pFrame, void *data)
{
    RpHAnimHierarchy *hierarchy = RpHAnimFrameGetHierarchy(pFrame);

    if (hierarchy == NULL)
    {
        RwFrameForAllChildren(pFrame, GetChildFrameHierarchy, data);
    }
    else
    {
        *(RpHAnimHierarchy **)data = hierarchy;
        pFrame = NULL;
    }

    return pFrame;
}

RpHAnimHierarchy *GetAnimHierarchyFromFrame(RwFrame *pFrame)
{
    RpHAnimHierarchy *pHierarchy = NULL;

    GetChildFrameHierarchy(pFrame, &pHierarchy);

    if (pHierarchy)
    {
        return pHierarchy;
    }

    RwFrameForAllChildren(pFrame, GetChildFrameHierarchy, &pHierarchy);

    return pHierarchy;
}

RpHAnimHierarchy *GetAnimHierarchyFromClump(RpClump *pClump)
{
    return GetAnimHierarchyFromFrame(RpClumpGetFrame(pClump));
}

static void SkinGetSkinToBoneMatrix(RwMatrix *target, RpSkin *pSkin, RwInt32 index)
{
    const RwMatrix *const SkinToBoneMatrices = RpSkinGetSkinToBoneMatrices(pSkin);

    *target = SkinToBoneMatrices[index];
}

static void SkinGetBoneToSkinMatrix(RwMatrix *target, RpSkin *pSkin, RwInt32 index)
{
    RwMatrix SkinToBone;

    SkinGetSkinToBoneMatrix(&SkinToBone, pSkin, index);

    RwMatrixInvert(target, &SkinToBone);
}

struct _boneTranslation
{
    RwUInt32 parent;  // 0x0
    RwV3d offset;  // 0x4
};

// SkinGetBonePositions' table of bone offsets, and the bone stack it and SkinGetBonePositionsToTable walk the hierarchy
// with. Real names unknown: Android has the literals
#define MAX_BONE_TRANSLATIONS 64  // real name unknown
#define BONE_STACK_SIZE 32  // real name unknown

static _boneTranslation BoneTranslations[MAX_BONE_TRANSLATIONS];

void SkinGetBonePositions(RpClump *pClump)
{
    static bool bBoneTranslationsExtracted = false;

    if (bBoneTranslationsExtracted)
        return;

    bBoneTranslationsExtracted = true;

    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    uint32 stack[BONE_STACK_SIZE];
    uint32 nStack = 0;
    int32 parentIndex = 0;

    BoneTranslations[0].offset.x = 0.0f;
    BoneTranslations[0].offset.y = 0.0f;
    BoneTranslations[0].offset.z = 0.0f;
    BoneTranslations[0].parent = -1;

    const int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 currentIndex = 1; currentIndex < numBones; currentIndex++)
    {
        RwMatrix currentBoneToSkin;
        RwMatrix parentSkinToBone;

        SkinGetBoneToSkinMatrix(&currentBoneToSkin, pSkin, currentIndex);
        SkinGetSkinToBoneMatrix(&parentSkinToBone, pSkin, parentIndex);

        RwV3dTransformPoints(&BoneTranslations[currentIndex].offset, &currentBoneToSkin.pos, 1, &parentSkinToBone);

        BoneTranslations[currentIndex].parent = parentIndex;

        uint32 flags = pHierarchy->pNodeInfo[currentIndex].flags;

        if (flags & rpHANIMPUSHPARENTMATRIX)
            stack[++nStack] = parentIndex;

        if (flags & rpHANIMPOPPARENTMATRIX)
            parentIndex = stack[nStack--];
        else
            parentIndex = currentIndex;
    }
}

void SkinSetBonePositions(RpClump *pClump)
{
    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    RwMatrix *const matrices = RpHAnimHierarchyGetMatrixArray(pHierarchy);

    const int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 i = 1; i < numBones; i++)
    {
        RwV3dTransformPoints(&matrices[i].pos, &BoneTranslations[i].offset, 1, &matrices[BoneTranslations[i].parent]);
    }
}

void SkinGetBonePositionsToTable(RpClump *pClump, RwV3d *TransTable)
{
    if (TransTable == NULL)
        return;

    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    uint32 stack[BONE_STACK_SIZE];
    uint32 nStack = 0;
    int32 parentIndex = 0;

    TransTable[0].x = 0.0f;
    TransTable[0].y = 0.0f;
    TransTable[0].z = 0.0f;

    int32 numBones = RpSkinGetNumBones(pSkin);

    for (int32 currentIndex = 1; currentIndex < numBones; currentIndex++)
    {
        RwMatrix currentBoneToSkin;
        RwMatrix parentSkinToBone;

        SkinGetBoneToSkinMatrix(&currentBoneToSkin, pSkin, currentIndex);
        SkinGetSkinToBoneMatrix(&parentSkinToBone, pSkin, parentIndex);

        RwV3dTransformPoints(&TransTable[currentIndex], &currentBoneToSkin.pos, 1, &parentSkinToBone);

        uint32 flags = pHierarchy->pNodeInfo[currentIndex].flags;

        if (flags & rpHANIMPUSHPARENTMATRIX)
            stack[++nStack] = parentIndex;

        if (flags & rpHANIMPOPPARENTMATRIX)
            parentIndex = stack[nStack--];
        else
            parentIndex = currentIndex;
    }
}

RpAtomic *AtomicRemoveAnimFromSkinCB(RpAtomic *pAtomic, void *data)
{
    RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));

    if (pSkin)
    {
        RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMATOMIC(pAtomic);

        if (pHierarchy)
        {
            if (pHierarchy->currentAnim->pCurrentAnim)
                RtAnimAnimationDestroy(pHierarchy->currentAnim->pCurrentAnim);
            pHierarchy->currentAnim->pCurrentAnim = NULL;
        }
    }

    return pAtomic;
}

bool RpAtomicConvertGeometryToTL(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    uint32 flags = RpGeometryGetFlags(pGeom);

    if ((flags & rpGEOMETRYNATIVE) || !(flags & rpGEOMETRYTRISTRIP))
    {
        return false;
    }

    pGeom = RpGeometryLock(pGeom, rpGEOMETRYLOCKALL);

    flags &= ~rpGEOMETRYTRISTRIP;
    RpGeometrySetFlags(pGeom, flags);

    RpGeometryUnlock(pGeom);

    return true;
}

bool RpAtomicConvertGeometryToTS(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    uint32 flags = RpGeometryGetFlags(pGeom);

    if ((flags & rpGEOMETRYNATIVE) || (flags & rpGEOMETRYTRISTRIP))
    {
        return false;
    }

    pGeom = RpGeometryLock(pGeom, rpGEOMETRYLOCKALL);

    flags |= rpGEOMETRYTRISTRIP;
    RpGeometrySetFlags(pGeom, flags);

    RpGeometryUnlock(pGeom);

    return true;
}

static RpAtomic *atomicConvertToTLcb(RpAtomic *atomic, void *pData)
{
    bool *pretval = (bool *)pData;

    if (!RpAtomicConvertGeometryToTL(atomic))
    {
        *pretval = false;
    }

    return atomic;
}

bool RpClumpConvertGeometryToTL(RpClump *pClump)
{
    bool bSuccess = true;

    RpClumpForAllAtomics(pClump, atomicConvertToTLcb, &bSuccess);
    return bSuccess;
}

static RpAtomic *atomicConvertToTScb(RpAtomic *atomic, void *pData)
{
    bool *pretval = (bool *)pData;

    if (!RpAtomicConvertGeometryToTS(atomic))
    {
        *pretval = false;
    }

    return atomic;
}

bool RpClumpConvertGeometryToTS(RpClump *pClump)
{
    bool bSuccess = true;

    RpClumpForAllAtomics(pClump, atomicConvertToTScb, &bSuccess);
    return bSuccess;
}

RpMaterial *forceLinearFilteringMatTexturesCB(RpMaterial *pMaterial, void *data)
{
    RwTexture *pTexture = pMaterial->texture;

    if (pTexture)
    {
        RwTextureSetFilterMode(pTexture, (RwTextureFilterMode)(u_native)data);
    }

    return pMaterial;
}

bool SetFilterModeOnAtomicsTextures(RpAtomic *pAtomic, RwTextureFilterMode filterMode)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, forceLinearFilteringMatTexturesCB, (void *)filterMode);
    return true;
}

RpAtomic *forceLinearFilteringAtomicsCB(RpAtomic *pAtomic, void *data)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, forceLinearFilteringMatTexturesCB, data);
    return pAtomic;
}

bool SetFilterModeOnClumpsTextures(RpClump *pClump, RwTextureFilterMode filterMode)
{
    RpClumpForAllAtomics(pClump, forceLinearFilteringAtomicsCB, (void *)filterMode);
    return true;
}

bool8 RpGeometryReplaceOldMaterialWithNewMaterial(RpGeometry *pGeometry, RpMaterial *pOldMaterial,
                                                  RpMaterial *pNewMaterial)
{
    RpMesh *pMesh = (RpMesh *)(pGeometry->mesh + 1);
    // libGTASA's DWARF has retval and the return type bool8 (lines 1008 and 999); retval bool8 under a bool return
    // is 19 bytes off (registers)
    bool8 retval = false;

    const int32 numMeshes = pGeometry->mesh->numMeshes;
    for (int32 i = 0; i < numMeshes; i++, pMesh++)
    {
        if (pMesh->material == pOldMaterial)
        {
            const int32 index = _rpMaterialListFindMaterialIndex(&pGeometry->matList, pMesh->material);

            RpMaterialDestroy(pMesh->material);

            pGeometry->matList.materials[index] = pNewMaterial;
            pMesh->material = pNewMaterial;

            pNewMaterial->refCount++;

            retval = true;
        }
    }

    return retval;
}

RwTexture *RwTexDictionaryFindHashNamedTexture(RwTexDictionary *pTxd, uint32 hashKey)
{
    RwTexture *result;
    RwLLLink *cur, *end;

    end = rwLinkListGetTerminator(&pTxd->texturesInDict);
    cur = rwLinkListGetFirstLLLink(&pTxd->texturesInDict);

    while (cur != end)
    {
        result = rwLLLinkGetData(cur, RwTexture, lInDictionary);

        if (RwTextureGetName(result) && CKeyGen::GetUppercaseKey(RwTextureGetName(result)) == hashKey)
        {
            return result;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices)
{
    return RwIm2DRenderPrimitive(primType, vertices, numVertices);
}

RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices)
{
    return RwIm2DRenderIndexedPrimitive(primType, vertices, numVertices, indices, numIndices);
}

RwBool RwIm2DRenderTriangle_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2,
                                   RwInt32 vert3)
{
    return RwIm2DRenderTriangle(vertices, numVertices, vert1, vert2, vert3);
}

RwBool RwIm2DRenderLine_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2)
{
    return RwIm2DRenderLine(vertices, numVertices, vert1, vert2);
}
