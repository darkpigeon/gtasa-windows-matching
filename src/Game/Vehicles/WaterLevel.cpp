// Partial: the rendering functions and WaterLevelInitialise are still in asm
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "WaterLevel.h"
#include "../Collision/ColPoint.h"
#include "../Core/Camera.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Maths/Vector2D.h"
#include "../Maths/matrix.h"
#include "../Objects/Object.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/weather.h"
#include "../Renderer/worldscan.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "Boat.h"
#include <rwcore.h>
#include <stdio.h>
#include <string.h>
#include "../Core/ModelIds.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (853f30-853fd0, #383)
#include "handlingMgr.h"

// the water block a world coordinate is in, from -3000 in blocks of 500 (placeholder name). Its parentheses are what
// ScanThroughBlocks needs (#1679), and every other block lookup here matches with it too
#define WATER_BLOCK_COORD(a) (((a) / WATER_BLOCK_SIZE_F) + 6.0f)

extern "C"
{
    int32 DETAILEDWATERDIST = 48;
}

CWaterVertex CWaterLevel::m_aVertices[NUM_WATER_VERTICES];
bool CWaterLevel::m_bWaterFog = true;
bool CWaterLevel::m_bWaterFogScript = true;
Int32 CWaterLevel::m_WaterFogHourOfDayStart = 4;
Int32 CWaterLevel::m_WaterFogHourOfDayEnd = 9;
Int32 CWaterLevel::m_WaterFogDensity = 26;
float CWaterLevel::m_fWaterFogHeight = 12.0f;
RwRGBA CWaterLevel::m_WaterFogCol = {255, 255, 255, 5};
RwRGBA CWaterLevel::m_WaterFogInsideCol = {255, 255, 255, 40};
float CWaterLevel::m_fWaterFogInsideFadeSpeed = 0.04f;

// The file's initialised globals are all here, as the original's .data has them in this order (8d37d0-8d3938): the
// DWARF's line order (bSplitBigPolys 185, fWave2InvLength 1714, AlphaMain 1734, nWakeAlpha 1739, TEXTURE_SCALE_HIGHLIGHT
// 1758, MultX 2567, nMaskAlpha 4389, aAlphaFade 4714), then PC's own
extern "C"
{
    bool bSplitBigPolys = true;
    // real name unknown: nothing on PC reads it; between bSplitBigPolys and fWave2InvLength in the original's .data (was
    // part of unk_8d37f4)
    float fUnusedWave2Value = 0.5f;
    float fWave2InvLength = 0.03f;
    float fWave2NormScale = 0.5f;
    float fWave2Ampl = 0.1f;
}

static int32 AlphaMain = 160;

// PC's second and third layers' alphas (90 and 255) are variables here (the DWARF's statics, lines 1735-1736)
extern "C"
{
    int32 AlphaSecond = 90;
    int32 HighLightAlpha = 255;
    uint8 nWakeAlpha = 192;
    float fUnder1 = 4.0f;
    float fUnder2 = 2.5f;
    float fUnder3 = 1.5f;
    float CurrentTextureShiftU = 0.5f;
    float CurrentTextureShiftV = 0.5f;
    float CurrentTextureShiftSecondU = 0.5f;
    float CurrentTextureShiftSecondV = 0.5f;
    // the highlight layer's texture scale (Android's 0.1f), a variable on PC (the DWARF's static, line 1758)
    float TEXTURE_SCALE_HIGHLIGHT = 0.1f;
    // real name unknown: nothing on PC reads these three values and 32 floats, between TEXTURE_SCALE_HIGHLIGHT and
    // MultX in the original's .data, with no counterpart in Android or the DWARF (was part of unk_8d3834); cl 8-aligns
    // an array this large, as the original's zeros before it say
    int32 nUnusedWaterValue1 = 1;
    float fUnusedWaterValue2 = 5.0f;
    int32 nUnusedWaterValue3 = 100;
    float aUnusedWaterValues[32] = {0.3f,  0.12f, 0.87f, 0.39f, 0.84f, 0.23f, 0.03f, 0.94f, 0.34f, 0.76f, 0.55f,
                                    0.92f, 0.27f, 0.45f, 0.92f, 0.5f,  0.76f, 0.49f, 0.12f, 0.65f, 0.44f, 0.87f,
                                    0.77f, 0.43f, 0.12f, 0.06f, 0.87f, 0.43f, 0.55f, 0.66f, 0.34f, 0.0f};
}

static float MultX[8] = {1.0f, 0.85f, 0.73f, 0.77f, 0.75f, 0.8f, 0.73f, 0.8f};
static float MultY[8] = {0.75f, 0.9f, 0.95f, 0.82f, 0.7f, 0.75f, 0.9f, 1.0f};

extern "C"
{
    uint8 nMaskAlpha = 230;
    float aAlphaFade[5] = {0.4f, 1.0f, 0.2f, 1.0f, 0.4f};
}

// PC's shading scale and offset (0.65 and 0.27 in Android's code) are variables here; their names are unknown
// real name unknown: named from its use in CWaterLevel::CalculateWavesForCoordinate (was unk_8d3920)
float fShadingOffset = 0.27f;
// real name unknown: named from its use in CWaterLevel::CalculateWavesForCoordinate (was unk_8d3924)
float fShadingScale = 0.65f;

// PC's: the highlight's random range (0.01f), the water's scroll speed (Android's 0.04f), the texture address mode
// (rwTEXTUREADDRESSWRAP) and the detailed sea bed's distance (600.0f) are variables
extern "C"
{
    // real name unknown: named from its use in CWaterLevel::RenderWater (was unk_8d3928)
    float fHighLightRandomRange = 0.01f;
    // real name unknown: named from its use in CWaterLevel::RenderWater (was unk_8d392c)
    float fTextureScrollSpeed = 0.04f;
    // real name unknown: named from its use in CWaterLevel::RenderWater (was unk_8d3930)
    int32 nWaterTextureAddress = 1;
    // real name unknown: named from its use in CWaterLevel::RenderWater (was unk_8d3934)
    float fDetailedSeaBedDist = 600.0f;
}


bool IsOnScreen(const CVector &In, float Radius, bool ClipFarPlane);

#include "../RwStuff/handy.h"
// LittleTest
#include "../Core/Pad.h"


// The file's .bss, defined last to first of the original's (c1f950-c228f3), as the precompiled header lays out the
// last defined first. The extern "C" names are PC's own.
static float fWaterFogVolumeLeaveFadeWaitTimer;
static float fWaterFogInsideFader;
static bool gbPlayerIsInsideWaterFog;
static Int32 gWaterFogIndex;
// real name unknown: nothing in the original refers to c228e0-c228e3, between bViewPolys and gWaterFogIndex
int32 waterLevelUnreferencedWord;
// PC's debug flag that colours each quad by its index. libGTASA's DWARF has a file-static bool bViewPolys
// (WaterLevel.cpp:1752, no storage there, as nothing on Android reads it); the name rests on position and type only:
// it is the one bool the DWARF declares between TEXTURE_ADDWAKEU/V (c228d4/d8) and gWaterFogIndex (c228e4) not
// placed elsewhere (was bColourQuadsByIndex, unk_c228dc)
static bool bViewPolys;
extern "C"
{
    // the wake texture's shifts (Android adds 0.0f there); nothing in this file writes them, names unknown
    float TEXTURE_ADDWAKEV;
    float TEXTURE_ADDWAKEU;
}
// real name unknown: nothing in the original refers to c228c0-c228d3, between gpWaterWakeTex and TEXTURE_ADDWAKEU
// (was the end of texWaterwake)
int32 waterLevelUnreferencedWords[5];
// PC keeps each texture's raster too (names unknown; Android reads them from the textures)
extern "C"
{
    RwTexture *gpWaterWakeTex;
    RwRaster *texWaterwakeRaster;
    RwTexture *gpSeaBedTex;
    // real name unknown: named from its use in CWaterLevel::WaterLevelInitialise, gpSeaBedTex's raster (was unk_c228b0)
    RwRaster *gpSeaBedRaster;
    RwTexture *gpWaterTex;
    // real name unknown: named from its use in CWaterLevel::WaterLevelInitialise, gpWaterTex's raster (was unk_c228a8)
    RwRaster *gpWaterRaster;
}
UInt32 CWaterLevel::m_nWaterTimeOffset;
Int32 CWaterLevel::m_nWaterConfiguration;
float CWaterLevel::m_CurrentDesiredFlowY;
float CWaterLevel::m_CurrentDesiredFlowX;
float CWaterLevel::m_CurrentFlowY;
float CWaterLevel::m_CurrentFlowX;
Int32 CWaterLevel::m_nNumOfWaterVertices;
Int32 CWaterLevel::m_nNumOfWaterQuads;
Int32 CWaterLevel::m_nNumOfWaterTriangles;
CWaterTriangle CWaterLevel::m_aTriangles[NUM_WATER_TRIANGLES];
CWaterQuad CWaterLevel::m_aQuads[NUM_WATER_QUADS];
UInt16 CWaterLevel::m_QuadsAndTrianglesInEachBlock[NUM_WATER_BLOCKS_X][NUM_WATER_BLOCKS_Y];
UInt16 CWaterLevel::m_QuadsAndTrianglesList[WATER_QUADSTRIS_LIST_SIZE];
Int32 CWaterLevel::m_ElementsOnQuadsAndTrianglesList;
Int32 CWaterLevel::m_NumBlocksOutsideWorldToBeRendered;
Int16 CWaterLevel::m_BlocksToBeRenderedOutsideWorldX[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
Int16 CWaterLevel::m_BlocksToBeRenderedOutsideWorldY[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
CWaterLevel::waterFog CWaterLevel::ms_WaterFog;
extern "C"
{
    float TextureShiftU;
    float TextureShiftV;
    float TextureShiftSecondU;
    float TextureShiftSecondV;
    float TextureShiftHighLightU;
    float TextureShiftHighLightV;
    RwRGBA WaterColor;
    RwRGBA WaterColorDebug;
    UInt8 TempColourBufferR[TEMPBUFFERVERTSIZE];
    UInt8 TempColourBufferG[TEMPBUFFERVERTSIZE];
    UInt8 TempColourBufferB[TEMPBUFFERVERTSIZE];
    Int32 TempColourBufferIndex;
    Int32 CameraRangeMinX;
    Int32 CameraRangeMaxX;
    Int32 CameraRangeMinY;
    Int32 CameraRangeMaxY;
}

const float BigWavesMult = 2.0f;
const float SmallWavesMult1 = 1.0f;
const float SmallWavesMult2 = 0.5f;

extern "C"
{
    CVector VecForWaterNormalCalculation;
}

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's WaterLevel.cpp has 150 of their 153 values as literals too, and no
// name is known for them, so they stay numbers (#4452).
// The bare ints are geometry and data: a quad's or triangle's corners in the temporary buffers are the + 0 to + 5
// subscripts (its vertex and index counts are WaterLevel.h's WATER_QUAD_*/WATER_TRI_*), the grid steps in 2 units, the
// vertex colours' alpha is full, the debug colours split a quad's index into three 16-step channels, the water fog
// draws two triangles (6 corners) a layer in batches of 2046 vertices, water.dat's lines have 28 or 29 fields, and the
// random towel and lounger picks are one draw in 8. Android writes them all as literals.
// WaterLevel.h names the texture scales, the waves' and wobbles' periods and lengths, the light, the sea bed's grey,
// the depth tests and the wakes' fades and slices (#4452). What's left of the floats is one-off tuning: the wakes'
// widths, alphas and heights, the triangle's centre and bounding radius, and the far-off sentinel distances.

// unlike Android's, PC's retries opening the file until it succeeds, and keeps each texture's raster
void CWaterLevel::WaterLevelInitialise()
{
    s_native FileID;
    CVector ScanStart;

    m_nNumOfWaterTriangles = 0;
    m_nNumOfWaterQuads = 0;
    m_nNumOfWaterVertices = 0;
    m_ElementsOnQuadsAndTrianglesList = 0;

    for (Int32 C1 = 0; C1 < NUM_WATER_BLOCKS_X; C1++)
    {
        for (Int32 C2 = 0; C2 < NUM_WATER_BLOCKS_Y; C2++)
        {
            m_QuadsAndTrianglesInEachBlock[C1][C2] = 0;
        }
    }

    char FileName[32];

    switch (m_nWaterConfiguration)
    {
    case 0:
        strcpy(FileName, "DATA\\water.dat");
        break;
    case 1:
        strcpy(FileName, "DATA\\water1.dat");
        break;
    }

    do
    {
        FileID = CFileMgr::OpenFile(FileName, "rb");
    } while (FileID < 0);

    m_nNumOfWaterTriangles = 0;
    m_nNumOfWaterQuads = 0;
    m_nNumOfWaterVertices = 0;

    bool bAlreadyProcessed = false;
    char *pLine;
    while ((pLine = CFileLoader::LoadLine(FileID)))
    {
        if (*pLine != ';' && *pLine != '\0' && *pLine != '*' && *pLine != 'p')
        {
            float X1, Y1, X2, Y2, X3, Y3, X4, Y4;
            float Z1, Z2, Z3, Z4, Big1, Big2, Big3, Big4, Small1, Small2, Small3, Small4;
            float flowX1, flowX2, flowX3, flowX4, flowY1, flowY2, flowY3, flowY4;
            Int32 Flags = 1;

            if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d",
                       &X1, &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2, &Z2, &flowX2, &flowY2, &Big2, &Small2,
                       &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &X4, &Y4, &Z4, &flowX4, &flowY4, &Big4, &Small4,
                       &Flags) == 29 ||
                sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f",
                       &X1, &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2, &Z2, &flowX2, &flowY2, &Big2, &Small2,
                       &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &X4, &Y4, &Z4, &flowX4, &flowY4, &Big4,
                       &Small4) == 28)
            {
                // original bug: the first corner takes the second's flowY (flowY1 is read and never used)
                CWaterLevel::AddWaterLevelQuad(X1, Y1, CRenPar(Z1, Big1, Small1, flowX1, flowY2), X2, Y2,
                                               CRenPar(Z2, Big2, Small2, flowX2, flowY2), X3, Y3,
                                               CRenPar(Z3, Big3, Small3, flowX3, flowY3), X4, Y4,
                                               CRenPar(Z4, Big4, Small4, flowX4, flowY4), Flags);
            }
            else
            {
                Int32 Test = sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %d", &X1,
                                    &Y1, &Z1, &flowX1, &flowY1, &Big1, &Small1, &X2, &Y2, &Z2, &flowX2, &flowY2, &Big2,
                                    &Small2, &X3, &Y3, &Z3, &flowX3, &flowY3, &Big3, &Small3, &Flags);

                CWaterLevel::AddWaterLevelTriangle(X1, Y1, CRenPar(Z1, Big1, Small1, flowX1, flowY1), X2, Y2,
                                                   CRenPar(Z2, Big2, Small2, flowX2, flowY2), X3, Y3,
                                                   CRenPar(Z3, Big3, Small3, flowX3, flowY3), Flags);
            }
        }
    }
    CFileMgr::CloseFile(FileID);

    FillQuadsAndTrianglesList();

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    if (!gpWaterTex)
    {
        gpWaterTex = RwTextureRead("waterclear256", NULL);
    }
    gpWaterRaster = RwTextureGetRaster(gpWaterTex);

    if (!gpSeaBedTex)
    {
        gpSeaBedTex = RwTextureRead("seabd32", NULL);
    }
    gpSeaBedRaster = RwTextureGetRaster(gpSeaBedTex);

    if (!gpWaterWakeTex)
    {
        gpWaterWakeTex = RwTextureRead("waterwake", NULL);
    }
    texWaterwakeRaster = RwTextureGetRaster(gpWaterWakeTex);

    CTxdStore::PopCurrentTxd();
}

void CWaterLevel::FixVertexOnToLine(CWaterVertex *pVertex, CWaterVertex *pLineVertex1, CWaterVertex *pLineVertex2,
                                    float *pTotalChange)
{
    float OldVal1 = pVertex->m_P.m_BigWaves;
    float OldVal2 = pVertex->m_P.m_SmallWaves;

    if (pLineVertex1->m_X == pLineVertex2->m_X)
    {
        if (pVertex->m_X == pLineVertex1->m_X)
        {
            // MIN: libGTASA's row 686 has one column (written out, the two member loads add theirs). The other seven
            // lines' rows can't tell the two apart (their loads are shared), so they stay as they were
            Int32 MinY = MIN(pLineVertex1->m_Y, pLineVertex2->m_Y);
            Int32 MaxY = pLineVertex1->m_Y > pLineVertex2->m_Y ? pLineVertex1->m_Y : pLineVertex2->m_Y;

            if (pVertex->m_Y > MinY && pVertex->m_Y < MaxY)
            {
                pVertex->m_P = CRenPar::InterpolateAll(pLineVertex1->m_P, pLineVertex2->m_P,
                                                       ABS(pVertex->m_Y - pLineVertex1->m_Y) / (float)(MaxY - MinY));
            }
        }
    }
    else if (pLineVertex1->m_Y == pLineVertex2->m_Y)
    {
        if (pVertex->m_Y == pLineVertex1->m_Y)
        {
            Int32 MinX = pLineVertex1->m_X < pLineVertex2->m_X ? pLineVertex1->m_X : pLineVertex2->m_X;
            Int32 MaxX = pLineVertex1->m_X > pLineVertex2->m_X ? pLineVertex1->m_X : pLineVertex2->m_X;

            if (pVertex->m_X > MinX && pVertex->m_X < MaxX)
            {
                pVertex->m_P = CRenPar::InterpolateAll(pLineVertex1->m_P, pLineVertex2->m_P,
                                                       ABS(pVertex->m_X - pLineVertex1->m_X) / (float)(MaxX - MinX));
            }
        }
    }
    else
    {
        Int32 MinY = pLineVertex1->m_Y < pLineVertex2->m_Y ? pLineVertex1->m_Y : pLineVertex2->m_Y;
        Int32 MaxY = pLineVertex1->m_Y > pLineVertex2->m_Y ? pLineVertex1->m_Y : pLineVertex2->m_Y;
        Int32 MinX = pLineVertex1->m_X < pLineVertex2->m_X ? pLineVertex1->m_X : pLineVertex2->m_X;
        Int32 MaxX = pLineVertex1->m_X > pLineVertex2->m_X ? pLineVertex1->m_X : pLineVertex2->m_X;

        if (pVertex->m_X > MinX && pVertex->m_X < MaxX && pVertex->m_Y > MinY && pVertex->m_Y < MaxY)
        {
            if ((pLineVertex2->m_X - pLineVertex1->m_X) * (pVertex->m_Y - pLineVertex1->m_Y) ==
                (pLineVertex2->m_Y - pLineVertex1->m_Y) * (pVertex->m_X - pLineVertex1->m_X))
            {
                pVertex->m_P = CRenPar::InterpolateAll(pLineVertex1->m_P, pLineVertex2->m_P,
                                                       ABS(pVertex->m_X - pLineVertex1->m_X) / (float)(MaxX - MinX));
            }
        }
    }

    *pTotalChange += ABS(OldVal1 - pVertex->m_P.m_BigWaves) + ABS(OldVal2 - pVertex->m_P.m_SmallWaves);
}

