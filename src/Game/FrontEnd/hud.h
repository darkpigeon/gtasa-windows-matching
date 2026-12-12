// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CPed;
class CSprite2d;

// hud.cpp's: the help message box's width and PRINT_HELP_FOREVER_WITH_NUMBER's help message with a number in it (an
// invented name)
extern float textBoxWidth;
void SetHelpMessageWithNumber(char *pText, Int32 Number, bool bQuick, bool bPermanent);

// CHud::Sprites' indices, from the DWARF: an anonymous enum in the original's hud.h (line 53)
enum
{
    HUD_FIST,
    HUD_STANDARD_CROSSHAIR,
    HUD_ROCKET_CROSSHAIR,
    HUD_RADAR_DISC,
    HUD_AVIATION_RADAR,
    HUD_SKIP_TRIP,
    HUD_END,
};

// a sprite's texture and mask names (the DWARF's, hud.h:10)
typedef struct sFilename
{
    char *pBitmapFileName;
    char *pMaskFileName;
} sFilename;

typedef enum
{
    DS_WANTED,
    DS_ENERGY_LOST,
    DS_DISPLAY_SCORE,
    DS_WEAPON,
} DRAW_FADE_STATE;

// CHud::m_ItemToFlash's items: names Android's, which says they're ours, not the original's (the DWARF has none)
#define HUD_FLASH_ARMOUR 3
#define HUD_FLASH_HEALTH 4
#define HUD_FLASH_RADAR 8
#define HUD_FLASH_BREATH 10

// The player info's places and sizes (HUD_PLAYERINFO_*) are in Core/dma.h's shared helpers. The wanted stars:
// how many, and how long they flash after the level changes
#define HUD_NUM_WANTED_STARS 6  // real name unknown
#define HUD_WANTED_FLASH_TIME 2000  // real name unknown: the stars flash this long (ms) after the level changes

// the health bar flashes below this much health, and the breath bar stays this long (ms) after the breath is last used
#define HUD_HEALTH_FLASH_LEVEL 10  // real name unknown
#define HUD_BREATH_LINGER_TIME 500  // real name unknown
// the ammo counts shown at most; a count at the cap is infinite ammo and isn't shown
#define HUD_MAX_AMMO_SHOWN 9999  // real name unknown

// DrawFadeState's timings, in milliseconds: an item fades in over HUD_FADE_TIME, stays HUD_SHOW_TIME, and fades out from
// HUD_FADE_OUT_START (held at full alpha until it's below HUD_FADE_TIME). Real names unknown
#define HUD_FADE_TIME 1000.0f  // real name unknown
#define HUD_SHOW_TIME 10000.0f  // real name unknown
#define HUD_FADE_OUT_START 3000  // real name unknown
// the zone and vehicle names fade in and out over HUD_FADE_TIME too, and stay this long (ms) in between
#define HUD_NAME_SHOW_TIME 3000.0f  // real name unknown
// a restarted item's timer (DrawFadeState's, the help box's) starts here, in ms, not at 0
#define HUD_TIMER_RESTART 5  // real name unknown

// The rest of the HUD on the 640 x 448 screen. Real names unknown for all of them: Android's HUD is the touch
// widgets', which lay out on their own, and libGTASA's DWARF names none of these literals.
// a big message's row (m_BigMessage) holds this many characters; the help and subtitle messages hold
// MAX_MESSAGE_LENGTH (messages.h)
#define HUD_BIG_MESSAGE_LENGTH 128  // real name unknown
// the local text buffers the clock, money and mission timers are printed into, and the wanted star's
#define HUD_STRING_LENGTH 200  // real name unknown
#define HUD_WANTED_STRING_LENGTH 20  // real name unknown
// a weapon whose clip holds this many rounds or more has no real clip, so its ammo shows as one total; the
// flamethrower's ammo shows in tenths
#define HUD_NO_CLIP_SIZE 1000  // real name unknown
#define HUD_FLAMETHROWER_AMMO_SCALE 10  // real name unknown
// the ammo count's and the trip skip text's font scale
#define HUD_SMALL_TEXT_SCALE_X 0.3f  // real name unknown
#define HUD_SMALL_TEXT_SCALE_Y 0.7f  // real name unknown
// the weapon icon's left, as a part of the screen's width, to the left of HUD_PLAYERINFO_RIGHT_MARGIN
#define HUD_WEAPON_ICON_SCREEN_PART 0.17343046f  // real name unknown

