// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "font.h"

#include <rwcore.h>
#include <stdio.h>
#include <string.h>

#include "sprite2d.h"
#include "../Control/script.h"
#include "../FrontEnd/hud_colour.h"
#include "../Core/FileLoader.h"
#include "../Core/FileMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Rect.h"
#include "../RwStuff/TxdStore.h"
#include "../skeleton/skeleton.h"
#include "../Text/messages.h"
// Android's include: with it, ParseToken comes out in the original's place (#3750)
#include "../Text/text.h"
// the original's file works out Camera.h's constants at startup (854d80, #383)
#include "../Core/Camera.h"
#include "../Core/Debug.h"

#include "Sprite.h"
#include "PadGlyphs.h"

// The numbers left bare in this file (#4452) are Android's literals too (the font buffer's 52 is twice Android's 26),
// most explained where they're used: PrintChar's texture insets, the 3-character tokens, the text buffers, the font
// buffer's room kept free and its 4-byte alignment (& 3), the subscripts of fonts.dat's widths (num[0] to num[7], a
// line's FONT_PROP_WIDTHS_PER_LINE), FindSubFontCharacter's character map, foreign_table and
// RemapCharacterWithoutGraphic; 255 is a colour's or the alpha fade's full value

bool8 CFont::NewLine;
uint8 CFont::PS2Symbol;
CFontDetails CFont::Details;
CFontRenderState CFont::RenderState;
CSprite2d CFont::Sprite[NUM_FONT_TEXTURES];
CSprite2d CFont::PS2Sprite[FO_MAX_PS2_SYMBOLS];
// Android's (font.cpp), after the sprites; the original's .bss has it between fontBuffer and PS2Symbol (c718b0), as
// the precompiled header lays the plain ones out last defined first
CFontSize CFont::Size[NUM_FONT_TEXTURES];

// Android's (font.cpp), defined here: PC's entry 0x30 is 0 where Android's is 0x5f. The original's .data has it at 8d5bd8,
// this file's only .data
extern "C" UInt16 foreign_table[128] = {
    0,    0,    0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0xb0, 0,    0,    0,    0, 0,    0,    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0xb1, 0, 0,    0,    0,    0,    0x5f, 0,    0,    0,    0,    0xaf,
    0x80, 0x81, 0x82, 0,    0x83, 0, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d,
    0,    0xad, 0x8e, 0x8f, 0x90, 0, 0x91, 0,    0,    0x92, 0x93, 0x94, 0x95, 0,    0,    0x96,
    0x97, 0x98, 0x99, 0,    0x9a, 0, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f, 0xa0, 0xa1, 0xa2, 0xa3, 0xa4,
    0,    0xae, 0xa5, 0xa6, 0xa7, 0, 0xa8, 0,    0,    0xa9, 0xaa, 0xab, 0xac, 0,    0,    0,
};

static char fontBuffer[FONT_BUFFER_SIZE];
static char *pFontBufferPosn;

void AsciiToGxtChar(const Char *aStr, char *pOutput)
{
    while (*aStr)
        *pOutput++ = *aStr++;
    *pOutput = 0;
}

char *GxtCharStrcat(char *Base, char *Tail)
{
    char *base = Base;
    char *tail = Tail;
    char *ptr = base;
    while (*ptr)
        ptr++;
    while (*tail)
        *ptr++ = *tail++;
    *ptr = 0;
    return Base;
}

char *GxtCharStrcpy(char *Dest, const char *Src)
{
    char *dest = Dest;
    const char *src = Src;
    while (*src)
        *dest++ = *src++;
    *dest = 0;
    return Dest;
}

uint32 GxtCharStrlen(const char *str)
{
    uint32 i = 0;
    while (*str)
    {
        i++;
        str++;
    }
    return i;
}

char *GxtCharOvrStr(char *Base, char *Tail, int place)
{
    char *base = Base;
    char *tail = Tail;
    char *ptr = base;
    int count;
    for (count = 0; count < place; count++)
        ptr++;
    while (*tail)
        *ptr++ = *tail++;
    *ptr = 0;
    return Base;
}

char *GxtCharMakeUpperCase(char *Dest, const char *Src)
{
    char *dest = Dest;
    char *src = (char *)Src;
    while (*src)
    {
        if (*src >= 'a' && *src <= 'z')
            *dest = *src - ('a' - 'A');
        else
            *dest = *src;
        dest++;
        src++;
    }
    *dest = 0;
    return Dest;
}

void MakeUpperCase(char *pString)
{
    while (*pString)
    {
        if (*pString >= 'a' && *pString <= 'z')
            *pString -= 'a' - 'A';
        pString++;
    }
}

void MakeLowerCase(char *pString)
{
    while (*pString)
    {
        if (*pString >= 'A' && *pString <= 'Z')
            *pString += 'a' - 'A';
        pString++;
    }
}

float CFont::GetRenderedCharacterWidth(uint8 Character)
{
    if (Character == '?')
        Character = 0;

    if (RenderState.Proportional == true)
        return Size[RenderState.Style].x[Character];

    return Size[RenderState.Style].NonProportionalWidth;
}

float CFont::GetCharacterSizeFromScript(uint8 Character)
{
    if (Character == '?')
        Character = 0;

    uint8 new_font;
    uint8 extrafont;
    float scale;
    int8 edge;
    bool8 proportional;

    proportional = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextProportional;
    scale = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextXScale;
    edge = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextEdge;
    switch (CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle)
    {
    case FO_FONT_STYLE_HEADING:
        new_font = FO_FONT_STYLE_STANDARD;
        extrafont = SUBFONT_STANDARD;
        break;
    case FO_FONT_STYLE_SPACEAGE:
        new_font = FO_FONT_STYLE_BANK;
        extrafont = SUBFONT_LETTERS_ONLY;
        break;
    default:
        new_font = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame].ScriptTextFontStyle;
        extrafont = SUBFONT_NOT_USED;
        break;
    }

    if (extrafont)
        Character = FindSubFontCharacter(Character, extrafont);
    else
        Character = RemapCharacterWithoutGraphic(Character);

    // the width in a local: summed straight from the table, the original's last block is scheduled otherwise
    if (proportional)
    {
        float fWidth = Size[new_font].x[Character];
        return (fWidth + edge) * scale;
    }
    float fWidth = Size[new_font].NonProportionalWidth;
    return (fWidth + edge) * scale;
}