void CWaterLevel::FillQuadsAndTrianglesList()
{
    float CoorsXMin, CoorsXMax, CoorsYMin, CoorsYMax;

    for (Int32 BlockX = 0; BlockX < NUM_WATER_BLOCKS_X; BlockX++)
    {
        for (Int32 BlockY = 0; BlockY < NUM_WATER_BLOCKS_Y; BlockY++)
        {
            CoorsXMin = BlockX * WATER_BLOCK_SIZE + -WORLD_HALF_SIZE;
            CoorsXMax = CoorsXMin + WATER_BLOCK_SIZE_F;
            CoorsYMin = BlockY * WATER_BLOCK_SIZE + -WORLD_HALF_SIZE;
            CoorsYMax = CoorsYMin + WATER_BLOCK_SIZE_F;

            for (Int32 Quad = 0; Quad < m_nNumOfWaterQuads; Quad++)
            {
                if (m_aVertices[m_aQuads[Quad].Index2].m_X > CoorsXMin &&
                    m_aVertices[m_aQuads[Quad].Index1].m_X < CoorsXMax &&
                    m_aVertices[m_aQuads[Quad].Index3].m_Y > CoorsYMin &&
                    m_aVertices[m_aQuads[Quad].Index1].m_Y < CoorsYMax)
                {
                    AddToQuadsAndTrianglesList(BlockX, BlockY, Quad, QUADSTRIS_QUAD);
                }
            }

            for (Int32 Tri = 0; Tri < m_nNumOfWaterTriangles; Tri++)
            {
                float MinX = m_aVertices[m_aTriangles[Tri].Index1].m_X;
                float MaxX = m_aVertices[m_aTriangles[Tri].Index2].m_X;
                float MinY = m_aVertices[m_aTriangles[Tri].Index1].m_Y < m_aVertices[m_aTriangles[Tri].Index3].m_Y
                                 ? m_aVertices[m_aTriangles[Tri].Index1].m_Y
                                 : m_aVertices[m_aTriangles[Tri].Index3].m_Y;
                float MaxY = m_aVertices[m_aTriangles[Tri].Index1].m_Y > m_aVertices[m_aTriangles[Tri].Index3].m_Y
                                 ? m_aVertices[m_aTriangles[Tri].Index1].m_Y
                                 : m_aVertices[m_aTriangles[Tri].Index3].m_Y;

                if (MaxX > CoorsXMin && MinX < CoorsXMax && MaxY > CoorsYMin && MinY < CoorsYMax)
                {
                    AddToQuadsAndTrianglesList(BlockX, BlockY, Tri, QUADSTRIS_TRI);
                }
            }
        }
    }
}

void CWaterLevel::AddToQuadsAndTrianglesList(Int32 BlockX, Int32 BlockY, Int32 Element, UInt32 Type)
{
    if ((m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_EMPTY)
    {
        m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
    }
    else if ((m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_TRI ||
             (m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] >> QUADSTRIS_TYPE_SHIFT) == QUADSTRIS_QUAD)
    {
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList] = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList + 1] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList + 2] = 0;
        m_QuadsAndTrianglesInEachBlock[BlockX][BlockY] = m_ElementsOnQuadsAndTrianglesList | (QUADSTRIS_INDEX << QUADSTRIS_TYPE_SHIFT);
        m_ElementsOnQuadsAndTrianglesList += 3;
    }
    else
    {
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList - 1] = Element | (Type << QUADSTRIS_TYPE_SHIFT);
        m_QuadsAndTrianglesList[m_ElementsOnQuadsAndTrianglesList] = 0;
        m_ElementsOnQuadsAndTrianglesList++;
    }
}

