// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Renderer/color.h"
#include "../Core/Timer.h"

// ahead of controllerconfig.h, which brings in windows.h's IsEqualGUID, CControllerConfig's constructor and its `??_H`
// (definition order fitted to the original's layout, untagged: maintainer's ruling 2026-11-28 12:43Z, #3750). The
// original's copy (574340) comes out among Frontend.obj's held functions, after SmallMessageScreen, so in Frontend.cpp
// its body sat below the precompiled CTimer::GetCurrentTimeInPauseMode (`.pch` 0xc02,
// docs/symptoms/2026-11-25-1428-*). After controllerconfig.h it was at 0x1214, in place. Frontend_PC.cpp, whose
// GETTIMEINMILLISECONDS callers the original has in place, reads Pad.h, a header it uses, first for that (#3751 fea);
// Radar.cpp is built under the empty .pch (EMPTY_PCH_UNITS, rdx), where nothing holds them
inline UInt32 GETTIMEINMILLISECONDS()
{
    return CTimer::GetCurrentTimeInPauseMode();
}

#include "../Core/controllerconfig.h"
#include "../Renderer/sprite2d.h"
#include <rwcore.h>

class CRect;

// m_PrefsLanguage: PC's languages, Android's first five
enum LANGUAGE
{
    LANGUAGE_ENGLISH,
    LANGUAGE_FRENCH,
    LANGUAGE_GERMAN,
    LANGUAGE_ITALIAN,
    LANGUAGE_SPANISH,
};

// m_PrefsPlayMode: the user tracks' play modes (Android's)
enum
{
    AE_PLAY_MODE_RADIO,
    AE_PLAY_MODE_RANDOM,
    AE_PLAY_MODE_SEQUENTIAL,
    AE_NUM_PLAY_MODES,
};

// CurrentHelperMessage: the helper texts (Android's)
enum
{
    HELPER_NONE,
    HELPER_APPLY,
    HELPER_DEFAULTS,
    HELPER_ORIGINAL,
    HELPER_SCAN_FAILED,
    HELPER_SCAN_SUCCESS,
    HELPER_SAVED_STATS,
};

// RedefiningControls: which controls the redefine screen edits (Android's)
enum
{
    REDEFINE_FOOT,
    REDEFINE_CAR,
};

// MouseInBounds: what the mouse is over (Android's)
enum
{
    STANDARD_MENU_ITEM = 2,
    BACK_MENU_ITEM,
    GAME_SELECTION,
    GAME_CLICK_SELECTION,
    BRIGHTNESS_UP_MENU_ITEM,
    BRIGHTNESS_DN_MENU_ITEM,
    LOD_UP_MENU_ITEM,
    LOD_DN_MENU_ITEM,
    MUSVOL_UP_MENU_ITEM,
    MUSVOL_DN_MENU_ITEM,
    SFXVOL_UP_MENU_ITEM,
    SFXVOL_DN_MENU_ITEM,
    MS_SPD_UP_MENU_ITEM,
    MS_SPD_DN_MENU_ITEM,
    NO_SELECTION,
};

// libGTASA's DWARF, Frontend.h:80, as Android's Frontend.h has it (Frontend.cpp's AE_OUTPUT_MODE_STEREO)
enum eAudioOutputModes
{
    AE_OUTPUT_MODE_MONO,
    AE_OUTPUT_MODE_STEREO,
    AE_OUTPUT_MODE_PRO_LOGIC_II,
    AE_NUM_OUTPUT_MODES,
};

// DisplayWarningScreenForUnboundControls (Android's)
enum
{
    REDEFINE_ERROR_UNBOUND_OK,
    REDEFINE_ERROR_UNBOUND_FOOT,
    REDEFINE_ERROR_UNBOUND_VEHICLE,
    REDEFINE_ERROR_UNBOUND_GENERAL,
};

// DrawWindow's swirls (Android's anonymous enum, libGTASA's DWARF Frontend.h:154)
enum
{
    SWIRLS_NONE,
    SWIRLS_LEFT,
    SWIRLS_RIGHT,
    SWIRLS_BOTH,
};

// FrontEndSprites's indices (Android's): PC loads them from four TXDs, frontend1 (to SPRITEI_MENU_BACKGROUND2),
// frontend2 (to SPRITEI_MENU_BACKGROUND8_A), frontend3 (to SPRITEI_MOUSE_POINTER) and frontend_pc
enum
{
    SPRITEI_MENU_ARROW,
    SPRITEI_FE_RADIO_1,
    SPRITEI_FE_RADIO_2,
    SPRITEI_FE_RADIO_3,
    SPRITEI_FE_RADIO_4,
    SPRITEI_FE_RADIO_5,
    SPRITEI_FE_RADIO_6,
    SPRITEI_FE_RADIO_7,
    SPRITEI_FE_RADIO_8,
    SPRITEI_FE_RADIO_9,
    SPRITEI_FE_RADIO_10,
    SPRITEI_FE_RADIO_11,
    SPRITEI_FE_RADIO_MP3,
    SPRITEI_MENU_BACKGROUND2,
    SPRITEI_MENU_BACKGROUND3,
    SPRITEI_MENU_BACKGROUND4,
    SPRITEI_MENU_BACKGROUND5,
    SPRITEI_MENU_BACKGROUND6,
    SPRITEI_MENU_BACKGROUND7,
    SPRITEI_MENU_BACKGROUND8,
    SPRITEI_MAP,
    SPRITEI_MENU_BACKGROUND8_A,
    SPRITEI_MENU_BACKGROUND8_B,
    SPRITEI_MOUSE_POINTER,
    SPRITEI_MOUSE_POINTER_CROSSHAIR,
    SPRITEI_MAX_NUM,
};

