#include <stdio.h>
#include "ProcObjects.h"
#include "Object.h"
#include "CutsceneObject.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/SurfaceTable.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Pipes/PC_PlantsMgr.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84fd00-84fda0, #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: the rotations' degrees to radians (/ 180.0f *
// PI, where Maths.h's DEGTORAD multiplies first), the 0.95f ground normal below which an object is aligned to the
// slope, a triangle's centre as 0.3333f of its corners, and procobj.dat's name buffers (64)


ProcObjectMan_c g_procObjMan;

ProcSurfaceInfo_c::ProcSurfaceInfo_c()
{
}

ProcSurfaceInfo_c::~ProcSurfaceInfo_c()
{
}

bool8 ProcSurfaceInfo_c::Init(char *surfaceName, char *objName, float spacing, float minDist, int32 minRot,
                              int32 maxRot, float minScale, float maxScale, float minScaleZ, float maxScaleZ,
                              float zOffMin, float zOffMax, bool8 alignObj, bool8 useGrid)
{
    m_surfaceId = g_surfaceInfos.GetSurfaceIdFromName(surfaceName);

    if (!CModelInfo::GetModelInfo(objName, &m_modelIndex))
        return false;

    if (minDist > MAX_PROC_OBJECT_DIST)
        minDist = MAX_PROC_OBJECT_DIST;

    m_spacing = spacing;
    m_density = 1.0f / (spacing * spacing);
    m_minDistSq = minDist * minDist;
    m_minRot = minRot / 180.0f * PI;
    m_maxRot = maxRot / 180.0f * PI;
    m_minScale = minScale;
    m_maxScale = maxScale;
    m_minScaleZ = minScaleZ;
    m_maxScaleZ = maxScaleZ;
    m_zOffMin = zOffMin;
    m_zOffMax = zOffMax;
    m_alignObj = alignObj;
    m_useGrid = useGrid;

    return true;
}

void ProcSurfaceInfo_c::Exit()
{
    EntityItem_c *pEntityItem = (EntityItem_c *)m_entityList.GetHead();

    while (pEntityItem)
    {
        EntityItem_c *pNextEntityItem = (EntityItem_c *)m_entityList.GetNext(pEntityItem);

        m_entityList.RemoveItem(pEntityItem);
        g_procObjMan.ReturnEntityToPool(pEntityItem);

        // A fix of PC's own leak (#4427, GTA_FIXES: the wiki's Fixes page). AddObject counted each dynamic object in
        // CObject::nNoTempObjects, and ProcessTriangleRemoved takes it off again, but this path, run by every load and
        // new game (ShutDownForRestart), deletes them without it. The count never goes back, so after enough loads it
        // reaches MAX_TEMP_OBJECTS for good: no more dynamic procedural objects, flying car parts or beach toys. Here
        // the count goes down as ProcessTriangleRemoved's does
        if (pEntityItem->pData->GetIsTypeObject())
            CObject::nNoTempObjects--;
        pEntityItem->pData->DeleteRwObject();
        CWorld::Remove(pEntityItem->pData);
        delete pEntityItem->pData;
        pEntityItem->pData = NULL;

        pEntityItem = pNextEntityItem;
    }
}