// The `bInInterior == bWaterInInterior` operand order is a (U) form: r15c compiles it and Android's
// `bWaterInInterior == bInInterior` to the same object (code, rows and DWARF byte for byte, the paths masked), so
// libGTASA can't tell them apart, and cl 13 needs ours (Android's order is 4 bytes off from +6a) (fmv, #3403)
void CWaterLevel::MarkQuadsAndPolysToBeRendered(Int32 BlockX, Int32 BlockY, bool bInInterior)
{
    UInt16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
    Int32 Index;
    bool bWaterInInterior;

    // anything else than the four kinds walks the list from wherever Index is, as in the original
    switch (Value >> QUADSTRIS_TYPE_SHIFT)
    {
    case QUADSTRIS_EMPTY:
        return;
    case QUADSTRIS_QUAD:
        if (!m_aQuads[Value & QUADSTRIS_INDEX_MASK].bInvisible)
        {
            bWaterInInterior =
                m_aVertices[m_aQuads[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
            if (bInInterior == bWaterInInterior)
            {
                m_aQuads[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
            }
        }
        return;
    case QUADSTRIS_TRI:
        if (!m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bInvisible)
        {
            bWaterInInterior =
                m_aVertices[m_aTriangles[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
            if (bInInterior == bWaterInInterior)
            {
                m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
            }
        }
        return;
    case QUADSTRIS_INDEX:
        Index = Value & QUADSTRIS_INDEX_MASK;
        break;
    }

    while (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
    {
        Value = m_QuadsAndTrianglesList[Index];
        switch (Value >> QUADSTRIS_TYPE_SHIFT)
        {
        case QUADSTRIS_QUAD:
            if (!m_aQuads[Value & QUADSTRIS_INDEX_MASK].bInvisible)
            {
                bWaterInInterior =
                    m_aVertices[m_aQuads[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                if (bInInterior == bWaterInInterior)
                {
                    m_aQuads[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                }
            }
            break;
        case QUADSTRIS_TRI:
            if (!m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bInvisible)
            {
                bWaterInInterior =
                    m_aVertices[m_aTriangles[Value & QUADSTRIS_INDEX_MASK].Index1].m_P.m_Z > WORLD_INTERIOR_MIN_Z;
                if (bInInterior == bWaterInInterior)
                {
                    m_aTriangles[Value & QUADSTRIS_INDEX_MASK].bToBeRendered = true;
                }
            }
            break;
        }
        Index++;
    }
}

void CWaterLevel::Shutdown()
{
    if (gpWaterTex)
    {
        RwTextureDestroy(gpWaterTex);
        gpWaterTex = NULL;
    }

    if (gpSeaBedTex)
    {
        RwTextureDestroy(gpSeaBedTex);
        gpSeaBedTex = NULL;
    }

    if (gpWaterWakeTex)
    {
        RwTextureDestroy(gpWaterWakeTex);
        gpWaterWakeTex = NULL;
    }
}


// (tails2, 2026-11-14) MATCH: each arm of the three branches sets all three indices (ThirdIndex last in each arm, not
// once after the inner if/else). Read with the jump-list hook (#2539): with a shared `ThirdIndex = Vtx3` after the first
// branch's inner if, its then-arm jumps to that (empty) join first and is only threaded to the stores later, so the
// jump optimiser's first pass sinks the LAST branch's `ThirdIndex = Vtx1` copies into one (`merge sunk` at its then-arm)
// before the first branch's then-arm gets its turn. With the assignment in each arm the first branch's then-arm jumps
// straight to the stores, its `sunk` runs first (instruction order) and takes the one instruction it shares with the
// last branch's else arm, `SecondIndex = Vtx2` (mov edx, edi), sinking it to the end of that arm: the original's
// First, Third, Second order there. The last branch's then-arm `sunk` then merges nothing (`-> 0`), so that arm keeps
// its own `mov eax, esi`, as the original's does (cl adds no store the source lacks, so both arms of the last branch set
// ThirdIndex). The second branch sets it in each arm too (it compiles the same
// either way: the join was copied into the then-arm). Android sets ThirdIndex first in each branch (129 bytes here).
void CWaterLevel::AddWaterLevelTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                        Int32 Y3, CRenPar P3, UInt32 Flags)
{
    if (X1 == X2 && X1 == X3)
        return;
    if (Y1 == Y2 && Y1 == Y3)
        return;

    Int32 Vtx1 = AddWaterLevelVertex(X1, Y1, P1);
    Int32 Vtx2 = AddWaterLevelVertex(X2, Y2, P2);
    Int32 Vtx3 = AddWaterLevelVertex(X3, Y3, P3);

    Int32 FirstIndex, SecondIndex, ThirdIndex;

    if (m_aVertices[Vtx1].m_Y == m_aVertices[Vtx2].m_Y)
    {
        if (m_aVertices[Vtx1].m_X < m_aVertices[Vtx2].m_X)
        {
            FirstIndex = Vtx1;
            SecondIndex = Vtx2;
            ThirdIndex = Vtx3;
        }
        else
        {
            FirstIndex = Vtx2;
            SecondIndex = Vtx1;
            ThirdIndex = Vtx3;
        }
    }
    else if (m_aVertices[Vtx1].m_Y == m_aVertices[Vtx3].m_Y)
    {
        if (m_aVertices[Vtx1].m_X < m_aVertices[Vtx3].m_X)
        {
            FirstIndex = Vtx1;
            SecondIndex = Vtx3;
            ThirdIndex = Vtx2;
        }
        else
        {
            FirstIndex = Vtx3;
            SecondIndex = Vtx1;
            ThirdIndex = Vtx2;
        }
    }
    else
    {
        if (m_aVertices[Vtx2].m_X < m_aVertices[Vtx3].m_X)
        {
            FirstIndex = Vtx2;
            SecondIndex = Vtx3;
            ThirdIndex = Vtx1;
        }
        else
        {
            FirstIndex = Vtx3;
            SecondIndex = Vtx2;
            ThirdIndex = Vtx1;
        }
    }

    m_aTriangles[m_nNumOfWaterTriangles].Index1 = FirstIndex;
    m_aTriangles[m_nNumOfWaterTriangles].Index2 = SecondIndex;
    m_aTriangles[m_nNumOfWaterTriangles].Index3 = ThirdIndex;
    m_aTriangles[m_nNumOfWaterTriangles].bToBeRendered = false;
    if (Flags & 1)
    {
        m_aTriangles[m_nNumOfWaterTriangles].bInvisible = false;
    }
    else
    {
        m_aTriangles[m_nNumOfWaterTriangles].bInvisible = true;
    }
    if (Flags & 2)
    {
        m_aTriangles[m_nNumOfWaterTriangles].bLimitedDepth = true;
    }
    else
    {
        m_aTriangles[m_nNumOfWaterTriangles].bLimitedDepth = false;
    }
    m_nNumOfWaterTriangles++;
}

void CWaterLevel::AddWaterLevelQuad(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3, Int32 Y3,
                                    CRenPar P3, Int32 X4, Int32 Y4, CRenPar P4, UInt32 Flags)
{
    if (X1 == X2 && X1 == X3 && X1 == X4)
        return;
    if (Y1 == Y2 && Y1 == Y3 && Y1 == Y4)
        return;

    Int32 Vtces[4];
    Vtces[0] = AddWaterLevelVertex(X1, Y1, P1);
    Vtces[1] = AddWaterLevelVertex(X2, Y2, P2);
    Vtces[2] = AddWaterLevelVertex(X3, Y3, P3);
    Vtces[3] = AddWaterLevelVertex(X4, Y4, P4);

    Int32 Indices[4], OfMin = 0, OfMax = 0;

#define VY(n) m_aVertices[Vtces[n]].m_Y
    Int16 MinY = (VY(0) < VY(1) ? VY(0) : VY(1)) < (VY(2) < VY(3) ? VY(2) : VY(3)) ? (VY(0) < VY(1) ? VY(0) : VY(1))
                                                                                   : (VY(2) < VY(3) ? VY(2) : VY(3));

    for (Int32 C = 0; C < 4; C++)
    {
        if (m_aVertices[Vtces[C]].m_Y == MinY)
        {
            Indices[OfMin] = Vtces[C];
            OfMin++;
        }
        else
        {
            Indices[OfMax + 2] = Vtces[C];
            OfMax++;
        }
    }

    if (m_aVertices[Indices[0]].m_X > m_aVertices[Indices[1]].m_X)
    {
        Int16 Temp = Indices[0];
        Indices[0] = Indices[1];
        Indices[1] = Temp;
    }
    if (m_aVertices[Indices[2]].m_X > m_aVertices[Indices[3]].m_X)
    {
        Int16 Temp = Indices[2];
        Indices[2] = Indices[3];
        Indices[3] = Temp;
    }

    m_aQuads[m_nNumOfWaterQuads].Index1 = Indices[0];
    m_aQuads[m_nNumOfWaterQuads].Index2 = Indices[1];
    m_aQuads[m_nNumOfWaterQuads].Index3 = Indices[2];
    m_aQuads[m_nNumOfWaterQuads].Index4 = Indices[3];
    m_aQuads[m_nNumOfWaterQuads].bToBeRendered = false;
    if (Flags & 1)
    {
        m_aQuads[m_nNumOfWaterQuads].bInvisible = false;
    }
    else
    {
        m_aQuads[m_nNumOfWaterQuads].bInvisible = true;
    }
    if (Flags & 2)
    {
        m_aQuads[m_nNumOfWaterQuads].bLimitedDepth = true;
    }
    else
    {
        m_aQuads[m_nNumOfWaterQuads].bLimitedDepth = false;
    }
    m_nNumOfWaterQuads++;
}

Int32 CWaterLevel::AddWaterLevelVertex(Int32 X, Int32 Y, CRenPar P)
{
    if (X <= -WORLD_HALF_SIZE)
    {
        X = -WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (X >= WORLD_HALF_SIZE)
    {
        X = WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (Y <= -WORLD_HALF_SIZE)
    {
        Y = -WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }
    if (Y >= WORLD_HALF_SIZE)
    {
        Y = WATER_WORLD_EDGE;
        P.SetOutSideWorldValues();
    }

    for (Int32 C = 0; C < m_nNumOfWaterVertices; C++)
    {
        if (m_aVertices[C].m_X == X && m_aVertices[C].m_Y == Y && m_aVertices[C].m_P.m_Z == P.m_Z)
        {
            return C;
        }
    }

    m_aVertices[m_nNumOfWaterVertices].m_X = X;
    m_aVertices[m_nNumOfWaterVertices].m_Y = Y;
    m_aVertices[m_nNumOfWaterVertices].m_P = P;
    m_nNumOfWaterVertices++;

    return m_nNumOfWaterVertices - 1;
}

void CWaterLevel::AddWaveToResult(float x, float y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl,
                                  CVector *pNormal)
{
    float Val1 = 0.0f, Val2 = 0.0f, Val3 = 0.0f;

    float AlongX = x * 0.5f - CMaths::Floor(x * 0.5f);
    float AlongY = y * 0.5f - CMaths::Floor(y * 0.5f);

    Int32 BaseX = CMaths::Floor(x * 0.5f) * 2.0f;
    Int32 BaseY = CMaths::Floor(y * 0.5f) * 2.0f;

    if (pNormal)
    {
        if (AlongX + AlongY < 1.0f)
        {
            CalculateWavesOnlyForCoordinate(BaseX, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * AlongX + (Val3 - Val1) * AlongY;
            *pNormal = CrossProduct(CVector(2.0f, 0.0f, Val2 - Val1), CVector(0.0f, 2.0f, Val3 - Val1));
            pNormal->Normalise();
        }
        else
        {
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * (1.0f - AlongX) + (Val3 - Val1) * (1.0f - AlongY);
            *pNormal = CrossProduct(CVector(-2.0f, 0.0f, Val2 - Val1), CVector(0.0f, -2.0f, Val3 - Val1));
            pNormal->Normalise();
        }
    }
    else
    {
        if (AlongX + AlongY < 1.0f)
        {
            CalculateWavesOnlyForCoordinate(BaseX, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * AlongX + (Val3 - Val1) * AlongY;
        }
        else
        {
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val1);
            CalculateWavesOnlyForCoordinate(BaseX, BaseY + 2, BigWavesAmpl, SmallWavesAmpl, &Val2);
            CalculateWavesOnlyForCoordinate(BaseX + 2, BaseY, BigWavesAmpl, SmallWavesAmpl, &Val3);
            *pWaterZ += Val1 + (Val2 - Val1) * (1.0f - AlongX) + (Val3 - Val1) * (1.0f - AlongY);
        }
    }
}

void CWaterLevel::AddWaveToResult(Int32 x, Int32 y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl)
{
    CalculateWavesOnlyForCoordinate(x, y, BigWavesAmpl, SmallWavesAmpl, pWaterZ);
}

bool CWaterLevel::GetWaterLevel(float x, float y, float z, float *pWaterZ, bool bForceResult, CVector *pNormal)
{
    float BigWavesAmpl, SmallWavesAmpl;

    if (!GetWaterLevelNoWaves(x, y, z, pWaterZ, &BigWavesAmpl, &SmallWavesAmpl))
    {
        return false;
    }

    if (!bForceResult && *pWaterZ - z > WATER_MAX_DEPTH_BELOW)
    {
        *pWaterZ = 0.0f;
        return false;
    }

    AddWaveToResult(x, y, pWaterZ, BigWavesAmpl, SmallWavesAmpl, pNormal);
    return true;
}

bool CWaterLevel::GetWaterLevelNoWaves(float x, float y, float z, float *pWaterZ, float *pBigWaves, float *pSmallWaves)
{
    Int32 BlockX = CMaths::Floor(WATER_BLOCK_COORD(x));
    Int32 BlockY = CMaths::Floor(WATER_BLOCK_COORD(y));

    if (BlockX < 0 || BlockX >= NUM_WATER_BLOCKS_X || BlockY < 0 || BlockY >= NUM_WATER_BLOCKS_Y)
    {
        *pWaterZ = 0.0f;
        if (pBigWaves)
            *pBigWaves = 1.0f;
        if (pSmallWaves)
            *pSmallWaves = 0.0f;
        return true;
    }

    UInt16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
    Int32 Index;

    // as in MarkQuadsAndPolysToBeRendered, anything else than the four kinds would walk the list from wherever Index is
    switch (Value >> QUADSTRIS_TYPE_SHIFT)
    {
    case QUADSTRIS_EMPTY:
        return false;
    case QUADSTRIS_QUAD:
        if (TestQuadToGetWaterLevel(&m_aQuads[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
            return true;
        return false;
    case QUADSTRIS_TRI:
        if (TestTriangleToGetWaterLevel(&m_aTriangles[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
            return true;
        return false;
    case QUADSTRIS_INDEX:
        Index = Value & QUADSTRIS_INDEX_MASK;
        break;
    }

    while (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
    {
        Value = m_QuadsAndTrianglesList[Index];
        switch (Value >> QUADSTRIS_TYPE_SHIFT)
        {
        case QUADSTRIS_QUAD:
            if (TestQuadToGetWaterLevel(&m_aQuads[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                return true;
            break;
        case QUADSTRIS_TRI:
            if (TestTriangleToGetWaterLevel(&m_aTriangles[Value & QUADSTRIS_INDEX_MASK], x, y, z, pWaterZ, pBigWaves, pSmallWaves))
                return true;
            break;
        }
        Index++;
    }

    return false;
}

bool CWaterLevel::TestQuadToGetWaterLevel(CWaterQuad *pQuad, float x, float y, float z, float *pWaterZ,
                                          float *pBigWaves, float *pSmallWaves)
{
    if (x >= m_aVertices[pQuad->Index1].m_X && x <= m_aVertices[pQuad->Index2].m_X)
    {
        if (y >= m_aVertices[pQuad->Index1].m_Y && y <= m_aVertices[pQuad->Index3].m_Y)
        {
            float AlongX =
                (x - m_aVertices[pQuad->Index1].m_X) / (m_aVertices[pQuad->Index2].m_X - m_aVertices[pQuad->Index1].m_X);
            float AlongY =
                (y - m_aVertices[pQuad->Index1].m_Y) / (m_aVertices[pQuad->Index3].m_Y - m_aVertices[pQuad->Index1].m_Y);

            if (AlongX + AlongY <= 1.0f)
            {
                *pWaterZ = m_aVertices[pQuad->Index1].m_P.m_Z +
                           (m_aVertices[pQuad->Index2].m_P.m_Z - m_aVertices[pQuad->Index1].m_P.m_Z) * AlongX +
                           (m_aVertices[pQuad->Index3].m_P.m_Z - m_aVertices[pQuad->Index1].m_P.m_Z) * AlongY;

                if (pBigWaves)
                {
                    *pBigWaves =
                        m_aVertices[pQuad->Index1].m_P.GetBigWaves() +
                        (m_aVertices[pQuad->Index2].m_P.GetBigWaves() -
                         m_aVertices[pQuad->Index1].m_P.GetBigWaves()) * AlongX +
                        (m_aVertices[pQuad->Index3].m_P.GetBigWaves() -
                         m_aVertices[pQuad->Index1].m_P.GetBigWaves()) * AlongY;
                    *pSmallWaves = m_aVertices[pQuad->Index1].m_P.GetSmallWaves() +
                                   (m_aVertices[pQuad->Index2].m_P.GetSmallWaves() -
                                    m_aVertices[pQuad->Index1].m_P.GetSmallWaves()) * AlongX +
                                   (m_aVertices[pQuad->Index3].m_P.GetSmallWaves() -
                                    m_aVertices[pQuad->Index1].m_P.GetSmallWaves()) * AlongY;
                    if (*pWaterZ - WATER_LIMITED_DEPTH > z && pQuad->bLimitedDepth)
                        return false;
                    if (*pWaterZ + WATER_MAX_HEIGHT_ABOVE < z)
                        return false;
                }
            }
            else
            {
                *pWaterZ = m_aVertices[pQuad->Index4].m_P.m_Z +
                           (m_aVertices[pQuad->Index3].m_P.m_Z - m_aVertices[pQuad->Index4].m_P.m_Z) * (1.0f - AlongX) +
                           (m_aVertices[pQuad->Index2].m_P.m_Z - m_aVertices[pQuad->Index4].m_P.m_Z) * (1.0f - AlongY);

                if (pBigWaves)
                {
                    *pBigWaves =
                        m_aVertices[pQuad->Index4].m_P.GetBigWaves() +
                        (m_aVertices[pQuad->Index3].m_P.GetBigWaves() -
                         m_aVertices[pQuad->Index4].m_P.GetBigWaves()) * (1.0f - AlongX) +
                        (m_aVertices[pQuad->Index2].m_P.GetBigWaves() -
                         m_aVertices[pQuad->Index4].m_P.GetBigWaves()) * (1.0f - AlongY);
                    *pSmallWaves = m_aVertices[pQuad->Index4].m_P.GetSmallWaves() +
                                   (m_aVertices[pQuad->Index3].m_P.GetSmallWaves() -
                                    m_aVertices[pQuad->Index4].m_P.GetSmallWaves()) * (1.0f - AlongX) +
                                   (m_aVertices[pQuad->Index2].m_P.GetSmallWaves() -
                                    m_aVertices[pQuad->Index4].m_P.GetSmallWaves()) * (1.0f - AlongY);
                    if (*pWaterZ - WATER_LIMITED_DEPTH > z && pQuad->bLimitedDepth)
                        return false;
                    if (*pWaterZ + WATER_MAX_HEIGHT_ABOVE < z)
                        return false;
                }
            }
            return true;
        }
    }

    return false;
}

bool CWaterLevel::TestTriangleToGetWaterLevel(CWaterTriangle *pTriangle, float x, float y, float z, float *pWaterZ,
                                              float *pBigWaves, float *pSmallWaves)
{
    float MinY, MaxY;

    if (x >= m_aVertices[pTriangle->Index1].m_X && x <= m_aVertices[pTriangle->Index2].m_X)
    {
        if (m_aVertices[pTriangle->Index1].m_Y < m_aVertices[pTriangle->Index3].m_Y)
        {
            MinY = m_aVertices[pTriangle->Index1].m_Y;
            MaxY = m_aVertices[pTriangle->Index3].m_Y;
        }
        else
        {
            MinY = m_aVertices[pTriangle->Index3].m_Y;
            MaxY = m_aVertices[pTriangle->Index1].m_Y;
        }

        if (y >= MinY && y <= MaxY)
        {
            float AlongX = (x - m_aVertices[pTriangle->Index1].m_X) /
                           (m_aVertices[pTriangle->Index2].m_X - m_aVertices[pTriangle->Index1].m_X);
            float AlongY = (y - m_aVertices[pTriangle->Index1].m_Y) /
                           (m_aVertices[pTriangle->Index3].m_Y - m_aVertices[pTriangle->Index1].m_Y);

            if (m_aVertices[pTriangle->Index1].m_X == m_aVertices[pTriangle->Index3].m_X)
            {
                if (AlongX + AlongY <= 1.0f)
                {
                    *pWaterZ =
                        m_aVertices[pTriangle->Index1].m_P.m_Z +
                        (m_aVertices[pTriangle->Index2].m_P.m_Z - m_aVertices[pTriangle->Index1].m_P.m_Z) * AlongX +
                        (m_aVertices[pTriangle->Index3].m_P.m_Z - m_aVertices[pTriangle->Index1].m_P.m_Z) * AlongY;

                    if (pBigWaves)
                    {
                        *pBigWaves = m_aVertices[pTriangle->Index1].m_P.GetBigWaves() +
                                     (m_aVertices[pTriangle->Index2].m_P.GetBigWaves() -
                                      m_aVertices[pTriangle->Index1].m_P.GetBigWaves()) * AlongX +
                                     (m_aVertices[pTriangle->Index3].m_P.GetBigWaves() -
                                      m_aVertices[pTriangle->Index1].m_P.GetBigWaves()) * AlongY;
                        *pSmallWaves = m_aVertices[pTriangle->Index1].m_P.GetSmallWaves() +
                                       (m_aVertices[pTriangle->Index2].m_P.GetSmallWaves() -
                                        m_aVertices[pTriangle->Index1].m_P.GetSmallWaves()) * AlongX +
                                       (m_aVertices[pTriangle->Index3].m_P.GetSmallWaves() -
                                        m_aVertices[pTriangle->Index1].m_P.GetSmallWaves()) * AlongY;
                    }
                }
                else
                {
                    return false;
                }
            }
            else
            {
                if (AlongX >= AlongY)
                {
                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2503).
                    // libGTASA's columns (1521: `*` at 91, the `-` of `1.0f - AlongX` at 99) put
                    // `(1.0f - AlongX)` in place, after the difference, and the DWARF has no such local. The original
                    // computes it first and multiplies it in deep on the x87 stack (`fmul st(2)`, after the AlongY
                    // term), which only a named float local gives here (PR #2084's rule; in place it's 76 bytes off,
                    // with Android's early returns and a tail in each arm 90); the waves below reuse the same register
                    float OneMinusAlongX = 1.0f - AlongX;
                    *pWaterZ =
                        m_aVertices[pTriangle->Index2].m_P.m_Z +
                        (m_aVertices[pTriangle->Index1].m_P.m_Z -
                         m_aVertices[pTriangle->Index2].m_P.m_Z) * OneMinusAlongX +
                        (m_aVertices[pTriangle->Index3].m_P.m_Z - m_aVertices[pTriangle->Index2].m_P.m_Z) * AlongY;

                    if (pBigWaves)
                    {
                        *pBigWaves = m_aVertices[pTriangle->Index2].m_P.GetBigWaves() +
                                     (m_aVertices[pTriangle->Index1].m_P.GetBigWaves() -
                                      m_aVertices[pTriangle->Index2].m_P.GetBigWaves()) * (1.0f - AlongX) +
                                     (m_aVertices[pTriangle->Index3].m_P.GetBigWaves() -
                                      m_aVertices[pTriangle->Index2].m_P.GetBigWaves()) * AlongY;
                        *pSmallWaves = m_aVertices[pTriangle->Index2].m_P.GetSmallWaves() +
                                       (m_aVertices[pTriangle->Index1].m_P.GetSmallWaves() -
                                        m_aVertices[pTriangle->Index2].m_P.GetSmallWaves()) * (1.0f - AlongX) +
                                       (m_aVertices[pTriangle->Index3].m_P.GetSmallWaves() -
                                        m_aVertices[pTriangle->Index2].m_P.GetSmallWaves()) * AlongY;
                    }
                }
                else
                {
                    return false;
                }
            }

            if (*pWaterZ - WATER_LIMITED_DEPTH > z && pTriangle->bLimitedDepth)
                return false;
            if (*pWaterZ + WATER_MAX_HEIGHT_ABOVE < z)
                return false;
            return true;
        }
    }

    return false;
}

bool CWaterLevel::TestLineAgainstWater(CVector StartCoors, CVector EndCoors, CVector *pPenetrationPoint)
{
    CVector MinCoors(CMaths::Min(StartCoors.x, EndCoors.x), CMaths::Min(StartCoors.y, EndCoors.y),
                     CMaths::Min(StartCoors.z, EndCoors.z));
    CVector MaxCoors(CMaths::Max(StartCoors.x, EndCoors.x), CMaths::Max(StartCoors.y, EndCoors.y),
                     CMaths::Max(StartCoors.z, EndCoors.z));

    Int32 BlockMinX = WATER_BLOCK_COORD(MinCoors.x);
    Int32 BlockMinY = WATER_BLOCK_COORD(MinCoors.y);
    Int32 BlockMaxX = WATER_BLOCK_COORD(MaxCoors.x);
    Int32 BlockMaxY = WATER_BLOCK_COORD(MaxCoors.y);

    for (Int32 BlockX = BlockMinX; BlockX <= BlockMaxX; BlockX++)
    {
        for (Int32 BlockY = BlockMinY; BlockY <= BlockMaxY; BlockY++)
        {
            if (BlockX < 0 || BlockX >= NUM_WATER_BLOCKS_X || BlockY < 0 || BlockY >= NUM_WATER_BLOCKS_Y)
            {
                if (MinCoors.z < 0.0f && MaxCoors.z > 0.0f)
                {
                    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3464).
                    // fabsf is contradicted: libGTASA's DWARF has CMaths::Abs inlined here (1583),
                    // which moves cl's frame slots (from +127)
                    *pPenetrationPoint =
                        StartCoors + fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z) * (EndCoors - StartCoors);
                    if (BlockX == (Int32)WATER_BLOCK_COORD(pPenetrationPoint->x) &&
                        BlockY == (Int32)WATER_BLOCK_COORD(pPenetrationPoint->y))
                    {
                        return true;
                    }
                }
            }
            else
            {
                UInt16 Value = m_QuadsAndTrianglesInEachBlock[BlockX][BlockY];
                Int32 Index = -1;

                switch (Value >> QUADSTRIS_TYPE_SHIFT)
                {
                case QUADSTRIS_EMPTY:
                    break;
                case QUADSTRIS_QUAD:
                {
                    CWaterQuad *pQ = &m_aQuads[Value & QUADSTRIS_INDEX_MASK];
                    if (StartCoors.z * EndCoors.z < 0.0f)
                    {
                        *pPenetrationPoint = StartCoors + fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z) * (EndCoors - StartCoors);
                        if (pPenetrationPoint->x >= m_aVertices[pQ->Index1].m_X &&
                            pPenetrationPoint->x <= m_aVertices[pQ->Index2].m_X &&
                            pPenetrationPoint->y >= m_aVertices[pQ->Index1].m_Y &&
                            pPenetrationPoint->y <= m_aVertices[pQ->Index3].m_Y)
                        {
                            return true;
                        }
                    }
                    break;
                }
                case QUADSTRIS_INDEX:
                    Index = Value & QUADSTRIS_INDEX_MASK;
                    break;
                }

                if (Index >= 0)
                {
                    while ((m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT) != QUADSTRIS_EMPTY)
                    {
                        switch (m_QuadsAndTrianglesList[Index] >> QUADSTRIS_TYPE_SHIFT)
                        {
                        case QUADSTRIS_QUAD:
                        {
                            CWaterQuad *pQ = &m_aQuads[m_QuadsAndTrianglesList[Index] & QUADSTRIS_INDEX_MASK];
                            if (StartCoors.z * EndCoors.z < 0.0f)
                            {
                                *pPenetrationPoint = StartCoors + (EndCoors - StartCoors) * (fabsf(StartCoors.z) / (MaxCoors.z - MinCoors.z));
                                if (pPenetrationPoint->x >= m_aVertices[pQ->Index1].m_X &&
                                    pPenetrationPoint->x <= m_aVertices[pQ->Index2].m_X &&
                                    pPenetrationPoint->y >= m_aVertices[pQ->Index1].m_Y &&
                                    pPenetrationPoint->y <= m_aVertices[pQ->Index3].m_Y)
                                {
                                    return true;
                                }
                            }
                            break;
                        }
                        }
                        Index++;
                    }
                }
            }
        }
    }

    return false;
}

bool IsOnScreen(const CVector &In, float Radius, bool ClipFarPlane)
{
    float nearClip = RwCameraGetNearClipPlane(Scene.camera);
    float farClip = RwCameraGetFarClipPlane(Scene.camera);
    RwMatrix *camMatrix = &Scene.camera->viewMatrix;

    CVector vecResult;

    // Android's `CMatrix(camMatrix, false) * In` as an implicit conversion (matrix.h's default argument): cl pushes its
    // temporary with `lea`, as the original does, where `CMatrix(camMatrix, false)`, `CMatrix(camMatrix)` and
    // `(CMatrix)camMatrix` all pass the constructor's eax
    vecResult = camMatrix * In;

    if (vecResult.z > nearClip - Radius && (vecResult.z < farClip || !ClipFarPlane))
        return true;

    return false;
}

void CWaterLevel::PreRenderWater()
{
    if (!CGame::CanSeeWaterFromCurrArea())
        return;

    ScanThroughBlocks();

    if ((CTimer::m_FrameCounter & WATER_FLOW_FRAME_MASK) == WATER_FLOW_FRAME)
    {
        FindNearestWaterAndItsFlow();
    }

    float MaxChange = CTimer::GetTimeStep() * WATER_FLOW_CHANGE_RATE;
    float Diff = m_CurrentDesiredFlowX - m_CurrentFlowX;
    if (ABS(Diff) < MaxChange)
    {
        m_CurrentFlowX = m_CurrentDesiredFlowX;
    }
    else if (Diff < 0.0f)
    {
        m_CurrentFlowX -= MaxChange;
    }
    else
    {
        m_CurrentFlowX += MaxChange;
    }

    Diff = m_CurrentDesiredFlowY - m_CurrentFlowY;
    if (ABS(Diff) < MaxChange)
    {
        m_CurrentFlowY = m_CurrentDesiredFlowY;
    }
    else if (Diff < 0.0f)
    {
        m_CurrentFlowY -= MaxChange;
    }
    else
    {
        m_CurrentFlowY += MaxChange;
    }

    HandleBeachToysStuff();
}

void CWaterLevel::RenderSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY, float MaxY)
{
    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], MinX * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], MinY * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0],
                       (BlockX + MinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                       (BlockY + MinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], WATER_SEABED_GREY, WATER_SEABED_GREY,
                        WATER_SEABED_GREY, 255);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], MinX * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], MaxY * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1],
                       (BlockX + MinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                       (BlockY + MaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], WATER_SEABED_GREY, WATER_SEABED_GREY,
                        WATER_SEABED_GREY, 255);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], MaxX * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], MinY * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2],
                       (BlockX + MaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                       (BlockY + MinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], WATER_SEABED_GREY, WATER_SEABED_GREY,
                        WATER_SEABED_GREY, 255);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], MaxX * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], MaxY * WATER_SEABED_TEXTURE_SCALE);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3],
                       (BlockX + MaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                       (BlockY + MaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], WATER_SEABED_GREY, WATER_SEABED_GREY,
                        WATER_SEABED_GREY, 255);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += WATER_QUAD_VERTICES;
    TempBufferIndicesStored += WATER_QUAD_INDICES;
}

void CWaterLevel::RenderDetailedSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY,
                                              float MaxY)
{
    const Int32 DivideX = MAX(1, (Int32)((MaxX - MinX) * 4.0f));
    const Int32 DivideY = MAX(1, (Int32)((MaxY - MinY) * 4.0f));

    for (Int32 X = 0; X < DivideX; X++)
    {
        for (Int32 Y = 0; Y < DivideY; Y++)
        {
            const float LMinX = MinX + (MaxX - MinX) * X / DivideX;
            const float LMaxX = MinX + (MaxX - MinX) * (X + 1) / DivideX;
            const float LMinY = MinY + (MaxY - MinY) * Y / DivideY;
            const float LMaxY = MinY + (MaxY - MinY) * (Y + 1) / DivideY;

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], LMinX * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], LMinY * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0],
                               (BlockX + LMinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                               (BlockY + LMinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], WATER_SEABED_GREY,
                                WATER_SEABED_GREY, WATER_SEABED_GREY, 255);

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], LMinX * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], LMaxY * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1],
                               (BlockX + LMinX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                               (BlockY + LMaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], WATER_SEABED_GREY,
                                WATER_SEABED_GREY, WATER_SEABED_GREY, 255);

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], LMaxX * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], LMinY * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2],
                               (BlockX + LMaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                               (BlockY + LMinY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], WATER_SEABED_GREY,
                                WATER_SEABED_GREY, WATER_SEABED_GREY, 255);

            RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], LMaxX * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], LMaxY * WATER_SEABED_TEXTURE_SCALE);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3],
                               (BlockX + LMaxX) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                               (BlockY + LMaxY) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, -WATER_SEABED_DEPTH);
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], WATER_SEABED_GREY,
                                WATER_SEABED_GREY, WATER_SEABED_GREY, 255);

            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
            TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

            TempBufferVerticesStored += WATER_QUAD_VERTICES;
            TempBufferIndicesStored += WATER_QUAD_INDICES;
        }
    }
}

