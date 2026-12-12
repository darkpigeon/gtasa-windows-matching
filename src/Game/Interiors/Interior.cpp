#include "Interior.h"
#include "FurnitureManager.h"
#include "InteriorGroup.h"
#include "InteriorManager.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Control/entryexits.h"
#include "../Control/pickups.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/2DEffect.h"
#include "../Weapons/WeaponInfo.h"
#include <rwcore.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84f380-84f420, #383)
#include "../Vehicles/handlingMgr.h"

#include "../Peds/PedGeometryAnalyser.h"

// PlaceFurniture, PlaceObject and GetTileCentre write a tile's offset from the box's centre out as
// `(-m_box->m_width * 0.5f) + x`, not as a macro: libGTASA has the neg, the member, the product and the sums on
// columns of their own, and an r15c splice of this text gives GetTileCentre's columns exactly (1812-1814) and
// PlaceObject's and PlaceFurniture's with their `*`s aligned (1124-1126, 810-818: two spaces after m_width and
// m_depth). Without the bracket cl makes x - width * 0.5f of it (#759)

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Interior.cpp has 20 of their 20 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: m_exitPts' eight points by index (the door's and inside points' links, set
// one by one), directions and walls 0 to 3, the placement loops' try limits (100, 20) and a held object's
// effectively endless life

Interior_c::Interior_c()
{
}

Interior_c::~Interior_c()
{
}

int32 Interior_c::Init(RwV3d *pos)
{
    CalcMatrix(pos);

    ResetTiles();

    CMatrix entityMat(m_pInteriorGroup->GetEntity()->GetMatrix());
    if (m_box->m_type != IT_TESTROOM)
    {
        if (g_interiorMan.m_pEntryExit)
        {
            uint32 intSeed = (int32)entityMat.GetTranslate().x * (int32)entityMat.GetTranslate().y *
                                 (int32)entityMat.GetTranslate().z +
                             (int32)g_interiorMan.m_pEntryExit->rect.left *
                                 (int32)g_interiorMan.m_pEntryExit->rect.bottom *
                                 (int32)g_interiorMan.m_pEntryExit->pz +
                             m_box->m_seed;
            CGeneral::SetRandomSeed(intSeed);
        }
        else
        {
            // the ports (#4660): cl converts a float to an unsigned through __ftol2's 64-bit integer, so a negative seed
            // (a position's product) wraps; clang leaves it undefined, and arm64 makes every negative one 0
            CGeneral::SetRandomSeed((uint32)(Int64)(entityMat.GetTranslate().x * entityMat.GetTranslate().y *
                                                        entityMat.GetTranslate().z +
                                                    m_box->m_seed));
        }
    }

    m_numGotoPts = 0;
    m_numInteriorInfos = 0;

    Furnish();

    CalcExitPts();

    if (!g_interiorMan.HasInteriorHadStealDataSetup(this))
    {
        if (g_interiorMan.m_numStealInfosIds < MAX_STEAL_INFO_SETUP_IDS)
        {
            g_interiorMan.m_stealInfoSetupIds[g_interiorMan.m_numStealInfosIds] = m_id;
            g_interiorMan.m_numStealInfosIds++;
        }
    }

    if (m_box->m_type == IT_LOUNGE || m_box->m_type == IT_BEDROOM)
        AddPickups();

    return true;
}

void Interior_c::Exit()
{
    CVector center(m_mat.pos);
    CPickups::RemovePickUpsInArea(center.x - 50.0f, center.x + 50.0f, center.y - 50.0f, center.y + 50.0f,
                                  center.z - 50.0f, center.z + 50.0f);

    Unfurnish();
}

FurnitureEntity_c *Interior_c::GetFurnitureEntity(CEntity *pEntity)
{
    FurnitureEntity_c *pFurnEntity = (FurnitureEntity_c *)m_furnitureEntityList.GetHead();

    while (pFurnEntity)
    {
        if (pFurnEntity->m_pData == pEntity)
            return pFurnEntity;

        pFurnEntity = (FurnitureEntity_c *)m_furnitureEntityList.GetNext(pFurnEntity);
    }

    return NULL;
}

bool8 Interior_c::GetBoundingBox(FurnitureEntity_c *pFurnitureEntity, CVector *pCorner)
{
    if (m_box->m_type == IT_SHOP || m_box->m_type == IT_OFFICE || m_box->m_type == IT_OFFLICENSE)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3489).
        // tileX and tileY aren't in libGTASA's DWARF; Android starts minX/minY/maxX/maxY from
        // m_tileX/m_tileY and passes minX, minY (229 bytes differ)
        int32 tileX = pFurnitureEntity->m_tileX;
        int32 tileY = pFurnitureEntity->m_tileY;

        int32 tileInfo[MAX_INTERIOR_TILES][MAX_INTERIOR_TILES];
        for (int32 i = 0; i < MAX_INTERIOR_TILES; i++)
        {
            for (int32 j = 0; j < MAX_INTERIOR_TILES; j++)
                tileInfo[i][j] = 0;
        }

        tileInfo[tileX][tileY] = 1;

        int32 minX = tileX;
        int32 maxX = tileX;
        int32 minY = tileY;
        int32 maxY = tileY;
        FindBoundingBox(tileX, tileY, &minX, &maxX, &minY, &maxY, &tileInfo[0][0]);

        const float fTolerance = CPedGeometryAnalyser::ms_fPedNominalRadius;
        GetTileCentre(minX - 0.5f - fTolerance, maxY + 0.5f + fTolerance, (RwV3d *)&pCorner[0]);
        GetTileCentre(minX - 0.5f - fTolerance, minY - 0.5f - fTolerance, (RwV3d *)&pCorner[1]);
        GetTileCentre(maxX + 0.5f + fTolerance, minY - 0.5f - fTolerance, (RwV3d *)&pCorner[2]);
        GetTileCentre(maxX + 0.5f + fTolerance, maxY + 0.5f + fTolerance, (RwV3d *)&pCorner[3]);

        return true;
    }

    return false;
}

