// text.h, then Pad.h, ahead of Frontend.h (include order fitted to the original's layout, maintainer's ruling
// 2026-11-28 12:43Z, #3750): the original's copies of text.h's inlines come before Pad.h's (572d70-572d80, then
// 572d90), and of the two held header bodies Pad.h's CMousePointerStateHelper() (574330) comes out ahead of Frontend.h's
// GETTIMEINMILLISECONDS (574340). cl 13 writes held bodies in the order it parsed them, so Pad.h is read first (#4475)
#include "../Text/text.h"
#include "../Core/Pad.h"
#include "Frontend.h"
// ahead of what brings in handlingMgr.h, as the original's .bss has Camera.h's MIN_HORIZONTAL_ACCEL first
#include "../Core/Camera.h"
#include "Menus.h"
#include "../Audio/AEAudioUtility.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/RadioStations.h"
#include "../Control/cheat.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Control/script.h"
#include "../Core/zones.h"
#include "../Core/user.h"
#include "../Effects/fx.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Peds/PlayerPed.h"
#include "Radar.h"
#include "menusystem.h"
#include "hud.h"
#include "hud_colour.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
// Was FAKEMATCH #2915; accepted as class ST under the naming rule and ruling 1, maintainer 2026-11-20 on #3296. It sits
// in Frontend.cpp's run of header inline copies (fm7), after Pad.h's GetRightMouseButtonJustDown, so it's most likely a
// header inline this file used. EmptyFrontendFunction2 is written as a free function with an invented name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here. (Its
// neighbour at 572d90 was CMousePointerStateHelper::Init's copy, Pad.h.) It's defined here, ahead of
// GenericGameStorage.h, as cl writes a function where its body is parsed: the original's run has
// CGenericGameStorage::GetSlot's copy (572eb0) after it (definition order fitted to the original's layout, untagged:
// maintainer's ruling 2026-11-28 12:43Z, #3750; #3751 wp5)
void EmptyFrontendFunction2() // real name unknown: an empty function nothing calls (was sub_572E90)
{
}
// Renderer.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CRenderer::SetLodDistanceScale's copy (572ea0), after EmptyFrontendFunction2 and ahead of GetSlot
#include "../Core/Renderer.h"
#include "../SaveLoad/GenericGameStorage.h"
#include "../SaveLoad/pcsave.h"
#include "../Text/messages.h"
#include "../Vehicles/Vehicle.h"
#include "../skeleton/skeleton.h"
#include "../win/osw.h"
#include "../win/win.h"  // PSGLOBAL: PadStartJustDown's pad 0 (dinput.h comes through Frontend.h)
#include "../../../port/psp/platform/pads.h"  // PortPadsActive: the Windows exes' pads are SDL's (#4427, pad1)
#include "../RwStuff/TexturePool.h"
#include <stdio.h>
#include <string.h>
#include "../Control/replay.h"

#include "../Core/Main.h"

// Android's strcasecmp calls, by the CRT's own name: General.h's strcasecmp is the old name, which only the
// original's files before AnimManager.cpp, its first direct reference, call (#3752)

#include "../Audio/AEUserRadioTrackManager.h"

// The numbers left bare in this file (#4452) are the menus' layout: places and sizes on the DEFAULT_HUD_WIDTH x
// DEFAULT_HUD_HEIGHT screen that StretchX/StretchY scale, font scales, CRGBA components and full alpha, and fade steps,
// each used once or twice; Android's Frontend.cpp writes them as literals too, so no name is known for them.
// Frontend.h names the ones the menus share (MENU_*, SLIDER_*).

// Android defines MousePointerStateHelper here, ahead of FrontEndMenuManager (the original's .bss has them in that order).
// Its empty constructor's copy is 574330.
// Android's: Camera.cpp and train.cpp read it, and the original has it first in the file's .bss (ba6728)
bool gbModelViewer;
CMousePointerStateHelper MousePointerStateHelper;
CMenuManager FrontEndMenuManager;

// the sprites' texture and mask names (0x8cdf28), Android's
char *FrontEndFilenames[SPRITEI_MAX_NUM][2] = {
    {"arrow", "arrowA"},
    {"radio_playback", ""},
    {"radio_krose", ""},
    {"radio_KDST", ""},
    {"radio_bounce", ""},
    {"radio_SFUR", ""},
    {"radio_RLS", ""},
    {"radio_RADIOX", ""},
    {"radio_csr", ""},
    {"radio_kjah", ""},
    {"radio_mastersounds", ""},
    {"radio_WCTR", ""},
    {"radio_TPLAYER", ""},
    {"back2", ""},
    {"back3", ""},
    {"back4", ""},
    {"back5", ""},
    {"back6", ""},
    {"back7", ""},
    {"back8", ""},
    {"map", ""},
    {"back8_top", ""},
    {"back8_right", ""},
    {"mouse", "mousea"},
    {"crosshair", "crosshaira"},
};


// Android's place, ahead of Initialise. It calls SetDefaultPreferences, defined further down, so cl holds it, and it
// comes out after SmallMessageScreen and the held copies of CMousePointerStateHelper() and GETTIMEINMILLISECONDS,
// ahead of Initialise, as the original has it (574350) (#3751 fea)
CMenuManager::CMenuManager()
{
    CurrentPadInUse = 0;
    m_field1ade = false;
    m_DeleteAllNextDefine = false;
    m_DeleteAllBoundControls = false;
    m_PrefsSubSystem = 0;
    SetDefaultPreferences(SCR_DISPLAY_ADVANCED);
    SetDefaultPreferences(SCR_CONTROLLER_CONFIG_PC);
    m_fieldec = NULL;
    pControlEdit = NULL;
    m_field1ae8 = false;
    OS_Language = LANG_ENGLISH;
    m_PrefsLastUserTrackID = 0;
#if defined(PLATFORM_PSP)
    // the PSP has a pad and no mouse: the joypad's controls and cameras (the right stick turns the on-foot and the cars' cameras, R1 locks on), not PC's mouse camera
    m_ControlMethod = CONTROL_METHOD_JOYPAD;
    CCamera::m_bUseMouse3rdPerson = false;
#else
    m_ControlMethod = 0;
    CCamera::m_bUseMouse3rdPerson = true;
#endif
    ListSelection = 0;
    m_MainMenu = true;
    MousePosX = WinMousePosX;
    MousePosY = WinMousePosY;
    oldMousePosX = 0;
    oldMousePosY = 0;
    DisplayTheMouse = false;
    MouseInBounds = NO_SELECTION;
    m_field2c = 0;
    bPauseWhenInWidescreen = false;
    SetDefaultPreferences(SCR_AUDIO);
    SetDefaultPreferences(SCR_DISPLAY);
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_field5a = false;
    m_field5b = false;
    bFrontEnd_ReloadObrTxtGxt = false;
    m_PrefsLanguage = LANGUAGE_ENGLISH;
    m_PrefsKeyboardLanguage = LANGUAGE_ENGLISH;
    m_previousLanguage = LANGUAGE_ENGLISH;
    m_SystemLanguage = LANGUAGE_ENGLISH;
    m_DisplayControllerOnFoot = false;
    m_field32 = false;
    m_field33 = false;
    m_field5c = false;
    m_field5f = false;
    WantsToLoad = false;
    m_fieldf4 = false;
    m_field4 = STATS_SCROLL_SPEED_NORMAL;
    m_field0 = true;
    m_KeyPressedCode = -1;
    m_PrefsUseVibration = true;
    NEW_MAP_SCALE = MAP_MIN_SCALE;
    MAP_OFFSET_X = MAP_CENTRE_X;
    MAP_OFFSET_Y = MAP_CENTRE_Y;
}

void CMenuManager::Initialise()
{
    CurrentPadInUse = 0;
    TimeToStopPadShaking = 0;
    CurrentOption = 0;
    m_field15f = 0;
    if (m_field1ade)
    {
        RwD3D9ChangeMultiSamplingLevels(m_PrefsAntiAliasing);
        CSettings__SetCurrentVideoMode(m_PrefsResolution);
        m_field1ade = false;
    }
    CentreMousePointer();
    DisplayTheMouse = false;
    BriefDisplay = NUM_BRIEFS_SHOWN - 1;
    NEW_MAP_SCALE = MAP_MAX_SCALE;

    float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
    CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
    if (map_limit_left > 0.0f)
        MAP_OFFSET_X -= map_limit_left;
    if (map_limit_right < DEFAULT_HUD_WIDTH)
        MAP_OFFSET_X += DEFAULT_HUD_WIDTH - map_limit_right;
    if (map_limit_top > 0.0f)
        MAP_OFFSET_Y -= map_limit_top;
    if (map_limit_bottom < DEFAULT_HUD_HEIGHT)
        MAP_OFFSET_Y += DEFAULT_HUD_HEIGHT - map_limit_bottom;
    CRadar::SetMapCentreToPlayerCoords();

    CPad::StopPadsShaking();
    if (!m_fieldf4)
    {
        CurrentScreen = SCR_MAIN;
        InOptionsMenu = true;
        oldMousePosX = 0;
        oldMousePosY = 0;
        DisplayTheMouse = false;
    }
    m_PrefsRadioStation = AudioEngine.GetCurrentRadioStationID();
    m_field30 = MENU_NONE;
    CFileMgr::SetDir("");
    PcSaveHelper.PopulateSlotInfo();
    CTimer::StartUserPause();
}

void CMenuManager::LoadAllTextures()
{
    int32 FrontEndTxdId = -1;

    if (TexturesLoaded)
        return;

    CTimer::Stop();
    CStreaming::MakeSpaceFor(FRONTEND1_TXD_SIZE);
    CStreaming::ImGonnaUseStreamingMemory();
    CGame::TidyUpMemory(false, true);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend1");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN1.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    CStreaming::MakeSpaceFor(FRONTEND_PC_TXD_SIZE);
    CStreaming::ImGonnaUseStreamingMemory();
    CGame::TidyUpMemory(false, true);
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend_pc");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN_pc.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
    CStreaming::ImGonnaUseStreamingMemory();
    CTxdStore::PushCurrentTxd();
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    if (FrontEndTxdId == -1)
        FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
    CTxdStore::LoadTxd(FrontEndTxdId, "MODELS\\FRONTEN2.TXD");
    CTxdStore::AddRef(FrontEndTxdId);
    CTxdStore::SetCurrentTxd(FrontEndTxdId);
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
    {
        FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
        FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
    }
    CTxdStore::PopCurrentTxd();
    CStreaming::IHaveUsedStreamingMemory();

    TexturesLoaded = true;
    CTimer::Update();
}

void CMenuManager::UnloadTextures()
{
    int32 FrontEndTxdId;

    if (!TexturesLoaded)
        return;

    SwapTexturesRound(false);
    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend1");
    for (int32 Counter = SPRITEI_MENU_ARROW; Counter < SPRITEI_MENU_BACKGROUND2; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend_pc");
    for (int32 Counter = SPRITEI_MOUSE_POINTER; Counter < SPRITEI_MAX_NUM; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
    for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        FrontEndSprites[Counter].Delete();
    CTxdStore::RemoveTxd(FrontEndTxdId);

    TexturesLoaded = false;
}

void CMenuManager::SwapTexturesRound(bool8 loadMap)
{
    static bool8 TexturesSwapped;
    if (TexturesSwapped == loadMap)
        return;
    TexturesSwapped = loadMap;

    int32 FrontEndTxdId;

    if (!loadMap && CTxdStore::FindTxdSlot("frontend3"))
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND2_TXD_SIZE);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend2");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN2.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
        CTxdStore::PopCurrentTxd();
        CStreaming::IHaveUsedStreamingMemory();
    }
    else
    {
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend2");
        for (int32 Counter = SPRITEI_MENU_BACKGROUND2; Counter < SPRITEI_MENU_BACKGROUND8_A; Counter++)
            FrontEndSprites[Counter].Delete();
        CTxdStore::RemoveTxd(FrontEndTxdId);

        CStreaming::MakeSpaceFor(FRONTEND3_TXD_SIZE);
        CStreaming::ImGonnaUseStreamingMemory();
        CTxdStore::PushCurrentTxd();
        FrontEndTxdId = CTxdStore::FindTxdSlot("frontend3");
        if (FrontEndTxdId == -1)
            FrontEndTxdId = CTxdStore::AddTxdSlot("frontend3");
        CTxdStore::LoadTxd(FrontEndTxdId, "MODELS/FRONTEN3.TXD");
        CTxdStore::AddRef(FrontEndTxdId);
        CTxdStore::SetCurrentTxd(FrontEndTxdId);
        for (int32 Counter = SPRITEI_MENU_BACKGROUND8_A; Counter < SPRITEI_MOUSE_POINTER; Counter++)
        {
            FrontEndSprites[Counter].SetTexture(FrontEndFilenames[Counter][0], FrontEndFilenames[Counter][1]);
            FrontEndSprites[Counter].SetAddressing(rwTEXTUREADDRESSCLAMP);
        }
        CTxdStore::PopCurrentTxd();
        CStreaming::IHaveUsedStreamingMemory();
    }
}

void CMenuManager::InitialiseChangedLanguageSettings(bool ReInitControls)
{
    if (bFrontEnd_ReloadObrTxtGxt)
    {
        bFrontEnd_ReloadObrTxtGxt = false;
        CTimer::Stop();
        Char MissionTextToReload[8];
        TheText.GetNameOfLoadedMissionText(MissionTextToReload);
        if (CGame::bMissionPackGame > 0)
            TheText.Load(true);
        else
            TheText.Load(false);
        if (MissionTextToReload[0])
            TheText.LoadMissionText(MissionTextToReload);
        CTimer::Update();

        if (m_SystemLanguage != LANGUAGE_FRENCH && m_SystemLanguage != LANGUAGE_GERMAN)
        {
            switch (m_PrefsLanguage)
            {
            case LANGUAGE_ENGLISH:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_FRENCH:
                CLocalisation::SetFrenchGame();
                break;
            case LANGUAGE_GERMAN:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_ITALIAN:
                CLocalisation::SetNormalGame();
                break;
            case LANGUAGE_SPANISH:
                CLocalisation::SetNormalGame();
                break;
            }
        }
        if (m_SystemLanguage == LANGUAGE_FRENCH)
            CLocalisation::SetFrenchGame();
        if (ReInitControls)
            ControlsManager.ReinitControls();
    }
}