// PC's texture shifts and water colour


void CWaterLevel::RenderWater()
{
    if (!CGame::CanSeeWaterFromCurrArea())
        return;

    SetCameraRange();

    DefinedState();

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, gpSeaBedRaster);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, 0);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    for (Int32 Block = 0; Block < m_NumBlocksOutsideWorldToBeRendered; Block++)
    {
        Int32 BlockX = m_BlocksToBeRenderedOutsideWorldX[Block];
        Int32 BlockY = m_BlocksToBeRenderedOutsideWorldY[Block];
        // unused, as libGTASA's TweakDist, Mode, Sh1 and R: their DWARF DIEs are the subprogram's own and come
        // before Arg's, which has a location, so they are statics (TweakDist's line 2142 is inside this loop)
        static float TweakDist;
#if defined(PLATFORM_PSP)
        bool bDetailed = false;
#else
        bool bDetailed = (TheCamera.GetPosition() -
                          CVector((BlockX + 0.5f) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE,
                                  (BlockY + 0.5f) * WATER_BLOCK_SIZE_F - WORLD_HALF_SIZE, 0.0f))
                             .Magnitude2D() < fDetailedSeaBedDist;
#endif
        bool bBlockOne = true;
        bool bBlockTwo = false;
        float BlockOneXMin = 0.0f, BlockOneXMax = 1.0f;
        float BlockOneYMin = 0.0f, BlockOneYMax = 1.0f;
        float BlockTwoXMin = 0.0f, BlockTwoXMax = 1.0f;
        float BlockTwoYMin = 0.0f, BlockTwoYMax = 1.0f;

        if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_WATER_BLOCKS_X && BlockY < NUM_WATER_BLOCKS_Y)
        {
            bBlockOne = false;
            bBlockTwo = false;
            if (BlockX == 0)
            {
                bBlockOne = true;
                BlockOneXMax = 0.04f;
            }
            else if (BlockX == NUM_WATER_BLOCKS_X - 1)
            {
                bBlockOne = true;
                BlockOneXMin = 0.96f;
                BlockOneXMax = 1.0f;
            }
            if (BlockY == 0)
            {
                bBlockTwo = true;
                BlockTwoYMax = 0.04f;
            }
            else if (BlockY == NUM_WATER_BLOCKS_Y - 1)
            {
                bBlockTwo = true;
                BlockTwoYMin = 0.96f;
                BlockTwoYMax = 1.0f;
            }
        }

        if (bBlockOne)
        {
            if (bDetailed)
                RenderDetailedSeaBedSegment(BlockX, BlockY, BlockOneXMin, BlockOneXMax, BlockOneYMin, BlockOneYMax);
            else
                RenderSeaBedSegment(BlockX, BlockY, BlockOneXMin, BlockOneXMax, BlockOneYMin, BlockOneYMax);
        }

        if (bBlockTwo)
        {
            if (bDetailed)
                RenderDetailedSeaBedSegment(BlockX, BlockY, BlockTwoXMin, BlockTwoXMax, BlockTwoYMin, BlockTwoYMax);
            else
                RenderSeaBedSegment(BlockX, BlockY, BlockTwoXMin, BlockTwoXMax, BlockTwoYMin, BlockTwoYMax);
        }
    }

    RenderAndEmptyRenderBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);

    static Int32 Mode;

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)nWaterTextureAddress);

    static float Sh1;

    CurrentTextureShiftU += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowX * WATER_TEXTURE_SCALE;
    CurrentTextureShiftV += CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowY * WATER_TEXTURE_SCALE;
    if (CurrentTextureShiftU > 1.0f)
        CurrentTextureShiftU -= 1.0f;
    if (CurrentTextureShiftV > 1.0f)
        CurrentTextureShiftV -= 1.0f;

    CurrentTextureShiftSecondU +=
        CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowX * WATER_SECOND_TEXTURE_SCALE;
    CurrentTextureShiftSecondV +=
        CTimer::GetTimeStep() * fTextureScrollSpeed * m_CurrentFlowY * WATER_SECOND_TEXTURE_SCALE;
    if (CurrentTextureShiftSecondU > 1.0f)
        CurrentTextureShiftSecondU -= 1.0f;
    if (CurrentTextureShiftSecondV > 1.0f)
        CurrentTextureShiftSecondV -= 1.0f;

    float Arg = (CTimer::GetTimeInMilliseconds() & (WATER_TEXTURE_WOBBLE_PERIOD - 1)) *
                (TWOPI / WATER_TEXTURE_WOBBLE_PERIOD_F);
    TextureShiftU = CurrentTextureShiftU + CMaths::Sin(Arg) * CWeather::Wavyness * WATER_TEXTURE_SCALE;
    TextureShiftV = CurrentTextureShiftV + CMaths::Cos(Arg) * CWeather::Wavyness * WATER_TEXTURE_SCALE;
    Arg = (CTimer::GetTimeInMilliseconds() & (WATER_SECOND_WOBBLE_PERIOD - 1)) * (TWOPI / WATER_SECOND_WOBBLE_PERIOD_F);
    TextureShiftSecondU = CurrentTextureShiftSecondU;
    TextureShiftSecondV = CurrentTextureShiftSecondV + CMaths::Cos(Arg) * WATER_SECOND_TEXTURE_SCALE * 0.6f;

    static float R;

    TextureShiftHighLightU = CGeneral::GetRandomNumberInRange(0.0f, fHighLightRandomRange);
    TextureShiftHighLightV = CGeneral::GetRandomNumberInRange(0.0f, fHighLightRandomRange);
    TextureShiftHighLightU += CMaths::Sin(Arg) * TEXTURE_SCALE_HIGHLIGHT;
    TextureShiftHighLightV += CMaths::Cos(Arg) * TEXTURE_SCALE_HIGHLIGHT;

    WaterColor.red = CTimeCycle::GetWaterRed();
    WaterColor.green = CTimeCycle::GetWaterGreen();
    WaterColor.blue = CTimeCycle::GetWaterBlue();

    WaterColorDebug = WaterColor;

#if defined(PLATFORM_PSP)
    // one flat water layer with the full time-cycle water alpha instead of PC's two blended layers
    AlphaSecond = 0;
    AlphaMain = (UInt8)CTimeCycle::GetWaterAlpha();
#else
    AlphaSecond = CTimeCycle::GetWaterAlpha() * 0.5f;
    Int32 Alpha = (AlphaSecond << 8) / (256 - AlphaSecond);
    AlphaMain = 255;
    if (Alpha <= 255)
        AlphaMain = Alpha;
#endif

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, gpWaterRaster);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    for (Int32 Poly = 0; Poly < m_nNumOfWaterTriangles; Poly++)
    {
        if (m_aTriangles[Poly].bToBeRendered)
        {
            RenderWaterTriangle(m_aVertices[m_aTriangles[Poly].Index1].m_X, m_aVertices[m_aTriangles[Poly].Index1].m_Y,
                                m_aVertices[m_aTriangles[Poly].Index1].m_P, m_aVertices[m_aTriangles[Poly].Index2].m_X,
                                m_aVertices[m_aTriangles[Poly].Index2].m_Y, m_aVertices[m_aTriangles[Poly].Index2].m_P,
                                m_aVertices[m_aTriangles[Poly].Index3].m_X, m_aVertices[m_aTriangles[Poly].Index3].m_Y,
                                m_aVertices[m_aTriangles[Poly].Index3].m_P);
            m_aTriangles[Poly].bToBeRendered = false;
        }
    }

    for (Int32 Quad = 0; Quad < m_nNumOfWaterQuads; Quad++)
    {
        if (m_aQuads[Quad].bToBeRendered)
        {
            if (bViewPolys)
            {
                WaterColor.red = 255.0f * ((Quad & 15) / 16.0f);
                WaterColor.green = 255.0f * (((Quad / 16) & 15) / 16.0f);
                WaterColor.blue = 255.0f * (((Quad / 256) & 15) / 16.0f);
                WaterColor.alpha = CTimeCycle::GetWaterAlpha();
                WaterColorDebug = WaterColor;
            }
            RenderWaterRectangle(m_aVertices[m_aQuads[Quad].Index1].m_X, m_aVertices[m_aQuads[Quad].Index2].m_X,
                                 m_aVertices[m_aQuads[Quad].Index1].m_Y, m_aVertices[m_aQuads[Quad].Index3].m_Y,
                                 m_aVertices[m_aQuads[Quad].Index1].m_P, m_aVertices[m_aQuads[Quad].Index2].m_P,
                                 m_aVertices[m_aQuads[Quad].Index3].m_P, m_aVertices[m_aQuads[Quad].Index4].m_P);
            m_aQuads[Quad].bToBeRendered = false;
        }
    }

    for (Int32 Block = 0; Block < m_NumBlocksOutsideWorldToBeRendered; Block++)
    {
        if (m_BlocksToBeRenderedOutsideWorldX[Block] < 0 || m_BlocksToBeRenderedOutsideWorldX[Block] >= NUM_WATER_BLOCKS_X ||
            m_BlocksToBeRenderedOutsideWorldY[Block] < 0 || m_BlocksToBeRenderedOutsideWorldY[Block] >= NUM_WATER_BLOCKS_Y)
        {
            RenderWaterRectangle(m_BlocksToBeRenderedOutsideWorldX[Block] * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                                 (m_BlocksToBeRenderedOutsideWorldX[Block] + 1) * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                                 m_BlocksToBeRenderedOutsideWorldY[Block] * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                                 (m_BlocksToBeRenderedOutsideWorldY[Block] + 1) * WATER_BLOCK_SIZE - WORLD_HALF_SIZE,
                                 CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f), CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f),
                                 CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f), CRenPar(0.0f, 1.0f, 0.0f, 0.0f, 0.0f));
        }
    }

    RenderAndEmptyRenderBuffer();

    RenderBoatWakes();

    DefinedState();
}

void CWaterLevel::BlockHit(Int32 BlockX, Int32 BlockY)
{
    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_WATER_BLOCKS_X && BlockY < NUM_WATER_BLOCKS_Y)
    {
        MarkQuadsAndPolysToBeRendered(BlockX, BlockY, CGame::currArea != AREA_MAIN_MAP);
    }

    if (BlockX <= 0 || BlockY <= 0 || BlockX >= NUM_WATER_BLOCKS_X - 1 || BlockY >= NUM_WATER_BLOCKS_Y - 1)
    {
        if (m_NumBlocksOutsideWorldToBeRendered < MAX_WATER_BLOCKS_OUTSIDE_WORLD)
        {
            m_BlocksToBeRenderedOutsideWorldX[m_NumBlocksOutsideWorldToBeRendered] = BlockX;
            m_BlocksToBeRenderedOutsideWorldY[m_NumBlocksOutsideWorldToBeRendered] = BlockY;
            m_NumBlocksOutsideWorldToBeRendered++;
        }
    }
}

void CWaterLevel::ScanThroughBlocks()
{
    Int32 C;

    m_NumBlocksOutsideWorldToBeRendered = 0;

    const RwV2d *pVw = &TheCamera.m_pRwCamera->viewWindow;
    float farPlane = RwCameraGetFarClipPlane(TheCamera.m_pRwCamera);
    RwV3d frustumPoints[WATER_FRUSTUM_POINTS] = {{-pVw->x * farPlane, pVw->y * farPlane, farPlane},
                              {pVw->x * farPlane, pVw->y * farPlane, farPlane},
                              {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
                              {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
                              {0.0f, 0.0f, 0.0f}};

    RwV2d FrustumPoints[WATER_FRUSTUM_POINTS];
    RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);

    RwV3dTransformPoints(frustumPoints, frustumPoints, WATER_FRUSTUM_POINTS, pMatrix);

    for (C = 0; C < WATER_FRUSTUM_POINTS; C++)
    {
        FrustumPoints[C].x = WATER_BLOCK_COORD(frustumPoints[C].x);
        FrustumPoints[C].y = WATER_BLOCK_COORD(frustumPoints[C].y);
    }

    CWorldScan::ScanWorld(FrustumPoints, WATER_FRUSTUM_POINTS, BlockHit);
}

inline float FindWaveMultiplierFromDistToCam(float DistToCam)
{
    float Result = 1.0f;  // full waves close to the camera, fading out over the last quarter of DETAILEDWATERDIST

    DistToCam /= DETAILEDWATERDIST;

    if (DistToCam > 1.0f)
    {
        Result = 0.0f;
    }
    else if (DistToCam > 0.75f)
    {
        Result = (1.0f - DistToCam) * 4.0f;
    }

    return Result;
}

// (src9, 2026-11-13) Matches, and so does its caller RenderHighDetailWaterTriangle_OneLayer (6e8780) with this body in
// the file. cl 13 notes what a function does with each pointer parameter and uses it in its callers: one that's only
// stored through (`*p = ...`) lets the caller treat its local as a plain one after the call, so 6e8780 dropped the
// dead `Shading = 0.577f` store and packed its frame 4 bytes smaller (Shading sharing BigWaves's slot). Copying
// pResultShading anywhere (a reference or a pointer local) or reading *pResultShading, even into a dead local, marks
// it as more than stored through, and the caller keeps Shading in memory as the original does (fmy: a live read back
// into the result changes this function's code; a dead read into Android's unused Shad1/Shad2 works too, but is dead
// code; the reference is what's used, hdr).
// pResultHighLight is read back already (the second line), so it needs nothing. Before (tinyV, 2026-11-12): it matched
// on its own with Android's highlight, DotProduct(CVector(0.577f, ...), *pNormal) (since Vector.h brackets
// DotProduct's sum, #1988), but any body here moved the caller's frame.
// (ntiny, 2026-11-12) The original reads 0.577 at 872004 in the file's own .rdata, which the shading's factored
// multiply reads too.
void CWaterLevel::CalculateWavesForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                              float *pResultHeight, float *pResultShading, float *pResultHighLight,
                                              CVector *pNormal)
{
    float Mult, ArgToSinus, CalculatedCos;

    if (X < 0)
        X = -X;
    if (Y < 0)
        Y = -Y;

    Mult = MultX[(X / 2) & 7] * MultY[(Y / 2) & 7];

    Mult *= CWeather::Wavyness;

    // The cosines are the table read a quarter turn on, written out: the original has no copy of an inline doing it
    // (#3901), and CMaths::CosTabel's bracketed product is 7 bytes off here (#3322). The bracket round the read keeps
    // it a factor of its own, as an inlined call's result is, so the products are taken onto it
    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_BIG_WAVES_PERIOD) *
                     (TWOPI / WATER_BIG_WAVES_PERIOD_F) +
                 X * (TWOPI / WATER_BIG_WAVES_LENGTH) + Y * (TWOPI / WATER_BIG_WAVES_LENGTH);
    *pResultHeight += Mult * BigWavesMult * BigWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * BigWavesMult * BigWavesAmpl * (TWOPI / WATER_BIG_WAVES_LENGTH) *
                    (CMaths::ms_SinTable[(Int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal = CVector(-CalculatedCos, -CalculatedCos, 1.0f);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_SMALL_WAVES1_PERIOD) *
                     (TWOPI / WATER_SMALL_WAVES1_PERIOD_F) +
                 X * (TWOPI / WATER_SMALL_WAVES1_LENGTH_X) + Y * (TWOPI / WATER_SMALL_WAVES1_LENGTH_Y);
    *pResultHeight += Mult * SmallWavesMult1 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * SmallWavesMult1 * SmallWavesAmpl * (TWOPI / WATER_SMALL_WAVES1_LENGTH_X) *
                    (CMaths::ms_SinTable[(Int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal += CVector(CalculatedCos, CalculatedCos, 0.0f);

    ArgToSinus =
        ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_SMALL_WAVES2_PERIOD) *
            (TWOPI / WATER_SMALL_WAVES2_PERIOD_F) + Y * (TWOPI / WATER_SMALL_WAVES2_LENGTH);
    *pResultHeight += Mult * SmallWavesMult2 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
    CalculatedCos = Mult * SmallWavesMult2 * SmallWavesAmpl * (TWOPI / WATER_SMALL_WAVES2_LENGTH) *
                    (CMaths::ms_SinTable[(Int32)(ArgToSinus * SIN_TABLE_SIZE / TWOPI + SIN_TABLE_SIZE / 4) & 0xff]);
    *pNormal += CVector(CalculatedCos, 0.0f, 0.0f);

    pNormal->Normalise();

    // the shading through a reference, so that the caller sees pResultShading as more than stored through (see above).
    // libGTASA's DWARF has Shad1 and Shad2 here (2614/2615), ahead of the parameters with no location, so unused
    // function-local statics; PC's bytes need neither
    float &Shading = *pResultShading;

    // the macro, not Android's CMaths::Max: the original's DWARF has the DotProduct inlined on this line but no Max
    Shading = MAX(0.0f, DotProduct(CVector(WATER_SUN_DIR, WATER_SUN_DIR, WATER_SUN_DIR), *pNormal)) * fShadingScale +
              fShadingOffset;
    *pResultHighLight = DotProduct(CVector(WATER_SUN_DIR, WATER_SUN_DIR, WATER_SUN_DIR), *pNormal);
    const float Val1 = 8.0f;
    const float Val2 = 5.0f;
    *pResultHighLight = CWeather::SunGlare * CLAMP(*pResultHighLight * Val1 - Val2, 0.0f, 0.99f);
}

void CWaterLevel::CalculateWavesOnlyForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                                  float *pResultHeight)
{
    float Mult, ArgToSinus;

    if (X < 0)
        X = -X;
    if (Y < 0)
        Y = -Y;

    Mult = MultX[(X / 2) & 7] * MultY[(Y / 2) & 7];

    Mult *= CWeather::Wavyness;

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_BIG_WAVES_PERIOD) *
                     (TWOPI / WATER_BIG_WAVES_PERIOD_F) +
                 X * (TWOPI / WATER_BIG_WAVES_LENGTH) + Y * (TWOPI / WATER_BIG_WAVES_LENGTH);
    *pResultHeight += Mult * BigWavesMult * BigWavesAmpl * CMaths::SinTabel(ArgToSinus);

    ArgToSinus = ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_SMALL_WAVES1_PERIOD) *
                     (TWOPI / WATER_SMALL_WAVES1_PERIOD_F) +
                 X * (TWOPI / WATER_SMALL_WAVES1_LENGTH_X) + Y * (TWOPI / WATER_SMALL_WAVES1_LENGTH_Y);
    *pResultHeight += Mult * SmallWavesMult1 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);

    ArgToSinus =
        ((CTimer::GetTimeInMilliseconds() - m_nWaterTimeOffset) % WATER_SMALL_WAVES2_PERIOD) *
            (TWOPI / WATER_SMALL_WAVES2_PERIOD_F) + Y * (TWOPI / WATER_SMALL_WAVES2_LENGTH);
    *pResultHeight += Mult * SmallWavesMult2 * SmallWavesAmpl * CMaths::SinTabel(ArgToSinus);
}

