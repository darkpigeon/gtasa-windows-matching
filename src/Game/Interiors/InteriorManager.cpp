#include "InteriorManager.h"
#include "../Control/entryexits.h"
#include "FurnitureManager.h"
#include "../Animation/AnimManager.h"
#include "../Core/Entity.h"
#include "../Collision/ColModel.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/matrix.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/2DEffect.h"
#include "../Peds/Ped.h"
// for handling.cfg's units: the original's file works them out at startup after MIN_HORIZONTAL_ACCEL (84f6a0)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: a bounding box's 8 corners by index, the
// world box's and the nearest distance's starting values (999999, 99999999), and GetVisibleEffects' buffer of 2048
// near objects

InteriorManager_c g_interiorMan;

void InteriorManager_c::Exit()
{
    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        pInteriorGroup->Exit();
        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    m_interiorGroupList.RemoveAll();
    m_interiorPool.RemoveAll();
    m_interiorGroupPool.RemoveAll();
    g_furnitureMan.Exit();
}

void InteriorManager_c::Freeze(bool8 freeze)
{
    m_freeze = freeze;
}

void InteriorManager_c::Activate(bool8 active)
{
    m_active = active;
}

void InteriorManager_c::ActivatePeds(bool8 active)
{
    m_activePeds = active;
}

bool8 InteriorManager_c::GetBoundingBox(CEntity *pEntity, CVector *pCorners)
{
    FurnitureEntity_c *pFurnEntity;
    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        for (int32 i = 0; i < MAX_GROUP_INTERIORS; i++)
        {
            if (pInteriorGroup->m_pInteriors[i])
            {
                if ((pFurnEntity = pInteriorGroup->m_pInteriors[i]->GetFurnitureEntity(pEntity)))
                    return pInteriorGroup->m_pInteriors[i]->GetBoundingBox(pFurnEntity, pCorners);
            }
        }

        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return false;
}

bool8 InteriorManager_c::AreAnimsLoaded(int32 groupType)
{
    int32 blockIndex;

    if (groupType == 0)
        blockIndex = CAnimManager::GetAnimationBlockIndex("int_house");
    else if (groupType == 1)
        blockIndex = CAnimManager::GetAnimationBlockIndex("int_shop");
    else if (groupType == 2)
        blockIndex = CAnimManager::GetAnimationBlockIndex("int_office");

    CAnimBlock *pAnimBlock = &CAnimManager::ms_aAnimBlocks[blockIndex];
    return pAnimBlock->m_loaded == true;
}

void InteriorManager_c::SetEntryExitPtr(CEntryExit *pEntryExit)
{
    int32 areaCode;

    if (pEntryExit->pLink)
        areaCode = pEntryExit->pLink->areacode;
    else
        areaCode = pEntryExit->areacode;

    if (areaCode == 0)
        return;

    if (!(pEntryExit->rect.top == m_entryExitRect.top && pEntryExit->rect.bottom == m_entryExitRect.bottom &&
          pEntryExit->rect.left == m_entryExitRect.left && pEntryExit->rect.right == m_entryExitRect.right))
    {
        m_numStealableObjects = 0;
        m_numStealInfosIds = 0;

        for (int32 i = 0; i < MAX_INTERIOR_PEDS; i++)
            m_pedsAlive[i] = true;
    }

    m_pEntryExit = pEntryExit;
    m_entryExitRect = pEntryExit->rect;
}

InteriorGroup_c *InteriorManager_c::GetPedsInteriorGroup(CPed *pPed)
{
    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        for (int32 i = 0; i < pInteriorGroup->m_numPeds; i++)
        {
            if (pInteriorGroup->m_pPeds[i] == pPed)
                return pInteriorGroup;
        }

        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return NULL;
}

bool8 InteriorManager_c::IsGroupActive(int32 groupId)
{
    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        if (pInteriorGroup->m_groupType == groupId)
            return true;

        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return false;
}

bool8 InteriorManager_c::HasInteriorHadStealDataSetup(Interior_c *pInterior)
{
    for (int32 i = 0; i < m_numStealInfosIds; i++)
    {
        if (m_stealInfoSetupIds[i] == pInterior->m_id)
            return true;
    }

    return false;
}

int32 InteriorManager_c::FindStealableObjectId(int32 interiorId, int32 modelIndex, CVector pos)
{
    for (int32 i = 0; i < m_numStealableObjects; i++)
    {
        if (m_stealableInfos[i].interiorId == interiorId && m_stealableInfos[i].modelIndex == modelIndex &&
            m_stealableInfos[i].pos.x == pos.x && m_stealableInfos[i].pos.y == pos.y &&
            m_stealableInfos[i].pos.z == pos.z)
        {
            return i;
        }
    }

    return -1;
}