// DrawVitalStats' window: its left (in pixels, unscaled), top (from the bottom), width and height, then the lines in it
#define HUD_STATS_X 40.0f  // real name unknown
#define HUD_STATS_Y 140.0f  // real name unknown
#define HUD_STATS_WIDTH 170.0f  // real name unknown
#define HUD_STATS_HEIGHT 127.0f  // real name unknown
#define HUD_STATS_WINDOW_ALPHA 190  // real name unknown
#define HUD_STATS_LINE_HEIGHT 15.0f  // real name unknown
#define HUD_STATS_TEXT_X 10.0f  // real name unknown
#define HUD_STATS_TEXT_SCALE_X 0.35f  // real name unknown
#define HUD_STATS_TEXT_SCALE_Y 0.9f  // real name unknown
#define HUD_STATS_BAR_X 90.0f  // real name unknown
#define HUD_STATS_BAR_Y_OFFSET 5.0f  // real name unknown
#define HUD_STATS_BAR_WIDTH 70.0f  // real name unknown
#define HUD_STATS_BAR_HEIGHT 10.0f  // real name unknown
// the day's name, right-aligned at the bottom
#define HUD_STATS_DAY_GAP 3.0f  // real name unknown
#define HUD_STATS_DAY_X 160.0f  // real name unknown
#define HUD_STATS_DAY_SCALE 0.7f  // real name unknown

// the trip skip icon, above the radar, and its size
#define HUD_TRIP_SKIP_X 54.0f  // real name unknown
#define HUD_TRIP_SKIP_ABOVE_RADAR 85.0f  // real name unknown
#define HUD_TRIP_SKIP_SIZE 64.0f  // real name unknown

// DrawRadar's frames: the aviation radar's square, inside the radar by this much; the altimeter left of the radar (its
// bar's and its thumb's edges, from RADAR_LEFT) and its scale's two ranges, in metres; the disc's border
#define HUD_AVIATION_RADAR_INSET 18.0f  // real name unknown
#define HUD_ALTIMETER_LEFT 20.0f  // real name unknown
#define HUD_ALTIMETER_RIGHT 10.0f  // real name unknown
#define HUD_ALTIMETER_THUMB_LEFT 25.0f  // real name unknown
#define HUD_ALTIMETER_THUMB_RIGHT 5.0f  // real name unknown: in pixels, unscaled
#define HUD_ALTIMETER_LOW_RANGE 200.0f  // real name unknown
#define HUD_ALTIMETER_HIGH_RANGE 950.0f  // real name unknown
#define HUD_RADAR_DISC_BORDER 4.0f  // real name unknown

// the zone name (printed up from the radar's bottom) and the vehicle name (at the radar's top), at the right
#define HUD_ZONE_NAME_SCALE_X 1.2f  // real name unknown
#define HUD_ZONE_NAME_SCALE_Y 1.9f  // real name unknown
#define HUD_ZONE_NAME_WRAP 180.0f  // real name unknown
#define HUD_VEHICLE_NAME_SCALE_Y 1.5f  // real name unknown

// DrawMissionTimers: the timer's top, the counters' spacing below it, the second player's shift down, the labels' x left
// of the numbers, a counter bar's size and offset, and how many frames a new timer or counter flashes
#define HUD_TIMER_Y 148.0f  // real name unknown
#define HUD_COUNTER_SPACING 20.0f  // real name unknown
#define HUD_TIMER_PLAYER2_SHIFT 72.0f  // real name unknown
#define HUD_TIMER_LABEL_X 90.0f  // real name unknown
#define HUD_COUNTER_BAR_WIDTH 61.0f  // real name unknown
#define HUD_COUNTER_BAR_HEIGHT 9.0f  // real name unknown
#define HUD_COUNTER_BAR_Y_OFFSET 6.0f  // real name unknown
#define HUD_COUNTER_FLASH_FRAMES 50  // real name unknown

