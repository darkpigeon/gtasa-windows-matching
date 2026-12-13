// FAKEMATCH (#4979): PedIntelligence.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Peds/PedIntelligence.h"
// Pad.h ahead of Frontend.h, against Android's order: with Frontend.h first, GETTIMEINMILLISECONDS's body (Frontend.h)
// sits below the precompiled CTimer::GetCurrentTimeInPauseMode in the file's own IL, so it waits to the end of the unit
// (docs/symptoms/2026-11-25-1428-*), and so do DrawContollerScreenExtraText and DisplayHelperText, which inline it. The
// original has both in place (57d8d0, 57e240). Pad.h, which the file uses (CPad), is read there for its IL: its CPad
// bodies ahead of Frontend.h are enough (#3751 fea). Which header gave the original's unit that IL isn't known
#include "../Core/Pad.h"
#include "Frontend.h"
#include "Menus.h"
// the settings file's version (6), a const with no name. Defined before Camera.h, as the original's .rdata has it right
// before Camera.h's MAX_HORIZ_MOUSE_ACCEL, which comes before handlingMgr.h's constants (AudioEngine.h brings that): any
// other order leaves padding after the last of them before ControllerActionsAvailableOnFoot, and the data check of
// 84ee60 or 84eea0 (#383) fails
// real name unknown: named from its use: the first thing CMenuManager::SaveSettings writes (was unk_865588)
const int32 SETTINGS_FILE_VERSION = 6;
#include "../Core/Camera.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/RadioStations.h"  // LoadSettings's check of the radio station
#include "../Core/controllerconfig.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Renderer/font.h"
#include "hud_colour.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/sprite2d.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include "../win/win.h"
#include "../win/osw.h"
#include "../Core/Renderer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>

static bool8 GetFxaaSetting();  // the port's FXAA setting, for the Antialiasing setting (below)

#include "../Core/Main.h"

// The numbers left bare in this file (#4452) are the PC menus' layout: places and sizes on the DEFAULT_HUD_WIDTH x
// DEFAULT_HUD_HEIGHT screen that StretchX/StretchY scale (the redefine screen's box, titles and back button, its mouse
// areas), font scales, CRGBA components and full alpha, each used once or twice; Android's Frontend_PC.cpp writes
// them as literals too, so no name is known for them. Frontend.h names the ones the screens share (REDEFINE_*,
// HELPER_*, MENU_*). The GTA_FIXES and GTA_PORT blocks' numbers (frame limits, antialiasing levels, registry types)
// are explained where they are.



// the actions the redefine screens list, in order (CONT_*: rows of the controls list)
static const int ControllerActionsAvailableOnFoot[NUM_REDEFINE_FOOT_ACTIONS] = {CONT_FIRE,
                                                         CONT_NEXT_WEP,
                                                         CONT_PREV_WEP,
                                                         CONT_GROUP_CONTROL_FWD,
                                                         CONT_GROUP_CONTROL_BWD,
                                                         CONT_CONVERSATION_NO,
                                                         CONT_CONVERSATION_YES,
                                                         CONT_FORWARD,
                                                         CONT_BACKWARD,
                                                         CONT_LEFT,
                                                         CONT_RIGHT,
                                                         CONT_ZOOM_IN,
                                                         CONT_ZOOM_OUT,
                                                         CONT_VEHICLE_ENTER_EXIT,
                                                         CONT_CAMERA,
                                                         CONT_JUMPING,
                                                         CONT_SPRINT,
                                                         CONT_TARGET,
                                                         CONT_DUCK,
                                                         CONT_ANSWER_PHONE,
                                                         CONT_WALK,
                                                         CONT_LOOKBEHIND,
                                                         CONT_LOOKLEFT,
                                                         CONT_LOOKRIGHT,
                                                         CONT_1RST_PERSON_LOOK_UP,
                                                         CONT_1RST_PERSON_LOOK_DN,
                                                         CONT_CAM_CENTRE,
                                                         CONT_FIRE_ALT};

static const int ControllerActionsAvailableInCar[NUM_REDEFINE_CAR_ACTIONS] = {CONT_FIRE,
                                                        CONT_FIRE_ALT,
                                                        CONT_FORWARD,
                                                        CONT_BACKWARD,
                                                        CONT_LEFT,
                                                        CONT_RIGHT,
                                                        CONT_UP,
                                                        CONT_DOWN,
                                                        CONT_VEHICLE_ENTER_EXIT,
                                                        CONT_CONVERSATION_YES,
                                                        CONT_CHANGE_RADIO_STATION_UP,
                                                        CONT_CHANGE_RADIO_STATION_DN,
                                                        CONT_RADIO_TRACK_SKIP,
                                                        CONT_HORN,
                                                        CONT_SUBMISSIONS,
                                                        CONT_CAMERA,
                                                        CONT_HANDBRAKE,
                                                        CONT_LOOKBEHIND,
                                                        CONT_MOUSELOOK,
                                                        CONT_LOOKLEFT,
                                                        CONT_LOOKRIGHT,
                                                        CONT_TURRETLEFT,
                                                        CONT_TURRETRIGHT,
                                                        CONT_TURRETUP,
                                                        CONT_TURRETDOWN};

// PcSaveHelper's error codes come in groups, each with its own error screen
void CMenuManager::SaveLoadFileError_SetUpErrorScreen()
{
    switch (PcSaveHelper.GetErrorCode())
    {
    case DELETE_NOT_SUCCESS_OPEN_ERR:
    case DELETE_NOT_SUCCESS_WRITE_ERR:
    case DELETE_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORDELETING);
        break;
    case SAVE_NOT_SUCCESS_OPEN_ERR:
    case SAVE_NOT_SUCCESS_WRITE_ERR:
    case SAVE_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORSAVE_PC);
        break;
    case LOAD_NOT_SUCCESS_OPEN_ERR:
    case LOAD_NOT_SUCCESS_READ_ERR:
    case LOAD_NOT_SUCCESS_CLOSE_ERR:
        SwitchToNewScreen(SCR_ERRORLOAD_PC);
        break;
    case LOAD_NOT_SUCCESS_FILE_CORRUPT:
        SwitchToNewScreen(SCR_ERROR_LOAD_CORRUPT);
        break;
    }
}

bool8 CMenuManager::CheckHover(Int32 bleft, Int32 bright, Int32 btop, Int32 bbottom)
{
    if (MousePosX > bleft && MousePosX < bright && MousePosY > btop && MousePosY < bbottom)
        return true;

    return false;
}

void CMenuManager::CentreMousePointer()
{
    RwV2d CenterOfScreen;

    CenterOfScreen.x = RsGlobal.screenWidth * 0.5f;
    CenterOfScreen.y = RsGlobal.screenHeight * 0.5f;

    if (CenterOfScreen.x != 0.0f && CenterOfScreen.y != 0.0f)
    {
        POINT Point;

        Point.x = RsGlobal.screenWidth / 2;
        Point.y = RsGlobal.screenHeight / 2;
        ClientToScreen((HWND)PSGLOBAL(m_field0), &Point);
        SetCursorPos(Point.x, Point.y);

        // the original's own second POINT: it converts the halves from slots of their own (written straight into
        // lastMousePos is 35 bytes off, through Point 8). The DWARF can't say: Android's build has no body here
        POINT HalfScreen;
        HalfScreen.x = RsGlobal.screenWidth / 2;
        HalfScreen.y = RsGlobal.screenHeight / 2;
        PSGLOBAL(lastMousePos).x = HalfScreen.x;
        PSGLOBAL(lastMousePos).y = HalfScreen.y;
    }
}

// PC only: MainWndProc calls it on FrontEndMenuManager while it waits for the CD, until Esc quits the game
void CMenuManager::DisplayNoCDScreen()
{
    DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);

    if (!RsGlobal.quit)
    {
        MessageLoop();
        CPad::UpdatePads();
        MessageScreen("NO_PCCD", true, false);
        RenderFontBuffer();
        DoRWStuffEndOfFrame();

        if (CPad::GetPad(0)->GetEscapeJustDown())
        {
            ExitToOS = true;
            RsEventHandler(rsQUITAPP, NULL);
        }
    }
}