float CFont::GetCharacterSize(uint8 Character)
{
    if (Character == '?')
        Character = 0;

    if (Details.ExtraFont)
        Character = FindSubFontCharacter(Character, Details.ExtraFont);
    else
        Character = RemapCharacterWithoutGraphic(Character);

    if (Details.Proportional)
        return ((float)Size[Details.Style].x[Character] + Details.EdgeAmount) * Details.ScaleX;
    return ((float)Size[Details.Style].NonProportionalWidth + Details.EdgeAmount) * Details.ScaleX;
}

void CFont::LoadFontValues()
{
    char title[32];  // a section's name, "[REPLACEMENT_SPACE_CHAR]" the longest
    uint8 font_number_in_use = 0;
    int32 num[FONT_PROP_WIDTHS_PER_LINE];
    char *pLine;

    CFileMgr::SetDir("");
    s_native fid = CFileMgr::OpenFile("DATA\\FONTS.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == 0)
            continue;

        sscanf(pLine, "%31s", title);

        if (!strcmp(title, "[TOTAL_FONTS]"))
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
        }
        else if (!strcmp(title, "[FONT_ID]"))
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            font_number_in_use = num[0];
        }
        else if (!strcmp(title, "[REPLACEMENT_SPACE_CHAR]"))
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].x[FONT_REPLACEMENT_SPACE_CHAR] = num[0];
        }
        else if (!strcmp(title, "[PROP]"))
        {
            for (uint16 char_num = 0; char_num < FONT_NUM_PROP_CHARACTERS; char_num += FONT_PROP_WIDTHS_PER_LINE)
            {
                pLine = CFileLoader::LoadLine(fid);
                sscanf(pLine, "%d  %d  %d  %d  %d  %d  %d  %d", &num[0], &num[1], &num[2], &num[3], &num[4], &num[5],
                       &num[6], &num[7]);
                for (uint8 c = 0; c < FONT_PROP_WIDTHS_PER_LINE; c++)
                    Size[font_number_in_use].x[char_num + c] = num[c];
            }
        }
        else if (!strcmp(title, "[UNPROP]"))
        {
            pLine = CFileLoader::LoadLine(fid);
            sscanf(pLine, "%d", &num[0]);
            Size[font_number_in_use].NonProportionalWidth = num[0];
        }
    }

    CFileMgr::CloseFile(fid);
}

void CFont::Shutdown()
{
    int32 fontTxdId;

    Sprite[0].Delete();
    Sprite[1].Delete();

    fontTxdId = CTxdStore::FindTxdSlot("fonts");

    CTxdStore::RemoveTxdSlot(fontTxdId);

    for (uint8 c = FO_PS2_DPAD_UP; c < FO_PS2_CROSS; c++)  // the d-pad's four, the only ones Initialise loads
        PS2Sprite[c].Delete();

    fontTxdId = CTxdStore::FindTxdSlot("ps2btns");
    CTxdStore::RemoveTxdSlot(fontTxdId);

    CPadGlyphs::Shutdown();  // #5634
}

// a button symbol's width at the current scale, as PrintChar draws it and RenderFontBuffer steps past it. Its own
// parentheses are what RenderFontBuffer needs (#1766)
// real name unknown: named from its use in CFont::PrintChar and RenderFontBuffer (was UNK_MACRO_719840)
#define BUTTON_SPRITE_WIDTH() (RenderState.ScaleY * 17.0f)
// a button symbol's top and bottom below the text's y, at the current scale (PrintChar). Real names unknown: Android
// has the literals
#define BUTTON_SPRITE_TOP 2.0f  // real name unknown
#define BUTTON_SPRITE_BOTTOM 19.0f  // real name unknown

void CFont::InitPerFrame()
{
    SetDropShadowPosition(0);
    NewLine = false;
    PS2Symbol = FO_PS2_NONE;
    RenderState.Style = -1;
    pFontBufferPosn = fontBuffer;
    CSprite::InitSpriteBuffer();
}