EntityItem_c *ProcSurfaceInfo_c::AddObject(CVector pos, CVector normal, uint8 lighting)
{
    EntityItem_c *pEntityItem = g_procObjMan.GetEntityFromPool();
    if (pEntityItem)
    {
        // Android logs "Cannot create procedural object aligned to surface - no matrices left" here; PC has no call
        if (m_alignObj && normal.z < 0.95f)
        {
            if (g_procObjMan.m_numAllocatedMatrices >= MAX_PROC_ALIGNED_OBJECTS)
                return NULL;
        }

        bool8 isDynamic = CModelInfo::GetModelInfo(m_modelIndex)->IsDynamic();
        if (isDynamic)
        {
            if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS)
                return NULL;

            CPools::GetObjectPool().SetCanDealWithNoMemory(true);
            pEntityItem->pData = new CObject(m_modelIndex, false);
            if (pEntityItem->pData == NULL)
            {
                CPools::GetObjectPool().SetCanDealWithNoMemory(false);
                return NULL;
            }

            ((CObject *)pEntityItem->pData)->ObjectCreatedBy = GAME_OBJECT;
            ((CObject *)pEntityItem->pData)->SetMoveSpeed(0.0f, 0.0f, 0.0f);
            CPools::GetObjectPool().SetCanDealWithNoMemory(false);

            CObject::nNoTempObjects++;
        }
        else
        {
            CPools::GetBuildingPool().SetCanDealWithNoMemory(true);
            pEntityItem->pData = new CBuilding;
            if (pEntityItem->pData == NULL)
            {
                CPools::GetBuildingPool().SetCanDealWithNoMemory(false);
                return NULL;
            }

            pEntityItem->pData->SetModelIndexNoCreate(m_modelIndex);
            CPools::GetBuildingPool().SetCanDealWithNoMemory(false);
        }

        if (g_surfaceInfos.IsWater(m_surfaceId))
            pEntityItem->pData->m_nFlags.bUnderwater = true;

        pEntityItem->pData->m_nFlags.bIsProcObject = true;

        float scale = CGeneral::GetRandomNumberInRange(m_minScale, m_maxScale);
        float scaleZ = CGeneral::GetRandomNumberInRange(m_minScaleZ, m_maxScaleZ);
        float zRot = CGeneral::GetRandomNumberInRange(m_minRot, m_maxRot);
        float zOff = CGeneral::GetRandomNumberInRange(m_zOffMin, m_zOffMax);

        CVector bbMin = CModelInfo::GetBoundingBox(m_modelIndex).GetBoundBoxMin();

        if (m_alignObj && normal.z < 0.95f)
        {
            CMatrix objMat;

            CVector xVec;
            xVec.x = CMaths::Cos(zRot);
            xVec.y = CMaths::Sin(zRot);
            xVec.z = 0.0f;

            CVector yAxis = CrossProduct(normal, xVec);
            yAxis.Normalise();
            CVector xAxis = CrossProduct(yAxis, normal);
            xAxis.Normalise();

            pos = pos + normal * (zOff - bbMin.z);

            objMat.xx = xAxis.x;
            objMat.yx = xAxis.y;
            objMat.zx = xAxis.z;

            objMat.xy = yAxis.x;
            objMat.yy = yAxis.y;
            objMat.zy = yAxis.z;

            objMat.xz = normal.x;
            objMat.yz = normal.y;
            objMat.zz = normal.z;

            objMat.tx = pos.x;
            objMat.ty = pos.y;
            objMat.tz = pos.z;

            pEntityItem->pData->AllocateStaticMatrix();
            pEntityItem->pData->SetMatrix(objMat);

            pEntityItem->m_allocatedMatrix = true;
            g_procObjMan.m_numAllocatedMatrices++;
        }
        else
        {
            pos.z = pos.z - bbMin.z + zOff;

            pEntityItem->pData->SetPosition(pos);
            pEntityItem->pData->SetOrientation(0.0f, 0.0f, zRot);

            pEntityItem->m_allocatedMatrix = false;
        }

        pEntityItem->pData->SetAreaCode(CGame::currArea);
        pEntityItem->pData->SetIsStatic(true);
        pEntityItem->pData->CreateRwObject();
        pEntityItem->pData->UpdateRwMatrix();
        pEntityItem->pData->UpdateRwFrame();

        CWorld::Add(pEntityItem->pData);
        m_entityList.AddItem(pEntityItem);

        if (isDynamic == false)
        {
            if (scale != 1.0f || scaleZ != 1.0f)
            {
                RwMatrix *pRwMatrix = pEntityItem->pData->GetRwMatrix();
                if (pRwMatrix)
                {
                    CMatrix objMat(pEntityItem->pData->GetRwMatrix(), false);
                    objMat.Scale(scale, scale, scaleZ);
                    float zOffset = bbMin.z * scaleZ - bbMin.z;
                    objMat.Translate(0.0f, 0.0f, -zOffset);
                    objMat.UpdateRW();
                    pEntityItem->pData->UpdateRwFrame();
                }
            }
        }

        return pEntityItem;
    }

    return NULL;
}

