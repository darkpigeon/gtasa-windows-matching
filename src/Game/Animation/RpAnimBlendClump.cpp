// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "RpAnimBlend.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendClumpData.h"
#include "AnimBlendHierarchy.h"
#include "../Core/General.h"
#include "../Core/KeyGen.h"
#include "../Renderer/HierarchyIds.h"
#include "../RwStuff/handy.h"
#include <rtanim.h>
#include <string.h>

#include "../RwStuff/VisibilityPlugins.h"

#include "../RwStuff/NodeNamePlugin.h"

// defined in AnimManagerData.cpp (its header isn't in the DWARF)
const char *ConvertBoneTag2BoneName(int32 boneTag);
int32 ConvertPedNode2BoneTag(int32 nPedNode);

static AnimBlendFrameData *pFrameDataFound;

static void FrameFindByNameCBskin(AnimBlendFrameData *pFrameData, void *pData)
{
    const char *animName = ConvertBoneTag2BoneName(pFrameData->boneTag);

    if (animName)
    {
        if (!CGeneral::faststricmp((const char *)pData, animName))
            pFrameDataFound = pFrameData;
    }
}

static void FrameFindByNameCBnonskin(AnimBlendFrameData *pFrameData, void *pData)
{
    if (!CGeneral::faststricmp((const char *)pData, GetFrameNodeName(pFrameData->pFrame)))
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData *RpAnimBlendClumpFindFrame(RpClump *pClump, const char *pName)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    if (IsClumpSkinned(pClump))
        pAnimBlendClump->ForAllFrames(FrameFindByNameCBskin, (void *)pName);
    else
        pAnimBlendClump->ForAllFrames(FrameFindByNameCBnonskin, (void *)pName);

    return pFrameDataFound;
}

static void FrameFindByHashKeyCBskin(AnimBlendFrameData *pFrameData, void *pData)
{
    const char *animName = ConvertBoneTag2BoneName(pFrameData->boneTag);

    if (animName)
    {
        if (CKeyGen::GetUppercaseKey(animName) == (uint32)(u_native)pData)
            pFrameDataFound = pFrameData;
    }
}

static void FrameFindByHashKeyCBnonskin(AnimBlendFrameData *pFrameData, void *pData)
{
    if (CKeyGen::GetUppercaseKey(GetFrameNodeName(pFrameData->pFrame)) == (uint32)(u_native)pData)
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData *RpAnimBlendClumpFindFrameFromHashKey(RpClump *pClump, uint32 key)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    if (IsClumpSkinned(pClump))
        pAnimBlendClump->ForAllFrames(FrameFindByHashKeyCBskin, (void *)key);
    else
        pAnimBlendClump->ForAllFrames(FrameFindByHashKeyCBnonskin, (void *)key);

    return pFrameDataFound;
}

static void FrameFindByBoneCB(AnimBlendFrameData *pFrameData, void *pData)
{
    if ((int32)(u_native)pData == pFrameData->boneTag)
        pFrameDataFound = pFrameData;
}

AnimBlendFrameData *RpAnimBlendClumpFindBone(RpClump *pClump, uint32 boneTag)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    pFrameDataFound = NULL;

    pAnimBlendClump->ForAllFrames(FrameFindByBoneCB, (void *)boneTag);

    return pFrameDataFound;
}

static void FillFrameArrayCBnonskin(AnimBlendFrameData *pFrameData, void *pData)
{
    s_native id = CVisibilityPlugins::GetFrameHierarchyId(pFrameData->pFrame);
    ((AnimBlendFrameData **)pData)[id] = pFrameData;
}

static void FillFrameArrayIndiciesSkinned(RpClump *pClump, AnimBlendFrameData **ppFrameArray)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    for (int32 i = 1; i < MAX_PED_NODES; i++)
    {
        int32 bone = ConvertPedNode2BoneTag(i);
        int32 boneIndex = RpHAnimIDGetIndex(pHierarchy, bone);

        ppFrameArray[i] = &pAnimBlendClump->GetFrameDataArray()[boneIndex];
    }
}

void RpAnimBlendClumpFillFrameArray(RpClump *pClump, AnimBlendFrameData **ppFrameArray)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    if (IsClumpSkinned(pClump))
        FillFrameArrayIndiciesSkinned(pClump, ppFrameArray);
    else
        pAnimBlendClump->ForAllFrames(FillFrameArrayCBnonskin, ppFrameArray);
}

static void FrameInitCBskin(AnimBlendFrameData *pFrameData, void *pData)
{
    pFrameData->Flags = 0;
}