// PC's has no Japanese, Korean or Russian branch, and only clips against the screen's edges.
void CFont::PrintChar(float x, float y, uint8 Character)
{
#if defined(PLATFORM_PSP)
    // the screen's edges where the 2D transform puts them (on a wide screen the stretched screen's -E and W + E: the
    // HUD's pieces moved to its edges, CSprite2d::AnchorHud, are past 0 and W)
    if (y < 0.0f || RsGlobal.screenHeight < y || x < CSprite2d::UnmapScreenX(0.0f) ||
        CSprite2d::UnmapScreenX((float)RsGlobal.screenWidth) < x)
        return;
#else
    if (y < 0.0f || RsGlobal.screenHeight < y || x < 0.0f || RsGlobal.screenWidth < x)
        return;
#endif

    // a pad's button glyph (#5634): square, in the box PC gives its PS2 symbols
    if (PS2Symbol >= FO_PAD_GLYPH_FIRST)
    {
        CRect rect(x, y + RenderState.ScaleY * BUTTON_SPRITE_TOP, x + CPadGlyphs::Width(RenderState.ScaleY),
                   y + RenderState.ScaleY * BUTTON_SPRITE_BOTTOM);
        CPadGlyphs::Draw(PS2Symbol - FO_PAD_GLYPH_FIRST, rect, RenderState.Colour.alpha);
        return;
    }

    if (PS2Symbol)
    {
        CRect rect(x, y + RenderState.ScaleY * BUTTON_SPRITE_TOP, x + BUTTON_SPRITE_WIDTH(),
                   y + RenderState.ScaleY * BUTTON_SPRITE_BOTTOM);
        PS2Sprite[PS2Symbol].Draw(rect, CRGBA(255, 255, 255, RenderState.Colour.alpha));
        return;
    }
    else
    {
        bool8 CharacterIsSpace;
        float Texx, Texy;
        float Width;

        CharacterIsSpace = false;
        if (Character == 0 || Character == '?')
        {
            CharacterIsSpace = true;
            Character = 0;
        }

        Width = GetRenderedCharacterWidth(Character) / FONT_GLYPH_SIZE;

        if (RenderState.ExtraFont == true && Character == FONT_REPLACEMENT_SPACE_CHAR)
            Character = 0;

        Texy = Character >> 4;
        Texx = Character & 0xF;
        Texx = Texx / FONT_TEXTURE_COLUMNS;

        if (RenderState.Style == FO_FONT_STYLE_BANK || RenderState.Style == FO_FONT_STYLE_STANDARD)
        {
            // The insets below (0.0021f, 0.001f, 0.015f...) keep the cell's edges, and the neighbouring glyphs, out of
            // the quad; a sloped glyph's cell is shifted down a little (0.015f, 0.01f)
            Texy = Texy / FONT_TALL_TEXTURE_ROWS;
            if (!CharacterIsSpace && RenderState.Slope == 0.0f)
            {
                if (Character >= FONT_FIRST_SHORT_GLYPH)
                {
                    CRect rect(x, y, x + RenderState.ScaleX * FONT_GLYPH_SIZE,
                               y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_GLYPH_SIZE));
                    CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.0021f,
                                           Texx + FONT_GLYPH_U - 0.001f, Texy + 0.0021f, Texx,
                                           Texy + FONT_TALL_GLYPH_V - 0.016f, Texx + FONT_GLYPH_U - 0.001f,
                                           Texy + FONT_TALL_GLYPH_V - 0.015f);
                }
                else
                {
                    CRect rect(x, y, x + RenderState.ScaleX * FONT_GLYPH_SIZE,
                               y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_TALL_GLYPH_HEIGHT));
                    CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.0021f,
                                           Texx + FONT_GLYPH_U - 0.001f, Texy + 0.0021f, Texx,
                                           Texy + FONT_TALL_GLYPH_V - 0.0021f, Texx + FONT_GLYPH_U - 0.001f,
                                           Texy + FONT_TALL_GLYPH_V - 0.0021f);
                }
            }
            else if (!CharacterIsSpace)
            {
                CRect rect(x, y + 0.015f, x + RenderState.ScaleX * FONT_GLYPH_SIZE,
                           y + 0.015f + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_TALL_GLYPH_HEIGHT));
                CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy + 0.00055f, Texx + FONT_GLYPH_U - 0.001f,
                                       Texy + 0.0021f + 0.01f, Texx, Texy + FONT_TALL_GLYPH_V - 0.009f,
                                       Texx + FONT_GLYPH_U - 0.001f, Texy + FONT_TALL_GLYPH_V - 0.0021f + 0.01f);
            }
        }
        else
        {
            Texy = Texy / FONT_TEXTURE_ROWS;
            if (!CharacterIsSpace)
            {
                CRect rect(x, y, x + Width * (RenderState.ScaleX * FONT_GLYPH_SIZE),
                           y + HALF_GLYPH_HEIGHT(RenderState.ScaleY, FONT_GLYPH_SIZE));
                CSprite2d::AddToBuffer(rect, RenderState.Colour, Texx, Texy, Texx + Width / FONT_TEXTURE_COLUMNS, Texy,
                                       Texx, Texy + FONT_GLYPH_V, Texx + Width / FONT_TEXTURE_COLUMNS - 0.0001f,
                                       Texy + FONT_GLYPH_V - 0.0001f);
            }
        }
    }
}

