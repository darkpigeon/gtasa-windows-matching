#include "CustomRoadsignMgr.h"

#include <string.h>

#include "color.h"
#include "../Maths/Vector.h"
#include "../RwStuff/TxdStore.h"

// The numbers left bare in this file (#4452) are Android's literals too: the text's colours (RwRGBA components) and
// the full alpha, the material's lighting (0.3f, 0.3f, 0.7f), a line's 0.95f of its share of the height, each line's
// place on the sign by how many there are (the switch below), the quad's corner subscripts and unit corners (explained
// at ROADSIGN_LINE_VERTICES), getCharPXPY's font cells, the dummy line's 16 characters (2DEffect.h's
// ROADSIGN_LINE_LENGTH, not included here) and the texture name's 10

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
// PC only: Shutdown unlocks the charset's palette if this is set, but nothing in this build sets it
// real name unknown: libGTASA's DWARF has a pLockedCharsetPalette (uint32 *) in this file; matched by use in Shutdown (was unk_c3ef8c)
static RwUInt8 *pLockedCharsetPalette;

static RwUInt8 *pLockedCharsetRaster;

RwTexture *CCustomRoadsignMgr::pCharsetTex;

bool8 CCustomRoadsignMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    {
        RwTexture *texture;
        texture = RwTextureRead("roadsignfont", NULL);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pCharsetTex = texture;
    }

    CTxdStore::PopCurrentTxd();

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

    pLockedCharsetRaster = RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD);

    return TRUE;
}

void CCustomRoadsignMgr::Shutdown()
{
    if (pCharsetTex)
    {
        RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

        if (pLockedCharsetPalette)
        {
            pLockedCharsetPalette = NULL;
            RwRasterUnlockPalette(pCharsetRaster);
        }

        if (pLockedCharsetRaster)
        {
            pLockedCharsetRaster = NULL;
            RwRasterUnlock(pCharsetRaster);
        }

        RwTextureDestroy(pCharsetTex);
        pCharsetTex = NULL;
    }
}

bool8 CCustomRoadsignMgr::RenderTest(const CVector &campos)
{
    return TRUE;
}

void CCustomRoadsignMgr::DebugDrawInternalTexture()
{
}

static RpMaterial *SetTextureMatCB(RpMaterial *pMaterial, void *pData)
{
    RwTexture *pNewTexture = (RwTexture *)pData;
    RpMaterialSetTexture(pMaterial, pNewTexture);

    return pMaterial;
}

RpAtomic *CCustomRoadsignMgr::SetupRoadsignAtomic(RpAtomic *pAtomic, char *RoadsignText, int32 nNumLetters)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RwTexture *pTexture = CreateRoadsignTexture(RoadsignText, nNumLetters);
    if (!pTexture)
        return NULL;

    RpGeometryForAllMaterials(pGeometry, SetTextureMatCB, pTexture);

    return pAtomic;
}

static RpMaterial *SetMaterialAlphaCB(RpMaterial *pMaterial, void *data)
{
    uint32 alpha = (uint32)(u_native)data;
    RwRGBA *matCol = RpMaterialGetColor(pMaterial);
    RwRGBA color = *matCol;
    color.alpha = alpha;
    RpMaterialSetColor(pMaterial, &color);

    return pMaterial;
}

RpAtomic *CCustomRoadsignMgr::SetAtomicAlpha(RpAtomic *pAtomic, uint8 alpha)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, SetMaterialAlphaCB, (void *)(uint32)alpha);

    return pAtomic;
}