// Real names unknown for all the defines below: Android has the literals (its menus are the mobile ones), and libGTASA's
// DWARF has no constants for them. Places and sizes are on the 640 x 448 screen that StretchX and StretchY scale from.

// the menus' layout: the screen's title, the subtitle (a MENU_SUBTITLE entry's text), where an entry with no position
// of its own goes (the first at MENU_OPTION_START_X, MENU_OPTION_START_Y, the next MENU_OPTION_SPACING below, or
// MENU_MPACK_OPTION_SPACING for mission packs), a save slot's x, the gap between an entry and its arrow, and the right
// margin of an entry's value
#define MENU_TITLE_X 40.0f  // real name unknown
#define MENU_TITLE_Y 28.0f  // real name unknown
#define MENU_TITLE_SCALE_X 1.3f  // real name unknown
#define MENU_TITLE_SCALE_Y 2.1f  // real name unknown
#define MENU_SUBTITLE_X 60.0f  // real name unknown
#define MENU_SUBTITLE_Y 97.0f  // real name unknown
#define MENU_OPTION_START_X 320  // real name unknown: the screen's centre
#define MENU_OPTION_START_Y 130  // real name unknown
#define MENU_OPTION_SPACING 30  // real name unknown
#define MENU_MPACK_OPTION_SPACING 20  // real name unknown
#define MENU_SLOT_X 80  // real name unknown
#define MENU_ARROW_GAP 40.0f  // real name unknown
#define MENU_VALUE_RIGHT_MARGIN 40.0f  // real name unknown

// the mission packs' first entry on the new game screen: MissionPack[entry - MENU_FIRST_MISSION_PACK_ENTRY]
#define MENU_FIRST_MISSION_PACK_ENTRY 2  // real name unknown

// the sliders (DisplaySlider, from DrawStandardMenus): their place and size, the width of each of their segments, and
// the height over which the mouse picks one; the music volume's slider is higher up its screen than the others
#define SLIDER_X 500.0f  // real name unknown
#define SLIDER_Y 125  // real name unknown
#define SLIDER_MUSIC_Y 95  // real name unknown
#define SLIDER_LENGTH 100.0f  // real name unknown
#define SLIDER_START_HEIGHT 4.0f  // real name unknown
#define SLIDER_END_HEIGHT 20.0f  // real name unknown
#define SLIDER_SEGMENT_WIDTH 3.0f  // real name unknown
#define SLIDER_HOVER_HEIGHT 25  // real name unknown

// the warning screens' times, in ms: the one for unbound controls stays UNBOUND_WARNING_TIME, or until escape after
// UNBOUND_WARNING_MIN_TIME; the user track scan's shows for at least USER_TRACK_SCAN_MIN_TIME
#define UNBOUND_WARNING_TIME 7000  // real name unknown
#define UNBOUND_WARNING_MIN_TIME 1000  // real name unknown
#define USER_TRACK_SCAN_MIN_TIME 3000  // real name unknown

// the front end's "none" (as menusystem.h's MENU_NONE, which m_field30 holds with no CMenuSystem menu open): no language
// yet (m_previousLanguage, so that HasLanguageChanged reports a change), and no screen or option seen yet (the statics
// that remember the last one)
#define FRONTEND_NONE (-99)  // real name unknown

// SwitchToNewScreen's screen for going back: the current screen's parent (aScreens's m_nParentScreen)
#define SCREEN_GO_BACK (-2)  // real name unknown

// m_ControlMethod's values; the menu shows the default (anything else) as the mouse
#define CONTROL_METHOD_MOUSE_KEYBOARD 0  // real name unknown
#define CONTROL_METHOD_JOYPAD 1  // real name unknown

// m_field24's values, the radar's mode (MENUOPT_RADAR_MODE cycles through them): the map and blips, the blips only, off
#define RADAR_MODE_MAP_AND_BLIPS 0  // real name unknown
#define RADAR_MODE_BLIPS_ONLY 1  // real name unknown
#define RADAR_MODE_OFF 2  // real name unknown

