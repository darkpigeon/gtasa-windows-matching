#include "Interior.h"
#include "FurnitureManager.h"
#include "../Core/General.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84f5c0-84f660, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: directions 0 to 3 (`(dir + 2) & 3` the
// opposite one), percentage rolls out of GetRandomNumberInRange(0, 100), the layout in tiles from the door and the
// walls, and the furniture's offsets in metres

void Interior_c::FurnishLounge()
{
    int32 space = (m_box->m_width + m_box->m_depth) * 2;

    SetTilesStatus(m_box->m_door - 1, 0, 2, 1, TILE_DOORWAY, false);
    SetTilesStatus(m_box->m_door - 2, 0, 1, 1, TILE_RESERVED, false);
    SetTilesStatus(m_box->m_door + 1, 0, 1, 1, TILE_RESERVED, false);

    int32 w, d;
    Furniture_c *pFurn;

    int32 tvWallId = -1;
    int32 wallId, x, y;
    if (PlaceFurnitureInCorner(IT_LOUNGE, LOUNGE_TVSTANDS, -1, 0.0f, 1, -1, 0, &wallId, &x, &y, &w, &d))
    {
        Lounge_AddTV(wallId, x, y, 0);
        tvWallId = wallId;
    }

    SetCornerTiles(wallId, 2, TILE_RESERVED, true);

    int32 bottom = 1;
    int32 top = m_box->m_depth - 2;

    int32 left = 1;
    int32 right = m_box->m_width - 2;

    for (int32 j = left; j <= right; j++)
    {
        SetTilesStatus(j, top, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(j, bottom, 1, 1, TILE_ROUTE, false);
    }

    for (int32 j = bottom; j <= top; j++)
    {
        SetTilesStatus(left, j, 1, 1, TILE_ROUTE, false);
        SetTilesStatus(right, j, 1, 1, TILE_ROUTE, false);
    }

    AddGotoPt(left, bottom, 0.0f, 0.0f);
    AddGotoPt(left, top, 0.0f, 0.0f);
    AddGotoPt(right, bottom, 0.0f, 0.0f);
    AddGotoPt(right, top, 0.0f, 0.0f);

    SetCornerTiles(0, 2, TILE_RESERVED, false);
    SetCornerTiles(2, 2, TILE_RESERVED, false);
    SetCornerTiles(1, 2, TILE_RESERVED, false);
    SetCornerTiles(3, 2, TILE_RESERVED, false);

    m_style = g_furnitureMan.GetRandomId(IT_LOUNGE, LOUNGE_SOFAS, m_box->m_status);

    int32 startPos;
    CEntity *pSofaEntity = PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_SOFAS, m_style, 0.0f, 1, -1, -1, 0, &wallId,
                                                &startPos, NULL, NULL, NULL, NULL);
    if (pSofaEntity)
    {
        Lounge_AddSofaInfo(wallId, startPos, pSofaEntity);

        if (!PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_TABLES, -1, 0.0f, 1, wallId, startPos, 2, NULL, NULL, NULL, NULL,
                                  NULL, NULL))
            PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_TABLES, -1, 0.0f, 1, wallId, startPos, 3, NULL, NULL, NULL, NULL,
                                 NULL, NULL);
    }

    CEntity *pChairEntity;
    pChairEntity = PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_CHAIRS, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos, NULL,
                                        NULL, NULL, NULL);
    if (pChairEntity)
        Lounge_AddChairInfo(wallId, startPos, pChairEntity);

    pChairEntity = PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_CHAIRS, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos, NULL,
                                        NULL, NULL, NULL);
    if (pChairEntity)
        Lounge_AddChairInfo(wallId, startPos, pChairEntity);

    if (space > 28)
    {
        pChairEntity = PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_CHAIRS, m_style, 0.0f, 1, -1, -1, 0, &wallId, &startPos,
                                            NULL, NULL, NULL, NULL);
        if (pChairEntity)
            Lounge_AddChairInfo(wallId, startPos, pChairEntity);
    }

    if (tvWallId != 0)
        SetCornerTiles(0, 2, TILE_EMPTY, false);
    if (tvWallId != 2)
        SetCornerTiles(2, 2, TILE_EMPTY, false);
    if (tvWallId != 1)
        SetCornerTiles(1, 2, TILE_EMPTY, false);
    if (tvWallId != 3)
        SetCornerTiles(3, 2, TILE_EMPTY, false);

    int32 xPos, yPos;
    if (PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_HIFI_TABLES, -1, 0.0f, 1, -1, -1, 0, &wallId, NULL, &xPos, &yPos, NULL,
                             NULL))
        Lounge_AddHifi(wallId, xPos, yPos, 0);

    PlaceFurnitureOnWall(IT_LOUNGE, LOUNGE_LAMPS, -1, 0.0f, 1, -1, -1, 0, NULL, NULL, NULL, NULL, NULL, NULL);

    PlaceFurnitureOnWall(IT_MISC, MISC_PLANTS, -1, 0.0f, 1, -1, -1, 0, NULL, NULL, NULL, NULL, NULL, NULL);
    PlaceFurnitureOnWall(IT_MISC, MISC_PLANTS, -1, 0.0f, 1, -1, -1, 0, NULL, NULL, NULL, NULL, NULL, NULL);

    int32 randChance;
    if (m_box->m_status >= 75)
        randChance = CGeneral::GetRandomNumberInRange(0, 20);
    else if (m_box->m_status >= 50)
        randChance = CGeneral::GetRandomNumberInRange(20, 50);
    else
        randChance = CGeneral::GetRandomNumberInRange(50, 100);

    if (CGeneral::GetRandomNumberInRange(0, 60) < randChance)
    {
        int32 rugX, rugY;
        if (FindEmptyTiles(2, 2, &rugX, &rugY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_RUGS, -1, m_box->m_status);
            PlaceObject(false, pFurn, rugX + 0.5f, rugY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(rugX, rugY, 2, 2, TILE_RESERVED, false);
        }
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < randChance)
    {
        int32 magsX, magsY;
        if (FindEmptyTiles(1, 1, &magsX, &magsY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_MAGAZINES, -1, m_box->m_status);
            PlaceObject(false, pFurn, magsX + 0.5f, magsY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(magsX, magsY, 1, 1, TILE_RESERVED, false);
        }
    }

    if (CGeneral::GetRandomNumberInRange(0, 100) < randChance)
    {
        int32 foodX, foodY;
        if (FindEmptyTiles(1, 1, &foodX, &foodY))
        {
            Furniture_c *pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_FOOD, -1, m_box->m_status);
            PlaceObject(false, pFurn, foodX + 0.5f, foodY + 0.5f, 0.05f, 0.0f);
            SetTilesStatus(foodX, foodY, 1, 1, TILE_RESERVED, false);
        }
    }

    pFurn = g_furnitureMan.GetFurniture(IT_MISC, MISC_LIGHTS, -1, m_box->m_status);

    float lightX = m_box->m_width * 0.5f - pFurn->m_width * 0.5f;
    float lightY = m_box->m_depth * 0.5f - pFurn->m_depth * 0.5f;

    PlaceFurniture(pFurn, lightX, lightY, 0.0f, 0, 0, &w, &d, false);

    int32 numFloorInfos = 0;  // unused
    for (int32 i = 0; i < m_box->m_width - 1; i++)
    {
        int32 timeStatusBottom = GetTileStatus(i, 0);
        int32 timeStatusTop = GetTileStatus(i, m_box->m_depth - 1);

        if (timeStatusBottom == TILE_EMPTY || timeStatusBottom == TILE_RESERVED)
        {
            AddInteriorInfo(INTINFO_WALL, i, 0.0f, 2, NULL);
        }

        if (timeStatusTop == TILE_EMPTY || timeStatusTop == TILE_RESERVED)
        {
            AddInteriorInfo(INTINFO_WALL, i, m_box->m_depth - 1, 0, NULL);
        }
    }

    for (int32 i = 1; i < m_box->m_depth - 2; i++)
    {
        int32 timeStatusLeft = GetTileStatus(0, i);
        int32 timeStatusRight = GetTileStatus(m_box->m_width - 1, i);

        if (timeStatusLeft == TILE_EMPTY || timeStatusLeft == TILE_RESERVED)
        {
            AddInteriorInfo(INTINFO_WALL, 0.0f, i, 1, NULL);
        }

        if (timeStatusRight == TILE_EMPTY || timeStatusRight == TILE_RESERVED)
        {
            AddInteriorInfo(INTINFO_WALL, m_box->m_width - 1, i, 3, NULL);
        }
    }
}