// libGTASA's line table shows three macros here, each a whole statement on one row at its first column:
// - every failure exit's clean-up is one row (775:4, 804:3, 1032:3, 1038:3) that covers the material loop and, where
//   they're already made, the geometry's and atomic's destroys (1032 frees the geometry, 1038 the geometry and the
//   atomic): one macro, the same at each exit, whose NULL checks fold away where the pointer is still NULL;
// - each vertex's copy (853-856) and scale (859-862) is one row per vertex, like RwV3dAdd's (918-921).
// The macros' bodies have no columns of their own; the scale is written in RwV3dAddMacro's style, its member reads
// bracketed. With them cl 13 gives the original's operand order in the translation's adds, which unbracketed member
// statements and an inline clean-up don't.
// real names unknown: DESTROY_ROADSIGN_PARTS, COPY_VERTEX and SCALE_VERTEX
// Each line of a sign is one quad, ROADSIGN_LINE_VERTICES vertices and two triangles; the vertex, UV and colour
// subscripts below are its corners, from the bottom left anticlockwise
#define ROADSIGN_LINE_VERTICES 4  // real name unknown
// (Before these, a pad of 39 incremented floats stood in for the missing pool of C2 temporaries: #2671 has the history.)
// (w8g, 2026-11-14) LineHeight's two rows (the divide, then nNumLines' conversion) are 8 columns apart in libGTASA
// where `fRsHeight / nNumLines` gives 2: `float(nNumLines)` gives libGTASA's spacing, so the original converts with a
// functional cast.
#define DESTROY_ROADSIGN_PARTS()                                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        for (int32 i = 0; i < ROADSIGN_MAX_LINES; i++)                                                                 \
        {                                                                                                              \
            if (pMaterials[i])                                                                                         \
                RpMaterialDestroy(pMaterials[i]);                                                                      \
        }                                                                                                              \
        if (pGeometry)                                                                                                 \
            RpGeometryDestroy(pGeometry);                                                                              \
        if (pAtomic)                                                                                                   \
            RpAtomicDestroy(pAtomic);                                                                                  \
    } while (0)
#define COPY_VERTEX(o, a)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        (o)->x = (a)->x;                                                                                               \
        (o)->y = (a)->y;                                                                                               \
        (o)->z = (a)->z;                                                                                               \
    } while (0)
#define SCALE_VERTEX(o, a, s)                                                                                          \
    do                                                                                                                 \
    {                                                                                                                  \
        (o)->x = ((a)->x) * ((s)->x);                                                                                  \
        (o)->y = ((a)->y) * ((s)->y);                                                                                  \
        (o)->z = ((a)->z) * ((s)->z);                                                                                  \
    } while (0)
