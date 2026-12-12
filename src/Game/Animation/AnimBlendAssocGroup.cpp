// FAKEMATCH (#4966): Pad.h, TaskCollisionResponse.h and World.h are read here only for their IL: they put
// CAnimBlendStaticAssociation's copies (4cddf0-4cde40) between the precompiled CAnimBlendHierarchy::GetHashKey and
// CAnimManager::GetAnimation, as the original's are under the one precompiled header (#4885)
#include "../Core/Pad.h"
#include "../Task/TaskCollisionResponse.h"
#include "../Core/World.h"
#include "AnimBlendAssocGroup.h"
#include "AnimBlendAssociation.h"
#include "AnimManager.h"
#include "RpAnimBlend.h"
#include "../Core/KeyGen.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../RwStuff/handy.h"
#include <ctype.h>

/* The out-of-line copies of the inlines this file uses (4cdde0-4cde60: GetAnimBlock, CAnimBlendStaticAssociation's
   getters and setters, CAnimManager::GetAnimation and CModelInfo::ResetModelInfoSearch) are cl's, emitted before the
   file's own functions, and stay in asm */

CAnimBlendAssocGroup::CAnimBlendAssocGroup()
{
    m_pAnimBlock = NULL;
    m_aAssociationArray = NULL;
    m_numAssociations = 0;
    m_idOffset = 0;
    m_grpId = -1;
}

CAnimBlendAssocGroup::~CAnimBlendAssocGroup()
{
    DestroyAssociations();
}

// Compare two names case-blind, where a digit on one side matches any digit, or the end, on the other
bool strcmpIgnoringDigits(const char *pStr1, const char *pStr2)
{
    while (*pStr1 != '\0' || *pStr2 != '\0')
    {
        char a = *pStr1;
        char b = *pStr2;

        if (islower(a))
            a -= 'a' - 'A';
        if (islower(b))
            b -= 'a' - 'A';

        if ((isdigit(a) || a == '\0') && (isdigit(b) || b == '\0'))
        {
        }
        else if (a != b)
        {
            return false;
        }

        if (a != '\0')
            pStr1++;
        if (b != '\0')
            pStr2++;
    }

    return true;
}

CBaseModelInfo *GetModelFromName(const char *pName)
{
    CModelInfo::ResetModelInfoSearch();
    return CModelInfo::GetModelInfo(pName, NULL);
}

void CAnimBlendAssocGroup::CreateAssociations(const char *pAnimBlockName)
{
    int32 i;

    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    for (i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy *pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);

        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfoFromHashKey(pHierarchy->GetHashKey(), NULL);
        if (!pModelInfo)
        {
            // counted on both paths (Android: once after the if), as libGTASA has it: its increment's row is line 0,
            // the tail merge of two copies (r15c with Android's one copy gives it its own row) (aud23). Registers
            // are allocated before cross-jumping merges the two copies; once after the if, the join's
            // load/inc/store takes edi
            m_numAssociations++;
            continue;
        }

        RpClump *pClump = (RpClump *)pModelInfo->CreateInstance();
        RpAnimBlendClumpInit(pClump);

        m_aAssociationArray[i].Init(pClump, pHierarchy);

        if (IsClumpSkinned(pClump))
            RpClumpForAllAtomics(pClump, AtomicRemoveAnimFromSkinCB, NULL);
        RpClumpDestroy(pClump);

        m_aAssociationArray[i].SetAnimId(i + m_idOffset);
        m_aAssociationArray[i].SetAnimGrp(m_grpId);
        m_numAssociations++;
    }

    m_numAssociations = m_pAnimBlock->m_numAnims;
}

void CAnimBlendAssocGroup::CreateAssociations(const char *pAnimBlockName, const char *pAnimNames,
                                              const char *pModelNames, int32 iElementSize)
{
    int32 i, j;

    if (pModelNames == NULL)
    {
        CreateAssociations(pAnimBlockName);
        return;
    }

    // tested here as well: the asm checks before calling it, and this call isn't inlined
    if (m_aAssociationArray)
        DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    const char *pCurrModelName;
    const char *pCurrAnimName;
    int32 iCrossRefIndex;

    for (i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy *pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);

        pCurrAnimName = pAnimNames;
        iCrossRefIndex = -1;

        for (j = 0; j < m_pAnimBlock->m_numAnims; j++)
        {
            if (CKeyGen::GetUppercaseKey(pCurrAnimName) == pHierarchy->GetHashKey())
                iCrossRefIndex = j;
            pCurrAnimName += iElementSize;
        }

        if (iCrossRefIndex == -1)
            continue;

        pCurrModelName = pModelNames + iCrossRefIndex * iElementSize;

        CModelInfo::ResetModelInfoSearch();
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pCurrModelName, NULL);
        if (pModelInfo == NULL)
            continue;

        RpClump *pClump = (RpClump *)pModelInfo->CreateInstance();
        RpAnimBlendClumpInit(pClump);

        m_aAssociationArray[m_numAssociations].Init(pClump, pHierarchy);

        if (IsClumpSkinned(pClump))
            RpClumpForAllAtomics(pClump, AtomicRemoveAnimFromSkinCB, NULL);
        RpClumpDestroy(pClump);

        m_aAssociationArray[m_numAssociations].SetAnimId(i + m_idOffset);
        m_aAssociationArray[m_numAssociations].SetAnimGrp(m_grpId);

        m_numAssociations++;
    }
}

