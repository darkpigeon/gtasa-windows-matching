// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "color.h"

// The DWARF's anonymous enum (font.h:24), as Android's font.h has it: the sub-font CFontDetails::ExtraFont selects
enum
{
    SUBFONT_NOT_USED,
    SUBFONT_STANDARD,
    SUBFONT_LETTERS_ONLY,
};

// The DWARF's anonymous enums (font.h:141 and font.h:155): CFont::SetFontStyle's styles (FO_FONT_STYLE_JAPAN is the
// same style as SPACEAGE) and CFont::SetOrientation's alignments
enum
{
    FO_FONT_STYLE_BANK,
    FO_FONT_STYLE_STANDARD,
    FO_FONT_STYLE_SPACEAGE,
    FO_FONT_STYLE_HEADING,
    FO_FONT_STYLE_JAPAN_BANK,
    FO_FONT_STYLE_HEADING_JAPAN,
    FO_FONT_STYLE_STANDARD_JAPAN,
    FO_FONT_STYLE_JAPAN = 2,
};

// half of a glyph's height h at scale s, as PrintChar's rectangles and GetHeight take it, with the / 2.0f of Android's
// GetHeight. Its parentheses keep cl from folding the two constants into one multiply by 16 (#1143)
// real name unknown: named from its use in CFont::PrintChar and GetHeight (was UNK_MACRO_718A10)
#define HALF_GLYPH_HEIGHT(s, h) (((s) * (h)) / 2.0f)

// The two font textures (fonts.txd's font1 and font2), CFont::Size's and CFont::Sprite's entries, one per style up to
// FO_FONT_STYLE_STANDARD. Real name unknown: Android has the literal (three sprites there)
#define NUM_FONT_TEXTURES 2  // real name unknown
// fonts.dat's [PROP] widths: the characters a font has, then CFontSize::x's last entry, [REPLACEMENT_SPACE_CHAR]'s
// width, which is also the character PrintChar draws as a space with a sub-font. Real names unknown
#define FONT_NUM_PROP_CHARACTERS 208  // real name unknown
#define FONT_REPLACEMENT_SPACE_CHAR 208  // real name unknown
// A glyph's cell in the font texture, at scale 1 (fonts.dat's widths are out of it), and the taller cell PrintChar
// draws the two main fonts' characters below 192 in. Real names unknown: Android has the literals
#define FONT_GLYPH_SIZE 32.0f  // real name unknown
#define FONT_TALL_GLYPH_HEIGHT 40.0f  // real name unknown
// from this glyph on, the two main fonts' cells are FONT_GLYPH_SIZE high. Real name unknown: Android has the literal
#define FONT_FIRST_SHORT_GLYPH 192  // real name unknown
// The font textures' grid, in texture coordinates: 16 glyphs a row, 16 rows (12.8 in the two main fonts, whose cells
// are FONT_TALL_GLYPH_HEIGHT high), so a glyph is FONT_GLYPH_U wide and FONT_GLYPH_V high (FONT_TALL_GLYPH_V in a main
// font). Real names unknown: Android has the literals
#define FONT_TEXTURE_COLUMNS 16.0f  // real name unknown
#define FONT_TEXTURE_ROWS 16.0f  // real name unknown
#define FONT_TALL_TEXTURE_ROWS 12.8  // real name unknown: a double, as the original divides
#define FONT_GLYPH_U 0.0625f  // real name unknown: 1 / FONT_TEXTURE_COLUMNS
#define FONT_GLYPH_V 0.0625f  // real name unknown: 1 / FONT_TEXTURE_ROWS
#define FONT_TALL_GLYPH_V 0.078125f  // real name unknown: 1 / FONT_TALL_TEXTURE_ROWS
// fonts.dat's [PROP] section lists this many characters' widths a line. Real name unknown: Android has the literal
#define FONT_PROP_WIDTHS_PER_LINE 8  // real name unknown
// The gap under each line, at scale 1 (GetHeight, PrintStringFromBottom, ProcessCurrentString, GetTextRect). Real name
// unknown
#define FONT_LINE_SPACING 2.0f  // real name unknown
// GetTextRect's border round the text. Real name unknown
#define FONT_TEXT_RECT_MARGIN 4.0f  // real name unknown
// fontBuffer: the render states and characters queued for RenderFontBuffer. Real name unknown
#define FONT_BUFFER_SIZE 512  // real name unknown
// GetStringWidth's copy of the string: at most one less than this many characters. Real name unknown
#define FONT_MAX_WIDTH_STRING 400  // real name unknown
// ParseToken's `~h~`: the colour so far, brightened by this (each channel capped at 255). Real name unknown
#define FONT_HIGHLIGHT_SCALE 1.5f  // real name unknown
// SetScaleLang: French, German, Italian and Spanish text is this much narrower. Real name unknown
#define FONT_EUROPEAN_SCALE_X 0.8f  // real name unknown