// Equivalent: right but for its inlined GetTileStatus, which has [edi + edx + 0x68] where the original has the two registers swapped.
void Interior_c::FindBoundingBox(int32 x, int32 y, int32 *minX, int32 *maxX, int32 *minY, int32 *maxY, int32 *tileInfo)
{
    if (x > 0 && GetTileStatus(x - 1, y) == TILE_FURNITURE && tileInfo[(x - 1) * MAX_INTERIOR_TILES + y] == 0)
    {
        tileInfo[(x - 1) * MAX_INTERIOR_TILES + y] = 1;
        if (x - 1 < *minX)
            *minX = x - 1;
        FindBoundingBox(x - 1, y, minX, maxX, minY, maxY, tileInfo);
    }

    if (y < MAX_INTERIOR_TILES - 1 && GetTileStatus(x, y + 1) == TILE_FURNITURE &&
        tileInfo[x * MAX_INTERIOR_TILES + y + 1] == 0)
    {
        tileInfo[x * MAX_INTERIOR_TILES + y + 1] = 1;
        if (y + 1 > *maxY)
            *maxY = y + 1;
        FindBoundingBox(x, y + 1, minX, maxX, minY, maxY, tileInfo);
    }

    if (x < MAX_INTERIOR_TILES - 1 && GetTileStatus(x + 1, y) == TILE_FURNITURE &&
        tileInfo[(x + 1) * MAX_INTERIOR_TILES + y] == 0)
    {
        tileInfo[(x + 1) * MAX_INTERIOR_TILES + y] = 1;
        if (x + 1 > *maxX)
            *maxX = x + 1;
        FindBoundingBox(x + 1, y, minX, maxX, minY, maxY, tileInfo);
    }

    if (y > 0 && GetTileStatus(x, y - 1) == TILE_FURNITURE && tileInfo[x * MAX_INTERIOR_TILES + y - 1] == 0)
    {
        tileInfo[x * MAX_INTERIOR_TILES + y - 1] = 1;
        if (y - 1 < *minY)
            *minY = y - 1;
        FindBoundingBox(x, y - 1, minX, maxX, minY, maxY, tileInfo);
    }
}

bool8 Interior_c::IsPtInside(RwV3d *pos, float widthBias, float depthBias, float heightBias)
{
    RwV3d vec;
    RwV3dSub(&vec, pos, &m_mat.pos);

    float dotWidth = CMaths::Abs(RwV3dDotProduct(&vec, &m_mat.right));
    float dotDepth = CMaths::Abs(RwV3dDotProduct(&vec, &m_mat.up));
    float dotHeight = CMaths::Abs(RwV3dDotProduct(&vec, &m_mat.at));

    if (dotWidth > m_box->m_width * 0.5f + widthBias || dotDepth > m_box->m_depth * 0.5f + depthBias ||
        dotHeight > m_box->m_height * 0.5f + heightBias)
        return false;

    return true;
}

void Interior_c::CalcMatrix(RwV3d *pos)
{
    RwV3d rotAxis = {0.0f, 0.0f, 1.0f};

    RwMatrixSetIdentityMacro(&m_mat);
    RwMatrixRotate(&m_mat, &rotAxis, m_box->m_rot, rwCOMBINEREPLACE);
    RwMatrixTranslate(&m_mat, pos, rwCOMBINEPOSTCONCAT);

    // RV (#3296): libGTASA copies m_mat into a TempMatrix first (DWARF 346, Android's text) and multiplies the copy;
    // PC passes m_mat as both matrices and has no copy (with TempMatrix, 169 bytes differ: mac)
    RwMatrixMultiply(&m_mat, &m_mat, m_pInteriorGroup->GetEntity()->GetRwMatrix());
}

