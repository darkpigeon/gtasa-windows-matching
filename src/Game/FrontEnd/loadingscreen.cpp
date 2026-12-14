#include "loadingscreen.h"
#include "hud_colour.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before AudioEngine.h's handlingMgr.h constants (84f210)
#include "../Core/Camera.h"
#include "../Audio/AudioEngine.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Renderer/font.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "../skeleton/skeleton.h"
#include "../Core/Pad.h"
#include "../win/osw.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

// The numbers left bare in this file (#4452) are Android's literals too: percentages out of 100.0f, alpha out of 255
// (the fades and the loading tune's volume follow it), seconds as RsTimer's milliseconds / 1000.0f, the white
// rectangle's 5 pixels past each screen edge, and the message and texture name buffers' sizes; loadingscreen.h names
// the screen's own values (LOADING_*, NUM_*_SPLASHES)

CSprite2d CLoadingScreen::m_aSplashes[NUM_LOADING_SPLASHES];
float CLoadingScreen::m_timeSinceLastScreen;
bool CLoadingScreen::m_bReadyToDelete;
volatile bool CLoadingScreen::m_bSignalDelete;
float CLoadingScreen::m_TimeBarAppeared;
float CLoadingScreen::m_TimeStartedLoading;
float CLoadingScreen::m_PercentLoaded;
float CLoadingScreen::m_PauseTime;
float CLoadingScreen::m_ClockTimeOnPause;
float CLoadingScreen::m_StartFadeTime;
uint8 CLoadingScreen::m_FadeAlpha;
bool CLoadingScreen::m_bFadeOutCurrSplashToBlack;
bool CLoadingScreen::m_bFadeInNextSplashFromBlack;
bool CLoadingScreen::m_bLegalScreen;
bool CLoadingScreen::m_bFading;
volatile bool CLoadingScreen::m_bForceShutdown;
// The labels have m_bPaused and m_bWantToPause the other way round. Android's declaration order and what Continue does
// with the two say it's these.
volatile bool CLoadingScreen::m_bPaused;
volatile bool CLoadingScreen::m_bWantToPause;
volatile bool CLoadingScreen::m_bActive;
char CLoadingScreen::m_LoadingGxtMsg1[80];
char CLoadingScreen::m_LoadingGxtMsg2[80];
char CLoadingScreen::m_PopUpMessage[16];
int32 CLoadingScreen::m_currDisplayedSplash = -1;
int CLoadingScreen::m_numChunksLoaded = -1;
int CLoadingScreen::m_chunkBarAppeared = -1;
bool CLoadingScreen::m_bTitleSkipped;

void CLoadingScreen::Shutdown(bool bForce)
{
    m_bActive = false;

    for (int32 i = 0; i < NUM_LOADING_SPLASHES; i++)
    {
        if (m_aSplashes[i].mpTexture)
            m_aSplashes[i].Delete();
    }

    Int32 txdId = CTxdStore::FindTxdSlot("loadscs");
    if (txdId != -1)
    {
        CTxdStore::RemoveTxd(txdId);
        CTxdStore::RemoveTxdSlot(txdId);
    }
}

