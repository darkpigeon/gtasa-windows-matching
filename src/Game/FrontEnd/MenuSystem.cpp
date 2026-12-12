// ahead of AudioEngine.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (84ef20)
#include "../Core/Camera.h"
#include "menusystem.h"
#include "Frontend.h"
#include "hud_colour.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"

#include <string.h>
#include <stdio.h>

// The numbers left bare in this file (#4452): the item and column subscripts go with their own parameters (Item4,
// active5...), and the colours are CRGBA components (the menus' 225 grey, the windows' black at 190 alpha, full alpha),
// as Android writes them.

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
int8 CMenuSystem::CurrentMenuInUse;
bool8 CMenuSystem::MenuInUse[MAX_NUM_MENUS];
uint8 CMenuSystem::num_menus_in_use;

CSelectableMenu *MenuNumber[MAX_NUM_MENUS];

void CMenuSystem::Initialise()
{
    for (uint32 i = 0; i < MAX_NUM_MENUS; i++)
    {
        if (MenuInUse[i])
            SwitchOffMenu(i);
    }

    CurrentMenuInUse = 0;
}

uint8 CMenuSystem::CreateNewMenu(uint8 type, char *Header, float x, float y, float column_size, uint8 num_columns,
                                 bool8 input, bool8 border, uint8 orientation)
{
    uint8 this_menu_id;
    // A fix of PC's own bug (#5338, GTA_FIXES: the wiki's Fixes page). PC gives a new menu the number of menus in use
    // as its id, and nothing stops that number reaching MAX_NUM_MENUS. A menu its script never switches off stays in
    // use until a load or a new game: the gyms' level menu does when CJ dies with it up (gymbike.scm, gymbench.scm,
    // gymdumb.scm and gymtread.scm leave their menu loop on IS_CHAR_DEAD without DELETE_MENU). With two of those, or
    // one under a shop's menu with the pause map's legend menu on top, the next menu took id 2 and wrote MenuNumber[2]
    // and MenuInUse[2] past the arrays (on PC MenuInUse, CurrentMenuInUse and num_menus_in_use themselves). The first
    // free slot instead, and with both in use no menu: MENU_NONE, decided before the new, which every function that
    // takes an id leaves alone
    for (this_menu_id = 0; this_menu_id < MAX_NUM_MENUS; this_menu_id++)
    {
        if (!MenuInUse[this_menu_id])
            break;
    }
    if (this_menu_id == MAX_NUM_MENUS)
    {
        static int said;  // the first ten, as the pause map's legend menu asks again each frame
        if (said < 10)
        {
            said++;
            fprintf(stderr, "CMenuSystem::CreateNewMenu: menu %s not made: both menus are in use (a script left one "
                            "up?); its id is MENU_NONE\n",
                    Header ? Header : "(no header)");
        }
        return (uint8)MENU_NONE;
    }
    uint8 count;

    MenuNumber[this_menu_id] = new CSelectableMenu;

    MenuInUse[this_menu_id] = true;
    MenuNumber[this_menu_id]->type = type;

    switch (type)
    {
    case MENU_TYPE_STANDARD:
        MenuNumber[this_menu_id]->TotalItemsInThisMenu = 0;
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_MENU_COLUMNS ? num_columns : MAX_MENU_COLUMNS;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->InputEnabled = input;
        MenuNumber[this_menu_id]->UseDPad = true;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->border = border;

        if (Header)
            strcpy(MenuNumber[this_menu_id]->MainHeader, Header);
        else
            MenuNumber[this_menu_id]->MainHeader[0] = 0;

        MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;

        ActivateItems(this_menu_id, true, true, true, true, true, true, true, true, true, true, true, true);

        for (count = 0; count < MAX_MENU_COLUMNS; count++)
        {
            MenuNumber[this_menu_id]->ColumnSize[count] = column_size;
            MenuNumber[this_menu_id]->ItemOrientation[count] = orientation;
            MenuNumber[this_menu_id]->HeaderOrientation[count] = -1;
            MenuNumber[this_menu_id]->ColumnHeader[count][0] = 0;

            for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
            {
                MenuNumber[this_menu_id]->Item[count][c][0] = 0;
                MenuNumber[this_menu_id]->ItemHighlight[c] = false;
            }
        }
        break;
    case MENU_TYPE_GRID:
        MenuNumber[this_menu_id]->ColumnSize[0] = column_size;
        MenuNumber[this_menu_id]->border = border;
        MenuNumber[this_menu_id]->InputEnabled = input;
        MenuNumber[this_menu_id]->UseDPad = true;
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_GRID_COLUMNS ? num_columns : MAX_GRID_COLUMNS;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->TotalItemsInThisMenu =
            MenuNumber[this_menu_id]->TotalColumnsInThisMenu * MenuNumber[this_menu_id]->TotalColumnsInThisMenu;

        FillGridWithCarColours(this_menu_id);
        break;
    }

    num_menus_in_use++;

    return this_menu_id;
}