void Interior_c::CalcExitPts()
{
    RwV3d internalPos;

    if (m_box->m_door > -1)
    {
        float doorTileX = m_box->m_door - 0.5f;

        if (m_numGotoPts > 2)
        {
            int32 i;
            for (i = 0; i < m_numGotoPts; i += 2)
            {
                if (doorTileX < m_gotoPts[i].tileX)
                    break;
            }

            if (i == 0)
            {
                m_exitPts[0].link1 = 0;
                m_exitPts[0].link2 = -1;
            }
            else if (i == m_numGotoPts)
            {
                m_exitPts[0].link1 = m_numGotoPts - 2;
                m_exitPts[0].link2 = -1;
            }
            else
            {
                m_exitPts[0].link1 = i;
                m_exitPts[0].link2 = i - 2;
            }

            GetTileCentre(doorTileX, m_gotoPts[0].tileY - 0.25f, &internalPos);
        }
        else
        {
            m_exitPts[0].link1 = -1;
            m_exitPts[0].link2 = -1;

            GetTileCentre(doorTileX, 0.0f, &internalPos);
        }

        m_exitPts[0].pos.x = internalPos.x;
        m_exitPts[0].pos.y = internalPos.y;
        m_exitPts[0].pos.z = internalPos.z;

        RwV3d doorPos;
        GetTileCentre(doorTileX, -0.25f, &doorPos);
        m_exitPts[1].pos.x = doorPos.x;
        m_exitPts[1].pos.y = doorPos.y;
        m_exitPts[1].pos.z = doorPos.z;
    }

    if (m_box->m_lDoorStart > -1)
    {
        float doorTileY = (m_box->m_lDoorEnd - m_box->m_lDoorStart) * 0.5f + m_box->m_lDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            if (doorTileY < m_gotoPts[0].tileY)
            {
                m_exitPts[2].link1 = 0;
                m_exitPts[2].link2 = -1;
            }
            else if (doorTileY > m_gotoPts[1].tileY)
            {
                m_exitPts[2].link1 = 1;
                m_exitPts[2].link2 = -1;
            }
            else
            {
                m_exitPts[2].link1 = 0;
                m_exitPts[2].link2 = 1;
            }

            GetTileCentre(m_gotoPts[0].tileX - 0.25f, doorTileY, &internalPos);
        }
        else
        {
            m_exitPts[2].link1 = -1;
            m_exitPts[2].link2 = -1;

            GetTileCentre(0.0f, doorTileY, &internalPos);
        }

        m_exitPts[2].pos.x = internalPos.x;
        m_exitPts[2].pos.y = internalPos.y;
        m_exitPts[2].pos.z = internalPos.z;

        RwV3d doorPos;
        GetTileCentre(-0.25f, doorTileY, &doorPos);
        m_exitPts[3].pos.x = doorPos.x;
        m_exitPts[3].pos.y = doorPos.y;
        m_exitPts[3].pos.z = doorPos.z;
    }

    if (m_box->m_tDoorStart > -1)
    {
        float doorTileX = (m_box->m_tDoorEnd - m_box->m_tDoorStart) * 0.5f + m_box->m_tDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            int32 i;
            for (i = 1; i < m_numGotoPts; i += 2)
            {
                if (doorTileX < m_gotoPts[i].tileX)
                    break;
            }

            // i starts at 1, so this never happens, but the original has it (with 1 where Android's copy has 0), and
            // without it cl keeps -1 in a register for the whole function
            if (i == 0)
            {
                m_exitPts[4].link1 = 1;
                m_exitPts[4].link2 = -1;
            }
            else if (i == m_numGotoPts)
            {
                m_exitPts[4].link1 = m_numGotoPts - 1;
                m_exitPts[4].link2 = -1;
            }
            else
            {
                m_exitPts[4].link1 = i;
                m_exitPts[4].link2 = i - 2;
            }

            GetTileCentre(doorTileX, m_gotoPts[1].tileY + 0.25f, &internalPos);
        }
        else
        {
            m_exitPts[4].link1 = -1;
            m_exitPts[4].link2 = -1;

            GetTileCentre(doorTileX, m_box->m_depth - 1, &internalPos);
        }

        m_exitPts[4].pos.x = internalPos.x;
        m_exitPts[4].pos.y = internalPos.y;
        m_exitPts[4].pos.z = internalPos.z;

        RwV3d doorPos;
        GetTileCentre(doorTileX, m_box->m_depth - 1 + 0.25f, &doorPos);
        m_exitPts[5].pos.x = doorPos.x;
        m_exitPts[5].pos.y = doorPos.y;
        m_exitPts[5].pos.z = doorPos.z;
    }

    if (m_box->m_rDoorStart > -1)
    {
        float doorTileY = (m_box->m_rDoorEnd - m_box->m_rDoorStart) * 0.5f + m_box->m_rDoorStart - 0.5f;

        if (m_numGotoPts > 2)
        {
            if (doorTileY < m_gotoPts[m_numGotoPts - 2].tileY)
            {
                m_exitPts[6].link1 = m_numGotoPts - 2;
                m_exitPts[6].link2 = -1;
            }
            else if (doorTileY > m_gotoPts[m_numGotoPts - 1].tileY)
            {
                m_exitPts[6].link1 = m_numGotoPts - 1;
                m_exitPts[6].link2 = -1;
            }
            else
            {
                m_exitPts[6].link1 = m_numGotoPts - 1;
                m_exitPts[6].link2 = m_numGotoPts - 2;
            }

            GetTileCentre(m_gotoPts[m_numGotoPts - 2].tileX + 0.25f, doorTileY, &internalPos);
        }
        else
        {
            m_exitPts[6].link1 = -1;
            m_exitPts[6].link2 = -1;

            GetTileCentre(m_box->m_width - 1, doorTileY, &internalPos);
        }

        m_exitPts[6].pos.x = internalPos.x;
        m_exitPts[6].pos.y = internalPos.y;
        m_exitPts[6].pos.z = internalPos.z;

        RwV3d doorPos;
        GetTileCentre(m_box->m_width - 1 + 0.25f, doorTileY, &doorPos);
        m_exitPts[7].pos.x = doorPos.x;
        m_exitPts[7].pos.y = doorPos.y;
        m_exitPts[7].pos.z = doorPos.z;
    }
}

bool8 Interior_c::IsVisible()
{
    CVector camPos = TheCamera.GetPosition();

    if (IsPtInside((RwV3d *)&camPos, 5.0f, 5.0f, 0.0f))
        return true;

    if (m_box->m_door > 0)
    {
        CVector vec = camPos - CVector(m_doorPos);
        vec.z = 0.0f;
        if (vec.MagnitudeSqr() < 100.0f)
            return true;
    }

    return false;
}