// The only user of CFontRenderState's generated operator=, which wouldn't be emitted without it. The parentheses round
// the PS2 symbol's width load EdgeAmount before ScaleY, as the original does.
void CFont::RenderFontBuffer()
{
    uint8 ThisChar;
    CRGBA rgba;
    CRGBA temp_rgba;

    if (pFontBufferPosn == fontBuffer)
        return;

#if defined(PLATFORM_PSP)
    // the text's places have the HUD's side in them already (RenderString)
    const float hudShift = CSprite2d::ms_fScreenXShift;
    CSprite2d::ms_fScreenXShift = 0.0f;
#endif
    Sprite[RenderState.Style].SetRenderState();

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    char *pBufferPosn = fontBuffer;
    RenderState = *(CFontRenderState *)pBufferPosn;

    float x = RenderState.x;
    float y = RenderState.y;

    rgba = RenderState.Colour;

    pBufferPosn += sizeof(CFontRenderState);

    while (pBufferPosn < pFontBufferPosn)
    {
        if (*pBufferPosn == '\0')
        {
            pBufferPosn++;
            while ((u_native)pBufferPosn & 3)
                pBufferPosn++;

            if (pBufferPosn >= pFontBufferPosn)
                break;

            RenderState = *(CFontRenderState *)pBufferPosn;

            x = RenderState.x;
            y = RenderState.y;

            temp_rgba = RenderState.Colour;
            rgba = temp_rgba;

            pBufferPosn += sizeof(CFontRenderState);
        }

        PS2Symbol = FO_PS2_NONE;

        while (*pBufferPosn == '~' && !PS2Symbol)
        {
            pBufferPosn = ParseToken(pBufferPosn, rgba, RenderState.Shadow, NULL);

            if (!RenderState.Shadow)
                RenderState.Colour = rgba;
        }

        // A string that ends on a token (ZERO2's fuel counter "FUEL ~1~", a closing "~w~") has nothing left to draw.
        // PC went on to its terminator as character 0 - ' ' = 224. A sub-font leaves that as 224, past fonts.dat's 209
        // widths (Size[].x[224], out of bounds), and PrintChar drew its cell after the string: row 14 of the texture's
        // 12.8, so the HUD's clamped last texel row, empty in font2 (the counters' style) but a white bar in font1 (the
        // heading style). Android stops here too. A button token (PS2Symbol) at the end is still drawn below
        if (*pBufferPosn == '\0' && !PS2Symbol)
            continue;

        ThisChar = *pBufferPosn - ' ';

        if (RenderState.ExtraFont)
            ThisChar = FindSubFontCharacter(ThisChar, RenderState.ExtraFont);
        else
            ThisChar = RemapCharacterWithoutGraphic(ThisChar);

        if (RenderState.Slope != 0.0f)
            y = RenderState.Slope * (RenderState.SlopeRefX - x) + RenderState.SlopeRefY;

        if (!PS2Symbol || !RenderState.Shadow)
            PrintChar(x, y, ThisChar);

        if (PS2Symbol >= FO_PAD_GLYPH_FIRST)
            x += RenderState.EdgeAmount + CPadGlyphs::Width(RenderState.ScaleY);
        else if (PS2Symbol)
        {
            x += RenderState.EdgeAmount + BUTTON_SPRITE_WIDTH();
        }
        else
            x += (GetRenderedCharacterWidth(ThisChar) + RenderState.EdgeAmount) * RenderState.ScaleX;

        if (ThisChar == 0)
            x += RenderState.PixelsToAdd;

        if (*pBufferPosn != '\0' && !PS2Symbol)
            pBufferPosn++;

        if (PS2Symbol)
        {
            PS2Symbol = FO_PS2_NONE;
            Sprite[RenderState.Style].SetRenderState();
        }
    }

    CSprite::FlushSpriteBuffer();

    CSprite2d::RenderVertexBuffer();

    pFontBufferPosn = fontBuffer;
#if defined(PLATFORM_PSP)
    CSprite2d::ms_fScreenXShift = hudShift;
#endif
}

// Every screen-scaled offset is SCALE_HUD_X / SCALE_HUD_Y, bracketed whole as the macro expands:
// without the outer brackets the fifth edge call loads RsGlobal.screenWidth after reloading y
void CFont::RenderString(float x, float y, char *pCharacterStart, char *pCharacterEnd, float PixelsToAdd)
{
    CRGBA ColourInUse = Details.Color;

    if (RenderState.Style != Details.Style)
    {
        RenderFontBuffer();
        RenderState.Style = Details.Style;
    }

    if (Details.DropAmount != 0.0f)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        Int16 dropAmount = Details.DropAmount;

        Details.Color = Details.DropColor;
        Details.DropAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += SCALE_HUD_X(dropAmount);
            Details.SlopeRefY += SCALE_HUD_Y(dropAmount);
        }

        RenderString(x + SCALE_HUD_X(dropAmount),
                     y + SCALE_HUD_Y(dropAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);

        Details.Color = colour;
        Details.DropAmount = dropAmount;
        Details.Shadow = false;
    }
    else if (Details.EdgeAmount != 0.0f)
    {
        Details.Shadow = true;

        CRGBA colour = Details.Color;
        Int16 edgeAmount = Details.EdgeAmount;

        Details.Color = Details.DropColor;
        Details.EdgeAmount = 0;

        if (Details.Slope != 0.0f)
        {
            Details.SlopeRefX += SCALE_HUD_X(edgeAmount);
            Details.SlopeRefY += SCALE_HUD_Y(edgeAmount);
        }

        RenderString(x + SCALE_HUD_X(edgeAmount),
                     y - SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - SCALE_HUD_X(edgeAmount),
                     y - SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x + SCALE_HUD_X(edgeAmount),
                     y + SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);
        RenderString(x - SCALE_HUD_X(edgeAmount),
                     y + SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd, PixelsToAdd);

        RenderString(x + SCALE_HUD_X(edgeAmount), y, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x - SCALE_HUD_X(edgeAmount), y, pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x, y + SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd,
                     PixelsToAdd);
        RenderString(x, y - SCALE_HUD_Y(edgeAmount), pCharacterStart, pCharacterEnd,
                     PixelsToAdd);

        Details.Color = colour;
        Details.EdgeAmount = edgeAmount;
        Details.Shadow = false;
    }

    // Android's 26 counts its 16-bit characters: PC's text is 8-bit, and the original keeps 52 bytes free
    if (pFontBufferPosn >= &fontBuffer[FONT_BUFFER_SIZE] - (pCharacterEnd - pCharacterStart + 52))
        RenderFontBuffer();

    CFontRenderState *pFontRenderState = (CFontRenderState *)pFontBufferPosn;
#if defined(PLATFORM_PSP)
    pFontRenderState->x = x + CSprite2d::ms_fScreenXShift;  // (the HUD's side, CSprite2d::AnchorHud)
#else
    pFontRenderState->x = x;
#endif
    pFontRenderState->y = y;
    pFontRenderState->ScaleX = Details.ScaleX;
    pFontRenderState->ScaleY = Details.ScaleY;
    pFontRenderState->Colour = Details.Color;
    pFontRenderState->PixelsToAdd = PixelsToAdd;
    pFontRenderState->Slope = Details.Slope;
#if defined(PLATFORM_PSP)
    pFontRenderState->SlopeRefX = Details.SlopeRefX + CSprite2d::ms_fScreenXShift;
#else
    pFontRenderState->SlopeRefX = Details.SlopeRefX;
