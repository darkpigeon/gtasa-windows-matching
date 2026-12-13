#include "CustomCarPlateMgr.h"

#include <stdlib.h>
#include <string.h>

#include "weather.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../RwStuff/TxdStore.h"
#include "color.h"

#include "../RwStuff/handy.h"

// The numbers left bare in this file (#4452) are Android's literals too: the plate text's layout (explained at
// GeneratePlateText), getCharPXPY's charset cells, and platecharset.dat's palette lines (3 components clamped to 255,
// alpha 128)

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
static uint8 currentCarPlateDesign;
static RpMaterial *pPlateMaterial;
static uint8 *pLockedCharsetRaster;
uint16 *CCustomCarPlateMgr::pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];
RwTexture *CCustomCarPlateMgr::pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
RwTexture *CCustomCarPlateMgr::pCharsetTex;


bool8 CCustomCarPlateMgr::Initialise()
{
    int32 particleTxdId = CTxdStore::FindTxdSlot("vehicle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    {
        RwTexture *texture;
        texture = RwTextureRead("platecharset", NULL);
        RwTextureSetFilterMode(texture, rwFILTERNEAREST);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pCharsetTex = texture;

        texture = RwTextureRead("plateback1", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_SF] = texture;

        texture = RwTextureRead("plateback2", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_VEGAS] = texture;

        texture = RwTextureRead("plateback3", NULL);
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
        pPlatebackTexTab[CARPLATE_DESIGN_LA] = texture;
    }

    CTxdStore::PopCurrentTxd();

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);

    pLockedCharsetRaster = RwRasterLock(pCharsetRaster, 0, rwRASTERLOCKREAD);

    return pLockedCharsetRaster != NULL;
}

// a plate's text: two letters and two digits (its first 4 characters), then groups of a space, a digit and two letters
bool8 CCustomCarPlateMgr::GeneratePlateText(char *pDestBuf, int32 maxNumChars)
{
    if (maxNumChars < 4)
        return FALSE;

    pDestBuf[0] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[1] = CGeneral::GetRandomNumberInRange('A', 'X');
    pDestBuf[2] = CGeneral::GetRandomNumberInRange('0', '9');
    pDestBuf[3] = CGeneral::GetRandomNumberInRange('0', '9');

    for (int32 index = 4; index < maxNumChars;)
    {
        pDestBuf[index++] = ' ';
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('0', '9');
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('A', 'X');
        pDestBuf[index++] = CGeneral::GetRandomNumberInRange('A', 'X');
    }

    return TRUE;
}

void CCustomCarPlateMgr::Shutdown()
{
    if (pCharsetTex)
    {
        RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
        RwRasterUnlock(pCharsetRaster);
        pLockedCharsetRaster = NULL;

        RwTextureDestroy(pCharsetTex);
        pCharsetTex = NULL;
    }

    for (int32 i = 0; i < CARPLATEMGR_PLATEDESIGN_NUM; i++)
    {
        if (pPlatebackTexTab[i])
        {
            RwTextureDestroy(pPlatebackTexTab[i]);
            pPlatebackTexTab[i] = NULL;
        }
    }

    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (vehicleTxdSlot != -1)
        CTxdStore::RemoveTxd(vehicleTxdSlot);
}

uint8 CCustomCarPlateMgr::GetMapRegionPlateDesign()
{
    uint8 plateDesign = 0;  // unused: libGTASA's DWARF (610, const 0)
    // no case for SF here, which the default covers: with it, cl makes a jump table where the original compares
    switch (CWeather::WeatherRegion)
    {
    case WEATHERREGION_LA:
        return CARPLATE_DESIGN_LA;
    case WEATHERREGION_VEGAS:
    case WEATHERREGION_DESERT:
        return CARPLATE_DESIGN_VEGAS;
    }

    return CARPLATE_DESIGN_SF;
}