void CMenuManager::SaveSettings()
{
    // (fix) nothing written when the user's folder isn't there: PC wrote gta_sa.set into the current folder, the game's
    // (CFileMgr::SetDirMyDocuments)
    s_native fid = CFileMgr::SetDirMyDocuments() ? CFileMgr::OpenFile("gta_sa.set", "w+b") : 0;

    // three bytes spread through the file, which LoadSettings checks
    uint8 Check1 = SETTINGS_CHECK1;
    uint8 Check2 = SETTINGS_CHECK2;
    uint8 Check3 = SETTINGS_CHECK3;

    if (fid)
    {
        CFileMgr::Write(fid, (char *)&SETTINGS_FILE_VERSION, sizeof(SETTINGS_FILE_VERSION));
        ControlsManager.SaveSettings(fid);
        CFileMgr::Write(fid, (char *)&CCamera::m_fMouseAccelHorzntl, sizeof(CCamera::m_fMouseAccelHorzntl));
        CFileMgr::Write(fid, (char *)&MousePointerStateHelper.m_bUpAndDownInverted,
                       sizeof(MousePointerStateHelper.m_bUpAndDownInverted));
        CFileMgr::Write(fid, (char *)&CVehicle::m_bEnableMouseSteering, sizeof(CVehicle::m_bEnableMouseSteering));
        CFileMgr::Write(fid, (char *)&CVehicle::m_bEnableMouseFlying, sizeof(CVehicle::m_bEnableMouseFlying));
        CFileMgr::Write(fid, (char *)&m_PrefsSfxVolume, sizeof(m_PrefsSfxVolume));
        CFileMgr::Write(fid, (char *)&m_PrefsMusicVolume, sizeof(m_PrefsMusicVolume));
        CFileMgr::Write(fid, (char *)&m_PrefsRadioStation, sizeof(m_PrefsRadioStation));
        CFileMgr::Write(fid, (char *)&m_PrefsAutoRetune, sizeof(m_PrefsAutoRetune));
        CFileMgr::Write(fid, (char *)&m_PrefsUseBass, sizeof(m_PrefsUseBass));
        CFileMgr::Write(fid, (char *)&m_field3c, sizeof(m_field3c));
        CFileMgr::Write(fid, (char *)&m_PrefsMipMap, sizeof(m_PrefsMipMap));
        CFileMgr::Write(fid, (char *)&m_PrefsAutoMediaScan, sizeof(m_PrefsAutoMediaScan));
        {
            // FXAA's level is the port's: gta_sa.set has the level beneath it, as PC's exe reads it
            RwInt32 antiAliasing = m_PrefsAntiAliasing == ANTIALIASING_FXAA_LEVEL ? 1 : m_PrefsAntiAliasing;
            CFileMgr::Write(fid, (char *)&antiAliasing, sizeof(antiAliasing));
        }

        int32 FxQuality = g_fx.GetFxQuality();

        CFileMgr::Write(fid, (char *)&FxQuality, sizeof(FxQuality));
        CFileMgr::Write(fid, (char *)&Check1, sizeof(Check1));
        CFileMgr::Write(fid, (char *)&m_PrefsLOD, sizeof(m_PrefsLOD));
        CFileMgr::Write(fid, (char *)&m_PrefsShowSubtitles, sizeof(m_PrefsShowSubtitles));
        // PC's Widescreen row: kept in the file, as PC's format has it, and ignored (#5554: widescreen is always on)
        CFileMgr::Write(fid, (char *)&m_PrefsUseWideScreen, sizeof(m_PrefsUseWideScreen));
        CFileMgr::Write(fid, (char *)&m_PrefsFrameLimiter, sizeof(m_PrefsFrameLimiter));
        CFileMgr::Write(fid, (char *)&m_PrefsResolution, sizeof(m_PrefsResolution));
        CFileMgr::Write(fid, (char *)&m_ControlMethod, sizeof(m_ControlMethod));
        CFileMgr::Write(fid, (char *)&m_PrefsLanguage, sizeof(m_PrefsLanguage));
        CFileMgr::Write(fid, (char *)&m_PrefsDisplayHud, sizeof(m_PrefsDisplayHud));
        CFileMgr::Write(fid, (char *)&m_field24, sizeof(m_field24));
        CFileMgr::Write(fid, (char *)&m_PrefsPlayMode, sizeof(m_PrefsPlayMode));
        CFileMgr::Write(fid, (char *)&m_PrefsSavePhotosToGallery, sizeof(m_PrefsSavePhotosToGallery));
        CFileMgr::Write(fid, (char *)&Check2, sizeof(Check2));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyLeftXInvert, sizeof(m_PrefsJoyLeftXInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyLeftYInvert, sizeof(m_PrefsJoyLeftYInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyRightXInvert, sizeof(m_PrefsJoyRightXInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyRightYInvert, sizeof(m_PrefsJoyRightYInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyLeftAxisInvert, sizeof(m_PrefsJoyLeftAxisInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsJoyRightAxisInvert, sizeof(m_PrefsJoyRightAxisInvert));
        CFileMgr::Write(fid, (char *)&m_PrefsShowLegend, sizeof(m_PrefsShowLegend));
        CFileMgr::Write(fid, (char *)&m_PrefsLastUserTrackID, sizeof(m_PrefsLastUserTrackID));

        int32 SubSystem = RwEngineGetCurrentSubSystem();

        CFileMgr::Write(fid, (char *)&SubSystem, sizeof(SubSystem));
        CFileMgr::Write(fid, (char *)&Check3, sizeof(Check3));
        CFileMgr::CloseFile(fid);
    }

    CFileMgr::SetDir("");
}

// LoadSettings's (a fix of PC's own, #4427): whether a bool read from gta_sa.set holds 0 or 1, as a bool PC wrote does.
// The byte is looked at as a byte: another value in a bool is undefined, and the ports' compilers flip one with an
// exclusive or, so a 2 stayed on whatever the menu did (2, 3, 2...)
static bool IsSavedBool(const bool *pValue)
{
    uint8 Byte;
    memcpy(&Byte, pValue, sizeof(Byte));
    return Byte <= 1;
}

// LoadSettings's (a fix of PC's own, #4427): a float PC wrote is a number (not NaN or an infinity)
static bool IsSavedNumber(float Value)
{
    return Value - Value == 0.0f;
}

// Controller Setup's Vibration row (#5638, below SetVerticalSync): PC's m_PrefsUseVibration, kept in the registry
bool8 GetVibration();
static void SetVibration(bool8 on);

void CMenuManager::LoadSettings()
{
    char FileHeader[50];  // a buffer with room to spare (only 29 bytes are read into it)
    int32 Version;
    int32 FxQuality;
    uint8 Check1;
    uint8 Check2;
    uint8 Check3;

    // the pad's vibration (#5638): PC's m_PrefsUseVibration, which gta_sa.set doesn't keep, from the registry
    m_PrefsUseVibration = GetVibration();

    CFileMgr::SetDirMyDocuments();

    s_native fid = CFileMgr::OpenFile("gta_sa.set", "rb");

    if (fid)
    {
        int32 PreviousLanguage = m_PrefsLanguage;
        bool bLoaded = false;

        MousePointerStateHelper.m_bUpAndDownInverted = true;
        Version = 0;

        // 29 bytes, as the original reads them: more than the strncmp below looks at (TopLineEmptyFile's 26)
        CFileMgr::Read(fid, FileHeader, 29);

        if (strncmp(FileHeader, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) != 0)
        {
            CFileMgr::Seek(fid, 0, 0);
            CFileMgr::Read(fid, (char *)&Version, sizeof(Version));

            if (Version >= SETTINGS_FILE_VERSION && ControlsManager.LoadSettings(fid))
            {
                CFileMgr::Read(fid, (char *)&CCamera::m_fMouseAccelHorzntl, sizeof(CCamera::m_fMouseAccelHorzntl));
                CFileMgr::Read(fid, (char *)&MousePointerStateHelper.m_bUpAndDownInverted,
                               sizeof(MousePointerStateHelper.m_bUpAndDownInverted));
                CFileMgr::Read(fid, (char *)&CVehicle::m_bEnableMouseSteering,
                               sizeof(CVehicle::m_bEnableMouseSteering));
                CFileMgr::Read(fid, (char *)&CVehicle::m_bEnableMouseFlying, sizeof(CVehicle::m_bEnableMouseFlying));
                CFileMgr::Read(fid, (char *)&m_PrefsSfxVolume, sizeof(m_PrefsSfxVolume));
                CFileMgr::Read(fid, (char *)&m_PrefsMusicVolume, sizeof(m_PrefsMusicVolume));
                CFileMgr::Read(fid, (char *)&m_PrefsRadioStation, sizeof(m_PrefsRadioStation));
                CFileMgr::Read(fid, (char *)&m_PrefsAutoRetune, sizeof(m_PrefsAutoRetune));
                CFileMgr::Read(fid, (char *)&m_PrefsUseBass, sizeof(m_PrefsUseBass));
                CFileMgr::Read(fid, (char *)&m_field3c, sizeof(m_field3c));
                CFileMgr::Read(fid, (char *)&m_PrefsMipMap, sizeof(m_PrefsMipMap));
                CFileMgr::Read(fid, (char *)&m_PrefsAutoMediaScan, sizeof(m_PrefsAutoMediaScan));
                CFileMgr::Read(fid, (char *)&m_PrefsAntiAliasingDisp, sizeof(m_PrefsAntiAliasingDisp));
                CFileMgr::Read(fid, (char *)&FxQuality, sizeof(FxQuality));
                CFileMgr::Read(fid, (char *)&Check1, sizeof(Check1));
                CFileMgr::Read(fid, (char *)&m_PrefsLOD, sizeof(m_PrefsLOD));
                CFileMgr::Read(fid, (char *)&m_PrefsShowSubtitles, sizeof(m_PrefsShowSubtitles));
                CFileMgr::Read(fid, (char *)&m_PrefsUseWideScreen, sizeof(m_PrefsUseWideScreen));
                CFileMgr::Read(fid, (char *)&m_PrefsFrameLimiter, sizeof(m_PrefsFrameLimiter));
                CFileMgr::Read(fid, (char *)&m_PrefsResolutionDisp, sizeof(m_PrefsResolutionDisp));
                CFileMgr::Read(fid, (char *)&m_ControlMethod, sizeof(m_ControlMethod));
                CFileMgr::Read(fid, (char *)&m_PrefsLanguage, sizeof(m_PrefsLanguage));
                CFileMgr::Read(fid, (char *)&m_PrefsDisplayHud, sizeof(m_PrefsDisplayHud));
                CFileMgr::Read(fid, (char *)&m_field24, sizeof(m_field24));
                CFileMgr::Read(fid, (char *)&m_PrefsPlayMode, sizeof(m_PrefsPlayMode));
                CFileMgr::Read(fid, (char *)&m_PrefsSavePhotosToGallery, sizeof(m_PrefsSavePhotosToGallery));
                CFileMgr::Read(fid, (char *)&Check2, sizeof(Check2));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyLeftXInvert, sizeof(m_PrefsJoyLeftXInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyLeftYInvert, sizeof(m_PrefsJoyLeftYInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyRightXInvert, sizeof(m_PrefsJoyRightXInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyRightYInvert, sizeof(m_PrefsJoyRightYInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyLeftAxisInvert, sizeof(m_PrefsJoyLeftAxisInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsJoyRightAxisInvert, sizeof(m_PrefsJoyRightAxisInvert));
                CFileMgr::Read(fid, (char *)&m_PrefsShowLegend, sizeof(m_PrefsShowLegend));
                CFileMgr::Read(fid, (char *)&m_PrefsLastUserTrackID, sizeof(m_PrefsLastUserTrackID));
                CFileMgr::Read(fid, (char *)&m_PrefsSubSystem, sizeof(m_PrefsSubSystem));
                CFileMgr::Read(fid, (char *)&Check3, sizeof(Check3));

                // A fix of PC's own bug (#4427): PC took the values as the file had them once its three check bytes
                // were right. A damaged gta_sa.set (or one changed by another tool) with a radio station past the
                // stations overran the radio's tables (entering Audio Setup starts it; a station of 101-127 also ran
                // its name's key past its buffer), an FX quality past the four left the menu unable to change it, a
                // bool that wasn't 0 or 1 couldn't be turned off, and a NaN sensitivity or draw distance went into
                // the camera and the renderer. A file with a value PC can't have written is taken as damaged, as one
                // with a wrong check byte is: PC's defaults
                bool bValuesSaved =
                    m_PrefsRadioStation >= RS_POLICE_BAND && m_PrefsRadioStation <= RS_OFF &&
                    FxQuality >= FX_QUALITY_LOW && FxQuality <= FX_QUALITY_VERY_HIGH &&
                    IsSavedNumber(CCamera::m_fMouseAccelHorzntl) && IsSavedNumber(m_PrefsLOD) &&
                    IsSavedBool(&MousePointerStateHelper.m_bUpAndDownInverted) &&
                    IsSavedBool(&CVehicle::m_bEnableMouseSteering) && IsSavedBool(&CVehicle::m_bEnableMouseFlying) &&
                    IsSavedBool(&m_PrefsMipMap) && IsSavedBool(&m_PrefsAutoMediaScan) &&
                    IsSavedBool(&m_PrefsSavePhotosToGallery) && IsSavedBool(&m_PrefsJoyLeftXInvert) &&
                    IsSavedBool(&m_PrefsJoyLeftYInvert) && IsSavedBool(&m_PrefsJoyRightXInvert) &&
                    IsSavedBool(&m_PrefsJoyRightYInvert) && IsSavedBool(&m_PrefsJoyLeftAxisInvert) &&
                    IsSavedBool(&m_PrefsJoyRightAxisInvert);

                if (Check1 == SETTINGS_CHECK1 && Check2 == SETTINGS_CHECK2 && Check3 == SETTINGS_CHECK3 &&
                    bValuesSaved)
                {
#if defined(PLATFORM_PSP)
                    m_ControlMethod = CONTROL_METHOD_JOYPAD;  // (the PSP's pad, whatever the file says)
#endif
                    CCamera::m_bUseMouse3rdPerson = m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD;
                    CRenderer::SetLodDistanceScale(m_PrefsLOD);
                    g_fx.SetFxQuality((FxQuality_e)FxQuality);
                    gamma.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                    m_PrefsAntiAliasing = m_PrefsAntiAliasingDisp;
                    // no antialiasing with the port's FXAA setting on is the menu's FXAA
                    if (m_PrefsAntiAliasing <= 1 && GetFxaaSetting())
                        m_PrefsAntiAliasing = m_PrefsAntiAliasingDisp = ANTIALIASING_FXAA_LEVEL;
                    m_field1ade = true;
                    AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
                    AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
                    AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
                    AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
                    AudioEngine.RetuneRadio(m_PrefsRadioStation);

                    if (m_PrefsLanguage != PreviousLanguage)
                    {
                        LoadedLanguage = true;
                        TheText.Load(false);
                        bFrontEnd_ReloadObrTxtGxt = true;
                        InitialiseChangedLanguageSettings(false);
                        OutputDebugString("The previously saved language is now in use");
                    }
                    else
                        LoadedLanguage = false;

                    bLoaded = true;
                }
            }
        }

        if (!bLoaded)
        {
            SetDefaultPreferences(SCR_AUDIO);
            SetDefaultPreferences(SCR_DISPLAY);
            SetDefaultPreferences(SCR_DISPLAY_ADVANCED);
            SetDefaultPreferences(SCR_CONTROLLER_CONFIG_PC);
            m_PrefsSubSystem = 0;
            m_PrefsLanguage = PreviousLanguage;
            m_PrefsRadioStation = 1;
        }

        CFileMgr::CloseFile(fid);
    }

    CFileMgr::SetDir("");
}

void CMenuManager::SetHelperText(int helper_type)
{
    CurrentHelperMessage = helper_type;
    DefaultsFadeCounter = HELPER_FADE_START;
}

void CMenuManager::ResetHelperText()
{
    CurrentHelperMessage = HELPER_NONE;
    DefaultsFadeCounter = HELPER_FADE_START;
}

// The frame limit (#4932, GTA_FIXES; the user's choice, 2026-12-03): Display Setup's "Frame Limiter" cycles through
// these, 0 uncapped. gta_sa.set keeps PC's on/off byte, m_PrefsFrameLimiter: on is 30 (PC's RsGlobal.maxFPS, what
// PC's limiter gives), off any other; the other limits are kept beside the settings PC keeps in the registry
// ("FrameLimit": the Windows builds' registry, the ports' settings.ini). A .set PC saved with the limiter on gives
// 30, with it off the registry's limit (uncapped if none)
static const int32 FrameLimits[] = {25, 30, 60, 90, 120, 140, 300, 0};
static int32 ChosenFrameLimit = -1;  // the registry's, read once

bool ReadRegistryNumber(const char *name, int32 *value);  // osw.cpp's (osw_linux.cpp's): a REG_SZ or a REG_DWORD
LONG WriteRegistryString(const char *name, const char *value);

int32 GetFrameLimit()
{
    if (ChosenFrameLimit < 0)
        ReadRegistryNumber("FrameLimit", &ChosenFrameLimit);  // 0 (uncapped) if there's none
    if (FrontEndMenuManager.m_PrefsFrameLimiter)
        return 30;
    for (int32 i = 0; i < (int32)(sizeof(FrameLimits) / sizeof(FrameLimits[0])); i++)
    {
        if (FrameLimits[i] == ChosenFrameLimit && ChosenFrameLimit != 30)
            return ChosenFrameLimit;
    }
    return 0;
}

// the next limit (step 1) or the one before (-1), wrapping
static void ChangeFrameLimit(int32 step)
{
    const int32 count = (int32)(sizeof(FrameLimits) / sizeof(FrameLimits[0]));
    int32 limit = GetFrameLimit();
    int32 index = 0;
    for (int32 i = 0; i < count; i++)
    {
        if (FrameLimits[i] == limit)
            index = i;
    }
    index = (index + step + count) % count;
    ChosenFrameLimit = FrameLimits[index];
    FrontEndMenuManager.m_PrefsFrameLimiter = ChosenFrameLimit == 30;
    char value[16];
    sprintf(value, "%d", (int)ChosenFrameLimit);
    WriteRegistryString("FrameLimit", value);
}

// Display Setup's "Vertical Sync" row (the user's request, 2026-12-10; in PC's Widescreen row's place, #5554): on, the
// flip in play waits for the refresh or presents through a mailbox, never tearing (#5322); off, it doesn't wait and
// may tear, for the least latency (osw.cpp's and osw_linux.cpp's PlayFlipFlags read it at every flip, so a change
// shows at the next frame). Kept as #5486 kept it, beside the frame limit in the registry (the ports' settings.ini):
// "AllowTearing", 1 for off, anything else or none for on (the default), a REG_DWORD or a string. A registry without
// it gets "0" written, so the choice is there to find. gta_sa.set keeps PC's layout: the Widescreen byte stays ignored
static int8 ChosenVerticalSync = -1;  // the registry's, read once

bool8 GetVerticalSync()
{
    if (ChosenVerticalSync < 0)
    {
        int32 value;
        if (!ReadRegistryNumber("AllowTearing", &value))
            WriteRegistryString("AllowTearing", "0");
        ChosenVerticalSync = value == 1 ? 0 : 1;
    }
    return ChosenVerticalSync != 0;
}

// the row's toggle, and Display Setup's Restore Defaults (on; not in SetDefaultPreferences, which the menu's
// constructor calls before settings.ini is there)
static void SetVerticalSync(bool8 on)
{
    ChosenVerticalSync = on ? 1 : 0;
    WriteRegistryString("AllowTearing", on ? "0" : "1");
}

// Controller Setup's "Vibration" row (#5638; the user's choice, 2026-12-11): whether the pad shakes (win/PadDevices.cpp
// plays CPad's shake on its motors). It's PC's own switch, CMenuManager's m_PrefsUseVibration, which CPad's StartShake,
// StartShake_Distance and StartShake_Train test before they set a shake: PC sets it on in the constructor and never
// changes it, with no menu row (the PlayStation 2's controller menu had one, whose text, FEC_VIB, PC's GXT keeps) and
// no byte in gta_sa.set. gta_sa.set keeps PC's layout, so the choice is kept as Vertical Sync's is, in the registry
// (the ports' settings.ini): "Vibration", 0 for off, anything else or none for on (the default). A registry without it
// gets "1" written, so the choice is there to find. LoadSettings puts it in m_PrefsUseVibration at the start
static int8 ChosenVibration = -1;  // the registry's, read once

bool8 GetVibration()
{
    if (ChosenVibration < 0)
    {
        int32 value = 1;
        if (!ReadRegistryNumber("Vibration", &value))
        {
            WriteRegistryString("Vibration", "1");
            value = 1;
        }
        ChosenVibration = value == 0 ? 0 : 1;
    }
    return ChosenVibration != 0;
}

// the row's toggle, and Controller Setup's Restore Defaults (on, as PC's constructor sets it)
static void SetVibration(bool8 on)
{
    ChosenVibration = on ? 1 : 0;
    FrontEndMenuManager.m_PrefsUseVibration = on;
    WriteRegistryString("Vibration", on ? "1" : "0");
}

// Frame Pacing (#5588; not PC's, and no menu row): with it on, where the renderer can tell when a frame is on screen
// (Vulkan's VK_KHR_present_wait), a frame that waits for the refresh starts only once the one before it is shown
// (osw.cpp's and osw_linux.cpp's WaitForFrameLimit), so frames don't queue up ahead of the display. Kept in the
// registry (the ports' settings.ini) as "FramePacing", 1 on, anything else or none off (the default); a registry
// without it gets "0" written, so the choice is there to find. $GTASA_PORT_FRAME_PACING's 0 or 1 overrides it (a
// test's). Read once
bool8 GetFramePacing()
{
    static int8 chosen = -1;
    if (chosen < 0)
    {
        int32 value;
        if (!ReadRegistryNumber("FramePacing", &value))
        {
            WriteRegistryString("FramePacing", "0");
            value = 0;
        }
        chosen = value == 1 ? 1 : 0;
        const char *test = getenv("GTASA_PORT_FRAME_PACING");
        if (test && *test)
            chosen = atoi(test) != 0 ? 1 : 0;
    }
    return chosen != 0;
}

// Display Setup > Advanced's "Smooth Gradients" row (#5614, the user's choice, 2026-12-10): not PC's. On, the renderers
// keep the frame in 16 bits a channel until the swap (the back buffer, its resolve and the camera textures the post
// effects draw through, as unorm: they clamp as PC's 8-bit ones do) and dither the swap's 8-bit output by up to one
// level, which smooths the bands PC's colour filter (CPostEffects::ColourFilter's gain of 1.5 to 2.1 on an 8-bit frame)
// and the brightness ramp leave in gradients. On is the default (the user's choice, 2026-12-10); off is PC's 8-bit
// frame, unchanged. The renderers read it at every swap (the ports' rwmbr_os.cpp, the D3D9 driver's d3d9device.c), so a
// change shows at the next frame. Kept in the registry (the ports' settings.ini) as "SmoothGradients", 0 off, anything
// else or none on, a REG_DWORD or a string; a registry without it gets "1" written, so the choice is there to find
static int8 ChosenSmoothGradients = -1;  // the registry's, read once

bool8 GetSmoothGradients()
{
    if (ChosenSmoothGradients < 0)
    {
        int32 value;
        ChosenSmoothGradients = 1;
        if (!ReadRegistryNumber("SmoothGradients", &value))
            WriteRegistryString("SmoothGradients", "1");
        else if (value == 0)
            ChosenSmoothGradients = 0;
    }
    return ChosenSmoothGradients != 0;
}

// for the renderers, in C (RenderWare's D3D9 driver): Smooth Gradients' row, or $GTASA_PORT_SMOOTH_GRADIENTS's 0 or 1
// (a test's, as $GTASA_PORT_FXAA is), which the menu doesn't show
extern "C" int PortSmoothGradients(void)
{
    const char *test = getenv("GTASA_PORT_SMOOTH_GRADIENTS");
    if (test && *test)
        return atoi(test) != 0;
    return GetSmoothGradients() != 0;
}

// the row's toggle, and Display Setup's Restore Defaults (on)
static void SetSmoothGradients(bool8 on)
{
    ChosenSmoothGradients = on ? 1 : 0;
    WriteRegistryString("SmoothGradients", on ? "1" : "0");
}

// Display Setup > Advanced's "Discord Presence" row (#5599; port/linux/platform/discord_presence.cpp, which keeps
// it in the registry, the ports' settings.ini, as DiscordPresence)
bool8 GetDiscordPresence();
void SetDiscordPresence(bool8 on);

// The Antialiasing setting's levels (docs/linux-port.md#antialiasing, GTA_PORT): PC's, 1 (none) to
// ANTIALIASING_MAX_LEVEL samples as far as the device has them, shown as PC shows them (OFF, "1" to "3"); then the
// port's 8 and 16 samples where its renderer has them, shown as "8x" and "16x"; then FXAA, shown as "FXAA": the port's
// FXAA with the device's lowest level (1). Their texts are the same in every language, so they're written as they are,
// with no GXT key. gta_sa.set keeps the level as PC's exe reads it (8 or 16, which it takes as its card's highest;
// FXAA as 1): FXAA itself is the port's FXAA setting ("FXAA": settings.ini, the Windows exe's registry), which the
// menu sets when a level is applied and reads back when gta_sa.set is loaded
static const int32 PortAntiAliasingLevels[] = {8, 16};

// the port's FXAA setting, read from the registry or written to it (render_null.cpp reads it with each level)
static bool8 GetFxaaSetting()
{
    int32 value;
    ReadRegistryNumber("FXAA", &value);  // 0 (off) if there's none
    return value != 0;
}

static void SetFxaaSetting(bool8 on) { WriteRegistryString("FXAA", on ? "1" : "0"); }

// the levels the menu cycles through, into levels: how many
static int32 GetAntiAliasingLevels(int32 *levels)
{
    const int32 maxLevels = (int32)RwD3D9EngineGetMaxMultiSamplingLevels();
    int32 count = 0;
    for (int32 level = 1; level <= ANTIALIASING_MAX_LEVEL && level <= maxLevels; level++)
        levels[count++] = level;
    if (count == 0)
        levels[count++] = 1;
    for (int32 i = 0; i < (int32)(sizeof(PortAntiAliasingLevels) / sizeof(PortAntiAliasingLevels[0])); i++)
    {
        if (PortAntiAliasingLevels[i] <= maxLevels)
            levels[count++] = PortAntiAliasingLevels[i];
    }
    levels[count++] = ANTIALIASING_FXAA_LEVEL;
    return count;
}

// the next level (step 1) or the one before (-1), wrapping; a level that isn't one of them (a .set's) steps from 1
static void ChangeAntiAliasingLevel(int32 step)
{
    int32 levels[ANTIALIASING_MAX_LEVEL + sizeof(PortAntiAliasingLevels) / sizeof(PortAntiAliasingLevels[0]) + 1];
    const int32 count = GetAntiAliasingLevels(levels);
    int32 index = 0;
    for (int32 i = 0; i < count; i++)
    {
        if (levels[i] == FrontEndMenuManager.m_PrefsAntiAliasingDisp)
            index = i;
    }
    index = (index + step + count) % count;
    FrontEndMenuManager.m_PrefsAntiAliasingDisp = levels[index];
}

// the text the menu shows for one of the port's levels (Frontend.cpp's DrawStandardMenus), NULL for PC's own
const char *GetAntiAliasingText(int32 level)
{
    if (level == ANTIALIASING_FXAA_LEVEL)
        return "FXAA";
    if (level == 8)
        return "8x";
    if (level == 16)
        return "16x";
    return NULL;
}

bool8 CMenuManager::ProcessPCMenuOptions(int8 LeftRight, bool8 EnterMenuOption)
{
    bool8 action_done = true;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_ONOFF_MS_Y_INVERSION:
        MousePointerStateHelper.SetUpAndDownInverted(!MousePointerStateHelper.m_bUpAndDownInverted);
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
        m_PrefsJoyLeftXInvert = !m_PrefsJoyLeftXInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
        m_PrefsJoyLeftYInvert = !m_PrefsJoyLeftYInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
        m_PrefsJoyRightXInvert = !m_PrefsJoyRightXInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
        m_PrefsJoyRightYInvert = !m_PrefsJoyRightYInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
        m_PrefsJoyLeftAxisInvert = !m_PrefsJoyLeftAxisInvert;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
        m_PrefsJoyRightAxisInvert = !m_PrefsJoyRightAxisInvert;
        SaveSettings();
        break;
    case MENUOPT_MOUSE_STEERING:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
        {
            CVehicle::m_bEnableMouseSteering = !CVehicle::m_bEnableMouseSteering;
            SaveSettings();
        }
        break;
    case MENUOPT_MOUSE_FLYING:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
        {
            CVehicle::m_bEnableMouseFlying = !CVehicle::m_bEnableMouseFlying;
            SaveSettings();
        }
        break;
    case MENUOPT_ONOFF_FRAME:
        ChangeFrameLimit(LeftRight < 0 ? -1 : 1);  // the frame limit (#4932): Enter steps on as the right arrow does
        SaveSettings();
        break;
    case MENUOPT_ONOFF_VSYNC:
        SetVerticalSync(!GetVerticalSync());  // kept in the registry, not gta_sa.set
        break;
    case MENUOPT_ONOFF_SMOOTH_GRADIENTS:
        SetSmoothGradients(!GetSmoothGradients());  // kept in the registry (#5614), not gta_sa.set
        break;
    case MENUOPT_ONOFF_DISCORD:
        SetDiscordPresence(!GetDiscordPresence());  // Discord Rich Presence (#5599), kept in the registry
        break;
    case MENUOPT_ONOFF_VIBRATION:
        SetVibration(!m_PrefsUseVibration);  // the pad's vibration (#5638), kept in the registry, not gta_sa.set
        break;
    case MENUOPT_ONOFF_MIPMAP:
        if (m_MainMenu)
        {
            m_PrefsMipMap = !m_PrefsMipMap;
            RwTextureSetMipmapping(m_PrefsMipMap);
            SaveSettings();
        }
        break;
    case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
        m_PrefsAutoMediaScan = !m_PrefsAutoMediaScan;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_GALLERY:
        m_PrefsSavePhotosToGallery = !m_PrefsSavePhotosToGallery;
        SaveSettings();
        break;
    case MENUOPT_CONTROLMETHOD:
#if defined(PLATFORM_PSP)
        // (the PSP's pad: the joypad's, always)
        m_ControlMethod = CONTROL_METHOD_JOYPAD;
        CCamera::m_bUseMouse3rdPerson = false;
        break;
#endif
        if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
        {
            m_ControlMethod = CONTROL_METHOD_MOUSE_KEYBOARD;
            CCamera::m_bUseMouse3rdPerson = true;
        }
        else
        {
            m_ControlMethod = CONTROL_METHOD_JOYPAD;
            CCamera::m_bUseMouse3rdPerson = false;
        }
        SaveSettings();
        break;
    case MENUOPT_RESOLUTION:
        if (!EnterMenuOption)
        {
            char **VideoModes = GetVideoModeStringArray_();

            if (LeftRight > 0)
            {
                m_PrefsResolutionDisp++;

                while (!VideoModes[m_PrefsResolutionDisp])
                    m_PrefsResolutionDisp++;

                if (m_PrefsResolutionDisp >= j__RwEngineGetNumVideoModes())
                {
                    m_PrefsResolutionDisp = 0;

                    while (!VideoModes[m_PrefsResolutionDisp])
                        m_PrefsResolutionDisp++;
                }
            }
            else
            {
                m_PrefsResolutionDisp--;

                while (!VideoModes[m_PrefsResolutionDisp])
                    m_PrefsResolutionDisp--;

                if (m_PrefsResolutionDisp < 0)
                {
                    m_PrefsResolutionDisp = j__RwEngineGetNumVideoModes() - 1;

                    while (!VideoModes[m_PrefsResolutionDisp])
                        m_PrefsResolutionDisp--;
                }
            }
        }
        else if (m_PrefsResolutionDisp != m_PrefsResolution)
        {
            m_PrefsResolution = m_PrefsResolutionDisp;
            CSettings__SetCurrentVideoMode(m_PrefsResolution);
            CentreMousePointer();
            DisplayTheMouse = true;
            CurrentOption = 5;  // a bare row of SCR_DISPLAY_ADVANCED, as the original writes it
            SaveSettings();
            CPostEffects::DoScreenModeDependentInitializations();
        }
        break;
    case MENUOPT_ANTIALIASING:
        if (!EnterMenuOption)
        {
            ChangeAntiAliasingLevel(LeftRight > 0 ? 1 : -1);  // with the port's levels after PC's
        }
        else if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing)
        {
            m_PrefsAntiAliasing = m_PrefsAntiAliasingDisp;
            SetFxaaSetting(m_PrefsAntiAliasing == ANTIALIASING_FXAA_LEVEL);  // before the level: it's read with it
            RwD3D9ChangeMultiSamplingLevels(m_PrefsAntiAliasing);
            CSettings__SetCurrentVideoMode(m_PrefsResolution);
            SaveSettings();
        }
        break;
    case MENUOPT_FX_QUALITY:
        if (g_fx.GetFxQuality() == FX_QUALITY_VERY_HIGH)
            g_fx.SetFxQuality(FX_QUALITY_LOW);
        else if (g_fx.GetFxQuality() == FX_QUALITY_HIGH)
            g_fx.SetFxQuality(FX_QUALITY_VERY_HIGH);
        else if (g_fx.GetFxQuality() == FX_QUALITY_MEDIUM)
            g_fx.SetFxQuality(FX_QUALITY_HIGH);
        else if (g_fx.GetFxQuality() == FX_QUALITY_LOW)
            g_fx.SetFxQuality(FX_QUALITY_MEDIUM);
        SaveSettings();
        break;
    case MENUOPT_PLAY_MODE:
        m_PrefsPlayMode += LeftRight;
        if (m_PrefsPlayMode < 0)
            m_PrefsPlayMode = AE_PLAY_MODE_SEQUENTIAL;
        if (m_PrefsPlayMode > AE_PLAY_MODE_SEQUENTIAL)
            m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
        SaveSettings();
        break;
    case MENUOPT_RESUME:
        m_field32 = true;
        break;
    case MENUOPT_DEFAULT:
        SetDefaultPreferences(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);

        switch (aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu)
        {
        case SCR_DISPLAY:
            // Display Setup's Restore Defaults: SetDefaultPreferences resets Advanced's rows with it (the frame
            // limiter's 30), and the Vertical Sync, Discord Presence and Smooth Gradients rows to their default, on
            SetVerticalSync(true);
            SetDiscordPresence(true);
            SetSmoothGradients(true);
            break;
        case SCR_DISPLAY_ADVANCED:
            SetFxaaSetting(false);  // the default, off, as the level's
            RwD3D9ChangeMultiSamplingLevels(m_PrefsAntiAliasing);
            CSettings__SetCurrentVideoMode(m_PrefsResolution);
            break;
        case SCR_CONTROLLER_CONFIG_PC:
            ControlsManager.ReinitControls();
            SetVibration(true);  // Controller Setup's Vibration row (#5638): its default, on, as PC's constructor sets it
            break;
        }

        SaveSettings();
        SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[2].m_nTargetMenu);
        SetHelperText(HELPER_DEFAULTS);
        break;
    case MENUOPT_JUMP_MOUSEJOYPAD:
        if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
            SwitchToNewScreen(SCR_CONTROLLER_JOYPADSETTINGS);
        else
            SwitchToNewScreen(SCR_CONTROLLER_MOUSESETTINGS);
        break;
    case MENUOPT_JUMP_CONTROLS_FOOT:
        RedefiningControls = REDEFINE_FOOT;
        SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
        ListSelection = 0;
        break;
    case MENUOPT_JUMP_CONTROLS_CAR:
        RedefiningControls = REDEFINE_CAR;
        SwitchToNewScreen(SCR_CONTROLLER_REDEFINE);
        ListSelection = 0;
        break;
    case MENUOPT_CONTROL_CONFIGURATOR:
        OptionToChange = CurrentOption;
        CanBeDefined = true;
        m_EditingControlOptions = true;
        m_bJustEnteredOption = true;
        pControlEdit = &m_KeyPressedCode;
        break;
    case MENUOPT_QUITGAME:
        SwitchToNewScreen(SCR_QUITTING_TO_OS);
        break;
    case MENUOPT_NOSELECTED:
        SwitchToNewScreen(SCREEN_GO_BACK);
        break;
    case MENUOPT_SCAN:
        DisplayWarningScreenForUserTrackScanning = true;
        break;
    case MENUOPT_RADAR_MODE:
        m_field24++;
        if (m_field24 > RADAR_MODE_OFF)
            m_field24 = RADAR_MODE_MAP_AND_BLIPS;
        SaveSettings();
        break;
    case MENUOPT_LANGUAGE_FRENCH:
        if (m_PrefsLanguage != LANGUAGE_FRENCH)
        {
            m_PrefsLanguage = LANGUAGE_FRENCH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_GERMAN:
        if (m_PrefsLanguage != LANGUAGE_GERMAN)
        {
            m_PrefsLanguage = LANGUAGE_GERMAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_ITALIAN:
        if (m_PrefsLanguage != LANGUAGE_ITALIAN)
        {
            m_PrefsLanguage = LANGUAGE_ITALIAN;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_SPANISH:
        if (m_PrefsLanguage != LANGUAGE_SPANISH)
        {
            m_PrefsLanguage = LANGUAGE_SPANISH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    case MENUOPT_LANGUAGE_ENGLISH:
        if (m_PrefsLanguage != LANGUAGE_ENGLISH)
        {
            m_PrefsLanguage = LANGUAGE_ENGLISH;
            bFrontEnd_ReloadObrTxtGxt = true;
            InitialiseChangedLanguageSettings(false);
            SaveSettings();
        }
        break;
    default:
        action_done = false;
        break;
    }

    return action_done;
}

// The ports' languages (docs/linux-port.md#languages, not PC's). PC 1.0's US exe offers English and Spanish only
// (aScreens's language screen), though the code above and CText::Load handle all five; its files have american.gxt
// and spanish.gxt only. The European release's french.gxt, german.gxt and italian.gxt are the player's to copy into
// text\. The language screen lists the languages whose GXT is there, in LANGUAGE order, with PC's first entry's place
// and Back kept last; the system's language is the one in use when its GXT is there, else English (PC's US exe:
// Spanish for a Spanish user, else English). gta_sa.set's saved language, read after this, wins as on PC.
static bool8 LanguageTextExists(int32 Language)
{
    static const char *const Filenames[] = {"AMERICAN.GXT", "FRENCH.GXT", "GERMAN.GXT", "ITALIAN.GXT", "SPANISH.GXT"};

    CFileMgr::SetDir("TEXT");
    s_native fid = CFileMgr::OpenFile(Filenames[Language], "rb");
    CFileMgr::SetDir("");
    if (!fid)
        return false;
    CFileMgr::CloseFile(fid);
    return true;
}

void InitialiseLanguages(int32 SystemLanguage)
{
    static const char *const Keys[] = {"FEL_ENG", "FEL_FRE", "FEL_GER", "FEL_ITA", "FEL_SPA"};
    sMenuEntry *pEntries = aScreens[SCR_LANGUAGE].m_aEntries;
    // PC's three entries, kept from the first call: English at the screen's place, Spanish placed after it, Back
    static sMenuEntry First = pEntries[0];
    static sMenuEntry Next = pEntries[1];
    static sMenuEntry Back = pEntries[2];
    int32 NumEntries = 0;

    for (int32 Language = LANGUAGE_ENGLISH; Language <= LANGUAGE_SPANISH; Language++)
    {
        // English always: the game doesn't start without american.gxt
        if (Language != LANGUAGE_ENGLISH && !LanguageTextExists(Language))
            continue;
        sMenuEntry Entry = NumEntries == 0 ? First : Next;
        Entry.m_nAction = MENUOPT_LANGUAGE_ENGLISH + Language;
        strncpy(Entry.m_szName, Keys[Language], sizeof(Entry.m_szName));
        pEntries[NumEntries++] = Entry;
    }
    pEntries[NumEntries++] = Back;
    memset(&pEntries[NumEntries], 0, (NUM_MENU_ENTRIES - NumEntries) * sizeof(sMenuEntry));

    FrontEndMenuManager.m_PrefsLanguage =
        SystemLanguage != LANGUAGE_ENGLISH && LanguageTextExists(SystemLanguage) ? SystemLanguage : LANGUAGE_ENGLISH;
}

// List the mission packs (MPACK//MPACK<n>//MPACK.DAT in the user's documents, n up to 24): each file holds
// '#'-separated fields, alternately a pack's id and its name. Then the pack list screen, or a "none found" one
void CMenuManager::ProcessMissionPackNewGame()
{
    uint8 c;
    bool8 packFound = false;
    s_native fid;
    char mpname[256];  // a path buffer

    for (c = 0; c < NUM_MISSION_PACKS; c++)
        MissionPack[c].id = 0;

    uint8 CurrentMissionPackNum = 0;

    for (uint8 d = 0; d < NUM_MISSION_PACKS; d++)
    {
        CFileMgr::SetDirMyDocuments();

        sprintf(gString, "MPACK//MPACK%d//MPACK.DAT", d);
        fid = CFileMgr::OpenFile(gString, "rb");

        if (fid > 0)
        {
            packFound = true;

            int32 ends = CFileMgr::GetTotalSize(fid);
            bool8 doing_id = true;
            char tempname;
            uint8 count = 0;

            // A fix of PC's own bug (#4427): PC's counter was a uint8, so a file over 255 bytes never ended the loop
            // (the game hung on "New Game" with such a pack). The pack names and ids are read as before
            for (int32 c = 0; c < ends; c++)
            {
                CFileMgr::Read(fid, &tempname, 1);

                if (tempname == '#')
                {
                    if (count > 0)
                    {
                        mpname[count] = '\0';

                        if (doing_id)
                            MissionPack[CurrentMissionPackNum].id = atoi(mpname);
                        else
                        {
                            strcpy(MissionPack[CurrentMissionPackNum].name, mpname);
                            CurrentMissionPackNum++;
                        }

                        doing_id = !doing_id;
                        count = 0;
                    }
                }
                else if (tempname != '\n' && tempname != '\r')
                {
                    mpname[count] = tempname;
                    count++;
                }
            }

            CFileMgr::CloseFile(fid);
        }
    }

    // A fix of PC's own bug (#4758, GTA_FIXES: docs/decompiling.md): the scan leaves the working directory in the
    // user's documents (57d520 calls SetDirMyDocuments and never SetDir), so until something sets it back the game's
    // relative opens fail there. With the menu over a game that has a stream track, the frame loop's
    // IsBeatInfoPresent reads the track's header from AUDIO\STREAMS\ in that folder: the open fails, and PC reads from
    // INVALID_HANDLE_VALUE, which Windows fails and the port's shim used to crash on
    CFileMgr::SetDir("");

    if (packFound)
        SwitchToNewScreen(SCR_MISSIONPACKLIST);
    else
    {
        SwitchToNewScreen(SCR_NEWGAME);

        if (CGame::bMissionPackGame > 0)
            strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_MR", MENU_TEXT_KEY_LENGTH);
        else
            strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, "FESZ_QR", MENU_TEXT_KEY_LENGTH);
    }
}

// A mission pack needs its script and its text: without them, show NO_PAK until the player confirms and go back to
// the main game
bool8 CMenuManager::CheckMissionPackValidMenu()
{
    s_native fid1, fid2;

    CFileMgr::SetDirMyDocuments();

    sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
    fid1 = CFileMgr::OpenFile(gString, "rb");

    sprintf(gString, "MPACK//MPACK%d//TEXT.GXT", CGame::bMissionPackGame);
    fid2 = CFileMgr::OpenFile(gString, "rb");

    CFileMgr::SetDir("");

    if (fid1 > 0 && fid2 > 0)
    {
        CFileMgr::CloseFile(fid1);
        CFileMgr::CloseFile(fid2);
        return true;
    }

    if (fid1 > 0)
        CFileMgr::CloseFile(fid1);
    if (fid2 > 0)
        CFileMgr::CloseFile(fid2);

    CTimer::StartUserPause();

    while (true)
    {
        MessageLoop();
        CPad::UpdatePads();
        FrontEndMenuManager.MessageScreen("NO_PAK", true, false);
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 0);
        DoRWStuffEndOfFrame();

        if (CPad::GetPad(0)->GetReturnJustDown() || CPad::GetPad(0)->ButtonCrossJustDown())
            break;
    }

    CTimer::EndUserPause();

    CGame::bMissionPackGame = 0;
    FrontEndMenuManager.DoSettingsBeforeStartingAGame();
    m_field33 = false;

    return false;
}

void CMenuManager::DrawQuitGameScreen()
{
    DisplayTheMouse = false;

    CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));

    SaveSettings();

    RsEventHandler(rsQUITAPP, NULL);
}

void CMenuManager::DrawContollerScreenExtraText(int StartingYPos)
{
    int x_pos;
    uint32 NumOptions = 0;
    int OptionToDisplay;
    int CurrentYPos = StartingYPos;
    char *ControllerActionText;

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            NewLineSize = REDEFINE_LINE_SIZE_FOOT;
        else
            NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
        break;
    case REDEFINE_CAR:
        NewLineSize = REDEFINE_LINE_SIZE_CAR;
        break;
    }

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            NumOptions = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
        else
            NumOptions = NUM_REDEFINE_FOOT_ACTIONS;
        break;
    case REDEFINE_CAR:
        NumOptions = NUM_REDEFINE_CAR_ACTIONS;
        break;
    }

    for (OptionToDisplay = 0; OptionToDisplay < NumOptions; OptionToDisplay++)
    {
        x_pos = StretchX(REDEFINE_EXTRA_BINDINGS_X);
        UInt32 TimeForFlash = 1500;  // unused: libGTASA's DWARF (944, const 1500)
        int8 OptionOrderToDisplay;

        for (OptionOrderToDisplay = FIRST; OptionOrderToDisplay < NUM_OR_ORDER_STATES; OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber(
                (e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
            {
                CFont::PrintString(x_pos, StretchY(CurrentYPos), ControllerActionText);
                x_pos += StretchX(REDEFINE_COLUMN_WIDTH);
            }
        }

        if (OptionToDisplay == CurrentOption)
        {
            if (m_EditingControlOptions)
            {
                static bool ColourSwitch = false;
                static UInt32 LastFlash = 0;

                if (GETTIMEINMILLISECONDS() - LastFlash > REDEFINE_FLASH_TIME)
                {
                    ColourSwitch = !ColourSwitch;
                    LastFlash = GETTIMEINMILLISECONDS();
                }

                if (ColourSwitch)
                {
                    CFont::SetColor(CRGBA(0, 0, 0, 255));
                    ControllerActionText = TheText.Get("FEC_QUE");
                    CFont::PrintString(x_pos, CurrentYPos, ControllerActionText);
                    CFont::SetColor(CRGBA(74, 90, 107, 255));
                }
            }
        }

        CurrentYPos += NewLineSize;
    }

    // the DWARF's ErrText (line 992, function level, no location): mobile compiles this PC-only block out, so its
    // locals aren't in the DWARF
    char *ErrText;

    if (m_field1ae8)
    {
        ErrText = ControlsManager.GetButtonComboText((e_ControllerAction)CurrentOption);

        if (ErrText)
        {
            // a named colour, as the asm shows: the original copies it from its stack slot after the constructor,
            // where the two SetColor(CRGBA(...)) temporaries above read theirs through the constructor's eax (with
            // SetColor(CRGBA(200, 50, 50, 255)) it's 58 bytes off). Nothing contradicts it: mobile compiles this
            // PC-only block out, so its DWARF can't list the block's locals (#2387)
            CRGBA ComboColour(200, 50, 50, 255);

            CFont::SetColor(ComboColour);
            CFont::PrintString(x_pos, StretchY(CurrentYPos + 10), ErrText);
        }
    }
}

void CMenuManager::CheckCodesForControls(int WhereInputHasCameFrom)
{
    // unused: libGTASA's DWARF declares the three counts (const 0) and EnterSettingPart (const 1: set, never cleared or
    // read, so no initialiser). Where it's set is Android's reading; the DWARF shows only its value
    int NumOfKeyBoardSettingsAlreadyFound = 0;
    int NumOfMouseSettingsAlreadyFound = 0;
    int NumOfJoySettingsAlreadyFound = 0;
    bool EnterSettingPart;
    bool EscapeKeyPressed = false;
    bool RestrictedKeyPressed = false;

    int Action = OptionToChange;

    eControllerType ArrayToEnter;

    m_field1ae8 = false;

    if (WhereInputHasCameFrom == KEYBOARD)
    {
        if (*pControlEdit == rsESC)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            EscapeKeyPressed = true;
        }
        // Fix from SilentPatch (MIT, by Silent): Num5 can be bound, as the 1.01 patch allows. The 1.0 exe refused it
        // here, though the key is read and named like the other numpad keys (CControllerConfigManager, gtaTranslateKey)
        else if (*pControlEdit == 0 || *pControlEdit == rsF1 || *pControlEdit == rsF2 || *pControlEdit == rsF3 ||
                 *pControlEdit == rsF9 || *pControlEdit == rsLEFT_WINDOW_KEY || *pControlEdit == rsRIGHT_WINDOW_KEY ||
                 *pControlEdit == rsRALT)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            RestrictedKeyPressed = true;
        }
        else
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            EnterSettingPart = true;
            ArrayToEnter = KEYBOARD;

            if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) != rsNULL)
            {
                if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)Action, KEYBOARD) !=
                    *pControlEdit)
                    ArrayToEnter = OPTIONAL_EXTRA_KEY;
            }
        }
    }
    else if (WhereInputHasCameFrom == MOUSE)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        EnterSettingPart = true;
        ArrayToEnter = MOUSE;
    }
    else if (WhereInputHasCameFrom == JOY_STICK)
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        EnterSettingPart = true;
        ArrayToEnter = JOY_STICK;

        if (ControlsManager.GetIsActionAButtonCombo((e_ControllerAction)Action))
            m_field1ae8 = true;
    }

    if (!m_field1ae8 && !EscapeKeyPressed && !RestrictedKeyPressed)
    {
        if (m_DeleteAllNextDefine)
        {
            for (int ArraytoClear = 0; ArraytoClear < MAX_WAYS_OF_CONTROL; ArraytoClear++)
                ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)OptionToChange,
                                                                  (eControllerType)ArraytoClear);

            m_DeleteAllNextDefine = false;
        }

        ControlsManager.ClearSettingsAssociatedWithAction((e_ControllerAction)Action, ArrayToEnter);

        // the deletes and the sets are two chains of tests, which cl threads into one: the registers the loads take
        // show the order it generated them in
        if (WhereInputHasCameFrom == KEYBOARD)
        {
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit, KEYBOARD);
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, *pControlEdit,
                                                           OPTIONAL_EXTRA_KEY);
        }
        else if (WhereInputHasCameFrom == MOUSE)
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, MouseButtonJustClicked, MOUSE);
        else if (WhereInputHasCameFrom == JOY_STICK)
            ControlsManager.DeleteMatchingActionInitiators((e_ControllerAction)Action, JoyButtonJustClicked, JOY_STICK);

        if (WhereInputHasCameFrom == KEYBOARD)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, *pControlEdit,
                                                                 ArrayToEnter);
        else if (WhereInputHasCameFrom == MOUSE)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, MouseButtonJustClicked,
                                                                 ArrayToEnter);
        else if (WhereInputHasCameFrom == JOY_STICK)
            ControlsManager.SetControllerKeyAssociatedWithAction((e_ControllerAction)Action, JoyButtonJustClicked,
                                                                 ArrayToEnter);

        pControlEdit = NULL;
        m_EditingControlOptions = false;
        m_KeyPressedCode = -1;
        m_bJustEnteredOption = false;

        SaveSettings();
    }
    else if (EscapeKeyPressed)
    {
        m_DeleteAllNextDefine = false;
        pControlEdit = NULL;
        m_EditingControlOptions = false;
        m_KeyPressedCode = -1;
        m_bJustEnteredOption = false;
    }
}

