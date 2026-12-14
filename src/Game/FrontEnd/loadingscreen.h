// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Renderer/sprite2d.h"

// defined in streaming.cpp: Android's declaration (loadingscreen.h:8), without its extern "C" as PC's symbol is C++'s
// (?bLoadingScene@@3_NA); a count payment for the audio headers' move out of the precompiled header (#3751, aeh)
extern bool bLoadingScene;

// Real names unknown for the defines below: Android has the literals, and libGTASA's DWARF has no constants for them.

// the splashes shown while loading (m_aSplashes: the title, then loadscs.txd's in a random order), and the splash
// screens loadscs.txd has (loadsc0 to loadsc14)
#define NUM_LOADING_SPLASHES 7  // real name unknown
#define NUM_LOADSCS_SPLASHES 15  // real name unknown

// the PC's loading (NewChunkLoaded): the chunks the game loads, which end the loading screen, and how long the first
// splash and the others stay, in seconds; Update's bar estimates the loading takes LOADING_ESTIMATED_TIME
#define LOADING_NUM_CHUNKS 140  // real name unknown
#define LOADING_FIRST_SPLASH_TIME 5.5f  // real name unknown
#define LOADING_SPLASH_TIME 5.0f  // real name unknown
#define LOADING_ESTIMATED_TIME 36.0f  // real name unknown

// the loading bar's place and size on the 640 x 448 screen (its top as a distance up from the bottom)
#define LOADING_BAR_X 50.0f  // real name unknown
#define LOADING_BAR_TOP_FROM_BOTTOM 40.0f  // real name unknown
#define LOADING_BAR_WIDTH 180.0f  // real name unknown
#define LOADING_BAR_HEIGHT 10.0f  // real name unknown

// a splash's fade, in seconds (Update): the slow fade, or the fast one for the legal screens and a fade from black
#define LOADING_FADE_TIME 2.0f  // real name unknown
#define LOADING_FAST_FADE_TIME 0.6f  // real name unknown

// the PC's title and splash changes, in frames: a fade in or out is LOADING_FADE_FRAMES frames of
// LOADING_FADE_ALPHA_STEP more (or less) alpha; the title stays LOADING_TITLE_HOLD_FRAMES before its fade out, and a
// splash change starts with LOADING_CHANGE_BLACK_FRAMES of black
#define LOADING_FADE_FRAMES 50  // real name unknown
#define LOADING_FADE_ALPHA_STEP 5.0f  // real name unknown
#define LOADING_TITLE_HOLD_FRAMES 200  // real name unknown
#define LOADING_CHANGE_BLACK_FRAMES 20  // real name unknown

class CLoadingScreen
{
    static volatile bool m_bActive;
    static volatile bool m_bWantToPause;
    static volatile bool m_bPaused;
    static volatile bool m_bForceShutdown;
    static CSprite2d m_aSplashes[NUM_LOADING_SPLASHES];
    static int32 m_currDisplayedSplash;
    static bool m_bFading;
    static bool m_bLegalScreen;
    static bool m_bFadeInNextSplashFromBlack;
    static bool m_bFadeOutCurrSplashToBlack;
    static uint8 m_FadeAlpha;
    static float m_StartFadeTime;
    static float m_ClockTimeOnPause;
    static float m_PauseTime;
    static float m_PercentLoaded;
    static float m_TimeStartedLoading;
    static float m_TimeBarAppeared;
    // #4452: the GXT messages' 80 and the pop-up's 16 characters, as Android has them
    static char m_LoadingGxtMsg1[80];
    static char m_LoadingGxtMsg2[80];
    static char m_PopUpMessage[16];
    static volatile bool m_bSignalDelete;
    static bool m_bReadyToDelete;
    static int m_numChunksLoaded;
    static int m_chunkBarAppeared;
    static float m_timeSinceLastScreen;
    static bool m_bTitleSkipped;  // #5539: the title on screen was skipped (TitleSkipped)
public:
    static bool IsActive() { return m_bActive; }
    static void LoadSplashes();
    static void Init(bool bLegalScreen);
    static void Shutdown(bool bForce);
#if defined(PLATFORM_PSP)
    static void PspDropPictures();
#endif
    static void Pause();
    static void Continue();
    static void SetLoadingBarMsg(const char *pMsg, const char *pMsg2);
    static void DisplayMessage(const char *pMsg);
    static void DisplayNextSplash();
    static void RenderSplash();
    static void NewChunkLoaded();
    static void DoPCTitleFadeIn();
    static void DoPCTitleFadeOut();
    // PC's takes one argument: every caller pushes one, and the body has no other
    static void DoPCScreenChange(Bool bLastOne);
    static void Update();
    // #5539: the registry's SkipIntro (the ports' settings.ini): 1 skips every start-up screen
    static bool SkipIntroSetting();
private:
    static bool TitleSkipped();
    static void DisplayPCScreen();
    static void RenderLoadingBar();
    static void StartFading();
    static float GetClockTime(bool bRealTime);
};