enum
{
    FO_CENTRE,
    FO_LEFT,
    FO_RIGHT,
};

class CFontSize
{
public:
    uint8 x[FONT_NUM_PROP_CHARACTERS + 1];
    uint8 NonProportionalWidth;
};

struct CFontDetails
{
    CRGBA Color;  // 0x0
    float ScaleX;  // 0x4
    float ScaleY;  // 0x8
    float Slope;  // 0xc
    float SlopeRefX;  // 0x10
    float SlopeRefY;  // 0x14
    bool8 Justify;  // 0x18
    bool8 Centre;  // 0x19
    bool8 RightJustify;  // 0x1a
    bool8 Background;  // 0x1b
    bool8 BackgroundOutline;  // 0x1c
    bool8 Proportional;  // 0x1d
    bool8 Shadow;  // 0x1e
    float AlphaFade;  // 0x20
    CRGBA BGColor;  // 0x24
    float WrapEnd;  // 0x28
    float Centrex;  // 0x2c
    float RightJustifyWrap;  // 0x30
    uint8 Style;  // 0x34
    uint8 ExtraFont;  // 0x35
    Int8 DropAmount;  // 0x36
    CRGBA DropColor;  // 0x37
    Int8 EdgeAmount;  // 0x3b
    Int8 EdgeSpace;  // 0x3c
};

struct CFontRenderState
{
    int32 id;  // 0x0
    float x;  // 0x4
    float y;  // 0x8
    float ScaleX;  // 0xc
    float ScaleY;  // 0x10
    CRGBA Colour;  // 0x14
    float PixelsToAdd;  // 0x18
    float Slope;  // 0x1c
    float SlopeRefX;  // 0x20
    float SlopeRefY;  // 0x24
    bool8 Shadow;  // 0x28
    uint8 ExtraFont;  // 0x29
    bool8 Proportional;  // 0x2a
    int16 Style;  // 0x2c
    Int8 EdgeAmount;  // 0x2e
};

class CRect;
class CSprite2d;

// The DWARF's anonymous enum (font.h:161): the button icons CFont::PS2Symbol selects (the `~u~`, `~x~`... tokens)
enum
{
    FO_PS2_NONE,
    FO_PS2_DPAD_UP,
    FO_PS2_DPAD_DOWN,
    FO_PS2_DPAD_LEFT,
    FO_PS2_DPAD_RIGHT,
    FO_PS2_CROSS,
    FO_PS2_CIRCLE,
    FO_PS2_SQUARE,
    FO_PS2_TRIANGLE,
    FO_PS2_L1,
    FO_PS2_L2,
    FO_PS2_L3,
    FO_PS2_R1,
    FO_PS2_R2,
    FO_PS2_R3,
    FO_MAX_PS2_SYMBOLS,
};

// Not PC's (#5634): CFont::PS2Symbol from here on is a pad's button glyph (PadGlyphs.h), this plus the glyph, which a
// glyph token (`~` + PAD_GLYPH_TOKEN_FIRST + the glyph + `~`) sets as PC's button tokens set the PS2 symbols
#define FO_PAD_GLYPH_FIRST FO_MAX_PS2_SYMBOLS

// PC's text is 8-bit: PrintString and AsciiToGxtChar take a char pointer (asm labels ...PrintStringEffPc and
// AsciiToGxtCharPKcPc), and the strings handed to them are char arrays. The characters compare unsigned.
class CFont
{
public:
    // libGTASA's DWARF declares this (font.h:244); no libGTASA unit defines it
    CFont();
protected:
    static CFontSize Size[NUM_FONT_TEXTURES];
    // two on PC, where Android has three: its static initialiser (854dc0) constructs two, and PS2Sprite follows 8 bytes on
    static CSprite2d Sprite[NUM_FONT_TEXTURES];
    static CSprite2d PS2Sprite[FO_MAX_PS2_SYMBOLS];
    static CFontDetails Details;
    static bool8 NewLine;
    static uint8 PS2Symbol;

public:
    static CFontRenderState RenderState;

