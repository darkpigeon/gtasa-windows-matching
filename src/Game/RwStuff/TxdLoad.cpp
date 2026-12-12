#include "../Core/dma.h"
#include "../Core/Directory.h"
#include "../Core/FileMgr.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Effects/fx.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include <rwcore.h>
#include <rpanisot.h>
// the original's file works out Camera.h's constants at startup (8556a0, #383)
#include "../Core/Camera.h"

// gGameState and MessageLoop
#include "../win/osw.h"
// DoRWStuffStartOfFrame, DoRWStuffEndOfFrame (PC's takes nothing, where Android's takes a bool) and LoadingScreen
#include "../Core/Main.h"
#include "handy.h"

// The numbers left bare in this file (#4452): ConvertingTexturesScreen's layout on the 640 x 448 screen (the bar, the
// box and the text, scaled by HUD_STRETCH_X/Y), its CRGBA colours and font scale, and DoRWStuffStartOfFrame's full alpha,
// written as literals by Android's TxdLoad.cpp too; CreateTxdImageForVideoCard's sizes are explained at its FAKEMATCH

typedef struct _rwStreamTexDictionary rwStreamTexDictionary;

struct _rwStreamTexDictionary
{
    RwUInt16 numTextures;  // 0x0
    RwUInt16 deviceId;  // 0x2
};

// Android's, defined the other way round: the original's .bss (c87fe8-c88000) has them in Android's order, and the
// precompiled header lays out the last defined first
// labelled anisotropySupported: PC's counterpart of Android's CheckAniso (isAnisotropySupported, 0x746940) sets it from
// the D3D9 caps
bool AnisoAvailable;
int32 rasNumLoaded;
float rasLoadTime;
int32 texNumLoaded;
float texLoadTime;

static int32 numberTextures = -1;
static int32 streamPosition;

RwTexture *destroyTexture(RwTexture *pTexture, void *data)
{
    RwTextureDestroy(pTexture);

    return NULL;
}