void CMenuManager::SaveStatsToFile()
{
    Char *StatsString;
    char StatsDate[9];  // _strdate's "mm/dd/yy" and its terminator
    char *MissionName;
    FILE *fid;

    // (fix) nothing written when the user's folder isn't there: PC wrote stats.html into the current folder, the game's
    // (CFileMgr::SetDirMyDocuments)
    bool InUserFolder = CFileMgr::SetDirMyDocuments();

    _strdate(StatsDate);

    if (CStats::LastMissionPassedName[0])
        MissionName = TheText.Get(CStats::LastMissionPassedName);
    else
        MissionName = TheText.Get("ITBEG");

    fid = InUserFolder ? fopen("stats.html", "w") : NULL;

    if (fid)
    {
        fprintf(fid, "<title>Grand Theft Auto San Andreas Stats</title>\n");
        fprintf(
            fid,
            "<body bgcolor=\"#000000\" leftmargin=\"10\" topmargin=\"10\" marginwidth=\"10\" marginheight=\"10\">\n");
        fprintf(fid, "<table width=\"560\" align=\"center\" border=\"0\" cellpadding=\"5\" cellspacing=\"0\">\n");
        fprintf(fid, "<tr align=\"center\" valign=\"top\"> \n");
        fprintf(
            fid,
            "<td height=\"59\" colspan=\"2\" bgcolor=\"#000000\"><div align=\"center\"><font color=\"#FFFFFF\" size=\"5\" face=\"Arial, \n");
        fprintf(
            fid,
            "Helvetica, sans-serif\">-------------------------------------------------------------------</font><font \n");
        fprintf(fid, "size=\"5\" face=\"Arial, Helvetica, sans-serif\"><br>\n");
        fprintf(fid, "<strong><font color=\"#FFFFFF\">GRAND THEFT AUTO SAN ANDREAS ");
        fprintf(fid, "%s</font></strong><br><font\n", strupr(GxtCharToAscii(TheText.Get("FEH_STA"), 0)));
        fprintf(
            fid,
            "color=\"#FFFFFF\">-------------------------------------------------------------------</font></font></div></td> </tr>\n");
        fprintf(
            fid,
            "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\">     <td height=\"22\" colspan=\"2\">&nbsp;</td>  </tr>\n");
        fprintf(fid, "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"40\" colspan=\"2\"> <p><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong><font color=\"#F0000C\" size=\"1\">%s: \n",
            GxtCharToAscii(TheText.Get("FES_DAT"), 0));
        fprintf(fid, "%s</font><br>        %s: </strong>", StatsDate, GxtCharToAscii(TheText.Get("FES_CMI"), 0));
        fprintf(fid, "%s<strong><br></strong> </font></p></td></tr>\n", strupr(GxtCharToAscii(MissionName, 0)));
        fprintf(
            fid,
            "<tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> <td height=\"5\" colspan=\"2\"></td> </tr> <tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"10\" colspan=\"2\"></td> </tr> <tr align=\"center\" valign=\"top\" bgcolor=\"#000000\"> \n");
        fprintf(
            fid,
            "<td height=\"20\" colspan=\"2\"><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong>%s</strong>\n",
            GxtCharToAscii(TheText.Get("CRIMRA"), 0));

        GxtCharStrcpy(gGxtString, (char *)CStats::FindCriminalRatingString());
        StatsString = GxtCharToAscii(gGxtString, 0);

        fprintf(
            fid,
            "%s (%d)</font></td>  </tr>  <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\"><td height=\"10\" colspan=\"2\"></td>  </tr>\n",
            StatsString, CStats::FindCriminalRatingNumber());

        for (uint8 CurrentStatOption = 0; CurrentStatOption < NUM_STATS_CATEGORIES; CurrentStatOption++)
        {
            Int32 LinesWithStuff = CStats::ConstructStatLine(STATS_COUNT_LINES, CurrentStatOption);

            fprintf(
                fid,
                "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"25\" colspan=\"2\"></td> </tr>\n");
            fprintf(
                fid,
                "<tr align=\"left\" valign=\"top\"><td height=\"30\" bgcolor=\"#000000\"><font color=\"#009900\" size=\"4\" face=\"Arial, Helvetica, sans-serif\"><strong>\n");

            // the stats screen's categories, in SCR_STATS's order (Menus.cpp); Android's Frontend_PC.cpp numbers them
            // the same, with no names
            switch (CurrentStatOption)
            {
            case 0:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_PLA"), 0));
                break;
            case 1:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MON"), 0));
                break;
            case 2:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_WEA"), 0));
                break;
            // Fix from SilentPatch (MIT, by Silent): stats.html's GANGS and CRIMES headings (by sndth)
            // aren't swapped. CStats::ConstructStatLine's category 3 is the crime stats and 4 the gang stats (the
            // stats menu's FES_CRI and FES_GAN, in that order), and PC headed 3 GANGS and 4 CRIMES
            case 3:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_CRI"), 0));
                break;
            case 4:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_GAN"), 0));
                break;
            case 5:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_ACH"), 0));
                break;
            case 6:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MIS"), 0));
                break;
            case 7:
                fprintf(fid, "%s", GxtCharToAscii(TheText.Get("FES_MSC"), 0));
                break;
            }

            fprintf(
                fid,
                "</strong></font></td> <td width=\"500\" align=\"right\" valign=\"middle\" bgcolor=\"#000000\"> <div align=\"right\"><strong><font color=\"#FF0CCC\">\n");

            for (Int32 Line = 0; Line < LinesWithStuff; Line++)
            {
                CStats::ConstructStatLine(Line, CurrentStatOption);

                StatsString = GxtCharToAscii(gGxtString, 0);

                if (StatsString[0])
                    fprintf(
                        fid,
                        "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"10\" colspan=\"2\"></td> </tr>\n");

                fprintf(
                    fid,
                    "<tr align=\"left\" valign=\"top\"><td width=\"500\" height=\"22\" bgcolor=\"#555555\"><font color=\"#FFFFFF\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><strong>\n");

                if (StatsString[0])
                    fprintf(fid, "%s", StatsString);
                else
                    fprintf(fid, " ");

                fprintf(
                    fid,
                    "</strong></font></td> <td width=\"500\" align=\"right\" valign=\"middle\" bgcolor=\"#555555\"> <div align=\"right\"><strong><font color=\"#FFFFFF\">\n");

                StatsString = GxtCharToAscii(gGxtString2, 0);

                if (CStats::m_ThisStatIsABarChart)
                {
                    // a bar chart's stat is out of 1000, shown as a percentage capped at 100 (PrintStats' bar too)
                    float perc_value = atoi(StatsString) / 1000.0f;
                    perc_value = CMaths::Min(perc_value * 100.0f, 100.0f);
                    sprintf(StatsString, "%0.0f%%", perc_value);
                }

                for (uint32 letter_count = 0; StatsString[letter_count] != '\0'; letter_count++)
                {
                    if (StatsString[letter_count] == '|')
                        StatsString[letter_count] = 0xba;  // '|' written as Latin-1's 0xba (º) in the HTML page
                }

                fprintf(fid, "%s", StatsString);
            }
        }

        fprintf(
            fid,
            "</font></strong></div></td> </tr> <tr align=\"left\" valign=\"top\" bgcolor=\"#000000\">  <td height=\"10\" colspan=\"2\"></td> </tr>\n");
        fprintf(
            fid,
            "</table><br><table width=\"560\" border=\"0\"  align=\"center\" cellspacing=\"0\" cellpadding=\"5\"><tr align=\"center\" valign=\"middle\" bgcolor=\"#000000\">");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><a href=\"http://www.rockstargames.com/sanandreas\">rockstargames.com/sanandreas</a></font></td>\n");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\"><a href=\"http://www.rockstargames.com\">rockstargames.com</a></font></td>\n");
        fprintf(
            fid,
            "<td><font color=\"#F0000C\" size=\"2\" face=\"Arial, Helvetica, sans-serif\">&nbsp;<a href=\"http://www.rockstarnorth.com\">rockstarnorth.com</a></font></td></tr>\n");
        fprintf(fid, "</table>\n</body>\n");

        fclose(fid);
    }

    CFileMgr::SetDir("");

    SetHelperText(HELPER_SAVED_STATS);
}

