#include "PC_PlantsMgr.h"
#include "PC_GrassRenderer.h"
#include "MBR/CustomBuildingDNPipeline.h"
#include "../Collision/ColBox.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
// AtomicModelInfo.h after the Collision headers: the original's layout places CAtomicModelInfo's GetIsPlantFriendly and
// SetIsPlantFriendly copies (5db260, 5db270) first, ahead of PC_PlantsMgr.h's (5db290-5db2e0). From here up to
// ColModel.h the line gives that; above ColModel.h the static _IsLocTriVisible (5db4e0) goes after MoveColEntToList,
// and below Collision.h the two copies stay after PC_PlantsMgr.h's
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/Placeable.h"
#include "../Core/Camera.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/ProcObjects.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../VU/CustomGrassPipe/PlantSurfPropMgr.h"
#include <stdio.h>

// The numbers left bare in this file (#4452) are Android's literals too: the wind's bending (its amounts, the 4096 ms
// sine period and WindTabel's 16 steps through a 65536 cycle), the ambient colour's scale and floor (2.5f, + 64,
// clamped to 255), the lighting's 4-bit day and night halves over 30.0f, a triangle's 3 corners and its sphere's
// 1.75f, the entity cache's update every 32 frames, the four model sets' cases and a plant count rounded up to 8