void Interior_c::Furnish()
{
    int32 interiorType = m_box->m_type;

    if (interiorType == IT_SHOP)
        FurnishShop(IT_SHOP);
    else if (interiorType == IT_OFFICE)
        FurnishOffice();
    else if (interiorType == IT_LOUNGE)
        FurnishLounge();
    else if (interiorType == IT_BEDROOM)
        FurnishBedroom();
    else if (interiorType == IT_KITCHEN)
        FurnishKitchen();
}

void Interior_c::Unfurnish()
{
    FurnitureEntity_c *pFurnEntity = (FurnitureEntity_c *)m_furnitureEntityList.GetHead();

    while (pFurnEntity)
    {
        FurnitureEntity_c *pFurnEntityNext = (FurnitureEntity_c *)m_furnitureEntityList.GetNext(pFurnEntity);

        bool8 deleteFromWorld = true;
        CPed *pPlayerPed = FindPlayerPed();
        if (pPlayerPed)
        {
            CEntity *pHoldEntity = pPlayerPed->GetEntityThatThisPedIsHolding();
            if (pHoldEntity && pHoldEntity == pFurnEntity->m_pData && pHoldEntity->GetIsTypeObject())
            {
                if (((CObject *)pHoldEntity)->m_nObjectFlags.bIsStealable)
                {
                    CObject::nNoTempObjects++;
                    ((CObject *)pHoldEntity)->ObjectCreatedBy = TEMP_OBJECT;
                    ((CObject *)pHoldEntity)->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 99999999;
                    deleteFromWorld = false;
                }
            }
        }

        if (deleteFromWorld)
        {
            CWorld::Remove(pFurnEntity->m_pData);
            delete pFurnEntity->m_pData;
        }

        pFurnEntity->m_pData = NULL;

        m_furnitureEntityList.RemoveItem(pFurnEntity);
        g_furnitureMan.m_furnitureEntityPool.AddItem(pFurnEntity);

        pFurnEntity = pFurnEntityNext;
    }
}

// The parentheses round trans's arguments give the try-level stores of rotMat's CMatrix temporaries the original's
// order
CEntity *Interior_c::PlaceFurniture(Furniture_c *pFurn, int32 x, int32 y, float z, int32 heightInfo, int32 dir,
                                    int32 *w, int32 *d, bool8 force)
{
    if (g_furnitureMan.m_furnitureEntityPool.GetNumItems() > 0)
    {
        int32 objWidth, objDepth;

        if (dir == 1 || dir == 3)
        {
            objWidth = pFurn->m_depth;
            objDepth = pFurn->m_width;
        }
        else
        {
            objWidth = pFurn->m_width;
            objDepth = pFurn->m_depth;
        }

        if (heightInfo != 1 || force || CheckTilesEmpty(x, y, objWidth, objDepth, pFurn->m_onWindowTile))
        {
            CMatrix rotMat;
            if (pFurn->m_maxAngle > 0)
            {
                CVector trans((0.5f - pFurn->m_width * 0.5f), (0.5f - pFurn->m_depth * 0.5f), 0.0f);
                CMatrix rotMat1, rotMat2, rotMat3;
                rotMat1.SetUnity();
                rotMat1.SetTranslate(trans);

                rotMat2.SetUnity();
                float angle = CGeneral::GetRandomNumberInRange(-pFurn->m_maxAngle, pFurn->m_maxAngle);
                rotMat2.RotateZ(angle * 0.017453292f);

                rotMat3.SetUnity();
                rotMat3.SetTranslate(-trans);

                rotMat = rotMat3 * rotMat2 * rotMat1;
            }
            else
            {
                rotMat.SetUnity();
            }

            CMatrix entityMat(&m_mat, false);
            CMatrix objMat, finalMat;
            objMat.SetUnity();
            objMat.RotateZ(dir * PI * 0.5f);

            int32 xOff = 0;
            int32 yOff = 0;
            if (dir == 1)
            {
                xOff = objWidth - 1;
            }
            else if (dir == 2)
            {
                xOff = objWidth - 1;
                yOff = objDepth - 1;
            }
            else if (dir == 3)
            {
                yOff = objDepth - 1;
            }

            if (heightInfo == 1 || heightInfo == 2)
            {
                objMat.Translate((-m_box->m_width  * 0.5f) + x + xOff + 0.5f,
                                 (-m_box->m_depth  * 0.5f) + y + yOff + 0.5f,
                                 (-m_box->m_height * 0.5f) + z);
            }
            else if (heightInfo == 0)
            {
                objMat.Translate((-m_box->m_width  * 0.5f) + x + xOff + 0.5f,
                                 (-m_box->m_depth  * 0.5f) + y + yOff + 0.5f,
                                 m_box->m_height * 0.5f - z);
            }

            finalMat = entityMat * objMat * rotMat;

            FurnitureEntity_c *pFurnEntity = (FurnitureEntity_c *)g_furnitureMan.m_furnitureEntityPool.RemoveHead();

            if (pFurnEntity)
            {
                pFurnEntity->m_pData = new CBuilding();
                pFurnEntity->m_pData->SetModelIndexNoCreate(pFurn->m_modelIndex);
                pFurnEntity->m_pData->SetMatrix(finalMat);
                pFurnEntity->m_pData->SetAreaCode(m_areaCode);
                pFurnEntity->m_pData->m_nFlags.bDontCastShadowsOn = true;
                pFurnEntity->m_pData->m_nFlags.bIsTempBuilding = true;
                CWorld::Add(pFurnEntity->m_pData);
                pFurnEntity->m_tileX = x;
                pFurnEntity->m_tileY = y;

                m_furnitureEntityList.AddItem(pFurnEntity);

                if (heightInfo == 1)
                {
                    if (pFurn->m_isTall)
                        SetTilesStatus(x, y, objWidth, objDepth, TILE_TALL_FURNITURE, true);
                    else
                        SetTilesStatus(x, y, objWidth, objDepth, TILE_FURNITURE, true);
                }

                *w = objWidth;
                *d = objDepth;

                return pFurnEntity->m_pData;
            }
        }
    }

    *w = 0;
    *d = 0;

    return NULL;
}