// PC returns the character's cell in the charset, which the caller scales, where Android returns the byte offsets
// a letter's column and row in platecharset's grid of characters (Android has the literals)
static void getCharPXPY(uint8 letter, int32 *PX, int32 *PY)
{
    int32 px, py;

    switch (letter)
    {
    case 'A':
    case 'a':
        px = 0;
        py = 0;
        break;
    case 'B':
    case 'b':
        px = 1;
        py = 0;
        break;
    case 'C':
    case 'c':
        px = 2;
        py = 0;
        break;
    case 'D':
    case 'd':
        px = 3;
        py = 0;
        break;
    case 'E':
    case 'e':
        px = 0;
        py = 1;
        break;
    case 'F':
    case 'f':
        px = 1;
        py = 1;
        break;
    case 'G':
    case 'g':
        px = 2;
        py = 1;
        break;
    case 'H':
    case 'h':
        px = 3;
        py = 1;
        break;
    case 'I':
    case 'i':
        px = 0;
        py = 2;
        break;
    case 'J':
    case 'j':
        px = 1;
        py = 2;
        break;
    case 'K':
    case 'k':
        px = 2;
        py = 2;
        break;
    case 'L':
    case 'l':
        px = 3;
        py = 2;
        break;
    case 'M':
    case 'm':
        px = 0;
        py = 3;
        break;
    case 'N':
    case 'n':
        px = 1;
        py = 3;
        break;
    case 'O':
    case 'o':
        px = 2;
        py = 3;
        break;
    case 'P':
    case 'p':
        px = 3;
        py = 3;
        break;
    case 'Q':
    case 'q':
        px = 0;
        py = 4;
        break;
    case 'R':
    case 'r':
        px = 1;
        py = 4;
        break;
    case 'S':
    case 's':
        px = 2;
        py = 4;
        break;
    case 'T':
    case 't':
        px = 3;
        py = 4;
        break;
    case 'U':
    case 'u':
        px = 0;
        py = 5;
        break;
    case 'V':
    case 'v':
        px = 1;
        py = 5;
        break;
    case 'W':
    case 'w':
        px = 2;
        py = 5;
        break;
    case 'X':
    case 'x':
        px = 3;
        py = 5;
        break;
    case 'Y':
    case 'y':
        px = 0;
        py = 6;
        break;
    case 'Z':
    case 'z':
        px = 1;
        py = 6;
        break;
    case '0':
        px = 2;
        py = 6;
        break;
    case '1':
        px = 3;
        py = 6;
        break;
    case '2':
        px = 0;
        py = 7;
        break;
    case '3':
        px = 1;
        py = 7;
        break;
    case '4':
        px = 2;
        py = 7;
        break;
    case '5':
        px = 3;
        py = 7;
        break;
    case '6':
        px = 0;
        py = 8;
        break;
    case '7':
        px = 1;
        py = 8;
        break;
    case '8':
        px = 2;
        py = 8;
        break;
    case '9':
        px = 3;
        py = 8;
        break;
    case ' ':
        px = 0;
        py = 9;
        break;
    default:
        px = 0;
        py = 9;
        break;
    }

    *PX = px;
    *PY = py;
}

// a palette line needs its 3 components, each clamped to 255; the alpha is always 128 (Android's values)
bool8 CCustomCarPlateMgr::LoadPlatecharsetDat(const char *pFilename, uint8 *pDstPal, int32 maxNumPalettes,
                                              int32 maxNumPalColors)
{
    CFileMgr::SetDir("DATA");
    s_native fid = CFileMgr::OpenFile(pFilename, "r");
    CFileMgr::SetDir("");

    const uint32 maxDestPalCount = maxNumPalettes * maxNumPalColors;
    uint32 *pDestPal = (uint32 *)pDstPal;
    uint32 pDestPalCount = 0;

    char *pLine;
    uint32 tokenCount = 0;
    int32 lineCount = 0;

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (!strcmp(pLine, ";the end"))
            break;

        if (pLine[0] == ';')
            continue;

        // PC clears the count before splitting the line, where Android does it after
        tokenCount = 0;
        char seps[] = " \t";
        char *token = strtok(pLine, seps);
        RwRGBA rgba;

        do
        {
            switch (tokenCount)
            {
            case 0:
            {
                uint16 r = atoi(token);
                rgba.red = r > 255 ? 255 : r;
                break;
            }
            case 1:
            {
                uint16 g = atoi(token);
                rgba.green = g > 255 ? 255 : g;
                break;
            }
            case 2:
            {
                uint16 b = atoi(token);
                rgba.blue = b > 255 ? 255 : b;
                break;
            }
            }

            token = strtok(NULL, seps);
            tokenCount++;
        } while (token);

        if (tokenCount < 3)
            return FALSE;

        rgba.alpha = 128;

        // packed by hand where Android reads the struct as a uint32, which keeps it in memory here
        const uint32 elem = (rgba.alpha << 24) | (rgba.blue << 16) | (rgba.green << 8) | rgba.red;
        pDestPal[pDestPalCount++] = elem;
        lineCount++;
    }

    CFileMgr::CloseFile(fid);

    return TRUE;
}