void CMenuManager::DrawFrontEnd()
{
    if (m_field32)
        return;

    CFont::SetAlphaFade(255.0f);
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    SetFrontEndRenderStates();
    MenuIsAbleToQuit = true;
    if (AudioEngine.IsRadioRetuneInProgress())
        MenuIsAbleToQuit = false;
    if (CurrentScreen == SCR_MAIN)
    {
        if (m_MainMenu)
            CurrentScreen = SCR_MAINMENU;
        else
            CurrentScreen = SCR_PAUSEMENU;
    }
    if (CurrentOption == 0 && aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        CurrentOption = 1;
    DrawBackground();
}

void CMenuManager::DrawBackground()
{
    if (!TexturesLoaded)
        return;

    static uint8 backgroundToDraw;

    switch (CurrentScreen)
    {
    case SCR_MAP:
    case SCR_CONTROLLER_REDEFINE:
        backgroundToDraw = 0;
        break;
    case SCR_BRIEF:
    case SCR_LOADGAME:
    case SCR_DELETEGAME:
    case SCR_SAVEGAMELIST:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND2;
        break;
    case SCR_GAME:
    case SCR_AUDIO_MP3:
    case SCR_OPTIONS:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND3;
        break;
    case SCR_STATS:
    case SCR_LANGUAGE:
    case SCR_QUIT:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND4;
        break;
    case SCR_CONTROLLER_CONFIG_PC:
    case SCR_CONTROLLER_MOUSESETTINGS:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND6;
        break;
    case SCR_AUDIO:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND5;
        break;
    case SCR_DISPLAY:
    case SCR_DISPLAY_ADVANCED:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND7;
        break;
    default:
        backgroundToDraw = SPRITEI_MENU_BACKGROUND8;
        break;
    }

    CRect BackGroundBox;
    if (backgroundToDraw)
    {
        // one case per background, in the enum's order: the five identical rectangles come out with the screen width in
        // ecx, eax, edx, edx and ecx, as cl's scratch registers rotate from one block to the next, so only 2 and 7, 4
        // and 6, and the ends of 3 and 8 are the same code (docs/symptoms/2026-11-13-0350-identical-case-bodies-*)
        switch (backgroundToDraw)
        {
        case SPRITEI_MENU_BACKGROUND2:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND3:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND4:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND5:
            BackGroundBox = CRect(RsGlobal.screenWidth / 2 - StretchX(128.0f), 0.0f,
                                  RsGlobal.screenWidth / 2 + StretchX(128.0f), StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND6:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND7:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(256.0f), 0.0f, RsGlobal.screenWidth, StretchY(256.0f));
            break;
        case SPRITEI_MENU_BACKGROUND8:
            BackGroundBox = CRect(RsGlobal.screenWidth - StretchX(300.0f), 0.0f, RsGlobal.screenWidth, StretchY(200.0f));
            break;
        }
    }

    CSprite2d::DrawRect(CRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5), CRGBA(0, 0, 0, 255));
    if (backgroundToDraw)
        FrontEndSprites[backgroundToDraw].Draw(BackGroundBox, CRGBA(255, 255, 255, 255));

    if (CurrentScreen == SCR_MAP)
    {
        // PrintMap moves the map: the menu keeps where it was
        float OldMapScale = NEW_MAP_SCALE;
        float OldMapOffsetX = MAP_OFFSET_X;
        float OldMapOffsetY = MAP_OFFSET_Y;
        PrintMap();
        NEW_MAP_SCALE = OldMapScale;
        MAP_OFFSET_X = OldMapOffsetX;
        MAP_OFFSET_Y = OldMapOffsetY;
    }

    switch (CurrentScreen)
    {
    case SCR_CONTROLLER_REDEFINE:
        DrawControllerSetupScreen();
        break;
    case SCR_QUITTING_TO_OS:
        DrawQuitGameScreen();
        break;
    default:
        DrawStandardMenus(true);
        break;
    }

    if (DisplayWarningScreenForUnboundControls)
    {
        static UInt32 LastFrame = GETTIMEINMILLISECONDS();
        static bool8 GetNewTime;
        if (GetNewTime)
        {
            LastFrame = GETTIMEINMILLISECONDS();
            GetNewTime = false;
        }

        switch (DisplayWarningScreenForUnboundControls)
        {
        case REDEFINE_ERROR_UNBOUND_FOOT:
            MessageScreen("FEC_ER3", false, false);
            break;
        case REDEFINE_ERROR_UNBOUND_VEHICLE:
            MessageScreen("FEC_ER2", false, false);
            break;
        default:
            MessageScreen("FEC_ERI", false, false);
            break;
        }

        RenderFontBuffer();
        if (GETTIMEINMILLISECONDS() - LastFrame > UNBOUND_WARNING_TIME ||
            (CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown() && GETTIMEINMILLISECONDS() - LastFrame > UNBOUND_WARNING_MIN_TIME))
        {
            DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
            GetNewTime = true;
        }
    }
    else if (DisplayWarningScreenForUserTrackScanning)
    {
        static UInt32 LastFrame = GETTIMEINMILLISECONDS();
        static bool8 GetNewTime = true;
        MessageScreen("FEA_SMP", false, false);

        static int anim_x = 320;
        static int dir = -1;
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The bar moved a pixel a
        // frame while FLASH_EVERY_N_FRAME's bit is on, so it crossed in 8 s at 25 fps and 0.7 s at 300. Here it moves
        // once a frame that starts a new FLASH_FRAME_MS, one of PC's 25 fps frames, so at 25 fps nothing changes
        static UInt32 LastScanStep;
        bool8 bScanStep = CTimer::IsNewStepSince(GETTIMEINMILLISECONDS(), LastScanStep, FLASH_FRAME_MS);
        LastScanStep = GETTIMEINMILLISECONDS();
        if (FLASH_EVERY_N_FRAME(4) && bScanStep)
        {
            anim_x -= dir;
            if (anim_x >= 370)
                dir = 1;
            if (anim_x <= 270)
                dir = -1;
        }
        CSprite2d::DrawRect(CRect(StretchX(270.0f), StretchY(245.0f), StretchX(375.0f), StretchY(250.0f)),
                            CRGBA(50, 50, 50, 255));
        CSprite2d::DrawRect(CRect(StretchX(anim_x), StretchY(245.0f), StretchX(anim_x + 5), StretchY(250.0f)),
                            CRGBA(225, 225, 225, 255));
        RenderFontBuffer();
        ResetHelperText();
        if (GetNewTime)
        {
            LastFrame = GETTIMEINMILLISECONDS();
            GetNewTime = false;
        }

        if (userTracksStuff.startUtraxThread() || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
        {
            if (GETTIMEINMILLISECONDS() - LastFrame > USER_TRACK_SCAN_MIN_TIME || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
            {
                // the scan's result is read and cleared twice, as by an inline of the user track player's
                int32 ScanResult = userTracksStuff.m_nScanState;
                if (ScanResult >= USER_TRACKS_SCAN_DONE && ScanResult <= USER_TRACKS_SCAN_FAILED)
                    userTracksStuff.m_nScanState = USER_TRACKS_SCAN_IDLE;
                if (ScanResult == USER_TRACKS_SCAN_DONE && !CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
                {
                    userTracksStuff.InitializeUtrax();
                    DisplayWarningScreenForUserTrackScanning = false;
                    GetNewTime = true;
                    SetHelperText(HELPER_SCAN_SUCCESS);
                }
                else
                {
                    ScanResult = userTracksStuff.m_nScanState;
                    if (ScanResult >= USER_TRACKS_SCAN_DONE && ScanResult <= USER_TRACKS_SCAN_FAILED)
                        userTracksStuff.m_nScanState = USER_TRACKS_SCAN_IDLE;
                    if (ScanResult == USER_TRACKS_SCAN_FAILED || CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown())
                    {
                        DisplayWarningScreenForUserTrackScanning = false;
                        GetNewTime = true;
                        SetHelperText(HELPER_SCAN_FAILED);
                    }
                }
                DisplayHelperText(NULL);
            }
        }
    }
    else if (DisplayTheMouse)
    {
        CFont::RenderFontBuffer();
        Int32 MouseTop = StretchY(MAP_WINDOW_TOP);
        Int32 MouseBottom = RsGlobal.screenHeight - StretchY(MAP_WINDOW_TOP);
        Int32 MouseLeft = StretchX(MAP_WINDOW_LEFT);
        Int32 MouseRight = RsGlobal.screenWidth - StretchX(MAP_WINDOW_LEFT);
        // the map's crosshair, while it's being dragged
        if (CurrentScreen == SCR_MAP && CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn() && MousePosY > MouseTop &&
            MousePosY < MouseBottom && MousePosX > MouseLeft && MousePosX < MouseRight)
        {
            FrontEndSprites[SPRITEI_MOUSE_POINTER_CROSSHAIR].Draw(
                CRect(MousePosX + StretchX(6.0f), MousePosY + StretchY(3.0f), MousePosX + StretchX(24.0f),
                      MousePosY + StretchY(21.0f)),
                CRGBA(100, 100, 100, 50));
            FrontEndSprites[SPRITEI_MOUSE_POINTER_CROSSHAIR].Draw(
                CRect(MousePosX, MousePosY, MousePosX + StretchX(18.0f), MousePosY + StretchY(18.0f)),
                CRGBA(255, 255, 255, 255));
        }
        else
        {
            FrontEndSprites[SPRITEI_MOUSE_POINTER].Draw(CRect(MousePosX + StretchX(6.0f), MousePosY + StretchY(3.0f),
                                                              MousePosX + StretchX(24.0f), MousePosY + StretchY(21.0f)),
                                                        CRGBA(100, 100, 100, 50));
            FrontEndSprites[SPRITEI_MOUSE_POINTER].Draw(
                CRect(MousePosX, MousePosY, MousePosX + StretchX(18.0f), MousePosY + StretchY(18.0f)),
                CRGBA(255, 255, 255, 255));
        }
    }
}

// A fix of PC's own (#5525): the Mouse Sensitivity slider reaches finer steps for a high-DPI mouse. The camera turns a
// fixed angle for each count the mouse reports, 2.5 x FOV / 80 x m_fMouseAccelHorzntl radians (0.31 degrees at PC's
// default 0.0025): measured on the port, every frame's turn was exactly its counts times that, so a smooth movement
// showed on screen as steps of a count, about 15 pixels on a 4K screen (7.5 at 1080p). The only way to smaller steps
// for the same hand movement is a mouse with more counts per inch (DPI) and a lower sensitivity, but PC's slider went
// down in 15 equal steps of MAX_HORIZ_MOUSE_ACCEL / 15 to MIN_HORIZONTAL_ACCEL, an eighth of PC's default: it couldn't
// halve or quarter it, so a mouse at twice or four times the DPI couldn't be given the same turn per inch, and nothing
// below an eighth was there for one at more. Its 16 places are now 2^(1/3) apart (each a bar of the slider), up to
// PC's highest (0.63 degrees a count), so three places down halve the speed and the lowest is MAX_HORIZ_MOUSE_ACCEL /
// 32 (0.02 degrees a count). The default is now place 6 (MOUSE_ACCEL_DEFAULT, 0.078 degrees, 7 bars) and PC's own
// default place 12 (13 bars; PC's slider showed it at 8). PC's highest and the turn at any speed are PC's; gta_sa.set
// keeps the speed as PC's float, and a value from PC between two places stays as it is until the slider is moved
//
// the fix's own: the slider's place (0 to MOUSE_ACCEL_SLIDER_POSITIONS - 1) of a mouse speed, fractional between two
static float MouseAccelSliderPosition(float Accel)
{
    return (MOUSE_ACCEL_SLIDER_POSITIONS - 1) +
           MOUSE_ACCEL_STEPS_PER_DOUBLING * CMaths::Log10(Accel / MAX_HORIZ_MOUSE_ACCEL) / CMaths::Log10(2.0f);
}

// Android's, with PC's sizes and options: PC draws the stats, brief and radio screens from here, its save slots are
// OptionLoop - 1 with no cloud slots, and it has the brightness slider, the resolution and the PC's controls
void CMenuManager::DrawStandardMenus(bool8 DrawingCurrentScreen)
{
    float Y;
    Int32 OptionLoop;
    char *pMainString, *pExtraString;
    char PrintString[64];
    bool OptionHighlighted;
    UInt32 PIXELSPERLINE = 29;

    Y = 0.0f;
    OptionHighlighted = true;

    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetOrientation(FO_LEFT);
    // Fix from SilentPatch (MIT, by Silent): the menus' text wraps scale to the resolution. PC keeps a 10-pixel
    // margin at each side (40 at the right under a subtitle) at every resolution, where the menus are laid out
    // on the 640-wide screen and scaled (StretchX), so at a higher resolution the lines ran nearer the edges
    CFont::SetWrapx(RsGlobal.screenWidth - StretchX(10.0f));
    CFont::SetRightJustifyWrap(StretchX(10.0f));
    CFont::SetCentreSize(RsGlobal.screenWidth);

    switch (CurrentScreen)
    {
    case SCR_STATS:
        PrintStats();
        break;
    case SCR_BRIEF:
        PrintBrief();
        break;
    case SCR_AUDIO:
        if (DrawingCurrentScreen)
            PrintRadioStationList();
        break;
    }

    if (DrawingCurrentScreen && aScreens[CurrentScreen].m_szTitle[0] != '\0')
    {
        if (CurrentScreen != SCR_MAP || !InOptionsMenu)
        {
            CFont::SetOrientation(FO_LEFT);
            CFont::SetFontStyle(FO_FONT_STYLE_BANK);
            CFont::SetScale(StretchX(MENU_TITLE_SCALE_X), StretchY(MENU_TITLE_SCALE_Y));
            CFont::SetEdge(1);
            CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
            CFont::SetDropColor(HudColour.GetRGBA(HUD_COLOUR_BLACK));
            CFont::PrintString(StretchX(MENU_TITLE_X), StretchY(MENU_TITLE_Y), TheText.Get(aScreens[CurrentScreen].m_szTitle));
        }
    }

    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
    {
        // Fix from SilentPatch (MIT, by Silent): the subtitle's wrap scales to the resolution, as above
        CFont::SetWrapx(RsGlobal.screenWidth - StretchX(40.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScaleLang(StretchX(0.7f * 0.7f), StretchY(1.2f));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetColor(CRGBA(74, 90, 107, 255));
        switch (CurrentScreen)
        {
        case SCR_NEWGAME:
            if (m_MainMenu)
                pMainString = TheText.Get("FESZ_QQ");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_QUIT:
            if (m_MainMenu)
                pMainString = TheText.Get("FEQ_SRW");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_SAVEGAMEPROCEED:
            switch (CGenericGameStorage::GetSlot(m_field15f))
            {
            case SLOT_FILLED:
                pMainString = TheText.Get("FESZ_QO");
                break;
            case SLOT_CORRUPTED:
                pMainString = TheText.Get("FESZ_QC");
                break;
            default:
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
                break;
            }
            break;
        case SCR_SURETOLOAD:
            if (m_MainMenu)
                pMainString = TheText.Get("FES_LCG");
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        case SCR_SURETODELETE:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        default:
            pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[0].m_szName);
            break;
        }
        CFont::PrintString(StretchX(MENU_SUBTITLE_X), StretchY(MENU_SUBTITLE_Y), pMainString);
        // Fix from SilentPatch (MIT, by Silent): the wraps scale to the resolution, as above
        CFont::SetWrapx(RsGlobal.screenWidth - StretchX(10.0f));
        CFont::SetRightJustifyWrap(StretchX(10.0f));
    }

    if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
    {
        if (m_EditingControlOptions)
            OptionHighlighted = false;
        DrawContollerScreenExtraText(-8);
    }

    Int32 MenuOptionStartingX = MENU_OPTION_START_X;
    Int32 MenuOptionStartingY = MENU_OPTION_START_Y;
    Int32 MenuOptionTextSpace;
    int16 ArrowPosition = 0;
    Int32 starting_count;
    if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
        starting_count = 1;
    else
        starting_count = 0;
    for (OptionLoop = 0; OptionLoop < NUM_MENU_ENTRIES; OptionLoop++)
    {
        // mission packs' entries are closer together
        MenuOptionTextSpace = aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType != TI_MPACK ? MENU_OPTION_SPACING : MENU_MPACK_OPTION_SPACING;
        pMainString = NULL;
        pExtraString = NULL;

        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOT8)
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetEdge(1);
            CFont::SetScale(StretchX(0.7f * 0.6f), StretchY(0.95f));
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }
        else
        {
            CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
            CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
            CFont::SetEdge(2);
            CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        }

        if (OptionLoop == CurrentOption && InOptionsMenu)
            CFont::SetColor(CRGBA(172, 203, 241, 255));
        else
            CFont::SetColor(CRGBA(74, 90, 107, 255));

        // m_Unknown10[0] is the entry's alignment: MENU_ALIGN_LEFT, MENU_ALIGN_RIGHT, anything else centred
        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
        {
        case MENU_ALIGN_LEFT:
            CFont::SetOrientation(FO_LEFT);
            break;
        case MENU_ALIGN_RIGHT:
            CFont::SetOrientation(FO_RIGHT);
            break;
        default:
            CFont::SetOrientation(FO_CENTRE);
            break;
        }

        // an entry with no position goes below the one before it (the first one at the top of the list)
        if ((aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX == 0 &&
             aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY == 0) ||
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MPACK)
        {
            if (OptionLoop == 0 || (OptionLoop == 1 && starting_count == 1))
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MenuOptionStartingX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY = MenuOptionStartingY;
            }
            else
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nX;
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                    aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY + MenuOptionTextSpace;
            }
        }

        if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction != MENU_SUBTITLE &&
            aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName[0] != '\0')
        {
            ArrowPosition = 0;
            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOT8)
            {
                aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MENU_SLOT_X;
                CFont::SetOrientation(FO_LEFT);

                if (CGenericGameStorage::GetSlot(OptionLoop - 1) == SLOT_FILLED)
                {
                    pMainString = CGenericGameStorage::GetNameOfSavedGame(OptionLoop - 1);
                    if (GxtCharStrlen(pMainString) >= 254)
                    {
                        AsciiToGxtChar("...", gGxtString2);
                        GxtCharStrcat(pMainString, gGxtString2);
                    }
                    pExtraString = GetSavedGameDateAndTime(OptionLoop - 1);
                }
                else if (CGenericGameStorage::GetSlot(OptionLoop - 1) == SLOT_CORRUPTED)
                    pMainString = TheText.Get("FESZ_CS");

                if (pMainString == NULL || !pMainString[0])
                {
                    sprintf(gString, "FEM_SL%d", OptionLoop);
                    CFont::SetOrientation(FO_CENTRE);
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX = MENU_OPTION_START_X;
                    pMainString = TheText.Get(gString);
                    ArrowPosition = StretchX(MENU_ARROW_GAP);
                }
            }
            else if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MPACK)
            {
                if (MissionPack[OptionLoop - MENU_FIRST_MISSION_PACK_ENTRY].id > 0)
                {
                    AsciiToGxtChar(MissionPack[OptionLoop - MENU_FIRST_MISSION_PACK_ENTRY].name, gGxtString);
                    pMainString = gGxtString;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = MENUOPT_CHOOSE_MISSIONPACK;
                }
                else
                {
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction = MENUOPT_SKIP;
                    pMainString = NULL;
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY =
                        aScreens[CurrentScreen].m_aEntries[OptionLoop - 1].m_nY;
                }
            }
            else if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType == TI_MOUSEJOYPAD)
            {
                if (m_ControlMethod == CONTROL_METHOD_MOUSE_KEYBOARD)
                    pMainString = TheText.Get("FEC_MOU");
                else
                    pMainString = TheText.Get("FEJ_TIT");
            }
            else
                pMainString = TheText.Get(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_szName);

            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case MENUOPT_AUTO_RETUNE:
                if (m_PrefsAutoRetune)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_BASS:
                if (m_PrefsUseBass)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_CHANNEL:
                pExtraString = (char *)AudioEngine.GetRadioStationName(m_PrefsRadioStation);
                break;
            case MENUOPT_ONOFF_LEGEND:
                if (m_PrefsShowLegend)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_SUBTITLES:
                if (m_PrefsShowSubtitles)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_LANGUAGE:
                switch (m_PrefsLanguage)
                {
                case LANGUAGE_ENGLISH:
                    pExtraString = TheText.Get("FEL_ENG");
                    break;
                case LANGUAGE_FRENCH:
                    pExtraString = TheText.Get("FEL_FRE");
                    break;
                case LANGUAGE_GERMAN:
                    pExtraString = TheText.Get("FEL_GER");
                    break;
                case LANGUAGE_ITALIAN:
                    pExtraString = TheText.Get("FEL_ITA");
                    break;
                case LANGUAGE_SPANISH:
                    pExtraString = TheText.Get("FEL_SPA");
                    break;
                }
                break;
            case MENUOPT_RADAR_MODE:
                switch (m_field24)
                {
                case RADAR_MODE_MAP_AND_BLIPS:
                    pExtraString = TheText.Get("FED_RDM");
                    break;
                case RADAR_MODE_BLIPS_ONLY:
                    pExtraString = TheText.Get("FED_RDB");
                    break;
                case RADAR_MODE_OFF:
                    pExtraString = TheText.Get("FEM_OFF");
                    break;
                }
                break;
            case MENUOPT_HUD_MODE:
                if (m_PrefsDisplayHud)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_GALLERY:
                if (m_PrefsSavePhotosToGallery)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_PLAY_MODE:
                switch (m_PrefsPlayMode)
                {
                case AE_PLAY_MODE_RADIO:
                    pExtraString = TheText.Get("FEA_PR1");
                    break;
                case AE_PLAY_MODE_RANDOM:
                    pExtraString = TheText.Get("FEA_PR2");
                    break;
                case AE_PLAY_MODE_SEQUENTIAL:
                    pExtraString = TheText.Get("FEA_PR3");
                    break;
                }
                break;
            case MENUOPT_FX_QUALITY:
                switch (g_fx.GetFxQuality())
                {
                case FX_QUALITY_LOW:
                    pExtraString = TheText.Get("FED_FXL");
                    break;
                case FX_QUALITY_MEDIUM:
                    pExtraString = TheText.Get("FED_FXM");
                    break;
                case FX_QUALITY_HIGH:
                    pExtraString = TheText.Get("FED_FXH");
                    break;
                case FX_QUALITY_VERY_HIGH:
                    pExtraString = TheText.Get("FED_FXV");
                    break;
                }
                break;
            case MENUOPT_ONOFF_FRAME:
            {
                // the frame limit (#4932, Frontend_PC.cpp): its number, or uncapped as PC's limiter off, FEM_OFF (no
                // new text, so every language has it)
                int32 GetFrameLimit();
                if (GetFrameLimit())
                {
                    char limitText[16];
                    sprintf(limitText, "%d", (int)GetFrameLimit());
                    AsciiToGxtChar(limitText, PrintString);
                    pExtraString = PrintString;
                }
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            }
            case MENUOPT_ONOFF_DISCORD:
            {
                bool8 GetDiscordPresence();  // discord_presence.cpp's: Display Setup > Advanced's Discord Presence row
                if (GetDiscordPresence())
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            }
            case MENUOPT_ONOFF_VIBRATION:
                // Controller Setup's Vibration row (#5638): PC's own switch
                if (m_PrefsUseVibration)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_SMOOTH_GRADIENTS:
            {
                bool8 GetSmoothGradients();  // Frontend_PC.cpp's: Display Setup > Advanced's Smooth Gradients row
                if (GetSmoothGradients())
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            }
            case MENUOPT_ONOFF_VSYNC:
            {
                bool8 GetVerticalSync();  // Frontend_PC.cpp's: Display Setup's Vertical Sync row
                if (GetVerticalSync())
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            }
            case MENUOPT_ONOFF_MIPMAP:
                if (m_PrefsMipMap)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                if (!m_MainMenu)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_ONOFF_MP3_MEDIA_SCAN:
                if (m_PrefsAutoMediaScan)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_MS_Y_INVERSION:
                if (MousePointerStateHelper.m_bUpAndDownInverted)
                    pExtraString = TheText.Get("FEM_OFF");
                else
                    pExtraString = TheText.Get("FEM_ON");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_X_INVERSION:
                if (m_PrefsJoyLeftXInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_Y_INVERSION:
                if (m_PrefsJoyLeftYInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_X_INVERSION:
                if (m_PrefsJoyRightXInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_Y_INVERSION:
                if (m_PrefsJoyRightYInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_LEFT_AXIS_INVERSION:
                if (m_PrefsJoyLeftAxisInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_ONOFF_JOY_RIGHT_AXIS_INVERSION:
                if (m_PrefsJoyRightAxisInvert)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                break;
            case MENUOPT_MOUSE_STEERING:
                if (CVehicle::m_bEnableMouseSteering)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_MOUSE_FLYING:
                if (CVehicle::m_bEnableMouseFlying)
                    pExtraString = TheText.Get("FEM_ON");
                else
                    pExtraString = TheText.Get("FEM_OFF");
                if (m_ControlMethod == CONTROL_METHOD_JOYPAD)
                    CFont::SetColor(CRGBA(14, 30, 47, 255));
                break;
            case MENUOPT_RESOLUTION:
            {
                // the mode's name, less what's in brackets and the spaces before it
                char **VideoModes = GetVideoModeStringArray_();
                AsciiToGxtChar(VideoModes[m_PrefsResolutionDisp], PrintString);
                for (Int32 i = 0; PrintString[i] != '\0'; i++)
                {
                    if (PrintString[i] == '(')
                    {
                        while (i > 0 && PrintString[i - 1] == ' ')
                            i--;
                        PrintString[i] = '\0';
                        break;
                    }
                }
                pExtraString = PrintString;
                break;
            }
            case MENUOPT_ANTIALIASING:
            {
                RwChar *pStr = (RwChar *)CMemoryMgr::Calloc(100, 1, 0);
                if (m_PrefsAntiAliasingDisp > 1)
                {
                    // the port's levels after PC's (Frontend_PC.cpp): "8x", "16x" and "FXAA" as they are
                    const char *GetAntiAliasingText(int32 level);
                    if (GetAntiAliasingText(m_PrefsAntiAliasingDisp))
                        strcpy(pStr, GetAntiAliasingText(m_PrefsAntiAliasingDisp));
                    else
                        RWSRCGLOBAL(stringFuncs).vecSprintf(pStr, "%d", m_PrefsAntiAliasingDisp - 1);
                    AsciiToGxtChar(pStr, PrintString);
                    pExtraString = PrintString;
                }
                else
                    pExtraString = TheText.Get("FEM_OFF");
                CMemoryMgr::Free(pStr);
                break;
            }
            case MENUOPT_CONTROLMETHOD:
                switch (m_ControlMethod)
                {
                case CONTROL_METHOD_MOUSE_KEYBOARD:
                    pExtraString = TheText.Get("FET_SCN");
                    break;
                case CONTROL_METHOD_JOYPAD:
                    pExtraString = TheText.Get("FET_CCN");
                    break;
                }
                break;
            }

            if (pMainString)
                CFont::PrintString(StretchX(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pMainString);

            if (pExtraString)
            {
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetEdge(1);
                CFont::SetOrientation(FO_RIGHT);
                if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType >= TI_SLOT1 &&
                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nTextType <= TI_SLOT8)
                    CFont::SetScale(StretchX(0.35f), StretchY(0.95f));
                else if (CurrentScreen == SCR_AUDIO && OptionLoop == 5)
                    CFont::SetScale(StretchX(0.56f), StretchY(1.0f));
                else
                    CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
                CFont::PrintString(RsGlobal.screenWidth - StretchX(MENU_VALUE_RIGHT_MARGIN),
                                   StretchY(aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY), pExtraString);
            }

            if (pMainString && OptionLoop == CurrentOption)
            {
                if (CurrentScreen != SCR_MAP && CurrentScreen != SCR_BRIEF)
                {
                    if (ArrowPosition == 0)
                    {
                        switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_Unknown10[0])
                        {
                        case MENU_ALIGN_LEFT:
                            ArrowPosition =
                                (RsGlobal.screenWidth / DEFAULT_HUD_WIDTH) *
                                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX -
                                StretchX(MENU_ARROW_GAP);
                            break;
                        case MENU_ALIGN_RIGHT:
                            ArrowPosition =
                                (RsGlobal.screenWidth / DEFAULT_HUD_WIDTH) *
                                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX +
                                StretchX(MENU_ARROW_GAP);
                            break;
                        default:
                            ArrowPosition =
                                (RsGlobal.screenWidth / DEFAULT_HUD_WIDTH) *
                                    aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nX -
                                StretchX(MENU_ARROW_GAP) - CFont::GetStringWidth(pMainString, true, false) / 2;
                            break;
                        }
                    }
                    if (InOptionsMenu && CurrentScreen != SCR_LOAD_WARNING && CurrentScreen != SCR_DELETE_WARNING &&
                        CurrentScreen != SCR_SAVE_WARNING_SCR)
                        FrontEndSprites[SPRITEI_MENU_ARROW].Draw(
                            CRect(ArrowPosition,
                                  (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT) *
                                      aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY -
                                      StretchX(5.0f),
                                  StretchX(32.0f) + ArrowPosition,
                                  (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT) *
                                      aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nY +
                                      StretchX(47.0f)),
                            CRGBA(255, 255, 255, 255));
                }
            }

            if (m_PrefsResolutionDisp == m_PrefsResolution &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsAntiAliasingDisp == m_PrefsAntiAliasing &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentHelperMessage == HELPER_APPLY)
                    ResetHelperText();
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing &&
                !strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
                SetHelperText(HELPER_APPLY);
            if (m_PrefsAntiAliasingDisp != m_PrefsAntiAliasing &&
                strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_AAS"))
            {
                if (CurrentScreen == SCR_DISPLAY || CurrentScreen == SCR_DISPLAY_ADVANCED)
                {
                    m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }
            if (m_PrefsResolutionDisp != m_PrefsResolution &&
                strcmp(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_szName, "FED_RES"))
            {
                if (CurrentScreen == SCR_DISPLAY || CurrentScreen == SCR_DISPLAY_ADVANCED)
                {
                    m_PrefsResolutionDisp = m_PrefsResolution;
                    SetHelperText(HELPER_ORIGINAL);
                }
            }

            // the sliders take 0 to 1: the brightness runs to 384, volumes to 64, the draw distance from 0.925 to 1.8
            Int32 xbound = 0;
            int8 y_pos = 0;
            switch (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction)
            {
            case MENUOPT_SLIDER_BRIGHTNESS:
                y_pos = SLIDER_Y;
                xbound = DisplaySlider(StretchX(SLIDER_X), StretchY(y_pos), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                                       StretchX(SLIDER_LENGTH), m_field3c / BRIGHTNESS_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(SLIDER_SEGMENT_WIDTH), StretchY(y_pos), StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                        MouseInBounds = BRIGHTNESS_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(SLIDER_SEGMENT_WIDTH), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                    {
                        MouseInBounds = BRIGHTNESS_UP_MENU_ITEM;
                        if (MousePosX < StretchX(SLIDER_X) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + SLIDER_HOVER_HEIGHT))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_MUSICVOLUME:
                y_pos = SLIDER_MUSIC_Y;
                xbound = DisplaySlider(StretchX(SLIDER_X), StretchY(y_pos), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                                       StretchX(SLIDER_LENGTH), m_PrefsMusicVolume / (float)VOLUME_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(SLIDER_SEGMENT_WIDTH), StretchY(y_pos), StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                        MouseInBounds = MUSVOL_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(SLIDER_SEGMENT_WIDTH), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                    {
                        MouseInBounds = MUSVOL_UP_MENU_ITEM;
                        if (MousePosX < StretchX(SLIDER_X) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + SLIDER_HOVER_HEIGHT))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_SFXVOLUME:
                y_pos = SLIDER_Y;
                xbound = DisplaySlider(StretchX(SLIDER_X), StretchY(y_pos), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                                       StretchX(SLIDER_LENGTH), m_PrefsSfxVolume / (float)VOLUME_MAX, StretchX(SLIDER_SEGMENT_WIDTH));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(SLIDER_SEGMENT_WIDTH), StretchY(y_pos), StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                        MouseInBounds = SFXVOL_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(SLIDER_SEGMENT_WIDTH), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                    {
                        MouseInBounds = SFXVOL_UP_MENU_ITEM;
                        if (MousePosX < StretchX(SLIDER_X) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + SLIDER_HOVER_HEIGHT))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_LOD:
                y_pos = SLIDER_Y;
                xbound = DisplaySlider(StretchX(SLIDER_X), StretchY(y_pos), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT),
                                       StretchX(SLIDER_LENGTH), (m_PrefsLOD - LOD_MIN) / LOD_RANGE, StretchX(SLIDER_SEGMENT_WIDTH));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(SLIDER_SEGMENT_WIDTH), StretchY(y_pos), StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                        MouseInBounds = LOD_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(SLIDER_SEGMENT_WIDTH), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                    {
                        MouseInBounds = LOD_UP_MENU_ITEM;
                        if (MousePosX < StretchX(SLIDER_X) || MousePosY < StretchY(y_pos) ||
                            MousePosY > StretchY(y_pos + SLIDER_HOVER_HEIGHT))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
                y_pos = SLIDER_Y;
                xbound =
                    DisplaySlider(StretchX(SLIDER_X), StretchY(y_pos), StretchY(SLIDER_START_HEIGHT), StretchY(SLIDER_END_HEIGHT), StretchX(SLIDER_LENGTH),
                                  (MouseAccelSliderPosition(CCamera::m_fMouseAccelHorzntl) + 1.0f) /
                                      MOUSE_ACCEL_SLIDER_POSITIONS,
                                  StretchX(SLIDER_SEGMENT_WIDTH));
                if (OptionLoop == CurrentOption && OptionHighlighted)
                {
                    if (CheckHover(0, xbound - StretchX(SLIDER_SEGMENT_WIDTH), StretchY(y_pos), StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                        MouseInBounds = MS_SPD_DN_MENU_ITEM;
                    else if (CheckHover(xbound + StretchX(SLIDER_SEGMENT_WIDTH), StretchX(RsGlobal.screenWidth), StretchY(y_pos),
                                        StretchY(y_pos + SLIDER_HOVER_HEIGHT)))
                    {
                        MouseInBounds = MS_SPD_UP_MENU_ITEM;
                        if (MousePosX < StretchX(SLIDER_X))
                            MouseInBounds = NO_SELECTION;
                    }
                    else
                        MouseInBounds = NO_SELECTION;
                }
                break;
            }

            if (pMainString)
                Y += CFont::GetNumberLines(60.0f, Y, pMainString) * PIXELSPERLINE;

            if (aScreens[CurrentScreen].m_aEntries[OptionLoop].m_nAction == MENUOPT_CHANNEL)
                Y += 70.0f;
        }
    }

    switch (CurrentScreen)
    {
    case SCR_STATS:
    case SCR_AUDIO:
    case SCR_DISPLAY:
    case SCR_AUDIO_MP3:
    case SCR_DISPLAY_ADVANCED:
    case SCR_CONTROLLER_CONFIG_PC:
    case SCR_CONTROLLER_MOUSESETTINGS:
    case SCR_CONTROLLER_JOYPADSETTINGS:
        DisplayHelperText(NULL);
        break;
    }
}

void CMenuManager::PrintRadioStationList()
{
    for (uint8 c = RS_CLASSIC_HIP_HOP; c < RS_OFF; c++)
    {
        if (m_PrefsRadioStation != c)
            FrontEndSprites[c].Draw(StretchX(47 * c - 3), StretchY(300.0f), StretchX(35.0f), StretchY(35.0f),
                                    CRGBA(255, 255, 255, 30));
    }
    if (m_PrefsRadioStation > 0 && m_PrefsRadioStation < RS_OFF)
        FrontEndSprites[m_PrefsRadioStation].Draw(StretchX(47 * m_PrefsRadioStation - 15), StretchY(290.0f),
                                                  StretchX(60.0f), StretchY(60.0f), CRGBA(255, 255, 255, 255));
}

// PC only: Android's is empty. The current category's stats scroll up the screen (m_field0 picks the way, m_field4
// the speed) and fade in and out at the edges, with the criminal rating above them
void CMenuManager::PrintStats()
{
    static uint8 OldStatCategory = 15;
    static float StatScroll = STATS_SCROLL_START;
    static UInt32 LastScrollTime;

    uint8 StatCategory = MIN(CurrentOption, (float)NUM_STATS_CATEGORIES);
    if (OldStatCategory != StatCategory)
    {
        StatScroll = STATS_SCROLL_START;
        OldStatCategory = StatCategory;
    }

    Int32 NumLines = CStats::ConstructStatLine(STATS_COUNT_LINES, StatCategory);
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetScale(StretchX(0.3f), StretchY(0.75f));

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The scroll steps in a frame
    // more than STATS_SCROLL_TIME (40) ms after the last step: every other frame at 25 fps, every third at 60 and every
    // sixth at 140, so the stats scrolled 12.5 steps a second at 25 fps and 23 at 140. Here a step is taken once a frame
    // that starts a new STATS_SCROLL_FRAME_MS, two of PC's 25 fps frames, so at 25 fps nothing changes
    if (CTimer::IsNewStepSince(CTimer::m_snTimeInMillisecondsPauseMode, LastScrollTime, STATS_SCROLL_FRAME_MS))
    {
        if (m_field4 > 0.0f)
        {
            if (m_field0)
                StatScroll += StretchY(STATS_SCROLL_STEP) / m_field4;
            else
                StatScroll -= StretchY(STATS_SCROLL_STEP) / m_field4;
        }
        LastScrollTime = CTimer::m_snTimeInMillisecondsPauseMode;
    }

    for (Int32 i = 0; i < NumLines; i++)
    {
        float y = StretchY(STATS_LINE_SPACING) * i + StretchY(STATS_TOP) - StatScroll;
        // the lines wrap round, with a gap of seven lines
        while (y < StretchY(STATS_TOP))
            y += StretchY((NumLines + STATS_GAP_LINES) * STATS_LINE_SPACING);
        while (y > RsGlobal.screenHeight - StretchY(STATS_TOP))
            y -= StretchY((NumLines + STATS_GAP_LINES) * STATS_LINE_SPACING);

        float fAlpha = 0.0f;
        if (y > StretchY(STATS_TOP) && y < StretchY(STATS_BOTTOM))
        {
            CStats::ConstructStatLine(i, StatCategory);
            if (gGxtString[0] == '\0')
                y -= StretchY(37.0f);

            if (y < StretchY(STATS_FADE_OUT_END) && y > StretchY(STATS_FADE_OUT_START))
                fAlpha = (StretchY(STATS_FADE_OUT_END) - y) * STATS_FADE_RATE;
            if (y > StretchY(STATS_FADE_IN_START) && y < StretchY(STATS_FADE_IN_END))
                fAlpha = (y - StretchY(STATS_FADE_IN_START)) * STATS_FADE_RATE;
            if (y >= StretchY(STATS_FADE_IN_END) && y <= StretchY(STATS_FADE_OUT_START))
                fAlpha = 255.0f;
            if (fAlpha > 255.0f)
                fAlpha = 255.0f;

            CFont::SetDropColor(CRGBA(0, 0, 0, (uint8)fAlpha));
            CFont::SetEdge(1);
            CFont::SetOrientation(FO_CENTRE);
            CFont::SetColor(CRGBA(225, 225, 225, (uint8)fAlpha));
            CFont::PrintString(StretchX(STATS_X), y, gGxtString);
            if (!CStats::m_ThisStatIsABarChart)
            {
                CFont::SetColor(CRGBA(172, 203, 241, (uint8)fAlpha));
                CFont::PrintString(StretchX(STATS_X), StretchY(17.0f) + y, gGxtString2);
            }
            else
            {
                float Value = CStats::GetStatValue(CStats::m_ThisStatIsABarChart) / 1000.0f;
                float Percentage = MIN(Value * 100.0f, 1000.0f);
                CSprite2d::DrawBarChart(StretchX(400.0f), StretchY(17.0f) + y,
                                        (RsGlobal.screenWidth / DEFAULT_HUD_WIDTH) * 100.0f,
                                        (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT) * 10.0f, Percentage, 0, false,
                                        true, CRGBA(172, 203, 241, (uint8)fAlpha), CRGBA(0, 0, 0, 0));
            }
        }
    }

    CFont::SetEdge(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
    CFont::SetScale(StretchX(0.6f), StretchY(0.8f));
    CFont::SetOrientation(FO_CENTRE);
    char RatingNumber[80];
    sprintf(gString, "%d", CStats::FindCriminalRatingNumber());
    AsciiToGxtChar(gString, RatingNumber);
    GxtCharStrcpy(gGxtString, (char *)CStats::FindCriminalRatingString());
    CFont::PrintString(StretchX(STATS_X), StretchY(40.0f), gGxtString);
    CFont::PrintString(StretchX(STATS_X), StretchY(57.0f), RatingNumber);
}

// (x57d, 2026-11-16) MATCHES, with invented parts tagged FAKEMATCH (#2970). The requirement below was met from the
// other side: seven `KeepIt(i);` probes in the section test's block move the test's last $T to 1057 and the CRect's to
// 1061 (a c1 pool), which needs cvt(j + 1) at tv1553-1554, i.e. 7 MORE late temps ahead of the test than the plain
// text, with no extra early pool. The section loops are for loops again (+2), the zoom's two (MAP_OFFSET_ - 140.0f)
// brackets are back (+2) and three float brackets ahead of the test add 3; the early slots for them come from the zone
// loop as do-whiles (4) and the legend's second loop as a guarded do-while. So the original has about seven more c1
// symbols in the section block (inline calls or temporaries) and seven more function-VN nodes ahead of the section
// test than this text; what they were isn't known. The notes below are from before.
// (pads, 2026-11-18) The file's numbering has moved since: ONE probe now matches (0 doesn't), and with 1 to 3 probes
// the zoom brackets, the scale brackets, the zone do-whiles and the legend's guarded do-while are each still needed.
// (asm27-c, 2026-11-16) 8 -> 4 masked: the CRect's third product is now the original's (fmul [mem]); only the fourth
// (fld; fmul st(1), a later fstp st(0)) and the zone loop's alignment pad are left. Two changes: the zoom's
// `(MAP_OFFSET_ - 140.0f) - ScreenPos.` brackets dropped (byte-neutral, -2 late temps) and the section loop written as
// two do-whiles (INVENTED, -2 more: a for loop's entry test numbers its compare ahead of the body). That gives
// cvt(i + 1) tv1539, which ranks below $T1031 (the CRect) and above $T957 (the test). Requirement now: cvt(j + 1)
// (tv1546) must be tv1537-1538 against $T1025/$T1029, or 1553-1554 in the c1 layout below. Measured with x57's
// lv.py and the tv hook (kit: helpers/x3c):
// - Early temporaries count every IL node of the function, and each float bracket costs 1 late and 2 early, so a
//   bracket never nets a late temp. The zone loop as do-whiles frees 4 early slots with no late temp ahead of the
//   test (byte-neutral): with two brackets back that's tv1552, one short of 1553.
// - Six or more `KeepIt(i);` statements in the section test's block (probes) move the test's last $T to 1057 and
//   the CRect's to 1061-1067 (a c1 pool), which needs cvt(j + 1) at 1553/1554 from the for-loop text. With
//   PlayerCoors dropped (`CVector2D PlayerPos(FindPlayerCentreOfWorld_NoSniperShift(0))`) the test's $T is 1056 and
//   all eight orders come out right (tv1552-1553), but the CVector copy (z stored) goes: 22 masked.
// - A named CRect for the full-screen rect (`CRect rect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight)`
//   ahead of `if (!status)`, used by both DrawRects) takes the test's $Ts from the free list (939/950/954/958); with
//   ten probes all eight orders come out right with no tv change, but the rect gets a slot of its own (frame 0x64
//   for 0x54). The original builds that CRect once ahead of the branch (hoisted, with the shared push 0FFh).
// - No change: unused ints at the top or in the block (move the test's $Ts too), KeepIts ahead of the loops or ahead
//   of the test, dead `if (bDebug)` probes (+1 early pool), PlayerCoors' other forms, the zone-test brackets.
// (asm27, 2026-11-16) With registers and esp slots masked too: 10 lines, x57's two CRect products and the alignment
// jump. No statement difference (every constant, load, store and argument agrees), so the operand rank is all of it.
// (pm3, 2026-11-16) Code unchanged. #2803's requirement (cvt(j + 1) at tv1537/1538, now tv1550) against the new levers,
// measured with the commute log and #2513's pool replay (slack.py): c0 (early temps) has slack 0 and deficit 32, c1
// (locals, $T, inline params) slack 16 and deficit 16, and the last c1 pool ahead of the late temps (1376) is opened by
// the black border CRects' split members. (1) DWARF locals: Menu_MapRender adds nothing ahead of the loop; `Int32 i, j;`
// ahead of xxx or max_n leaves every tv and $T. (2) Getters: CTimer::GetCurrentTimeInPauseMode() at the three timer
// reads opens a c0 pool (+32, late count unchanged). (3) One-column macros: there are no libGTASA rows for this
// function; MAP_R/MAP_B/MAP_L/MAP_T macros with their own brackets add two parens to the tests (+32, 47 masked).
// (4) No switch, and code follows both loops, so neither `return;` for `break;` nor a shared return applies. (5) No
// header inline used ahead of the loop (CRect, CVector2D, StretchX/Y) has a bracket to drop. Also no change: the timer
// block as `if (!InOptionsMenu) {...} else {...}`, the first DrawRect's sizes cast to float, the zoom's first test as
// `MAP_OFFSET_X + 140.0f < ScreenPos.x`, and either operand order of the test's sums and products; each section-test
// compare written the other way round moves the tvs +2 (wrong way). Unused-int pads move only c1's count (position
// doesn't matter): with k = 4, 8, 12, 16 the test's $Ts become 879/893/1025/1029, 819/1025/1029/1033, 759/1029/1033/
// 1037 and 731/1033/1037/1041, so k = 4 needs d in 2..6 for the third product and 10..11 for the fourth, k = 8 needs
// d < 0 for the second: no k > 0 works, and d = 12 or 13 at k = 0 is the only solution.
// (x57, 2026-11-16) Code unchanged; the requirement is now exact. The 8 masked lines are the CRect's last two products
// (fld [mem]; fmul st(1) where the original has fmul [mem], each with a later fstp st(0)) and the zone loop's alignment
// jmp/lea that follows from those bytes. By the rules: no DWARF local can be added (Android's PrintMap is empty;
// Menu_MapRender's section loop has only i and j, its located-but-unused locals disc/zero/x1-y2/borderSize belong to
// the mobile-only visited-zone mask, and halfy/columnPoint have no location); no scratch turn, region cut or layout is
// involved, so #2783's coalesced load, #2778's bracket sweep and #2792's layout lever don't apply. It's operand rank
// only: a product puts tvN first when 64N - 65536 > 32n against `$Tn`. The test's last `$T` and the CRect's last are
// late-split numbers (#2785) exactly 4 apart ($1025, $1029) under every probe tried: 1-16 ints at the top, 1-24 unused
// float references after yyy, 8-24 ints in the if-block, 1-24 KeepIt(InOptionsMenu) statements there, 1-24 nested KeepIts in the
// CRect's last argument, and a named CRect (same bytes). They all move both together, or the test's other products
// break once their `$T`s stop reusing old numbers (3 or more top ints). So only the tvs can move: cvt(j + 1) must be
// tv1537 or tv1538 (it's tv1550) with cvt(i + 1) at tv1539 or lower, i.e. 12-13 fewer function-VN temps ahead of the
// section test with the early pool count unchanged (the early class is full: each float bracket adds 1 tv and 2 early
// temps, so one more bracket moves every tv by 33, two fewer leave 4 free). tvhook's list (1440-1555) has no other
// byte-neutral removal: the two (MAP_OFFSET_ - 140.0f) brackets are the only parens (-2); the zoom's `+=` forms and
// `NEW_MAP_SCALE = NEW_MAP_SCALE - x + (...)` change the code. The pool route needs one early pool less (about 70
// fewer early temps, so 19-22 brackets fit after it), which nothing byte-neutral found here gives.
// (asm9, 2026-11-16) KeepIt identity-inline probes, with and without the two brackets (d = 2 and d = 0): 1 to 26 nested
// round `InOptionsMenu` in the test ahead of the loop, and 1 to 32 round DrawRadarSectionMap's `i` (between the section test
// and the CRect). Every one is 8 or 13 masked: nothing in between, and none exact.
// (probeacc, 2026-11-15) Tagged-pad search on tvapply's 2d + k rule, nothing exact: with the two brackets dropped
// (d = 2), 1 to 16 unused Int32s at the top give the base for 1-3, 573 bytes for 4-6, 864 for 7-13 and 2412 for 14-16;
// the same with `m_field5a && !m_field5b` as nested ifs, the Z test as two ifs with a goto or with `!= 0`, and the
// first DrawRect's sizes cast to float (byte-neutral, no change). The zoom's `ScreenPos.x - MAP_OFFSET_X - 140.0f`,
// MAX for the 70.0f floor and PlayerPos built straight from the call change the code. So d = 4 isn't found yet.
// (tvapply, 2026-11-15) With #2579's late-temp log: the late temps start at tv1440 and tv1528 is the 89th, all made by
// the function VN walk ahead of the section test (6 for the Z key test, 2 per member store, 23 for the zoom block, 12
// for max_n..max_e, 6 for xxx/yyy, 8 for `m_field5a && !m_field5b`, 2 parens in the first DrawRect's CRect). With k
// more c1 symbols ahead of the loop's $Ts and d fewer late temps ahead of tv1550, the test (tv first against $1025) and
// the CRect ($T first against $1029) both hold only for 2d + k = 24, 25 or 26, and k can't pass c1's slack of 16. The
// only byte-neutral removals are the two `(MAP_OFFSET_ - 140.0f)` brackets (d = 2); max_n..yyy declared first and then
// assigned keeps every $T. So no natural form found.
// (symnum, 2026-11-15) Redone with #2565's rule and the sym/free hooks. The `$T`s in the products are the inlined
// StretchX/StretchY return temporaries (two returns, so kept): each site holds two c1 numbers (new_size and the return
// temporary, which reuses the freed `this`), so the section test's are $939/$953/$957/$1025 and the CRect's
// $1035/$1033/$1031/$1029. Named locals get their numbers in pass 1, before the inliner, so wherever they're declared
// they shift every site alike (that's why tvscan's ints "ahead of DrawRadarSectionMap" moved the test's $T too). The
// products share their tvs (1528, 1536, 1543, 1550) between test and CRect, and a $T goes first when $T > 2 * tv - 2048.
// The original has the tv first in all four test products and the $T first in all four CRect ones, so with these $Ts
// the tvs must be EXACTLY 12 or 13 lower (14 would turn the test's $1025 round, 11 leaves the CRect's $1029), or the
// CRect's $Ts at least 24 above the test's last, which c1's slack (16) can't take without a pool that moves the tvs by 32.
// Hoisting StretchX/StretchY(SECTION_SCALE) into two locals in the j loop is 626 masked (the code changes).
// (solo65, 2026-11-14) Still 8 masked instructions. Same 8: LimitRadarPoint after ScreenPos's declaration,
// `status == false`, `InOptionsMenu != false` on the second test. Worse: the zoom tests as separate ifs (20, other code),
// the 70.0f floor as MAX (147), xxx/yyy computed after the status block (31: the CRect's stretch order is no closer).
// (dlocals, 2026-11-14) No DWARF local to add: Android's PrintMap is empty, and the DWARF of its descendant
// Menu_MapRender (MobileMenuMap.cpp) lists nothing ahead of the section loop that this lacks (SECTION_SCALE,
// SECTION_BLANK_SCALE, max_n/s/w/e, `i, j` declared before xxx/yyy, status and MapTimeUpdater, AreaName; the legend's
// halfy/x_position/y_position and an unused `int columnPoint` come after the loop). Measured with the commute log:
// `Int32 i, j;` ahead of xxx/yyy, at the top or ahead of max_n leaves tv1528-1550 and $T1029-1035 as they are; dropping
// the zoom block's PlayerCoors local (`CVector2D PlayerPos(FindPlayerCentreOfWorld_NoSniperShift(0))`) moves the tvs the
// wrong way (+4, 1522 bytes).
// (tvscan, 2026-11-14) No natural -12: the function's only redundant float brackets are the two `(MAP_OFFSET_ - 140.0f)`
// (-2, tv1548), the float locals (SECTION_SCALE, SECTION_BLANK_SCALE, xxx, yyy) are all read more than once, and
// StretchX/StretchY without Android's new_size local go to 16 masked instructions. Unused ints inside the test's block,
// just ahead of DrawRadarSectionMap, move the CRect's stretch temporaries (12: $T1029 -> $T1041, tvs unchanged, still 8
// masked) but at 24 the tvs jump a pool (tv1550 -> tv1582) as well, so the stretch never catches up.
// (v1tv, 2026-11-14) Masked diff: 8 instructions, one product in the section test (fstp/fxch/fmul [mem] where the
// original has fst/fmul st(2)) and one in the CRect. Commute log: the CRect's last two products are tv1543 (81c0) against
// `$T$1031` (80e0) and tv1550 (8380) against `$T$1029` (80a0); for the original's stretch-first order they need tv1539
// and tv1538 or lower (a C2 temporary ranks 64n - 65536), i.e. 12 fewer C2 temporaries ahead of the loop, or 24 more
// front-end symbols. Every float paren node ahead of the loop moves the tvs by 1: dropping the redundant brackets in
// `(MAP_OFFSET_X - 140.0f) - ScreenPos.x` and its y twin gives tv1548 (no change in code), and the tvs sit at the top of a
// band of 32: ONE added bracket (anywhere ahead) takes tv1528 to tv1561, as do `float fDummy = 0.0f; fDummy++;` probes.
// Unused `Int32 nUnusedN = 0;` locals (4-28) leave the 8 masked instructions. So there's no small natural edit here.
// (t5, 2026-11-13) The legend's window height is a variable of its own (y_bottom), not y_position: frame-model.py's
// `whatif` put y_position in max_e's slot and halfy in max_w's, as the original has them, with 4 references fewer, and
// splitting the window's four from the legend's five does that. Every legend slot is now the original's (25 -> 16
// normalised lines). Left: two products' operand order and the loop-alignment jump that follows. Probe, not kept:
// 8 to 16 initialised dummy floats at the top (T1's count probe) give the original's length and 10 lines, with the
// section test's j product (line `yyy + StretchY(SECTION_SCALE) * j`) and the CRect's last product still turned round;
// that product's $T needs a number of 1053 or more against tv1550 (24 dummies), and from 17 on the tests break again.
// (ch11, 2026-11-13) Unchanged. The section loop's CRect in numbers, from the commute log: its four products are a
// stretch's temporary against a converted index, `$T$1034` (rank 8140) against tv1528 (7e00), `$T$1032` (8100) against
// tv1536 (8000), tv1543 (81c0) against `$T$1030` (80c0) and tv1550 (8380) against `$T$1028` (8080). A front-end
// temporary ranks 32 times its number and one of C2's 64 times its number, less 65536, and the original has the stretch
// first in all four, so its tv numbers there were 1537 or lower (13 fewer of C2's temporaries ahead of the last one) or
// its `$T`s 1053 and up (25 more symbols ahead of them). The 16 bytes this is longer by are those two products
// (`fld [mem] / fmul st(1)` and a later `fstp st(0)`, twice), and the loop-alignment jump follows from them.
// (ch1, 2026-11-13) Unchanged. What's left, read with the logging compiler: (1) the section loop's CRect: all four
// inlined StretchX/StretchY results are x87 stack ranges ($T, prio=16, `-> stack`), and the first two products come out
// stretch * index (`fmul [mem]`, the stretch consumed) like the original's four, the last two index * stretch
// (`fld [mem]; fmul st(1)`, the stretch popped later); the products' source order, either side of the sums, changes
// nothing, which points at the optimiser's reference order (the (i + 1) and (j + 1) conversions are shared with the tests).
// (2) the legend block: the original puts y_position in max_e's slot and halfy in max_w's (y_position placed first);
// here halfy takes max_e's and y_position yyy's. The three legend locals declared first in any order, or a loop variable of its own for either legend loop (Android's second
// one has `Int32 i`) changes neither.
// (scr, 2026-11-13) StretchX/StretchY now return Android's new_size local (their own copies and every matched caller
// are unchanged): 16 -> 8 normalised instructions, and the count no longer matters (0 to 15 unused ints all give 8).
// The section loop's x87 copies now match; left are one CRect's products (fld; fmul st(1) where the original has
// fmul [mem]), a loop-alignment jump, and the legend block's slots (halfy at 0x38 for 0x34, y_position at 0x20 for
// 0x38). Before this, 9 or 10 unused ints at the top fixed the section loop instead (881 -> 9 bytes, the same slots
// left); a named CRect or CRGBA for DrawWindow, x_position declared first and a float y_position don't move the slots.
// (tiny7, 2026-11-13) The section loop's x87 difference is a count of the function's locals: 9 or 10 unused
// `int nUnusedN = 0;` locals at the top (or just before `Int32 i, j;`; int or float alike) take it from 881 bytes to 9,
// all stack slots in the legend block (halfy at +0x34 and y_position at +0x38 in the original; +0x38 and +0x20 here, and
// three slots sharing theirs). 8 locals leave 4 instructions, 11-12 leave 5, 0-7 and 13-39 leave 8 or more. So the
// original has about ten more locals than this, which a PC-only function written from the asm can easily have; they
// aren't added here because none is identified. From the 9-local form, no change from the legend locals declared at
// the top, declared then assigned, x_position declared with them, or gen.py's statement generators (one round).
// (gpl, 2026-11-12) Also worse: StretchX/StretchY's scaled return bracketed whole, as `(w * x) / 640.0f` or `w * (x /
// 640.0f)`, or written as one return of the parameter.
// Everything but the x87 stack in the four tests of the full map's section loop agrees: the original loads each
// converted index (float(i), float(j), i + 1, j + 1) onto the stack and multiplies it by the stretched scale there
// (fld; fmul st(2), or fild; fst; fmul st(2)), and pops one more copy after the compare, where this exchanges and
// multiplies from memory (fxch; fmul [mem]). Operand order, casts, nested ifs and the loop variables' scope made no
// difference
// PC only: Android's is empty (its map is MobileMenuMap.cpp's Menu_MapRender, whose names these are). Until the menu
// is open (InOptionsMenu) the map is a small frame round the player; then the whole map, with the zones not yet visited
// shaded, the blips, the place under the cursor and the legend. Z hides the menu
// Also tried (p2c, 2026-11-12): the section loop's products, sums, right-hand sides and CRect arguments bracketed at
// all sites at once (alone and in pairs): 658 bytes at best, the same 115-odd instructions off.
// (asm2, 2026-11-15) 1 to 24 identity inline probes (KeepIt(InOptionsMenu) or KeepIt(true)) at the end of the section test
// change the code (13 to 178 masked).
void CMenuManager::PrintMap()
{
    static bool8 status;
    static UInt32 MapTimeUpdater;

    if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['Z'] ||
        CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['z'])
    {
        InOptionsMenu = false;
        DisplayTheMouse = false;
    }

    DisplayingMap = true;
    CRadar::InitFrontEndMap();

    if (!InOptionsMenu)
    {
        if (m_field30 >= 0)
        {
            CMenuSystem::SwitchOffMenu(m_field30);
            m_field30 = MENU_NONE;
        }
        MAP_OFFSET_X = MAP_CENTRE_X;
        MAP_OFFSET_Y = MAP_SMALL_CENTRE_Y;
        NEW_MAP_SCALE = MAP_LIMIT_HALF_SIZE;

        // the map zooms out until the player is on it
        CVector PlayerCoors = FindPlayerCentreOfWorld_NoSniperShift(0);
        CVector2D PlayerPos(PlayerCoors);
        CVector2D RadarPos;
        CRadar::TransformRealWorldPointToRadarSpace(RadarPos, PlayerPos);
        CRadar::LimitRadarPoint(RadarPos);
        CVector2D ScreenPos;
        CRadar::TransformRadarPointToScreenSpace(ScreenPos, RadarPos);
        if (ScreenPos.x > MAP_OFFSET_X + MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= ScreenPos.x - (MAP_OFFSET_X + MAP_LIMIT_HALF_SIZE);
        else if (ScreenPos.y > MAP_OFFSET_Y + MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= ScreenPos.y - (MAP_OFFSET_Y + MAP_LIMIT_HALF_SIZE);
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2970).
        // the two redundant (MAP_OFFSET_ - MAP_LIMIT_HALF_SIZE) brackets are 2 of the late temps the section test needs
        else if (ScreenPos.x < MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= (MAP_OFFSET_X - MAP_LIMIT_HALF_SIZE) - ScreenPos.x;
        else if (ScreenPos.y < MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE)
            NEW_MAP_SCALE -= (MAP_OFFSET_Y - MAP_LIMIT_HALF_SIZE) - ScreenPos.y;
        if (NEW_MAP_SCALE < MAP_SMALL_MIN_SCALE)
            NEW_MAP_SCALE = MAP_SMALL_MIN_SCALE;
    }

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2970).
    // the brackets round the two scales and xxx's argument are 3 more of the section test's late temps
    float SECTION_SCALE = (NEW_MAP_SCALE / (RADAR_NUM_TILES / 2));
    float SECTION_BLANK_SCALE = (NEW_MAP_SCALE / 5.0f);

    Int32 max_n = StretchY(MAP_WINDOW_TOP);
    Int32 max_s = StretchY(MAP_WINDOW_BOTTOM);
    Int32 max_w = StretchX(MAP_WINDOW_LEFT);
    Int32 max_e = StretchX(MAP_WINDOW_RIGHT);

    float xxx = StretchX((MAP_OFFSET_X - NEW_MAP_SCALE));
    float yyy = StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE);

    // the full map waits 400ms after the menu opens, with a message
    if (InOptionsMenu)
    {
        if (m_field5a && !m_field5b)
        {
            MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
            status = false;
        }
        if (CTimer::m_snTimeInMillisecondsPauseMode - MapTimeUpdater > MAP_SHOW_DELAY)
            status = true;
    }
    else
    {
        MapTimeUpdater = CTimer::m_snTimeInMillisecondsPauseMode;
        status = false;
    }

    Int32 i, j;
    if (InOptionsMenu)
    {
        if (m_field5b)
            m_field5a = false;
        if (!status)
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
            SmallMessageScreen("FEM_PWT");
            m_field5b = true;
        }
        else
        {
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight),
                                CRGBA(111, 137, 170, 255));
            for (i = 0; i < RADAR_NUM_TILES; i++)
            {
                for (j = 0; j < RADAR_NUM_TILES; j++)
                {
                    if (xxx + StretchX(SECTION_SCALE) * i > max_w - StretchX(SECTION_SCALE) &&
                        yyy + StretchY(SECTION_SCALE) * j > max_n - StretchY(SECTION_SCALE) &&
                        xxx + StretchX(SECTION_SCALE) * (i + 1) < max_e + StretchX(SECTION_SCALE) &&
                        yyy + StretchY(SECTION_SCALE) * (j + 1) < max_s + StretchY(SECTION_SCALE))
                    {
                        // FAKEMATCH (#2970): a probe (no code). Its IL keeps one more early temporary from the import
                        // to its own inline expansion, so at the test's StretchX/Y expansions the early class opens
                        // pool 1024 before the locals do: the test's last $T is 1057, the CRect's four 1061-1067 (not
                        // 1025, 1029-1035), and these rank ahead of tv1546/tv1553, so the CRect multiplies each Stretch
                        // value in place. Anywhere after the test works, before the loops doesn't (lds, 2026-11-25)
                        CModelInfo::GetModelInfo(i);
                        CRadar::DrawRadarSectionMap(
                            i, j,
                            CRect(xxx + StretchX(SECTION_SCALE) * i, yyy + StretchY(SECTION_SCALE) * j,
                                  xxx + StretchX(SECTION_SCALE) * (i + 1), yyy + StretchY(SECTION_SCALE) * (j + 1)));
                    }
                }
            }
        }
    }
    else
    {
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 145.0f), StretchY(MAP_OFFSET_Y - 145.0f),
                                  StretchX(MAP_OFFSET_X + 145.0f), StretchY(MAP_OFFSET_Y + 145.0f)),
                            CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 141.0f), StretchY(MAP_OFFSET_Y - 141.0f),
                                  StretchX(MAP_OFFSET_X + 141.0f), StretchY(MAP_OFFSET_Y + 141.0f)),
                            CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(StretchX(MAP_OFFSET_X - 140.0f), StretchY(MAP_OFFSET_Y - 140.0f),
                                  StretchX(MAP_OFFSET_X + 140.0f), StretchY(MAP_OFFSET_Y + 140.0f)),
                            CRGBA(111, 137, 170, 255));
        FrontEndSprites[SPRITEI_MAP].Draw(CRect(StretchX(MAP_OFFSET_X - NEW_MAP_SCALE),
                                                StretchY(MAP_OFFSET_Y - NEW_MAP_SCALE),
                                                StretchX(MAP_OFFSET_X + NEW_MAP_SCALE),
                                                StretchY(MAP_OFFSET_Y + NEW_MAP_SCALE)),
                                          CRGBA(255, 255, 255, 255));
    }

    if (status || !InOptionsMenu)
    {
        CRadar::DrawRadarGangOverlay(true);
        if (CTheZones::ZonesRevealed < MAP_ZONES_REVEALED_FOR_ALL_BLIPS)
        {
            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2970).
            // do-whiles for for loops (same bytes, 4 early temporaries fewer)
            i = 0;
            do
            {
                j = 0;
                do
                {
                    if (!CTheZones::ZonesVisited[i][j])
                        CSprite2d::DrawRect(CRect(xxx + StretchX(SECTION_BLANK_SCALE) * i,
                                                  yyy + StretchY(SECTION_BLANK_SCALE) * j,
                                                  xxx + StretchX(SECTION_BLANK_SCALE) * (i + 1),
                                                  yyy + StretchY(SECTION_BLANK_SCALE) * (j + 1)),
                                            CRGBA(111, 137, 170, 200));
                    j++;
                } while (j < 10);
                i++;
            } while (i < 10);
        }
        if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
            CRadar::DrawBlips();
    }

    if (InOptionsMenu)
    {
        char *AreaName = (char *)CUserDisplay::PlaceName.GetForMap(m_field70, m_field74);
        uint8 BorderX = StretchX(MAP_BORDER_SIZE);
        uint8 BorderY = StretchY(MAP_BORDER_SIZE);

        // grey round the map, then black borders inside it
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, max_n), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, max_s, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, max_w, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(max_e, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(100, 100, 100, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, max_n - BorderY), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, max_s + BorderY, RsGlobal.screenWidth, RsGlobal.screenHeight),
                            CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, max_w - BorderX, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
        CSprite2d::DrawRect(CRect(max_e + BorderX, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight),
                            CRGBA(0, 0, 0, 255));

        if (status)
        {
            if (CTheZones::ZonesRevealed >= MAP_ZONES_REVEALED_FOR_ALL_BLIPS ||
                (CTheZones::GetCurrentZoneLockedOrUnlocked(m_field70, m_field74) &&
                 !CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn()))
            {
                CFont::SetFontStyle(FO_FONT_STYLE_HEADING);
                // Fix from SilentPatch (MIT, by Silent): the area name may run to the screen's right edge.
                // PC wraps it at x 640 in pixels, the 640-wide screen's edge but not this one's
                CFont::SetWrapx(RsGlobal.screenWidth);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetScale(StretchX(0.8f), StretchY(0.8f));
                CFont::SetColor(CRGBA(225, 225, 225, 255));
                CFont::SetEdge(2);
                CFont::SetOrientation(FO_RIGHT);
                CFont::PrintString(max_e - StretchX(30.0f), max_s - StretchY(30.0f), AreaName);
            }

            if (m_PrefsShowLegend)
            {
                Int32 halfy = (CRadar::MapLegendCounter - 1) / 2;
                Int32 y_bottom = StretchY(100.0f);
                for (i = 0; i < halfy + 3; i++)
                    y_bottom += StretchY(19.0f);
                DrawWindow(CRect(StretchX(95.0f), StretchY(100.0f), StretchX(555.0f), y_bottom), "FE_MLG", 0,
                           CRGBA(0, 0, 0, 190), SWIRLS_BOTH, true);

                // Fix from SilentPatch (MIT, by Silent): the legend's wraps scale to the resolution, as the
                // legend's window (StretchX) does; PC's were pixels
                CFont::SetWrapx(RsGlobal.screenWidth - StretchX(40.0f));
                CFont::SetRightJustifyWrap(StretchX(84.0f));
                CFont::SetDropShadowPosition(1);
                CFont::SetDropColor(CRGBA(0, 0, 0, 255));
                CFont::SetOrientation(FO_LEFT);
                CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
                CFont::SetScale(StretchX(0.3f), StretchY(0.55f));
                CFont::SetColor(CRGBA(172, 203, 241, 255));

                Int32 y_position = StretchY(127.0f);
                Int32 x_position = StretchX(160.0f);
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2970).
                // a guarded do-while for the for loop (same bytes, early temporaries fewer)
                i = 0;
                if (CRadar::MapLegendCounter > 0)
                {
                    do
                    {
                        CRadar::DrawLegend(x_position, y_position, CRadar::MapLegendList[i]);
                        // two columns
                        if (i == halfy)
                        {
                            x_position = StretchX(350.0f);
                            y_position = StretchY(127.0f);
                        }
                        else
                            y_position += StretchY(19.0f);
                        i++;
                    } while (i < CRadar::MapLegendCounter);
                }
            }
        }
    }

    if (status && m_field30 >= 0)
        CMenuSystem::Process(m_field30);
    DisplayingMap = false;
    // Fix from SilentPatch (MIT, by Silent): the wraps put back for the menus scale to the resolution, as
    // DrawStandardMenus' do
    CFont::SetWrapx(RsGlobal.screenWidth - StretchX(10.0f));
    CFont::SetRightJustifyWrap(StretchX(10.0f));
    if (InOptionsMenu)
    {
        if (m_field30 >= 0)
            DisplayHelperText("FEH_MPB");
        else
            DisplayHelperText("FEH_MPH");
    }
    InOptionsMenu = true;
}