CEntity *Interior_c::PlaceFurnitureOnWall(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo,
                                          int32 wallId, int32 pos, int32 offset, int32 *retWallId, int32 *retPos,
                                          int32 *x, int32 *y, int32 *w, int32 *d)
{
    Furniture_c *pFurn = g_furnitureMan.GetFurniture(interior, subGroup, type, m_box->m_status);
    int32 wallIdOrig = wallId;
    int32 posOrig = pos;
    int32 countLimit = 100;
    int32 xPos, yPos;

    if (wallIdOrig != -1 && posOrig != -1)
        countLimit = 1;

    if (pFurn)
    {
        int32 count;
        count = 0;
        while (count < countLimit)
        {
            CEntity *pEntity;

            if (wallIdOrig == -1)
                wallId = CGeneral::GetRandomNumberInRange(0, 4);

            if (wallId == 1 || wallId == 3)
            {
                if (posOrig == -1)
                    pos = CGeneral::GetRandomNumberInRange(0, m_box->m_depth - pFurn->m_width);

                if (wallId == 1)
                {
                    xPos = offset;
                    yPos = pos;
                }
                else
                {
                    xPos = m_box->m_width - offset - pFurn->m_depth;
                    yPos = pos;
                }
            }
            else
            {
                if (posOrig == -1)
                    pos = CGeneral::GetRandomNumberInRange(0, m_box->m_width - pFurn->m_width);

                if (wallId == 2)
                {
                    xPos = pos;
                    yPos = offset;
                }
                else
                {
                    xPos = pos;
                    yPos = m_box->m_depth - offset - pFurn->m_depth;
                }
            }

            int32 wRet, dRet;
            pEntity = PlaceFurniture(pFurn, xPos, yPos, z, heightInfo, wallId, &wRet, &dRet, false);

            if (pEntity)
            {
                if (retWallId)
                    *retWallId = wallId;

                if (retPos)
                    *retPos = pos;

                if (x)
                    *x = xPos;

                if (y)
                    *y = yPos;

                if (w)
                    *w = wRet;

                if (d)
                    *d = dRet;

                return pEntity;
            }
            count++;
        }
    }

    return NULL;
}

CEntity *Interior_c::PlaceFurnitureInCorner(int32 interior, int32 subGroup, int32 type, float z, int32 heightInfo,
                                            int32 wallId, int32 offset, int32 *retWallId, int32 *x, int32 *y, int32 *w,
                                            int32 *d)
{
    Furniture_c *pFurn = g_furnitureMan.GetFurniture(interior, subGroup, type, m_box->m_status);
    int32 wallIdOrig = wallId;
    int32 countLimit = 20;

    if (wallIdOrig != -1)
        countLimit = 1;

    if (pFurn)
    {
        int32 wRet, dRet;
        int32 count;
        count = 0;
        while (count < countLimit)
        {
            CEntity *pEntity;

            if (wallIdOrig == -1)
                wallId = CGeneral::GetRandomNumberInRange(0, 4);

            int32 xPos, yPos;
            if (wallId == 1)
            {
                xPos = offset;
                yPos = 0;
            }
            else if (wallId == 3)
            {
                xPos = m_box->m_width - offset - pFurn->m_depth;
                yPos = m_box->m_depth - pFurn->m_width;
            }
            else if (wallId == 2)
            {
                xPos = m_box->m_width - pFurn->m_width;
                yPos = offset;
            }
            else if (wallId == 0)
            {
                xPos = 0;
                yPos = m_box->m_depth - offset - pFurn->m_depth;
            }

            pEntity = PlaceFurniture(pFurn, xPos, yPos, z, heightInfo, wallId, &wRet, &dRet, false);

            if (pEntity)
            {
                if (retWallId)
                    *retWallId = wallId;

                if (x)
                    *x = xPos;

                if (y)
                    *y = yPos;

                if (w)
                    *w = wRet;

                if (d)
                    *d = dRet;

                return pEntity;
            }
            count++;
        }
    }

    return NULL;
}