#endif
    pFontRenderState->SlopeRefY = Details.SlopeRefY;
    pFontRenderState->ExtraFont = Details.ExtraFont;
    pFontRenderState->Proportional = Details.Proportional;
    pFontRenderState->Style = Details.Style;
    pFontRenderState->Shadow = Details.Shadow;
    pFontRenderState->EdgeAmount = Details.EdgeSpace;

    pFontBufferPosn = (char *)((CFontRenderState *)pFontBufferPosn + 1);

    while (pCharacterStart < pCharacterEnd)
    {
        if (*pCharacterStart == '~')
        {
            CRGBA colour = Details.Color;
            const char *pTokenEnd = ParseToken(pCharacterStart, colour, RenderState.Shadow, NULL);

            if (!Details.Shadow && !PS2Symbol)
            {
                Details.Color.red = colour.red;
                Details.Color.green = colour.green;
                Details.Color.blue = colour.blue;
                ColourInUse = Details.Color;
            }

            PS2Symbol = FO_PS2_NONE;

            while (pCharacterStart != pTokenEnd)
                *pFontBufferPosn++ = *pCharacterStart++;
        }
        else
            *pFontBufferPosn++ = *pCharacterStart++;
    }

    *pFontBufferPosn++ = 0;

    while ((u_native)pFontBufferPosn & 3)
        pFontBufferPosn++;

    if (!Details.Shadow)
        Details.Color = ColourInUse;
}

void CFont::PrintStringFromBottom(float x, float Bottomy, char *pCharacters)
{
    Int16 NumberLines;

    NumberLines = GetNumberLines(x, Bottomy, pCharacters);

    // the line's height written out, where Android's calls GetHeight: the original has no copy of font.h's inline (#3901)
    Bottomy -= NumberLines * (HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING);

    if (Details.Slope != 0.0f)
        Bottomy -= Details.Slope * (Details.SlopeRefX - x) + Details.SlopeRefY;

    PrintString(x, Bottomy, pCharacters);
}

void CFont::PrintString(float x, float y, char *pCharacters)
{
    if (*pCharacters != '*' && *pCharacters != '\0')
    {
        if (Details.Background)
        {
            RenderState.Colour.red = Details.Color.red;
            RenderState.Colour.green = Details.Color.green;
            RenderState.Colour.blue = Details.Color.blue;

            CRect TextBox;
            GetTextRect(&TextBox, x, y, pCharacters);

            if (Details.BackgroundOutline)
            {
                TextBox.top -= 1.0f;
                TextBox.bottom += 1.0f;
                TextBox.left -= 1.0f;
                TextBox.right += 1.0f;

                FrontEndMenuManager.DrawWindow(TextBox, NULL, 0, Details.BGColor, false, true);
            }
            else
                CSprite2d::DrawRect(TextBox, Details.BGColor);

            Details.Background = false;
        }

        ProcessStringToDisplay(x, y, pCharacters);
    }
}

Int16 CFont::GetNumberLines(float x, float y, char *pCharacters)
{
    return ProcessCurrentString(false, x, y, pCharacters);
}

void CFont::ProcessStringToDisplay(float x, float y, char *pCharacters)
{
    ProcessCurrentString(true, x, y, pCharacters);
}