void CMenuManager::DisplayHelperText(char *passedHelper)
{
    char *pHelperString;
    static bool ColourSwitch = false; // unused: libGTASA's DWARF lists it with the statics (line 1727)
    static UInt32 LastFlash = 0;
    int fade_value = 255;

    if (CurrentScreen != SCR_MAP)
        CFont::SetScale(StretchX(0.4f), StretchY(0.6f));
    else
        CFont::SetScale(StretchX(0.4f), StretchY(0.5f));

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetOrientation(FO_RIGHT);
    CFont::SetEdge(0);

    if (passedHelper)
    {
        pHelperString = TheText.Get(passedHelper);
        CFont::SetColor(CRGBA(255, 255, 255, 255));
        CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
    }
    else
    {
        // helper messages 0 and 1 stay; the others fade out from DefaultsFadeCounter (HELPER_FADE_START, set with the message), HELPER_FADE_STEP
        // every HELPER_FADE_TIME ms, and reset to 0 when it runs out
        if (CurrentHelperMessage != HELPER_NONE && CurrentHelperMessage != HELPER_APPLY)
        {
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The fade steps in a
            // frame more than HELPER_FADE_TIME (10) ms after the last step, which at 25 fps is every frame and at 300 one
            // frame in 4, so a helper text faded out in 6 s at 25 fps and 2 s at 140 and 300. Here a step is taken once a
            // frame that starts a new HELPER_FADE_FRAME_MS, one of PC's 25 fps frames, so at 25 fps nothing changes
            if (CTimer::IsNewStepSince(GETTIMEINMILLISECONDS(), LastFlash, HELPER_FADE_FRAME_MS))
            {
                LastFlash = GETTIMEINMILLISECONDS();
                DefaultsFadeCounter -= HELPER_FADE_STEP;
            }

            if (DefaultsFadeCounter < 1)
                ResetHelperText();

            fade_value = DefaultsFadeCounter;

            if (fade_value > 255)
                fade_value = 255;
        }

        CFont::SetColor(CRGBA(255, 255, 255, fade_value));

        switch (CurrentHelperMessage)
        {
        case HELPER_SCAN_SUCCESS:
            pHelperString = TheText.Get("FEA_SCS");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        case HELPER_SCAN_FAILED:
            pHelperString = TheText.Get("FEA_SCF");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        case HELPER_DEFAULTS:
            pHelperString = TheText.Get("FET_HRD");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        case HELPER_ORIGINAL:
            pHelperString = TheText.Get("FET_RSO");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        case HELPER_SAVED_STATS:
            pHelperString = TheText.Get("FET_STS");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        case HELPER_APPLY:
            pHelperString = TheText.Get("FET_APP");
            CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
            break;
        default:
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCAN:
                pHelperString = TheText.Get("FEH_SNC");
                CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case MENUOPT_JUMP:
            case MENUOPT_JUMP_MOUSEJOYPAD:
            case MENUOPT_JUMP_CONTROLS_FOOT:
            case MENUOPT_JUMP_CONTROLS_CAR:
                pHelperString = TheText.Get("FEH_JMP");
                CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case MENUOPT_BACK:
                pHelperString = TheText.Get("FEH_BPO");
                CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
                break;
            case MENUOPT_RESOLUTION:
                pHelperString = TheText.Get("FET_MIG");
                CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM), pHelperString);
                break;
            default:
                if (CurrentScreen == SCR_STATS)
                    pHelperString = TheText.Get("FEH_SSA");
                else
                    pHelperString = TheText.Get("FET_MIG");

                if (CurrentScreen == SCR_MAP)
                    CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(2.0f),
                                                 pHelperString);
                else
                    CFont::PrintStringFromBottom(StretchX(HELPER_TEXT_X), RsGlobal.screenHeight - StretchY(HELPER_TEXT_BOTTOM),
                                                 pHelperString);
                break;
            }
            break;
        }
    }
}