void CMenuSystem::SwitchOffMenu(uint8 id)
{
    if (id < MAX_NUM_MENUS && MenuInUse[id])  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
    {
        delete MenuNumber[id];
        num_menus_in_use--;
        MenuInUse[id] = false;

        CurrentMenuInUse = 0;
        // A fix of PC's own bug (#5338, GTA_FIXES: the wiki's Fixes page): with no menu left in use, PC's loop read
        // MenuInUse[2], past the array, before it tested the bound. That read is undefined, so clang 22 and 23 (-O2,
        // -O3) take CurrentMenuInUse as always below MAX_NUM_MENUS there: they drop the bound test and the reset to 0
        // below, and scan the memory after the array for its first byte that isn't 0. CurrentMenuInUse came out as 15,
        // the low byte of the deleted MenuNumber[0], and the next menu's first CHud::Draw took MenuNumber[15], past the
        // array, as a menu (the x86-64 port's crash at the barber's). The bound first
        while (CurrentMenuInUse < MAX_NUM_MENUS && !MenuInUse[CurrentMenuInUse])
            CurrentMenuInUse++;

        if (CurrentMenuInUse == MAX_NUM_MENUS)
            CurrentMenuInUse = 0;
    }
}

void CMenuSystem::Process(int8 menu_num)
{
    if (menu_num == MENU_NONE)
    {
        for (uint8 count = 0; count < MAX_NUM_MENUS; count++)
        {
            if (count != CurrentMenuInUse)
            {
                if (MenuInUse[count])
                    Display(count, false);
            }
        }

        if (MenuInUse[CurrentMenuInUse])
        {
            Display(CurrentMenuInUse, true);

            if (MenuNumber[CurrentMenuInUse]->InputEnabled)
                Input(CurrentMenuInUse);
        }
    }
    else
    {
        if (MenuInUse[menu_num])
        {
            Display(menu_num, true);

            if (MenuNumber[menu_num]->InputEnabled)
                Input(menu_num);
        }
    }
}

int8 CMenuSystem::CheckForAccept(uint8 id)
{
    if (id < MAX_NUM_MENUS && MenuInUse[id])  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return MenuNumber[id]->CurrentOptionInUse;

    return MENU_NONE;
}

int8 CMenuSystem::CheckForSelected(uint8 id)
{
    if (id < MAX_NUM_MENUS && MenuInUse[id])  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return MenuNumber[id]->CurrentSelectedItem;

    return MENU_NONE;
}

void CMenuSystem::Input(uint8 id)
{
    switch (MenuNumber[id]->type)
    {
    case MENU_TYPE_STANDARD:
        InputStandardMenu(id);
        break;
    case MENU_TYPE_GRID:
        InputGridMenu(id);
        break;
    }
}