// libGTASA's DWARF defines NewChunkLoaded at :324, between Shutdown (:202) and RenderSplash (:371), and Android's file
// has it there too. It calls GetClockTime, DoPCScreenChange and DisplayPCScreen ahead of their definitions, so cl holds
// it to the end of the file's functions, the original's 590d00. Its IL ahead of RenderSplash also lets RenderSplash
// come out right after Shutdown (58ff60) instead of waiting on the precompiled CRect constructor
void CLoadingScreen::NewChunkLoaded()
{
    if (!m_bActive)
        return;

    m_numChunksLoaded++;

    if (m_chunkBarAppeared != -1)
        m_PercentLoaded = (m_numChunksLoaded - m_chunkBarAppeared) * 100.0f / (LOADING_NUM_CHUNKS - m_chunkBarAppeared);

    float time = GetClockTime(true);
    float timeSince = time - m_timeSinceLastScreen;

    if (m_numChunksLoaded == LOADING_NUM_CHUNKS)
    {
        DoPCScreenChange(true);
        return;
    }

    // A fix of PC's own bug (#4676): PC's (590d00) moves to the next splash every 5 seconds with no test of the last
    // index (DisplayNextSplash has one, this path doesn't: DoPCScreenChange(false) increments m_currDisplayedSplash as
    // it is), so a load longer than the 7 splashes (about 35 s: a slow machine or disc, a debug build, qemu) draws
    // m_aSplashes[7] and on, the statics after the array, as sprites: m_timeSinceLastScreen's float as a texture
    // pointer. Here the last splash stays up until the load ends
    if (m_currDisplayedSplash < NUM_LOADING_SPLASHES - 1 &&
        ((m_currDisplayedSplash == 0 && timeSince >= LOADING_FIRST_SPLASH_TIME) ||
         (m_currDisplayedSplash != 0 && timeSince >= LOADING_SPLASH_TIME)))
    {
        DoPCScreenChange(false);
        m_timeSinceLastScreen = time;

        if (m_chunkBarAppeared == -1)
            m_chunkBarAppeared = m_numChunksLoaded;
    }
    else
    {
        DisplayPCScreen();
    }
}

#if defined(PLATFORM_PSP)
// loading_pictures 0 (psp_settings.txt): the splashes let go of, drawn black (a sprite with no texture would be white)
static void DrawSplash(CSprite2d &Splash, const CRect &Rect, const CRGBA &Colour)
{
    if (Splash.mpTexture)
        Splash.Draw(Rect, Colour);
    else
        CSprite2d::DrawRect(Rect, CRGBA(0, 0, 0, Colour.alpha));
}

// The loading screens' pictures, loadscs.txd (about 1 MB on the PSP), are kept from the start to the end on PC, and
// still held when the streaming's budget is worked out (from the memory free then, while the game loads). With
// loading_pictures 0, LoadSplashes keeps only the title, for the start; this lets go of it and the dictionary as the
// game starts loading (osw_psp.cpp), and the loading screens are black with their bar
void CLoadingScreen::PspDropPictures()
{
    for (int32 i = 0; i < NUM_LOADING_SPLASHES; i++)
    {
        if (m_aSplashes[i].mpTexture)
            m_aSplashes[i].Delete();
    }
    Int32 txdId = CTxdStore::FindTxdSlot("loadscs");
    if (txdId != -1)
    {
        CTxdStore::RemoveTxd(txdId);
        CTxdStore::RemoveTxdSlot(txdId);
    }
}

// the dictionary's textures but the title's, collected to be destroyed
static RwTexture *PspCollectUnused(RwTexture *pTexture, void *pData)
{
    RwTexture **pList = (RwTexture **)pData;
    if (CGeneral::faststricmp(RwTextureGetName(pTexture), "title_pc_US"))
    {
        for (int32 i = 0; i < 32; i++)
            if (!pList[i])
            {
                pList[i] = pTexture;
                break;
            }
    }
    return pTexture;
}
#define m_aSplashes_Draw(i, Rect, Colour) DrawSplash(m_aSplashes[i], Rect, Colour)
#else
#define m_aSplashes_Draw(i, Rect, Colour) m_aSplashes[i].Draw(Rect, Colour)
#endif