void Interior_c::Lounge_AddTV(int32 wallId, int32 x, int32 y, int32 d)
{
    int32 dir = wallId & 3;
    float tileX;
    float tileY;
    float posX, posY;
    float posXVid, posYVid;

    if (wallId == 0)
    {
        tileX = 1.0f;
        tileY = m_box->m_depth - 2.0f;
        posX = 0.5f;
        posY = m_box->m_depth - 0.5f;
        posXVid = 1.5f;
        posYVid = posY;
        AddInteriorInfo(INTINFO_TV, tileX, tileY, -1, NULL);
    }
    else if (wallId == 2)
    {
        tileX = m_box->m_width - 2.0f;
        tileY = 1.0f;
        posX = m_box->m_width - 0.5f;
        posY = 0.5f;
        posXVid = posX - 1.0f;
        posYVid = 0.5f;
        AddInteriorInfo(INTINFO_TV, tileX, tileY, -1, NULL);
    }
    else if (wallId == 1)
    {
        posX = 0.5f;
        posXVid = 0.5f;
        posY = 0.5f;
        posYVid = 1.5f;
        tileX = 1.0f;
        tileY = 1.0f;
        AddInteriorInfo(INTINFO_TV, tileX, tileY, -1, NULL);
    }
    else if (wallId == 3)
    {
        tileX = m_box->m_width - 2.0f;
        tileY = m_box->m_depth - 2.0f;
        posX = m_box->m_width - 0.5f;
        posXVid = posX;
        posY = m_box->m_depth - 0.5f;
        posYVid = posY - 1.0f;
        AddInteriorInfo(INTINFO_TV, tileX, tileY, -1, NULL);
    }

    Furniture_c *pFurnTV = g_furnitureMan.GetFurniture(IT_LOUNGE, LOUNGE_TVS, -1, m_box->m_status);
    PlaceObject(true, pFurnTV, posX, posY, 0.5f, dir * 90.0f + 45.0f);

    if (CGeneral::GetRandomTrueFalse())
    {
        Furniture_c *pFurnVideo = g_furnitureMan.GetFurniture(IT_LOUNGE, LOUNGE_VIDEOS, -1, m_box->m_status);
        PlaceObject(true, pFurnVideo, posXVid, posYVid, 0.5f, dir * 90.0f);
    }
    else
    {
        Furniture_c *pFurnConsole = g_furnitureMan.GetFurniture(IT_LOUNGE, LOUNGE_CONSOLES, -1, m_box->m_status);
        PlaceObject(true, pFurnConsole, posXVid, posYVid, 0.5f, dir * 90.0f);
    }
}