// DrawHelpText's box: its place, its default width and offset (textBoxWidth and textBoxYOffset, which scripts change)
// and how much of the offset moves it, the wrap's margin inside it, the extra drop in a widescreen cutscene, its
// alpha, its fade time (ms, at twice the speed), how long it stays (its lines plus HUD_HELP_EXTRA_SECONDS seconds, or
// HUD_HELP_QUICK_TIME ms for a quick one) and its font scale
#define HUD_HELP_BOX_X 34.0f  // real name unknown
#define HUD_HELP_BOX_Y 28.0f  // real name unknown
#define HUD_HELP_BOX_WIDTH 200.0f  // real name unknown
#define HUD_HELP_BOX_Y_OFFSET 150.0f  // real name unknown
#define HUD_HELP_BOX_OFFSET_SCALE 0.6f  // real name unknown
#define HUD_HELP_BOX_MARGIN 4.0f  // real name unknown
#define HUD_HELP_WIDESCREEN_DROP 56  // real name unknown
#define HUD_HELP_ALPHA 200.0f  // real name unknown
#define HUD_HELP_FADE_TIME 600  // real name unknown
#define HUD_HELP_EXTRA_SECONDS 3  // real name unknown
#define HUD_HELP_QUICK_TIME 3000.0f  // real name unknown
#define HUD_HELP_SCALE_X 0.52f  // real name unknown
#define HUD_HELP_SCALE_Y 1.1f  // real name unknown
// the stat update's box: the gap after the stat's name, the wrap past it, the bar's top (with the offset) and size,
// and where the text goes after the bar
#define HUD_STAT_NAME_GAP 10.0f  // real name unknown
#define HUD_STAT_WRAP 75.0f  // real name unknown
#define HUD_STAT_BAR_Y 155.0f  // real name unknown
#define HUD_STAT_BAR_WIDTH 62.0f  // real name unknown
#define HUD_STAT_BAR_HEIGHT 12.0f  // real name unknown
#define HUD_STAT_TEXT_X 65.0f  // real name unknown

// DrawSubtitles: in a widescreen cutscene, centred in the screen less HUD_SUBTITLE_CUTSCENE_MARGIN at this height
// (from the bottom) and scale; otherwise between HUD_SUBTITLE_LEFT and HUD_SUBTITLE_RIGHT_MARGIN, padded, at
// HUD_SUBTITLE_Y, shrunk and moved right while the vital stats are shown
#define HUD_SUBTITLE_CUTSCENE_MARGIN 60.0f  // real name unknown
#define HUD_SUBTITLE_CUTSCENE_Y 80.0f  // real name unknown
#define HUD_SUBTITLE_CUTSCENE_SCALE_Y 1.2f  // real name unknown
#define HUD_SUBTITLE_SCALE_X 0.58f  // real name unknown
#define HUD_SUBTITLE_SCALE_Y 1.22f  // real name unknown
#define HUD_SUBTITLE_Y 105.0f  // real name unknown
#define HUD_SUBTITLE_LEFT 140.0f  // real name unknown
#define HUD_SUBTITLE_RIGHT_MARGIN 20.0f  // real name unknown
#define HUD_SUBTITLE_PADDING 8.0f  // real name unknown
#define HUD_SUBTITLE_VITAL_STATS_SCALE 0.8f  // real name unknown
#define HUD_SUBTITLE_VITAL_STATS_SHIFT 40.0f  // real name unknown