bool8 CMenuManager::CheckRedefineControlInput()
{
    if (m_EditingControlOptions)
    {
        if (m_bJustEnteredOption)
            m_bJustEnteredOption = false;
        else
        {
            pControlEdit = CPad::EditCodesForControls(pControlEdit, 1);
            MouseButtonJustClicked = NO_BUTTON;
            JoyButtonJustClicked = NO_JOYBUTTONS;

            if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
                MouseButtonJustClicked = LEFT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetRightMouseButtonJustDown())
                MouseButtonJustClicked = RIGHT_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMiddleMouseButtonJustDown())
                MouseButtonJustClicked = MIDDLE_MS_BUTTON;
            else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_UP;
            else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
                MouseButtonJustClicked = WHEEL_MS_DOWN;
            else if (CPad::GetPad(0)->GetFirstXButtonMouseButtonJustDown())
                MouseButtonJustClicked = FIRST_MS_X_BUTTON;
            else if (CPad::GetPad(0)->GetSecondXButtonMouseButtonJustDown())
                MouseButtonJustClicked = SECOND_MS_X_BUTTON;

            JoyButtonJustClicked = ControlsManager.GetJoyButtonJustDown();

            eControllerType ControllerTypeJustUsed;

            if (JoyButtonJustClicked)
                ControllerTypeJustUsed = JOY_STICK;

            if (MouseButtonJustClicked)
                ControllerTypeJustUsed = MOUSE;

            // the bracket is libGTASA's: its row 2277 has a column for it
            if ((*pControlEdit) != rsNULL)
                ControllerTypeJustUsed = KEYBOARD;

            if (CanBeDefined)
            {
                if (m_DeleteAllBoundControls)
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

                    int ArraytoClear = 0; // libGTASA's DWARF (const 0, in this block): its use isn't in the code

                    CanBeDefined = false;
                    m_DeleteAllNextDefine = true;
                    m_DeleteAllBoundControls = false;
                }
                else
                {
                    if (*pControlEdit != rsNULL || MouseButtonJustClicked || JoyButtonJustClicked)
                        CheckCodesForControls(ControllerTypeJustUsed);

                    JustExitedRedefine = true;
                }
            }
            else
            {
                pControlEdit = NULL;
                m_EditingControlOptions = false;
                m_KeyPressedCode = -1;
                m_bJustEnteredOption = false;
            }
        }
    }

    if (m_fieldec || pControlEdit)
        return true;
    return false;
}

