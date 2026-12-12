// Main.cpp's functions and globals that other units use. Android declares these where it calls them; this is their
// home, with PC's signatures (Main.cpp's definitions).
#pragma once

#include "dma.h"

extern "C" bool8 g_bUsingAnimViewer;
extern char version_name[64];  // #4452: the version file's text past its prefix, as Android has it

bool DoRWStuffStartOfFrame(Int16 TopRed, Int16 TopGreen, Int16 TopBlue, Int16 BottomRed, Int16 BottomGreen,
                           Int16 BottomBlue, Int16 alpha);
void DoRWStuffEndOfFrame();
void LoadingScreen(const char *pMsg, const char *pMsg2, const char *pSplashName);
void RenderScene();
void InitialiseGame();