int32 InteriorManager_c::FindStealableObjectId(CEntity *pEntity)
{
    for (int32 i = 0; i < m_numStealableObjects; i++)
    {
        if (m_stealableInfos[i].pEntity == pEntity)
            return i;
    }

    return -1;
}

void InteriorManager_c::SetStealableObjectStolen(CEntity *pEntity, bool8 isStolen)
{
    for (int32 i = 0; i < m_numStealableObjects; i++)
    {
        if (m_stealableInfos[i].pEntity == pEntity)
        {
            m_stealableInfos[i].isStolen = isStolen;
            return;
        }
    }
}

Interior_c *InteriorManager_c::GetVectorsInterior(CVector *pVector)
{
    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        for (int32 i = 0; i < MAX_GROUP_INTERIORS; i++)
        {
            if (pInteriorGroup->m_pInteriors[i])
            {
                if (pInteriorGroup->m_pInteriors[i]->IsPtInside((RwV3d *)pVector, 0.0f, 0.0f, 0.0f))
                    return pInteriorGroup->m_pInteriors[i];
            }
        }

        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return NULL;
}

void InteriorManager_c::AddSameGroupEffectInfos(InteriorEffectInfo_t *pInteriorEffectInfo, int32 maxSize)
{
    uint32 modelIndex = pInteriorEffectInfo->pEntity->GetModelIndex();
    CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(modelIndex);

    for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
    {
        if (j == pInteriorEffectInfo->effectIds[0])
            continue;

        C2dEffect *pEffect = pBaseModel->Get2dEffect(j);

        if (pEffect->m_type != ET_INTERIOR)
            continue;

        if (pInteriorEffectInfo->pEffects[0]->attr.i.m_group != pEffect->attr.i.m_group)
            continue;

        if (pInteriorEffectInfo->numEffects < MAX_INTERIOR_EFFECT_PARTS)
        {
            pInteriorEffectInfo->pEffects[pInteriorEffectInfo->numEffects] = pEffect;
            pInteriorEffectInfo->effectIds[pInteriorEffectInfo->numEffects] = j;
            pInteriorEffectInfo->numEffects++;
        }
    }
}

Interior_c *InteriorManager_c::GetInteriorFromPool()
{
    return (Interior_c *)m_interiorPool.RemoveHead();
}

void InteriorManager_c::ReturnInteriorToPool(Interior_c *pInterior)
{
    m_interiorPool.AddItem(pInterior);
}

Interior_c *InteriorManager_c::GetPedsInterior(CPed *pPed)
{
    InteriorGroup_c *pInteriorGroup = GetPedsInteriorGroup(pPed);

    if (pInteriorGroup)
    {
        for (int32 i = 0; i < MAX_GROUP_INTERIORS; i++)
        {
            if (pInteriorGroup->m_pInteriors[i])
            {
                if (pInteriorGroup->m_pInteriors[i]->IsPtInside((RwV3d *)&pPed->GetPosition(), 0.0f, 0.0f, 0.0f))
                    return pInteriorGroup->m_pInteriors[i];
            }
        }
    }

    return NULL;
}

bool8 InteriorManager_c::IsInteriorEffectVisible(C2dEffect *pEffect, CEntity *pEntity)
{
    CVector bbMinLcl = CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMin();
    CVector bbMaxLcl = CModelInfo::GetBoundingBox(pEntity->GetModelIndex()).GetBoundBoxMax();

    CVector corners[8];  // the bounding box's corners
    corners[0].x = corners[1].x = corners[4].x = corners[5].x = bbMinLcl.x;
    corners[2].x = corners[3].x = corners[6].x = corners[7].x = bbMaxLcl.x;
    corners[0].y = corners[3].y = corners[4].y = corners[7].y = bbMinLcl.y;
    corners[1].y = corners[2].y = corners[5].y = corners[6].y = bbMaxLcl.y;
    corners[0].z = corners[1].z = corners[2].z = corners[3].z = bbMinLcl.z;
    corners[4].z = corners[5].z = corners[6].z = corners[7].z = bbMaxLcl.z;

    CVector bbMinWld(999999.0f, 999999.0f, 999999.0f);
    CVector bbMaxWld(-999999.0f, -999999.0f, -999999.0f);
    for (int32 i = 0; i < 8; i++)
    {
        corners[i] = pEntity->GetMatrix() * corners[i];

        if (corners[i].x < bbMinWld.x)
            bbMinWld.x = corners[i].x;
        if (corners[i].y < bbMinWld.y)
            bbMinWld.y = corners[i].y;
        if (corners[i].z < bbMinWld.z)
            bbMinWld.z = corners[i].z;

        if (corners[i].x > bbMaxWld.x)
            bbMaxWld.x = corners[i].x;
        if (corners[i].y > bbMaxWld.y)
            bbMaxWld.y = corners[i].y;
        if (corners[i].z > bbMaxWld.z)
            bbMaxWld.z = corners[i].z;
    }

    CVector camPos = TheCamera.GetPosition();
    bool8 camCheck = camPos.x >= bbMinWld.x && camPos.x <= bbMaxWld.x && camPos.y >= bbMinWld.y &&
                     camPos.y <= bbMaxWld.y && camPos.z >= bbMinWld.z && camPos.z <= bbMaxWld.z;

    CVector pl1Pos = FindPlayerPed(0)->GetPosition();
    bool8 pl1Check = pl1Pos.x >= bbMinWld.x && pl1Pos.x <= bbMaxWld.x && pl1Pos.y >= bbMinWld.y &&
                     pl1Pos.y <= bbMaxWld.y && pl1Pos.z >= bbMinWld.z && pl1Pos.z <= bbMaxWld.z;

    bool8 pl2Check = false;
    if (FindPlayerPed(1))
    {
        CVector pl2Pos = FindPlayerPed(1)->GetPosition();
        pl2Check = pl2Pos.x >= bbMinWld.x && pl2Pos.x <= bbMaxWld.x && pl2Pos.y >= bbMinWld.y &&
                   pl2Pos.y <= bbMaxWld.y && pl2Pos.z >= bbMinWld.z && pl2Pos.z <= bbMaxWld.z;
    }

    return camCheck | pl1Check | pl2Check;
}

