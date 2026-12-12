#include <rwcore.h>
#include <stdio.h>

#include "../Core/dma.h"
#include "../Renderer/color.h"
#include "../Renderer/font.h"

// Android's (its protCheck.cpp:8-12; libGTASA's DWARF :7-14): nothing reads them, and the original's .bss keeps them
// after trapDisplay and triggerDisplay (c8cee8-c8cf68), as defined first
UInt32 g_protCheck_00, g_protCheck_01, g_protCheck_02, g_protCheck_03, g_protCheck_04, g_protCheck_05, g_protCheck_06,
    g_protCheck_07, g_protCheck_08, g_protCheck_09, g_protCheck_10, g_protCheck_11, g_protCheck_12, g_protCheck_13,
    g_protCheck_14, g_protCheck_15, g_protCheck_16, g_protCheck_17, g_protCheck_18, g_protCheck_19, g_protCheck_20,
    g_protCheck_21, g_protCheck_22, g_protCheck_23, g_protCheck_24, g_protCheck_25, g_protCheck_26, g_protCheck_27,
    g_protCheck_28, g_protCheck_29, g_protCheck_30, g_protCheck_31;

void NotifyTrapFire(UInt32 id)
{
}

void NotifyTriggerFail(UInt32 id)
{
}

// The SecuROM debug display (#4452): the 32 triggers' and traps' counters, drawn 16 a column at 12-pixel lines from
// y 140, each shown while it counts down from 1000, one a frame; the positions, colour and scale are Android's
// literals too
UInt32 triggerDisplay[32];
UInt32 trapDisplay[32];

void SecuromDisplayInit()
{
    UInt32 i;
    for (i = 0; i < 32; i++)
    {
        triggerDisplay[i] = 1000;
        trapDisplay[i] = 1000;
    }
}

void test()
{
    char testString[] = "This is a test";

    rwstrcmp(testString, "This is a test");
}

void SecuromStateDisplay()
{
    UInt32 i;

    CFont::SetColor(CRGBA(200, 200, 200, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(0.5f, 0.8f);
    CFont::SetEdge(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetProportional(true);
    CFont::SetWrapx(640.0f);
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetOrientation(FO_LEFT);

    char output_string[256];
    char Str[256];

    for (i = 0; i < 16; i++)
    {
        if (triggerDisplay[i] > 0)
        {
            sprintf(Str, "Trigger: %d", i);
            AsciiToGxtChar(Str, output_string);
            CFont::PrintString(30.0f, 140 + i * 12, output_string);

            triggerDisplay[i]--;
        }

        if (triggerDisplay[i + 16] > 0)
        {
            sprintf(Str, "Trigger: %d", i + 16);
            AsciiToGxtChar(Str, output_string);
            CFont::PrintString(160.0f, 140 + i * 12, output_string);

            triggerDisplay[i + 16]--;
        }
    }

    for (i = 0; i < 16; i++)
    {
        if (trapDisplay[i] > 0)
        {
            sprintf(Str, "Trap: %d", i);
            AsciiToGxtChar(Str, output_string);
            CFont::PrintString(350.0f, 140 + i * 12, output_string);

            trapDisplay[i]--;
        }

        if (trapDisplay[i + 16] > 0)
        {
            sprintf(Str, "Trap: %d", i + 16);
            AsciiToGxtChar(Str, output_string);
            CFont::PrintString(450.0f, 140 + i * 12, output_string);

            trapDisplay[i + 16]--;
        }
    }
}