// Each direction steps once and then keeps stepping while the item is inactive or blank: as a do-while, cl rotates the
// loop and keeps the item's address in edi, where the original reloads the menu each time
void CMenuSystem::InputStandardMenu(uint8 id)
{
    if (CurrentMenuInUse < 0)
        CurrentMenuInUse = MAX_NUM_MENUS - 1;
    while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse > 0)
        CurrentMenuInUse--;

    if (CurrentMenuInUse >= MAX_NUM_MENUS)
        CurrentMenuInUse = 0;
    while (CurrentMenuInUse < MAX_NUM_MENUS && !MenuInUse[CurrentMenuInUse])  // #5338: as SwitchOffMenu's
        CurrentMenuInUse++;

    if (CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
    }

    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER &&
         !CPad::GetPad(0)->OldKeyState.kENTER))
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (MenuNumber[id]->TotalItemsInThisMenu <= 1)
        return;

    if (CPad::GetPad(0)->GetAnaloguePadUp() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kUP && !CPad::GetPad(0)->OldKeyState.kUP))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        MenuNumber[id]->CurrentSelectedItem--;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The item is read before the bound is tested,
        // so scrolling up from the first item reads ItemActive[-1] and Item[0][-1] (a gym's level menu does it in play),
        // and a search down past the last item of a full menu reads ItemActive[MAX_MENU_ITEMS]: outside the arrays. That
        // read is undefined behaviour, which newer compilers may take as proof that the index stays inside the arrays
        // and so drop the bound (gcc does it with member arrays, #5355). The bound first; the item found is PC's
        while (MenuNumber[id]->CurrentSelectedItem >= 0 &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kDOWN && !CPad::GetPad(0)->OldKeyState.kDOWN))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        MenuNumber[id]->CurrentSelectedItem++;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
        while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem < 0)
    {
        MenuNumber[id]->CurrentSelectedItem = MenuNumber[id]->TotalItemsInThisMenu - 1;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
        while (MenuNumber[id]->CurrentSelectedItem >= 0 &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;
        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
        while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::InputGridMenu(uint8 id)
{
    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER &&
         !CPad::GetPad(0)->OldKeyState.kENTER))
    {
        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (CPad::GetPad(0)->GetAnaloguePadUp() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem -= MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem <
            MenuNumber[id]->TotalItemsInThisMenu - MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem += MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadLeft() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadLeftJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem > 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (CPad::GetPad(0)->GetAnaloguePadRight() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadRightJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu - 1)
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::Display(uint8 id, bool8 selected)
{
    switch (MenuNumber[id]->type)
    {
    case MENU_TYPE_STANDARD:
        DisplayStandardMenu(id, selected);
        break;
    case MENU_TYPE_GRID:
        DisplayGridMenu(id, selected);
        break;
    }
}

// Android's with PC's scales (the text's 0.52 width, a 0.05 shrinking step) and PC's InsertPlayerControlKeysInString
// call; the HudColour indexes are PC's (no NEWBLUE).
void CMenuSystem::DisplayStandardMenu(uint8 id, bool8 selected)
{
    uint8 colour_fade = 0;
    uint16 y = MENU_FIRST_ROW_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value;
        uint16 total_col_size = 0;

        adjust_value = MENU_BORDER_EXTRA_HEIGHT;

        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            total_col_size += MenuNumber[id]->ColumnSize[Column];

            if (MenuNumber[id]->ColumnHeader[Column][0])
            {
                adjust_value = MENU_BORDER_EXTRA_HEIGHT_HEADERS;
                y = MENU_FIRST_ROW_Y_HEADERS * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            }
        }

        FrontEndMenuManager.DrawWindow(
            CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                  MenuNumber[id]->x_pos +
                      MENU_BORDER_EXTRA_WIDTH * HUD_MULT_X + total_col_size,
                  MenuNumber[id]->y_pos +
                      ((MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT))) *
                       MenuNumber[id]->TotalItemsInThisMenu) +
                      (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) * adjust_value),
            MenuNumber[id]->MainHeader, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(MENU_TEXT_SCALE * HUD_MULT_X,
                    (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
    CFont::SetDropShadowPosition(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(FO_CENTRE);

    for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
    {
        if (MenuNumber[id]->ColumnHeader[Column][0])
        {
            uint8 CurrentOrientation;
            if (MenuNumber[id]->HeaderOrientation[Column] < 0)
                CurrentOrientation = MenuNumber[id]->ItemOrientation[Column];
            else
                CurrentOrientation = MenuNumber[id]->HeaderOrientation[Column];

            CFont::SetOrientation(CurrentOrientation);
            CFont::SetColor(CRGBA(225 - colour_fade, 225 - colour_fade, 225 - colour_fade, 255));

            uint16 total_column_width = 0;

            for (uint8 c = 0; c < Column; c++)
                total_column_width += MenuNumber[id]->ColumnSize[c];

            switch (CurrentOrientation)
            {
            case FO_RIGHT:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * HUD_MULT_X +
                                       total_column_width + MenuNumber[id]->ColumnSize[Column],
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            case FO_CENTRE:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * HUD_MULT_X +
                                       total_column_width + MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            default:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * HUD_MULT_X +
                                       total_column_width,
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            }
        }
    }

    for (uint8 count = 0; count < MenuNumber[id]->TotalItemsInThisMenu; count++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            if (MenuNumber[id]->Item[Column][count][0])
            {
                if (MenuNumber[id]->InputEnabled)
                {
                    if (count == MenuNumber[id]->CurrentSelectedItem && MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREY].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].blue - colour_fade, 255));
                }
                else
                {
                    if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                }

                if (MenuNumber[id]->Item[Column][count][0])
                {
                    char TempString[400];
                    CMessages::InsertNumberInString(TheText.Get(MenuNumber[id]->Item[Column][count]),
                                                    MenuNumber[id]->FirstNumberToInsert[Column][count],
                                                    MenuNumber[id]->SecondNumberToInsert[Column][count], -1, -1, -1, -1,
                                                    TempString);

                    CFont::SetOrientation(MenuNumber[id]->ItemOrientation[Column]);
                    CMessages::InsertPlayerControlKeysInString(TempString);

                    float adptsize = MENU_TEXT_SCALE;
                    CFont::SetScale(MENU_TEXT_SCALE * HUD_MULT_X,
                                    RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));

                    float width = CFont::GetStringWidth(TempString, true, false);
                    while (width > MenuNumber[id]->ColumnSize[Column])
                    {
                        adptsize -= MENU_TEXT_SCALE_STEP;
                        CFont::SetScale(adptsize * HUD_MULT_X,
                                        RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
                        width = CFont::GetStringWidth(TempString, true, false);
                    }

                    uint16 total_column_width = 0;

                    for (uint8 c = 0; c < Column; c++)
                        total_column_width += MenuNumber[id]->ColumnSize[c];

                    switch (MenuNumber[id]->ItemOrientation[Column])
                    {
                    case FO_RIGHT:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   HUD_MULT_X +
                                               total_column_width + MenuNumber[id]->ColumnSize[Column],
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    case FO_CENTRE:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   HUD_MULT_X +
                                               total_column_width + MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    default:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   HUD_MULT_X +
                                               total_column_width,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    }
                }
            }
        }

        y += MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
    }
}