// the settings' ranges. The brightness (m_field3c) runs from 0 to BRIGHTNESS_MAX in steps of BRIGHTNESS_STEP, and the
// gamma is it / BRIGHTNESS_GAMMA_SCALE; the volumes from 0 to VOLUME_MAX in steps of VOLUME_STEP; the draw distance
// (m_PrefsLOD) from LOD_MIN to LOD_MAX in LOD_NUM_STEPS steps; the mouse's speed (CCamera::m_fMouseAccelHorzntl) in
// MOUSE_ACCEL_SLIDER_POSITIONS places up to MAX_HORIZ_MOUSE_ACCEL, MOUSE_ACCEL_STEPS_PER_DOUBLING of them to each
// doubling (CMenuManager::CheckSliderMovement)
#define BRIGHTNESS_MAX 384.0f  // real name unknown
#define BRIGHTNESS_STEP 24.19f  // real name unknown
#define BRIGHTNESS_GAMMA_SCALE 512.0f  // real name unknown
#define VOLUME_MAX 64  // real name unknown
#define VOLUME_STEP 4  // real name unknown
#define LOD_MIN 0.925f  // real name unknown
#define LOD_MAX 1.8f  // real name unknown
#define LOD_NUM_STEPS 16.0f  // real name unknown
#define LOD_RANGE 0.875f  // real name unknown: LOD_MAX - LOD_MIN, which the slider divides by
#define MOUSE_ACCEL_SLIDER_POSITIONS 16  // the fix's own (#5525)
#define MOUSE_ACCEL_STEPS_PER_DOUBLING 3.0f  // the fix's own (#5525)

// the settings' defaults (SetDefaultPreferences): the brightness and its gamma (BRIGHTNESS_DEFAULT /
// BRIGHTNESS_GAMMA_SCALE), the draw distance and the mouse's speed
#define BRIGHTNESS_DEFAULT 256  // real name unknown
#define GAMMA_DEFAULT 0.5f  // real name unknown
#define LOD_DEFAULT 1.2f  // real name unknown
// MOUSE_ACCEL_DEFAULT: a fix of PC's own (#5525, the owner's ruling of 2026-12-08). PC's default was 0.0025, 0.31
// degrees a count on foot (15 pixels on a 4K screen), which a smooth hand movement showed as steps; it's now a quarter
// of that, 0.078 degrees a count, the slider's place 6 (CheckSliderMovement), where PC's is place 12. Only new settings
// (no gta_sa.set, a damaged one, or the controls screen's Restore defaults) take it: a gta_sa.set's own speed is kept
#define MOUSE_ACCEL_DEFAULT 0.000625f  // real name unknown (PC's 0.0025f)

// the stats screen (PrintStats): its categories (CStats::ConstructStatLine's; with STATS_COUNT_LINES for its line it
// returns the category's number of lines), and the scroll: StretchY(STATS_SCROLL_STEP) / the speed (m_field4: the
// normal speed, the fast one, or 0 stopped) every STATS_SCROLL_TIME ms, from STATS_SCROLL_START
#define NUM_STATS_CATEGORIES 8  // real name unknown
#define STATS_COUNT_LINES 99999  // real name unknown
#define STATS_SCROLL_SPEED_NORMAL 150.0f  // real name unknown
#define STATS_SCROLL_SPEED_FAST 20.0f  // real name unknown
#define STATS_SCROLL_STEP 100.0f  // real name unknown
#define STATS_SCROLL_TIME 40  // real name unknown
// the stats' scroll takes a step once a frame that starts a new STATS_SCROLL_FRAME_MS of the pause-mode clock (#4956):
// every other frame at PC's 25 fps, where a step waits for more than STATS_SCROLL_TIME
#define STATS_SCROLL_FRAME_MS 80
#define STATS_SCROLL_START (-120.0f)  // real name unknown
// the stats' lines, centred on STATS_X STATS_LINE_SPACING apart, wrap round between STATS_TOP and the screen's bottom
// with STATS_GAP_LINES lines' gap; they are drawn above STATS_BOTTOM, fading in from STATS_FADE_IN_START to
// STATS_FADE_IN_END and out from STATS_FADE_OUT_START to STATS_FADE_OUT_END, STATS_FADE_RATE alpha a unit
#define STATS_X 450.0f  // real name unknown
#define STATS_LINE_SPACING 54.0f  // real name unknown
#define STATS_TOP 50.0f  // real name unknown
#define STATS_BOTTOM 360.0f  // real name unknown
#define STATS_GAP_LINES 7  // real name unknown
#define STATS_FADE_IN_START 80.0f  // real name unknown
#define STATS_FADE_IN_END 110.0f  // real name unknown
#define STATS_FADE_OUT_START 300.0f  // real name unknown
#define STATS_FADE_OUT_END 330.0f  // real name unknown
#define STATS_FADE_RATE 8.0f  // real name unknown

// the brief screen: BriefDisplay is the newest of the NUM_BRIEFS_SHOWN briefs shown, from NUM_BRIEFS_SHOWN - 1 to
// BRIEF_DISPLAY_MAX (CMessages::PreviousBriefs's last)
#define NUM_BRIEFS_SHOWN 4  // real name unknown
#define BRIEF_DISPLAY_MAX 19  // real name unknown
// the brief screen's arrows blink on and off every this many ms
#define BRIEF_ARROW_FLASH_TIME 700  // real name unknown