// A stand-in for text neither binary can recover (was FAKEMATCH #2647), accepted on class K's footing (#3296,
// 2026-11-20): the loop's second term, `&& *pNewStringChars`, rests on the original's asm, not on any source. It's
// redundant, and it gives the original's second `cmp byte ptr [esi], 0; je` on the way into the loop, with its own
// load. libGTASA's loop line (1561) has rows [9 41~]: the load at column 9 and the compare and branch at 41. r15c puts
// that branch on an `&&` column only when the `&&`'s right-hand term is one LLVM folds away (an always-true flag, a
// repeated test); with one test it's on the keyword. So the original's condition has a folded second term, but its text
// isn't known: this text's `&&` is at column 34, so the original's first term is 7 characters longer, and a folded term
// leaves no rows. cl 13 folds a constant flag (`bool isAscii = true;`, which the DWARF lists at 1553 as const 1) before
// it makes any code, so on PC the term is a real second read. An `if` round the loop shares one load with the loop's
// test instead.
// colour2's (#2632) store placement is the original's: the newline arm's LineCharStart/NumberSpaces/LastWordEndx/
// FirstWord resets after the fCurrentX if/else; TempCoorx = x in else arms; FirstWord, PreviousColourTokenUsed and
// LastWordEndx set ahead of the fCurrentX test; and fCurrentX zeroed at its declaration and again in the else arm.
// (ccv, 2026-11-18) Android's text with these placements, compiled with r15c, gives libGTASA's location lists for all
// of the function's variables exactly (and its code); Android's own placements leave TempCoorx in d9 where libGTASA
// has no location, LastWordEndx's zero starting at +0x88/+0x500 for libGTASA's +0x48/+0x4d2, and without the
// declaration's zero (either test form) fCurrentX lacks or adds a range. That's what keeps FirstWord in bl
// (Details.Centre's range drops from -38 to -58).
// PC's: no Japanese text and no punctuation test before a line break, and a colour token carried over to the next
// line is always copied into NewTempChars ahead of the rest of the string. The space after a word is PC's own: the
// original pushes 0 for GetCharacterSize and steps past the space with no test (GetNextSpace only stops at ' ', '\0'
// or '~', and the other two are tested first).
Int16 CFont::ProcessCurrentString(bool8 PrintTheString, float x, float y, char *NewStringChars)
{
    char *pNewStringChars = NewStringChars;
    char NewTempChars[256];  // a line's rest after a colour token is put back at its start
    bool8 FirstWord;
    Int16 NumberSpaces = 0;
    float LastWordEndx;
    char *LineCharStart;
    float TempLengthTest;
    float TempCoorx;
    Int16 NumberLines = 0;
    char PreviousColourTokenUsed;

    CRGBA original_colour = Details.Color;

    FirstWord = true;
    // RV (#3296): libGTASA's location list starts PreviousColourTokenUsed at a constant 0 from +0x3c, which Android's
    // initialiser reproduces under r15c, and so does an assignment after the colour copy. Its address goes to
    // ParseToken, so cl 13 keeps the store where it's written: as an initialiser it's 716 bytes off from +0x11
    PreviousColourTokenUsed = 0;
    LastWordEndx = 0.0f;

    float fCurrentX = 0.0f;
    LineCharStart = pNewStringChars;
    if (!Details.Centre && !Details.RightJustify)
        fCurrentX = x;
    else
        fCurrentX = 0.0f;

    float fCurrentY = y;

    while (*pNewStringChars != '\0' && *pNewStringChars)
    {
        PS2Symbol = FO_PS2_NONE;

        float WordWidth = GetStringWidth(pNewStringChars, false, false);

        if (*pNewStringChars == '~')
        {
            CRGBA colour;
            pNewStringChars = ParseToken(pNewStringChars, colour, true, &PreviousColourTokenUsed);
        }

        if (!Details.Centre)
        {
            if (Details.RightJustify)
                TempLengthTest = x - Details.RightJustifyWrap;
            else
                TempLengthTest = Details.WrapEnd;
        }
        else
            TempLengthTest = Details.Centrex;

        if ((fCurrentX + WordWidth > TempLengthTest && !FirstWord) || NewLine)
        {
            float PixelsToAdd = 0.0f;
            char *LastCharOfLine;

            // a token is 3 characters, `~x~`: the button's, or the `~n~` that ended the line
            if (PS2Symbol)
                pNewStringChars -= 3;

            if (NewLine)
                LastCharOfLine = pNewStringChars - 3;
            else
                LastCharOfLine = pNewStringChars;

            if (Details.Justify && !Details.Centre)
                PixelsToAdd = (Details.WrapEnd - LastWordEndx) / NumberSpaces;

            if (!Details.Centre)
            {
                if (!Details.RightJustify)
                    TempCoorx = x;
                else
                {
                    fCurrentX -= GetCharacterSize(0);
                    TempCoorx = x - fCurrentX;
                }
            }
            else
                TempCoorx = x - fCurrentX * 0.5f;

            NumberLines++;
            if (PrintTheString)
                RenderString(TempCoorx, fCurrentY, LineCharStart, LastCharOfLine, PixelsToAdd);

            if (PreviousColourTokenUsed)
            {
                sprintf(gString, "~%c~", PreviousColourTokenUsed);

                AsciiToGxtChar(gString, NewTempChars);

                if (NewLine)
                    LastCharOfLine += 3;

                GxtCharStrcat(NewTempChars, LastCharOfLine);
                pNewStringChars = NewTempChars;

                PreviousColourTokenUsed = 0;
            }

            NewLine = false;

            // the line's height written out, where Android's calls GetHeight: the original has no copy of font.h's inline (#3901)
            fCurrentY += HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING;

            if (Details.Centre || Details.RightJustify)
                fCurrentX = 0.0f;
            else
                fCurrentX = x;

            LineCharStart = pNewStringChars;
            NumberSpaces = 0;
            LastWordEndx = 0.0f;
            FirstWord = true;
        }
        else
        {
            fCurrentX += WordWidth;
            pNewStringChars = GetNextSpace(pNewStringChars);

            if (*pNewStringChars == '\0')
            {
                if (!Details.Centre)
                {
                    if (!Details.RightJustify)
                        TempCoorx = x;
                    else
                        TempCoorx = x - fCurrentX;
                }
                else
                    TempCoorx = x - fCurrentX * 0.5f;

                NumberLines++;
                if (PrintTheString)
                    RenderString(TempCoorx, fCurrentY, LineCharStart, pNewStringChars, 0.0f);
            }
            else
            {
                if (!FirstWord)
                    NumberSpaces++;

                if (*pNewStringChars == '~')
                {
                }
                else
                {
                    fCurrentX += GetCharacterSize(0);
                    pNewStringChars++;
                }

                LastWordEndx = fCurrentX;
                FirstWord = false;
            }
        }

        if (PS2Symbol)
            PS2Symbol = FO_PS2_NONE;
    }

    if (PrintTheString)
        SetColor(original_colour);

    return NumberLines;
}

void CFont::GetTextRect(CRect *pRect, float x, float y, char *pCharacters)
{
    UInt8 NumberLines = GetNumberLines(x, y, pCharacters);

    // Fix from SilentPatch (MIT, by Silent; found there by Wesser): a text box's padding scales to the resolution.
    // PC's is 4 pixels at every resolution (FONT_TEXT_RECT_MARGIN), where the text and its box are laid out on the
    // 640 x 448 screen and scaled, so at a higher resolution a text's background box hugged its text
    const float MarginX = SCALE_HUD_X(FONT_TEXT_RECT_MARGIN);
    const float MarginY = SCALE_HUD_Y(FONT_TEXT_RECT_MARGIN);

    if (Details.Centre)
    {
        pRect->left = x - (Details.Centrex * 0.5f + MarginX);
        pRect->right = x + (Details.Centrex * 0.5f + MarginX);
    }
    else if (Details.RightJustify)
    {
        pRect->left = Details.RightJustifyWrap - MarginX;
        pRect->right = x + MarginX;
    }
    else
    {
        pRect->left = x - MarginX;
        pRect->right = Details.WrapEnd + MarginX;
    }

    pRect->top = y - MarginY;
    pRect->bottom =
        y + (HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING) * NumberLines +
        MarginY;
}