// PC draws the second layer too, and counts the vertices from 1
void CWaterLevel::RenderHighDetailWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                Int32 X3, Int32 Y3, CRenPar P3)
{
    CVector CenterPos = CVector((X1 + X2 + X3) * 0.3333333f, (Y1 + Y2 + Y3) * 0.3333333f, P1.m_Z);
    if (!TheCamera.IsSphereVisible(CenterPos, (X2 - X1) * 0.71f))
        return;

    Int32 SizeInPolys = (X2 - X1) / 2;

    Int32 PolysNeeded = SizeInPolys * SizeInPolys;
    Int32 VerticesNeeded = 0;
    for (Int32 C = 1; C <= SizeInPolys + 1; C++)
    {
        VerticesNeeded += C;
    }

    if (PolysNeeded * WATER_TRI_INDICES >= TEMPBUFFERINDEXSIZE || VerticesNeeded >= TEMPBUFFERVERTSIZE)
    {
        SplitWaterTriangleAlongXLine(X1 + 2 * (SizeInPolys / 2), X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderHighDetailWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_MAIN, PolysNeeded,
                                           VerticesNeeded, SizeInPolys);
    RenderHighDetailWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_SECOND, PolysNeeded,
                                           VerticesNeeded, SizeInPolys);
}
void CWaterLevel::RenderHighDetailWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                         Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer,
                                                         Int32 PolysNeeded, Int32 VerticesNeeded, Int32 SizeInPolys)
{
    TempColourBufferIndex = 0;

    RenderAndEmptyRenderBuffer();

    const float invSizeInPolys = 1.0f / SizeInPolys;

    int32 StartCoorsX, StartCoorsY;
    float StartCoorsZ;
    float StartBigWaves, StartSmallWaves;
    int32 DeltaCoorsXDirX, DeltaCoorsYDirY;
    float DeltaCoorsXDirZ, DeltaCoorsYDirZ;
    // Declared in the order they're assigned (the DWARF has them on one line, in no particular order: its listing
    // follows the first dbg.values); the order sets the merge block's phis, and the deltas' schedule after it.
    float DeltaBigWavesXDir, DeltaBigWavesYDir, DeltaSmallWavesXDir, DeltaSmallWavesYDir;

    if (X1 == X3)
    {
        StartCoorsX = X1;
        StartCoorsY = Y1;
        StartCoorsZ = P1.m_Z;
        DeltaCoorsXDirX = (X2 - X1) / SizeInPolys;
        DeltaCoorsYDirY = (Y3 - Y1) / SizeInPolys;
        DeltaCoorsXDirZ = (P2.m_Z - P1.m_Z) * invSizeInPolys;
        DeltaCoorsYDirZ = (P3.m_Z - P1.m_Z) * invSizeInPolys;
        StartBigWaves = P1.GetBigWaves();
        StartSmallWaves = P1.GetSmallWaves();
        DeltaBigWavesXDir = (P2.GetBigWaves() - P1.GetBigWaves()) * invSizeInPolys;
        DeltaBigWavesYDir = (P3.GetBigWaves() - P1.GetBigWaves()) * invSizeInPolys;
        DeltaSmallWavesXDir = (P2.GetSmallWaves() - P1.GetSmallWaves()) * invSizeInPolys;
        DeltaSmallWavesYDir = (P3.GetSmallWaves() - P1.GetSmallWaves()) * invSizeInPolys;
    }
    else
    {
        StartCoorsX = X2;
        StartCoorsY = Y2;
        StartCoorsZ = P2.m_Z;
        DeltaCoorsXDirX = (X1 - X2) / SizeInPolys;
        DeltaCoorsYDirY = (Y3 - Y2) / SizeInPolys;
        DeltaCoorsXDirZ = (P1.m_Z - P2.m_Z) * invSizeInPolys;
        DeltaCoorsYDirZ = (P3.m_Z - P2.m_Z) * invSizeInPolys;
        StartBigWaves = P2.GetBigWaves();
        StartSmallWaves = P2.GetSmallWaves();
        DeltaBigWavesXDir = (P1.GetBigWaves() - P2.GetBigWaves()) * invSizeInPolys;
        DeltaBigWavesYDir = (P3.GetBigWaves() - P2.GetBigWaves()) * invSizeInPolys;
        DeltaSmallWavesXDir = (P1.GetSmallWaves() - P2.GetSmallWaves()) * invSizeInPolys;
        DeltaSmallWavesYDir = (P3.GetSmallWaves() - P2.GetSmallWaves()) * invSizeInPolys;
    }

    uint8 Alpha;
    float BaseTextureU, BaseTextureV;

    switch (WaterLayer)
    {
    case WATERLAYER_MAIN:
        BaseTextureU = StartCoorsX * WATER_TEXTURE_SCALE + TextureShiftU;
        BaseTextureV = StartCoorsY * WATER_TEXTURE_SCALE + TextureShiftV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        break;
    case WATERLAYER_SECOND:
        BaseTextureU = StartCoorsX * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondU;
        BaseTextureV = StartCoorsY * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        break;
    }

    CVector CamPos = TheCamera.GetPosition();

    for (Int32 YLoop = 0; YLoop <= SizeInPolys; YLoop++)
    {
        for (Int32 XLoop = 0; XLoop <= SizeInPolys - YLoop; XLoop++)
        {
            const int32 CalculatedCoorsX = StartCoorsX + XLoop * DeltaCoorsXDirX;
            const int32 CalculatedCoorsY = StartCoorsY + YLoop * DeltaCoorsYDirY;
            float CalculatedCoorsZ = StartCoorsZ + XLoop * DeltaCoorsXDirZ + YLoop * DeltaCoorsYDirZ;
            const float BigWaves = StartBigWaves + XLoop * DeltaBigWavesXDir + YLoop * DeltaBigWavesYDir;
            const float SmallWaves = StartSmallWaves + XLoop * DeltaSmallWavesXDir + YLoop * DeltaSmallWavesYDir;

            const float DistToCam = (CamPos - CVector(CalculatedCoorsX, CalculatedCoorsY, 0.0f)).Magnitude2D();
            const float Amplitude = FindWaveMultiplierFromDistToCam(DistToCam);

            float Shading, HighLight;

            switch (WaterLayer)
            {
            case WATERLAYER_MAIN:
                CalculateWavesForCoordinate(CalculatedCoorsX, CalculatedCoorsY, BigWaves * Amplitude,
                                            SmallWaves * Amplitude, &CalculatedCoorsZ, &Shading, &HighLight,
                                            &VecForWaterNormalCalculation);
                Shading = WATER_SUN_DIR;
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureU + XLoop * DeltaCoorsXDirX * WATER_TEXTURE_SCALE);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureV + YLoop * DeltaCoorsYDirY * WATER_TEXTURE_SCALE);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], CalculatedCoorsX, CalculatedCoorsY,
                                   CalculatedCoorsZ);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored], (UInt8)(Shading * WaterColor.red),
                                    (UInt8)(Shading * WaterColor.green), (UInt8)(Shading * WaterColor.blue), AlphaMain);
                TempColourBufferR[TempColourBufferIndex] = Shading * WaterColor.red;
                TempColourBufferG[TempColourBufferIndex] = Shading * WaterColor.green;
                TempColourBufferB[TempColourBufferIndex] = Shading * WaterColor.blue;
                TempColourBufferIndex++;
                break;
            case WATERLAYER_SECOND:
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureU + XLoop * DeltaCoorsXDirX * WATER_SECOND_TEXTURE_SCALE);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureV + YLoop * DeltaCoorsYDirY * WATER_SECOND_TEXTURE_SCALE);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                    TempColourBufferR[TempColourBufferIndex], TempColourBufferG[TempColourBufferIndex],
                                    TempColourBufferB[TempColourBufferIndex], AlphaSecond);
                TempColourBufferIndex++;
                break;
            case WATERLAYER_HIGHLIGHT:
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 XLoop * DeltaCoorsXDirX * TEXTURE_SCALE_HIGHLIGHT + TextureShiftHighLightU);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 YLoop * DeltaCoorsYDirY * TEXTURE_SCALE_HIGHLIGHT + TextureShiftHighLightV);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], CalculatedCoorsX, CalculatedCoorsY,
                                   CalculatedCoorsZ + 0.1f);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored], (UInt8)(HighLight * HighLightAlpha),
                                    (UInt8)(HighLight * HighLightAlpha), (UInt8)(HighLight * HighLightAlpha), 255);
                break;
            }

            if (YLoop != 0 && XLoop != 0)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - 1;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] =
                    TempBufferVerticesStored - (SizeInPolys - YLoop + 3);
                TempBufferIndicesStored += WATER_TRI_INDICES;
                TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] =
                    TempBufferVerticesStored - (SizeInPolys - YLoop) - 2;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] =
                    TempBufferVerticesStored - (SizeInPolys - YLoop + 3);
                TempBufferIndicesStored += WATER_TRI_INDICES;
            }

            TempBufferVerticesStored++;
        }

        if (YLoop != 0)
        {
            TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored - 1;
            TempBufferRenderIndexList[TempBufferIndicesStored + 1] =
                TempBufferVerticesStored - (SizeInPolys - YLoop) - 2;
            TempBufferRenderIndexList[TempBufferIndicesStored + 2] =
                TempBufferVerticesStored - (SizeInPolys - YLoop) - 3;
            TempBufferIndicesStored += WATER_TRI_INDICES;
        }
    }
}

// PC draws the second layer too, and tests bSplitBigPolys first
void CWaterLevel::RenderFlatWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                          Int32 Y3, CRenPar P3)
{
    if (bSplitBigPolys && X2 - X1 > WATER_MAX_POLY_SIZE)
    {
        Int32 SplitX = (X1 + X2) / 2;
        SplitWaterTriangleAlongXLine(SplitX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderFlatWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_MAIN);
#if !defined(PLATFORM_PSP)
    RenderFlatWaterTriangle_OneLayer(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3, WATERLAYER_SECOND);
#endif
}

void CWaterLevel::RenderFlatWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                   Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer)
{
    const int32 Try = 7;

    if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - WATER_TRI_INDICES ||
        TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - WATER_TRI_VERTICES)
    {
        RenderAndEmptyRenderBuffer();
    }

    float BaseTextureU, BaseTextureV;
    float DiffTexture, HeightOffset;
    uint8 Alpha;

    switch (WaterLayer)
    {
    case WATERLAYER_MAIN:
        BaseTextureU = X1 * WATER_TEXTURE_SCALE + TextureShiftU;
        BaseTextureV = Y1 * WATER_TEXTURE_SCALE + TextureShiftV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        DiffTexture = WATER_TEXTURE_SCALE;
        Alpha = AlphaMain;
        HeightOffset = 0.0f;
        break;
    case WATERLAYER_SECOND:
        BaseTextureU = X1 * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondU;
        BaseTextureV = Y1 * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        DiffTexture = WATER_SECOND_TEXTURE_SCALE;
        Alpha = AlphaSecond;
        HeightOffset = 0.0f;
        break;
    }

    BaseTextureU -= Try;
    if (Y3 - Y1 > 0)
        BaseTextureV -= Try;
    else
        BaseTextureV += Try;

    const float Shading = WATER_SUN_DIR;

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], BaseTextureU);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], BaseTextureV);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], X1, Y1, P1.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], (UInt8)(WaterColorDebug.red * Shading),
                        (UInt8)(WaterColorDebug.green * Shading), (UInt8)(WaterColorDebug.blue * Shading), Alpha);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], BaseTextureU + (X2 - X1) * DiffTexture);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], BaseTextureV + (Y2 - Y1) * DiffTexture);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], X2, Y2, P2.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], (UInt8)(WaterColorDebug.red * Shading),
                        (UInt8)(WaterColorDebug.green * Shading), (UInt8)(WaterColorDebug.blue * Shading), Alpha);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], BaseTextureU + (X3 - X1) * DiffTexture);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], BaseTextureV + (Y3 - Y1) * DiffTexture);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], X3, Y3, P3.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], (UInt8)(WaterColorDebug.red * Shading),
                        (UInt8)(WaterColorDebug.green * Shading), (UInt8)(WaterColorDebug.blue * Shading), Alpha);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += WATER_TRI_VERTICES;
    TempBufferIndicesStored += WATER_TRI_INDICES;
}

// PC draws the second layer too, counts the polys as triangles and splits at a whole number of polys; the visibility
// test's locals are at function level, as libGTASA's DWARF has them (3315-3318). SplitWaterRectangleAlongYLine's
// body is in place, calling CRenPar::Interpolate out of line, which cl gives with that function defined after this one
void CWaterLevel::RenderHighDetailWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                                 CRenPar P3, CRenPar P4)
{
    CVector CenterPos((MinX + MaxX) * 0.5f, (Y1 + Y2) * 0.5f, P1.m_Z);
    float dX = (MaxX - MinX) * 0.5f;
    float dY = (Y1 - Y2) * 0.5f;
    float Radius = CMaths::Sqrt(dX * dX + dY * dY);
    if (!TheCamera.IsSphereVisible(CenterPos, Radius))
        return;

    Int32 MinY, MaxY;

    if (Y1 < Y2)
    {
        MinY = Y1;
        MaxY = Y2;
    }
    else
    {
        MinY = Y2;
        MaxY = Y1;
    }

    Int32 XSizeInPolys = (MaxX - MinX) / 2;
    Int32 YSizeInPolys = (MaxY - MinY) / 2;

    Int32 PolysNeeded = XSizeInPolys * YSizeInPolys * 2;
    Int32 VerticesNeeded = (XSizeInPolys + 1) * (YSizeInPolys + 1);

    if (PolysNeeded * WATER_TRI_INDICES >= TEMPBUFFERINDEXSIZE || VerticesNeeded >= TEMPBUFFERVERTSIZE)
    {
        if (XSizeInPolys > YSizeInPolys)
        {
            SplitWaterRectangleAlongXLine(MinX + (XSizeInPolys / 2) * 2, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        }
        else
        {
            SplitWaterRectangleAlongYLine(MinY + (YSizeInPolys / 2) * 2, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        }
    }
    else
    {
        SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        RenderHighDetailWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_MAIN, PolysNeeded,
                                                VerticesNeeded, XSizeInPolys, YSizeInPolys);
        RenderHighDetailWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_SECOND, PolysNeeded,
                                                VerticesNeeded, XSizeInPolys, YSizeInPolys);
    }
}