void CLoadingScreen::RenderSplash()
{
    CSprite2d::InitPerFrame();

    CRect ScreenRect(-5.0f, -5.0f, RsGlobal.screenWidth + 5, RsGlobal.screenHeight + 5);
    CRGBA ScreenColor(255, 255, 255, 255);

    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    // Widescreen (#5554): the splashes are 4:3 art, drawn as PC drew them on a 4:3 screen in the middle (CSprite2d's
    // 2D transform, as the loading bar's) with black at the sides; the sides being black, a fade from or to black
    // covers the middle only
    if (CDraw::GetWideScreenScale() > 1.0f)
    {
        CSprite2d::DrawRect(ScreenRect, CRGBA(0, 0, 0, 255));
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    }
    CSprite2d::BeginCentred43();

    if (!m_bFading)
    {
        if (!m_bReadyToDelete)
            m_aSplashes_Draw(m_currDisplayedSplash, ScreenRect, ScreenColor);
        CSprite2d::EndCentred43();
        return;
    }

    m_aSplashes_Draw(m_currDisplayedSplash, ScreenRect, ScreenColor);

    if (m_bFadeInNextSplashFromBlack || m_bFadeOutCurrSplashToBlack)
    {
        ScreenColor.blue = 0;
        ScreenColor.green = 0;
        ScreenColor.red = 0;
        if (m_bFadeInNextSplashFromBlack)
            ScreenColor.alpha = 255 - m_FadeAlpha;
        else
            ScreenColor.alpha = m_FadeAlpha;
        CSprite2d::DrawRect(ScreenRect, ScreenColor);
    }
    else
    {
        ScreenColor.alpha = 255 - m_FadeAlpha;
        m_aSplashes_Draw(m_currDisplayedSplash - 1, ScreenRect, ScreenColor);
    }

    CSprite2d::EndCentred43();
}

// PC's took (use_splash_id, id): WinMain's legal screens set one of loadscs.txd's "eax" (0) or "nvidia" (1) textures in
// every slot. Those screens are gone (#5539: this build has no EAX or Nvidia code), so it always sets the title and
// the loading splashes
void CLoadingScreen::LoadSplashes()
{
    uint8 splashOrder[NUM_LOADSCS_SPLASHES];
    uint8 choices[NUM_LOADSCS_SPLASHES];
    int32 i, j;
    int32 lastChoice;
    int32 choice;
    char texName[20];
    int32 txdId;
    LARGE_INTEGER seed;

    CFileMgr::SetDir("MODELS\\TXD\\");

    txdId = CTxdStore::AddTxdSlot("loadscs");
    CTxdStore::LoadTxd(txdId, "loadscs.txd");

    CTxdStore::AddRef(txdId);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(txdId);

    for (i = 0; i < NUM_LOADSCS_SPLASHES; i++)
        choices[i] = i;

    QueryPerformanceCounter(&seed);
    srand(seed.LowPart);

    for (i = 0, lastChoice = NUM_LOADSCS_SPLASHES - 1; i < NUM_LOADSCS_SPLASHES; lastChoice--, i++)
    {
        if (i == 0)
            choice = 0;
        else
            choice = CGeneral::GetRandomNumberInRange(0, lastChoice + 1);

        splashOrder[i] = choices[choice];
        for (j = choice; j < lastChoice; j++)
            choices[j] = choices[j + 1];
    }

    splashOrder[NUM_LOADSCS_SPLASHES - 1] = choices[0];

    for (i = 0; i < NUM_LOADING_SPLASHES; i++)
    {
        if (i == 0)
            sprintf(texName, "title_pc_US");
        else
            sprintf(texName, "loadsc%d", splashOrder[i]);

        m_aSplashes[i].SetTexture(texName);
    }

#if defined(PLATFORM_PSP)
    // loading_pictures 0: only the title kept (for the start; PspDropPictures lets go of it as the game loads)
    if (!pspTune.loadingPictures)
    {
        for (i = 1; i < NUM_LOADING_SPLASHES; i++)
        {
            if (m_aSplashes[i].mpTexture)
                m_aSplashes[i].Delete();
        }
        RwTexture *unused[32] = {};
        RwTexDictionaryForAllTextures(CTxdStore::GetTxd(txdId), PspCollectUnused, unused);
        for (i = 0; i < 32 && unused[i]; i++)
        {
            RwTexDictionaryRemoveTexture(unused[i]);
            RwTextureDestroy(unused[i]);
        }
    }
#endif

    CTxdStore::PopCurrentTxd();

    CFileMgr::SetDir("");
}