// Android's definitions in Android's order. The original's .bss (c03980-c09168) has the plain ones in that order, not
// reversed, from m_scanCode to PC_PlantModelSlotTab, then the header constants and the constructed ones. The zero
// initialisers stand for that: under /Yu, a zero-initialised global comes after the plain ones, in definition order
// (docs/symptoms/2026-11-20-1342-*). Android's have none (K, #3296).
uint16 CPlantMgr::m_scanCode = 0;
CRGBA CPlantMgr::m_AmbientColor(255, 255, 255, 255);
CPlantLocTri *CPlantMgr::m_UnusedLocTriListHead = NULL;
CPlantLocTri *CPlantMgr::m_CloseLocTriListHead[NUM_PLANT_SLOTS] = {NULL};
#ifdef PLATFORM_PSP
CPlantLocTri *CPlantMgr::m_LocTrisTab = NULL;
#else
CPlantLocTri CPlantMgr::m_LocTrisTab[MAX_NUM_PLANT_LOCTRIS];
#endif
CPlantColEntEntry *CPlantMgr::m_UnusedColEntListHead = NULL;
CPlantColEntEntry *CPlantMgr::m_CloseColEntListHead = NULL;
CPlantColEntEntry CPlantMgr::m_ColEntCacheTab[MAX_NUM_PLANT_COLENTRIES];
RwTexture *CPlantMgr::PC_PlantTextureTab0[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab1[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab2[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture *CPlantMgr::PC_PlantTextureTab3[NUM_PLANT_TEXTURES_PER_SET] = {NULL};
RwTexture **CPlantMgr::PC_PlantSlotTextureTab[NUM_PLANT_SLOTS] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab0[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab1[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab2[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic *CPlantMgr::PC_PlantModelsTab3[NUM_PLANT_MODELS_PER_SET] = {NULL};
RpAtomic **CPlantMgr::PC_PlantModelSlotTab[NUM_PLANT_SLOTS] = {NULL};

#define SAFE_DESTROY_ATOMIC(a) \
    if (a) \
    { \
        RwFrame *f = RpAtomicGetFrame(a); \
        if (f) \
        { \
            RpAtomicSetFrame(a, NULL); \
            RwFrameDestroy(f); \
        } \
        RpAtomicDestroy(a); \
        a = NULL; \
    }

#define SAFE_DESTROY_TEXTURE(t) \
    if (t) \
    { \
        RwTextureDestroy(t); \
        t = NULL; \
    }

CPlantMgr::CPlantMgr()
{
}

CPlantMgr::~CPlantMgr()
{
}

void CPlantMgr::Shutdown()
{
    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }

    for (int32 i = 0; i < NUM_PLANT_MODELS_PER_SET; i++)
    {
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab0[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab1[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab2[i]);
        SAFE_DESTROY_ATOMIC(PC_PlantModelsTab3[i]);
    }

    for (int32 i = 0; i < NUM_PLANT_TEXTURES_PER_SET; i++)
    {
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab0[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab1[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab2[i]);
        SAFE_DESTROY_TEXTURE(PC_PlantTextureTab3[i]);
    }

    UInt32 grassTxdId = CTxdStore::FindTxdSlot("grass_pc");
    if (grassTxdId != -1)
        CTxdStore::RemoveTxdSlot(grassTxdId);
}

bool8 CPlantMgr::PreUpdateOnceForNewCameraPos(const CVector &newCameraPos)
{
#if defined(PLATFORM_PSP)
    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        return true;
#endif
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    CGrassRenderer::SetGlobalCameraPos(newCameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    CGrassRenderer::SetGlobalWindBending(bending);

    _ColEntityCache_Update(newCameraPos, false);

    _UpdateLocTris(newCameraPos, PLANTMGR_PROCESS_ALL_TRIS);

    return true;
}

bool8 CPlantMgr::Update(const CVector &cameraPos)
{
#if defined(PLATFORM_PSP)
    // Render() exits at FX_QUALITY_LOW (particles 0): skip scanning sectors and collision triangles every frame too
    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        return true;
#endif
    static uint8 nUpdateEntCache = 0;
    static uint8 nLocTriSkipCounter = 0;
    float bending;

    AdvanceCurrentScanCode();
    CGrassRenderer::SetCurrentScanCode(GetCurrentScanCode());

    CGrassRenderer::SetGlobalCameraPos(cameraPos);

    UpdateAmbientColor();

    bending = CalculateWindBending();
    CGrassRenderer::SetGlobalWindBending(bending);

    nUpdateEntCache++;
    if ((nUpdateEntCache & 31) == 0)
        _ColEntityCache_Update(cameraPos, false);
    else
        _ColEntityCache_Update(cameraPos, true);
    const int32 iTriProcessSkipMask = nLocTriSkipCounter++ & PLANTMGR_TRI_SKIP_MASK;
    _UpdateLocTris(cameraPos, iTriProcessSkipMask);

    return true;
}

void CPlantMgr::UpdateAmbientColor()
{
    CVector vecAmbientColor;

    vecAmbientColor.x = CTimeCycle::GetAmbientRed();
    vecAmbientColor.y = CTimeCycle::GetAmbientGreen();
    vecAmbientColor.z = CTimeCycle::GetAmbientBlue();
    vecAmbientColor *= 2.5f;

    // Android's sums: cl 13 compiles each `(uint16)(c * 255.0f) + 64` to the original's `64 - ftol(c * -255.0f)`
    uint16 ambientColorRed = (uint16)(vecAmbientColor.x * 255.0f) + 64;
    uint16 ambientColorGreen = (uint16)(vecAmbientColor.y * 255.0f) + 64;
    uint16 ambientColorBlue = (uint16)(vecAmbientColor.z * 255.0f) + 64;

    if (ambientColorRed > 255)
        ambientColorRed = 255;
    if (ambientColorGreen > 255)
        ambientColorGreen = 255;
    if (ambientColorBlue > 255)
        ambientColorBlue = 255;

    m_AmbientColor.red = ambientColorRed;
    m_AmbientColor.green = ambientColorGreen;
    m_AmbientColor.blue = ambientColorBlue;
}

float CPlantMgr::CalculateWindBending()
{
    static uint32 RandomSeed = CGeneral::GetRandomNumber();
    float bending = 0.0f;

    if (CWeather::Wind < 0.5f)
    {
        if (CWeather::Wind < 0.2f)
            bending = 0.005f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
        else
            bending = 0.008f * CMaths::Sin((CTimer::GetTimeInMilliseconds() & 4095) * (6.28f / 4096.0f));
    }
    else
    {
        uint32 TabelEntry65536 = ((CTimer::GetTimeInMilliseconds() * 8 + RandomSeed) & 0xFFFF);
        uint32 TabelEntry16 = (TabelEntry65536 >> 12) & 15;
        float Inter = (TabelEntry65536 & 4095) / 4096.0f;
        float WindValue = 1.0f + (1.0f - Inter) * WindTabel[TabelEntry16] + Inter * WindTabel[(TabelEntry16 + 1) & 15];
        bending = WindValue * 0.015f * CWeather::Wind;
    }

    return bending;
}

static bool _IsLocTriVisible(CPlantLocTri *pLocTri)
{
    float radius = pLocTri->m_SphereRadius;

    if (TheCamera.IsSphereVisible(pLocTri->m_Center, radius, &TheCamera.GetInverseMatrix()))
        return true;

    if (TheCamera.m_bMirrorActive && TheCamera.IsSphereVisible(pLocTri->m_Center, radius, &TheCamera.GetMirrorInverseMatrix()))
        return true;

    return false;
}

// The light is scaled by 255 in each term, which cl factors out: written as one product of the sum, it schedules the third
// colour's shr after the store of the second
void CPlantMgr::Render()
{
    if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
        return;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONALWAYS);

    for (int32 slot = 0; slot < NUM_PLANT_SLOTS; slot++)
    {
        RwTexture **ppTextures = PC_PlantSlotTextureTab[slot];
        CPlantLocTri *pLocTri = m_CloseLocTriListHead[slot];
        int32 ePlantModelSet = PPPLANTBUF_MODEL_SET0;

        switch (slot)
        {
        case 0:
            ePlantModelSet = PPPLANTBUF_MODEL_SET0;
            break;
        case 1:
            ePlantModelSet = PPPLANTBUF_MODEL_SET1;
            break;
        case 2:
            ePlantModelSet = PPPLANTBUF_MODEL_SET2;
            break;
        case 3:
            ePlantModelSet = PPPLANTBUF_MODEL_SET3;
            break;
        }

        while (pLocTri)
        {
            if (pLocTri->m_createsPlants)
            {
                CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(pLocTri->m_nSurfaceType);

                for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
                {
                    CPlantSurfPropPlantData *pPlantData = &pSurfProp->m_PlantData[n];

                    if (_IsLocTriVisible(pLocTri) && pPlantData->m_nModelID != 0xFFFF)
                    {
                        float balance = CCustomBuildingDNPipeline::m_fDNBalanceParam;
                        PPTriPlant plant;

                        plant.V1 = pLocTri->m_V1;
                        plant.V2 = pLocTri->m_V2;
                        plant.V3 = pLocTri->m_V3;
                        plant.center = pLocTri->m_Center;
                        plant.model_id = pPlantData->m_nModelID;
                        plant.num_plants = (pLocTri->m_nMaxNumPlants[n] + 8) & 0xFFF8;
                        plant.scale.x = pPlantData->m_fScaleXY;
                        plant.scale.y = pPlantData->m_fScaleZ;
                        plant.texture_ptr = ppTextures[pPlantData->m_nTextureID];
                        plant.color = pPlantData->m_rgbaColor;

                        float lightDay = (pLocTri->m_nLighting & 0xF) / 30.0f;
                        float lightNight = (pLocTri->m_nLighting >> 4) / 30.0f;
                        uint8 light = lightDay * (1.0f - balance) * 255.0f + lightNight * balance * 255.0f;
                        plant.color.red = (uint32)plant.color.red * light >> 8;
                        plant.color.green = (uint32)plant.color.green * light >> 8;
                        plant.color.blue = (uint32)plant.color.blue * light >> 8;

                        plant.intensity = pPlantData->m_nIntensity;
                        plant.intensity_var = pPlantData->m_nIntensityVar;
                        plant.seed = pLocTri->m_Seed[n];
                        plant.scale_var_xy = pPlantData->m_fScaleVarXY;
                        plant.scale_var_z = pPlantData->m_fScaleVarZ;
                        plant.wind_bend_scale = pPlantData->m_fWindBendScale;
                        plant.wind_bend_var = pPlantData->m_fWindBendVar;

                        CGrassRenderer::AddTriPlant(&plant, ePlantModelSet);
                    }
                }
            }

            pLocTri = pLocTri->m_pNextTri;
        }

        CGrassRenderer::FlushTriPlantBuffer();
    }

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATEREQUAL);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
}

static float _CalcDistanceSqrToEntity(CEntity *pEntity, const CVector &pos)
{
    CColModel *pColModel = &pEntity->GetColModel();
    CVector vecSphereCenter;

    pEntity->TransformIntoWorldSpace(vecSphereCenter, pColModel->GetBoundOffset());

    CVector distVec = pos - vecSphereCenter;

    const float colRadius = pColModel->GetBoundRadius();
    float colDist = distVec.Magnitude();

    if (colDist > colRadius)
        colDist -= colRadius;

    const float colDistSqr = colDist * colDist;

    return colDistSqr;
}

// The quick path in an if/else with the full update, rather than its own return, gives the original's four pushes
// ahead of the test of bQuickUpdate. _ColEntityCache_Add's shape decides the register the head is reloaded into after
// its inlined copy (see there).
bool8 CPlantMgr::_ColEntityCache_Update(const CVector &camPos, bool8 bQuickUpdate)
{
    if (bQuickUpdate)
    {
        CPlantColEntEntry *pEntry = m_CloseColEntListHead;
        while (pEntry)
        {
            CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
            if (!pEntry->m_pEntity)
                pEntry->ReleaseEntry();
            pEntry = pNextEntry;
        }
    }
    else
    {
        // libGTASA's DWARF has this loop's pEntry and the grid's locals in two sibling blocks (no block around both),
        // and its rows put this loop a tab deeper than the else arm (the while at :4)
        {
            CPlantColEntEntry *pEntry = m_CloseColEntListHead;
            while (pEntry)
            {
                CPlantColEntEntry *pNextEntry = pEntry->m_pNextEntry;
                if (pEntry->m_pEntity)
                {
                    const float distSqr = _CalcDistanceSqrToEntity(pEntry->m_pEntity, camPos);
                    if (distSqr > PLANTMGR_COLENTITY_RANGE_SQR || !pEntry->m_pEntity->IsInCurrentArea())
                        pEntry->ReleaseEntry();
                }
                else
                {
                    pEntry->ReleaseEntry();
                }
                pEntry = pNextEntry;
            }
        }

        if (!m_UnusedColEntListHead)
            return true;

        {
            const CVector vecCentre = camPos;
            const float Left = vecCentre.x - PLANTMGR_COLENTITY_RANGE;
            const float Bottom = vecCentre.y - PLANTMGR_COLENTITY_RANGE;
            const float Right = vecCentre.x + PLANTMGR_COLENTITY_RANGE;
            const float Top = vecCentre.y + PLANTMGR_COLENTITY_RANGE;

            const int32 nLeft = MAX((int32)SECTOR_FROM_COORD(Left), 0);
            const int32 nBottom = MAX((int32)SECTOR_FROM_COORD(Bottom), 0);
            const int32 nRight = MIN((int32)SECTOR_FROM_COORD(Right), NUM_SECTORS_X - 1);
            const int32 nTop = MIN((int32)SECTOR_FROM_COORD(Top), NUM_SECTORS_Y - 1);

            CWorld::AdvanceCurrentScanCode();

            for (int32 Y = nBottom; Y <= nTop; Y++)
            {
                for (int32 X = nLeft; X <= nRight; X++)
                {
                    CSector &Sector = CWorld::GetSector(X, Y);
                    CPtrList &List = Sector.GetOverlapBuildingPtrList();
                    CPtrNode *pNode = List.GetHeadPtr();

                    while (pNode)
                    {
                        CEntity *pEntity = (CEntity *)pNode->GetPtr();
                        pNode = pNode->GetNextPtr();

                        if (pEntity->m_nFlags.bIsProcObject)
                            continue;

                        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                        {
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

                            if (!pEntity->IsInCurrentArea())
                                continue;

                            CBaseModelInfo *pBaseModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());

                            // libGTASA's DWARF has pBaseModelInfo and pAtomicModelInfo in a block from SetScanCode on (+0x20a), and its
                            // rows put this test and the IsInCurrentArea one a column deeper than the scan-code test (779:11, 792:11);
                            // pAtomicModelInfo shares pBaseModelInfo's range (r6 from +0x224), which an r15c splice gives for this if, not
                            // for Android's ?: (no location). An else arm and a NULL initialiser give the same DWARF and bytes
                            CAtomicModelInfo *pAtomicModelInfo;
                            if (pBaseModelInfo->GetModelType() == MI_TYPE_ATOMIC)
                                pAtomicModelInfo = (CAtomicModelInfo *)pBaseModelInfo;
                            else
                                pAtomicModelInfo = NULL;

                            if (pAtomicModelInfo && pAtomicModelInfo->GetIsPlantFriendly())
                            {
                                CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
                                if (!pEntry)
                                {
                                    const float distSqr = _CalcDistanceSqrToEntity(pEntity, camPos);
                                    if (distSqr <= PLANTMGR_COLENTITY_RANGE_SQR)
                                    {
                                        _ColEntityCache_Add(pEntity, false);
                                        if (!m_UnusedColEntListHead)
                                            return false;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return true;
}

CPlantColEntEntry *CPlantMgr::_ColEntityCache_FindInCache(CEntity *pEntity)
{
    for (CPlantColEntEntry *pEntry = m_CloseColEntListHead; pEntry; pEntry = pEntry->m_pNextEntry)
    {
        if (pEntry->m_pEntity == pEntity)
            return pEntry;
    }

    return NULL;
}

CPlantColEntEntry *CPlantMgr::_ColEntityCache_Add(CEntity *pEntity, bool8 bCheckCacheFirst)
{
    CPlantColEntEntry *pEntry;

    if (bCheckCacheFirst)
    {
        pEntry = _ColEntityCache_FindInCache(pEntity);
        if (pEntry)
            return pEntry;
    }

    // the list head tested before it's taken (Android takes it first): the copy inlined into _ColEntityCache_Update
    // then reloads the head into eax afterwards, as the original does
    if (m_UnusedColEntListHead)
    {
        pEntry = m_UnusedColEntListHead;
        if (pEntry->AddEntry(pEntity))
            return pEntry;
    }

    return NULL;
}

void CPlantMgr::_ColEntityCache_Remove(CEntity *pEntity)
{
    CPlantColEntEntry *pEntry = _ColEntityCache_FindInCache(pEntity);
    if (pEntry)
        pEntry->ReleaseEntry();
}

// PC's takes the count from the entry, where Android's takes it from the collision data: the original loads
// pEntry->m_nNumTris into the register it then decrements for the calls
bool8 CPlantMgr::_ProcessEntryCollisionDataSections(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                    int32 iTriProcessSkipMask)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return false;

    const int32 numEntryColTris = pEntry->m_nNumTris;
    if (pColData->m_nNoOfTriangles != numEntryColTris)
        return false;

    _ProcessEntryCollisionDataSections_RemoveLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);

    if (pColData->m_useColModelSections)
    {
        const int32 numSections = pColData->GetNoOfColModelSections();
        for (int32 i = 0; i < numSections; i++)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            CVector bb[2] = {section.bb.m_vecMin, section.bb.m_vecMax};
            CVector tBB[2];

            TransformPoints(tBB, 2, pEntity->GetMatrix(), bb);

            CSphere rangeCamSphere;
            CBox sectionBBox;
            sectionBBox.Set(tBB[0], tBB[1]);
            sectionBBox.Recalc();
            rangeCamSphere.Set(PLANTMGR_LOCTRI_RANGE, camPos);

            if (CCollision::TestSphereBox(rangeCamSphere, sectionBBox))
                _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, section.startIndex,
                                                              section.endIndex);
        }
    }
    else
    {
        _ProcessEntryCollisionDataSections_AddLocTris(pEntry, camPos, iTriProcessSkipMask, 0, numEntryColTris - 1);
    }

    return true;
}

void CPlantMgr::_ProcessEntryCollisionDataSections_RemoveLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                                 int32 iTriProcessSkipMask, int32 colStartIndex,
                                                                 int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        {
            CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
            if (pLocTri && pLocTri->m_createsObjects && !pLocTri->m_createdObjects)
            {
                if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                    pLocTri->m_createdObjects = true;
            }
        }

        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
                continue;
        }

        CPlantLocTri *pLocTri = pEntry->m_LocTriArray[i];
        if (pLocTri)
        {
            const CVector colDistV1 = camPos - pLocTri->m_V1;
            const CVector colDistV2 = camPos - pLocTri->m_V2;
            const CVector colDistV3 = camPos - pLocTri->m_V3;
            const CVector colDistV4 = camPos - pLocTri->m_Center;

            const float colDistSqr1 = colDistV1.MagnitudeSqr();
            const float colDistSqr2 = colDistV2.MagnitudeSqr();
            const float colDistSqr3 = colDistV3.MagnitudeSqr();
            const float colDistSqr4 = colDistV4.MagnitudeSqr();

            const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
            const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
            const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

            const float colDistSqr5 = colDistMV12.MagnitudeSqr();
            const float colDistSqr6 = colDistMV23.MagnitudeSqr();
            const float colDistSqr7 = colDistMV31.MagnitudeSqr();

            if (colDistSqr1 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr2 >= PLANTMGR_LOCTRI_RANGE_SQR &&
                colDistSqr3 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr4 >= PLANTMGR_LOCTRI_RANGE_SQR &&
                colDistSqr5 >= PLANTMGR_LOCTRI_RANGE_SQR && colDistSqr6 >= PLANTMGR_LOCTRI_RANGE_SQR &&
                colDistSqr7 >= PLANTMGR_LOCTRI_RANGE_SQR)
            {
                pLocTri->Release();
                pEntry->m_LocTriArray[i] = NULL;
            }
        }
    }
}

void CPlantMgr::_ProcessEntryCollisionDataSections_AddLocTris(CPlantColEntEntry *pEntry, const CVector &camPos,
                                                              int32 iTriProcessSkipMask, int32 colStartIndex,
                                                              int32 colEndIndex)
{
    CEntity *pEntity = pEntry->m_pEntity;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    for (int32 i = colStartIndex; i <= colEndIndex; i++)
    {
        if (iTriProcessSkipMask != PLANTMGR_PROCESS_ALL_TRIS)
        {
            if (iTriProcessSkipMask != (i & PLANTMGR_TRI_SKIP_MASK))
                continue;
        }

        if (pEntry->m_LocTriArray[i])
            continue;

        if (!m_UnusedLocTriListHead)
            continue;

        CVector v[3];
        CVector tv[3];
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        pColData->GetTrianglePoint(v[0], pColTri->m_nIndex1);
        pColData->GetTrianglePoint(v[1], pColTri->m_nIndex2);
        pColData->GetTrianglePoint(v[2], pColTri->m_nIndex3);

        TransformPoints(tv, 3, pEntity->GetMatrix(), v);

        CVector colCenter = (tv[0] + tv[1] + tv[2]) * (1.0f / 3.0f);

        CVector colDistV1 = camPos - tv[0];
        CVector colDistV2 = camPos - tv[1];
        CVector colDistV3 = camPos - tv[2];
        CVector colDistV4 = camPos - colCenter;

        const float colDistSqr1 = colDistV1.MagnitudeSqr();
        const float colDistSqr2 = colDistV2.MagnitudeSqr();
        const float colDistSqr3 = colDistV3.MagnitudeSqr();
        const float colDistSqr4 = colDistV4.MagnitudeSqr();

        const CVector colDistMV12 = (colDistV1 + colDistV2) * 0.5f;
        const CVector colDistMV23 = (colDistV2 + colDistV3) * 0.5f;
        const CVector colDistMV31 = (colDistV3 + colDistV1) * 0.5f;

        const float colDistSqr5 = colDistMV12.MagnitudeSqr();
        const float colDistSqr6 = colDistMV23.MagnitudeSqr();
        const float colDistSqr7 = colDistMV31.MagnitudeSqr();

        if (colDistSqr1 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr2 < PLANTMGR_LOCTRI_RANGE_SQR ||
            colDistSqr3 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr4 < PLANTMGR_LOCTRI_RANGE_SQR ||
            colDistSqr5 < PLANTMGR_LOCTRI_RANGE_SQR || colDistSqr6 < PLANTMGR_LOCTRI_RANGE_SQR ||
            colDistSqr7 < PLANTMGR_LOCTRI_RANGE_SQR)
        {
            bool8 createsPlants = g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType);
            bool8 createsObjects = g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType);

            if (createsPlants || createsObjects)
            {
                CPlantLocTri *pLocTri = m_UnusedLocTriListHead;
                if (pLocTri->Add(tv[0], tv[1], tv[2], pColTri->m_nSurfaceType, pColTri->m_nLighting, createsPlants,
                                 createsObjects))
                {
                    pEntry->m_LocTriArray[i] = pLocTri;

                    if (pLocTri->m_createsObjects)
                    {
                        if (g_procObjMan.ProcessTriangleAdded(pLocTri))
                        {
                            pLocTri->m_createdObjects = true;
                        }
                        else if (!pLocTri->m_createsPlants)
                        {
                            pLocTri->Release();
                            pEntry->m_LocTriArray[i] = NULL;
                        }
                    }
                }
            }
        }
    }
}

bool8 CPlantMgr::_UpdateLocTris(const CVector &camPos, int32 iTriProcessSkipMask)
{
    CPlantColEntEntry *pEntry = m_CloseColEntListHead;

    while (pEntry)
    {
        _ProcessEntryCollisionDataSections(pEntry, camPos, iTriProcessSkipMask);
        pEntry = pEntry->m_pNextEntry;
    }

    return true;
}

bool8 CPlantMgr::DbgRenderLocTris()
{
    return true;
}

bool8 CPlantMgr::DbgRenderCachedEntities(uint32 *pCountAll)
{
    return true;
}

bool8 CPlantMgr::DbgCountLocTrisAndPlants(uint32 groupID, uint32 *pCountLocTris, uint32 *pCountPlants)
{
    return true;
}

bool8 CPlantMgr::DbgCountCachedEntities(uint32 *pCountAll)
{
    return true;
}

CPlantLocTri *CPlantMgr::MoveLocTriToList(CPlantLocTri **ppCurrentList, CPlantLocTri **ppNewList, CPlantLocTri *pTri)
{
    if (!pTri->m_pPrevTri)
    {
        *ppCurrentList = pTri->m_pNextTri;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevTri = NULL;
    }
    else if (!pTri->m_pNextTri)
    {
        pTri->m_pPrevTri->m_pNextTri = NULL;
    }
    else
    {
        pTri->m_pNextTri->m_pPrevTri = pTri->m_pPrevTri;
        pTri->m_pPrevTri->m_pNextTri = pTri->m_pNextTri;
    }

    pTri->m_pNextTri = *ppNewList;
    pTri->m_pPrevTri = NULL;
    *ppNewList = pTri;

    if (pTri->m_pNextTri)
        pTri->m_pNextTri->m_pPrevTri = pTri;

    return pTri;
}

CPlantColEntEntry *CPlantMgr::MoveColEntToList(CPlantColEntEntry **ppCurrentList, CPlantColEntEntry **ppNewList,
                                               CPlantColEntEntry *pEntry)
{
    if (!pEntry->m_pPrevEntry)
    {
        *ppCurrentList = pEntry->m_pNextEntry;
        if (*ppCurrentList)
            (*ppCurrentList)->m_pPrevEntry = NULL;
    }
    else if (!pEntry->m_pNextEntry)
    {
        pEntry->m_pPrevEntry->m_pNextEntry = NULL;
    }
    else
    {
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry->m_pPrevEntry;
        pEntry->m_pPrevEntry->m_pNextEntry = pEntry->m_pNextEntry;
    }

    pEntry->m_pNextEntry = *ppNewList;
    pEntry->m_pPrevEntry = NULL;
    *ppNewList = pEntry;

    if (pEntry->m_pNextEntry)
        pEntry->m_pNextEntry->m_pPrevEntry = pEntry;

    return pEntry;
}

bool8 CPlantMgr::SetPlantFriendlyFlagInAtomicMI(CAtomicModelInfo *pModelInfo)
{
    CColModel *pColModel = &pModelInfo->GetColModel();

    pModelInfo->SetIsPlantFriendly(false);

    CCollisionData *pColData = pColModel->GetCollisionData();
    if (!pColData)
        return false;

    // libGTASA's count, with no local of ours (fmrn, 2026-11-20; was FAKEMATCH #3489's numTris). The zero test is a
    // statement the asm executes (class S1, maintainer 2026-11-20 on #3296; docs/decompiling.md, "Statements the asm
    // shows"): PC tests the count before the loop, and without the test it's 72 bytes off. Mobile's revision has none
    // (libGTASA's row for the for, 1853, is the one Android's text gives without it)
    if (pColData->m_nNoOfTriangles == 0)
        return false;

    const int32 count = pColData->m_nNoOfTriangles;
    for (int32 i = 0; i < count; i++)
    {
        CColTriangle *pColTri = &pColData->m_pTriangleArray[i];

        if (g_surfaceInfos.CreatesPlants(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }

        if (g_surfaceInfos.CreatesObjects(pColTri->m_nSurfaceType))
        {
            pModelInfo->SetIsPlantFriendly(true);
            return true;
        }
    }

    return false;
}

static float _CalcLocTriArea(CPlantLocTri *pLocTri)
{
    const CVector V1 = pLocTri->m_V2 - pLocTri->m_V1;
    const CVector V2 = pLocTri->m_V3 - pLocTri->m_V1;
    const CVector c = CrossProduct(V1, V2);
    const float area2 = c.Magnitude();
    return area2 * 0.5f;
}

CPlantLocTri *CPlantLocTri::Add(const RwV3d &v1, const RwV3d &v2, const RwV3d &v3, uint8 nSurfaceType, uint8 nLighting,
                                bool8 createsPlants, bool8 createsObjects)
{
    m_V1 = v1;
    m_V2 = v2;
    m_V3 = v3;
    m_nSurfaceType = nSurfaceType;
    m_nLighting = nLighting;
    m_createsPlants = createsPlants;
    m_createsObjects = createsObjects;
    m_createdObjects = false;

    const float _1_3 = 1.0f / 3.0f;
    m_Center = CVector(v1) + CVector(v2) + CVector(v3);
    m_Center *= _1_3;

    CVector vecSphRadius = m_Center - m_V1;
    m_SphereRadius = vecSphRadius.Magnitude() * 1.75f;

    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead,
                                    &CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY], this);
        return this;
    }
    else
    {
        CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(nSurfaceType);
        const float triArea = _CalcLocTriArea(this);

        const uint16 maxNumPlants0 = triArea * pSurfProp->m_PlantData[0].m_fDensity;
        const uint16 maxNumPlants1 = triArea * pSurfProp->m_PlantData[1].m_fDensity;
        const uint16 maxNumPlants2 = triArea * pSurfProp->m_PlantData[2].m_fDensity;

        if (maxNumPlants0 + maxNumPlants1 + maxNumPlants2 > 0)
        {
            m_Seed[0] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[1] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
            m_Seed[2] = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

            m_nMaxNumPlants[0] = maxNumPlants0;
            m_nMaxNumPlants[1] = maxNumPlants1;
            m_nMaxNumPlants[2] = maxNumPlants2;

            const uint32 slotID = pSurfProp->m_nPlantSlotID;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead, &CPlantMgr::m_CloseLocTriListHead[slotID],
                                        this);
            return this;
        }

        if (m_createsObjects)
        {
            m_createsPlants = false;
            CPlantMgr::MoveLocTriToList(&CPlantMgr::m_UnusedLocTriListHead,
                                    &CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY], this);
            return this;
        }

        return NULL;
    }
}

void CPlantLocTri::Release()
{
    for (int32 n = 0; n < PLANTSURFPROP_NUM_PLANTS; n++)
        m_nMaxNumPlants[n] = 0;

    if (m_createdObjects)
        g_procObjMan.ProcessTriangleRemoved(this);

    if (m_createsObjects && !m_createsPlants)
    {
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[PLANT_SLOT_OBJECTS_ONLY],
                                    &CPlantMgr::m_UnusedLocTriListHead, this);
        m_nSurfaceType = 0xFE;
    }
    else
    {
        CPlantSurfProp *pSurfProp = CPlantSurfPropMgr::GetSurfProperties(m_nSurfaceType);
        const uint32 slotID = pSurfProp->m_nPlantSlotID;
        CPlantMgr::MoveLocTriToList(&CPlantMgr::m_CloseLocTriListHead[slotID], &CPlantMgr::m_UnusedLocTriListHead,
                                    this);
        m_nSurfaceType = 0xFF;
    }

    m_createsPlants = false;
    m_createsObjects = false;
    m_createdObjects = false;
}