// the map's legend groups (m_field45), which the legend's menu on the map switches on and off
#define NUM_MAP_LEGEND_GROUPS 5  // real name unknown
// the groups, by what Radar.cpp reads them for: the places' sprite blips (shops, services), the people's and gangs'
// sprite blips, the arrow blips, the other sprite blips, and the gang areas. Real names unknown: Android has the
// literals
#define MAP_LEGEND_GROUP_PLACES 0  // real name unknown
#define MAP_LEGEND_GROUP_PEOPLE 1  // real name unknown
#define MAP_LEGEND_GROUP_ARROWS 2  // real name unknown
#define MAP_LEGEND_GROUP_OTHERS 3  // real name unknown
#define MAP_LEGEND_GROUP_GANG_AREAS 4  // real name unknown

// the frontend map (NEW_MAP_SCALE is half its size, MAP_OFFSET_X and MAP_OFFSET_Y its centre). Its default centre is
// the screen's; zooming takes the scale from MAP_MIN_SCALE to MAP_MAX_SCALE in steps of MAP_ZOOM_STEP (MAP_ZOOM_STEP
// + MAP_ZOOM_STEP_WHEEL with the mouse wheel). Outside the options menu the map is drawn MAP_LIMIT_HALF_SIZE
// (Radar.h) about MAP_SMALL_CENTRE_Y, shrinking to MAP_SMALL_MIN_SCALE to show the player
#define MAP_CENTRE_X 320.0f  // real name unknown
#define MAP_CENTRE_Y 224.0f  // real name unknown
#define MAP_MIN_SCALE 300.0f  // real name unknown
#define MAP_MAX_SCALE 1100.0f  // real name unknown
#define MAP_ZOOM_STEP 7.0f  // real name unknown
#define MAP_ZOOM_STEP_WHEEL 21.0f  // real name unknown
#define MAP_SMALL_CENTRE_Y 206.0f  // real name unknown
#define MAP_SMALL_MIN_SCALE 70.0f  // real name unknown

// the map's window, inside the grey border: the map is clipped to it, the cursor kept MAP_CURSOR_MARGIN inside it,
// and the border is MAP_BORDER_SIZE wide
#define MAP_WINDOW_LEFT 60.0f  // real name unknown
#define MAP_WINDOW_TOP 60.0f  // real name unknown
#define MAP_WINDOW_RIGHT 580.0f  // real name unknown
#define MAP_WINDOW_BOTTOM 388.0f  // real name unknown
#define MAP_BORDER_SIZE 4.0f  // real name unknown
#define MAP_CURSOR_MARGIN 4  // real name unknown
// ProcessStreaming streams the map's sections (RADAR_NUM_TILES each way) in the window or within this many of it
#define MAP_STREAM_MARGIN 3.0f  // real name unknown

// moving the map's cursor: a key or a stick moves it MAP_AXIS_MAX (a full axis) / MAP_AXIS_MAX * MAP_SCROLL_STEP *
// the scroll speed (MAP_SCROLL_SPEED_KEYS, or MAP_SCROLL_SPEED_MOUSE with the mouse), at most every MAP_PRESS_TIME ms;
// the d-pad's axis is MAP_DPAD_SCALE of its value. Dragging the map with the mouse moves the cursor
// MAP_MOUSE_DRAG_STEP world units a step
#define MAP_AXIS_MAX 128.0f  // real name unknown
#define MAP_SCROLL_STEP 7  // real name unknown
#define MAP_SCROLL_SPEED_KEYS 2  // real name unknown
#define MAP_SCROLL_SPEED_MOUSE 50  // real name unknown
#define MAP_PRESS_TIME 20  // real name unknown
// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The map's zoom and scroll take a
// step in a frame more than MAP_PRESS_TIME ms after the last one, so at 25 fps every frame, at 60 every other frame and
// at 300 one frame in 6 or 7: a held key zoomed and scrolled 25 steps a second at 25 fps and 47 at 140, and a mouse
// wheel's notch, which lasts one frame, was lost in the frames between (half of them at 60 fps, three in four at 300,
// all of them uncapped). Here a step is taken once a frame that starts a new MAP_PRESS_FRAME_MS of the pause-mode
// clock, one of PC's 25 fps frames, so at 25 fps nothing changes, and a wheel's notch zooms in its frame whether a step
// is due or not
#define MAP_PRESS_FRAME_MS 40
#define MAP_PRESS_DUE(last) CTimer::IsNewStepSince(GETTIMEINMILLISECONDS(), (last), MAP_PRESS_FRAME_MS)
#define MAP_DPAD_SCALE 0.6f  // real name unknown
#define MAP_MOUSE_DRAG_STEP 14.0f  // real name unknown

// the full map waits this long after the menu opens, with a message
#define MAP_SHOW_DELAY 400  // real name unknown