// PC only: Android's is empty. The last four briefs, newest at the top, with arrows when there are more either way
void CMenuManager::PrintBrief()
{
    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    // 0.7f squared (0x3efae147), one ulp under 0.49f
    CFont::SetScaleLang(StretchX(0.7f * 0.7f), StretchY(0.7f));
    CFont::SetWrapx(StretchX(560.0f));
    CFont::SetDropShadowPosition(1);
    CFont::SetJustify(false);

    float y = 100.0f;
    for (Int32 i = BriefDisplay; i >= BriefDisplay - (NUM_BRIEFS_SHOWN - 1); i--)
    {
        if (CMessages::PreviousBriefs[i].pMessage)
        {
            CMessages::InsertNumberInString(
                CMessages::PreviousBriefs[i].pMessage, CMessages::PreviousBriefs[i].NumberToInsert,
                CMessages::PreviousBriefs[i].NumberToInsert2, CMessages::PreviousBriefs[i].NumberToInsert3,
                CMessages::PreviousBriefs[i].NumberToInsert4, CMessages::PreviousBriefs[i].NumberToInsert5,
                CMessages::PreviousBriefs[i].NumberToInsert6, gGxtString);
            CMessages::InsertStringInString(gGxtString, CMessages::PreviousBriefs[i].pShortMessage);
            CMessages::InsertPlayerControlKeysInString(gGxtString);
            CFont::PrintString(StretchX(70.0f), StretchY(y), gGxtString);
            y += 70.0f;
        }
    }
    CFont::SetJustify(false);

    if (InOptionsMenu)
    {
        static UInt32 LastFlash;
        // the brief history's arrows blink: they're drawn while this is set (the asm's label). A static here, as the
        // original's .data has it between PrintStats's statics and DrawBackground's (8cdff9), not in the file's own
        // section with FrontEndFilenames
        static bool8 bBriefHistoryAllowedToUpdate = true;
        if (CTimer::m_snTimeInMillisecondsPauseMode - LastFlash > BRIEF_ARROW_FLASH_TIME)
        {
            LastFlash = CTimer::m_snTimeInMillisecondsPauseMode;
            bBriefHistoryAllowedToUpdate = !bBriefHistoryAllowedToUpdate;
        }
        if (bBriefHistoryAllowedToUpdate)
        {
            if (BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage)
                CSprite2d::Draw2DPolygon(StretchX(50.0f), StretchY(100.0f), StretchX(55.0f), StretchY(110.0f),
                                         StretchX(45.0f), StretchY(110.0f), StretchX(50.0f), StretchY(100.0f),
                                         CRGBA(225, 225, 225, 255));
            if (BriefDisplay > NUM_BRIEFS_SHOWN - 1)
                CSprite2d::Draw2DPolygon(StretchX(50.0f), StretchY(348.0f), StretchX(55.0f), StretchY(338.0f),
                                         StretchX(45.0f), StretchY(338.0f), StretchX(50.0f), StretchY(348.0f),
                                         CRGBA(225, 225, 225, 255));
        }
    }
}