CEntity *Interior_c::PlaceObject(bool8 isStealable, Furniture_c *pFurn, float x, float y, float z, float rot)
{
    CColModel &colModel = CModelInfo::GetColModel(pFurn->m_modelIndex);
    CVector bbMin = colModel.GetBoundBox().m_vecMin;
    CVector bbMax = colModel.GetBoundBox().m_vecMax;

    CVector pos;
    pos.x = (-m_box->m_width  * 0.5f) + x;
    pos.y = (-m_box->m_depth  * 0.5f) + y;
    pos.z = (-m_box->m_height * 0.5f) + z - bbMin.z;

    if (g_furnitureMan.m_furnitureEntityPool.GetNumItems() > 0)
    {
        CMatrix entityMat(&m_mat, false);
        CMatrix objMat, finalMat;
        objMat.SetUnity();
        objMat.RotateZ(rot * PI / 180.0f);
        objMat.Translate(pos.x, pos.y, pos.z);
        finalMat = entityMat * objMat;

        FurnitureEntity_c *pFurnEntity = (FurnitureEntity_c *)g_furnitureMan.m_furnitureEntityPool.RemoveHead();

        if (pFurnEntity)
        {
            pFurnEntity->m_pData = new CObject(pFurn->m_modelIndex, false);
            pFurnEntity->m_pData->SetMatrix(finalMat);
            pFurnEntity->m_pData->SetAreaCode(m_areaCode);
            pFurnEntity->m_pData->m_nFlags.bDontCastShadowsOn = true;
            ((CObject *)pFurnEntity->m_pData)->ObjectCreatedBy = GAME_OBJECT;
            pFurnEntity->m_pData->SetIsStatic(true);
            CWorld::Add(pFurnEntity->m_pData);
            pFurnEntity->m_tileX = x;
            pFurnEntity->m_tileY = y;

            m_furnitureEntityList.AddItem(pFurnEntity);

            if (isStealable)
            {
                ((CObject *)pFurnEntity->m_pData)->m_nObjectFlags.bIsStealable = true;

                bool8 stealDataSetup = g_interiorMan.HasInteriorHadStealDataSetup(this);

                if (stealDataSetup)
                {
                    int32 id = g_interiorMan.FindStealableObjectId(m_id, pFurn->m_modelIndex, pos);

                    if (id >= 0 && g_interiorMan.m_stealableInfos[id].isStolen)
                    {
                        CWorld::Remove(pFurnEntity->m_pData);
                        delete pFurnEntity->m_pData;
                        pFurnEntity->m_pData = NULL;
                        m_furnitureEntityList.RemoveItem(pFurnEntity);
                        g_furnitureMan.m_furnitureEntityPool.AddItem(pFurnEntity);
                        return NULL;
                    }
                }

                // A fix of PC's own overflow (#4427, soakD; GTA_FIXES: the wiki's Fixes page): the list only empties when
                // the player goes through an entry exit to somewhere else, so interiors furnished in between add to it
                // with no limit, and a 33rd entry overwrites m_pEntryExit, which Init reads. Past the end an object is
                // left out, as one in no list is (Init's list of furnished interiors beside it already has this check)
                if (!stealDataSetup && g_interiorMan.m_numStealableObjects < MAX_STEALABLE_INFOS)
                {
                    g_interiorMan.m_stealableInfos[g_interiorMan.m_numStealableObjects].pEntity = pFurnEntity->m_pData;
                    g_interiorMan.m_stealableInfos[g_interiorMan.m_numStealableObjects].modelIndex =
                        pFurn->m_modelIndex;
                    g_interiorMan.m_stealableInfos[g_interiorMan.m_numStealableObjects].interiorId = m_id;
                    g_interiorMan.m_stealableInfos[g_interiorMan.m_numStealableObjects].pos = pos;
                    g_interiorMan.m_stealableInfos[g_interiorMan.m_numStealableObjects].isStolen = false;
                    g_interiorMan.m_numStealableObjects++;
                }
                else
                {
                    int32 id = g_interiorMan.FindStealableObjectId(m_id, pFurn->m_modelIndex, pos);

                    if (id >= 0)
                        g_interiorMan.m_stealableInfos[id].pEntity = pFurnEntity->m_pData;
                }
            }

            return pFurnEntity->m_pData;
        }
    }

    return NULL;
}

void Interior_c::ResetTiles()
{
    for (int32 i = 0; i < MAX_INTERIOR_TILES; i++)
    {
        for (int32 j = 0; j < MAX_INTERIOR_TILES; j++)
        {
            m_tiles[i][j] = TILE_EMPTY;
        }
    }

    if (m_box->m_lDoorStart != -1)
    {
        if (m_box->m_lDoorEnd - m_box->m_lDoorStart > 0)
            SetTilesStatus(0, m_box->m_lDoorStart, 1, m_box->m_lDoorEnd - m_box->m_lDoorStart, TILE_DOOR, false);
    }

    if (m_box->m_rDoorStart != -1)
    {
        if (m_box->m_rDoorEnd - m_box->m_rDoorStart > 0)
            SetTilesStatus(m_box->m_width - 1, m_box->m_rDoorStart, 1, m_box->m_rDoorEnd - m_box->m_rDoorStart,
                           TILE_DOOR, false);
    }

    if (m_box->m_tDoorStart != -1)
    {
        if (m_box->m_tDoorEnd - m_box->m_tDoorStart > 0)
            SetTilesStatus(m_box->m_tDoorStart, m_box->m_depth - 1, m_box->m_tDoorEnd - m_box->m_tDoorStart, 1,
                           TILE_DOOR, false);
    }

    if (m_box->m_lWindowStart != -1)
    {
        if (m_box->m_lWindowEnd - m_box->m_lWindowStart > 0)
            SetTilesStatus(0, m_box->m_lWindowStart, 1, m_box->m_lWindowEnd - m_box->m_lWindowStart,
                           TILE_WINDOW, false);
    }

    if (m_box->m_rWindowStart != -1)
    {
        if (m_box->m_rWindowEnd - m_box->m_rWindowStart > 0)
            SetTilesStatus(m_box->m_width - 1, m_box->m_rWindowStart, 1, m_box->m_rWindowEnd - m_box->m_rWindowStart,
                           TILE_WINDOW, false);
    }

    if (m_box->m_tWindowStart != -1)
    {
        if (m_box->m_tWindowEnd - m_box->m_tWindowStart > 0)
            SetTilesStatus(m_box->m_tWindowStart, m_box->m_depth - 1, m_box->m_tWindowEnd - m_box->m_tWindowStart, 1,
                           TILE_WINDOW, false);
    }

    for (int32 i = 0; i < 3; i++)
    {
        if (m_box->m_noGoLeft[i] != -1 && m_box->m_noGoBottom[i] != -1)
        {
            SetTilesStatus(m_box->m_noGoLeft[i], m_box->m_noGoBottom[i], m_box->m_noGoWidth[i], m_box->m_noGoDepth[i],
                           TILE_NOGO, false);
        }
    }
}

