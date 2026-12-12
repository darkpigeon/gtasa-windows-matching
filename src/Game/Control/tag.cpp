#include "tag.h"
#include <float.h>
#include "garages.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Maths/Rect.h"
// PC-only stub with no name or use in any source (was FAKEMATCH #2906; closed as unimprovable, maintainer 2026-11-19)
// EmptyTagFunction is written as a free function with an invented name: nothing in the
// exe refers to it, so its class, name and parameters are unknown, and only its address puts it here. The original's
// layout places it among the include lines: it's tag.obj's first function (49cc10), ahead of AtomicModelInfo.h's
// GetIsTag/GetIsUpgrade copies (49cc20, 49cc40), and cl writes a function where its body is parsed (untagged:
// maintainer's ruling 2026-11-28 12:43Z, #3750)
void EmptyTagFunction() // real name unknown: an empty function nothing calls (was sub_49CC10)
{
}
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84b390-84b430, #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452): the percentages' 100 and the alpha bytes' 255, as Android has them

// libGTASA's DWARF has it as the file's static (tag.cpp:28, `_ZL17gpTagMaterialPipe`, the file's only RxPipeline *, with
// no location: nothing sets it, so clang folded it to the NULL Android's SetupAtomic stores). Only SetupAtomic reads it
// here too (was CTagManager::ms_pPipeline_a9ad78)
static RxPipeline *gpTagMaterialPipe;
uint32 CTagManager::ms_numTagged;
uint32 CTagManager::ms_numTags;
CTagManager::TagDesc CTagManager::ms_tagDesc[MAX_NUM_TAGS];

void CTagManager::Init()
{
    ms_numTags = 0;
    ms_numTagged = 0;
}

// Equivalent: rewritten after compiling, with three nops where cl pads with lea ecx, [ecx]. Nothing else differs
void CTagManager::ShutdownForRestart()
{
    int32 i = ms_numTags;
    while (i--)
    {
        ms_tagDesc[i].m_alpha = 0;
    }
    ms_numTagged = 0;
}

CVector &CTagManager::GetTagPos(int32 i)
{
    return ms_tagDesc[i].m_pEntity->GetPosition();
}

void CTagManager::AddTag(CEntity *pEntity)
{
    ms_tagDesc[ms_numTags].m_pEntity = pEntity;
    ms_tagDesc[ms_numTags].m_alpha = 0;
    ms_numTags++;
}

CTagManager::TagDesc *CTagManager::FindTagDesc(CEntity *pEntity)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_pEntity == pEntity)
            return &ms_tagDesc[i];
    }

    return NULL;
}

bool CTagManager::IsTag(const CEntity *pEntity)
{
    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    if (pModelInfo->GetRwModelType() == rpATOMIC)
        return pModelInfo->GetIsTag() && !pModelInfo->AsAtomicModelInfoPtr()->GetIsUpgrade();

    return false;
}

void CTagManager::SetAlpha(CEntity *pEntity, uint8 alpha)
{
    bool bJustSprayed = false;

    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), alpha);

    TagDesc *pTag = FindTagDesc(pEntity);

    if (alpha > TAG_SPRAYED_ALPHA && pTag->m_alpha <= TAG_SPRAYED_ALPHA)
        bJustSprayed = true;

    pTag->m_alpha = alpha;
    UpdateNumTagged();

    if (bJustSprayed && !TheCamera.m_WideScreenOn)
    {
        if (ms_numTagged == ms_numTags)
            CGarages::TriggerMessage((char *)"TAG_ALL", -1, TAG_MESSAGE_TIME, -1);
        else
            CGarages::TriggerMessage((char *)"TAG_ONE", ms_numTagged, TAG_MESSAGE_TIME, ms_numTags);
    }
}

void CTagManager::SetAlpha(RpAtomic *pAtomic, uint8 alpha)
{
    CVisibilityPlugins::SetUserValue(pAtomic, alpha);
}

uint8 CTagManager::GetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        return GetAlpha((RpAtomic *)pEntity->GetRwObject());
    else
    {
        TagDesc *pTag = FindTagDesc(pEntity);
        return pTag->m_alpha;
    }
}

uint8 CTagManager::GetAlpha(RpAtomic *pAtomic)
{
    return CVisibilityPlugins::GetUserValue(pAtomic);
}

void CTagManager::ResetAlpha(CEntity *pEntity)
{
    if (pEntity->GetRwObject())
        SetAlpha((RpAtomic *)pEntity->GetRwObject(), FindTagDesc(pEntity)->m_alpha);
}

void CTagManager::SetAlphaInArea(CRect &area, uint8 alpha)
{
    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            if (ms_tagDesc[i].m_pEntity->GetRwObject())
                SetAlpha((RpAtomic *)ms_tagDesc[i].m_pEntity->GetRwObject(), alpha);
            ms_tagDesc[i].m_alpha = alpha;
        }
    }
    UpdateNumTagged();
}

int CTagManager::GetPercentageTaggedInArea(CRect &area)
{
    int32 numTagsInside = 0;
    int32 numTaggedInside = 0;

    int32 i = ms_numTags;
    while (i--)
    {
        if (area.IsInside(ms_tagDesc[i].m_pEntity->GetPosition()))
        {
            numTagsInside++;
            if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
                numTaggedInside++;
        }
    }

    return (float)numTaggedInside / (float)numTagsInside * 100.0f;
}

int CTagManager::GetPercentageTagged()
{
    return (float)ms_numTagged / (float)ms_numTags * 100.0f;
}

// Equivalent (SetAlpha and SetAlphaInArea inline it too). Rewritten after compiling: the original's own
// copy has cmp bl, dl encoded as 38 d3, where cl and both inlined copies have 3a da. Nothing else differs
void CTagManager::UpdateNumTagged()
{
    ms_numTagged = 0;
    int32 i = ms_numTags;
    while (i--)
    {
        if (ms_tagDesc[i].m_alpha > TAG_SPRAYED_ALPHA)
            ms_numTagged++;
    }
}

CEntity *CTagManager::GetNearestTag(const CVector &posn)
{
    float nearestDist = FLT_MAX;
    int32 nearestTag = -1;
    int32 i = ms_numTags;

    while (i--)
    {
        const CVector &tagPosn = ms_tagDesc[i].m_pEntity->GetPosition();
        float dx = posn.x - tagPosn.x;
        float dy = posn.y - tagPosn.y;
        float dist = dx * dx + dy * dy;
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearestTag = i;
        }
    }

    return ms_tagDesc[nearestTag].m_pEntity;
}

void CTagManager::SetupAtomic(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeom, TAG_MATERIAL_INDEX);

    pMaterial->pipeline = gpTagMaterialPipe;

    RwUInt32 flags = RpGeometryGetFlags(pGeom);
    flags |= rpGEOMETRYMODULATEMATERIALCOLOR;
    RpGeometrySetFlags(pGeom, flags);

    SetAlpha(pAtomic, 0);
}

void CTagManager::RenderTagForPC(RpAtomic *pAtomic)
{
    RwRGBA matCol;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeom, TAG_MATERIAL_INDEX);
    matCol = *RpMaterialGetColor(pMaterial);
    matCol.alpha = GetAlpha(pAtomic) * CVisibilityPlugins::GetUserValue(pAtomic) / 255;
    RpMaterialSetColor(pMaterial, &matCol);

    RpAtomicRender(pAtomic);
}