void CLoadingScreen::DisplayMessage(const char *pMsg)
{
    strcpy(m_PopUpMessage, pMsg);
}

void CLoadingScreen::SetLoadingBarMsg(const char *pMsg, const char *pMsg2)
{
    if (pMsg)
        AsciiToGxtChar(pMsg, m_LoadingGxtMsg1);
    else
        m_LoadingGxtMsg1[0] = 0;

    if (pMsg2)
        AsciiToGxtChar(pMsg2, m_LoadingGxtMsg2);
    else
        m_LoadingGxtMsg2[0] = 0;
}

float CLoadingScreen::GetClockTime(bool bRealTime)
{
    // the parentheses load bRealTime after the fmul, as the original does. They're the original's: libGTASA's 1063 has
    // the call at 16 and the divide at 25, one character after `\tfloat time = ` and none before the `/`, and 1069's
    // subtraction at 15 and the load at 17 are `\t\treturn time - m_PauseTime;` (Android's `-=` puts them 3 apart).
    // Two returns: libGTASA's epilogue is on the closing brace (1070:1), the test on 1066 and the subtraction at depth 2
    // on 1069, which this if/else gives under r15c line for line
    float time = (RsTimer() / 1000.0f);

    if (bRealTime)
        return time;
    else
        return time - m_PauseTime;
}

// PC's took a second argument, dont_reload, true only for WinMain's EAX and Nvidia screens, whose splashes were
// already loaded (#5539 removed them), so the splashes are always loaded here
void CLoadingScreen::Init(bool bLegalScreen)
{
    if (m_bActive)
        return;

    LoadSplashes();

    m_currDisplayedSplash = -1;
    m_timeSinceLastScreen = GetClockTime(true);

    m_bActive = true;
}

void CLoadingScreen::Pause()
{
}

void CLoadingScreen::Continue()
{
    if (!m_bActive)
        return;

    m_bWantToPause = false;

    if (m_bPaused)
    {
        m_bPaused = false;
        m_PauseTime += GetClockTime(true) - m_ClockTimeOnPause;
    }
}

void CLoadingScreen::RenderLoadingBar()
{
    CRGBA BarColor;

    BarColor.red = HudColour.GetRGBA(HUD_COLOUR_WHITE).red;
    BarColor.green = HudColour.GetRGBA(HUD_COLOUR_WHITE).green;
    BarColor.blue = HudColour.GetRGBA(HUD_COLOUR_WHITE).blue;

    float barXPos = LOADING_BAR_X * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH));
    float barYPos =
        RsGlobal.screenHeight - LOADING_BAR_TOP_FROM_BOTTOM * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
    int32 barWidth = LOADING_BAR_WIDTH * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH));
    int32 barHeight = LOADING_BAR_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));

    BarColor.alpha = 255;

    if (!m_bLegalScreen && m_PercentLoaded > 0.0f && m_PercentLoaded < 100.0f)
    {
        // on the splash's art, drawn as a 4:3 screen in the middle (#5554, RenderSplash)
        CSprite2d::BeginCentred43();
        CSprite2d::DrawBarChart(barXPos, barYPos, barWidth, barHeight, m_PercentLoaded, 0, false, true, BarColor,
                                CRGBA(0, 0, 0, 0));
        CSprite2d::EndCentred43();

        if (m_TimeBarAppeared == 0.0f)
            m_TimeBarAppeared = GetClockTime(false);
    }
}

void CLoadingScreen::DisplayNextSplash()
{
    if (m_currDisplayedSplash == NUM_LOADING_SPLASHES - 1 || m_bFading)
        return;

    m_FadeAlpha = 255;
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();
        RenderSplash();
        RenderLoadingBar();
        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }

    m_currDisplayedSplash++;
}

void CLoadingScreen::StartFading()
{
    m_bFading = true;
    m_FadeAlpha = 0;
    m_StartFadeTime = GetClockTime(false);
}