bool8 Interior_c::CheckTilesEmpty(int32 x, int32 y, int32 w, int32 d, bool8 canPlaceOnWindow)
{
    if (x < 0 || y < 0 || x + w > m_box->m_width || y + d > m_box->m_depth)
        return false;

    for (int32 i = 0; i < w; i++)
    {
        for (int32 j = 0; j < d; j++)
        {
            if (m_tiles[x + i][y + j] != TILE_EMPTY)
            {
                if (!(canPlaceOnWindow && m_tiles[x + i][y + j] == TILE_WINDOW))
                    return false;
            }
        }
    }

    return true;
}

void Interior_c::SetTilesStatus(int32 x, int32 y, int32 w, int32 d, int32 status, bool8 force)
{
    if (x < 0 || y < 0 || x + w > m_box->m_width || y + d > m_box->m_depth)
        return;

    for (int32 i = 0; i < w; i++)
    {
        for (int32 j = 0; j < d; j++)
        {
            if (m_tiles[x + i][y + j] == TILE_WINDOW && status == TILE_FURNITURE)
            {
                m_tiles[x + i][y + j] = TILE_FURNITURE_ON_WINDOW;
            }
            else if (force)
            {
                if (m_tiles[x + i][y + j] != TILE_FURNITURE && m_tiles[x + i][y + j] != TILE_DOORWAY &&
                    m_tiles[x + i][y + j] != TILE_DOOR)
                    m_tiles[x + i][y + j] = status;
            }
            else if (m_tiles[x + i][y + j] == TILE_ROUTE)
            {
                if (status == TILE_ROUTE)
                    return;
                if (status == TILE_GOTO_PT)
                    m_tiles[x + i][y + j] = status;
            }
            else if (m_tiles[x + i][y + j] == TILE_EMPTY)
            {
                m_tiles[x + i][y + j] = status;
            }
        }
    }
}

void Interior_c::SetCornerTiles(int32 wallId, int32 size, int32 status, bool8 force)
{
    if (wallId == 1)
    {
        SetTilesStatus(0, 0, size, 1, status, force);
        SetTilesStatus(0, 0, 1, size, status, force);
    }
    else if (wallId == 0)
    {
        SetTilesStatus(0, m_box->m_depth - 1, size, 1, status, force);
        SetTilesStatus(0, m_box->m_depth - size, 1, size, status, force);
    }
    else if (wallId == 2)
    {
        SetTilesStatus(m_box->m_width - size, 0, size, 1, status, force);
        SetTilesStatus(m_box->m_width - 1, 0, 1, size, status, force);
    }
    else if (wallId == 3)
    {
        SetTilesStatus(m_box->m_width - size, m_box->m_depth - 1, size, 1, status, force);
        SetTilesStatus(m_box->m_width - 1, m_box->m_depth - size, 1, size, status, force);
    }
}

// Equivalent, and not in #ifdef NONMATCHING, as other functions here inline it. Right but for one byte: this has
// [eax + ecx + 0x68], and the original [ecx + eax + 0x68].
int32 Interior_c::GetTileStatus(int32 x, int32 y)
{
    if (x >= m_box->m_width || y >= m_box->m_depth || x < 0 || y < 0)
        return 1;

    return m_tiles[x][y];
}

int32 Interior_c::GetNumEmptyTiles(int32 x, int32 y, int32 dir, int32 size)
{
    int32 numEmpty = 0;
    int32 increment = 1;

    if (dir == 3 || dir == 0)
        increment = -1;

    if (dir == 3 || dir == 1)
    {
        bool8 fail = false;
        int32 currX = x;

        while (!fail)
        {
            for (int32 i = 0; i < size; i++)
            {
                if (GetTileStatus(currX, y + i) != TILE_EMPTY)
                {
                    fail = true;
                    break;
                }
            }

            if (fail)
                break;
            numEmpty++;
            currX += increment;
        }
    }
    else
    {
        bool8 fail = false;
        int32 currY = y;

        while (!fail)
        {
            for (int32 i = 0; i < size; i++)
            {
                if (GetTileStatus(x + i, currY) != TILE_EMPTY)
                {
                    fail = true;
                    break;
                }
            }

            if (fail)
                break;
            numEmpty++;
            currY += increment;
        }
    }

    return numEmpty;
}

int32 Interior_c::FindFirstEmptyTile(int32 x, int32 y, int32 dir)
{
    int32 increment = 1;

    if (dir == 3 || dir == 0)
        increment = -1;

    if (dir == 3 || dir == 1)
    {
        int32 currX = x;
        while (GetTileStatus(currX, y) != TILE_EMPTY)
            currX += increment;
        return currX;
    }
    else
    {
        int32 currY = y;
        while (GetTileStatus(x, currY) != TILE_EMPTY)
            currY += increment;
        return currY;
    }
}