// The big messages. The mission complete message and the mission title start this far off the left edge and slide
// right at this speed (pixels per ms) until this far from the right edge, then stay this many frames; the complete
// message fades in and out at this rate (alpha per ms)
#define HUD_BIG_MESSAGE_START_X 60.0f  // real name unknown
#define HUD_BIG_MESSAGE_SPEED 0.3f  // real name unknown
#define HUD_BIG_MESSAGE_END_MARGIN 20  // real name unknown
#define HUD_BIG_MESSAGE_SHOW_FRAMES 120.0f  // real name unknown
#define HUD_COMPLETE_FADE_RATE 0.3f  // real name unknown
// the mission complete message: above the screen's middle, lower beside an odd-job message, higher on two lines; its
// scale (doubles, as the original writes them) and centring width
#define HUD_COMPLETE_Y 10.0f  // real name unknown
#define HUD_COMPLETE_LOWER 25.0f  // real name unknown
#define HUD_COMPLETE_HIGHER 15.0f  // real name unknown
#define HUD_COMPLETE_SCALE_X 1.3  // real name unknown
#define HUD_COMPLETE_SCALE_Y 1.8  // real name unknown
#define HUD_COMPLETE_CENTRE_SIZE 590.0f  // real name unknown
// wasted or busted: above the screen's middle, fading in at this rate (alpha per ms), at this scale
#define HUD_WASTED_Y 30.0f  // real name unknown
#define HUD_WASTED_FADE_RATE 0.4f  // real name unknown
#define HUD_WASTED_SCALE 2.1f  // real name unknown
// the mission title, at the bottom right
#define HUD_TITLE_SCALE_Y 1.3f  // real name unknown
#define HUD_TITLE_RIGHT_MARGIN 20.0f  // real name unknown
#define HUD_TITLE_Y 115.0f  // real name unknown
// the odd-job messages (BIG_MESSAGE_4 to 7): their scale and centring widths, and their heights
#define HUD_ODDJOB_SCALE_X 0.6f  // real name unknown
#define HUD_ODDJOB_SCALE_Y 1.35f  // real name unknown
#define HUD_ODDJOB_CENTRE_SIZE 500.0f  // real name unknown
#define HUD_ODDJOB_5_CENTRE_SIZE 350.0f  // real name unknown
#define HUD_ODDJOB_5_Y 140.0f  // real name unknown
#define HUD_ODDJOB_4_Y 155.0f  // real name unknown
#define HUD_ODDJOB_6_Y 217.0f  // real name unknown
#define HUD_ODDJOB_7_Y 60.0f  // real name unknown
#define HUD_ODDJOB_7_SCALE_Y 1.8f  // real name unknown
// BIG_MESSAGE_6 slides in from this far right, by at most HUD_ODDJOB_SLIDE_IN_STEP a frame, stays
// HUD_ODDJOB_STAY_TIME ms, slides out by at least HUD_ODDJOB_SLIDE_OUT_STEP a frame, then rests HUD_ODDJOB_REST_TIME ms
#define HUD_ODDJOB_SLIDE_OFFSET 380.0f  // real name unknown
#define HUD_ODDJOB_SLIDE_IN_STEP 40.0f  // real name unknown
#define HUD_ODDJOB_SLIDE_OUT_STEP 30.0f  // real name unknown
#define HUD_ODDJOB_STAY_TIME 1500  // real name unknown
#define HUD_ODDJOB_REST_TIME 5000.0f  // real name unknown
// the slide per time step (#4956): a sixth of the way in and a fifth of it out a frame keep 5/6 and 4/5 of the offset a
// frame at PC's 25 fps, per time step their square roots (a 25 fps frame being 2.0 of time step); the steps are half
// of a frame's
#define HUD_ODDJOB_SLIDE_IN_KEEP_PER_TIME_STEP 0.9128709f
#define HUD_ODDJOB_SLIDE_OUT_KEEP_PER_TIME_STEP 0.8944272f
#define HUD_ODDJOB_SLIDE_IN_STEP_PER_TIME_STEP 20.0f
#define HUD_ODDJOB_SLIDE_OUT_STEP_PER_TIME_STEP 15.0f

// DrawCrossHairs' sizes: the standard crosshair's (all four quarters), the camera's and the sniper rifle's scopes, and
// the rocket launcher's quarters, set this far out from the middle
#define HUD_CROSSHAIR_SIZE 64.0f  // real name unknown
#define HUD_CAMERA_SCOPE_WIDTH 256.0f  // real name unknown
#define HUD_CAMERA_SCOPE_HEIGHT 192.0f  // real name unknown
#define HUD_SNIPER_SCOPE_SIZE 210.0f  // real name unknown
#define HUD_ROCKET_CROSSHAIR_SIZE 24.0f  // real name unknown
#define HUD_ROCKET_CROSSHAIR_OFFSET 20.0f  // real name unknown

class CHud
{
public:
    // libGTASA's DWARF declares this (hud.h:200); no libGTASA unit defines it
    CHud();
    // m_ZoneState's values (the DWARF's anonymous enum in the class, hud.h:136), also m_VehicleState's and the
    // fading HUD items'
    enum
    {
        ZONE_OFF,
        ZONE_ON,
        ZONE_FADEIN,
        ZONE_FADEOUT,
        ZONE_FADEOUT_NEW_WAITING,
        ZONE_FORCE_ON,
    };