// (w12c, 2026-11-15) Matches with one invented part, the dead block ahead of CamPos (was FAKEMATCH #2712, accepted on
// class K's footing). The original keeps its four Start*Waves copies in slots of their own (integer moves) and reads
// those in the loop, while P1.m_Z and P4.m_Z are read from the parameters: by cl 13's copy propagation (#2623) the four
// locals must escape and P1/P4 must not. `volatile` on them is 97 bytes off and every natural form propagates them
// (nslot, frame2, copyprop). With the escape, the last 59 bytes were one scheduling window in the P4 block: the bracket
// ours had round `1.0f / XSizeInPolys` (not Android's) made a #615 node that ended the first 81-instruction region one
// node early. Steam's VC10 copy (7237b0) is evidence AGAINST the escape: VC10 gives Steam's frame without it (steamdr).
void CWaterLevel::RenderHighDetailWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                                          CRenPar P2, CRenPar P3, CRenPar P4, Int32 WaterLayer,
                                                          Int32 PolysNeeded, Int32 VerticesNeeded, Int32 XSizeInPolys,
                                                          Int32 YSizeInPolys)
{
    TempColourBufferIndex = 0;

    RenderAndEmptyRenderBuffer();

    const int32 Corner1CoorsX = MinX;
    const int32 Corner1CoorsY = Y1;
    const float Corner1CoorsZ = P1.m_Z;

    const float invXSizeInPolys = 1.0f / XSizeInPolys;
    const float invYSizeInPolys = 1.0f / YSizeInPolys;

    const int32 DeltaCoorsXDir1X = (MaxX - MinX) / XSizeInPolys;
    const int32 DeltaCoorsYDir1Y = (Y2 - Y1) / YSizeInPolys;
    const float DeltaCoorsXDir1Z = (P2.m_Z - P1.m_Z) * invXSizeInPolys;
    const float DeltaCoorsYDir1Z = (P3.m_Z - P1.m_Z) * invYSizeInPolys;

    const float StartBigWaves_1 = P1.GetBigWaves();
    const float DeltaBigWavesXDir_1 = (P2.GetBigWaves() - P1.GetBigWaves()) * invXSizeInPolys;
    const float DeltaBigWavesYDir_1 = (P3.GetBigWaves() - P1.GetBigWaves()) * invYSizeInPolys;

    const float StartSmallWaves_1 = P1.GetSmallWaves();
    const float DeltaSmallWavesXDir_1 = (P2.GetSmallWaves() - P1.GetSmallWaves()) * invXSizeInPolys;
    const float DeltaSmallWavesYDir_1 = (P3.GetSmallWaves() - P1.GetSmallWaves()) * invYSizeInPolys;

    const int32 Corner2CoorsX = MaxX;
    const int32 Corner2CoorsY = Y2;
    const float Corner2CoorsZ = P4.m_Z;

    const int32 DeltaCoorsXDir2X = (MinX - MaxX) / XSizeInPolys;
    const int32 DeltaCoorsYDir2Y = (Y1 - Y2) / YSizeInPolys;
    const float DeltaCoorsXDir2Z = (P3.m_Z - P4.m_Z) * invXSizeInPolys;
    const float DeltaCoorsYDir2Z = (P2.m_Z - P4.m_Z) * invYSizeInPolys;

    const float StartBigWaves_2 = P4.GetBigWaves();
    const float DeltaBigWavesXDir_2 = (P3.GetBigWaves() - P4.GetBigWaves()) * invXSizeInPolys;
    const float DeltaBigWavesYDir_2 = (P2.GetBigWaves() - P4.GetBigWaves()) * invYSizeInPolys;

    const float StartSmallWaves_2 = P4.GetSmallWaves();
    const float DeltaSmallWavesXDir_2 = (P3.GetSmallWaves() - P4.GetSmallWaves()) * invXSizeInPolys;
    const float DeltaSmallWavesYDir_2 = (P2.GetSmallWaves() - P4.GetSmallWaves()) * invYSizeInPolys;

    uint8 Alpha;
    float BaseTextureU, BaseTextureV;

    switch (WaterLayer)
    {
    case WATERLAYER_MAIN:
        BaseTextureU = MinX * WATER_TEXTURE_SCALE + TextureShiftU;
        BaseTextureV = Y1 * WATER_TEXTURE_SCALE + TextureShiftV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        break;
    case WATERLAYER_SECOND:
        BaseTextureU = MinX * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondU;
        BaseTextureV = Y1 * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        break;
    }

    // Was FAKEMATCH #2712, accepted on class K's footing (#3296, 2026-11-20); EscapeWaveLocals is a guess: a stand-in
    // for dead code that took the four Start*Waves locals' addresses, so that they escape and cl 13 keeps their copies
    // (libGTASA's rows jump from 3495 to 3573 here, with no local declared in between).
    if (0)
    {
        extern void EscapeWaveLocals(const float *, const float *, const float *, const float *);
        EscapeWaveLocals(&StartBigWaves_1, &StartSmallWaves_1, &StartBigWaves_2, &StartSmallWaves_2);
    }

    const CVector CamPos = TheCamera.GetPosition();
    int32 CalculatedCoorsX, CalculatedCoorsY;
    float CalculatedCoorsZ, BigWaves, SmallWaves;

    for (Int32 YLoop = 0; YLoop <= YSizeInPolys; YLoop++)
    {
        for (Int32 XLoop = 0; XLoop <= XSizeInPolys; XLoop++)
        {
            if (XLoop * invXSizeInPolys + YLoop * invYSizeInPolys < 1.0f)
            {
                CalculatedCoorsX = Corner1CoorsX + XLoop * DeltaCoorsXDir1X;
                CalculatedCoorsY = Corner1CoorsY + YLoop * DeltaCoorsYDir1Y;
                CalculatedCoorsZ = Corner1CoorsZ + XLoop * DeltaCoorsXDir1Z + YLoop * DeltaCoorsYDir1Z;
                BigWaves = StartBigWaves_1 + XLoop * DeltaBigWavesXDir_1 + YLoop * DeltaBigWavesYDir_1;
                SmallWaves = StartSmallWaves_1 + XLoop * DeltaSmallWavesXDir_1 + YLoop * DeltaSmallWavesYDir_1;
            }
            else
            {
                CalculatedCoorsX = Corner2CoorsX + (XSizeInPolys - XLoop) * DeltaCoorsXDir2X;
                CalculatedCoorsY = Corner2CoorsY + (YSizeInPolys - YLoop) * DeltaCoorsYDir2Y;
                CalculatedCoorsZ = Corner2CoorsZ + (XSizeInPolys - XLoop) * DeltaCoorsXDir2Z +
                                   (YSizeInPolys - YLoop) * DeltaCoorsYDir2Z;
                BigWaves = StartBigWaves_2 + (XSizeInPolys - XLoop) * DeltaBigWavesXDir_2 +
                           (YSizeInPolys - YLoop) * DeltaBigWavesYDir_2;
                SmallWaves = StartSmallWaves_2 + (XSizeInPolys - XLoop) * DeltaSmallWavesXDir_2 +
                             (YSizeInPolys - YLoop) * DeltaSmallWavesYDir_2;
            }

            const float DistToCam = (CamPos - CVector(CalculatedCoorsX, CalculatedCoorsY, 0.0f)).Magnitude2D();
            const float Amplitude = FindWaveMultiplierFromDistToCam(DistToCam);

            float Shading, HighLight;

            switch (WaterLayer)
            {
            case WATERLAYER_MAIN:
                CalculateWavesForCoordinate(CalculatedCoorsX, CalculatedCoorsY, BigWaves * Amplitude,
                                            SmallWaves * Amplitude, &CalculatedCoorsZ, &Shading, &HighLight,
                                            &VecForWaterNormalCalculation);
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureU + XLoop * DeltaCoorsXDir1X * WATER_TEXTURE_SCALE);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureV + YLoop * DeltaCoorsYDir1Y * WATER_TEXTURE_SCALE);
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], CalculatedCoorsX, CalculatedCoorsY,
                                   CalculatedCoorsZ);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored], (UInt8)(Shading * WaterColor.red),
                                    (UInt8)(Shading * WaterColor.green), (UInt8)(Shading * WaterColor.blue), AlphaMain);
                TempColourBufferR[TempColourBufferIndex] = Shading * WaterColor.red;
                TempColourBufferG[TempColourBufferIndex] = Shading * WaterColor.green;
                TempColourBufferB[TempColourBufferIndex] = Shading * WaterColor.blue;
                TempColourBufferIndex++;
                break;
            case WATERLAYER_SECOND:
                RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureU + XLoop * DeltaCoorsXDir1X * WATER_SECOND_TEXTURE_SCALE);
                RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                 BaseTextureV + YLoop * DeltaCoorsYDir1Y * WATER_SECOND_TEXTURE_SCALE);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored],
                                    TempColourBufferR[TempColourBufferIndex], TempColourBufferG[TempColourBufferIndex],
                                    TempColourBufferB[TempColourBufferIndex], AlphaSecond);
                TempColourBufferIndex++;
                break;
            }

            // libGTASA's bSkipThis (WaterLevel.cpp:3677; Android's `bool bSkipThis;` at this spot): a static of this
            // function, as its DIE comes ahead of the parameters (#3549), which clang folded, as nothing writes it. PC
            // tests it (c278e0, ahead of HandleBeachToysStuff's statics)
            static bool bSkipThis;

            if (!bSkipThis)
            {
                if (YLoop != 0 && XLoop != 0)
                {
                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored - XSizeInPolys - 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - XSizeInPolys - 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 1;
                    TempBufferIndicesStored += WATER_TRI_INDICES;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored - XSizeInPolys - 1;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored - 1;
                    TempBufferIndicesStored += WATER_TRI_INDICES;
                }

                TempBufferVerticesStored++;
            }
        }
    }
}

void CWaterLevel::RenderFlatWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                           CRenPar P3, CRenPar P4)
{
    if (bSplitBigPolys)
    {
        if (MaxX - MinX > WATER_MAX_POLY_SIZE)
        {
            Int32 SplitX = (MinX + MaxX) / 2;
            RenderFlatWaterRectangle(MinX, SplitX, Y1, Y2, P1, CRenPar::Interpolate(P1, P2, 0.5f), P3,
                                     CRenPar::Interpolate(P3, P4, 0.5f));
            RenderFlatWaterRectangle(SplitX, MaxX, Y1, Y2, CRenPar::Interpolate(P1, P2, 0.5f), P2,
                                     CRenPar::Interpolate(P3, P4, 0.5f), P4);
            return;
        }

        if (Y2 - Y1 > WATER_MAX_POLY_SIZE)
        {
            Int32 SplitY = (Y1 + Y2) / 2;
            RenderFlatWaterRectangle(MinX, MaxX, Y1, SplitY, P1, P2, CRenPar::Interpolate(P1, P3, 0.5f),
                                     CRenPar::Interpolate(P2, P4, 0.5f));
            // The original passes P2 as the third corner (not P3): its tail-call loop carries the old P2 there.
            RenderFlatWaterRectangle(MinX, MaxX, SplitY, Y2, CRenPar::Interpolate(P1, P3, 0.5f),
                                     CRenPar::Interpolate(P2, P4, 0.5f), P2, P4);
            return;
        }
    }

    RenderFlatWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_MAIN);
#if !defined(PLATFORM_PSP)
    RenderFlatWaterRectangle_OneLayer(MinX, MaxX, Y1, Y2, P1, P2, P3, P4, WATERLAYER_SECOND);
#endif
}

void CWaterLevel::RenderFlatWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                                    CRenPar P3, CRenPar P4, Int32 WaterLayer)
{
    float BaseTextureU, BaseTextureV;
    float HeightOffset, DiffTexture;
    uint8 Alpha;

    if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - WATER_QUAD_INDICES ||
        TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - WATER_QUAD_VERTICES)
    {
        RenderAndEmptyRenderBuffer();
    }

    switch (WaterLayer)
    {
    case WATERLAYER_MAIN:
        BaseTextureU = MinX * WATER_TEXTURE_SCALE + TextureShiftU;
        BaseTextureV = Y1 * WATER_TEXTURE_SCALE + TextureShiftV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        DiffTexture = WATER_TEXTURE_SCALE;
        Alpha = AlphaMain;
        HeightOffset = 0.0f;
        break;
    case WATERLAYER_SECOND:
        BaseTextureU = MinX * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondU;
        BaseTextureV = Y1 * WATER_SECOND_TEXTURE_SCALE + TextureShiftSecondV;
        BaseTextureU = BaseTextureU - CMaths::Floor(BaseTextureU);
        BaseTextureV = BaseTextureV - CMaths::Floor(BaseTextureV);
        DiffTexture = WATER_SECOND_TEXTURE_SCALE;
        Alpha = AlphaSecond;
        HeightOffset = 0.0f;
        break;
    }

    const int32 Try = 7;
    BaseTextureU -= Try;
    if (Y2 - Y1 > 0)
        BaseTextureV -= Try;
    else
        BaseTextureV += Try;

    const float Shading = WATER_SUN_DIR;

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], BaseTextureU);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], BaseTextureV);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], MinX, Y1, P1.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], (UInt8)(WaterColor.red * Shading),
                        (UInt8)(WaterColor.green * Shading), (UInt8)(WaterColor.blue * Shading), Alpha);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], BaseTextureU + (MaxX - MinX) * DiffTexture);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], BaseTextureV);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], MaxX, Y1, P2.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], (UInt8)(WaterColor.red * Shading),
                        (UInt8)(WaterColor.green * Shading), (UInt8)(WaterColor.blue * Shading), Alpha);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], BaseTextureU);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], BaseTextureV + (Y2 - Y1) * DiffTexture);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], MinX, Y2, P3.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], (UInt8)(WaterColor.red * Shading),
                        (UInt8)(WaterColor.green * Shading), (UInt8)(WaterColor.blue * Shading), Alpha);

    RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], BaseTextureU + (MaxX - MinX) * DiffTexture);
    RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], BaseTextureV + (Y2 - Y1) * DiffTexture);
    RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], MaxX, Y2, P4.m_Z + HeightOffset);
    RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], (UInt8)(WaterColor.red * Shading),
                        (UInt8)(WaterColor.green * Shading), (UInt8)(WaterColor.blue * Shading), Alpha);

    TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 2;
    TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 3;
    TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 1;
    TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

    TempBufferVerticesStored += WATER_QUAD_VERTICES;
    TempBufferIndicesStored += WATER_QUAD_INDICES;
}


void CWaterLevel::SetCameraRange()
{
#if defined(PLATFORM_PSP)
    // flat water everywhere on PSP (as reVC-psp's detail_water 0): inverted high-detail range sends every water
    // triangle and rectangle straight to RenderFlatWater* without splitting or deforming a wavy mesh
    CameraRangeMinX = 100000;
    CameraRangeMaxX = -100000;
    CameraRangeMinY = 100000;
    CameraRangeMaxY = -100000;
    return;
#endif
    CameraRangeMinX = 2 * (Int32)CMaths::Floor((TheCamera.GetPosition().x - DETAILEDWATERDIST) * 0.5f);
    CameraRangeMaxX = 2 * (Int32)CMaths::Ceil((TheCamera.GetPosition().x + DETAILEDWATERDIST) * 0.5f);
    CameraRangeMinY = 2 * (Int32)CMaths::Floor((TheCamera.GetPosition().y - DETAILEDWATERDIST) * 0.5f);
    CameraRangeMaxY = 2 * (Int32)CMaths::Ceil((TheCamera.GetPosition().y + DETAILEDWATERDIST) * 0.5f);
}