void Interior_c::Lounge_AddHifi(int32 wallId, int32 x, int32 y, int32 d)
{
    int32 dir = wallId & 3;

    float xPos = x;
    float yPos = y;

    if (wallId == 0 || wallId == 2)
    {
        xPos += 0.5f;
    }
    else if (wallId == 1 || wallId == 3)
    {
        yPos += 0.5f;
    }

    Furniture_c *pFurnHifi = g_furnitureMan.GetFurniture(IT_LOUNGE, LOUNGE_HIFIS, -1, m_box->m_status);
    PlaceObject(true, pFurnHifi, xPos + 0.5f, yPos + 0.5f, 0.5f, dir * 90.0f);
}

void Interior_c::Lounge_AddChairInfo(int32 wallId, int32 pos, CEntity *pChairEntity)
{
    // No bracket round the sum: libGTASA's row 430 puts the `+` at 21 and the `&` at 25, as `wallId + 2 & 3` does
    int32 dir = wallId + 2 & 3;
    int32 tileX = -1;  // the DWARF's const -1; unused (each case declares its own)
    int32 tileY = -1;
    float offset = 1.0f;  // the DWARF's const 1.0f; unused

    if (wallId == 0)
    {
        float tileX = pos + 0.5f;
        float tileY = m_box->m_depth - 1 - 1.0f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pChairEntity);
    }
    else if (wallId == 2)
    {
        float tileX = pos + 0.5f;
        float tileY = 1.0f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pChairEntity);
    }
    else if (wallId == 1)
    {
        float tileX = 1.0f;
        float tileY = pos + 0.5f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pChairEntity);
    }
    else if (wallId == 3)
    {
        float tileX = m_box->m_width - 1 - 1.0f;
        float tileY = pos + 0.5f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pChairEntity);
    }
}

void Interior_c::Lounge_AddSofaInfo(int32 wallId, int32 pos, CEntity *pSofaEntity)
{
    // No bracket round the sum: libGTASA's row 468 puts the `+` at 21 and the `&` at 25, as `wallId + 2 & 3` does
    int32 dir = wallId + 2 & 3;
    int32 tileX = -1;  // the DWARF's const -1; unused (each case declares its own)
    int32 tileY = -1;
    float offset = 1.0f;  // the DWARF's 1.0f; the second tile's step (a guess)

    if (wallId == 0)
    {
        float tileX = pos + 0.5f;
        float tileY = m_box->m_depth - 1 - 1.0f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
        tileX += offset;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
    }
    else if (wallId == 2)
    {
        float tileX = pos + 0.5f;
        float tileY = 1.0f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
        tileX += offset;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
    }
    else if (wallId == 1)
    {
        float tileX = 1.0f;
        float tileY = pos + 0.5f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
        tileY += offset;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
    }
    else if (wallId == 3)
    {
        float tileX = m_box->m_width - 1 - 1.0f;
        float tileY = pos + 0.5f;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
        tileY += offset;
        AddInteriorInfo(INTINFO_CHAIR, tileX, tileY, dir, pSofaEntity);
    }
}