void CMenuManager::DrawControllerBound(uint16 StartingYPos, bool bOppositeScreen)
{
    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            NewLineSize = REDEFINE_LINE_SIZE_FOOT;
        else
            NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
        break;
    case REDEFINE_CAR:
        NewLineSize = REDEFINE_LINE_SIZE_CAR;
        break;
    }

    int x_pos;
    int OptionToDisplay = 0;
    int OptionProcessing = 0;
    int CurrentYPos = StretchY(StartingYPos);
    char *ControllerActionText;
    uint8 NumOptions;

    // rows of ControllerActionsAvailableOnFoot/InCar to list: with mouse and keyboard (m_ControlMethod 0) the
    // on-foot screen stops before the last six (the look actions, CONT_CAM_CENTRE and CONT_FIRE_ALT: the mouse does those)
    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            NumOptions = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
        else
            NumOptions = NUM_REDEFINE_FOOT_ACTIONS;
        break;
    case REDEFINE_CAR:
        NumOptions = NUM_REDEFINE_CAR_ACTIONS;
        break;
    }

    OptionProcessing = 0;

    StretchY(StartingYPos);

    while (OptionProcessing < NumOptions)
    {
        x_pos = StretchX(REDEFINE_BINDINGS_X);
        char *NoOptionSetText;
        UInt32 TimeForFlash = 1500;  // unused: libGTASA's DWARF (1073, const 1500)
        int OptionOrderToDisplay = FIRST;
        int NumOfOptionsFoundWithOrder = 0;

        CFont::SetColor(CRGBA(255, 255, 255, 255));

        switch (RedefiningControls)
        {
        case REDEFINE_FOOT:
            switch (ControllerActionsAvailableOnFoot[OptionProcessing])
            {
            case CONT_FIRE:
                OptionToDisplay = PED_FIREWEAPON;
                break;
            case CONT_FIRE_ALT:
                OptionToDisplay = PED_FIREWEAPON_ALT;
                break;
            case CONT_NEXT_WEP:
                OptionToDisplay = PED_CYCLE_WEAPON_RIGHT;
                break;
            case CONT_PREV_WEP:
                OptionToDisplay = PED_CYCLE_WEAPON_LEFT;
                break;
            case CONT_CONVERSATION_YES:
                OptionToDisplay = CONVERSATION_YES;
                break;
            case CONT_GROUP_CONTROL_FWD:
                OptionToDisplay = GROUP_CONTROL_FWD;
                break;
            case CONT_GROUP_CONTROL_BWD:
                OptionToDisplay = GROUP_CONTROL_BWD;
                break;
            case CONT_CONVERSATION_NO:
                OptionToDisplay = CONVERSATION_NO;
                break;
            case CONT_FORWARD:
                OptionToDisplay = GO_FORWARD;
                break;
            case CONT_BACKWARD:
                OptionToDisplay = GO_BACK;
                break;
            case CONT_LEFT:
                OptionToDisplay = GO_LEFT;
                break;
            case CONT_RIGHT:
                OptionToDisplay = GO_RIGHT;
                break;
            case CONT_ZOOM_IN:
                OptionToDisplay = PED_SNIPER_ZOOM_IN;
                break;
            case CONT_ZOOM_OUT:
                OptionToDisplay = PED_SNIPER_ZOOM_OUT;
                break;
            case CONT_VEHICLE_ENTER_EXIT:
                OptionToDisplay = VEHICLE_ENTER_EXIT;
                break;
            case CONT_CHANGE_RADIO_STATION_UP:
                OptionToDisplay = -1;
                break;
            case CONT_CHANGE_RADIO_STATION_DN:
                OptionToDisplay = -1;
                break;
            case CONT_RADIO_TRACK_SKIP:
                OptionToDisplay = -1;
                break;
            case CONT_HORN:
                OptionToDisplay = -1;
                break;
            case CONT_SUBMISSIONS:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_CAMERA:
                OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                break;
            case CONT_JUMPING:
                OptionToDisplay = PED_JUMPING;
                break;
            case CONT_SPRINT:
                OptionToDisplay = PED_SPRINT;
                break;
            case CONT_HANDBRAKE:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_TARGET:
                OptionToDisplay = PED_LOCK_TARGET;
                break;
            case CONT_DUCK:
                OptionToDisplay = PED_DUCK;
                break;
            case CONT_ANSWER_PHONE:
                OptionToDisplay = PED_ANSWER_PHONE;
                break;
            case CONT_WALK:
                OptionToDisplay = PED_WALK;
                break;
            case CONT_LOOKBEHIND:
                OptionToDisplay = PED_LOOKBEHIND;
                break;
            case CONT_MOUSELOOK:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_LOOKLEFT:
                if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                    OptionToDisplay = REDEFINE_NO_ACTION;
                else
                    OptionToDisplay = PED_1RST_PERSON_LOOK_LEFT;
                break;
            case CONT_LOOKRIGHT:
                if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                    OptionToDisplay = REDEFINE_NO_ACTION;
                else
                    OptionToDisplay = PED_1RST_PERSON_LOOK_RIGHT;
                break;
            case CONT_TURRETLEFT:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_TURRETRIGHT:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_TURRETUP:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_TURRETDOWN:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_1RST_PERSON_LOOK_UP:
                OptionToDisplay = PED_1RST_PERSON_LOOK_UP;
                break;
            case CONT_1RST_PERSON_LOOK_DN:
                OptionToDisplay = PED_1RST_PERSON_LOOK_DOWN;
                break;
            case CONT_CAM_CENTRE:
                OptionToDisplay = PED_CENTER_CAMERA_BEHIND_PLAYER;
                break;
            }
            break;
        case REDEFINE_CAR:
            switch (ControllerActionsAvailableInCar[OptionProcessing])
            {
            case CONT_FIRE:
                OptionToDisplay = VEHICLE_FIREWEAPON;
                break;
            case CONT_FIRE_ALT:
                OptionToDisplay = VEHICLE_FIREWEAPON_ALT;
                break;
            case CONT_NEXT_WEP:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_PREV_WEP:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_CONVERSATION_YES:
                OptionToDisplay = CONVERSATION_YES;
                break;
            case CONT_GROUP_CONTROL_FWD:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_GROUP_CONTROL_BWD:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_CONVERSATION_NO:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_FORWARD:
                OptionToDisplay = VEHICLE_ACCELERATE;
                break;
            case CONT_BACKWARD:
                OptionToDisplay = VEHICLE_BRAKE;
                break;
            case CONT_LEFT:
                OptionToDisplay = VEHICLE_STEER_LEFT;
                break;
            case CONT_RIGHT:
                OptionToDisplay = VEHICLE_STEER_RIGHT;
                break;
            case CONT_UP:
                OptionToDisplay = VEHICLE_STEER_UP;
                break;
            case CONT_DOWN:
                OptionToDisplay = VEHICLE_STEER_DOWN;
                break;
            case CONT_ZOOM_IN:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_ZOOM_OUT:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_VEHICLE_ENTER_EXIT:
                OptionToDisplay = VEHICLE_ENTER_EXIT;
                break;
            case CONT_CHANGE_RADIO_STATION_UP:
                OptionToDisplay = VEHICLE_RADIO_STATION_UP;
                break;
            case CONT_CHANGE_RADIO_STATION_DN:
                OptionToDisplay = VEHICLE_RADIO_STATION_DOWN;
                break;
            case CONT_RADIO_TRACK_SKIP:
                OptionToDisplay = VEHICLE_RADIO_TRACK_SKIP;
                break;
            case CONT_HORN:
                OptionToDisplay = VEHICLE_HORN;
                break;
            case CONT_SUBMISSIONS:
                OptionToDisplay = TOGGLE_SUBMISSIONS;
                break;
            case CONT_CAMERA:
                OptionToDisplay = CAMERA_CHANGE_VIEW_ALL_SITUATIONS;
                break;
            case CONT_JUMPING:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_SPRINT:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_HANDBRAKE:
                OptionToDisplay = VEHICLE_HANDBRAKE;
                break;
            case CONT_TARGET:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_DUCK:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_ANSWER_PHONE:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_WALK:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_LOOKBEHIND:
                OptionToDisplay = VEHICLE_LOOKBEHIND;
                break;
            case CONT_MOUSELOOK:
                OptionToDisplay = VEHICLE_MOUSELOOK;
                break;
            case CONT_LOOKLEFT:
                OptionToDisplay = VEHICLE_LOOKLEFT;
                break;
            case CONT_LOOKRIGHT:
                OptionToDisplay = VEHICLE_LOOKRIGHT;
                break;
            case CONT_TURRETLEFT:
                OptionToDisplay = VEHICLE_TURRETLEFT;
                break;
            case CONT_TURRETRIGHT:
                OptionToDisplay = VEHICLE_TURRETRIGHT;
                break;
            case CONT_TURRETUP:
                OptionToDisplay = VEHICLE_TURRETDOWN;
                break;
            case CONT_TURRETDOWN:
                OptionToDisplay = VEHICLE_TURRETUP;
                break;
            case CONT_1RST_PERSON_LOOK_UP:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_1RST_PERSON_LOOK_DN:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            case CONT_CAM_CENTRE:
                OptionToDisplay = REDEFINE_NO_ACTION;
                break;
            }
            break;
        }

        if (ListSelection == OptionProcessing && !bOppositeScreen)
        {
            Int16 TopBox = StartingYPos + ListSelection * NewLineSize + 1;

            CSprite2d::DrawRect(CRect(StretchX(260.0f), StretchY(TopBox), RsGlobal.screenWidth - StretchX(20.0f),
                                      StretchY(TopBox + 10)),
                                CRGBA(172, 203, 241, 255));
            CFont::SetColor(CRGBA(255, 255, 255, 255));
        }

        CFont::SetOrientation(FO_LEFT);
        CFont::SetScale(StretchX(0.3f), StretchY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetWrapx(RsGlobal.screenWidth + StretchX(100.0f));

        for (; OptionOrderToDisplay < NUM_OR_ORDER_STATES && OptionToDisplay != REDEFINE_NO_ACTION &&
                                           !(m_DeleteAllNextDefine && ListSelection == OptionProcessing);
             OptionOrderToDisplay++)
        {
            ControllerActionText = ControlsManager.GetControllerSettingTextWithOrderNumber(
                (e_ControllerAction)OptionToDisplay, (eContSetOrder)OptionOrderToDisplay);

            if (ControllerActionText)
                NumOfOptionsFoundWithOrder++;

            if (ControllerActionText)
            {
                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, ControllerActionText);

                x_pos += StretchX(REDEFINE_COLUMN_WIDTH);
            }
        }

        // OptionToDisplay REDEFINE_NO_ACTION: an action this screen lists without bindings; REDEFINE_COMBO is never
        // set here, so FEC_CMP's branch is dead
        if (OptionToDisplay != REDEFINE_NO_ACTION)
        {
            if (OptionToDisplay == REDEFINE_COMBO)
            {
                CFont::SetColor(CRGBA(0, 0, 0, 255));

                if (!bOppositeScreen)
                    CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_CMP"));
            }
            else if (NumOfOptionsFoundWithOrder == 0)
            {
                MenuIsAbleToQuit = false;

                if (ListSelection != OptionProcessing)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
                else if (!m_EditingControlOptions)
                {
                    CFont::SetColor(CRGBA(200, 50, 50, 255));

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, TheText.Get("FEC_UNB"));
                }
            }
        }

        if (OptionProcessing == ListSelection && OptionToDisplay != REDEFINE_NO_ACTION && OptionToDisplay != REDEFINE_COMBO)
        {
            OptionToChange = OptionToDisplay;

            if (m_EditingControlOptions)
            {
                static bool8 ColourSwitch = false;
                static UInt32 LastFlash = 0;

                if (GETTIMEINMILLISECONDS() - LastFlash > REDEFINE_FLASH_TIME)
                {
                    ColourSwitch = !ColourSwitch;
                    LastFlash = GETTIMEINMILLISECONDS();
                }

                if (ColourSwitch)
                {
                    CFont::SetColor(CRGBA(0, 0, 0, 255));
                    NoOptionSetText = TheText.Get("FEC_QUE");

                    if (!bOppositeScreen)
                        CFont::PrintString(x_pos, CurrentYPos, NoOptionSetText);
                }

                if (!m_DeleteAllBoundControls)
                    DisplayHelperText((char *)"FET_RIG");
                else
                    DisplayHelperText((char *)"FET_CIG");

                CanBeDefined = true;
            }
            else
            {
                DisplayHelperText((char *)"FET_CIG");
                CanBeDefined = false;
                m_DeleteAllBoundControls = false;
            }
        }
        else if (OptionProcessing == ListSelection)
            DisplayHelperText((char *)"FET_EIG");

        OptionProcessing++;

        CurrentYPos = StretchY(StartingYPos + OptionProcessing * NewLineSize);
    }
}