void CLoadingScreen::DisplayPCScreen()
{
    if (RwCameraBeginUpdate(Scene.camera))
    {
        DefinedState2d();

        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

        RenderSplash();

        if (m_currDisplayedSplash > 0 && (!m_bFading || m_currDisplayedSplash != 1))
            RenderLoadingBar();

        RwCameraEndUpdate(Scene.camera);
        RsCameraShowRaster(Scene.camera);
    }
}

void CLoadingScreen::Update()
{
    float fLoadingTuneFadeVolume;

    if (m_TimeBarAppeared > 0.0f)
    {
        float clockTime = GetClockTime(false);
        m_PercentLoaded =
            (clockTime - m_TimeBarAppeared) * 100.0f / (LOADING_ESTIMATED_TIME - (m_TimeBarAppeared - m_TimeStartedLoading));
        if (m_PercentLoaded > 100.0f)
            m_PercentLoaded = 100.0f;
    }

    if (!m_bReadyToDelete)
    {
        if (m_bLegalScreen)
        {
            if (GetClockTime(false) - m_TimeStartedLoading > LOADING_FIRST_SPLASH_TIME)
                DisplayNextSplash();
        }
        else if (m_currDisplayedSplash * (100.0f / (NUM_LOADING_SPLASHES - 1)) < m_PercentLoaded)
        {
            DisplayNextSplash();
        }

        if (m_bSignalDelete && !m_bFading && m_PercentLoaded >= 100.0f)
        {
            m_bReadyToDelete = true;
            m_bFadeOutCurrSplashToBlack = true;
            StartFading();
        }
    }

    if (m_bFading)
    {
        float timePassed = GetClockTime(false) - m_StartFadeTime;
        float fadeTime = LOADING_FADE_TIME;
        if (m_currDisplayedSplash >= 0 && (m_bLegalScreen || m_bFadeInNextSplashFromBlack))
            fadeTime = LOADING_FAST_FADE_TIME;

        if (timePassed > fadeTime)
        {
            m_bFading = false;
            m_FadeAlpha = 255;

            if (m_bLegalScreen && m_bFadeOutCurrSplashToBlack)
            {
                m_bFadeOutCurrSplashToBlack = false;
                m_bFadeInNextSplashFromBlack = true;
                m_bLegalScreen = false;
                DisplayNextSplash();
            }
            else
            {
                m_bFadeInNextSplashFromBlack = false;
                m_bFadeOutCurrSplashToBlack = false;
            }
        }
        else
        {
            m_FadeAlpha = timePassed / fadeTime * 255.0f;
        }
    }
    else
    {
        m_FadeAlpha = 255;
    }

    if (!m_bLegalScreen)
    {
        if (m_bFadeInNextSplashFromBlack)
            fLoadingTuneFadeVolume = m_FadeAlpha / 255.0f;
        else if (m_bFadeOutCurrSplashToBlack)
            fLoadingTuneFadeVolume = (255.0f - m_FadeAlpha) / 255.0f;
        else
            fLoadingTuneFadeVolume = 1.0f;

        AudioEngine.ServiceLoadingTune(fLoadingTuneFadeVolume);
    }
}

bool ReadRegistryNumber(const char *name, int32 *value);  // osw.cpp's (osw_linux.cpp's): a REG_SZ or a REG_DWORD
LONG WriteRegistryString(const char *name, const char *value);

// #5539: the registry's SkipIntro (the ports' settings.ini, [GTA:San Andreas]): 1 skips every start-up screen, WinMain's
// two movies and the title's hold after the first load (TitleSkipped), as a key at each would. Anything else or none
// shows them, as PC does. Read once; a registry without it gets "0" written, so the choice is there to find
bool CLoadingScreen::SkipIntroSetting()
{
    static int skip = -1;

    if (skip < 0)
    {
        int32 value;

        if (!ReadRegistryNumber("SkipIntro", &value))
            WriteRegistryString("SkipIntro", "0");
        skip = value == 1;
    }

    return skip == 1;
}