void CMenuSystem::DisplayGridMenu(uint8 id, bool8 selected)
{
    uint8 colour_fade = 0;
    uint16 y;

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value = MENU_BORDER_EXTRA_HEIGHT;  // DWARF: const 50, unused

        FrontEndMenuManager.DrawWindow(
            CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                  MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu,
                  MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu),
            NULL, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    uint8 colour_count = 0;
    for (uint8 Row = 0; Row < MenuNumber[id]->TotalColumnsInThisMenu; Row++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            RwRGBA col = CVehicleModelInfo::GetVehicleColour(MenuNumber[id]->CarColsNum[colour_count]);

            if (colour_count == MenuNumber[id]->CurrentSelectedItem)
            {
                CSprite2d::DrawRect(
                    CRect(MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * Row,
                          MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] +
                              MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] + MenuNumber[id]->ColumnSize[0] * Row),
                    CRGBA(225, 225, 225, 255));
            }

            CSprite2d::DrawRect(CRect(MenuNumber[id]->x_pos +
                                          GRID_SWATCH_INSET * HUD_MULT_X +
                                          MenuNumber[id]->ColumnSize[0] * Column,
                                      (MenuNumber[id]->y_pos +
                                       GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) +
                                       MenuNumber[id]->ColumnSize[0] * Row),
                                      MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] -
                                          GRID_SWATCH_INSET * HUD_MULT_X +
                                          MenuNumber[id]->ColumnSize[0] * Column,
                                      MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] -
                                          GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) +
                                          MenuNumber[id]->ColumnSize[0] * Row),
                                CRGBA(col.red, col.green, col.blue, 255));

            colour_count++;
        }
    }
}