Int32 CMenuManager::DisplaySlider(float ScreenX, float ScreenY, float StartHeight, float EndHeight, float Length,
                                  float Value, int seg_size)
{
    int32 SEGMENTS_IN_SLIDER = 16;
    int32 SLIDER_BAR_WIDTH = seg_size;

    Int32 Segment;
    float BarX;
    float BarHeight;
    CRGBA Colour;

    Int32 xpos_value = 0;
    for (Segment = 0; Segment < SEGMENTS_IN_SLIDER; Segment++)
    {
        BarX = Segment * Length / SEGMENTS_IN_SLIDER + ScreenX;
        BarHeight = (Segment * EndHeight + (SEGMENTS_IN_SLIDER - Segment) * StartHeight) / SEGMENTS_IN_SLIDER;
        if (Segment / (float)SEGMENTS_IN_SLIDER + 1.0f / (SEGMENTS_IN_SLIDER * 2) < Value)
        {
            Colour = CRGBA(172, 203, 241, 255);
            xpos_value = BarX;
        }
        else
            Colour = CRGBA(74, 90, 107, 255);
        CSprite2d::DrawRect(
            CRect(BarX + StretchX(2.0f), MAX(StartHeight, EndHeight) + ScreenY - BarHeight + StretchY(2.0f),
                  BarX + SLIDER_BAR_WIDTH + StretchX(2.0f), MAX(StartHeight, EndHeight) + ScreenY + StretchY(2.0f)),
            CRGBA(0, 0, 0, 200));
        CSprite2d::DrawRect(CRect(BarX, MAX(StartHeight, EndHeight) + ScreenY - BarHeight, BarX + SLIDER_BAR_WIDTH,
                                  MAX(StartHeight, EndHeight) + ScreenY),
                            Colour);
    }
    return xpos_value;
}