// Defined before RenderWaterRectangle and SplitWaterTriangleAlongXLine, with SplitWaterRectangleAlongYLine after them
// all, as Android orders them: otherwise cl compiles SplitWaterRectangleAlongYLine before RenderWaterRectangle, which
// then can't inline it
void CWaterLevel::RenderWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                      Int32 Y3, CRenPar P3)
{
    if (X1 >= CameraRangeMaxX || X2 <= CameraRangeMinX)
    {
        RenderFlatWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    Int32 MinY, MaxY;

    if (Y1 < Y3)
    {
        MinY = Y1;
        MaxY = Y3;
    }
    else
    {
        MinY = Y3;
        MaxY = Y1;
    }

    if (MinY >= CameraRangeMaxY || MaxY <= CameraRangeMinY)
    {
        RenderFlatWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (X2 > CameraRangeMaxX && X1 < CameraRangeMaxX)
    {
        SplitWaterTriangleAlongXLine(CameraRangeMaxX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (X1 < CameraRangeMinX && X2 > CameraRangeMinX)
    {
        SplitWaterTriangleAlongXLine(CameraRangeMinX, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (MaxY > CameraRangeMaxY && MinY < CameraRangeMaxY)
    {
        SplitWaterTriangleAlongYLine(CameraRangeMaxY, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    if (MinY < CameraRangeMinY && MaxY > CameraRangeMinY)
    {
        SplitWaterTriangleAlongYLine(CameraRangeMinY, X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
        return;
    }

    RenderHighDetailWaterTriangle(X1, Y1, P1, X2, Y2, P2, X3, Y3, P3);
}

void CWaterLevel::RenderWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3,
                                       CRenPar P4)
{
    Int32 MinY, MaxY;

    if (Y1 < Y2)
    {
        MinY = Y1;
        MaxY = Y2;
    }
    else
    {
        MinY = Y2;
        MaxY = Y1;
    }

    if (MinX >= CameraRangeMaxX || MaxX <= CameraRangeMinX)
    {
        RenderFlatWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
#if defined(PLATFORM_PSP)
        if (pspTune.particles)
#endif
            SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        return;
    }

    if (MinY >= CameraRangeMaxY || MaxY <= CameraRangeMinY)
    {
        RenderFlatWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        SetUpWaterFog(MinX, MinY, MaxX, MaxY);
        return;
    }

    if (MaxX > CameraRangeMaxX && MinX < CameraRangeMaxX)
    {
        SplitWaterRectangleAlongXLine(CameraRangeMaxX, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MinX < CameraRangeMinX && MaxX > CameraRangeMinX)
    {
        SplitWaterRectangleAlongXLine(CameraRangeMinX, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MinY < CameraRangeMinY && MaxY > CameraRangeMinY)
    {
        SplitWaterRectangleAlongYLine(CameraRangeMinY, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    if (MaxY > CameraRangeMaxY && MinY < CameraRangeMaxY)
    {
        SplitWaterRectangleAlongYLine(CameraRangeMaxY, MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
        return;
    }

    RenderHighDetailWaterRectangle(MinX, MaxX, Y1, Y2, P1, P2, P3, P4);
}

// Android's, but the first case's last vertex is X3 (equal to X1 there): X3 staying live gives X2 - X1 a slot of its
// own, as in the original
void CWaterLevel::SplitWaterTriangleAlongXLine(Int32 SplitX, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                               CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3)
{
    Int32 SplitPointY;
    float I;

    if (X1 == X3)
    {
        SplitPointY = (Y1 - Y3) * (SplitX - X1) / (X2 - X1) + Y3;
        I = ((float)(SplitX - X1)) / (X2 - X1);
        RenderWaterTriangle(X1, SplitPointY, CRenPar::Interpolate(P3, P1, I), SplitX, SplitPointY,
                            CRenPar::Interpolate(P3, P2, I), X3, Y3, P3);
        RenderWaterRectangle(X1, SplitX, Y1, SplitPointY, P1, CRenPar::Interpolate(P1, P2, I),
                             CRenPar::Interpolate(P3, P1, I), CRenPar::Interpolate(P3, P2, I));
        RenderWaterTriangle(SplitX, Y1, CRenPar::Interpolate(P1, P2, I), X2, Y1, P2, SplitX, SplitPointY,
                            CRenPar::Interpolate(P3, P2, I));
    }
    else
    {
        SplitPointY = (Y3 - Y1) * (SplitX - X1) / (X2 - X1) + Y1;
        I = ((float)(SplitX - X1)) / (X2 - X1);
        RenderWaterTriangle(SplitX, SplitPointY, CRenPar::Interpolate(P1, P3, I), X2, SplitPointY,
                            CRenPar::Interpolate(P2, P3, I), X2, Y3, P3);
        RenderWaterRectangle(SplitX, X2, Y1, SplitPointY, CRenPar::Interpolate(P1, P2, I), P2,
                             CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
        RenderWaterTriangle(X1, Y1, P1, SplitX, Y1, CRenPar::Interpolate(P1, P2, I), SplitX, SplitPointY,
                            CRenPar::Interpolate(P1, P3, I));
    }
}

// Android's, but read off the original where its text differs: the outer test is `Y1 < Y3` (the original's `cmp esi,
// edi; jge` with esi Y1 and edi Y3; cl keeps a comparison's operands in source order, and `Y3 > Y1` gives `cmp edi,
// esi; jle` with the same registers), and the X1 == X3 arms' last vertex is X3, Y3, P3 as in the other two arms (the
// original pushes X3's parameter slot as the seventh argument and X1's as the first; cl doesn't put one name for
// another after an equality test, so Android's X1 there reads X1's slot for both). libGTASA can't tell either apart:
// clang's GVN may put X1 for X3 after `cmp r8, r2; bne`, and may order the compare its own way.
void CWaterLevel::SplitWaterTriangleAlongYLine(Int32 SplitY, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                               CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3)
{
    Int32 SplitPointX;
    float I;

    if (Y1 < Y3)
    {
        if (X1 == X3)
        {
            SplitPointX = X2 + ((X1 - X2) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(SplitPointX, Y1, CRenPar::Interpolate(P2, P1, I), X2, Y2, P2, SplitPointX, SplitY,
                                CRenPar::Interpolate(P2, P3, I));
            RenderWaterRectangle(X1, SplitPointX, Y1, SplitY, P1, CRenPar::Interpolate(P2, P1, I),
                                 CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
            RenderWaterTriangle(X1, SplitY, CRenPar::Interpolate(P1, P3, I), SplitPointX, SplitY,
                                CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
        else
        {
            SplitPointX = X1 + ((X2 - X1) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(X1, Y1, P1, SplitPointX, Y1, CRenPar::Interpolate(P1, P2, I), SplitPointX, SplitY,
                                CRenPar::Interpolate(P1, P3, I));
            RenderWaterRectangle(SplitPointX, X2, Y1, SplitY, CRenPar::Interpolate(P1, P2, I), P2,
                                 CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P3, I));
            RenderWaterTriangle(SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I), X2, SplitY,
                                CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
    }
    else
    {
        if (X1 == X3)
        {
            SplitPointX = X2 + ((X1 - X2) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(SplitPointX, Y1, CRenPar::Interpolate(P2, P1, I), X2, Y2, P2, SplitPointX, SplitY,
                                CRenPar::Interpolate(P2, P3, I));
            RenderWaterRectangle(X1, SplitPointX, SplitY, Y1, CRenPar::Interpolate(P1, P3, I),
                                 CRenPar::Interpolate(P2, P3, I), P1, CRenPar::Interpolate(P2, P1, I));
            RenderWaterTriangle(X1, SplitY, CRenPar::Interpolate(P1, P3, I), SplitPointX, SplitY,
                                CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
        else
        {
            SplitPointX = X1 + ((X2 - X1) * (SplitY - Y1)) / (Y3 - Y1);
            I = float(SplitY - Y1) / (Y3 - Y1);
            RenderWaterTriangle(X1, Y1, P1, SplitPointX, Y1, CRenPar::Interpolate(P1, P2, I), SplitPointX, SplitY,
                                CRenPar::Interpolate(P1, P3, I));
            RenderWaterRectangle(SplitPointX, X2, SplitY, Y1, CRenPar::Interpolate(P1, P3, I),
                                 CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P1, P2, I), P2);
            RenderWaterTriangle(SplitPointX, SplitY, CRenPar::Interpolate(P1, P3, I), X2, SplitY,
                                CRenPar::Interpolate(P2, P3, I), X3, Y3, P3);
        }
    }
}

void CWaterLevel::SplitWaterRectangleAlongXLine(Int32 SplitX, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                                CRenPar P2, CRenPar P3, CRenPar P4)
{
    float I = (float)(SplitX - MinX) / (float)(MaxX - MinX);

    RenderWaterRectangle(MinX, SplitX, Y1, Y2, P1, CRenPar::Interpolate(P1, P2, I), P3,
                         CRenPar::Interpolate(P3, P4, I));
    RenderWaterRectangle(SplitX, MaxX, Y1, Y2, CRenPar::Interpolate(P1, P2, I), P2, CRenPar::Interpolate(P3, P4, I),
                         P4);
}

// nothing calls this copy (6ed6d0): RenderWaterRectangle and RenderHighDetailWaterRectangle have its body in place,
// with CRenPar::Interpolate called out of line there. Defined after them, as Android has it, cl inlines it there before
// compiling it (cost78=0), and leaves the Interpolates inside it as calls; defined before them, its cost with the
// Interpolates inlined (706) is over the limit and it stays a call, as SplitWaterRectangleAlongXLine does
void CWaterLevel::SplitWaterRectangleAlongYLine(Int32 SplitY, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                                CRenPar P2, CRenPar P3, CRenPar P4)
{
    float I = (float)(SplitY - Y1) / (float)(Y2 - Y1);

    RenderWaterRectangle(MinX, MaxX, Y1, SplitY, P1, P2, CRenPar::Interpolate(P1, P3, I),
                         CRenPar::Interpolate(P2, P4, I));
    RenderWaterRectangle(MinX, MaxX, SplitY, Y2, CRenPar::Interpolate(P1, P3, I), CRenPar::Interpolate(P2, P4, I), P3,
                         P4);
}

// PC's differs from Android's in three orders the asm shows: the camera's two fields are cleared DistanceToWater
// first (Android's chain stores HeightOfNearestWater first), NearestDistFound is updated before the corners are compared, and Dist2 is tested against Dist3 first
void CWaterLevel::FindNearestWaterAndItsFlow()
{
    float TestX = TheCamera.GetPosition().x;
    float TestY = TheCamera.GetPosition().y;
    float NearestDistFound = 10000000.0f;
    float NearestDistFoundIgnoringFlatWater = 10000000.0f;
    float HeightOfNearestWaterIgnoringFlatWater = 0.0f;
    float XDist, YDist, Distance;

    if (TestX <= -WORLD_HALF_SIZE || TestX >= WORLD_HALF_SIZE || TestY <= -WORLD_HALF_SIZE ||
        TestY >= WORLD_HALF_SIZE)
    {
        // A (U) form (was FAKEMATCH #3818, a `HeightOfNearestWater = DistanceToWater = 0.0f` chain): libGTASA's rows
        // show one store a line, DistanceToWater's first (4293:29, the two merged into one strd), and no row for
        // HeightOfNearestWater's. r15c compiles this and `HeightOfNearestWater = 0.0f;` to the same object (code, rows
        // and DWARF byte for byte), as the load is forwarded from the store and the stores merged; under cl 13 the
        // second 0.0f is 4 bytes off in the quad loop's x87 order (+2e1), and this matches (fmv)
        TheCamera.DistanceToWater = 0.0f;
        TheCamera.HeightOfNearestWater = TheCamera.DistanceToWater;

        m_CurrentDesiredFlowX = m_CurrentDesiredFlowY = 0.0f;
        return;
    }

    for (Int32 Quads = 0; Quads < m_nNumOfWaterQuads; Quads++)
    {
        if (TestX < m_aVertices[m_aQuads[Quads].Index1].m_X)
        {
            XDist = m_aVertices[m_aQuads[Quads].Index1].m_X - TestX;
        }
        else if (TestX > m_aVertices[m_aQuads[Quads].Index2].m_X)
        {
            XDist = TestX - m_aVertices[m_aQuads[Quads].Index2].m_X;
        }
        else
        {
            XDist = 0.0f;
        }

        if (TestY < m_aVertices[m_aQuads[Quads].Index1].m_Y)
        {
            YDist = m_aVertices[m_aQuads[Quads].Index1].m_Y - TestY;
        }
        else if (TestY > m_aVertices[m_aQuads[Quads].Index3].m_Y)
        {
            YDist = TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y;
        }
        else
        {
            YDist = 0.0f;
        }

        Distance = CMaths::Sqrt(XDist * XDist + YDist * YDist);

        if (Distance < NearestDistFoundIgnoringFlatWater)
        {
            if (m_aVertices[m_aQuads[Quads].Index1].m_P.m_BigWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index1].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index2].m_P.m_BigWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index2].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index3].m_P.m_BigWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index3].m_P.m_SmallWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index4].m_P.m_BigWaves != 0.0f ||
                m_aVertices[m_aQuads[Quads].Index4].m_P.m_SmallWaves != 0.0f)
            {
                NearestDistFoundIgnoringFlatWater = Distance;
                HeightOfNearestWaterIgnoringFlatWater = m_aVertices[m_aQuads[Quads].Index1].m_P.m_Z;
            }
        }

        if (Distance < NearestDistFound)
        {
            NearestDistFound = Distance;
            float Dist1 =
                (TestX - m_aVertices[m_aQuads[Quads].Index1].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index1].m_X) +
                (TestY - m_aVertices[m_aQuads[Quads].Index1].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index1].m_Y);
            float Dist2 =
                (TestX - m_aVertices[m_aQuads[Quads].Index2].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index2].m_X) +
                (TestY - m_aVertices[m_aQuads[Quads].Index2].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index2].m_Y);
            float Dist3 =
                (TestX - m_aVertices[m_aQuads[Quads].Index3].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index3].m_X) +
                (TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index3].m_Y);
            float Dist4 =
                (TestX - m_aVertices[m_aQuads[Quads].Index4].m_X) * (TestX - m_aVertices[m_aQuads[Quads].Index4].m_X) +
                (TestY - m_aVertices[m_aQuads[Quads].Index4].m_Y) * (TestY - m_aVertices[m_aQuads[Quads].Index4].m_Y);

            if (Dist1 < Dist2 && Dist1 < Dist3 && Dist1 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index1].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index1].m_P.GetFlowY();
            }
            else if (Dist2 < Dist3 && Dist2 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index2].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index2].m_P.GetFlowY();
            }
            else if (Dist3 < Dist4)
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index3].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index3].m_P.GetFlowY();
            }
            else
            {
                m_CurrentDesiredFlowX = m_aVertices[m_aQuads[Quads].Index4].m_P.GetFlowX();
                m_CurrentDesiredFlowY = m_aVertices[m_aQuads[Quads].Index4].m_P.GetFlowY();
            }
        }
    }

    TheCamera.DistanceToWater = NearestDistFoundIgnoringFlatWater;
    TheCamera.HeightOfNearestWater = HeightOfNearestWaterIgnoringFlatWater;
}

void CWaterLevel::RenderTransparentWater()
{
    if (!CGame::CanSeeWaterFromCurrArea())
    {
        return;
    }

    // unused: libGTASA's DWARF (4401, const 0)
    bool bIgnorePosX = false, bIgnoreNegX = false, bIgnorePosY = false, bIgnoreNegY = false;
}


// The order of the copies at the loop's end (vec2dDirA first) keeps vec2dDirA's floats off the x87 stack (dl2); the
// width argument RenderWakeSegment ignores is the DWARF's never-set fTimeWidthMult, which shares fWaveZ's slot
// (idalayout). bRenderSegment is reset at the top of the loop body: set between vec2dDirB.y's store and the length
// sum (Android's place), it keeps the store and the reload apart, and cl writes `fstp; fld` where the original has `fst`.
void CWaterLevel::RenderBoatWakes()
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, texWaterwakeRaster);

    CVector2D vec2dDirA, vec2dDirB;
    CVector2D vec2dA, vec2dB, vec2dC, vec2dD;

    CBoat::FillBoatList();

    CBoat *pBoat;
    float fWakeWidthA, fWakeWidthB;
    float fWakeAlphaA, fWakeAlphaB;
    float fBoatWidth;
    float fTimeWidthMult;
    float fWaveZ = -0.03f;
    float fDirnLengthTemp;
    bool bRenderSegment;

    int16 LoopBoats = 0;
    while (LoopBoats < MAX_WAKE_GENERATING_BOATS && (pBoat = CBoat::apFrameWakeGeneratingBoats[LoopBoats]) != NULL)
    {
        {
            vec2dDirA = CVector2D(pBoat->GetMatrix().GetForward());

            fBoatWidth = pBoat->GetColModel().GetBoundBoxMax().x * 0.65f;
            // 460 is the Skimmer's model index
            if (pBoat->GetModelIndex() == MODEL_SKIMMER)
            {
                fBoatWidth *= 0.4f;
            }

            float widthMult = pBoat->m_fWakeBoatSpeed[0] * 0.04f + 0.5f;
            fWakeWidthA = (CBoat::WAKE_LIFETIME - pBoat->m_fWakePtCounters[0]) * (widthMult / CBoat::WAKE_LIFETIME) *
                          fBoatWidth;
            fWakeWidthA += fBoatWidth;
            fWakeAlphaA = pBoat->m_fWakeBoatSpeed[0] * 0.01f;
            fWakeAlphaA *= 0.0f;

            float fade = 1.0f;  // unused: libGTASA's DWARF fade (4619, constant 1.0) ahead of camToBoat
            CVector camToBoat = pBoat->GetPosition() - TheCamera.GetPosition();
            camToBoat.z = 0.0f;
            float distToBoat = camToBoat.Magnitude();
            if (distToBoat > WATER_WAKE_FADE_START)
            {
                float fade = (WATER_WAKE_FADE_END - distToBoat) / (WATER_WAKE_FADE_END - WATER_WAKE_FADE_START);
                fWakeAlphaA *= fade;
            }

            for (int16 nWakePoint = 1; nWakePoint < pBoat->m_nNumWakeCoords; nWakePoint++)
            {
                bRenderSegment = true;
                vec2dDirB.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x - pBoat->m_vecWakeCoords[nWakePoint].x;
                vec2dDirB.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y - pBoat->m_vecWakeCoords[nWakePoint].y;

                if ((fDirnLengthTemp = vec2dDirB.x * vec2dDirB.x + vec2dDirB.y * vec2dDirB.y) >
                    WATER_WAKE_NORMALISE_LENGTH_SQR)
                {
                    fDirnLengthTemp = CMaths::Sqrt(fDirnLengthTemp);
                    vec2dDirB = vec2dDirB / fDirnLengthTemp;
                    if (fDirnLengthTemp > WATER_WAKE_MAX_SEGMENT_LENGTH)
                        bRenderSegment = false;
                }

                widthMult = pBoat->m_fWakeBoatSpeed[nWakePoint] * 0.04f + 0.5f;
                fWakeWidthB = (CBoat::WAKE_LIFETIME - pBoat->m_fWakePtCounters[nWakePoint]) *
                              (widthMult / CBoat::WAKE_LIFETIME) * fBoatWidth;
                fWakeWidthB += fBoatWidth;

                vec2dA.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x - fWakeWidthA * vec2dDirA.y;
                vec2dA.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y + fWakeWidthA * vec2dDirA.x;

                vec2dB.x = pBoat->m_vecWakeCoords[nWakePoint - 1].x + fWakeWidthA * vec2dDirA.y;
                vec2dB.y = pBoat->m_vecWakeCoords[nWakePoint - 1].y - fWakeWidthA * vec2dDirA.x;

                vec2dC.x = pBoat->m_vecWakeCoords[nWakePoint].x + fWakeWidthB * vec2dDirB.y;
                vec2dC.y = pBoat->m_vecWakeCoords[nWakePoint].y - fWakeWidthB * vec2dDirB.x;

                vec2dD.x = pBoat->m_vecWakeCoords[nWakePoint].x - fWakeWidthB * vec2dDirB.y;
                vec2dD.y = pBoat->m_vecWakeCoords[nWakePoint].y + fWakeWidthB * vec2dDirB.x;

                fWakeAlphaB = (1.0f - (float)nWakePoint / pBoat->m_nNumWakeCoords) * 160.0f;

                if (nWakePoint < WATER_WAKE_FADE_IN_POINTS)
                {
                    fWakeAlphaB = fWakeAlphaB * nWakePoint / WATER_WAKE_FADE_IN_POINTS_F;
                }

                fWakeAlphaB *= pBoat->m_fWakeBoatSpeed[nWakePoint] * 0.01f + 0.15f;

                if (distToBoat > WATER_WAKE_FADE_START)
                {
                    float fade = (WATER_WAKE_FADE_END - distToBoat) / (WATER_WAKE_FADE_END - WATER_WAKE_FADE_START);
                    fWakeAlphaB *= fade;
                }

                if (bRenderSegment)
                {
                    RenderWakeSegment(vec2dA, vec2dB, vec2dC, vec2dD, fTimeWidthMult, fWakeWidthB, fWakeAlphaA,
                                      fWakeAlphaB, fWaveZ);
                }

                vec2dDirA = vec2dDirB;
                fWakeWidthA = fWakeWidthB;
                fWakeAlphaA = fWakeAlphaB;
            }
        }
        LoopBoats++;
    }

    RenderAndEmptyRenderBuffer();
}

