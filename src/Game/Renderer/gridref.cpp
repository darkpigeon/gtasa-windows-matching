#include "gridref.h"
#include "../Core/FileMgr.h"
#include "../Core/FileLoader.h"
#include "../Core/player.h"
#include "../Maths/Vector.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (854f10-854fb0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// real name unknown: nothing in the original refers to c73c30-c73c33, between GridRefList and the header constants, so
// it's defined first, as the precompiled header lays out the last defined first (was unk_c73c30)
int32 gridrefUnreferencedWord;
sGridRefList GridRefList[GRIDREF_NUM_SQUARES];

void CGridRef::Init()
{
    char name[GRIDREF_NAME_LENGTH];
    char NewGridX = 0;
    int32 NewGridY = 0;
    char *pLine;
    s_native fid;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("DATA\\GRIDREF.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)))
    {
        if (*pLine == '#' || *pLine == '\0')
        {
            continue;
        }

        sscanf(pLine, "%c%d %31s", &NewGridX, &NewGridY, name);

        strcpy(GridRefList[NewGridX - 'A'].grid[NewGridY - 1].Name, strlwr(name));
    }

    CFileMgr::CloseFile(fid);
}

// The map (-3000 to 3000 on both axes) as a 10 by 10 grid of 600-unit squares: columns from the west, rows from the
// north (GRIDREF.DAT's lines name a square as a letter and a row number, "A1" its first)
void CGridRef::GetGridRefPositions(CVector Coors, uint8 *pGridX, uint8 *pGridY)
{
    *pGridX = (Coors.x + GRIDREF_MAP_HALF_WIDTH) / GRIDREF_SQUARE_SIZE;
    *pGridY = GRIDREF_NUM_SQUARES - 1 - (uint8)((Coors.y + GRIDREF_MAP_HALF_WIDTH) / GRIDREF_SQUARE_SIZE);
}

void CGridRef::GetGridRefPositions(uint8 *pGridX, uint8 *pGridY)
{
    CVector posn = FindPlayerCoors();

    GetGridRefPositions(FindPlayerCoors(), pGridX, pGridY);
}

char *CGridRef::GetAreaName(uint8 grid_pos_x, uint8 grid_pos_y)
{
    if (grid_pos_x >= GRIDREF_NUM_SQUARES || grid_pos_y >= GRIDREF_NUM_SQUARES)
    {
        return NULL;
    }

    return "";
}

int CGridRef::GetArtistBugstarID(uint8 grid_pos_x, uint8 grid_pos_y)
{
    if (grid_pos_x >= GRIDREF_NUM_SQUARES || grid_pos_y >= GRIDREF_NUM_SQUARES)
    {
        return 0;
    }

    return atoi(GridRefList[grid_pos_x].grid[grid_pos_y].Name);
}