void InteriorManager_c::PruneVisibleEffects(InteriorEffectInfo_t *pInteriorEffectInfos, int32 numInfos,
                                            int32 reqdNumInfos, float maxDist)
{
    float maxDistSq = maxDist * maxDist;

    int32 numEffects = 0;
    for (int32 i = 0; i < numInfos; i++)
        numEffects += pInteriorEffectInfos[i].numEffects;

    if (numEffects > reqdNumInfos)
    {
        for (int32 i = 0; i < numInfos; i++)
        {
            pInteriorEffectInfos[i].distSq = 99999999.0f;

            for (int32 j = 0; j < pInteriorEffectInfos[i].numEffects; j++)
            {
                CVector interiorPos =
                    pInteriorEffectInfos[i].pEntity->GetMatrix() * pInteriorEffectInfos[i].pEffects[j]->m_posn;
                CVector vec = TheCamera.GetPosition() - interiorPos;
                vec.z = 0.0f;
                float thisDistSq = vec.MagnitudeSqr();

                if (thisDistSq < pInteriorEffectInfos[i].distSq)
                    pInteriorEffectInfos[i].distSq = thisDistSq;
            }
        }

        for (int32 i = 0; i < numInfos - 1; i++)
        {
            for (int32 j = i + 1; j < numInfos; j++)
            {
                if (pInteriorEffectInfos[j].distSq < pInteriorEffectInfos[i].distSq)
                {
                    InteriorEffectInfo_t tempEffectInfo = pInteriorEffectInfos[i];
                    pInteriorEffectInfos[i] = pInteriorEffectInfos[j];
                    pInteriorEffectInfos[j] = tempEffectInfo;
                }
            }
        }

        int32 numEffects = 0;
        for (int32 i = 0; i < numInfos; i++)
        {
            if (numEffects + pInteriorEffectInfos[i].numEffects <= reqdNumInfos &&
                pInteriorEffectInfos[i].distSq <= maxDistSq)
                numEffects += pInteriorEffectInfos[i].numEffects;
            else
                pInteriorEffectInfos[i].culled = true;
        }
    }
}

int32 InteriorManager_c::GetVisibleEffects(InteriorEffectInfo_t *pInteriorEffectInfos, int32 maxSize)
{
    int16 numNearEntities = -1;
    CEntity *pNearEntities[2048];  // a buffer with room for every object near the camera
    int32 numInteriorEffects = 0;

    CWorld::FindObjectsInRange(TheCamera.GetPosition(), INTERIOR_EFFECTS_SEARCH_RANGE, false, &numNearEntities, 2048,
                               pNearEntities, true, false, false, false, false);

    for (int32 i = 0; i < numNearEntities; i++)
    {
        uint32 modelIndex = pNearEntities[i]->GetModelIndex();
        CBaseModelInfo *pBaseModel = CModelInfo::GetModelInfo(modelIndex);

        if (pNearEntities[i]->GetRwObject() == NULL)
            continue;

        if (!pNearEntities[i]->IsInCurrentArea())
            continue;

        for (int32 j = 0; j < pBaseModel->GetNum2dEffects(); j++)
        {
            C2dEffect *pEffect = pBaseModel->Get2dEffect(j);

            if (pEffect->m_type == ET_INTERIOR)
            {
                if (IsInteriorEffectVisible(pEffect, pNearEntities[i]))
                {
                    bool8 infoFound = false;
                    for (int32 k = 0; k < numInteriorEffects; k++)
                    {
                        if (pInteriorEffectInfos[k].pEntity == pNearEntities[i] &&
                            pInteriorEffectInfos[k].pEffects[0]->attr.i.m_group == pEffect->attr.i.m_group)
                            infoFound = true;
                    }

                    if (!infoFound && numInteriorEffects < maxSize)
                    {
                        pInteriorEffectInfos[numInteriorEffects].pEntity = pNearEntities[i];
                        pInteriorEffectInfos[numInteriorEffects].pEffects[0] = pEffect;
                        pInteriorEffectInfos[numInteriorEffects].effectIds[0] = j;
                        pInteriorEffectInfos[numInteriorEffects].numEffects = 1;
                        pInteriorEffectInfos[numInteriorEffects].culled = false;
                        numInteriorEffects++;
                    }
                }
            }
        }
    }

    for (int32 i = 0; i < numInteriorEffects; i++)
        AddSameGroupEffectInfos(&pInteriorEffectInfos[i], maxSize);

    return numInteriorEffects;
}