// the PC's settings file (gta_sa.set, SaveSettings and LoadSettings): three check bytes spread through it, which
// LoadSettings tests before taking the settings
#define SETTINGS_CHECK1 0x54  // real name unknown
#define SETTINGS_CHECK2 0x1d  // real name unknown
#define SETTINGS_CHECK3 0x5f  // real name unknown

// the anti-aliasing setting's highest level (m_PrefsAntiAliasingDisp, 1 for none), if the card has that many
#define ANTIALIASING_MAX_LEVEL 4  // real name unknown
// the port's FXAA in the Antialiasing setting (Frontend_PC.cpp, docs/linux-port.md#antialiasing): above every sample
// count, never in gta_sa.set; render_null.cpp takes it as no multisampling with FXAA
#define ANTIALIASING_FXAA_LEVEL 256

// the mission packs (MPACK//MPACK<n>//MPACK.DAT, n below this), MissionPack's size
#define NUM_MISSION_PACKS 25  // real name unknown

// the redefine screen (DrawControllerBound and DrawControllerSetupScreen): its list's top and line heights (on foot
// with the mouse and keyboard or the joypad, in a car), the actions it lists (on foot, fewer with the mouse and
// keyboard, and in a car: ControllerActionsAvailableOnFoot's and InCar's sizes), its bindings' columns, the blink of
// the action being bound, and the list's entries for an action with no binding and for a combination
#define REDEFINE_LIST_Y 69  // real name unknown
#define REDEFINE_LINE_SIZE_FOOT 15  // real name unknown
#define REDEFINE_LINE_SIZE_FOOT_JOYPAD 11  // real name unknown
#define REDEFINE_LINE_SIZE_CAR 13  // real name unknown
#define NUM_REDEFINE_FOOT_ACTIONS 28  // real name unknown
#define NUM_REDEFINE_FOOT_ACTIONS_MOUSE 22  // real name unknown
#define NUM_REDEFINE_CAR_ACTIONS 25  // real name unknown
#define REDEFINE_COLUMN_WIDTH 75.0f  // real name unknown
#define REDEFINE_FLASH_TIME 150  // real name unknown
#define REDEFINE_NO_ACTION (-1)  // real name unknown
#define REDEFINE_COMBO (-2)  // real name unknown
// where the bindings' first column starts: DrawControllerBound's list, and DrawContollerScreenExtraText's line for the
// action being bound
#define REDEFINE_BINDINGS_X 270.0f  // real name unknown
#define REDEFINE_EXTRA_BINDINGS_X 240.0f  // real name unknown

// the redefine screen's up and down keys and the menus' left and right keys repeat at most every this many ms
#define MENU_KEY_REPEAT_TIME 200  // real name unknown
// key_pressed's size, and the slots RedefineScreenUserInput keeps for its up and down keys (the others are only
// cleared)
#define NUM_MENU_KEYS 5  // real name unknown
#define MENU_KEY_UP 2  // real name unknown
#define MENU_KEY_DOWN 3  // real name unknown

// the height below an entry's y over which the mouse picks it
#define MENU_OPTION_HOVER_HEIGHT 26  // real name unknown

// the helper text at the screen's bottom right (DisplayHelperText): its place, and its fade: it starts at
// HELPER_FADE_START (alpha, held at 255 until it drops below) and loses HELPER_FADE_STEP every HELPER_FADE_TIME ms
#define HELPER_TEXT_X 610.0f  // real name unknown
#define HELPER_TEXT_BOTTOM 10.0f  // real name unknown
#define HELPER_FADE_START 300  // real name unknown
#define HELPER_FADE_STEP 2  // real name unknown
#define HELPER_FADE_TIME 10  // real name unknown
// the helper text's fade takes a step once a frame that starts a new HELPER_FADE_FRAME_MS of the pause-mode clock
// (#4956): every frame at PC's 25 fps, whose frames are longer than HELPER_FADE_TIME
#define HELPER_FADE_FRAME_MS 40

// the frontend TXDs' sizes, for which LoadAllTextures and SwapTexturesRound make room in the streaming memory
#define FRONTEND1_TXD_SIZE 0x21000  // real name unknown
#define FRONTEND_PC_TXD_SIZE 0x3000  // real name unknown
#define FRONTEND2_TXD_SIZE 0x4c000  // real name unknown
#define FRONTEND3_TXD_SIZE 0x6800  // real name unknown