// PC's: the keyboard is read through CPad's key states rather than Android's LIB_KeyboardIsDown, the analogue stick
// moves the selection too, max_list_items comes from a switch on RedefiningControls, and Return only counts
// when m_field30 is negative (no CMenuSystem menu)
void CMenuManager::RedefineScreenUserInput(bool8 *EnterMenuOption, bool8 *GoBackOneMenu)
{
    if (m_EditingControlOptions)
        return;

    uint8 max_list_items;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        switch (RedefiningControls)
        {
        case REDEFINE_FOOT:
            if (!m_ControlMethod)
                max_list_items = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
            else
                max_list_items = NUM_REDEFINE_FOOT_ACTIONS;
            break;
        case REDEFINE_CAR:
            max_list_items = NUM_REDEFINE_CAR_ACTIONS;
            break;
        }
    }

    if ((CPad::GetPad(0)->GetReturnJustDown() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
    {
        DisplayTheMouse = false;
        *EnterMenuOption = true;
    }

    if (CPad::GetPad(0)->GetBackspaceJustDown() && CurrentScreen == SCR_CONTROLLER_REDEFINE && !JustExitedRedefine)
    {
        MouseInBounds = NO_SELECTION;
        m_EditingControlOptions = true;
        m_bJustEnteredOption = true;
        m_DeleteAllBoundControls = true;
        pControlEdit = &m_KeyPressedCode;
    }
    else
        JustExitedRedefine = false;

    static UInt32 LastPressed;

    if (GETTIMEINMILLISECONDS() - LastPressed > MENU_KEY_REPEAT_TIME)
    {
        for (Int8 counta = 0; counta < NUM_MENU_KEYS; counta++)
            key_pressed[counta] = false;

        LastPressed = GETTIMEINMILLISECONDS();
    }

    bool8 CursorMovement = false;

    if (CPad::GetPad(0)->NewKeyState.kUP || CPad::GetPad(0)->GetAnaloguePadUp() || CPad::GetPad(0)->DPadUpJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement)
    {
        if (!key_pressed[MENU_KEY_UP])
        {
            key_pressed[MENU_KEY_UP] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == 0)
                ListSelection = max_list_items - 1;
            else if (ListSelection > 0)
                ListSelection--;
        }
    }
    else
        key_pressed[MENU_KEY_UP] = false;

    CursorMovement = false;

    if (CPad::GetPad(0)->NewKeyState.kDOWN || CPad::GetPad(0)->GetAnaloguePadDown() ||
        CPad::GetPad(0)->DPadDownJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = false;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        CursorMovement = true;
        DisplayTheMouse = true;
    }

    if (CursorMovement)
    {
        if (!key_pressed[MENU_KEY_DOWN])
        {
            key_pressed[MENU_KEY_DOWN] = true;
            LastPressed = GETTIMEINMILLISECONDS();

            if (ListSelection == max_list_items - 1)
                ListSelection = 0;
            else if (ListSelection < max_list_items - 1)
                ListSelection++;
        }
    }
    else
        key_pressed[MENU_KEY_DOWN] = false;

    if (CPad::GetPad(0)->GetEscapeJustDown() || CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        DisplayTheMouse = false;
        *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == BACK_MENU_ITEM)
            *GoBackOneMenu = true;
    }

    if (CPad::GetPad(0)->GetLeftMouseButtonJustDown())
    {
        if (MouseInBounds == GAME_SELECTION)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
            MouseInBounds = GAME_CLICK_SELECTION;
        }
    }

    if (*GoBackOneMenu)
    {
        if (MenuIsAbleToQuit)
        {
            // check the other screen's controls too: bOppositeScreen counts its unbound actions without drawing
            RedefiningControls = !RedefiningControls;

            DrawControllerBound(REDEFINE_LIST_Y, true);

            if (!MenuIsAbleToQuit)
                DisplayWarningScreenForUnboundControls =
                    !RedefiningControls ? REDEFINE_ERROR_UNBOUND_FOOT : REDEFINE_ERROR_UNBOUND_VEHICLE;
        }
        else
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_GENERAL;
    }
}