void CMenuManager::JumpToGenericMessageScreen(int8 NewScreen, const char *HeadingText, const char *ErrorText)
{
    SwitchToNewScreen(NewScreen);
    // the message's OK entry goes back to where the load or save started
    switch (NewScreen)
    {
    case SCR_LOAD_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_GAME;
        break;
    case SCR_SAVE_INFO:
        aScreens[CurrentScreen].m_aEntries[1].m_nTargetMenu = SCR_SAVEGAMELIST;
        break;
    }
    strncpy(aScreens[CurrentScreen].m_szTitle, HeadingText, MENU_TEXT_KEY_LENGTH);
    strncpy(aScreens[CurrentScreen].m_aEntries[0].m_szName, ErrorText, MENU_TEXT_KEY_LENGTH);
}

void CMenuManager::Process()
{
    if (m_field5c)
    {
        ProcessStreaming(m_field5b);
        UserInput();
        ProcessFileActions();
        D3DPoolsReleaseIndexBuffers(1);
        D3DPoolsReleaseTextures(1);
    }
    SwitchMenuOnAndOff();
}

void CMenuManager::ProcessUserInput(bool8 GoDownMenu, bool8 GoUpMenu, bool8 EnterMenuOption, bool8 GoBackOneMenu,
                                    Int8 LeftRight)
{
    if (CurrentScreen == SCR_QUITTING_TO_OS)
        return;
    if (CheckRedefineControlInput())
        return;

    if (GetNumberOfMenuOptions() > 1 && GoDownMenu)
    {
        if (CurrentScreen != SCR_MAP)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        CurrentOption++;
        while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP)
            CurrentOption++;
        if (CurrentOption >= NUM_MENU_ENTRIES || aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_NONE)
            CurrentOption = aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE ? 1 : 0;
    }

    if (GetNumberOfMenuOptions() > 1 && GoUpMenu)
    {
        if (CurrentScreen != SCR_MAP)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
        Int32 starting_option;
        if (aScreens[CurrentScreen].m_aEntries[0].m_nAction == MENU_SUBTITLE)
            starting_option = 1;
        else
            starting_option = 0;
        if (CurrentOption > starting_option)
        {
            CurrentOption--;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP)
                CurrentOption--;
        }
        else
        {
            while (CurrentOption < NUM_MENU_ENTRIES - 1 &&
                   aScreens[CurrentScreen].m_aEntries[CurrentOption + 1].m_nAction != MENUOPT_NONE)
                CurrentOption++;
            while (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction == MENUOPT_SKIP)
                CurrentOption--;
        }
    }

    if (EnterMenuOption)
    {
        if (CurrentScreen == SCR_CONTROLLER_REDEFINE)
        {
            m_EditingControlOptions = true;
            m_bJustEnteredOption = true;
            pControlEdit = &m_KeyPressedCode;
            MouseInBounds = NO_SELECTION;
        }
        ProcessMenuOptions(0, &GoBackOneMenu, EnterMenuOption);
        if (!GoBackOneMenu)
        {
            if (!m_fieldf4 && aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
                aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOT8 &&
                CGenericGameStorage::GetSlot(CurrentOption - 1) != SLOT_FILLED)
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
            else
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
        }
    }

    if (LeftRight)
    {
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType == TI_OPTION)
        {
            ProcessMenuOptions(LeftRight, &GoBackOneMenu, false);
            CheckSliderMovement(LeftRight);
        }
    }

    if (GoBackOneMenu)
    {
        if (MenuIsAbleToQuit)
        {
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
            SwitchToNewScreen(SCREEN_GO_BACK);
        }
        else
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_ERROR, 0.0f, 1.0f);
    }
}