float CFont::GetStringWidth(char *pInCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues)
{
    char *pCharacters = pInCharacters;

    float Width = 0.0f;
    bool8 FoundTilda = false;
    bool8 FoundWord = false;
    char TempString[FONT_MAX_WIDTH_STRING];
    Int32 NewCharLoop;

    Int32 TotalLength = CMessages::GetGxtStringLength(pCharacters);

    for (NewCharLoop = 0;
         NewCharLoop < (TotalLength > FONT_MAX_WIDTH_STRING - 1 ? FONT_MAX_WIDTH_STRING - 1 : TotalLength);
         NewCharLoop++)
        TempString[NewCharLoop] = pCharacters[NewCharLoop];
    TempString[NewCharLoop] = 0;

    CMessages::InsertPlayerControlKeysInString(TempString);

    pCharacters = TempString;

    while ((*pCharacters != ' ' || bIncludeSpaces) && *pCharacters != '\0')
    {
        if (*pCharacters == '~')
        {
            if (!bIncludeSpaces && (FoundTilda || FoundWord))
                return Width;

            pCharacters++;

            // A pad's button glyph (#5634) is as wide as it's drawn (CFont::RenderFontBuffer), so that the lines it's
            // on wrap and box right. PC's tokens, its PS2 symbols' too, are measured as nothing
            if (CPadGlyphs::GlyphOfToken(*pCharacters) >= 0 && pCharacters[1] == '~')
            {
                if (!bUsingWithScriptValues)
                    Width += Details.EdgeSpace + CPadGlyphs::Width(Details.ScaleY);
                else
                {
                    const intro_text_line &text = CTheScripts::IntroTextLines[CTheScripts::NumberOfIntroTextLinesThisFrame];
                    Width += text.ScriptTextEdge + CPadGlyphs::Width(text.ScriptTextYScale);
                }
            }

            while (*pCharacters != '~')
                pCharacters++;
            pCharacters++;

            if (FoundWord || *pCharacters == '~')
                FoundTilda = true;
        }
        else
        {
            if (!bIncludeSpaces && *pCharacters == ' ' && FoundTilda)
                return Width;

            if (!bUsingWithScriptValues)
                Width += GetCharacterSize(*pCharacters - ' ');
            else
                Width += GetCharacterSizeFromScript(*pCharacters - ' ');

            pCharacters++;
            FoundWord = true;
        }
    }

    return Width;
}

char *CFont::GetNextSpace(char *pCharacters)
{
    while (*pCharacters != ' ' && *pCharacters != '\0' && *pCharacters != '~')
        pCharacters++;

    return pCharacters;
}

char *CFont::ParseToken(char *pCharacters, CRGBA &color, bool8 shadow, char *latest_token)
{
    pCharacters++;

    switch (*pCharacters)
    {
    case 'R':
    case 'r':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_RED, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'G':
    case 'g':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_GREEN, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'B':
    case 'b':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_DARKBLUE, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'W':
    case 'w':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_WHITE, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'H':
    case 'h':
        if (!shadow)
        {
            uint32 r, g, b;
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2397).
            // the DWARF has only r, g and b. With red's product in its Min call too, as Android has
            // it, cl stores the int for the fild after the first push; green's and blue's are Android's (lev2,
            // 2026-11-21: with fRed, either or both in place match; without it, every set differs)
            float fRed = color.red * FONT_HIGHLIGHT_SCALE;
            r = CMaths::Min(fRed, 255.0f);
            g = CMaths::Min(color.green * FONT_HIGHLIGHT_SCALE, 255.0f);
            b = CMaths::Min(color.blue * FONT_HIGHLIGHT_SCALE, 255.0f);
            color = CRGBA(r, g, b, color.alpha);
        }
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'Y':
    case 'y':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_LIGHTYELLOW, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'P':
    case 'p':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_PURPLE, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'l':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_BLACK, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'S':
    case 's':
        if (!shadow)
            color = HudColour.GetRGB(HUD_COLOUR_WHITE, color.alpha);
        if (latest_token)
            *latest_token = *pCharacters;
        break;
    case 'Q':
    case 'q':
        PS2Symbol = FO_PS2_SQUARE;
        break;
    case 'T':
    case 't':
        PS2Symbol = FO_PS2_TRIANGLE;
        break;
    case 'O':
    case 'o':
        PS2Symbol = FO_PS2_CIRCLE;
        break;
    case 'X':
    case 'x':
        PS2Symbol = FO_PS2_CROSS;
        break;
    case '<':
        PS2Symbol = FO_PS2_DPAD_LEFT;
        break;
    case '>':
        PS2Symbol = FO_PS2_DPAD_RIGHT;
        break;
    case 'U':
    case 'u':
        PS2Symbol = FO_PS2_DPAD_UP;
        break;
    case 'D':
    case 'd':
        PS2Symbol = FO_PS2_DPAD_DOWN;
        break;
    case 'K':
    case 'k':
        PS2Symbol = FO_PS2_L1;
        break;
    case 'M':
    case 'm':
        PS2Symbol = FO_PS2_L2;
        break;
    case 'A':
    case 'a':
        PS2Symbol = FO_PS2_L3;
        break;
    case 'J':
    case 'j':
        PS2Symbol = FO_PS2_R1;
        break;
    case 'V':
    case 'v':
        PS2Symbol = FO_PS2_R2;
        break;
    case 'C':
    case 'c':
        PS2Symbol = FO_PS2_R3;
        break;
    case 'N':
    case 'n':
        NewLine = true;
        break;
    default:
        // a pad's button glyph (#5634)
        if (CPadGlyphs::GlyphOfToken(*pCharacters) >= 0)
            PS2Symbol = FO_PAD_GLYPH_FIRST + CPadGlyphs::GlyphOfToken(*pCharacters);
        break;
    }

    while (*pCharacters != '~')
        pCharacters++;

    if (*pCharacters == '\0')
        return pCharacters + 2;
    return pCharacters + 1;
}

void CFont::FilterOutTokensFromString(char *String)
{
    char buf[256];  // the string's copy, with its tokens
    GxtCharStrcpy(buf, String);

    char *pCharacters = buf;

    int32 i = 0;

    while (*pCharacters != '\0')
    {
        if (*pCharacters == '~')
        {
            pCharacters++;
            while (*pCharacters != '~')
                pCharacters++;
        }
        else
            String[i++] = *pCharacters;

        pCharacters++;
    }

    String[i] = 0;
}