// PC's has no palette and doesn't set rwRASTERDECALZ, and the charset raster stays locked from Initialise
static bool8 drawPlateTextEE(char *TheText, RwRaster *pCharsetRaster, uint16 *pPalette1555, RwRaster *pPlateRaster)
{
#if defined(PLATFORM_PSP)
    // the letters are copied as PC's 32-bit pixels from their places in PC's picture: a charset of another format or
    // size (an older conversion's) gives no plate rather than reads past it
    if (pCharsetRaster->depth != 32 || RwRasterGetStride(pCharsetRaster) != CARPLATE_CHARSET_COLUMNS * CARPLATE_CHAR_BYTES ||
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

    for (int32 LETTER = 0; LETTER < CARPLATE_NUM_CHARS; LETTER++)
    {
        // the original sets both to 1 before the call
        int32 PX = 1, PY = 1;
        getCharPXPY(TheText[LETTER], &PX, &PY);

        uint8 *Src = pCharset + (PY * (CARPLATE_CHAR_HEIGHT * CARPLATE_CHARSET_COLUMNS) + PX) * CARPLATE_CHAR_BYTES;
        uint8 *Dst = &pDestRaster[LETTER * CARPLATE_CHAR_BYTES];

        for (int32 j = 0; j < CARPLATE_CHAR_HEIGHT; j++)
        {
            // a row through two cursors, where Android writes pDst[k] = pSrc[k]: with that, cl merges the two
            // addresses into one pointer and their difference, and spills the letter index, which the original doesn't
            uint8 *_src8 = Src;
            uint8 *_dst8 = Dst;
            for (int32 k = 0; k < CARPLATE_CHAR_BYTES; k++)
                *_dst8++ = *_src8++;

            Src += srcStride;
            Dst += dstStride;
        }
    }

    RwRasterUnlock(pPlateRaster);

    return TRUE;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlatebackTexture(RpMaterial *pMaterial, uint8 plateDesign)
{
    if (plateDesign == CARPLATE_DESIGN_DEFAULT)
        plateDesign = GetMapRegionPlateDesign();

    RpMaterialSetTexture(pMaterial, pPlatebackTexTab[plateDesign]);

    return pMaterial;
}

// PC's picks the region's design itself, makes a 24-bit raster and has no flag 0x1000
RwTexture *CCustomCarPlateMgr::CreatePlateTexture(char *PlateText, uint8 plateDesign)
{
    if (plateDesign == CARPLATE_DESIGN_DEFAULT)
        plateDesign = GetMapRegionPlateDesign();

    RwRaster *plateRaster;
    const uint32 BPP = 32;
    const uint32 flags = rwRASTERTYPETEXTURE | rwRASTERFORMAT888;

    plateRaster = RwRasterCreate(CARPLATE_NUM_CHARS * CARPLATE_CHAR_WIDTH, CARPLATE_CHAR_HEIGHT, BPP, flags);
    if (!plateRaster)
        return NULL;

    RwRaster *pCharsetRaster = RwTextureGetRaster(pCharsetTex);
    if (!pCharsetRaster)
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    if (!drawPlateTextEE(PlateText, pCharsetRaster, pPalette1555Tab[plateDesign], plateRaster))
    {
        RwRasterDestroy(plateRaster);
        return NULL;
    }

    RwTexture *pTex = RwTextureCreate(plateRaster);
    if (!pTex)
        return NULL;

    RwTextureSetName(pTex, PlateText);
    RwTextureSetFilterMode(pTex, rwFILTERNEAREST);

    return pTex;
}

static RpMaterial *SetCarPlateMatAfterUpgradeCB(RpMaterial *pMaterial, void *pData)
{
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    char *pName;
    if (pTexture && (pName = RwTextureGetName(pTexture)) != NULL)
    {

        if (!_stricmp("carplate", pName))
        {
            RpGeometryReplaceOldMaterialWithNewMaterial((RpGeometry *)pData, pMaterial, pPlateMaterial);
        }
        else if (!_stricmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateAfterUpgradeCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatAfterUpgradeCB, pGeom);

    return pAtomic;
}

bool8 CCustomCarPlateMgr::SetupClumpAfterVehicleUpgrade(RpClump *pClump, RpMaterial *pCarPlateMaterial,
                                                        uint8 plateDesign)
{
    if (!pCarPlateMaterial)
        return FALSE;

    currentCarPlateDesign = plateDesign;
    pPlateMaterial = pCarPlateMaterial;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateAfterUpgradeCB, NULL);

    return TRUE;
}

RpMaterial *CCustomCarPlateMgr::SetupMaterialPlateTexture(RpMaterial *pMaterial, char *PlateText, uint8 plateDesign)
{
    if (!pMaterial)
        return NULL;

    RwTexture *newPlateTex = CreatePlateTexture(PlateText, plateDesign);
    if (!newPlateTex)
        return NULL;

    RpMaterialSetTexture(pMaterial, newPlateTex);
    RwTextureDestroy(newPlateTex);

    return pMaterial;
}

static RpMaterial *SetCarPlateMatCB(RpMaterial *pMaterial, void *pData)
{
    char *pText = (char *)pData;

    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);
    char *pName;
    if (pTexture && (pName = RwTextureGetName(pTexture)) != NULL)
    {

        if (!_stricmp("carplate", pName))
        {
            pPlateMaterial = pMaterial;
            CCustomCarPlateMgr::SetupMaterialPlateTexture(pMaterial, pText, currentCarPlateDesign);
        }
        else if (!_stricmp("carpback", pName))
        {
            CCustomCarPlateMgr::SetupMaterialPlatebackTexture(pMaterial, currentCarPlateDesign);
        }
    }

    return pMaterial;
}

static RpAtomic *SetCustomCarPlateCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpGeometryForAllMaterials(pGeom, SetCarPlateMatCB, pData);

    return pAtomic;
}

RpMaterial *CCustomCarPlateMgr::SetupClump(RpClump *pClump, char *pText, uint8 plateDesign)
{
    currentCarPlateDesign = plateDesign;
    pPlateMaterial = NULL;

    RpClumpForAllAtomics(pClump, SetCustomCarPlateCB, pText);

    return pPlateMaterial;
}