    static void LoadFontValues();
    static void Shutdown();
    static void InitPerFrame();
    // Android's (its font.h:142-145), with no body here, as nothing on PC calls them. With MakeLowerCase's declaration
    // taken out (Android's font.h has none), they pay for weather.h's TwisterPos and TwisterIndex in the units that read
    // this header: ControllerConfig.cpp's 52fe10 and Stats.cpp's 55a780 match with these four, and not with Android's
    // fifth, AddStandardTexture, as well (dat9)
    static void ClearSpecialLanguages();
    static void AddEFIGSFont();
    static void AddJapaneseTexture();
    static void AddRussianTexture();
    static void RenderFontBuffer();
    static void PrintChar(float x, float y, uint8 Character);
    static void RenderString(float x, float y, char *pStart, char *pEnd, float PixelsToAdd);
    static char *ParseToken(char *pCharacters, CRGBA &color, bool8 shadow, char *latest_token);
    static void PrintStringFromBottom(float x, float Bottomy, char *pCharacters);
    static void PrintString(float x, float y, char *pCharacters);
    static Int16 GetNumberLines(float x, float y, char *pCharacters);
    static void ProcessStringToDisplay(float x, float y, char *pCharacters);
    static Int16 ProcessCurrentString(bool8 PrintTheString, float x, float y, char *NewStringChars);
    // libGTASA's DWARF and Android's font.h declare GetMaximumWidth(float, float, char *) here (font.h:278): left out,
    // as no unit defines it and PC has no copy (a count payment, wid)
    static void GetTextRect(CRect *pRect, float x, float y, char *pCharacters);
    static float GetRenderedCharacterWidth(uint8 Character);
    static float GetCharacterSizeFromScript(uint8 Character);
    static float GetCharacterSize(uint8 Character);
    static float GetStringWidth(char *pCharacters, bool8 bIncludeSpaces, bool8 bUsingWithScriptValues);
    static float GetHeight()
    {
        return HALF_GLYPH_HEIGHT(Details.ScaleY, FONT_GLYPH_SIZE) + Details.ScaleY * FONT_LINE_SPACING;
    }
    static char *GetNextSpace(char *pCharacters);
    static void FilterOutTokensFromString(char *String);
    // libGTASA declares GetTokenColour(char *) here (font.h:294) with no body anywhere and PC has no copy: left out (a
    // count payment, wid)
    static const CFontDetails &GetDetails();
    // the settings as a whole, put back (#4427, cost1: Render2dStuff prints the pickups' text after the HUD with the
    // settings PC printed it with, before it)
    static void SetDetails(const CFontDetails &NewDetails);
    static uint8 FindSubFontCharacter(uint8 Character, uint8 subfont_type);
    static uint8 character_code(UInt8 a);
    static void SetProportional(bool8 prop);
    static void SetBackground(bool8 bground, bool8 outline);
    // PC's takes the width and the height (it stores both at 0x719380), where Android's takes only the height
    static void Initialise();
    static void SetScale(float fWidth, float fHeight);
    static void SetScaleLang(float fWidth, float fHeight);
    static void SetSlant(float angle);
    static void SetSlantRefPoint(float x, float y);
    static void SetColor(CRGBA Color);
    static void SetRightJustifyWrap(float Wrap);
    static void SetWrapx(float x);
    static void SetCentreSize(float x);
    static void SetFontStyle(uint8 NewStyle);
    static void SetAlphaFade(float Alpha);
    static void SetDropShadowPosition(int8 Amount);
    static void SetDropColor(CRGBA Color);
    static void SetEdge(int8 Amount);
    static void SetBackgroundColor(CRGBA Color);
    static void SetJustify(bool8 justify);
    static void SetOrientation(uint8 orientation);
    static uint8 RemapCharacterWithoutGraphic(uint8 Character);
};

// the thunk at 0x71a210 (labelled RenderFontBuffer, no name in Android) that jumps to CFont::RenderFontBuffer: PC's
// callers call it where Android's call CFont::RenderFontBuffer
void RenderFontBuffer();

// defined in font.cpp
void AsciiToGxtChar(const Char *aStr, char *pOutput);
char *GxtCharStrcat(char *Base, char *Tail);
uint32 GxtCharStrlen(const char *str);
char *GxtCharStrcpy(char *Dest, const char *Src);
void MakeUpperCase(char *pString);
// GxtCharOvrStr and GxtCharMakeUpperCase aren't declared here: Android's font.h has neither (font.cpp defines them,
// as libGTASA's DWARF has it), and nothing outside font.cpp calls them