void CMenuManager::DrawControllerSetupScreen()
{
    char *ControllerList[NUM_OF_CLASSIC_ACTIONS + 1];  // NULL-terminated

    ControllerList[CONT_FIRE] = TheText.Get("FEC_FIR");
    ControllerList[CONT_FIRE_ALT] = TheText.Get("FEC_FIA");
    ControllerList[CONT_NEXT_WEP] = TheText.Get("FEC_NWE");
    ControllerList[CONT_PREV_WEP] = TheText.Get("FEC_PWE");

    if (RedefiningControls == REDEFINE_FOOT)
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_FOR");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BAC");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_COY");
    }
    else
    {
        ControllerList[CONT_FORWARD] = TheText.Get("FEC_ACC");
        ControllerList[CONT_BACKWARD] = TheText.Get("FEC_BRA");
        ControllerList[CONT_CONVERSATION_YES] = TheText.Get("FEC_TSK");
    }

    ControllerList[CONT_LEFT] = TheText.Get("FEC_LEF");
    ControllerList[CONT_RIGHT] = TheText.Get("FEC_RIG");
    ControllerList[CONT_UP] = TheText.Get("FEC_PLU");
    ControllerList[CONT_DOWN] = TheText.Get("FEC_PLD");
    ControllerList[CONT_CONVERSATION_NO] = TheText.Get("FEC_CON");
    ControllerList[CONT_GROUP_CONTROL_FWD] = TheText.Get("FEC_GPF");
    ControllerList[CONT_GROUP_CONTROL_BWD] = TheText.Get("FEC_GPB");
    ControllerList[CONT_ZOOM_IN] = TheText.Get("FEC_ZIN");
    ControllerList[CONT_ZOOM_OUT] = TheText.Get("FEC_ZOT");
    ControllerList[CONT_VEHICLE_ENTER_EXIT] = TheText.Get("FEC_EEX");
    ControllerList[CONT_CHANGE_RADIO_STATION_UP] = TheText.Get("FEC_RSC");
    ControllerList[CONT_CHANGE_RADIO_STATION_DN] = TheText.Get("FEC_RSP");
    ControllerList[CONT_RADIO_TRACK_SKIP] = TheText.Get("FEC_RTS");
    ControllerList[CONT_HORN] = TheText.Get("FEC_HRN");
    ControllerList[CONT_SUBMISSIONS] = TheText.Get("FEC_SUB");
    ControllerList[CONT_CAMERA] = TheText.Get("FEC_CMR");
    ControllerList[CONT_JUMPING] = TheText.Get("FEC_JMP");
    ControllerList[CONT_SPRINT] = TheText.Get("FEC_SPN");
    ControllerList[CONT_HANDBRAKE] = TheText.Get("FEC_HND");
    ControllerList[CONT_TARGET] = TheText.Get("FEC_TAR");
    ControllerList[CONT_DUCK] = TheText.Get("FEC_CRO");
    ControllerList[CONT_ANSWER_PHONE] = TheText.Get("FEC_ANS");
    ControllerList[CONT_WALK] = TheText.Get("FEC_PDW");
    ControllerList[CONT_TURRETLEFT] = TheText.Get("FEC_TFL");
    ControllerList[CONT_TURRETRIGHT] = TheText.Get("FEC_TFR");
    ControllerList[CONT_TURRETUP] = TheText.Get("FEC_TFU");
    ControllerList[CONT_TURRETDOWN] = TheText.Get("FEC_TFD");
    ControllerList[CONT_LOOKBEHIND] = TheText.Get("FEC_LBA");
    ControllerList[CONT_MOUSELOOK] = TheText.Get("FEC_VML");
    ControllerList[CONT_LOOKLEFT] = TheText.Get("FEC_LOL");
    ControllerList[CONT_LOOKRIGHT] = TheText.Get("FEC_LOR");
    ControllerList[CONT_1RST_PERSON_LOOK_DN] = TheText.Get("FEC_LUD");
    ControllerList[CONT_1RST_PERSON_LOOK_UP] = TheText.Get("FEC_LDU");
    ControllerList[CONT_CAM_CENTRE] = TheText.Get("FEC_CEN");
    ControllerList[NUM_OF_CLASSIC_ACTIONS] = NULL;

    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScale(StretchX(0.9f), StretchY(1.7f));
    CFont::SetEdge(0);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
    CFont::SetOrientation(FO_RIGHT);

    if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
        CFont::PrintString(RsGlobal.screenWidth - StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_SCN"));
    else
        CFont::PrintString(RsGlobal.screenWidth - StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CCN"));

    CFont::SetOrientation(FO_LEFT);

    uint8 NewLineSize;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        CFont::PrintString(StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CFT"));

        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            NewLineSize = REDEFINE_LINE_SIZE_FOOT;
        else
            NewLineSize = REDEFINE_LINE_SIZE_FOOT_JOYPAD;
        break;
    case REDEFINE_CAR:
        CFont::PrintString(StretchX(48.0f), StretchY(11.0f), TheText.Get("FET_CCR"));
        NewLineSize = REDEFINE_LINE_SIZE_CAR;
        break;
    }

    CSprite2d::DrawRect(CRect(StretchX(20.0f), StretchY(50.0f), RsGlobal.screenWidth - StretchX(20.0f),
                              RsGlobal.screenHeight - StretchY(50.0f)),
                        CRGBA(49, 101, 148, 100));

    uint8 ypos = 0;

    int max_action;

    switch (RedefiningControls)
    {
    case REDEFINE_FOOT:
        if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
            max_action = NUM_REDEFINE_FOOT_ACTIONS_MOUSE;
        else
            max_action = NUM_REDEFINE_FOOT_ACTIONS;
        break;
    case REDEFINE_CAR:
        max_action = NUM_REDEFINE_CAR_ACTIONS;
        break;
    }

    for (uint8 i = 0; i < max_action; i++)
    {
        if (!m_EditingControlOptions && MousePosX > StretchX(20.0f) && MousePosX < StretchX(600.0f) &&
            MousePosY > StretchY(ypos * NewLineSize + REDEFINE_LIST_Y) &&
            MousePosY < StretchY(ypos * NewLineSize + NewLineSize + REDEFINE_LIST_Y))
        {
            CurrentMouseOption = i;

            if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
                ListSelection = i;

            if (MouseInBounds == GAME_CLICK_SELECTION)
            {
                if (i == ListSelection)
                {
                    MouseInBounds = NO_SELECTION;
                    m_EditingControlOptions = true;
                    m_bJustEnteredOption = true;
                    pControlEdit = &m_KeyPressedCode;
                }
            }
            else
                MouseInBounds = NO_SELECTION;
        }

        // the same colour either way, as in the original
        if (ypos != ListSelection)
            CFont::SetColor(CRGBA(74, 90, 107, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        CFont::SetScale(StretchX(0.4f), StretchY(0.6f));
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetWrapx(RsGlobal.screenWidth + StretchX(100.0f));

        switch (RedefiningControls)
        {
        case REDEFINE_FOOT:
            CFont::PrintString(StretchX(40.0f), StretchY(ypos * NewLineSize + REDEFINE_LIST_Y),
                               ControllerList[ControllerActionsAvailableOnFoot[i]]);
            break;
        case REDEFINE_CAR:
            CFont::PrintString(StretchX(40.0f), StretchY(ypos * NewLineSize + REDEFINE_LIST_Y),
                               ControllerList[ControllerActionsAvailableInCar[i]]);
            break;
        }

        ypos++;
    }

    DrawControllerBound(REDEFINE_LIST_Y, false);

    if (!m_EditingControlOptions)
    {
        CFont::SetScale(StretchX(0.7f), StretchY(1.0f));

        if (MousePosX < StretchX(35.0f) + StretchX(CFont::GetStringWidth(TheText.Get("FEDS_TB"), true, false)) &&
            MousePosX > StretchX(15.0f) && MousePosY > RsGlobal.screenHeight - StretchY(33.0f) &&
            MousePosY < RsGlobal.screenHeight - StretchY(10.0f))
            MouseInBounds = BACK_MENU_ITEM;
        else if (MousePosX > StretchX(20.0f) && MousePosX < StretchX(600.0f) && MousePosY > StretchY(48.0f) &&
                 MousePosY < RsGlobal.screenHeight - StretchY(33.0f))
            MouseInBounds = GAME_SELECTION;
        else
            MouseInBounds = NO_SELECTION;
    }

    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetEdge(0);
    CFont::SetColor(CRGBA(74, 90, 107, 255));
    CFont::PrintString(StretchX(33.0f), RsGlobal.screenHeight - StretchY(38.0f), TheText.Get("FEDS_TB"));
}

void CMenuManager::UserInput()
{
    if (DisplayWarningScreenForUserTrackScanning || DisplayWarningScreenForUnboundControls)
        return;

    Int8 LeftRight;
    bool8 GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu;

    GoDownMenu = GoUpMenu = EnterMenuOption = GoBackOneMenu = false;

    if (!DisplayTheMouse && oldMousePosX && oldMousePosY)
    {
        if (oldMousePosX != MousePosX || oldMousePosY != MousePosY)
            DisplayTheMouse = true;
    }

    static Int8 oldOption = FRONTEND_NONE;
    static Int8 oldMouseOption = FRONTEND_NONE;

    oldOption = CurrentOption;

    for (Int8 OptionLoop = 0; OptionLoop < NUM_MENU_ENTRIES; OptionLoop++)
    {
        // an option the mouse can pick: not MENUOPT_NONE or a MENU_SUBTITLE
        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENUOPT_NONE &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_SUBTITLE)
        {
            Int32 text_size = CFont::GetStringWidth(
                TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName), true, false);

            if (MousePosY > StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY) &&
                MousePosY < StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY + MENU_OPTION_HOVER_HEIGHT))
            {
                static Int32 oldScreen = CurrentScreen;

                oldMouseOption = CurrentMouseOption;
                CurrentMouseOption = OptionLoop;

                if (oldMousePosX && oldMousePosY && (oldMousePosX != MousePosX || oldMousePosY != MousePosY))
                {
                    CurrentOption = OptionLoop;
                    DisplayTheMouse = true;
                }

                switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
                {
                case MENUOPT_SLIDER_BRIGHTNESS:
                case MENUOPT_SLIDER_MUSICVOLUME:
                case MENUOPT_SLIDER_SFXVOLUME:
                case MENUOPT_SLIDER_LOD:
                case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                    break;
                default:
                    MouseInBounds = STANDARD_MENU_ITEM;
                    break;
                }
                break;
            }
            else
            {
                if (DisplayTheMouse)
                {
                    CurrentMouseOption = oldOption;
                    CurrentOption = oldOption;
                }
            }
        }
    }

    if (DisplayTheMouse && oldOption != CurrentOption)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENU_SUBTITLE)
        {
            CurrentOption++;
            CurrentMouseOption++;
        }

        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
    }

    oldMousePosX = MousePosX;
    oldMousePosY = MousePosY;

    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;

    // the 4:3 front end in the middle (#5554, drawMenu): the pointer's place on PC's stretched
    // screen the menus are laid out on
    if (CDraw::GetWideScreenScale() > 1.0f)
        MousePosX = (Int32)((WinMousePosX - RsGlobal.screenWidth * (1.0f - 1.0f / CDraw::GetWideScreenScale()) * 0.5f) *
                            CDraw::GetWideScreenScale());

    if (MousePosX < 0)
        MousePosX = 0;
    if (MousePosX > RsGlobal.screenWidth)
        MousePosX = RsGlobal.screenWidth;
    if (MousePosY < 0)
        MousePosY = 0;
    if (MousePosY > RsGlobal.screenHeight)
        MousePosY = RsGlobal.screenHeight;

    LeftRight = 0;

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (!DisplayWarningScreenForUnboundControls)
            RedefineScreenUserInput(&EnterMenuOption, &GoBackOneMenu);
    }
    else
    {
        if (GetNumberOfMenuOptions() > 1)
        {
            AdditionalOptionInput(&GoUpMenu, &GoDownMenu);

            if (CheckFrontEndDownInput())
            {
                DisplayTheMouse = false;
                GoDownMenu = true;
            }
            else if (CheckFrontEndUpInput())
            {
                DisplayTheMouse = false;
                GoUpMenu = true;
            }
        }

        if (CurrentOption == 0 && CurrentScreen == SCR_PAUSEMENU)
        {
            if ((CPad::GetPad(0)->GetReturnJustUp() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustUp())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }
        else
        {
            if ((CPad::GetPad(0)->GetReturnJustDown() && m_field30 < 0) || CPad::GetPad(0)->ButtonCrossJustDown())
            {
                DisplayTheMouse = false;
                EnterMenuOption = true;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustUp())
        {
            switch (MouseInBounds)
            {
            case STANDARD_MENU_ITEM:
                if (CurrentScreen == SCR_MAP)
                {
                    if (MousePosY > StretchY(MAP_WINDOW_BOTTOM))
                        EnterMenuOption = true;
                }
                else if (DisplayTheMouse)
                    EnterMenuOption = true;
                break;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonOn())
        {
            switch (MouseInBounds)
            {
            case BRIGHTNESS_UP_MENU_ITEM:
            case LOD_UP_MENU_ITEM:
            case MUSVOL_UP_MENU_ITEM:
            case SFXVOL_UP_MENU_ITEM:
            case MS_SPD_UP_MENU_ITEM:
                CheckSliderMovement(1);
                break;
            case BRIGHTNESS_DN_MENU_ITEM:
            case LOD_DN_MENU_ITEM:
            case MUSVOL_DN_MENU_ITEM:
            case SFXVOL_DN_MENU_ITEM:
            case MS_SPD_DN_MENU_ITEM:
                CheckSliderMovement(-1);
                break;
            }
        }

        if (CPad::GetPad(0)->GetLeftMouseButtonJustDown() || CPad::GetPad(0)->GetLeftArrowJustDown() ||
            CPad::GetPad(0)->GetRightArrowJustDown() || CPad::GetPad(0)->DPadLeftJustDown() ||
            CPad::GetPad(0)->DPadRightJustDown() || CPad::GetPad(0)->GetAnaloguePadLeft() ||
            CPad::GetPad(0)->GetAnaloguePadRight() || CPad::GetPad(0)->GetMouseWheelForwardJustDown() ||
            CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SLIDER_SFXVOLUME:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_NOISE_TEST, 0.0f, 1.0f);
                break;
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                break;
            }
        }

        if (CPad::GetPad(0)->ButtonTriangleJustDown() || CPad::GetPad(0)->GetEscapeJustDown())
        {
            if (CurrentScreen != SCR_MAINMENU && CurrentScreen != SCR_PAUSEMENU && CurrentScreen != SCR_SAVEGAMELIST &&
                CurrentScreen != SCR_SAVE_AND_CHEAT_SCR && CurrentScreen != SCR_SAVE_WARNING_SCR &&
                CurrentScreen != SCR_DELETE_WARNING && CurrentScreen != SCR_QUITTING_TO_OS)
            {
                DisplayTheMouse = false;
                GoBackOneMenu = true;
            }
        }

        if (GoDownMenu || GoUpMenu || EnterMenuOption)
            GoBackOneMenu = false;
    }

    // the original calls GetPad(0) twice for the walk input, as calling the static GetPad through a pad does.
    // Android calls LIB_KeyboardIsDown for the arrow keys here. Both arrows are read through GetPad(0), as
    // ControllerConfig.cpp reads the keys: the original has no copy of an inline CPad::GetLeftArrow (#3901, #811)
    if (CPad::GetPad(0)->NewKeyState.kLEFT || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() < 0 ||
        CPad::GetPad(0)->DPadLeftDown())
    {
        static UInt32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > MENU_KEY_REPEAT_TIME)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCROLL_STATS:
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_SFXVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                LeftRight = -1;
                break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }
    else if (CPad::GetPad(0)->NewKeyState.kRIGHT || CPad::GetPad(0)->GetPad(0)->GetPedWalkLeftRight() > 0 ||
             CPad::GetPad(0)->DPadRightDown())
    {
        static UInt32 LastKeyPress;

        if (GETTIMEINMILLISECONDS() - LastKeyPress > MENU_KEY_REPEAT_TIME)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_SCROLL_STATS:
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_SFXVOLUME:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                LeftRight = 1;
                break;
            }
            LastKeyPress = GETTIMEINMILLISECONDS();
        }
    }

    if (CPad::GetPad(0)->GetMouseWheelForwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = 1;
    }
    else if (CPad::GetPad(0)->GetMouseWheelBackwardJustDown())
    {
        if (CurrentScreen != SCR_MAP)
            LeftRight = -1;
    }

    if (CheckFrontEndRightInput())
    {
        DisplayTheMouse = false;
        LeftRight = 1;
    }
    else if (CheckFrontEndLeftInput())
    {
        DisplayTheMouse = false;
        LeftRight = -1;
    }

    // PC only: a click for the options that change with left and right on the settings screens
    if (LeftRight)
    {
        if (CurrentScreen == SCR_AUDIO || CurrentScreen == SCR_AUDIO_MP3 || CurrentScreen == SCR_DISPLAY ||
            CurrentScreen == SCR_DISPLAY_ADVANCED || CurrentScreen == SCR_CONTROLLER_CONFIG_PC ||
            CurrentScreen == SCR_CONTROLLER_MOUSESETTINGS)
        {
            switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
            {
            case MENUOPT_BACK:
            case MENUOPT_JUMP:
            case MENUOPT_JUMP_MOUSEJOYPAD:
            case MENUOPT_JUMP_CONTROLS_FOOT:
            case MENUOPT_JUMP_CONTROLS_CAR:
            case MENUOPT_SLIDER_BRIGHTNESS:
            case MENUOPT_SLIDER_MUSICVOLUME:
            case MENUOPT_SLIDER_SFXVOLUME:
            case MENUOPT_CHANNEL:
            case MENUOPT_DEFAULT:
            case MENUOPT_SLIDER_LOD:
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                break;
            default:
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                break;
            }
        }
    }

    ProcessUserInput(GoDownMenu, GoUpMenu, EnterMenuOption, GoBackOneMenu, LeftRight);
}