void CMenuSystem::ActivateItems(uint8 id, bool8 active1, bool8 active2, bool8 active3, bool8 active4, bool8 active5,
                                bool8 active6, bool8 active7, bool8 active8, bool8 active9, bool8 active10,
                                bool8 active11, bool8 active12)
{
    MenuNumber[id]->ItemActive[0] = active1;
    MenuNumber[id]->ItemActive[1] = active2;
    MenuNumber[id]->ItemActive[2] = active3;
    MenuNumber[id]->ItemActive[3] = active4;
    MenuNumber[id]->ItemActive[4] = active5;
    MenuNumber[id]->ItemActive[5] = active6;
    MenuNumber[id]->ItemActive[6] = active7;
    MenuNumber[id]->ItemActive[7] = active8;
    MenuNumber[id]->ItemActive[8] = active9;
    MenuNumber[id]->ItemActive[9] = active10;
    MenuNumber[id]->ItemActive[10] = active11;
    MenuNumber[id]->ItemActive[11] = active12;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
    while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
           (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
        while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

void CMenuSystem::ActivateOneItem(uint8 id, uint8 item, bool8 active)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    MenuNumber[id]->ItemActive[item] = active;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
    while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
           (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page), as InputStandardMenu's: the bound first
        while (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu &&
               (!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]))
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
}

void CMenuSystem::HighlightOneItem(uint8 id, uint8 item, bool8 highlight)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    MenuNumber[id]->ItemHighlight[item] = highlight;
    MenuNumber[id]->ItemActive[item] = true;
}

void CMenuSystem::SetColumnHeader(uint8 id, uint8 column, char *Item)
{
    if (Item)
        strcpy(MenuNumber[id]->ColumnHeader[column], Item);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;
}

void CMenuSystem::SetDPadInput(uint8 id, bool8 input)
{
    MenuNumber[id]->UseDPad = input;
}

void CMenuSystem::GetMenuPosition(uint8 id, float *x, float *y)
{
    *x = MenuNumber[id]->x_pos;
    *y = MenuNumber[id]->y_pos;
}

void CMenuSystem::InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char *Item)
{
    if (Item)
        strcpy(MenuNumber[id]->Item[column][item], Item);
    else
        MenuNumber[id]->Item[column][item][0] = 0;

    MenuNumber[id]->FirstNumberToInsert[column][item] = -1;
    MenuNumber[id]->SecondNumberToInsert[column][item] = -1;

    uint8 temp_count = 0;
    MenuNumber[id]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[id]->Item[0][c][0])
        {
            MenuNumber[id]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertOneMenuItemWithNumber(UInt8 MenuIndex, UInt8 ColumnIndex, UInt8 RowIndex, char *String,
                                              Int32 FirstNumber, Int32 SecondNumber)
{
    if (MenuIndex >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    if (String)
        strcpy(MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex], String);
    else
        MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex][0] = 0;

    MenuNumber[MenuIndex]->FirstNumberToInsert[ColumnIndex][RowIndex] = FirstNumber;
    MenuNumber[MenuIndex]->SecondNumberToInsert[ColumnIndex][RowIndex] = SecondNumber;

    uint8 temp_count = 0;
    MenuNumber[MenuIndex]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[MenuIndex]->Item[0][c][0])
        {
            MenuNumber[MenuIndex]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertMenu(uint8 id, uint8 column, char *Header, char *Item1, char *Item2, char *Item3, char *Item4,
                             char *Item5, char *Item6, char *Item7, char *Item8, char *Item9, char *Item10,
                             char *Item11, char *Item12)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    UInt8 row_loop;

    if (Header)
        strcpy(MenuNumber[id]->ColumnHeader[column], Header);
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;

    if (Item1)
        strcpy(MenuNumber[id]->Item[column][0], Item1);
    else
        MenuNumber[id]->Item[column][0][0] = 0;
    if (Item2)
        strcpy(MenuNumber[id]->Item[column][1], Item2);
    else
        MenuNumber[id]->Item[column][1][0] = 0;
    if (Item3)
        strcpy(MenuNumber[id]->Item[column][2], Item3);
    else
        MenuNumber[id]->Item[column][2][0] = 0;
    if (Item4)
        strcpy(MenuNumber[id]->Item[column][3], Item4);
    else
        MenuNumber[id]->Item[column][3][0] = 0;
    if (Item5)
        strcpy(MenuNumber[id]->Item[column][4], Item5);
    else
        MenuNumber[id]->Item[column][4][0] = 0;
    if (Item6)
        strcpy(MenuNumber[id]->Item[column][5], Item6);
    else
        MenuNumber[id]->Item[column][5][0] = 0;
    if (Item7)
        strcpy(MenuNumber[id]->Item[column][6], Item7);
    else
        MenuNumber[id]->Item[column][6][0] = 0;
    if (Item8)
        strcpy(MenuNumber[id]->Item[column][7], Item8);
    else
        MenuNumber[id]->Item[column][7][0] = 0;
    if (Item9)
        strcpy(MenuNumber[id]->Item[column][8], Item9);
    else
        MenuNumber[id]->Item[column][8][0] = 0;
    if (Item10)
        strcpy(MenuNumber[id]->Item[column][9], Item10);
    else
        MenuNumber[id]->Item[column][9][0] = 0;
    if (Item11)
        strcpy(MenuNumber[id]->Item[column][10], Item11);
    else
        MenuNumber[id]->Item[column][10][0] = 0;
    if (Item12)
        strcpy(MenuNumber[id]->Item[column][11], Item12);
    else
        MenuNumber[id]->Item[column][11][0] = 0;

    for (row_loop = 0; row_loop < MAX_MENU_ITEMS; row_loop++)
    {
        MenuNumber[id]->FirstNumberToInsert[column][row_loop] = -1;
        MenuNumber[id]->SecondNumberToInsert[column][row_loop] = -1;
    }

    if (column == 0)
    {
        uint8 temp_count = 0;
        MenuNumber[id]->TotalItemsInThisMenu = 0;
        for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
        {
            temp_count++;

            if (MenuNumber[id]->Item[0][c][0])
            {
                MenuNumber[id]->TotalItemsInThisMenu += temp_count;
                temp_count = 0;
            }
        }
    }
}