    static void Shutdown();
    static void ReInitialise();
    static void SetHelpMessage(const char *pString, bool bQuick, bool bPermanent, bool bBrief);
    static void GetRidOfAllHudMessages(bool8 bIgnoreMissionTitle);
    // the label's name, not Android's (PC only)
    static bool8 HelpMessageShown();
    static float GetYPosBasedOnHealth(uint8 player, float initial_pos, int8 adjuster);
    static void SetZoneName(char *pZoneName, bool8 forced);
    static void SetHelpMessageStatUpdate(bool8 bIncrement, UInt16 nStatID, float fValue, float fMaxValue);
    static void SetVehicleName(char *pVehName);
    static void SetMessage(char *pMessage);
    static void SetBigMessage(char *pMessage, UInt16 Row);
    static void ResetWastedText();
    // the labels' names, not Android's (PC only)
    static void PrintArmourForPlayer(Int32 player, Int32 x, Int32 y);
    static void PrintBreathForPlayer(Int32 player, Int32 x, Int32 y);
    static void PrintHealthForPlayer(Int32 player, Int32 x, Int32 y);
    static void DrawWeaponAmmo(CPed *pPed, Int32 x, Int32 y, float fAlpha);
    static void Initialise();
    static void Draw();
    static float DrawFadeState(DRAW_FADE_STATE flag, RwBool change);
    static void DrawAfterFade();
    static void DrawCrossHairs();
    static void DrawAreaName();
    static void DrawVehicleName();
    static void DrawMissionTimers();
    static void DrawVitalStats();
    static void DrawRadar();
    static void DrawHelpText();
    static void DrawScriptText(Bool8 bBeforeFade);
    static void DrawSubtitles();
    static void DrawSuccessFailedMessage();
    static void DrawBustedWastedMessage();
    static void DrawOddJobMessage(Bool8 bBeforeFade);
    static void DrawMissionTitle();
    static void DrawPlayerInfo();
    static void DrawWanted();
    static void DrawWeaponIcon(CPed *pPed, Int32 x, Int32 y, float fAlpha);

    static char *m_pZoneName;  // labelled ZoneToPrint
    static char *m_pLastZoneName;
    static char *m_ZoneToPrint;
    // 400 is MAX_MESSAGE_LENGTH and 7 NUM_BIG_MESSAGE_ROWS, both messages.h's, which this header doesn't include
    // (#4452)
    static char m_Message[400];
    static char m_BigMessage[7][HUD_BIG_MESSAGE_LENGTH];
    static Int32 m_ZoneNameTimer;
    static Int32 m_ZoneFadeTimer;
    static Int32 m_ZoneState;
    static bool8 bDrawingVitalStats;
    static bool m_Wants_To_Draw_Hud;
    static bool m_Wants_To_Draw_3dMarkers;
    static Int16 m_ItemToFlash;
    static char *m_pVehicleName;
    static char *m_pLastVehicleName;
    static Int32 m_VehicleNameTimer;
    static Int32 m_VehicleFadeTimer;
    static Int32 m_VehicleState;
    static char *m_pVehicleNameToPrint;
    static Int32 m_LastTimeEnergyLost;
    static Int32 m_EnergyLostTimer;
    static Int32 m_EnergyLostFadeTimer;
    static Int32 m_EnergyLostState;
    static Int32 m_LastDisplayScore;
    static Int32 m_DisplayScoreTimer;
    static Int32 m_DisplayScoreFadeTimer;
    static Int32 m_DisplayScoreState;
    static Int32 m_LastWanted;
    static Int32 m_WantedTimer;
    static Int32 m_WantedFadeTimer;
    static Int32 m_WantedState;
    static Int32 m_LastWeapon;
    static Int32 m_WeaponTimer;
    static Int32 m_WeaponFadeTimer;
    static Int32 m_WeaponState;
    static Int32 m_ClockState;  // labelled EnableClock
    static UInt32 m_LastBreathTime;
    static CSprite2d Sprites[HUD_END];
    static bool8 bScriptDontDisplayRadar;
    static bool8 bScriptForceDisplayWithCounters;
    static bool8 bScriptDontDisplayVehicleName;
    static bool8 bScriptDontDisplayAreaName;

    // PC's help messages, which Android draws with a widget: the names are the labels'
    // MAX_MESSAGE_LENGTH (messages.h) each (#4452)
    static char m_HelpMessage[400];
    static char m_LastHelpMessage[400];
    static char m_HelpMessageToPrint[400];
    static Int32 m_HelpMessageState;
    static Int32 m_HelpMessageTimer;
    static Int32 m_HelpMessageQuick;
};