RpAtomic *CCustomRoadsignMgr::CreateRoadsignAtomicA(float fRsWidth, float fRsHeight, int32 nNumLines,
                                                    char *RoadsignText1, char *RoadsignText2, char *RoadsignText3,
                                                    char *RoadsignText4, int32 nNumLettersInLine, uint8 nPalID)
{
    RpAtomic *pAtomic = NULL;
    RwFrame *pFrame;

    char *pTextsTab[ROADSIGN_MAX_LINES] = {RoadsignText1, RoadsignText2, RoadsignText3, RoadsignText4};
    RpMaterial *pMaterials[ROADSIGN_MAX_LINES] = {NULL};
    RpGeometry *pGeometry = NULL;

    for (int32 i = 0; i < nNumLines; i++)
    {
        RwTexture *pTexture;
        RpMaterial *pMaterial = RpMaterialCreate();
        if (!pMaterial)
        {
            DESTROY_ROADSIGN_PARTS();
            return NULL;
        }

        // the text's colour: 1 black, 2 grey, 3 red, anything else white
        // RV: libGTASA declares matColor as a CRGBA (DWARF line 758; Android's CRGBA matColor(255, 255, 255, 255));
        // declared so, it calls PC's out-of-line CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's function makes no such
        // call, so PC's source didn't have it
        RwRGBA matColor = {255, 255, 255, 255};
        switch (nPalID)
        {
        case ROADSIGN_PAL_BLACK:
            matColor.red = 0;
            matColor.green = 0;
            matColor.blue = 0;
            break;
        case ROADSIGN_PAL_GREY:
            matColor.red = 128;
            matColor.green = 128;
            matColor.blue = 128;
            break;
        case ROADSIGN_PAL_RED:
            matColor.red = 255;
            matColor.green = 0;
            matColor.blue = 0;
            break;
        default:
            matColor.red = 255;
            matColor.green = 255;
            matColor.blue = 255;
            break;
        }

        RpMaterialSetColor(pMaterial, &matColor);

        pTexture = CreateRoadsignTexture(pTextsTab[i], nNumLettersInLine);
        if (!pTexture)
        {
            DESTROY_ROADSIGN_PARTS();
            return NULL;
        }

        RpMaterialSetTexture(pMaterial, pTexture);
        RwTextureDestroy(pTexture);

        RwSurfaceProperties surfProp;
        surfProp.ambient = 0.3f;
        surfProp.specular = 0.3f;
        surfProp.diffuse = 0.7f;
        RpMaterialSetSurfaceProperties(pMaterial, &surfProp);

        pMaterials[i] = pMaterial;
    }

    const int32 numVerts = nNumLines * ROADSIGN_LINE_VERTICES;
    const int32 numTris = nNumLines * ROADSIGN_LINE_TRIANGLES;
    pGeometry =
        RpGeometryCreate(numVerts, numTris,
                         rpGEOMETRYPOSITIONS | rpGEOMETRYTEXTURED | rpGEOMETRYPRELIT | rpGEOMETRYMODULATEMATERIALCOLOR);
    if (!pGeometry)
    {
        DESTROY_ROADSIGN_PARTS();
        return NULL;
    }

    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
    RwV3d *verts = RpMorphTargetGetVertices(pMorphTarget);

    const float SCALE_X = 1.0f;
    const float SCALE_Y = 1.0f;
    const float SCALE_Z = 1.0f;
    CVector vtab[ROADSIGN_LINE_VERTICES] = {CVector(0.0f, 0.0f, 0.0f), CVector(1.0f, 0.0f, 0.0f), CVector(1.0f, 1.0f, 0.0f),
                       CVector(0.0f, 1.0f, 0.0f)};

    const float LineHeight = fRsHeight / float(nNumLines);
    const RwV3d scale = {fRsWidth * SCALE_X, LineHeight * 0.95f * SCALE_Y, SCALE_Z};

    for (int32 i = 0; i < nNumLines; i++)
    {
        RwV3d *currVerts = &verts[i * ROADSIGN_LINE_VERTICES];

        COPY_VERTEX(&currVerts[0], &vtab[0]);
        COPY_VERTEX(&currVerts[1], &vtab[1]);
        COPY_VERTEX(&currVerts[2], &vtab[2]);
        COPY_VERTEX(&currVerts[3], &vtab[3]);


        SCALE_VERTEX(&currVerts[0], &currVerts[0], &scale);
        SCALE_VERTEX(&currVerts[1], &currVerts[1], &scale);
        SCALE_VERTEX(&currVerts[2], &currVerts[2], &scale);
        SCALE_VERTEX(&currVerts[3], &currVerts[3], &scale);

        RwV3d trans = {fRsWidth * -0.5f, 0.0f, 0.0f};
        const float TRANS_Y = -0.5f;

        // each line's height on the sign, the lines centred as a block
        switch (nNumLines)
        {
        case 4:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 1.0f;
                break;
            case 1:
                trans.y = LineHeight * 0.0f;
                break;
            case 2:
                trans.y = LineHeight * -1.0f;
                break;
            case 3:
                trans.y = LineHeight * -2.0f;
                break;
            }
            break;
        case 3:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 0.5f;
                break;
            case 1:
                trans.y = LineHeight * -0.5f;
                break;
            case 2:
                // PC multiplies by a double here
                trans.y = LineHeight * -1.5;
                break;
            }
            break;
        case 2:
            switch (i)
            {
            case 0:
                trans.y = LineHeight * 0.0f;
                break;
            case 1:
                trans.y = LineHeight * -1.0f;
                break;
            }
            break;
        case 1:
            trans.y = LineHeight * TRANS_Y;
            break;
        }

        RwV3dAdd(&currVerts[0], &currVerts[0], &trans);
        RwV3dAdd(&currVerts[1], &currVerts[1], &trans);
        RwV3dAdd(&currVerts[2], &currVerts[2], &trans);
        RwV3dAdd(&currVerts[3], &currVerts[3], &trans);
    }

    RwTexCoords *texCoord = RpGeometryGetVertexTexCoords(pGeometry, rwTEXTURECOORDINATEINDEX0);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RwTexCoords *currTC = &texCoord[i * ROADSIGN_LINE_VERTICES];

        currTC[0].u = 0.0f;
        currTC[0].v = 1.0f;
        currTC[1].u = 1.0f;
        currTC[1].v = 1.0f;
        currTC[2].u = 1.0f;
        currTC[2].v = 0.0f;
        currTC[3].u = 0.0f;
        currTC[3].v = 0.0f;
    }

    RwRGBA *prelitColors = RpGeometryGetPreLightColors(pGeometry);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RwRGBA *currCol = &prelitColors[i * ROADSIGN_LINE_VERTICES];

        currCol[0].blue = 255;
        currCol[0].green = 255;
        currCol[0].red = 255;
        currCol[0].alpha = 255;
        currCol[1].blue = 255;
        currCol[1].green = 255;
        currCol[1].red = 255;
        currCol[1].alpha = 255;
        currCol[2].blue = 255;
        currCol[2].green = 255;
        currCol[2].red = 255;
        currCol[2].alpha = 255;
        currCol[3].blue = 255;
        currCol[3].green = 255;
        currCol[3].red = 255;
        currCol[3].alpha = 255;
    }

    RpTriangle *tlist = RpGeometryGetTriangles(pGeometry);
    for (int32 i = 0; i < nNumLines; i++)
    {
        RpGeometryTriangleSetVertexIndices(pGeometry, &tlist[i * ROADSIGN_LINE_TRIANGLES], i * ROADSIGN_LINE_VERTICES,
                                           i * ROADSIGN_LINE_VERTICES + 1, i * ROADSIGN_LINE_VERTICES + 2);
        RpGeometryTriangleSetMaterial(pGeometry, &tlist[i * ROADSIGN_LINE_TRIANGLES], pMaterials[i]);

        RpGeometryTriangleSetVertexIndices(pGeometry, &tlist[i * ROADSIGN_LINE_TRIANGLES + 1],
                                           i * ROADSIGN_LINE_VERTICES, i * ROADSIGN_LINE_VERTICES + 2,
                                           i * ROADSIGN_LINE_VERTICES + 3);
        RpGeometryTriangleSetMaterial(pGeometry, &tlist[i * ROADSIGN_LINE_TRIANGLES + 1], pMaterials[i]);

        RpMaterialDestroy(pMaterials[i]);
        pMaterials[i] = NULL;
    }

    RwSphere boundingSphere;
    RpMorphTargetCalcBoundingSphere(pMorphTarget, &boundingSphere);
    RpMorphTargetSetBoundingSphere(pMorphTarget, &boundingSphere);

    RpGeometryUnlock(pGeometry);

    pAtomic = RpAtomicCreate();
    if (!pAtomic)
    {
        DESTROY_ROADSIGN_PARTS();
        return NULL;
    }

    if (!RpAtomicSetGeometry(pAtomic, pGeometry, 0))
    {
        DESTROY_ROADSIGN_PARTS();
        return NULL;
    }

    RpGeometryDestroy(pGeometry);

    rwObjectSetFlags(pAtomic, rpATOMICRENDER);

    pFrame = RwFrameCreate();
    RwFrameSetIdentity(pFrame);
    RpAtomicSetFrame(pAtomic, pFrame);

    return pAtomic;
}
#undef SCALE_VERTEX
#undef COPY_VERTEX
#undef DESTROY_ROADSIGN_PARTS