void CMenuSystem::SetColumnWidth(uint8 id, uint8 column, uint16 size)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    MenuNumber[id]->ColumnSize[column] = size;
}

void CMenuSystem::SetColumnOrientation(uint8 id, uint8 column, uint8 orientation)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    MenuNumber[id]->ItemOrientation[column] = orientation;
}

void CMenuSystem::SetHeaderOrientation(uint8 id, uint8 column, uint8 orientation)
{
    MenuNumber[id]->HeaderOrientation[column] = orientation;
}

void CMenuSystem::SetActiveMenuItem(uint8 id, int8 item)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8)
        return;
    MenuNumber[id]->CurrentSelectedItem = item;
}

// Android's, with each colour test written the other way round
void CMenuSystem::FillGridWithCarColours(uint8 id)
{
    CRGBA TempCarCols[NUM_GRID_CAR_COLOURS];

    for (uint8 ca = 0; ca < NUM_GRID_CAR_COLOURS; ca++)
        TempCarCols[ca] = CRGBA(0, 0, 0, 255);

    uint8 colour_count = 0;
    uint8 num = 0;

    while (num < NUM_GRID_CAR_COLOURS)
    {
        RwRGBA col = CVehicleModelInfo::GetVehicleColour(colour_count);
        uint8 temp_col_num = colour_count;
        CRGBA temp_col(col.red, col.green, col.blue, 255);

        bool8 found = false;

        for (uint8 cc = 0; cc <= num; cc++)
        {
            if (num > 0)
            {
                if (temp_col.red > TempCarCols[cc].red - CAR_COLOUR_MATCH_RANGE && temp_col.green > TempCarCols[cc].green - CAR_COLOUR_MATCH_RANGE &&
                    temp_col.blue > TempCarCols[cc].blue - CAR_COLOUR_MATCH_RANGE && temp_col.red < TempCarCols[cc].red + CAR_COLOUR_MATCH_RANGE &&
                    temp_col.green < TempCarCols[cc].green + CAR_COLOUR_MATCH_RANGE && temp_col.blue < TempCarCols[cc].blue + CAR_COLOUR_MATCH_RANGE)
                    found = true;
            }
        }

        if (!found)
        {
            TempCarCols[num] = temp_col;
            MenuNumber[id]->CarColsNum[num] = temp_col_num;
            num++;
            colour_count = 0;
        }
        else
        {
            colour_count++;

            if (colour_count >= 128)
            {
                TempCarCols[num] = temp_col;
                MenuNumber[id]->CarColsNum[num] = temp_col_num;
                num++;
                colour_count = 0;
            }
        }
    }
}

uint8 CMenuSystem::GetCarColourFromGrid(uint8 id, uint8 col_id)
{
    if (id >= MAX_NUM_MENUS)  // #5338: MENU_NONE from CreateNewMenu (157 as a uint8), whose items are never accepted
        return 0;
    return MenuNumber[id]->CarColsNum[col_id];
}