// #5539: whether the title around the first load (DoPCTitleFadeIn before it, DoPCTitleFadeOut after) is skipped, tested
// at each frame of their fades and hold. PC drew those frames (51, then 250: about 5 seconds at 60 Hz) with no skip and
// no message loop; here the window's messages are read and a key, mouse button or
// pad button skips the rest of the title (CPad::StartUpSkipJustDown, the movies' test), as does SkipIntro=1 or the
// window being closed. The load between the title's fade in and its fade out is never skipped. DoPCTitleFadeOut ends
// the skip
bool CLoadingScreen::TitleSkipped()
{
    if (!m_bTitleSkipped)
    {
        MessageLoop();
        CPad::UpdatePads();
        m_bTitleSkipped = RsGlobal.quit || SkipIntroSetting() || CPad::StartUpSkipJustDown();
    }

    return m_bTitleSkipped;
}

void CLoadingScreen::DoPCTitleFadeIn()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_FADE_FRAMES && !TitleSkipped(); i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFading = false;
}

void CLoadingScreen::DoPCTitleFadeOut()
{
    UInt32 i;

    m_bFadeInNextSplashFromBlack = true;
    m_currDisplayedSplash = 0;
    m_bFading = true;

    for (i = 0; i < LOADING_TITLE_HOLD_FRAMES && !TitleSkipped(); i++)
    {
        m_FadeAlpha = 255;
        DisplayPCScreen();
    }

    for (i = LOADING_FADE_FRAMES; i > 0 && !TitleSkipped(); i--)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;
        DisplayPCScreen();
    }

    m_bFadeInNextSplashFromBlack = true;
    m_bTitleSkipped = false;

    // A fix (#5617): the title's time counts as passed once it has faded out, so a game's load starts on a loading
    // screen. PC's NewChunkLoaded keeps the title (m_aSplashes[0]) up until LOADING_FIRST_SPLASH_TIME (5.5 s) has
    // passed since Init, before the start-up's load, and only then moves to loadscs.txd's splashes. On PC that time had
    // always gone by the game's load: the title's fade in, the start-up's load, its 250 frames of hold and fade out
    // (about 4 s at 60 Hz) and the menu. The title skipped (#5539), or a fast refresh (the hold and fades are counted in
    // frames), reaches the game's load sooner, and a load shorter than what's left drew the title all through it, with
    // no loading screen or bar. Its last change then faded the title in again, as m_bFadeInNextSplashFromBlack was
    // still set from here, and it stayed on screen until the game's first frame
    m_timeSinceLastScreen = GetClockTime(true) - LOADING_FIRST_SPLASH_TIME;
}

void CLoadingScreen::DoPCScreenChange(Bool bLastOne)
{
    UInt32 i;

    m_bFading = true;

    if (bLastOne)
        m_bFadeOutCurrSplashToBlack = true;
    else
        m_currDisplayedSplash++;

    for (i = 0; i < LOADING_CHANGE_BLACK_FRAMES; i++)
    {
        m_FadeAlpha = 0;
        DisplayPCScreen();
    }

    for (i = 0; i < LOADING_FADE_FRAMES; i++)
    {
        m_FadeAlpha = i * LOADING_FADE_ALPHA_STEP;

        if (bLastOne || m_bFadeInNextSplashFromBlack)
        {
            float fLoadingTuneFadeVolume;

            if (m_bFadeOutCurrSplashToBlack)
                fLoadingTuneFadeVolume = (255.0f - m_FadeAlpha) / 255.0f;
            else
                fLoadingTuneFadeVolume = 1.0f;

            AudioEngine.ServiceLoadingTune(fLoadingTuneFadeVolume);
        }

        DisplayPCScreen();
    }

    m_FadeAlpha = 255;
    DisplayPCScreen();

    m_bFadeInNextSplashFromBlack = false;
    m_bFading = false;

    if (bLastOne)
        Shutdown(false);
}