static void RpAnimBlendClumpInitSkinned(RpClump *pClump)
{
    RpAnimBlendAllocateData(pClump);

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    RpAtomic *pAtomic = GETATOMICFROMCLUMP(pClump);
    RpSkin *pSkin = GETSKINFROMATOMIC(pAtomic);

    const int32 numBones = RpSkinGetNumBones(pSkin);

    pAnimBlendClump->SetNumberOfBones(numBones);

    RpHAnimHierarchy *pHierarchy = GETANIMHIERARCHYFROMSKINCLUMP(pClump);

    RwV3d BonePositions[MAX_SKIN_BONE_POSITIONS] = {0};
    SkinGetBonePositionsToTable(pClump, BonePositions);

    AnimBlendFrameData *pFrameDataArray = pAnimBlendClump->GetFrameDataArray();
    for (int32 i = 0; i < numBones; i++)
    {
        const int32 boneTag = pHierarchy->pNodeInfo[i].nodeID;
        {
            RpHAnimBlendInterpFrame *pStdKeyFrame =
                (RpHAnimBlendInterpFrame *)((RwUInt8 *)&pHierarchy->currentAnim[1] +
                                            i * pHierarchy->currentAnim->currentInterpKeyFrameSize);
            pFrameDataArray[i].pStdKeyFrame = pStdKeyFrame;
            pFrameDataArray[i].boneTag = boneTag;
        }
        pFrameDataArray[i].bonePosition = BonePositions[i];
    }

    pAnimBlendClump->ForAllFrames(FrameInitCBskin, NULL);

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION;
}

static RwFrame *FrameForAllChildrenCountCBnonskin(RwFrame *pFrame, void *pData)
{
    (*(int32 *)pData)++;
    RwFrameForAllChildren(pFrame, FrameForAllChildrenCountCBnonskin, pData);
    return pFrame;
}

static void FrameInitCBnonskin(AnimBlendFrameData *pFrameData, void *pData)
{
    pFrameData->Flags = 0;
    pFrameData->posn = RwFrameGetMatrix(pFrameData->pFrame)->pos;
    pFrameData->boneTag = -1;
}

static RwFrame *FrameForAllChildrenFillFrameArrayCBnonskin(RwFrame *pFrame, void *pData)
{
    (*(AnimBlendFrameData **)pData)->pFrame = pFrame;
    (*(AnimBlendFrameData **)pData)++;
    RwFrameForAllChildren(pFrame, FrameForAllChildrenFillFrameArrayCBnonskin, pData);

    return pFrame;
}

static void RpAnimBlendClumpInitNonSkinned(RpClump *pClump)
{
    int32 count = 0;

    RpAnimBlendAllocateData(pClump);

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    RwFrame *pFrame = RpClumpGetFrame(pClump);

    RwFrameForAllChildren(pFrame, FrameForAllChildrenCountCBnonskin, &count);

    pAnimBlendClump->SetNumberOfFrames(count);

    AnimBlendFrameData *pFrameDataArray = pAnimBlendClump->GetFrameDataArray();
    RwFrameForAllChildren(pFrame, FrameForAllChildrenFillFrameArrayCBnonskin, &pFrameDataArray);

    pAnimBlendClump->ForAllFrames(FrameInitCBnonskin, NULL);

    pAnimBlendClump->GetFrameDataArray()[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION;
}

void RpAnimBlendClumpInit(RpClump *pClump)
{
    if (IsClumpSkinned(pClump))
        RpAnimBlendClumpInitSkinned(pClump);
    else
        RpAnimBlendClumpInitNonSkinned(pClump);
}

bool RpAnimBlendClumpIsInitialized(RpClump *pClump)
{
    return RPANIMBLENDCLUMPDATAPTR(pClump) && RPANIMBLENDCLUMPDATAPTR(pClump)->GetNumberOfBones() != 0;
}

CAnimBlendAssociation *RpAnimBlendClumpAddAssociation(RpClump *pClump, CAnimBlendAssociation *pAssociation,
                                                      uint32 PlayFlags, float fStartTime, float fBlendAmount)
{
    CAnimBlendClumpData *pAnimBlendClump;

    pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    AddListLink(&pAnimBlendClump->m_list, pAssociation->GetList());

    pAssociation->Start(fStartTime);
    pAssociation->SetBlendAmount(fBlendAmount);
    pAssociation->SetFlag(PlayFlags);

    return pAssociation;
}

void RpAnimBlendClumpSetBlendDeltas(RpClump *pClump, uint32 flag, float delta)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink *pList = pAnimBlendClump->m_list.pNext;
    ListLink *pListNext;

    while (pList)
    {
        pListNext = pList->pNext;
        CAnimBlendAssociation *pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (flag == 0 || pAnim->IsFlagSet(flag))
            pAnim->SetBlendDelta(delta);

        pList = pListNext;
    }
}

void RpAnimBlendClumpRemoveAllAssociations(RpClump *pClump)
{
    RpAnimBlendClumpRemoveAssociations(pClump, 0);
}

void RpAnimBlendClumpRemoveAssociations(RpClump *pClump, uint32 flag)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink *pList = pAnimBlendClump->m_list.pNext;
    ListLink *pListNext;

    while (pList)
    {
        pListNext = pList->pNext;
        CAnimBlendAssociation *pAnim = ANIMBLENDASSOC_FROM_LINK(pList);

        if (flag == 0 || pAnim->IsFlagSet(flag))
            delete pAnim;

        pList = pListNext;
    }
}

CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, const char *pName)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimHashKey() == hashKey)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, uint32 id)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimId() == id)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, bool bStopFunctionConfusion,
                                                      CAnimBlendHierarchy *pHierarchy)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->GetAnimHierarchy() == pHierarchy)
            return ANIMBLENDASSOC_FROM_LINK(pList);
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation(RpClump *pClump, CAnimBlendAssociation **pp2ndAnim,
                                                          float *pBlendVal2nd)
{
    float HighestVal = 0.0f, HighestVal2nd = 0.0f;
    CAnimBlendAssociation *pHighestAnim = NULL, *pHighestAnim2nd = NULL;

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal)
            {
                pHighestAnim2nd = pHighestAnim;
                HighestVal2nd = HighestVal;
                HighestVal = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
                pHighestAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            }
            else if (ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal2nd)
            {
                pHighestAnim2nd = ANIMBLENDASSOC_FROM_LINK(pList);
                HighestVal2nd = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
            }
        }
    }

    if (pp2ndAnim)
        *pp2ndAnim = pHighestAnim2nd;

    if (pBlendVal2nd)
        *pBlendVal2nd = HighestVal2nd;

    return pHighestAnim;
}

CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation(RpClump *pClump)
{
    float HighestVal = 0.0f;
    CAnimBlendAssociation *pHighestAnim = NULL;

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL) &&
            ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount() > HighestVal)
        {
            pHighestAnim = ANIMBLENDASSOC_FROM_LINK(pList);
            HighestVal = ANIMBLENDASSOC_FROM_LINK(pList)->GetBlendAmount();
        }
    }

    return pHighestAnim;
}

CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation_N(RpClump *pClump, Int32 N)
{
    Int32 Counter = 0;

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (Counter == N)
                return ANIMBLENDASSOC_FROM_LINK(pList);
            Counter++;
        }
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation_N(RpClump *pClump, Int32 N)
{
    Int32 Counter = 0;

    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = &pAnimBlendClump->m_list;
    while ((pList = pList->pNext) != NULL)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
        {
            if (Counter == N)
                return ANIMBLENDASSOC_FROM_LINK(pList);
            Counter++;
        }
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump, uint32 flag)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList = pAnimBlendClump->m_list.pNext;
    while (pList)
    {
        CAnimBlendAssociation *pAnim = ANIMBLENDASSOC_FROM_LINK(pList);
        if (pAnim->IsFlagSet(flag))
            return pAnim;
        pList = pList->pNext;
    }

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAssociation)
{
    ListLink *pNextLink = pAssociation->GetList()->pNext;

    if (pNextLink)
        return ANIMBLENDASSOC_FROM_LINK(pNextLink);

    return NULL;
}

CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAssociation, uint32 flag)
{
    ListLink *pList = pAssociation->GetList()->pNext;

    while (pList)
    {
        CAnimBlendAssociation *pAnim = ANIMBLENDASSOC_FROM_LINK(pList);
        if (pAnim->IsFlagSet(flag))
            return pAnim;
        pList = pList->pNext;
    }

    return NULL;
}

void RpAnimBlendClumpPauseAllAnimations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        ANIMBLENDASSOC_FROM_LINK(pList)->ClearFlag(ABA_FLAG_ISPLAYING);
}

void RpAnimBlendClumpUnPauseAllAnimations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    ListLink *pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        ANIMBLENDASSOC_FROM_LINK(pList)->SetFlag(ABA_FLAG_ISPLAYING);
}

int32 RpAnimBlendClumpGetNumAssociations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink *pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
        count++;

    return count;
}

int32 RpAnimBlendClumpGetNumPartialAssociations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink *pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
            count++;
    }

    return count;
}

int32 RpAnimBlendClumpGetNumNonPartialAssociations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    int32 count = 0;

    ListLink *pList;
    for (pList = pAnimBlendClump->m_list.pNext; pList; pList = pList->pNext)
    {
        if (!ANIMBLENDASSOC_FROM_LINK(pList)->IsFlagSet(ABA_FLAG_ISPARTIAL))
            count++;
    }

    return count;
}

CAnimBlendAssociation *RpAnimBlendClumpExtractAssociations(RpClump *pClump)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);
    ListLink *pList = pAnimBlendClump->m_list.pNext;
    CAnimBlendAssociation *pAssoc = ANIMBLENDASSOC_FROM_LINK(pList);

    pAnimBlendClump->m_list.pNext = NULL;
    pList->pPrev = NULL;

    return pAssoc;
}

void RpAnimBlendClumpGiveAssociations(RpClump *pClump, CAnimBlendAssociation *pAssociations)
{
    CAnimBlendClumpData *pAnimBlendClump = RPANIMBLENDCLUMPDATAPTR(pClump);

    RpAnimBlendClumpRemoveAllAssociations(pClump);

    pAnimBlendClump->m_list.pNext = pAssociations->GetList();
    pAssociations->GetList()->pPrev = &pAnimBlendClump->m_list;
}