// RenderBoatWakes (6ed9a0) only matches with this body in the file, since cl then knows it never reads fWidthA, so the
// caller's unset fTimeWidthMult needs no stores (#2173). It's defined after RenderBoatWakes and ahead of
// RenderAndEmptyRenderBuffer and ChangeWaterConfiguration, as libGTASA has them (4562, 4723, 4984, 5019). It waits on
// that one, defined after it, and RenderBoatWakes waits on it, so both come out where the original has them (6ea260,
// 6ed9a0; #3750).
// (frame, 2026-11-15) Matched. Each local position is two statements, `fLocalX = (...) / 32.0f; fLocalX -=
// CMaths::Floor(fLocalX);`, kept on one line as libGTASA has one line per coordinate (4916/4917): the original stores
// the quotient and the fraction in ONE slot (`fst [s]; call floor; fsubr [s]; fstp [s]`), which is one variable updated.
// Android's one expression lets cl carry fLocalX's subtraction into fArg1's sum past fLocalY's floor call, which kept
// the quotient and the floor in temporaries of their own (a $T for each X floor). The original's frame list
// (frame-model.py): fLocalX 20 references and fLocalY 12 come first, then 1 - fCurrentWakeFractionA, fMinU and
// TimeAngle (5 each), fTexUA..fTexVD (4), nCurrentSlice (3), vecSegA..D (8 bytes, 8 each); packed lowest first as
// fLocalX+fTexUA | fLocalY+(1 - fraction A)+fMinU | TimeAngle | fTexVA | ... | fTexVD+nCurrentSlice | vecSegA..D.
// The wake heights are Android's text, without the brackets the first two had.
void CWaterLevel::RenderWakeSegment(CVector2D &vecA, CVector2D &vecB, CVector2D &vecC, CVector2D &vecD, float &fWidthA,
                                    float &fWidthB, float &fAlphaA, float &fAlphaB, float &fWakeZ)
{
    float fLocalY, fLocalX, fArg1;
    float TimeAngle = (CTimer::GetTimeInMilliseconds() & (WATER_WAKE_WAVE_PERIOD - 1)) *
                      (6.283f / WATER_WAKE_WAVE_PERIOD_F);
    float fCurrentWakeFractionA, fCurrentWakeFractionB, fCurrentWakeZ;
    CVector2D vecSegA, vecSegB, vecSegC, vecSegD;

    const float fLocalXAdd = 3072.0f;
    const float fLocalYAdd = 3072.0f;

    for (int32 nCurrentSlice = 0; nCurrentSlice < WATER_WAKE_SLICES; nCurrentSlice++)
    {
        if (TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE - WATER_QUAD_INDICES ||
            TempBufferVerticesStored >= TEMPBUFFERVERTSIZE - WATER_QUAD_VERTICES)
        {
            RenderAndEmptyRenderBuffer();
        }

        // (uint8) alphas: arm64 converts them with fcvtzs where armv7 has vcvt.u32 (the macro's own (RwUInt32) alone
        // gives fcvtzu); uint8 or uint16 is unconfirmed (same code)
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], 255, 255, 255,
                            (uint8)(fAlphaA * aAlphaFade[nCurrentSlice]));
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 255, 255, 255,
                            (uint8)(fAlphaA * aAlphaFade[nCurrentSlice + 1]));
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], 255, 255, 255,
                            (uint8)(fAlphaB * aAlphaFade[nCurrentSlice + 1]));
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], 255, 255, 255,
                            (uint8)(fAlphaB * aAlphaFade[nCurrentSlice]));

        fCurrentWakeFractionA = nCurrentSlice * 0.25f;
        fCurrentWakeFractionB = (nCurrentSlice + 1) * 0.25f;

        vecSegA.x = (1.0f - fCurrentWakeFractionA) * vecA.x + fCurrentWakeFractionA * vecB.x;
        vecSegA.y = (1.0f - fCurrentWakeFractionA) * vecA.y + fCurrentWakeFractionA * vecB.y;
        vecSegB.x = (1.0f - fCurrentWakeFractionB) * vecA.x + fCurrentWakeFractionB * vecB.x;
        vecSegB.y = (1.0f - fCurrentWakeFractionB) * vecA.y + fCurrentWakeFractionB * vecB.y;

        vecSegC.x = (1.0f - fCurrentWakeFractionB) * vecD.x + fCurrentWakeFractionB * vecC.x;
        vecSegC.y = (1.0f - fCurrentWakeFractionB) * vecD.y + fCurrentWakeFractionB * vecC.y;
        vecSegD.x = (1.0f - fCurrentWakeFractionA) * vecD.x + fCurrentWakeFractionA * vecC.x;
        vecSegD.y = (1.0f - fCurrentWakeFractionA) * vecD.y + fCurrentWakeFractionA * vecC.y;

        float fTexUA = vecSegA.x * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEU,
              fTexVA = vecSegA.y * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEV;
        float fTexUB = vecSegB.x * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEU,
              fTexVB = vecSegB.y * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEV;
        float fTexUC = vecSegC.x * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEU,
              fTexVC = vecSegC.y * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEV;
        float fTexUD = vecSegD.x * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEU,
              fTexVD = vecSegD.y * WATER_WAKE_TEXTURE_SCALE + TEXTURE_ADDWAKEV;

        float fMinU = CMaths::Floor(CMaths::Min(fTexUA, CMaths::Min(fTexUB, CMaths::Min(fTexUC, fTexUD))));

        float fMinV = CMaths::Floor(CMaths::Min(fTexVA, CMaths::Min(fTexVB, CMaths::Min(fTexVC, fTexVD))));

        fTexUA -= fMinU;
        fTexVA -= fMinV;
        fTexUB -= fMinU;
        fTexVB -= fMinV;
        fTexUC -= fMinU;
        fTexVC -= fMinV;
        fTexUD -= fMinU;
        fTexVD -= fMinV;

        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], fTexUA);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], fTexVA);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], fTexUB);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], fTexVB);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], fTexUC);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], fTexVC);
        RwIm3DVertexSetU(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], fTexUD);
        RwIm3DVertexSetV(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], fTexVD);

        fLocalX = (vecSegA.x + fLocalXAdd) / WATER_WAKE_WAVE_LENGTH; fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegA.y + fLocalYAdd) / WATER_WAKE_WAVE_LENGTH; fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        // the wind factor before the sine (arm64 loads it before the call): the columns of the first copy put the
        // factor's `+` at 34 and the wind at 41, `0.4f*CWeather::WindClipped` unspaced
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 0], vecSegA.x, vecSegA.y, fCurrentWakeZ);

        fLocalX = (vecSegB.x + fLocalXAdd) / WATER_WAKE_WAVE_LENGTH; fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegB.y + fLocalYAdd) / WATER_WAKE_WAVE_LENGTH; fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], vecSegB.x, vecSegB.y, fCurrentWakeZ);

        fLocalX = (vecSegC.x + fLocalXAdd) / WATER_WAKE_WAVE_LENGTH; fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegC.y + fLocalYAdd) / WATER_WAKE_WAVE_LENGTH; fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 2], vecSegC.x, vecSegC.y, fCurrentWakeZ);

        fLocalX = (vecSegD.x + fLocalXAdd) / WATER_WAKE_WAVE_LENGTH; fLocalX -= CMaths::Floor(fLocalX);
        fLocalY = (vecSegD.y + fLocalYAdd) / WATER_WAKE_WAVE_LENGTH; fLocalY -= CMaths::Floor(fLocalY);
        fArg1 = TimeAngle + (fLocalX + fLocalY) * 6.2831855f;
        fCurrentWakeZ = fWakeZ + (0.2f + 0.4f * CWeather::WindClipped) * CMaths::Sin(fArg1);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 3], vecSegD.x, vecSegD.y, fCurrentWakeZ);

        TempBufferRenderIndexList[TempBufferIndicesStored + 0] = TempBufferVerticesStored + 0;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
        TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;

        TempBufferRenderIndexList[TempBufferIndicesStored + 3] = TempBufferVerticesStored + 0;
        TempBufferRenderIndexList[TempBufferIndicesStored + 4] = TempBufferVerticesStored + 3;
        TempBufferRenderIndexList[TempBufferIndicesStored + 5] = TempBufferVerticesStored + 2;

        TempBufferVerticesStored += WATER_QUAD_VERTICES;
        TempBufferIndicesStored += WATER_QUAD_INDICES;
    }
}

// defined after RenderWakeSegment, as libGTASA has it (4984): see there
void CWaterLevel::RenderAndEmptyRenderBuffer()
{
    if (TempBufferVerticesStored)
    {
        LittleTest();
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }

    TempBufferVerticesStored = 0;
    TempBufferIndicesStored = 0;
}

void CWaterLevel::ChangeWaterConfiguration(Int32 NewWaterConfig)
{
    if (NewWaterConfig != m_nWaterConfiguration)
    {
        m_nWaterConfiguration = NewWaterConfig;
        WaterLevelInitialise();
    }
}

void CWaterLevel::SyncWater()
{
    m_nWaterTimeOffset = CTimer::GetTimeInMilliseconds();
}

bool CWaterLevel::GetGroundLevel(const CVector &pos, float *groundZ, ColData *pColData, float H)
{
    CColPoint TestColPoint;
    CEntity *TestEntity;

    if (CWorld::ProcessVerticalLine(pos + CVector(0.0f, 0.0f, H), -H, TestColPoint, TestEntity, true, false, false,
                                    false, true, false, NULL))
    {
        *groundZ = TestColPoint.GetPosition().z;

        if (pColData)
        {
            pColData->m_nSurfaceType = TestColPoint.GetSurfaceTypeB();
            pColData->m_nPieceType = TestColPoint.GetPieceTypeB();
        }

        return true;
    }

    return false;
}

bool CWaterLevel::GetGroundLevel_WS(const CVector &pos, float *groundZ, ColData *pColData, float H)
{
    if (IsLocationOutOfWorldBounds_WS(pos, 0))
    {
        return false;
    }

    return GetGroundLevel(pos, groundZ, pColData, H);
}

bool CWaterLevel::IsLocationOutOfWorldBounds_WS(const CVector &pos, int32 nBorderValue)
{
    const int32 nSectorX = SECTOR_FROM_COORD(pos.x);
    const int32 nSectorY = SECTOR_FROM_COORD(pos.y);

    if (nSectorX < nBorderValue || nSectorX >= NUM_SECTORS_X - nBorderValue)
    {
        return true;
    }

    if (nSectorY < nBorderValue || nSectorY >= NUM_SECTORS_Y - nBorderValue)
    {
        return true;
    }

    return false;
}

bool CWaterLevel::GetWaterDepth(const CVector &pos, float *pWaterDepth, float *pWaterZ, float *pGroundZ)
{
    float waterZ, groundZ;

    if (GetWaterLevelNoWaves(pos.x, pos.y, pos.z, &waterZ, NULL, NULL))
    {
        if (!GetGroundLevel(pos, &groundZ, NULL, 30.0f))
        {
            groundZ = -100.0f;
        }

        if (pWaterDepth)
        {
            *pWaterDepth = waterZ - groundZ;
        }

        if (pWaterZ)
        {
            *pWaterZ = waterZ;
        }

        if (pGroundZ)
        {
            *pGroundZ = groundZ;
        }

        return true;
    }

    return false;
}


void CWaterLevel::SetUpWaterFog(Int32 minX, Int32 minY, Int32 maxX, Int32 maxY)
{
    if (!m_bWaterFog)
        return;

    if (gWaterFogIndex >= MAX_WATER_FOG)
        return;

    CVector posPlayer = FindPlayerCoors();

    float z;
    float bigWaves, smallWaves;
    bool ok = GetWaterLevelNoWaves(minX, minY, 0.0f, &z, &bigWaves, &smallWaves);

    if (!ok)
    {
        z = 0.0f;
    }
    else if (bigWaves == 0.0f && smallWaves == 0.0f)
    {
        return;
    }

    // case3 first: cl sorts `case2 + case1 + case3` by symbol number (the first referred to is the lowest), and the
    // original adds case2, case1, case3, so case3 was set before the other two. The bracketed fog top is the paren a
    // named float local would also give: without it the fcomp waits out the fadd's latency, and the clears move ahead
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
    // libGTASA's DWARF declares case1, case2, case3 on consecutive lines (5185-5187); in that order
    // cl 13 is 6 bytes off from +9c
    Int32 case3 = 0;
    Int32 case1 = 0;
    Int32 case2 = 0;
    if (posPlayer.z < (z + m_fWaterFogHeight))
        case3 = 1;
    if (posPlayer.x >= minX && posPlayer.x <= maxX)
        case1 = 1;
    if (posPlayer.y >= minY && posPlayer.y <= maxY)
        case2 = 1;

    if (case2 + case1 + case3 == 3)
    {
        gbPlayerIsInsideWaterFog = true;
    }

    ms_WaterFog.minX[gWaterFogIndex] = minX;
    ms_WaterFog.minY[gWaterFogIndex] = minY;
    ms_WaterFog.maxX[gWaterFogIndex] = maxX;
    ms_WaterFog.maxY[gWaterFogIndex] = maxY;
    ms_WaterFog.z[gWaterFogIndex] = z;
    gWaterFogIndex++;
}

// unlike Android's, PC's inner loop has no n > 0 test around the buffer flush
void CWaterLevel::RenderWaterFog()
{
    if (!m_bWaterFog || !m_bWaterFogScript)
        return;

    if (CWeather::UnderWaterness >= CPostEffects::GetWaterFXStartUnderWaterness())
    {
        gWaterFogIndex = 0;
        return;
    }

    Int32 volumeDensity;

    volumeDensity = CWeather::WaterFogFXControl * m_WaterFogDensity;

    if (volumeDensity == 0)
    {
        gWaterFogIndex = 0;
        return;
    }

    float fNextLayerHeightStep = m_fWaterFogHeight / volumeDensity;

    Int32 numWaterFogVolumes = gWaterFogIndex;

    gWaterFogIndex = 0;

    if (gbPlayerIsInsideWaterFog)
    {
        fWaterFogInsideFader += m_fWaterFogInsideFadeSpeed * CTimer::GetTimeStep();
        if (fWaterFogInsideFader > 1.0f)
        {
            fWaterFogInsideFader = 1.0f;
        }
        fWaterFogVolumeLeaveFadeWaitTimer = WATER_FOG_LEAVE_FADE_WAIT;
    }
    else
    {
        fWaterFogVolumeLeaveFadeWaitTimer -= CTimer::GetTimeStep();
        if (fWaterFogVolumeLeaveFadeWaitTimer <= 0.0f)
        {
            fWaterFogVolumeLeaveFadeWaitTimer = 0.0f;
            fWaterFogInsideFader -= m_fWaterFogInsideFadeSpeed * CTimer::GetTimeStep();
            if (fWaterFogInsideFader < 0.0f)
            {
                fWaterFogInsideFader = 0.0f;
            }
        }
    }

    gbPlayerIsInsideWaterFog = false;

    if (fWaterFogInsideFader > 0.0f)
    {
        Int32 waterFogInsideAlpha = m_WaterFogInsideCol.alpha * fWaterFogInsideFader;

        waterFogInsideAlpha = waterFogInsideAlpha * CWeather::WaterFogFXControl;

        CPostEffects::ImmediateModeRenderStatesStore();
        CPostEffects::ImmediateModeRenderStatesSet();

        CPostEffects::DrawQuad(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, m_WaterFogInsideCol.red,
                               m_WaterFogInsideCol.green, m_WaterFogInsideCol.blue, waterFogInsideAlpha, NULL);

        CPostEffects::ImmediateModeRenderStatesReStore();

        if (fWaterFogInsideFader == 1.0f)
            return;
    }

    CPostEffects::ImmediateModeRenderStatesStore();
    CPostEffects::ImmediateModeRenderStatesSet();

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);

    Int32 n = 0;
    RwUInt32 transformFlags = rwIM3D_VERTEXXYZ;
    Int32 maxVertices = 2046;

    const Int32 alpha = m_WaterFogCol.alpha;
    volumeDensity = (1.0f - fWaterFogInsideFader) * volumeDensity;

    for (Int32 i = 0; i < numWaterFogVolumes; i++)
    {
        Int32 minX = ms_WaterFog.minX[i];
        Int32 minY = ms_WaterFog.minY[i];
        Int32 maxX = ms_WaterFog.maxX[i];
        Int32 maxY = ms_WaterFog.maxY[i];
        float z = ms_WaterFog.z[i];

        RwReal fx[6];
        RwReal fy[6];

        fx[0] = minX;
        fy[0] = minY;

        fx[1] = maxX;
        fy[1] = minY;

        fx[2] = maxX;
        fy[2] = maxY;

        fx[3] = minX;
        fy[3] = minY;

        fx[4] = maxX;
        fy[4] = maxY;

        fx[5] = minX;
        fy[5] = maxY;

        for (int32 d = 0; d < volumeDensity; d++)
        {
            for (int32 i = 0; i < 6; i++)
            {
                RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[n], fx[i], fy[i], z);
                RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[n], m_WaterFogCol.red, m_WaterFogCol.green,
                                    m_WaterFogCol.blue, alpha);
                n++;

                if (n == maxVertices)
                {
                    if (RwIm3DTransform(TempVertexBuffer.m_3d, maxVertices, NULL, transformFlags))
                    {
                        RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
                        RwIm3DEnd();
                    }
                    n = 0;
                }
            }

            z += fNextLayerHeightStep;
        }
    }

    if (n > 0)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, n, NULL, transformFlags))
        {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }
    }

    CPostEffects::ImmediateModeRenderStatesReStore();
}

void CWaterLevel::RenderShipsOnHorizon()
{
}

void CWaterLevel::HandleBeachToysStuff()
{
    CVector PlayerPos = FindPlayerPed()->GetPosition();

    // unused: libGTASA's DWARF lists it (6022) with prevBeachBallCreatedPos ahead of PlayerPos, which is declared
    // earlier, so both are statics (a static's DIE comes before the plain locals')
    static bool bIsFirstBall;
    static CVector prevBeachBallCreatedPos = PlayerPos;
}


CObject *CWaterLevel::CreateBeachToy(const CVector &pos, eBeachToy beachToy)
{
    if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS)
        return NULL;

    UInt16 ModelIndex = MI_BEACHBALL;
    bool bObjectStatic = false;

    switch (beachToy)
    {
    case BEACHTOY_BEACHTOWEL_ANY:
    {
        const int32 b = CGeneral::GetRandomNumber() & 7;
        switch (b)
        {
        case 1:
        case 7:
            beachToy = BEACHTOY_BEACHTOWEL02;
            break;
        case 2:
        case 6:
            beachToy = BEACHTOY_BEACHTOWEL03;
            break;
        case 3:
        case 5:
            beachToy = BEACHTOY_BEACHTOWEL04;
            break;
        default:
            beachToy = BEACHTOY_BEACHTOWEL01;
            break;
        }

        if (CObject::nNoTempObjects >= MAX_TEMP_OBJECTS_FOR_TOWELS)
            return NULL;
        break;
    }
    case BEACHTOY_LOUNGE_ANY:
    {
        const int32 l = CGeneral::GetRandomNumber() & 7;
        switch (l)
        {
        case 1:
        case 7:
            beachToy = BEACHTOY_LOUNGE_WOOD_UP;
            break;
        case 3:
        case 5:
            beachToy = BEACHTOY_LOUNGE_WOOD_DN;
            break;
        case 2:  // the original's jump table has an entry for each case, so 2, 4 and 6 are listed
        case 4:
        case 6:
            beachToy = BEACHTOY_LOUNGE_TOWEL_UP;
            break;
        default:
            beachToy = BEACHTOY_LOUNGE_TOWEL_UP;
            break;
        }
        break;
    }
    default:
        break;
    }

    switch (beachToy)
    {
    case BEACHTOY_BEACHBALL:
        ModelIndex = MI_BEACHBALL;
        bObjectStatic = false;
        break;
    case BEACHTOY_LOUNGE_WOOD_UP:
        ModelIndex = miLoungeWoodUp;
        bObjectStatic = false;
        break;
    case BEACHTOY_LOUNGE_TOWEL_UP:
        ModelIndex = miLoungeTowelUp;
        bObjectStatic = false;
        break;
    case BEACHTOY_LOUNGE_WOOD_DN:
        ModelIndex = miLoungeWoodDn;
        bObjectStatic = false;
        break;
    case BEACHTOY_LOTION:
        ModelIndex = miLotion;
        bObjectStatic = true;
        break;
    case BEACHTOY_BEACHTOWEL01:
        ModelIndex = MI_BEACHTOWEL01;
        bObjectStatic = true;
        break;
    case BEACHTOY_BEACHTOWEL02:
        ModelIndex = miBeachtowel02;
        bObjectStatic = true;
        break;
    case BEACHTOY_BEACHTOWEL03:
        ModelIndex = miBeachtowel03;
        bObjectStatic = true;
        break;
    case BEACHTOY_BEACHTOWEL04:
        ModelIndex = MI_BEACHTOWEL04;
        bObjectStatic = true;
        break;
    }

    CObject *pComponent = new CObject(ModelIndex, true);

    if (!pComponent)
        return NULL;

    pComponent->SetPosition(pos);
    pComponent->UpdateRwMatrix();
    pComponent->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
    pComponent->SetTurnSpeed(0.0f, 0.0f, 0.0f);
    pComponent->ObjectCreatedBy = TEMP_OBJECT;
    pComponent->SetIsStatic(bObjectStatic);
    CObject::nNoTempObjects++;
    pComponent->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + BEACH_TOY_LIFETIME;
    CWorld::Add(pComponent);

    return pComponent;
}