RpAtomic *CCustomRoadsignMgr::CreateRoadsignAtomic(float rsWidth, float rsHeight, int32 nNumLines, char *text1,
                                                   char *text2, char *text3, char *text4, int32 nNumLettersInLine,
                                                   uint8 nPalID)
{
    char dummyLine[16] = {' '};

    RpAtomic *pClump;
    RwFrame *clFrame;
    RpAtomic *pAtomic1;

    if (!text1)
        text1 = dummyLine;
    if (!text2)
        text2 = dummyLine;
    if (!text3)
        text3 = dummyLine;
    if (!text4)
        text4 = dummyLine;

    pAtomic1 =
        CreateRoadsignAtomicA(rsWidth, rsHeight, nNumLines, text1, text2, text3, text4, nNumLettersInLine, nPalID);

    return pAtomic1;
}

RpAtomic *CCustomRoadsignMgr::RenderRoadsignAtomic(RpAtomic *pAtomic, const CVector &camPos)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwMatrix *pMat = RwFrameGetMatrix(pFrame);
    RwV3d *pAtmPos = RwMatrixGetPos(pMat);

    const CVector vecDist(camPos.x - pAtmPos->x, camPos.y - pAtmPos->y, camPos.z - pAtmPos->z);
    const float distSqr = vecDist.MagnitudeSqr();

    // libGTASA has one return (its epilogue on 1184's return row) and the far test's taken edge goes straight to it,
    // with no code of its own, while the near test is that test's `else if(` (1164:10/18, against 1160:5/13). Its
    // three lines (1161-1163) have no rows, so what the far arm held (a comment, nothing) is left open (aud14)
    if (distSqr > ROADSIGN_DRAW_DIST_SQR)
    {
    }
    else if (distSqr >= ROADSIGN_OPAQUE_DIST_SQR)
    {
        const float ratio = (ROADSIGN_DRAW_DIST_SQR - distSqr) / ROADSIGN_FADE_DIST_SQR;
        const uint8 alpha = ratio * ROADSIGN_FADE_MAX_ALPHA;
        SetAtomicAlpha(pAtomic, alpha);
        RpAtomicRender(pAtomic);
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)ROADSIGN_ALPHA_REF);
        SetAtomicAlpha(pAtomic, 255);
        RpAtomicRender(pAtomic);
    }

    return pAtomic;
}