RwTexture *RwTextureGtaStreamRead(RwStream *stream)
{
    RwUInt32 size, version;
    RwTexture *pTexture;

    if (!RwStreamFindChunk(stream, rwID_TEXTURENATIVE, &size, &version))
    {
        return NULL;
    }

    float t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond();

    if (!RWSRCGLOBAL(stdFunc[rwSTANDARDNATIVETEXTUREREAD])(stream, &pTexture, size))
    {
        return NULL;
    }

    if (gGameState == 8)  // GameState.h's GS_INIT_PLAYING_GAME (a header this unit doesn't include)
    {
        t = CTimer::GetCurrentTimeInCycles() / (float)CTimer::GetCyclesPerMillisecond() - t;
        texLoadTime = (texLoadTime * texNumLoaded + t) / (texNumLoaded + 1);
        texNumLoaded++;
    }

    // PC's returns early here, where Android's wraps the filter mode in if (pTexture), and sets the anisotropy too
    if (!pTexture)
    {
        return NULL;
    }

    uint32 texFilterMode = RwTextureGetFilterMode(pTexture);

    if (texFilterMode == rwFILTERNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
    else if (texFilterMode == rwFILTERMIPNEAREST)
    {
        RwTextureSetFilterMode(pTexture, rwFILTERMIPLINEAR);
    }

    if (AnisoAvailable)
    {
        if (RpAnisotTextureGetMaxAnisotropy(pTexture) >= 1 && g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
        {
            RpAnisotTextureSetMaxAnisotropy(pTexture, RpAnisotGetMaxSupportedMaxAnisotropy());
        }
    }

    return pTexture;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead(RwStream *pStream)
{
    RwUInt32 size, version;
    rwStreamTexDictionary binTexDict;
    RwTexDictionary *texDict;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = RwTexDictionaryCreate();
    if (!texDict)
    {
        return NULL;
    }

    while (binTexDict.numTextures--)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
    }

    return texDict;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead1(RwStream *pStream)
{
    RwUInt32 size, version;
    rwStreamTexDictionary binTexDict;
    RwTexDictionary *texDict;

    numberTextures = 0;

    if (!RwStreamFindChunk(pStream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(pStream, &binTexDict, size) != size)
    {
        return NULL;
    }

    texDict = RwTexDictionaryCreate();
    if (!texDict)
    {
        return NULL;
    }

    numberTextures = binTexDict.numTextures / 2;

    while (binTexDict.numTextures > numberTextures)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
        binTexDict.numTextures--;
    }

    numberTextures = binTexDict.numTextures;
    streamPosition = pStream->Type.memory.position;

    return texDict;
}

RwTexDictionary *RwTexDictionaryGtaStreamRead2(RwStream *pStream, RwTexDictionary *texDict)
{
    RwStreamSkip(pStream, streamPosition - pStream->Type.memory.position);

    while (numberTextures--)
    {
        RwTexture *pTexture = RwTextureGtaStreamRead(pStream);

        if (!pTexture)
        {
            RwTexDictionaryForAllTextures(texDict, destroyTexture, NULL);
            RwTexDictionaryDestroy(texDict);
            return NULL;
        }

        RwTexDictionaryAddTexture(texDict, pTexture);
    }

    return texDict;
}

// PC's reads with CFileMgr::Read, where Android's uses ReadEndian
void ReadVideoCardCapsFile(uint32 &regRasterType32, uint32 &regRasterType24, uint32 &regRasterType16,
                           uint32 &regRasterType8)
{
    regRasterType32 = -1;
    regRasterType24 = -1;
    regRasterType16 = -1;
    regRasterType8 = -1;

    s_native fid = CFileMgr::OpenFile("DATA\\CAPS.DAT", "rb");
    if (fid)
    {
        CFileMgr::Read(fid, (char *)&regRasterType32, sizeof(regRasterType32));
        CFileMgr::Read(fid, (char *)&regRasterType24, sizeof(regRasterType24));
        CFileMgr::Read(fid, (char *)&regRasterType16, sizeof(regRasterType16));
        CFileMgr::Read(fid, (char *)&regRasterType8, sizeof(regRasterType8));
        CFileMgr::CloseFile(fid);
    }
}

bool CanVideoCardDoDXT()
{
    return true;
}

bool CheckVideoCardCaps()
{
    return true;
}

void WriteVideoCardCapsFile()
{
}

// PC's calls MessageLoop first, and its scales multiply by the screen size over 640 or 448 (Android's divide first and
// multiply after, which cl folds into one constant)
void ConvertingTexturesScreen(uint32 num, uint32 total, const char *pMsg)
{
    float y = 80.0f;  // unused: libGTASA's DWARF (439, its location list holds 80.0f)

    MessageLoop();

    if (DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255))
    {
        CFont::InitPerFrame();
        DefinedState2d();

        CLoadingScreen::RenderSplash();

        // Widescreen (#5554): the progress box is drawn on the splash, as a 4:3 screen in the middle
        CSprite2d::BeginCentred43();
        CSprite2d::DrawRect(CRect(200.0f * HUD_STRETCH_X,
                                  240.0f * HUD_MULT_Y,
                                  440.0f * HUD_STRETCH_X,
                                  248.0f * HUD_MULT_Y),
                            CRGBA(64, 64, 64, 255));

        float barSize = (float)num / (float)total;

        CSprite2d::DrawRect(CRect(200.0f * HUD_STRETCH_X,
                                  240.0f * HUD_MULT_Y,
                                  (200.0f + barSize * 240.0f) * HUD_STRETCH_X,
                                  248.0f * HUD_MULT_Y),
                            CRGBA(255, 217, 106, 255));
        CSprite2d::DrawRect(CRect(120.0f * HUD_STRETCH_X,
                                  150.0f * HUD_MULT_Y,
                                  RsGlobal.screenWidth - 120.0f * HUD_STRETCH_X,
                                  RsGlobal.screenHeight - 220.0f * HUD_MULT_Y),
                            CRGBA(50, 50, 50, 210));

        CFont::SetBackground(false, false);
        CFont::SetProportional(true);
        CFont::SetScale(0.45 * HUD_STRETCH_X,
                        0.7 * HUD_MULT_Y);
        CFont::SetWrapx(RsGlobal.screenWidth - 170.0f * HUD_STRETCH_X);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetColor(CRGBA(255, 217, 106, 255));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);

        CFont::PrintString(170.0f * HUD_STRETCH_X,
                           160.0f * HUD_MULT_Y, TheText.Get(pMsg));

        RenderFontBuffer();
        CSprite2d::EndCentred43();
        DoRWStuffEndOfFrame();
    }
}

void DealWithTxdWriteError(uint32 num, uint32 total, const char *pError)
{
    while (!RsGlobal.quit)
    {
        ConvertingTexturesScreen(num, total, pError);
        CPad::UpdatePads();

        if (CPad::GetPad(0)->GetEscapeJustDown())
            break;
    }

    RsGlobal.quit = FALSE;
    LoadingScreen(NULL, NULL, NULL);
    RsGlobal.quit = TRUE;
}

// libGTASA's DWARF keeps this function's five locals, in this order and at these lines: filename (char[64], 503), i
// (int32, 504), pZero (char *, 505), pDirectory (CDirectory *, 506) and dirInfo (CDirectory::DirectoryInfo, 507), all
// at function scope. Only pDirectory's allocation has rows (506); the next row is the return (612), so clang compiled
// lines 508-611 out, and PC keeps only the allocations ahead of them: 0x800 bytes, then the directory, with neither
// freed. pZero's 0x800 comes ahead of the directory on PC and its declaration is the line before pDirectory's, so it is
// pZero's initialiser (clang drops an unused new[]; cl keeps it)
bool CreateTxdImageForVideoCard()
{
    char filename[64];
    int32 i;
    char *pZero = new char[2048];
    CDirectory *pDirectory = new CDirectory(5000);
    CDirectory::DirectoryInfo dirInfo;

    // FAKEMATCH (#4216): a dead block that holds the function in cl's emission order (the bytes are the same without
    // it), whose text is partly inferred. Backed: the locals above and their types (a sector-sized buffer named for
    // zeroes, a 5000-entry directory, a DirectoryInfo and a 64-character filename, so the image of the texture
    // dictionaries and its directory were built here); the DealWithTxdWriteError call (the original's copy, 7315a0,
    // comes out after DealWithTxdWriteError, which nothing in the exe calls, and with no call it comes out first, ahead
    // of ConvertingTexturesScreen), whose (num, total) take the loop's i of the directory's 5000; and AddItem, the only
    // CDirectory member that takes a DirectoryInfo. Inferred: the `if (0)` (what compiled it out on both is unknown),
    // the name and padding statements, the error's condition and its message key (TheText's key; none is known), the
    // frees (neither binary frees either allocation, which doesn't show the original did so in the part it compiled
    // out), and the writing itself, whose locals (a stream or file id) would have been in an inner block, since the
    // function's own scope has none
    if (0)
    {
        memset(pZero, 0, 2048);
        for (i = 0; i < 5000; i++)
        {
            strcpy(dirInfo.name, filename);
            if (dirInfo.size == 0)
                DealWithTxdWriteError(i, 5000, filename);
            pDirectory->AddItem(dirInfo);
        }
        delete pDirectory;
        delete[] pZero;
    }

    return true;
}