// The pad's Start button just pressed, for SwitchMenuOnAndOff (#5547): PC opens and closes the menu only on the
// keyboard's Escape, so a player with only a pad couldn't pause (a PlayStation 2's Start pauses, and PC's menus take
// the pad once open). Start is JOY12, as PC's UpdateJoyInConfigMenus_ButtonDown names it and as the Linux and macOS
// ports give a game controller's Start; PC binds nothing to it. A player who binds an action to JOY12 in the controls
// menu keeps it as that action only.
// Not with PC's DirectInput pads (the Windows exes without SDL2.dll), where the numbers are the driver's and JOY12
// is seldom Start. It's R3 on a DualShock 4, a DualSense and most PlayStation 2 USB adapters, whose Start is JOY10, and
// an Xbox pad has 10 buttons, Start being JOY8. Those Starts carry PC's default bindings (horn and crouch on JOY10,
// handbrake and lock-on on JOY8), so knowing the pad wouldn't free them: Windows stays PC's, Escape alone (#5547)
// On the ports too, only an SDL game controller has that layout: any other joystick SDL knows (a wheel, a flight or
// arcade stick) is given with SDL's own button numbers, where JOY12 is whatever its twelfth button is, so it stays
// PC's there, Escape alone. The ports' DirectInput gives a game controller the gamepad type and any other a joystick's
// (#4427, rev4: a flight stick's twelfth button opened and closed the pause menu after #5565)
// Since #4427's pad1 the Windows exes read their pads through SDL2's game controllers too, as the ports do, when
// SDL2.dll is there: a game controller's Start is JOY12 there as well, and the same rule holds. Without SDL2.dll their
// pads are PC's DirectInput ones, where it doesn't, so Escape alone, as above
static bool PadStartJustDown()
{
    if (!PortPadsActive())
        return false;
    const int start = JOYBUTTON_TWELVE - 1;
    if (!(ControlsManager.m_NewJoyState.rgbButtons[start] & PAD_DI_BUTTON_DOWN) ||
        (ControlsManager.m_OldJoyState.rgbButtons[start] & PAD_DI_BUTTON_DOWN))
        return false;
    // pad 0, whose state CapturePad(0) put in m_NewJoyState
    DIDEVCAPS caps;
    caps.dwSize = sizeof(caps);
    if (!PSGLOBAL(m_field20) || ((LPDIRECTINPUTDEVICE8A)PSGLOBAL(m_field20))->GetCapabilities(&caps) != DI_OK ||
        (caps.dwDevType & 0xff) != DI8DEVTYPE_GAMEPAD)
        return false;
    for (int action = 0; action < NUM_OF_CONTROLLER_ACTIONS; action++)
    {
        if (ControlsManager.GetControllerKeyAssociatedWithAction((e_ControllerAction)action, JOY_STICK) ==
            JOYBUTTON_TWELVE)
            return false;
    }
    return true;
}

// PC only: Android's is empty. PC's test is the keyboard's Escape alone; with SDL's pads (the ports, and the Windows
// exes since #5638) the pad's Start works as it does (#5547)
void CMenuManager::SwitchMenuOnAndOff()
{
    static UInt16 SavedDisablePlayerControls;

    if (((!m_field5c || CurrentScreen == SCR_PAUSEMENU || CurrentScreen == SCR_SAVEGAMELIST ||
          CurrentScreen == SCR_SAVE_AND_CHEAT_SCR) &&
         (CPad::GetPad(CurrentPadInUse)->GetEscapeJustDown() || PadStartJustDown()) &&
         CReplay::Mode != REPLAY_MODE_PLAYBACK &&
         (!TheCamera.m_WideScreenOn || bPauseWhenInWidescreen)) ||
        m_field32 || m_field33)
    {
        if (!AudioEngine.IsRadioRetuneInProgress())
        {
            if (CurrentScreen == SCR_SAVE_WARNING_SCR || CurrentScreen == SCR_DELETE_WARNING)
            {
                m_field32 = false;
                return;
            }
            if ((!m_field35 || !m_field33) && !WantsToLoad)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_START, 0.0f, 1.0f);
                AudioEngine.Service();
            }

            m_field5c = !m_field5c;
            if (m_field32)
                m_field5c = false;
            if (m_field33)
                m_field5c = true;

            if (!m_field5c)
            {
                AudioEngine.StopRadio(NULL, false);
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
                if (m_field30 >= 0)
                {
                    CMenuSystem::SwitchOffMenu(m_field30);
                    m_field30 = MENU_NONE;
                }
                CPad::GetPad(CurrentPadInUse)->Clear(false, true);
                CPad::GetPad(CurrentPadInUse)->ClearKeyBoardHistory();
                CPad::GetPad(CurrentPadInUse)->ClearMouseHistory();
                m_field4 = STATS_SCROLL_SPEED_NORMAL;
                SaveSettings();
                pControlEdit = NULL;
                m_fieldec = NULL;
                m_field1ae8 = false;
                m_field32 = false;
                m_field33 = false;
                m_EditingControlOptions = false;
                m_field5f = false;
                UnloadTextures();
                CTimer::EndUserPause();
                CTimer::Update();
                CPad::GetPad(CurrentPadInUse)->JustOutOfFrontEnd = true;
                CPad::GetPad(CurrentPadInUse)->LastTimeTouched = 0;
                CPad::GetPad(1)->LastTimeTouched = 0;
                gamma.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
                if (m_fieldf4)
                {
                    CPlayerPed *pPlayer = FindPlayerPed();
                    if (pPlayer->GetWeapon()->m_eWeaponType != WEAPONTYPE_CAMERA ||
                        // PC: `m_snTimeInMilliseconds >= m_nTimer`, wrong across the clock's wrap at 2^32 ms
                        // (#4427, wrapA; CWeapon::Update's note): the signed difference, 0 a new weapon's
                        pPlayer->GetWeapon()->m_nTimer == 0 ||
                        CTimer::HasReached(pPlayer->GetWeapon()->m_nTimer))
                    {
                        TheCamera.SetFadeColour(0, 0, 0);
                        TheCamera.Fade(0.0f, CCamera::FADE_OUT);
                        TheCamera.ProcessFade();
                        TheCamera.Fade(0.2f, CCamera::FADE_IN);
                    }
                }
                m_fieldf4 = false;
                CPad::GetPad(CurrentPadInUse)->DisablePlayerControls = SavedDisablePlayerControls;
            }
            else if (!m_fieldf4)
            {
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
                DoRWStuffEndOfFrame();
                SavedDisablePlayerControls = CPad::GetPad(CurrentPadInUse)->DisablePlayerControls;
                CPad::GetPad(CurrentPadInUse)->DisablePlayerControls = 1;
                CPad::GetPad(CurrentPadInUse)->Clear(false, true);
                CPad::GetPad(CurrentPadInUse)->ClearKeyBoardHistory();
                CPad::GetPad(CurrentPadInUse)->ClearMouseHistory();
                Initialise();
                LoadAllTextures();
                gamma.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, true);
            }
        }
    }

    if (m_field5f)
    {
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        DoRWStuffEndOfFrame();
        DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255);
        DoRWStuffEndOfFrame();
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_START, 0.0f, 1.0f);
        AudioEngine.Service();
        SavedDisablePlayerControls = CPad::GetPad(CurrentPadInUse)->DisablePlayerControls;
        CPad::GetPad(CurrentPadInUse)->DisablePlayerControls = 1;
        m_field5f = false;
        m_field5c = true;
        m_fieldf4 = true;
        Initialise();
        LoadAllTextures();
        // Both arms reset the option: cl hoists a store the two arms share to between the test and its jump, as the
        // original has it, where one store ahead of the if comes before the test and one after it gives a select
        if (CCheat::m_bHasPlayerCheated)
        {
            CurrentScreen = SCR_SAVE_AND_CHEAT_SCR;
            CurrentOption = 0;
        }
        else
        {
            CurrentScreen = SCR_SAVEGAMELIST;
            CurrentOption = 0;
        }
    }
    m_field33 = false;
    m_field32 = false;
}

void CMenuManager::DoSettingsBeforeStartingAGame()
{
    for (int32 i = 0; i < NUM_RADIO_STATIONS; i++)
        CStats::FavoriteRadioStationList[i] = 0;
    if (m_field5c)
        AudioEngine.Reset();
    m_PrefsRadioStation = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_field32 = true;
    m_WantsToRestartGame = true;
    if (m_field2c)
    {
        CRadar::ClearBlip(m_field2c);
        m_field2c = 0;
    }
    CStats::UpdateRespectStat(true);
    CCheat::m_bHasPlayerCheated = false;
    CHud::SetZoneName(NULL, true);
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    TheCamera.ProcessFade();
    TheCamera.Fade(2.0f, CCamera::FADE_IN);
}

// Android's new_size local: its own copy compiles the same either way, PrintMap's inlined copies follow it
float CMenuManager::StretchX(float x)
{
    if (RsGlobal.screenWidth == 640)
        return x;
    else
    {
        float new_size = RsGlobal.screenWidth * x / DEFAULT_HUD_WIDTH;
        return new_size;
    }
}

float CMenuManager::StretchY(float y)
{
    if (RsGlobal.screenHeight == 448)
        return y;
    else
    {
        float new_size = RsGlobal.screenHeight * y / DEFAULT_HUD_HEIGHT;
        return new_size;
    }
}

void CMenuManager::ProcessMenuOptions(int8 LeftRight, bool8 *GoBackOneMenu, bool8 EnterMenuOption)
{
    if (ProcessPCMenuOptions(LeftRight, EnterMenuOption))
        return;

    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_BACK:
        *GoBackOneMenu = true;
        break;
    case MENUOPT_ONOFF_SUBTITLES:
        m_PrefsShowSubtitles = !m_PrefsShowSubtitles;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_LEGEND:
        m_PrefsShowLegend = !m_PrefsShowLegend;
        break;
    case MENUOPT_HUD_MODE:
        m_PrefsDisplayHud = !m_PrefsDisplayHud;
        SaveSettings();
        break;
    case MENUOPT_ONOFF_INVERT_CONTROLS:
        CPad::bInvertLook4Pad = !CPad::bInvertLook4Pad;
        break;
    case MENUOPT_ONOFF_CONTDISPLAY:
        m_DisplayControllerOnFoot = !m_DisplayControllerOnFoot;
        break;
    case MENUOPT_AUTO_RETUNE:
        m_PrefsAutoRetune = !m_PrefsAutoRetune;
        AudioEngine.SetRadioAutoRetuneOnOff(m_PrefsAutoRetune);
        SaveSettings();
        break;
    case MENUOPT_ONOFF_BASS:
        m_PrefsUseBass = !m_PrefsUseBass;
        AudioEngine.SetBassEnhanceOnOff(m_PrefsUseBass);
        SaveSettings();
        break;
    case MENUOPT_SCROLL_STATS:
        // PC only: the stats scroll (m_field4 its speed, m_field0 its direction): the way it's going speeds it up,
        // the other way stops it or starts it
        if (LeftRight == 1)
        {
            if (!m_field0)
            {
                if (m_field4 == 0.0f)
                    m_field4 = STATS_SCROLL_SPEED_NORMAL;
                else
                    m_field4 = 0.0f;
            }
            else
            {
                if (m_field4 == 0.0f)
                    m_field4 = STATS_SCROLL_SPEED_NORMAL;
                else if (m_field4 == STATS_SCROLL_SPEED_NORMAL)
                    m_field4 = STATS_SCROLL_SPEED_FAST;
            }
            m_field0 = true;
        }
        else
        {
            if (m_field0)
            {
                if (m_field4 == 0.0f)
                    m_field4 = STATS_SCROLL_SPEED_NORMAL;
                else
                    m_field4 = 0.0f;
            }
            else
            {
                if (m_field4 == 0.0f)
                    m_field4 = STATS_SCROLL_SPEED_NORMAL;
                else if (m_field4 == STATS_SCROLL_SPEED_NORMAL)
                    m_field4 = STATS_SCROLL_SPEED_FAST;
            }
            m_field0 = false;
        }
        break;
    case MENUOPT_CHANNEL:
        ScrollRadioStations(LeftRight);
        break;
    case MENUOPT_LANGUAGE:
        // cycles through the five languages; -99 is no language, so HasLanguageChanged reports a change
        if (LeftRight > 0)
        {
            if (m_PrefsLanguage == LANGUAGE_SPANISH)
                m_PrefsLanguage = LANGUAGE_ENGLISH;
            else
                m_PrefsLanguage++;
        }
        else
        {
            if (m_PrefsLanguage == LANGUAGE_ENGLISH)
                m_PrefsLanguage = LANGUAGE_SPANISH;
            else
                m_PrefsLanguage--;
        }
        m_previousLanguage = FRONTEND_NONE;
        bFrontEnd_ReloadObrTxtGxt = true;
        InitialiseChangedLanguageSettings(false);
        SaveSettings();
        break;
    case MENUOPT_RADAR_MODE:
        m_field24 += LeftRight;
        if (m_field24 < 0)
            m_field24 = RADAR_MODE_OFF;
        if (m_field24 > RADAR_MODE_OFF)
            m_field24 = RADAR_MODE_MAP_AND_BLIPS;
        SaveSettings();
        break;
    case MENUOPT_YES:
    case MENUOPT_NO:
    case MENUOPT_JUMP:
        SwitchToNewScreen(aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu);
        break;
    case MENUOPT_CHOOSE_MISSIONPACK:
        CurrentSelectedMissionPack = MissionPack[CurrentOption - MENU_FIRST_MISSION_PACK_ENTRY].id;
        SwitchToNewScreen(SCR_LOADMISSION);
        break;
    case MENUOPT_CHOOSE_NEWGAME:
        ProcessMissionPackNewGame();
        break;
    case MENUOPT_SELECTGAMESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOT8)
        {
            m_field15f = CurrentOption - 1;
            switch (CurrentScreen)
            {
            case SCR_LOADGAME:
                if (CGenericGameStorage::GetSlot(m_field15f) != SLOT_FREE &&
                    CGenericGameStorage::GetSlot(m_field15f) != SLOT_CORRUPTED)
                    SwitchToNewScreen(SCR_SURETOLOAD);
                break;
            case SCR_DELETEGAME:
                if (CGenericGameStorage::GetSlot(m_field15f) != SLOT_FREE)
                    SwitchToNewScreen(SCR_SURETODELETE);
                break;
            }
        }
        break;
    case MENUOPT_SELECTSAVESLOT:
        if (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType >= TI_SLOT1 &&
            aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTextType <= TI_SLOT8)
        {
            m_field15f = CurrentOption - 1;
            SwitchToNewScreen(SCR_SAVEGAMEPROCEED);
        }
        break;
    case MENUOPT_LOAD_MISSION:
        CGame::bMissionPackGame = CurrentSelectedMissionPack;
        DoSettingsBeforeStartingAGame();
        break;
    case MENUOPT_NEWGAME:
        CGame::bMissionPackGame = 0;
        DoSettingsBeforeStartingAGame();
        m_field32 = true;
        break;
    case MENUOPT_LEAVESAFEHOUSE:
        m_field32 = true;
        break;
    }
}

// Android's handles only the brief. PC's also saves the stats (S) and has the map's controls, which Android's
// Menu_MapUpdate (MobileMenuMap.cpp) took over, hence its names: zooming, moving the map and the cursor (MAP_AREA,
// m_field70) with the keys, the pad or the mouse, the waypoint and the legend's blip menu
void CMenuManager::CheckSliderMovement(int8 LeftRight)
{
    switch (aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nAction)
    {
    case MENUOPT_SLIDER_BRIGHTNESS:
        m_field3c += LeftRight * BRIGHTNESS_STEP;
        m_field3c = MAX(0, m_field3c);
        m_field3c = MIN(m_field3c, BRIGHTNESS_MAX);
        gamma.setGamma(m_field3c / BRIGHTNESS_GAMMA_SCALE, false);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_MUSICVOLUME:
        m_PrefsMusicVolume += LeftRight * VOLUME_STEP;
        m_PrefsMusicVolume = MAX(0, m_PrefsMusicVolume);
        m_PrefsMusicVolume = MIN(m_PrefsMusicVolume, VOLUME_MAX);
        AudioEngine.SetMusicMasterVolume(m_PrefsMusicVolume);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_SFXVOLUME:
        m_PrefsSfxVolume += LeftRight * VOLUME_STEP;
        m_PrefsSfxVolume = MAX(0, m_PrefsSfxVolume);
        m_PrefsSfxVolume = MIN(m_PrefsSfxVolume, VOLUME_MAX);
        AudioEngine.SetEffectsMasterVolume(m_PrefsSfxVolume);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_LOD:
        if (LeftRight > 0)
            m_PrefsLOD += (LOD_MAX - LOD_MIN) / LOD_NUM_STEPS;
        else
            m_PrefsLOD -= (LOD_MAX - LOD_MIN) / LOD_NUM_STEPS;
        if (m_PrefsLOD > LOD_MAX)
            m_PrefsLOD = LOD_MAX;
        if (m_PrefsLOD < LOD_MIN)
            m_PrefsLOD = LOD_MIN;
        CRenderer::SetLodDistanceScale(m_PrefsLOD);
        SaveSettings();
        break;
    case MENUOPT_SLIDER_MS_SPD_HORIZONTAL:
    {
        // the next place up or down from the speed, which a gta_sa.set from PC can have between two of them
        float Position = MouseAccelSliderPosition(CCamera::m_fMouseAccelHorzntl);
        float Place = LeftRight > 0 ? CMaths::Floor(Position + 0.01f) + 1.0f : CMaths::Ceil(Position - 0.01f) - 1.0f;
        Place = MAX(0.0f, MIN(Place, MOUSE_ACCEL_SLIDER_POSITIONS - 1.0f));
        CCamera::m_fMouseAccelHorzntl =
            MAX_HORIZ_MOUSE_ACCEL *
            CMaths::Pow(2.0f, (Place - (MOUSE_ACCEL_SLIDER_POSITIONS - 1)) / MOUSE_ACCEL_STEPS_PER_DOUBLING);
        SaveSettings();
    }
        break;
    }
}