// PC gives the character's cell, which the caller scales: Android's scales it here. px and py are the cell's column and
// row in the roadsign font's grid, one per character, as Android writes them
static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY)
{
    int32 px, py;

    switch (letter)
    {
    case '!':
        px = 0;
        py = 0;
        break;
    case '&':
        px = 2;
        py = 0;
        break;
    case '(':
        px = 0;
        py = 1;
        break;
    case ')':
        px = 1;
        py = 1;
        break;
    case '+':
        px = 2;
        py = 1;
        break;
    case '-':
        px = 0;
        py = 2;
        break;
    case '.':
        px = 1;
        py = 2;
        break;
    case '0':
        px = 3;
        py = 2;
        break;
    case '1':
        px = 0;
        py = 3;
        break;
    case '2':
        px = 1;
        py = 3;
        break;
    case '3':
        px = 2;
        py = 3;
        break;
    case '4':
        px = 3;
        py = 3;
        break;
    case '5':
        px = 0;
        py = 4;
        break;
    case '6':
        px = 1;
        py = 4;
        break;
    case '7':
        px = 2;
        py = 4;
        break;
    case '8':
        px = 3;
        py = 4;
        break;
    case '9':
        px = 0;
        py = 5;
        break;
    case ';':
        px = 1;
        py = 5;
        break;
    case ':':
        px = 2;
        py = 5;
        break;
    case '?':
        px = 3;
        py = 5;
        break;
    case 'A':
        px = 0;
        py = 6;
        break;
    case 'B':
        px = 1;
        py = 6;
        break;
    case 'C':
        px = 2;
        py = 6;
        break;
    case 'D':
        px = 3;
        py = 6;
        break;
    case 'E':
        px = 0;
        py = 7;
        break;
    case 'F':
        px = 1;
        py = 7;
        break;
    case 'G':
        px = 2;
        py = 7;
        break;
    case 'H':
        px = 3;
        py = 7;
        break;
    case 'I':
        px = 0;
        py = 8;
        break;
    case 'J':
        px = 1;
        py = 8;
        break;
    case 'K':
        px = 2;
        py = 8;
        break;
    case 'L':
        px = 3;
        py = 8;
        break;
    case 'M':
        px = 0;
        py = 9;
        break;
    case 'N':
        px = 1;
        py = 9;
        break;
    case 'O':
        px = 2;
        py = 9;
        break;
    case 'P':
        px = 3;
        py = 9;
        break;
    case 'Q':
        px = 0;
        py = 10;
        break;
    case 'R':
        px = 1;
        py = 10;
        break;
    case 'S':
        px = 2;
        py = 10;
        break;
    case 'T':
        px = 3;
        py = 10;
        break;
    case 'U':
        px = 0;
        py = 11;
        break;
    case 'V':
        px = 1;
        py = 11;
        break;
    case 'W':
        px = 2;
        py = 11;
        break;
    case 'X':
        px = 3;
        py = 11;
        break;
    case 'Y':
        px = 0;
        py = 12;
        break;
    case 'Z':
        px = 1;
        py = 12;
        break;
    case '[':
        px = 2;
        py = 12;
        break;
    case ']':
        px = 0;
        py = 13;
        break;
    case 'a':
        px = 1;
        py = 13;
        break;
    case 'b':
        px = 2;
        py = 13;
        break;
    case 'c':
        px = 3;
        py = 13;
        break;
    case 'd':
        px = 0;
        py = 14;
        break;
    case 'e':
        px = 1;
        py = 14;
        break;
    case 'f':
        px = 2;
        py = 14;
        break;
    case 'g':
        px = 3;
        py = 14;
        break;
    case 'h':
        px = 0;
        py = 15;
        break;
    case 'i':
        px = 1;
        py = 15;
        break;
    case 'j':
        px = 2;
        py = 15;
        break;
    case 'k':
        px = 3;
        py = 15;
        break;
    case 'l':
        px = 0;
        py = 16;
        break;
    case 'm':
        px = 1;
        py = 16;
        break;
    case 'n':
        px = 2;
        py = 16;
        break;
    case 'o':
        px = 3;
        py = 16;
        break;
    case 'p':
        px = 0;
        py = 17;
        break;
    case 'q':
        px = 1;
        py = 17;
        break;
    case 'r':
        px = 2;
        py = 17;
        break;
    case 's':
        px = 3;
        py = 17;
        break;
    case 't':
        px = 0;
        py = 18;
        break;
    case 'u':
        px = 1;
        py = 18;
        break;
    case 'v':
        px = 2;
        py = 18;
        break;
    case 'w':
        px = 3;
        py = 18;
        break;
    case 'x':
        px = 0;
        py = 19;
        break;
    case 'y':
        px = 1;
        py = 19;
        break;
    case 'z':
        px = 2;
        py = 19;
        break;
    case '<':
        px = 2;
        py = 20;
        break;
    case '>':
        px = 3;
        py = 20;
        break;
    case '^':
        px = 0;
        py = 21;
        break;
    case '~':
        px = 1;
        py = 21;
        break;
    case '%':
        px = 2;
        py = 21;
        break;
    case '#':
        px = 3;
        py = 21;
        break;
    case '$':
        px = 0;
        py = 22;
        break;
    case '*':
        px = 1;
        py = 22;
        break;
    case '@':
        px = 2;
        py = 22;
        break;
    case '|':
        px = 3;
        py = 22;
        break;
    case '{':
        px = 0;
        py = 23;
        break;
    case '}':
        px = 2;
        py = 23;
        break;
    default:
        px = 0;
        py = 26;
        break;
    }

    *PX = px;
    *PY = py;
}