// Android's members in Android's order, at the offsets PC's code uses (Frontend_PC.cpp). PC has members Android
// doesn't (m_fieldNN) and lacks some of Android's mobile ones. A gap that is only the next member's alignment
// (0x01-0x03, 0xb9-0xbb) has no _pad member; the _padNN ones are bytes nothing declares yet.
class CMenuManager
{
public:
    bool8 m_field0;  // 0x00: the stats' scroll direction (ProcessMenuOptions)
    float m_field4;  // 0x04: the stats' scroll speed: 150, 20 faster, 0 stopped
    uint8 BriefDisplay;  // 0x08: Android's name: PrintBrief and AdditionalOptionInput use it as Android's does
    // libGTASA's DWARF members between BriefDisplay and m_PrefsUseVibration, as Android's (Frontend.h; was _pad09)
    int32 CurrentGallerySelected;  // 0x0c
    int32 CurrentMaxGalleryImages;  // 0x10
    int32 CurrentMaxRealPhotos;  // 0x14
    int32 CurrentSelectedRealPhoto;  // 0x18
    UInt32 ReloadImageTime;  // 0x1c
    bool8 m_PrefsUseVibration;  // 0x20
    // libGTASA's DWARF name (0x19 there), the member after m_PrefsUseVibration as here: MENUOPT_HUD_MODE
    // toggles it and CHud::Draw tests it with CTheScripts::bDisplayHud, as Android's do (was m_field21)
    bool8 m_PrefsDisplayHud;  // 0x21: saved with the settings
    int32 m_field24;  // 0x24: saved with the settings; MENUOPT_RADAR_MODE cycles it through 0-2
    uint8 _pad28[0x2c - 0x28];  // 0x28: not declared yet
    int32 m_field2c;  // 0x2c: a blip, which DoSettingsBeforeStartingAGame clears (Android's gMobileMenu.waypoint_blip)
    Int8 m_field30;  // 0x30: a CMenuSystem menu, MENU_NONE for none (SwitchMenuOnAndOff)
    // libGTASA's DWARF name; MENUOPT_ONOFF_CONTDISPLAY toggles it and the constructor clears it, as Android's (was
    // m_field31)
    bool8 m_DisplayControllerOnFoot;  // 0x31
    bool8 m_field32;  // 0x32: MENUOPT_RESUME sets it
    bool8 m_field33;  // 0x33: CGame::InitAfterLostFocus sets it
    bool8 bPauseWhenInWidescreen;  // 0x34: lets the pause menu open while the camera is in widescreen (SwitchMenuOnAndOff)
    bool8 m_field35;  // 0x35: with m_field33, SwitchMenuOnAndOff opens the menu without its start sound
    RwInt32 m_KeyPressedCode;  // 0x38
    int32 m_field3c;  // 0x3c: the brightness, as CTimeCycle::CalcColoursForPoint reads it at ba6784; LoadSettings sets
                      // the gamma to it / 512
    float m_PrefsLOD;  // 0x40
    bool8 m_PrefsShowSubtitles;  // 0x44
    bool8 m_field45[NUM_MAP_LEGEND_GROUPS];  // 0x45: the legend's groups, which SetDefaultPreferences sets in a loop (one dword and one
                         // byte store): CRadar::DisplayThisBlip reads 0, 1 and 3, CRadar::DrawCoordBlip 2 (normal
                         // blips on the frontend map) and CRadar::DrawRadarGangOverlay 4
    // libGTASA's DWARF name (0x2d there, between m_PrefsShowSubtitles and m_PrefsUseWideScreen as here, after PC's
    // legend groups): MENUOPT_ONOFF_LEGEND toggles it, SetDefaultPreferences clears it after m_PrefsUseWideScreen, as
    // Android's do (was m_field4a)
    bool8 m_PrefsShowLegend;  // 0x4a: saved with the settings
    bool8 m_PrefsUseWideScreen;  // 0x4b; PC's Widescreen row, kept in gta_sa.set and ignored (#5554: always on)
    bool8 m_PrefsFrameLimiter;  // 0x4c
    bool8 m_PrefsAutoRetune;  // 0x4d
    Int8 m_PrefsAudioOutputMode;  // 0x4e
    int8 m_PrefsSfxVolume;  // 0x4f
    int8 m_PrefsMusicVolume;  // 0x50
    bool8 m_PrefsUseBass;  // 0x51
    Int8 m_PrefsRadioStation;  // 0x52
    Int32 CurrentOption;  // 0x54
    bool8 ExitToOS;  // 0x58
    bool8 DisplayingMap;  // 0x59: Android's name
    bool8 m_field5a;  // 0x5a
    bool8 m_field5b;  // 0x5b: what Process passes ProcessStreaming
    bool8 m_field5c;  // 0x5c: CGame::InitAfterLostFocus reads it
    bool8 m_WantsToRestartGame;  // 0x5d
    int8 m_field5e;  // 0x5e: WinMain's game state after a restart, 1 for the menu
    bool8 m_field5f;  // 0x5f
    bool8 WantsToLoad;  // 0x60
    float NEW_MAP_SCALE;  // 0x64: Android's name, as the next two
    float MAP_OFFSET_X;  // 0x68
    float MAP_OFFSET_Y;  // 0x6c
    float m_field70;  // 0x70: the player's position, set with MAP_OFFSET_X by CRadar::SetMapCentreToPlayerCoords
    float m_field74;  // 0x74
    // libGTASA's DWARF names, the two members ahead of m_PrefsKeyboardLanguage as here (mobile drops the map members
    // between ExitToOS and them). InOptionsMenu: Initialise sets it between CurrentScreen and oldMousePosX, and
    // DrawStandardMenus tests it with SCR_MAP, the current option and the warning screens, as Android's does (was
    // m_field78). OS_Language: the OS's language code, which osw.cpp's InitialiseLanguage sets, as Android's osw.cpp
    // does (was m_field7c)
    bool8 InOptionsMenu;  // 0x78: CRadar::LimitToMap reads it
    int32 OS_Language;  // 0x7c: InitialiseLanguage's system language (a LANG_ code); the constructor sets it to 9
    int32 m_PrefsKeyboardLanguage;  // 0x80: a LANGUAGE
    int8 m_PrefsLanguage;  // 0x84: CFont::SetScaleLang reads it at ba67cc
    int8 m_previousLanguage;  // 0x85
    LANGUAGE m_SystemLanguage;  // 0x88
    bool8 LoadedLanguage;  // 0x8c
    Int32 ListSelection;  // 0x90
    // libGTASA's DWARF member after ListSelection and before gallery_image_buffer, as here (was _pad94)
    Int32 RenderScreenOnce;  // 0x94
    char *gallery_image_buffer;  // 0x98: jpeg.cpp's BufferFillInputBuffer reads it at ba67e0
    // libGTASA's DWARF members (Frontend.h:371-375) between gallery_image_buffer and m_PrefsLastUserTrackID, as here, the
    // same four bytes apart (Android's Frontend.h:177-180; was _pad9c)
    RwRaster *gpJpgTex;  // 0x9c
    bool8 m_bStartUpFrontEndRequestedForPads;  // 0xa0
    int32 ScreenXOffset;  // 0xa4
    int32 ScreenYOffset;  // 0xa8
    uint32 m_PrefsLastUserTrackID;  // 0xac
    int8 m_PrefsPlayMode;  // 0xb0
    bool m_PrefsJoyLeftXInvert;  // 0xb1
    bool m_PrefsJoyLeftYInvert;  // 0xb2
    bool m_PrefsJoyRightXInvert;  // 0xb3
    bool m_PrefsJoyRightYInvert;  // 0xb4
    bool m_PrefsJoyLeftAxisInvert;  // 0xb5
    bool m_PrefsJoyRightAxisInvert;  // 0xb6
    uint8 RedefiningControls;  // 0xb7
    bool8 DisplayTheMouse;  // 0xb8
    Int32 MousePosX;  // 0xbc
    Int32 MousePosY;  // 0xc0
    bool m_PrefsMipMap;  // 0xc4
    bool m_PrefsAutoMediaScan;  // 0xc5
    RwInt32 m_PrefsAntiAliasing;  // 0xc8
    RwInt32 m_PrefsAntiAliasingDisp;  // 0xcc
    Int8 m_ControlMethod;  // 0xd0: 0 mouse and keyboard, 1 joypad
    RwInt32 m_PrefsResolution;  // 0xd4
    RwInt32 m_PrefsResolutionDisp;  // 0xd8
    int32 m_PrefsSubSystem;  // 0xdc
    Int32 WinMousePosX;  // 0xe0
    Int32 WinMousePosY;  // 0xe4
    bool m_PrefsSavePhotosToGallery;  // 0xe8
    bool8 m_MainMenu;  // 0xe9
private:
    uint8 CurrentPadInUse;  // 0xea
    bool8 bFrontEnd_ReloadObrTxtGxt;  // 0xeb
public:
    void *m_fieldec;  // 0xec: CheckRedefineControlInput tests it with pControlEdit
private:
    RwInt32 *pControlEdit;  // 0xf0
public:
    bool8 m_fieldf4;  // 0xf4: Initialise only goes back to the first screen when it's clear
private:
    CSprite2d FrontEndSprites[SPRITEI_MAX_NUM];  // 0xf8
    bool8 TexturesLoaded;  // 0x15c
    Int8 CurrentScreen;  // 0x15d
    Int8 PreviousScreen;  // 0x15e
public:
    int8 m_field15f;  // 0x15f: the save slot chosen (Android's gMobileMenu.SelectedSlot)
private:
    uint8 CurrentSelectedMissionPack;  // 0x160

public:
    struct MissionPackStruct
    {
        uint8 id;
        char name[260];  // #4452: Windows' MAX_PATH, as a literal
    };

private:
    MissionPackStruct MissionPack[NUM_MISSION_PACKS];  // 0x161
public:
    bool8 m_field1ade;  // 0x1ade: LoadSettings sets it
private:
    eMouseButtons MouseButtonJustClicked;  // 0x1ae0
    eJOY_BUTTONS JoyButtonJustClicked;  // 0x1ae4
public:
    bool8 m_field1ae8;  // 0x1ae8: set when the action being defined is a button combination
private:
    bool8 MenuIsAbleToQuit;  // 0x1ae9
    int8 DisplayWarningScreenForUnboundControls;  // 0x1aea
    bool DisplayWarningScreenForUserTrackScanning;  // 0x1aeb
    Int32 DefaultsFadeCounter;  // 0x1aec
    bool8 key_pressed[NUM_MENU_KEYS];  // 0x1af0
    Int32 oldMousePosX;  // 0x1af8
    Int32 oldMousePosY;  // 0x1afc
    Int32 MouseInBounds;  // 0x1b00
    Int32 CurrentMouseOption;  // 0x1b04
    bool m_bJustEnteredOption;  // 0x1b08
    bool8 m_EditingControlOptions;  // 0x1b09
    bool8 m_DeleteAllBoundControls;  // 0x1b0a
    bool8 m_DeleteAllNextDefine;  // 0x1b0b
    Int32 OptionToChange;  // 0x1b0c
    Int32 OptionProcessing;  // 0x1b10
    bool8 CanBeDefined;  // 0x1b14
    bool8 JustExitedRedefine;  // 0x1b15
    int CurrentHelperMessage;  // 0x1b18
    uint32 TimeToStopPadShaking;  // 0x1b1c

public:
    CMenuManager();
    ~CMenuManager();
    void Initialise();
    void LoadAllTextures();
    void SwapTexturesRound(bool8 loadMap);
    void ScrollRadioStations(Int8 direction);
    void SetFrontEndRenderStates();
    bool8 HasLanguageChanged();
    // declared only: libGTASA's DWARF (Frontend.h:319) and Android's Frontend.h:265
    void ChangeLanguage(int8 newLang);
    void ProcessStreaming(bool8 bLoadAllModels);
    void SmallMessageScreen(const char *pMsg);
    // libGTASA DWARF: Frontend.cpp:1711 (was PrintRadioIcons, the label's name)
    void PrintRadioStationList();
    void PrintStats();
    void PrintMap();
    void PrintBrief();
    Int32 DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length, float Value,
                        int seg_size);
    void JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText);
    void SwitchMenuOnAndOff();
    void ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption);
    void ProcessFileActions();
    void DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align);
    void DrawStandardMenus(bool8 DrawingCurrentScreen);
    void DrawBackground();
    void CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight);
    void DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                    bool8 background);
    void DrawFrontEnd();
    void Process();
    void UnloadTextures();
    void MessageScreen(const char *pMsg, bool bClearScreen, bool bLoadingScreen);
    bool8 CheckMissionPackValidMenu();
    void ProcessMissionPackNewGame();
    void UserInput();
    void DoSettingsBeforeStartingAGame();
    void AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu);
    void ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu, Int8 LeftRight);
    float StretchX(float x);
    float StretchY(float y);
    void SwitchToNewScreen(Int8 newCurrentScreen);
    void CheckSliderMovement(int8 LeftRight);
    void InitialiseChangedLanguageSettings(bool ReInitControls);
    uint8 GetNumberOfMenuOptions();
    void SaveSettings();
    // libGTASA's DWARF declares this (Frontend.h:458); no libGTASA unit defines it: a payment (#3499)
    void DoGameResume();
    void LoadSettings();
    // libGTASA's DWARF declares this (Frontend.h:322); no libGTASA unit defines it
    void ReinitControls();
    void SetDefaultPreferences(int8 ScreenToDefault);
    // libGTASA's DWARF declares this (Frontend.h:461 private); no libGTASA unit defines it