bool8 ProcSurfaceInfo_c::IsPtInTriangle2D(float x, float y, CVector v1, CVector v2, CVector v3, CVector normal,
                                          float *z)
{
    float dot1 = (v1.x - x) * (v2.y - v1.y) + (v1.y - y) * (v1.x - v2.x);
    float dot2 = (v2.x - x) * (v3.y - v2.y) + (v2.y - y) * (v2.x - v3.x);
    float dot3 = (v3.x - x) * (v1.y - v3.y) + (v3.y - y) * (v3.x - v1.x);

    if (dot1 <= 0.0f && dot2 <= 0.0f && dot3 <= 0.0f)
    {
        // Open-coded, normal first: libGTASA's DWARF has no DotProduct here, and its rows 341-342 are
        // `\t\tfloat d = -(normal.x*v1.x + normal.y*v1.y + normal.z*v1.z);` and `\t\t*z = (-normal.x*x - normal.y*y - d)
        // / normal.z;` column for column (an r15c splice of those two lines into Android's file gives every column)
        float d = -(normal.x * v1.x + normal.y * v1.y + normal.z * v1.z);
        *z = (-normal.x * x - normal.y * y - d) / normal.z;
        return true;
    }

    return false;
}

int32 ProcSurfaceInfo_c::AddObjects(CPlantLocTri *pLocTri)
{
    CVector centre = (pLocTri->m_V1 + pLocTri->m_V2 + pLocTri->m_V3) * 0.3333f;
    float distTriToCamSq = (TheCamera.GetPosition() - centre).MagnitudeSqr();
    if (distTriToCamSq < m_minDistSq)
        return 0;

    CVector p1p2 = pLocTri->m_V2 - pLocTri->m_V1;
    CVector p2p3 = pLocTri->m_V3 - pLocTri->m_V2;
    CVector p1p3 = pLocTri->m_V3 - pLocTri->m_V1;
    CVector normal = CrossProduct(p1p3, p1p2);

    int32 numObjectsAdded = 0;

    if (m_useGrid)
    {
        float minX = MIN(pLocTri->m_V1.x, pLocTri->m_V2.x);
        minX = MIN(minX, pLocTri->m_V3.x);
        float minY = MIN(pLocTri->m_V1.y, pLocTri->m_V2.y);
        minY = MIN(minY, pLocTri->m_V3.y);
        float maxX = MAX(pLocTri->m_V1.x, pLocTri->m_V2.x);
        maxX = MAX(maxX, pLocTri->m_V3.x);
        float maxY = MAX(pLocTri->m_V1.y, pLocTri->m_V2.y);
        maxY = MAX(maxY, pLocTri->m_V3.y);

        int startX = m_spacing * (int)(minX / m_spacing);
        int endX = m_spacing * ((int)(maxX / m_spacing) + 1);
        int startY = m_spacing * (int)(minY / m_spacing);
        int endY = m_spacing * ((int)(maxY / m_spacing) + 1);

        normal.Normalise();

        for (float i = startX; i < endX; i += m_spacing)
        {
            for (float j = startY; j < endY; j += m_spacing)
            {
                float z;
                if (IsPtInTriangle2D(i, j, pLocTri->m_V1, pLocTri->m_V2, pLocTri->m_V3, normal, &z))
                {
                    CVector currPos(i, j, z);
                    EntityItem_c *pEntityItem = AddObject(currPos, normal, pLocTri->m_nLighting);

                    if (pEntityItem)
                    {
                        numObjectsAdded++;
                        pEntityItem->pLocTri = pLocTri;
                    }
                }
            }
        }
    }
    else
    {
        float triArea = normal.Magnitude() * 0.5f;
        float numObjects = triArea * m_density;

        float seedF = (pLocTri->m_V1.x + pLocTri->m_V1.y + pLocTri->m_V1.z) +
                      (pLocTri->m_V2.x + pLocTri->m_V2.y + pLocTri->m_V2.z) +
                      (pLocTri->m_V3.x + pLocTri->m_V3.y + pLocTri->m_V3.z) + m_modelIndex;
        // the ports (#4660): a negative sum (most of the map's coordinates are) wraps as cl's __ftol2 makes it, where
        // arm64 would make it 0
        uint32 seed = (uint32)(Int64)seedF;
        int32 storedSeed = CGeneral::GetRandomNumber();
        CGeneral::SetRandomSeed(seed);

        while (numObjects > 0.0f)
        {
            float chance = 1.0f;
            if (numObjects < 1.0f)
                chance = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

            if (chance < numObjects)
            {
                float rand1 = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
                float rand2 = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);

                CVector pos = pLocTri->m_V1 + rand1 * p1p2 + (rand1 * rand2) * p2p3;

                normal.Normalise();
                EntityItem_c *pEntityItem = AddObject(pos, normal, pLocTri->m_nLighting);

                if (pEntityItem)
                {
                    numObjectsAdded++;
                    pEntityItem->pLocTri = pLocTri;
                }
            }

            numObjects -= 1.0f;
        }

        CGeneral::SetRandomSeed(storedSeed);
    }

    return numObjectsAdded;
}