static bool8 drawPlateTextEE(char *TheText, int32 nNumLetters, RwRaster *pCharsetRaster, uint16 *pPalette1555,
                             RwRaster *pPlateRaster)
{
#if defined(PLATFORM_PSP)
    // (as the plates': PC's 32-bit charset of PC's size, or no sign text)
    if (pCharsetRaster->depth != 32 || RwRasterGetStride(pCharsetRaster) != ROADSIGN_CHARSET_STRIDE ||
        pPlateRaster->depth != 32)
        return FALSE;
#endif
    uint8 *pDestRaster = RwRasterLock(pPlateRaster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH);
    if (!pDestRaster)
        return FALSE;

    uint8 *pCharset = pLockedCharsetRaster;
    if (!pCharset)
        return FALSE;

    const int32 srcStride = RwRasterGetStride(pCharsetRaster);
    if (!srcStride)
        return FALSE;

    const int32 dstStride = RwRasterGetStride(pPlateRaster);
    if (!dstStride)
        return FALSE;

    for (int32 LETTER = 0; LETTER < nNumLetters; LETTER++)
    {
        int32 PX = 1, PY = 1;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        uint8 *Src = pCharset + PY * ROADSIGN_CHAR_HEIGHT * ROADSIGN_CHARSET_STRIDE + PX * ROADSIGN_CHAR_BYTES;
        uint8 *Dst = pDestRaster + LETTER * ROADSIGN_CHAR_BYTES;

        for (int32 j = 0; j < ROADSIGN_CHAR_HEIGHT; j++)
        {
            uint64 *_src64 = (uint64 *)Src;
            uint64 *_dst64 = (uint64 *)Dst;

            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;
            *_dst64++ = *_src64++;

            Src += srcStride;
            Dst += dstStride;
        }
    }

    RwRasterUnlock(pPlateRaster);

    return TRUE;
}

RwTexture *CCustomRoadsignMgr::CreateRoadsignTexture(char *PlateText, int32 numLettersInLine)
{
    RwRaster *plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rwRASTERTYPETEXTURE | rwRASTERFORMAT8888;

    plateRaster = RwRasterCreate(numLettersInLine * ROADSIGN_CHAR_WIDTH, ROADSIGN_CHAR_HEIGHT, BPP, flags);
    if (!plateRaster)
        return NULL;

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    if (!pCharsetRaster)
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    if (!drawPlateTextEE(PlateText, numLettersInLine, pCharsetRaster, NULL, plateRaster))
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwTexture *pTex = RwTextureCreate(plateRaster);
    if (!pTex)
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    // the texture's name: the sign text's first 10 characters and a terminator
    char textName[11] = {0};
    strncpy(textName, PlateText, 10);

    RwTextureSetName(pTex, textName);
    RwTextureSetFilterMode(pTex, rwFILTERLINEAR);

    return pTex;
}