void Interior_c::GetRandomTile(int32 status, int32 *x, int32 *y)
{
    int32 randX, randY;
    bool8 found = false;

    while (!found)
    {
        randX = CGeneral::GetRandomNumberInRange(0, m_box->m_width);
        randY = CGeneral::GetRandomNumberInRange(0, m_box->m_depth);

        if (GetTileStatus(randX, randY) == status)
            found = true;
    }

    *x = randX;
    *y = randY;
}

void Interior_c::GetTileCentre(float x, float y, RwV3d *centre)
{
    centre->x = (-m_box->m_width * 0.5f) + x + 0.5f;
    centre->y = (-m_box->m_depth * 0.5f) + y + 0.5f;
    centre->z = (-m_box->m_height * 0.5f);

    RwV3dTransformPoints(centre, centre, 1, &m_mat);
}

bool8 Interior_c::FindEmptyTiles(int32 w, int32 h, int32 *x, int32 *y)
{
    int32 tries = 0;

    while (tries < 100)
    {
        int32 tileX = CGeneral::GetRandomNumberInRange(0, m_box->m_width - w);
        int32 tileY = CGeneral::GetRandomNumberInRange(0, m_box->m_depth - h);

        if (CheckTilesEmpty(tileX, tileY, w, h, true))
        {
            *x = tileX;
            *y = tileY;
            return true;
        }

        tries++;
    }

    return false;
}

void Interior_c::AddGotoPt(int32 tileX, int32 tileY, float offsetX, float offsetY)
{
    if (m_numGotoPts < 16)
    {
        if (GetTileStatus(tileX, tileY) == TILE_ROUTE || GetTileStatus(tileX, tileY) == TILE_DOORWAY)
        {
            RwV3d pos;
            GetTileCentre(tileX + offsetX, tileY + offsetY, &pos);

            m_gotoPts[m_numGotoPts].pos = pos;

            m_gotoPts[m_numGotoPts].tileX = tileX;
            m_gotoPts[m_numGotoPts].tileY = tileY;

            SetTilesStatus(tileX, tileY, 1, 1, TILE_GOTO_PT, false);

            m_numGotoPts++;
        }
    }
}

bool8 Interior_c::AddInteriorInfo(int32 type, float tileX, float tileY, int32 dir, CEntity *pNoCollisionEntity)
{
    if (m_numInteriorInfos < 16)
    {
        RwV3d pos;
        GetTileCentre(tileX, tileY, &pos);
        pos.z += 0.8f;

        RwV3d vec;
        vec.x = vec.y = vec.z = 0.0f;

        if (dir != -1)
        {
            if (dir == 3)
                vec.x = -1.0f;
            else if (dir == 1)
                vec.x = 1.0f;
            else if (dir == 2)
                vec.y = 1.0f;
            else if (dir == 0)
                vec.y = -1.0f;

            RwV3dTransformVectors(&vec, &vec, 1, &m_mat);
        }

        m_interiorInfos[m_numInteriorInfos].type = type;
        m_interiorInfos[m_numInteriorInfos].pos = pos;
        m_interiorInfos[m_numInteriorInfos].dir = vec;
        m_interiorInfos[m_numInteriorInfos].beingUsed = false;
        m_interiorInfos[m_numInteriorInfos].pNoCollisionEntity = pNoCollisionEntity;
        m_numInteriorInfos++;

        return true;
    }

    return false;
}

void Interior_c::AddPickups()
{
    if (CTimer::GetTimeInMilliseconds() - g_interiorMan.m_timeLastPickupsGenerated < INTERIOR_PICKUPS_INTERVAL)
        return;

    int32 numPickups = 0;
    int32 count = 0;
    int32 maxPickups = 1;

    while (count < 100 && numPickups < maxPickups)
    {
        int32 tileX = CGeneral::GetRandomNumberInRange(0, m_box->m_width - 1);
        int32 tileY = CGeneral::GetRandomNumberInRange(0, m_box->m_depth - 1);

        int32 tileStatus = GetTileStatus(tileX, tileY);

        if (tileStatus == TILE_EMPTY || tileStatus == TILE_ROUTE || tileStatus == TILE_GOTO_PT)
        {
            CVector pos;
            GetTileCentre(tileX, tileY, &pos);

            int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
            if (randNum < 75)
            {
                CPickups::GenerateNewOne(pos, MI_MONEY, 8, CGeneral::GetRandomNumberInRange(10, 50), 0, false,
                                         NULL);
            }
            else
            {
                pos.z += 0.5f;

                eWeaponType weaponType;
                int32 randWeapon = CGeneral::GetRandomNumberInRange(0, 100);
                if (randWeapon < 40)
                {
                    weaponType = WEAPONTYPE_BASEBALLBAT;
                }
                else if (randWeapon < 80)
                {
                    weaponType = WEAPONTYPE_PISTOL;
                }
                else if (randWeapon < 90)
                {
                    weaponType = WEAPONTYPE_KNIFE;
                }
                else
                {
                    weaponType = WEAPONTYPE_SHOTGUN;
                }

                CPickups::GenerateNewOne_WeaponType(pos, weaponType, 3, CGeneral::GetRandomNumberInRange(3, 18),
                                                    false, NULL);
            }

            numPickups++;
        }

        count++;
    }
}