ProcObjectMan_c::ProcObjectMan_c()
{
}

ProcObjectMan_c::~ProcObjectMan_c()
{
}

bool8 ProcObjectMan_c::Init()
{
    for (int32 i = 0; i < MAX_PROC_ENTITY_ITEMS; i++)
        m_entityPool.AddItem(&m_entityItems[i]);

    m_numProcSurfaceInfos = 0;
    LoadDataFile();

    m_numAllocatedMatrices = 0;

    return true;
}

void ProcObjectMan_c::Exit()
{
    for (int32 i = 0; i < m_numProcSurfaceInfos; i++)
        m_procSurfaceInfos[i].Exit();

    m_entityPool.RemoveAll();
}

void ProcObjectMan_c::Update()
{
}

bool8 ProcObjectMan_c::ProcessTriangleAdded(CPlantLocTri *pLocTri)
{
    int32 numObjectsAdded = 0;

    for (int32 i = 0; i < m_numProcSurfaceInfos; i++)
    {
        if (m_procSurfaceInfos[i].m_surfaceId == pLocTri->m_nSurfaceType)
            numObjectsAdded += m_procSurfaceInfos[i].AddObjects(pLocTri);
    }

    return numObjectsAdded;
}

void ProcObjectMan_c::ProcessTriangleRemoved(CPlantLocTri *pLocTri)
{
    for (int32 i = 0; i < m_numProcSurfaceInfos; i++)
    {
        if (m_procSurfaceInfos[i].m_surfaceId == pLocTri->m_nSurfaceType)
        {
            EntityItem_c *pEntityItem = (EntityItem_c *)m_procSurfaceInfos[i].m_entityList.GetHead();

            while (pEntityItem)
            {
                EntityItem_c *pNextEntityItem = (EntityItem_c *)m_procSurfaceInfos[i].m_entityList.GetNext(pEntityItem);

                if (pEntityItem->pLocTri == pLocTri)
                {
                    if (pEntityItem->pData->GetIsTypeObject())
                        CObject::nNoTempObjects--;

                    m_procSurfaceInfos[i].m_entityList.RemoveItem(pEntityItem);
                    g_procObjMan.ReturnEntityToPool(pEntityItem);

                    pEntityItem->pData->DeleteRwObject();
                    CWorld::Remove(pEntityItem->pData);
                    delete pEntityItem->pData;
                    pEntityItem->pData = NULL;

                    if (pEntityItem->m_allocatedMatrix)
                    {
                        m_numAllocatedMatrices--;
                        pEntityItem->m_allocatedMatrix = false;
                    }
                }

                pEntityItem = pNextEntityItem;
            }
        }
    }
}

EntityItem_c *ProcObjectMan_c::GetEntityFromPool()
{
    return (EntityItem_c *)m_entityPool.RemoveHead();
}

void ProcObjectMan_c::ReturnEntityToPool(EntityItem_c *objItem)
{
    m_entityPool.AddItem(objItem);
}

void ProcObjectMan_c::LoadDataFile()
{
    s_native fileId = CFileMgr::OpenFile("data\\procobj.dat", "r");

    char *pLine;
    while ((pLine = CFileLoader::LoadLine(fileId)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        char surfaceName[64];
        char objName[64];
        float spacing, minDist;
        int32 minRot, maxRot;
        float minScale, maxScale;
        float minScaleZ, maxScaleZ;
        float zOffMin, zOffMax;
        int32 alignObj, useGrid;

        sscanf(pLine, "%63s %63s %f %f %d %d %f %f %f %f %f %f %d %d", surfaceName, objName, &spacing, &minDist,
               &minRot, &maxRot, &minScale, &maxScale, &minScaleZ, &maxScaleZ, &zOffMin, &zOffMax, &alignObj, &useGrid);

        m_procSurfaceInfos[m_numProcSurfaceInfos].Init(surfaceName, objName, spacing, minDist, minRot, maxRot, minScale,
                                                       maxScale, minScaleZ, maxScaleZ, zOffMin, zOffMax, alignObj,
                                                       useGrid);
        m_numProcSurfaceInfos++;
    }

    CFileMgr::CloseFile(fileId);
}