void CMenuManager::SwitchToNewScreen(int8 newCurrentScreen)
{
    PreviousScreen = CurrentScreen;
    DisplayWarningScreenForUnboundControls = REDEFINE_ERROR_UNBOUND_OK;
    ResetHelperText();
    if (CurrentScreen == SCR_DISPLAY)
    {
        m_PrefsAntiAliasingDisp = m_PrefsAntiAliasing;
        m_PrefsResolutionDisp = m_PrefsResolution;
    }

    if (newCurrentScreen && newCurrentScreen != SCREEN_GO_BACK)
    {
        CurrentOption = 0;
        CurrentScreen = newCurrentScreen;
    }

    if (newCurrentScreen == SCREEN_GO_BACK)
    {
        if (m_MainMenu)
        {
            switch (CurrentScreen)
            {
            case SCR_GAME:
                CurrentOption = 0;
                break;
            case SCR_OPTIONS:
                CurrentOption = 1;
                break;
            case SCR_QUIT:
                CurrentOption = 2;
                break;
            default:
                CurrentOption = aScreens[CurrentScreen].m_nParentOption;
                break;
            }
        }
        else
            CurrentOption = aScreens[CurrentScreen].m_nParentOption;
        CurrentScreen = aScreens[CurrentScreen].m_nParentScreen;
    }
    else if (!newCurrentScreen)
    {
        CurrentScreen = aScreens[CurrentScreen].m_aEntries[CurrentOption].m_nTargetMenu;
        CurrentOption = 0;
    }

    if (CurrentScreen == SCR_SAVEGAMELIST)
        CurrentOption = 9;

    if (PreviousScreen == SCR_AUDIO)
    {
        AudioEngine.StopRadio(NULL, false);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    }
    if (CurrentScreen == SCR_AUDIO)
        AudioEngine.StartRadio(m_PrefsRadioStation, 0);

    if (m_MainMenu)
    {
        switch (CurrentScreen)
        {
        case SCR_NEWGAME:
            CGame::bMissionPackGame = 0;
            DoSettingsBeforeStartingAGame();
            m_field32 = true;
            break;
        case SCR_LOADMISSION:
            CGame::bMissionPackGame = CurrentSelectedMissionPack;
            DoSettingsBeforeStartingAGame();
            m_field32 = true;
            break;
        case SCR_SURETOLOAD:
            CurrentScreen = SCR_LOAD_WARNING;
            break;
        }
    }
}

bool8 CMenuManager::CheckFrontEndUpInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetUpArrowJustDown() || CPad::GetPad(CurrentPadInUse)->GetAnaloguePadUp() ||
           CPad::GetPad(CurrentPadInUse)->DPadUpJustDown();
}

bool8 CMenuManager::CheckFrontEndDownInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetDownArrowJustDown() ||
           CPad::GetPad(CurrentPadInUse)->GetAnaloguePadDown() || CPad::GetPad(CurrentPadInUse)->DPadDownJustDown();
}

bool8 CMenuManager::CheckFrontEndLeftInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetLeftArrowJustDown() ||
           CPad::GetPad(CurrentPadInUse)->GetAnaloguePadLeft() || CPad::GetPad(CurrentPadInUse)->DPadLeftJustDown();
}

bool8 CMenuManager::CheckFrontEndRightInput()
{
    return CPad::GetPad(CurrentPadInUse)->GetRightArrowJustDown() ||
           CPad::GetPad(CurrentPadInUse)->GetAnaloguePadRight() || CPad::GetPad(CurrentPadInUse)->DPadRightJustDown();
}

void CMenuManager::ScrollRadioStations(Int8 direction)
{
    if (m_PrefsRadioStation && !AudioEngine.IsCutsceneTrackActive())
    {
        m_PrefsRadioStation += direction;
        if (m_PrefsRadioStation <= 0)
            m_PrefsRadioStation = RS_OFF;
        if (m_PrefsRadioStation >= NUM_RADIO_STATIONS)
            m_PrefsRadioStation = RS_CLASSIC_HIP_HOP;
        AudioEngine.RetuneRadio(m_PrefsRadioStation);
        SaveSettings();
    }
}