bool InteriorManager_c::Update()
{
    if (m_freeze)
        return false;

    int32 numVisible2dEffects = 0;
    InteriorEffectInfo_t visibleEffects[MAX_VISIBLE_INTERIOR_EFFECTS];
    bool bCreatedInterior = false;
    CPlayerPed *pPlayer = FindPlayerPed();

    if (pPlayer->GetAreaCode() != 0 && m_active && pPlayer->GetPedIntelligence()->GetTaskActive() &&
        pPlayer->GetPedIntelligence()->GetTaskActive()->GetTaskType() != CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
    {
        numVisible2dEffects = GetVisibleEffects(visibleEffects, MAX_VISIBLE_INTERIOR_EFFECTS);
    }

    PruneVisibleEffects(visibleEffects, numVisible2dEffects, INTERIOR_EFFECTS_KEPT_PARTS, INTERIOR_EFFECTS_KEPT_DIST);

    InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();

    while (pInteriorGroup)
    {
        InteriorGroup_c *pNextItem = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);

        bool8 found = false;
        for (int32 i = 0; i < numVisible2dEffects; i++)
        {
            if (pInteriorGroup->m_pEntity == visibleEffects[i].pEntity &&
                pInteriorGroup->m_groupId == visibleEffects[i].pEffects[0]->attr.i.m_group &&
                visibleEffects[i].culled == false)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            pInteriorGroup->Exit();
            m_interiorGroupList.RemoveItem(pInteriorGroup);
            m_interiorGroupPool.AddItem(pInteriorGroup);
        }

        pInteriorGroup = pNextItem;
    }

    CBuildingPool &buildingPool = CPools::GetBuildingPool();

    for (int32 i = 0; i < numVisible2dEffects; i++)
    {
        if (visibleEffects[i].culled)
            continue;

        InteriorGroup_c *pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();
        bool8 found = false;

        while (pInteriorGroup)
        {
            if (pInteriorGroup->m_pEntity == visibleEffects[i].pEntity &&
                pInteriorGroup->m_groupId == visibleEffects[i].pEffects[0]->attr.i.m_group)
                found = true;
            pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
        }

        if (found)
            continue;

        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupPool.RemoveHead();
        pInteriorGroup->Init(visibleEffects[i].pEntity, visibleEffects[i].pEffects[0]->attr.i.m_group);
        pInteriorGroup->m_pEntryExit = m_pEntryExit;
        m_interiorGroupList.AddItem(pInteriorGroup);

        for (int32 j = 0; j < visibleEffects[i].numEffects; j++)
        {
            Interior_c *pInterior = GetInteriorFromPool();

            if (pInterior)
            {
                pInterior->m_id =
                    (int32)(visibleEffects[i].pEntity->GetPosition().x * visibleEffects[i].pEntity->GetPosition().y *
                            visibleEffects[i].pEntity->GetPosition().z) +
                    visibleEffects[i].effectIds[j];
                pInterior->m_box = &visibleEffects[i].pEffects[j]->attr.i;
                pInterior->m_areaCode = visibleEffects[i].pEntity->GetAreaCode();
                pInterior->m_pInteriorGroup = pInteriorGroup;
                pInterior->Init((RwV3d *)&visibleEffects[i].pEffects[j]->m_posn);
                pInteriorGroup->AddInterior(pInterior);
                bCreatedInterior = true;
            }
        }

        pInteriorGroup->Setup();

        m_timeLastPickupsGenerated = CTimer::GetTimeInMilliseconds();
    }

    pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetHead();
    while (pInteriorGroup)
    {
        pInteriorGroup->Update();
        pInteriorGroup = (InteriorGroup_c *)m_interiorGroupList.GetNext(pInteriorGroup);
    }

    return bCreatedInterior;
}