CPlantColEntEntry *CPlantColEntEntry::AddEntry(CEntity *pEntity)
{
    m_pEntity = pEntity;
    REGREF(pEntity, &m_pEntity);

    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (pColData)
    {
        if (pColData->m_nNoOfTriangles > 0)
        {
            const int32 numTris = pColData->m_nNoOfTriangles;
            m_nNumTris = numTris;
            m_LocTriArray = (CPlantLocTri **)CMemoryMgr::Malloc(numTris * sizeof(CPlantLocTri *), 0);

            for (int32 i = 0; i < numTris; i++)
                m_LocTriArray[i] = NULL;

            CPlantMgr::MoveColEntToList(&CPlantMgr::m_UnusedColEntListHead, &CPlantMgr::m_CloseColEntListHead, this);
            return this;
        }
    }

    return NULL;
}

void CPlantColEntEntry::ReleaseEntry()
{
    if (m_LocTriArray)
    {
        for (int32 i = 0; i < m_nNumTris; i++)
        {
            CPlantLocTri *pTri = m_LocTriArray[i];
            if (pTri)
                pTri->Release();
        }

        CMemoryMgr::Free(m_LocTriArray);
        m_LocTriArray = NULL;
        m_nNumTris = 0;
    }

    if (m_pEntity)
    {
        CLEAN_UP_REFERENCE(m_pEntity, &m_pEntity);
        m_pEntity = NULL;
    }

    CPlantMgr::MoveColEntToList(&CPlantMgr::m_CloseColEntListHead, &CPlantMgr::m_UnusedColEntListHead, this);
}