// The text's character codes to the sub-font's glyphs: the single codes and the ranges' offsets are where the
// sub-font texture has the same characters
uint8 CFont::FindSubFontCharacter(uint8 Character, uint8 subfont_type)
{
    if (subfont_type == SUBFONT_STANDARD)
    {
        if (Character == 26)
            return 154;

        if (Character >= 8 && Character <= 9)
        {
            Character += 86;
            return Character;
        }

        if (Character == 4)
            return 93;
        if (Character == 7)
            return 206;
        if (Character == 14)
            return 207;
        if (Character == 1)
            return 208;
    }

    if (Character == 143)
        return 205;
    if (Character == 31)
        return 91;
    if (Character == 6)
        return 10;
    if (Character == 62)
        return 32;

    if (Character >= 16 && Character <= 25)
    {
        Character += 128;
        return Character;
    }
    if (Character >= 33 && Character <= 58)
    {
        Character += 122;
        return Character;
    }
    if (Character >= 65 && Character <= 90)
    {
        Character += 90;
        return Character;
    }
    if (Character >= 96 && Character <= 118)
    {
        Character += 85;
        return Character;
    }
    if (Character >= 119 && Character <= 140)
    {
        Character += 62;
        return Character;
    }
    if (Character >= 141 && Character <= 142)
        return 204;

    return Character;
}

uint8 CFont::character_code(UInt8 a)
{
    if (a >= 128)  // foreign_table maps codes 128 to 255
        return foreign_table[a - 128];
    return a;
}

void CFont::SetScale(float fWidth, float fHeight)
{
    Details.ScaleX = fWidth;
    Details.ScaleY = fHeight;
}

// One case per language, French to Spanish, each with its own body: the jump table has four entries
// that go to one block, which cases sharing a body don't give (they compile to a range check)
void CFont::SetScaleLang(float fWidth, float fHeight)
{
    switch ((Int32)FrontEndMenuManager.m_PrefsLanguage)
    {
    case LANGUAGE_FRENCH:
        fWidth *= FONT_EUROPEAN_SCALE_X;
        break;
    case LANGUAGE_GERMAN:
        fWidth *= FONT_EUROPEAN_SCALE_X;
        break;
    case LANGUAGE_ITALIAN:
        fWidth *= FONT_EUROPEAN_SCALE_X;
        break;
    case LANGUAGE_SPANISH:
        fWidth *= FONT_EUROPEAN_SCALE_X;
        break;
    }

    Details.ScaleX = fWidth;
    Details.ScaleY = fHeight;
}

void CFont::SetSlantRefPoint(float x, float y)
{
    Details.SlopeRefX = x;
    Details.SlopeRefY = y;
}

void CFont::SetSlant(float angle)
{
    Details.Slope = angle;
}

void CFont::SetColor(CRGBA Color)
{
    Details.Color = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.Color.alpha = Temp;
    }
}

void CFont::SetFontStyle(uint8 NewStyle)
{
    switch (NewStyle)
    {
    case FO_FONT_STYLE_SPACEAGE:
        Details.Style = FO_FONT_STYLE_BANK;
        Details.ExtraFont = SUBFONT_LETTERS_ONLY;
        break;
    case FO_FONT_STYLE_HEADING:
        Details.Style = FO_FONT_STYLE_STANDARD;
        Details.ExtraFont = SUBFONT_STANDARD;
        break;
    default:
        Details.Style = NewStyle;
        Details.ExtraFont = SUBFONT_NOT_USED;
        break;
    }
}

void CFont::SetWrapx(float x)
{
    Details.WrapEnd = x;
}

void CFont::SetCentreSize(float x)
{
    Details.Centrex = x;
}

void CFont::SetRightJustifyWrap(float Wrap)
{
    Details.RightJustifyWrap = Wrap;
}

void CFont::SetAlphaFade(float Alpha)
{
    Details.AlphaFade = Alpha;
}

void CFont::SetDropColor(CRGBA Color)
{
    Details.DropColor = Color;

    if (Details.AlphaFade < 255.0f)
    {
        float Temp = Details.Color.alpha;
        Temp = Details.AlphaFade * Temp;
        Temp /= 255.0f;
        Details.DropColor.alpha = Temp;
    }
}

void CFont::SetDropShadowPosition(int8 Amount)
{
    Details.EdgeAmount = 0;
    Details.EdgeSpace = 0;
    Details.DropAmount = Amount;
}

void CFont::SetEdge(int8 Amount)
{
    Details.DropAmount = 0;
    Details.EdgeAmount = Amount;
    Details.EdgeSpace = Amount;
}

void CFont::SetProportional(bool8 prop)
{
    Details.Proportional = prop;
}

void CFont::SetBackground(bool8 bground, bool8 outline)
{
    Details.Background = bground;
    Details.BackgroundOutline = outline;
}

void CFont::SetBackgroundColor(CRGBA Color)
{
    Details.BGColor = Color;
}

void CFont::SetJustify(bool8 justify)
{
    Details.Justify = justify;
}

void CFont::SetOrientation(uint8 orientation)
{
    switch (orientation)
    {
    case FO_CENTRE:
        Details.Centre = true;
        Details.RightJustify = false;
        break;
    case FO_LEFT:
        Details.Centre = false;
        Details.RightJustify = false;
        break;
    case FO_RIGHT:
        Details.Centre = false;
        Details.RightJustify = true;
        break;
    }
}

// the glyphs the font textures don't have: 145 shows as 64, and anything past 155 as a space
uint8 CFont::RemapCharacterWithoutGraphic(uint8 Character)
{
    if (Character == 145)
        Character = 64;
    else if (Character > 155)
        Character = 0;
    return Character;
}

const CFontDetails &CFont::GetDetails()
{
    return Details;
}

void CFont::SetDetails(const CFontDetails &NewDetails)
{
    Details = NewDetails;
}

void RenderFontBuffer()
{
    CFont::RenderFontBuffer();
}