private:
    void RenderHeadingOptionsMenu(bool8);
public:
    bool8 CheckFrontEndUpInput();
    bool8 CheckFrontEndDownInput();
    bool8 CheckFrontEndLeftInput();
    bool8 CheckFrontEndRightInput();
    bool8 CheckRedefineControlInput();
    bool8 ProcessPCMenuOptions(int8 LeftRight, bool8 EnterMenuOption);
    void DrawControllerSetupScreen();
    void DrawContollerScreenExtraText(int StartingYPos);
    void DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen);
    void CheckCodesForControls(int WhereInputHasCameFrom);
    void RedefineScreenUserInput(bool8 *EnterMenuOption, bool8 *GoBackOneMenu);
    void SaveLoadFileError_SetUpErrorScreen();
    void CentreMousePointer();
    // real name unknown: named from what it does: MainWndProc's wait for the CD (PC only) (was sub_57C5E0)
    void DisplayNoCDScreen();
    void SetHelperText(int helper_type);
    void ResetHelperText();
    void DisplayHelperText(char *passedHelper);
    bool8 CheckHover(Int32 bleft, Int32 bright, Int32 btop, Int32 bbottom);
    void SaveStatsToFile();
    void DrawQuitGameScreen();
    // the copy at 52d1b0, which ControllerConfig.cpp's tests of m_field5c call; Android's menu is another and nothing
    // names it, so the name follows #3299's rule and needs no tag (#2977)
    // real name unknown: named from what it does: m_field5c is unnamed too (was sub_52D1B0)
    bool IsField5cSet() { return m_field5c ? true : false; }
};

extern CMenuManager FrontEndMenuManager;
// the ports' languages (Frontend_PC.cpp): the language screen lists every LANGUAGE whose GXT is in text\, and
// m_PrefsLanguage becomes the system's (a LANGUAGE) when its GXT is there, else English; InitialiseLanguage calls it
void InitialiseLanguages(int32 SystemLanguage);
// Frontend.cpp's
extern bool gbModelViewer;