void CAnimBlendAssocGroup::CreateAssociations(const char *pAnimBlockName, RpClump *pClump)
{
    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[m_pAnimBlock->m_numAnims];
    m_numAssociations = 0;

    for (int32 i = 0; i < m_pAnimBlock->m_numAnims; i++)
    {
        CAnimBlendHierarchy *pHierarchy = CAnimManager::GetAnimation(i + m_pAnimBlock->m_animIndex);
        m_aAssociationArray[i].Init(pClump, pHierarchy);
        m_aAssociationArray[i].SetAnimId(i + m_idOffset);
        m_aAssociationArray[i].SetAnimGrp(m_grpId);

        m_numAssociations++;
    }

    m_numAssociations = m_pAnimBlock->m_numAnims;
}

void CAnimBlendAssocGroup::CreateAssociations(const char *pAnimBlockName, RpClump *pClump, const char **ppRequiredAnims,
                                              int32 num)
{
    DestroyAssociations();

    m_pAnimBlock = CAnimManager::GetAnimationBlock(pAnimBlockName);
    m_aAssociationArray = new CAnimBlendStaticAssociation[num];
    m_numAssociations = 0;

    for (int32 i = 0; i < num; i++)
    {
        if (ppRequiredAnims[i][0] != '\0')
        {
            CAnimBlendHierarchy *pHierarchy = CAnimManager::GetAnimation(ppRequiredAnims[i], m_pAnimBlock);

            m_aAssociationArray[i].Init(pClump, pHierarchy);
            m_aAssociationArray[i].SetAnimId(i + m_idOffset);
            m_aAssociationArray[i].SetAnimGrp(m_grpId);
        }
        else
        {
            m_aAssociationArray[i].SetAnimId(-1);
            // the group set in each branch (Android: once after the if): registers are allocated before
            // cross-jumping merges the two copies, and once after the if the else branch and the join swap
            // eax/ecx/edx (the count gives the same code in each branch or after)
            m_aAssociationArray[i].SetAnimGrp(m_grpId);
        }

        m_numAssociations++;
    }

    m_numAssociations = num;
}

void CAnimBlendAssocGroup::InitEmptyAssociations(RpClump *pClump)
{
    for (int32 i = 0; i < m_numAssociations; i++)
    {
        if (!m_aAssociationArray[i].IsValid())
            m_aAssociationArray[i].Init(pClump, m_aAssociationArray[i].GetAnimHierarchy());
    }
}

void CAnimBlendAssocGroup::DestroyAssociations()
{
    if (m_aAssociationArray)
    {
        delete[] m_aAssociationArray;
        m_aAssociationArray = NULL;
        m_numAssociations = 0;
    }
}

CAnimBlendStaticAssociation *CAnimBlendAssocGroup::GetAnimation(const char *pName)
{
    uint32 hashKey = CKeyGen::GetUppercaseKey(pName);

    for (int32 i = 0; i < m_numAssociations; i++)
    {
        if (m_aAssociationArray[i].GetAnimHashKey() == hashKey)
            return &m_aAssociationArray[i];
    }

    return NULL;
}

CAnimBlendStaticAssociation *CAnimBlendAssocGroup::GetAnimation(uint32 id)
{
    id -= m_idOffset;

    return &m_aAssociationArray[id];
}

CAnimBlendAssociation *CAnimBlendAssocGroup::CopyAnimation(const char *pName)
{
    CAnimBlendStaticAssociation *pAssoc = GetAnimation(pName);

    if (pAssoc == NULL)
        return NULL;

    CAnimManager::UncompressAnimation(pAssoc->GetAnimHierarchy());
    return new CAnimBlendAssociation(*pAssoc);
}

CAnimBlendAssociation *CAnimBlendAssocGroup::CopyAnimation(uint32 id)
{
    CAnimBlendStaticAssociation *pAssoc = GetAnimation(id);

    if (pAssoc == NULL)
        return NULL;

    CAnimManager::UncompressAnimation(pAssoc->GetAnimHierarchy());
    return new CAnimBlendAssociation(*pAssoc);
}

uint32 CAnimBlendAssocGroup::GetAnimationId(const char *pName)
{
    CAnimBlendStaticAssociation *pAnim = GetAnimation(pName);

    if (pAnim)
        return pAnim->GetAnimId();

    return -1;
}