void CMenuManager::AdditionalOptionInput(bool8 *pGoUpMenu, bool8 *pGoDownMenu)
{
    switch (CurrentScreen)
    {
    case SCR_MAP:
        if (!m_field5b)
        {
            static UInt32 LastMapPress;
            CVector2D radarPt;
            CVector2D screenPt;
            Int32 max_n = MAP_WINDOW_TOP;
            Int32 max_s = MAP_WINDOW_BOTTOM;
            Int32 max_w = MAP_WINDOW_LEFT;
            Int32 max_e = MAP_WINDOW_RIGHT;

            FrontEndMenuManager.DisplayingMap = true;

            float map_limit_top, map_limit_bottom, map_limit_left, map_limit_right;
            CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);

            float centre_pos_x = MAP_CENTRE_X - MAP_OFFSET_X;
            float centre_pos_y = MAP_CENTRE_Y - MAP_OFFSET_Y;
            float percentage_x = centre_pos_x / NEW_MAP_SCALE;
            float percentage_y = centre_pos_y / NEW_MAP_SCALE;

            if (m_field30 < 0)
            {
                // the waypoint
                if (CPad::GetPad(CurrentPadInUse)->ButtonCircleJustDown() ||
                    (CPad::GetPad(CurrentPadInUse)->GetRightMouseButtonJustDown() &&
                     !CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn()) ||
                    (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['T'] &&
                     !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['T']) ||
                    (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['t'] &&
                     !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['t']))
                {
                    if (!CTheScripts::HideAllFrontEndMapBlips && !CTheScripts::bPlayerIsOffTheMap)
                    {
                        if (m_field2c)
                        {
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                            CRadar::ClearBlip(m_field2c);
                            m_field2c = 0;
                        }
                        else
                        {
                            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                            m_field2c = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(m_field70, m_field74, 0.0f), 0,
                                                             BLIPDISPLAY_BLIPONLY, "CODEWAY");
                            CRadar::SetBlipSprite(m_field2c, RADAR_SPRITE_WAYPOINT);
                        }
                    }
                }

                // zooming out
                // a mouse wheel's notch lasts one frame: it zooms whether a step is due or not (MAP_PRESS_DUE, #4956)
                if ((((CPad::GetPad(CurrentPadInUse)->NewState.LeftShoulder2 &&
                       !CPad::GetPad(CurrentPadInUse)->NewState.RightShoulder2) ||
                      CPad::GetPad(CurrentPadInUse)->NewKeyState.kPGUP) &&
                     MAP_PRESS_DUE(LastMapPress)) ||
                    CPad::GetPad(CurrentPadInUse)->GetMsWheelForward())
                {
                    if (NEW_MAP_SCALE < MAP_MAX_SCALE)
                    {
                        NEW_MAP_SCALE += MAP_ZOOM_STEP;
                        if (CPad::GetPad(CurrentPadInUse)->GetMsWheelForward())
                            NEW_MAP_SCALE += MAP_ZOOM_STEP_WHEEL;
                        float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                        float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                        MAP_OFFSET_X -= amount_to_adjust_x;
                        MAP_OFFSET_Y -= amount_to_adjust_y;
                    }
                    else
                        NEW_MAP_SCALE = MAP_MAX_SCALE;

                    CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                    CRadar::LimitRadarPoint(radarPt);
                    CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

                    while (screenPt.x > max_e - MAP_CURSOR_MARGIN)
                    {
                        m_field70 -= 1.0f;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                    }
                    while (screenPt.x < max_w + MAP_CURSOR_MARGIN)
                    {
                        m_field70 += 1.0f;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                    }
                    while (screenPt.y < max_n + MAP_CURSOR_MARGIN)
                    {
                        m_field74 -= 1.0f;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                    }
                    while (screenPt.y > max_s - MAP_CURSOR_MARGIN)
                    {
                        m_field74 += 1.0f;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                    }
                }

                // zooming in
                // as zooming out's (#4956)
                if ((((CPad::GetPad(CurrentPadInUse)->NewState.RightShoulder2 &&
                       !CPad::GetPad(CurrentPadInUse)->NewState.LeftShoulder2) ||
                      CPad::GetPad(CurrentPadInUse)->NewKeyState.kPGDN) &&
                     MAP_PRESS_DUE(LastMapPress)) ||
                    CPad::GetPad(CurrentPadInUse)->GetMsWheelBackward())
                {
                    if (NEW_MAP_SCALE > MAP_MIN_SCALE)
                    {
                        NEW_MAP_SCALE -= MAP_ZOOM_STEP;
                        if (CPad::GetPad(CurrentPadInUse)->GetMsWheelBackward())
                            NEW_MAP_SCALE -= MAP_ZOOM_STEP_WHEEL;
                        float amount_to_adjust_x = percentage_x * NEW_MAP_SCALE - centre_pos_x;
                        float amount_to_adjust_y = percentage_y * NEW_MAP_SCALE - centre_pos_y;
                        MAP_OFFSET_X -= amount_to_adjust_x;
                        MAP_OFFSET_Y -= amount_to_adjust_y;
                    }
                    else
                        NEW_MAP_SCALE = MAP_MIN_SCALE;
                }

                CRadar::TransformRealWorldPointToRadarSpace(radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                CRadar::LimitRadarPoint(radarPt);
                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);

                int16 XAxis;
                int16 YAxis;

                XAxis = 0;
                YAxis = 0;
                if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kUP)
                    YAxis = -MAP_AXIS_MAX;
                if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kDOWN)
                    YAxis = MAP_AXIS_MAX;
                if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kLEFT)
                    XAxis = -MAP_AXIS_MAX;
                if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kRIGHT)
                    XAxis = MAP_AXIS_MAX;
                if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX)
                    XAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX;
                if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickY)
                    YAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickY;
                if (CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX)
                    XAxis = CPad::GetPad(CurrentPadInUse)->NewState.LeftStickX;
                if (CPad::GetPad(CurrentPadInUse)->NewState.DPadUp)
                    YAxis = -(CPad::GetPad(CurrentPadInUse)->NewState.DPadUp * MAP_DPAD_SCALE);
                if (CPad::GetPad(CurrentPadInUse)->NewState.DPadDown)
                    YAxis = CPad::GetPad(CurrentPadInUse)->NewState.DPadDown * MAP_DPAD_SCALE;
                if (CPad::GetPad(CurrentPadInUse)->NewState.DPadLeft)
                    XAxis = -(CPad::GetPad(CurrentPadInUse)->NewState.DPadLeft * MAP_DPAD_SCALE);
                if (CPad::GetPad(CurrentPadInUse)->NewState.DPadRight)
                    XAxis = CPad::GetPad(CurrentPadInUse)->NewState.DPadRight * MAP_DPAD_SCALE;

                // the mouse: held down on the map it moves the map, else the cursor follows it
                uint8 ScrollSpeed = MAP_SCROLL_SPEED_KEYS;
                bool8 bMoveMap = false;
                if (DisplayTheMouse)
                {
                    ScrollSpeed = MAP_SCROLL_SPEED_MOUSE;
                    if (MousePosY > StretchY(MAP_WINDOW_TOP) && MousePosY < StretchY(MAP_WINDOW_BOTTOM) && MousePosX > StretchX(MAP_WINDOW_LEFT) &&
                        MousePosX < StretchX(MAP_WINDOW_RIGHT))
                    {
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        if (CPad::GetPad(CurrentPadInUse)->GetLeftMouseButtonOn())
                        {
                            bMoveMap = true;
                            if (MousePosX < RsGlobal.screenWidth / 2)
                                XAxis = -(MAP_AXIS_MAX - MousePosX / StretchX(MAP_CENTRE_X) * MAP_AXIS_MAX);
                            else if (MousePosX > RsGlobal.screenWidth / 2)
                                XAxis = (MousePosX - StretchX(MAP_CENTRE_X)) / StretchX(MAP_CENTRE_X) * MAP_AXIS_MAX;
                            if (MousePosY < RsGlobal.screenHeight / 2)
                                YAxis = -(MAP_AXIS_MAX - MousePosY / StretchY(MAP_CENTRE_Y) * MAP_AXIS_MAX);
                            else if (MousePosY > RsGlobal.screenHeight / 2)
                                YAxis = (MousePosY - StretchY(MAP_CENTRE_Y)) / StretchY(MAP_CENTRE_Y) * MAP_AXIS_MAX;
                        }
                        else
                        {
                            XAxis = 0;
                            YAxis = 0;
                            while (MousePosX < StretchX(screenPt.x) && screenPt.x > max_w + MAP_CURSOR_MARGIN)
                            {
                                m_field70 -= MAP_MOUSE_DRAG_STEP;
                                CRadar::TransformRealWorldPointToRadarSpace(
                                    radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                            while (MousePosX > StretchX(screenPt.x) && screenPt.x < max_e - MAP_CURSOR_MARGIN)
                            {
                                m_field70 -= -MAP_MOUSE_DRAG_STEP;
                                CRadar::TransformRealWorldPointToRadarSpace(
                                    radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                            while (MousePosY < StretchY(screenPt.y) && screenPt.y > max_n + MAP_CURSOR_MARGIN)
                            {
                                m_field74 += MAP_MOUSE_DRAG_STEP;
                                CRadar::TransformRealWorldPointToRadarSpace(
                                    radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                            while (MousePosY > StretchY(screenPt.y) && screenPt.y < max_s - MAP_CURSOR_MARGIN)
                            {
                                m_field74 -= MAP_MOUSE_DRAG_STEP;
                                CRadar::TransformRealWorldPointToRadarSpace(
                                    radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                                CRadar::LimitRadarPoint(radarPt);
                                CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                            }
                        }
                    }
                }
                else
                    bMoveMap = true;

                // the map moves until it reaches its edge, then the cursor does
                if (XAxis > 0)
                {
                    if (map_limit_right <= max_e || screenPt.x < MAP_CENTRE_X || !bMoveMap)
                    {
                        if (MAP_PRESS_DUE(LastMapPress) && screenPt.x < max_e - MAP_CURSOR_MARGIN)
                            m_field70 -= (-XAxis / MAP_AXIS_MAX) * (ScrollSpeed * MAP_SCROLL_STEP);
                    }
                    else
                    {
                        if (MAP_PRESS_DUE(LastMapPress))
                            MAP_OFFSET_X -= (XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        while (map_limit_right > max_e && screenPt.x < MAP_CENTRE_X)
                        {
                            m_field70 += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(
                                radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }
                }
                if (XAxis < 0)
                {
                    if (map_limit_left >= max_w || screenPt.x > MAP_CENTRE_X || !bMoveMap)
                    {
                        if (MAP_PRESS_DUE(LastMapPress) && screenPt.x > max_w + MAP_CURSOR_MARGIN)
                            m_field70 += ScrollSpeed * MAP_SCROLL_STEP * (XAxis / MAP_AXIS_MAX);
                    }
                    else
                    {
                        if (MAP_PRESS_DUE(LastMapPress))
                            MAP_OFFSET_X += (-XAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        while (map_limit_left < max_w && screenPt.x > MAP_CENTRE_X)
                        {
                            m_field70 -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(
                                radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }
                }
                if (YAxis > 0)
                {
                    if (map_limit_bottom <= max_s || screenPt.y < MAP_CENTRE_Y || !bMoveMap)
                    {
                        if (MAP_PRESS_DUE(LastMapPress) && screenPt.y < max_s - MAP_CURSOR_MARGIN)
                            m_field74 -= ScrollSpeed * MAP_SCROLL_STEP * (YAxis / MAP_AXIS_MAX);
                    }
                    else
                    {
                        if (MAP_PRESS_DUE(LastMapPress))
                            MAP_OFFSET_Y -= (YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        while (map_limit_bottom > max_s && screenPt.y < MAP_CENTRE_Y)
                        {
                            m_field74 -= 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(
                                radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }
                }
                if (YAxis < 0)
                {
                    if (map_limit_top >= max_n || screenPt.y > MAP_CENTRE_Y || !bMoveMap)
                    {
                        if (MAP_PRESS_DUE(LastMapPress) && screenPt.y > max_n + MAP_CURSOR_MARGIN)
                            m_field74 += (-YAxis / MAP_AXIS_MAX) * (ScrollSpeed * MAP_SCROLL_STEP);
                    }
                    else
                    {
                        if (MAP_PRESS_DUE(LastMapPress))
                            MAP_OFFSET_Y += (-YAxis / MAP_AXIS_MAX) * MAP_SCROLL_STEP;
                        CRadar::TransformRealWorldPointToRadarSpace(radarPt,
                                                                    CVector2D(CVector(m_field70, m_field74, 0.0f)));
                        CRadar::LimitRadarPoint(radarPt);
                        CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        while (map_limit_top < max_n && screenPt.y > MAP_CENTRE_Y)
                        {
                            m_field74 += 1.0f;
                            CRadar::TransformRealWorldPointToRadarSpace(
                                radarPt, CVector2D(CVector(m_field70, m_field74, 0.0f)));
                            CRadar::LimitRadarPoint(radarPt);
                            CRadar::TransformRadarPointToScreenSpace(screenPt, radarPt);
                        }
                    }
                }

                CalculateMapLimits(&map_limit_top, &map_limit_bottom, &map_limit_left, &map_limit_right);
                if (map_limit_left > max_w)
                    MAP_OFFSET_X -= map_limit_left - max_w;
                if (map_limit_right < max_e)
                    MAP_OFFSET_X += max_e - map_limit_right;
                if (map_limit_top > max_n)
                    MAP_OFFSET_Y -= map_limit_top - max_n;
                if (map_limit_bottom < max_s)
                    MAP_OFFSET_Y += max_s - map_limit_bottom;

                if (m_field70 > RADAR_MAP_HALF_WIDTH)
                    m_field70 = RADAR_MAP_HALF_WIDTH;
                if (m_field70 < -RADAR_MAP_HALF_WIDTH)
                    m_field70 = -RADAR_MAP_HALF_WIDTH;
                if (m_field74 > RADAR_MAP_HALF_WIDTH)
                    m_field74 = RADAR_MAP_HALF_WIDTH;
                if (m_field74 < -RADAR_MAP_HALF_WIDTH)
                    m_field74 = -RADAR_MAP_HALF_WIDTH;
            }

            // space held shows the legend's groups (m_field45) as a menu of their own, to switch on and off. The five
            // texts are set one by one, both times: as loops they compile to the same code, but the first
            // CalculateMapLimits above then adds MAP_OFFSET_X and NEW_MAP_SCALE the other way round
            // (docs/symptoms/2026-11-13-0356-*)
            char BlipText[NUM_MAP_LEGEND_GROUPS][10];
            if (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii[' '] &&
                CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii[' '] && m_field30 == MENU_NONE)
            {
                AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);
                m_field30 = CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, "FEP_OPT", StretchX(77.0f), StretchY(250.0f),
                                                       StretchX(100.0f), 2, true, true, true);
                CMenuSystem::InsertMenu(m_field30, 0, NULL, "FED_BL1", "FED_BL2", "FED_BL3", "FED_BL4", "FED_BL5",
                                        NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                if (m_field45[0])
                    strcpy(BlipText[0], "FEM_ON");
                else
                    strcpy(BlipText[0], "FEM_OFF");
                if (m_field45[1])
                    strcpy(BlipText[1], "FEM_ON");
                else
                    strcpy(BlipText[1], "FEM_OFF");
                if (m_field45[2])
                    strcpy(BlipText[2], "FEM_ON");
                else
                    strcpy(BlipText[2], "FEM_OFF");
                if (m_field45[3])
                    strcpy(BlipText[3], "FEM_ON");
                else
                    strcpy(BlipText[3], "FEM_OFF");
                if (m_field45[4])
                    strcpy(BlipText[4], "FEM_ON");
                else
                    strcpy(BlipText[4], "FEM_OFF");
                CMenuSystem::InsertMenu(m_field30, 1, NULL, BlipText[0], BlipText[1], BlipText[2], BlipText[3],
                                        BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
            }
            if (m_field30 >= 0)
            {
                Int8 Accepted = CMenuSystem::CheckForAccept(m_field30);
                if (Accepted >= 0)
                {
                    m_field45[Accepted] = !m_field45[Accepted];
                    if (m_field45[0])
                        strcpy(BlipText[0], "FEM_ON");
                    else
                        strcpy(BlipText[0], "FEM_OFF");
                    if (m_field45[1])
                        strcpy(BlipText[1], "FEM_ON");
                    else
                        strcpy(BlipText[1], "FEM_OFF");
                    if (m_field45[2])
                        strcpy(BlipText[2], "FEM_ON");
                    else
                        strcpy(BlipText[2], "FEM_OFF");
                    if (m_field45[3])
                        strcpy(BlipText[3], "FEM_ON");
                    else
                        strcpy(BlipText[3], "FEM_OFF");
                    if (m_field45[4])
                        strcpy(BlipText[4], "FEM_ON");
                    else
                        strcpy(BlipText[4], "FEM_OFF");
                    CMenuSystem::InsertMenu(m_field30, 1, NULL, BlipText[0], BlipText[1], BlipText[2], BlipText[3],
                                            BlipText[4], NULL, NULL, NULL, NULL, NULL, NULL, NULL);
                    if (CMenuSystem::CheckForSelected(m_field30) == NUM_MAP_LEGEND_GROUPS - 1)
                        CMenuSystem::SetActiveMenuItem(m_field30, 0);
                    else
                        CMenuSystem::SetActiveMenuItem(m_field30, CMenuSystem::CheckForSelected(m_field30) + 1);
                }
                if (!CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii[' '] &&
                    !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii[' '])
                {
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
                    CMenuSystem::SwitchOffMenu(m_field30);
                    m_field30 = MENU_NONE;
                }
            }

            // L shows and hides the legend
            if ((CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['L'] &&
                 !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['L']) ||
                (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['l'] &&
                 !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['l']))
                m_PrefsShowLegend = !m_PrefsShowLegend;

            if (MAP_PRESS_DUE(LastMapPress))
                LastMapPress = GETTIMEINMILLISECONDS();

            FrontEndMenuManager.DisplayingMap = false;
        }
        break;
    case SCR_BRIEF:
        if (CheckFrontEndUpInput())
        {
            if (BriefDisplay < BRIEF_DISPLAY_MAX && CMessages::PreviousBriefs[BriefDisplay + 1].pMessage)
            {
                BriefDisplay++;
                *pGoUpMenu = true;
            }
        }
        if (CheckFrontEndDownInput())
        {
            if (BriefDisplay > NUM_BRIEFS_SHOWN - 1)
            {
                BriefDisplay--;
                *pGoDownMenu = true;
            }
        }
        break;
    case SCR_STATS:
        if ((CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['S'] &&
             !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['S']) ||
            (CPad::GetPad(CurrentPadInUse)->NewKeyState.kAscii['s'] &&
             !CPad::GetPad(CurrentPadInUse)->OldKeyState.kAscii['s']))
            SaveStatsToFile();
        break;
    }
}

void CMenuManager::ProcessFileActions()
{
    bool8 action_done = false;  // unused: the DWARF's (2458, const 0), as are DeleteSuccessFull and the order below

    // each action waits a frame (the Currently* flags), so its warning screen is drawn before the slow work starts
    switch (CurrentScreen)
    {
    case SCR_DELETE_WARNING:
        static bool8 CurrentlyDeleting;
        if (!CurrentlyDeleting)
            CurrentlyDeleting = true;
        else
        {
            bool DeleteSuccessFull = false;
            if (PcSaveHelper.DeleteSlot(m_field15f))
            {
                PcSaveHelper.PopulateSlotInfo();
                SwitchToNewScreen(SCR_DELETE_SUCCESS);
                CurrentOption = 1;
            }
            else
                JumpToGenericMessageScreen(SCR_LOAD_INFO, "FES_DEL", "FES_DEE");
            CurrentlyDeleting = false;
        }
        break;
    case SCR_SAVE_WARNING_SCR:
        static bool8 CurrentlySaving;
        if (!CurrentlySaving)
            CurrentlySaving = true;
        else
        {
            Int8 SaveSucessFull = 0;
            bool8 found_pack = true;
            if (CGame::bMissionPackGame > 0)
            {
                CFileMgr::SetDirMyDocuments();
                sprintf(gString, "MPACK//MPACK%d//SCR.SCM", CGame::bMissionPackGame);
                s_native fid = CFileMgr::OpenFile(gString, "rb");
                if (fid > 0)
                {
                    CFileMgr::CloseFile(fid);
                    // Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2113).
                    // found_pack is already true here. The second copy of the constant gives
                    // found_pack ebx ahead of SaveSucessFull, and the load case's two `true`s bl
                    // (docs/symptoms/2026-11-13-0337-*). Not an S1 copy (m1s1): found_pack assigned on every path
                    // with no initial value is 298 bytes off, and splitting either `found_pack ||` test, with or
                    // without this store, leaves copies cl doesn't merge (0x1fd/0x1f1 against 0x1f0). The DWARF's
                    // action_done, DeleteSuccessFull and SaveSucessFull-first order don't take it away either
                    found_pack = true;
                }
                else
                    found_pack = false;
            }
            if (found_pack || CGame::bMissionPackGame == 0)
            {
                SaveSucessFull = PcSaveHelper.SaveSlot(m_field15f);
                PcSaveHelper.PopulateSlotInfo();
            }
            if (SaveSucessFull == NO_ERR_SUCCESS && (found_pack || CGame::bMissionPackGame == 0))
                SwitchToNewScreen(SCR_SAVE_SUCCESS);
            else if (CGame::bMissionPackGame > 0 && !found_pack)
                JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_NIM");
            else
                JumpToGenericMessageScreen(SCR_SAVE_INFO, "FET_SG", "FES_CMP");
            CurrentlySaving = false;
        }
        break;
    case SCR_LOAD_WARNING:
        static bool8 CurrentlyLoading;
        if (!CurrentlyLoading)
            CurrentlyLoading = true;
        else
        {
            if (CGenericGameStorage::CheckSlotDataValid(m_field15f))
            {
                if (!m_MainMenu)
                    DoSettingsBeforeStartingAGame();
                m_field32 = true;
                CGame::bMissionPackGame = 0;
                WantsToLoad = true;
            }
            else
                JumpToGenericMessageScreen(SCR_LOAD_INFO, "FET_LG", "FES_LCE");
            CurrentlyLoading = false;
        }
        break;
    }
}

void CMenuManager::SetFrontEndRenderStates()
{
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
}

void CMenuManager::SetDefaultPreferences(int8 ScreenToDefault)
{
    switch (ScreenToDefault)
    {
    case SCR_AUDIO:
        m_PrefsSfxVolume = VOLUME_MAX;
        m_PrefsMusicVolume = VOLUME_MAX;
        m_PrefsAudioOutputMode = AE_OUTPUT_MODE_STEREO;
        m_PrefsUseBass = true;
        m_PrefsAutoRetune = true;
        m_PrefsAutoMediaScan = false;
        m_PrefsPlayMode = AE_PLAY_MODE_RADIO;
        AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
        AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
        AudioEngine.SetBassEnhanceOnOff(FrontEndMenuManager.m_PrefsUseBass);
        AudioEngine.SetRadioAutoRetuneOnOff(FrontEndMenuManager.m_PrefsAutoRetune);
        break;
    case SCR_DISPLAY:
    case SCR_DISPLAY_ADVANCED:
        g_fx.SetFxQuality(FX_QUALITY_HIGH);
        m_field3c = BRIGHTNESS_DEFAULT;
        gamma.setGamma(GAMMA_DEFAULT, true);
        m_PrefsLOD = LOD_DEFAULT;
        CRenderer::SetLodDistanceScale(m_PrefsLOD);
        m_PrefsFrameLimiter = true;
        m_PrefsDisplayHud = true;
        m_PrefsSavePhotosToGallery = true;
        m_PrefsMipMap = true;
        m_PrefsAntiAliasing = 1;
        m_PrefsAntiAliasingDisp = 1;
        m_PrefsUseWideScreen = false;
        m_PrefsShowLegend = false;
        m_field24 = 0;
        m_PrefsResolutionDisp = m_PrefsResolution;
        for (int32 i = 0; i < NUM_MAP_LEGEND_GROUPS; i++)
            m_field45[i] = true;
        m_PrefsShowSubtitles = false;
        break;
    case SCR_CONTROLLER_CONFIG_PC:
        m_ControlMethod = 0;
        MousePointerStateHelper.SetUpAndDownInverted(false);
        CVehicle::m_bEnableMouseSteering = false;
        CCamera::m_fMouseAccelHorzntl = MOUSE_ACCEL_DEFAULT;
        CCamera::m_bUseMouse3rdPerson = true;
#if defined(PLATFORM_PSP)
        m_ControlMethod = CONTROL_METHOD_JOYPAD;  // (the PSP's pad)
        CCamera::m_bUseMouse3rdPerson = false;
#endif
        CVehicle::m_bEnableMouseFlying = true;
        m_PrefsJoyLeftXInvert = false;
        m_PrefsJoyLeftYInvert = false;
        m_PrefsJoyRightXInvert = false;
        m_PrefsJoyRightYInvert = false;
        m_PrefsJoyLeftAxisInvert = false;
        m_PrefsJoyRightAxisInvert = false;
        break;
    }
}

// Android's CalculateMapLimits (MobileMenuMap.cpp), there a function of its own without the widescreen test. The
// parentheses decide the load order (without them on the first two, pLeft is loaded before the bottom's sum)
void CMenuManager::CalculateMapLimits(float *pTop, float *pBottom, float *pLeft, float *pRight)
{
    *pTop = (MAP_OFFSET_Y - NEW_MAP_SCALE);
    *pBottom = (MAP_OFFSET_Y + NEW_MAP_SCALE);
    *pLeft = (MAP_OFFSET_X - NEW_MAP_SCALE);
    *pRight = (MAP_OFFSET_X + NEW_MAP_SCALE);
}

bool8 CMenuManager::HasLanguageChanged()
{
    if (m_previousLanguage != m_PrefsLanguage)
    {
        m_previousLanguage = m_PrefsLanguage;
        return true;
    }
    return false;
}

void CMenuManager::ProcessStreaming(bool8 bLoadAllModels)
{
    if (m_field5c && CurrentScreen == SCR_MAP && InOptionsMenu && !m_field5a)
    {
        float SECTION_SCALE = NEW_MAP_SCALE / (RADAR_NUM_TILES / 2);

        float xxx = MAP_OFFSET_X - NEW_MAP_SCALE;
        float yyy = MAP_OFFSET_Y - NEW_MAP_SCALE;

        // stream in the map's sections (12x12) on screen or within three sections of it, and drop the others (as
        // Android's Menu_MapUpdate, with PC's screen edges)
        for (uint8 i = 0; i < RADAR_NUM_TILES; i++)
        {
            for (uint8 j = 0; j < RADAR_NUM_TILES; j++)
            {
                if (xxx + i * SECTION_SCALE > MAP_WINDOW_LEFT - SECTION_SCALE * MAP_STREAM_MARGIN &&
                    yyy + j * SECTION_SCALE > MAP_WINDOW_TOP - SECTION_SCALE * MAP_STREAM_MARGIN &&
                    xxx + (i + 1) * SECTION_SCALE < MAP_WINDOW_RIGHT + SECTION_SCALE * MAP_STREAM_MARGIN &&
                    yyy + (j + 1) * SECTION_SCALE < MAP_WINDOW_BOTTOM + SECTION_SCALE * MAP_STREAM_MARGIN)
                    CRadar::RequestMapSection(i, j);
                else
                    CRadar::RemoveMapSection(i, j);
            }
        }

        if (!bLoadAllModels)
            CStreaming::LoadRequestedModels();
        else
        {
            CStreaming::LoadAllRequestedModels(false);
            m_field5b = false;
        }
    }
}

uint8 CMenuManager::GetNumberOfMenuOptions()
{
    static int32 oldCurrentScreen = FRONTEND_NONE;
    static uint8 num_options = 0;

    if (CurrentScreen != SCR_MAP && CurrentScreen != SCR_BRIEF)
    {
        if (oldCurrentScreen != CurrentScreen)
        {
            num_options = 0;
            for (uint8 c = 0; c < NUM_MENU_ENTRIES; c++)
            {
                if (aScreens[CurrentScreen].m_aEntries[c].m_nAction == MENUOPT_NONE)
                    break;
                if (aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENU_SUBTITLE &&
                    aScreens[CurrentScreen].m_aEntries[c].m_nAction != MENUOPT_SKIP)
                    num_options++;
            }
            oldCurrentScreen = CurrentScreen;
        }
        return num_options;
    }
    return 2;
}

// The parentheses round SetScaleLang's first argument decide where cl puts its `add esp, 8` (after the load of
// Rectangle.bottom without them)
void CMenuManager::DrawWindow(const CRect &Rectangle, char *Header, uint8 FadedAmount, CRGBA colour, uint8 swirls,
                              bool8 background)
{
    float pos;

    if (background)
        CSprite2d::DrawRect(Rectangle, colour);
    if (Header && Header[0])
    {
        CFont::SetWrapx(Rectangle.right);
        CFont::SetColor(CRGBA(225 - FadedAmount, 225 - FadedAmount, 225 - FadedAmount, 255));
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::SetEdge(2);
        CFont::SetOrientation(FO_LEFT);
        CFont::SetFontStyle(FO_FONT_STYLE_BANK);
        CFont::SetScaleLang(HUD_MULT_X,
                            1.4f * (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT));
        if (Rectangle.bottom < Rectangle.top)
            pos = Rectangle.bottom;
        else
            pos = Rectangle.top;
        CFont::PrintString(Rectangle.left + 10.0f * HUD_MULT_X,
                           pos - 16.0f * (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT), TheText.Get(Header));
    }
}

void CMenuManager::DrawWindowedText(float x, float y, float width, char *Header, char *Body, uint8 align)
{
    CRect TextBox;

    CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
    CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
    CFont::SetCentreSize(width - 2.0f * SCALE_HUD_X(10.0f));
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetOrientation(align);
    CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
    CFont::GetTextRect(&TextBox, x, y, TheText.Get(Body));
    TextBox.left -= 4.0f;
    TextBox.bottom += StretchY(22.0f);
    CSprite2d::DrawRect(TextBox, CRGBA(0, 0, 0, 190));

    CFont::SetColor(CRGBA(225, 225, 225, 255));
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetEdge(2);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetFontStyle(FO_FONT_STYLE_BANK);
    CFont::SetScaleLang(1.1f * HUD_MULT_X,
                        1.4f * (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT));
    CFont::SetWrapx(TextBox.right);
    if (Header && Header[0])
        CFont::PrintString(TextBox.left + 20.0f * HUD_MULT_X,
                           TextBox.top - 16.0f * (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT), TheText.Get(Header));

    if (Body && Body[0])
    {
        CFont::SetWrapx(x + width - SCALE_HUD_X(10.0f));
        CFont::SetRightJustifyWrap(x - width + SCALE_HUD_X(10.0f));
        CFont::SetCentreSize(width - 2.0f * SCALE_HUD_X(10.0f));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetOrientation(align);
        CFont::SetScale(StretchX(0.7f), StretchY(1.0f));
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetDropShadowPosition(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));
        CFont::PrintString(x, 15.0f * (RsGlobal.screenHeight / DEFAULT_HUD_HEIGHT) + y, TheText.Get(Body));
    }
}

void CMenuManager::MessageScreen(const char *pMsg, bool bClearScreen, bool bLoadingScreen)
{
    if (!bLoadingScreen)
    {
        if (!RsCameraBeginUpdate(Scene.camera))
            return;
        if (bClearScreen)
            CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    }
    CSprite2d::SetRecipNearClip();
    CSprite2d::InitPerFrame();
    CFont::InitPerFrame();
    DefinedState2d();
    CRect ScreenRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight);
    CRGBA ScreenColor(255, 255, 255, 255);
    if (bClearScreen)
        CSprite2d::DrawRect(CRect(0.0f, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight), CRGBA(0, 0, 0, 255));
    // Widescreen (#5554): the message's window is drawn as a 4:3 screen in the middle, as the menus are
    CSprite2d::BeginCentred43();
    SmallMessageScreen(pMsg);
    RenderFontBuffer();
    CSprite2d::EndCentred43();
}

// SCALE_HUD_X: libGTASA has the conversion, divide and multiply of each `10.0f` margin in
// DrawWindowedText at one column, a macro's

CMenuManager::~CMenuManager()
{
    UnloadTextures();
}

void CMenuManager::SmallMessageScreen(const char *pMsg)
{
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetCentreSize(430.0f * (RsGlobal.screenWidth / DEFAULT_HUD_WIDTH));
    CFont::SetOrientation(FO_CENTRE);
    CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_WHITE));
    CFont::SetDropShadowPosition(0);
    CFont::SetScale(StretchX(0.56f), StretchY(1.0f));
    DrawWindow(CRect(StretchX(95.0f), StretchY(125.0f), RsGlobal.screenWidth - StretchX(95.0f),
                     RsGlobal.screenHeight - StretchY(165.0f)),
               NULL, 0, CRGBA(0, 0, 0, 255), SWIRLS_NONE, true);

    Int32 num_lines = CFont::GetNumberLines(StretchX(320.0f), StretchY(135.0f), TheText.Get(pMsg));
    Int32 y_position;
    if (num_lines > 1)
        y_position = StretchY(200.0f) - num_lines * StretchY(9.0f);
    else
        y_position = StretchY(190.0f);

    char *pMessageString = TheText.Get(pMsg);
    if (!TheText.IsBasicTextLoaded())
    {
        if (_stricmp("NOCD", pMsg) || _stricmp("OPENCD", pMsg) || _stricmp("WRONGCD", pMsg) ||
            _stricmp("CDERROR", pMsg))
            AsciiToGxtChar(TheText.GetLoadedCDErrorText(), pMessageString);
    }
    CFont::PrintString(StretchX(320.0f), y_position, pMessageString);
}
