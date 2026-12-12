#include "TimeCycle.h"
// PC-only stub with no name or use in any source (was FAKEMATCH #2914; closed as unimprovable, maintainer 2026-11-19)
// ReturnFloat is written as a free function with an invented name: nothing in the
// exe refers to it, so its class, name and parameters are unknown, and only its address puts it here. libGTASA's DWARF
// declares no float(float) at its place (#3751, wpi). 55f450: the original's run has it after TimeCycle.h's
// CColourSet() (55f440) and ahead of Clock.h's GetGameClockSeconds (55f460) and GetMinutesSinceMidnight (55f470).
// cl writes a function where its body is parsed, so right after TimeCycle.h is where a definition takes that place
// (definition order fitted to the original's layout, untagged: maintainer's ruling 2026-11-28 12:43Z, #3750), with
// Clock.h parsed by this unit under the maths .pch (build.py's MATHS_PCH_UNITS)
float ReturnFloat(float f) // real name unknown: named from what it does; nothing calls it (was sub_55F450)
{
    return f;
}
#include "Camera.h"
#include "Clock.h"
#include "Timer.h"
#include "../Animation/CutsceneMgr.h"
#include "../FrontEnd/Frontend.h"
#include "../Maths/Maths.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
// for handling.cfg's units: the original's file works them out at startup after MIN_HORIZONTAL_ACCEL (84e710)
#include "../Vehicles/handlingMgr.h"

#include "Globals.h"

// these two first: the precompiled header lays out the last defined first, and the original has them after the
// arrays (b7c480, b7c484)
bool32 CTimeCycle::m_bExtraColourOn;
Int32 CTimeCycle::m_NumBoxes;
CColourSet CTimeCycle::m_CurrentColours;
uint8 CTimeCycle::m_nAmbientRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nAmbientGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nAmbientBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nAmbientRed_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nAmbientGreen_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nAmbientBlue_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyTopRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyTopGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyTopBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSkyBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoreRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoreGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoreBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoronaRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoronaGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nSunCoronaBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
Int8 CTimeCycle::m_fSunSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
Int8 CTimeCycle::m_fSpriteSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
Int8 CTimeCycle::m_fSpriteBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nLightShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nPoleShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
Int16 CTimeCycle::m_fFarClip[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
Int16 CTimeCycle::m_fFogStart[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fLightsOnGroundBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nLowCloudsRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nLowCloudsGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nLowCloudsBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nFluffyCloudsBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nFluffyCloudsBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
uint8 CTimeCycle::m_nFluffyCloudsBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fWaterRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fWaterGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fWaterBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fWaterAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx1Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx1Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx1Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx1Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx2Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx2Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx2Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fPostFx2Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_fCloudAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nHighLightMinIntensity[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nWaterFogAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
UInt8 CTimeCycle::m_nDirectionalMult[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
CTimeCycleBox CTimeCycle::m_aBoxes[TIMECYCLE_MAX_BOXES];
UInt32 CTimeCycle::m_CurrentStoredValue;
CVector CTimeCycle::m_VectorToSun[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowFrontX[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowFrontY[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowSideX[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowSideY[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowDisplacementX[TIMECYCLE_NUM_STORED_VALUES];
float CTimeCycle::m_fShadowDisplacementY[TIMECYCLE_NUM_STORED_VALUES];
Int32 CTimeCycle::m_FogReduction;
Int32 CTimeCycle::m_ExtraColour;
Int32 CTimeCycle::m_ExtraColourWeatherType;
float CTimeCycle::m_ExtraColourInter;
CRGBA CTimeCycle::m_BelowHorizonGrey(70, 70, 70, 255);
CVector CTimeCycle::m_vecDirnLightToSun;
float CTimeCycle::m_BrightnessAddedToAmbientRed;
float CTimeCycle::m_BrightnessAddedToAmbientGreen;
float CTimeCycle::m_BrightnessAddedToAmbientBlue;

// Copies of the current weather types, which their own dynamic initialisers also set (sub_84e7e0, sub_84e7f0). Nothing else
// reads them. libGTASA's DWARF names them: two Int16 statics declared together at TimeCycle.cpp:180, with no storage left
// (Android's text has neither)
static Int16 oldWeather = CWeather::OldWeatherType, newWeather = CWeather::NewWeatherType;

// In .data here, so not const as on Android
static uint8 aTimeSamples[NUM_TIMECYCLE_HOURS + 1] = {0, 5, 6, 7, 12, 19, 20, 22, 24};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's TimeCycle.cpp has 49 of their 53 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

CColourSet::CColourSet(Int32 Time, Int32 Weather)
{
    m_fAmbientRed = CTimeCycle::m_nAmbientRed[Time][Weather];
    m_fAmbientGreen = CTimeCycle::m_nAmbientGreen[Time][Weather];
    m_fAmbientBlue = CTimeCycle::m_nAmbientBlue[Time][Weather];

    m_fAmbientRed_Obj = CTimeCycle::m_nAmbientRed_Obj[Time][Weather];
    m_fAmbientGreen_Obj = CTimeCycle::m_nAmbientGreen_Obj[Time][Weather];
    m_fAmbientBlue_Obj = CTimeCycle::m_nAmbientBlue_Obj[Time][Weather];

    m_nSkyTopRed = CTimeCycle::m_nSkyTopRed[Time][Weather];
    m_nSkyTopGreen = CTimeCycle::m_nSkyTopGreen[Time][Weather];
    m_nSkyTopBlue = CTimeCycle::m_nSkyTopBlue[Time][Weather];

    m_nSkyBottomRed = CTimeCycle::m_nSkyBottomRed[Time][Weather];
    m_nSkyBottomGreen = CTimeCycle::m_nSkyBottomGreen[Time][Weather];
    m_nSkyBottomBlue = CTimeCycle::m_nSkyBottomBlue[Time][Weather];

    m_nSunCoreRed = CTimeCycle::m_nSunCoreRed[Time][Weather];
    m_nSunCoreGreen = CTimeCycle::m_nSunCoreGreen[Time][Weather];
    m_nSunCoreBlue = CTimeCycle::m_nSunCoreBlue[Time][Weather];

    m_nSunCoronaRed = CTimeCycle::m_nSunCoronaRed[Time][Weather];
    m_nSunCoronaGreen = CTimeCycle::m_nSunCoronaGreen[Time][Weather];
    m_nSunCoronaBlue = CTimeCycle::m_nSunCoronaBlue[Time][Weather];

    m_fSunSize = CTimeCycle::m_fSunSize[Time][Weather];
    m_fSpriteSize = CTimeCycle::m_fSpriteSize[Time][Weather];
    m_fSpriteBrightness = CTimeCycle::m_fSpriteBrightness[Time][Weather];
    m_nShadowStrength = CTimeCycle::m_nShadowStrength[Time][Weather];
    m_nLightShadowStrength = CTimeCycle::m_nLightShadowStrength[Time][Weather];
    m_nPoleShadowStrength = CTimeCycle::m_nPoleShadowStrength[Time][Weather];

    m_fFarClip = CTimeCycle::m_fFarClip[Time][Weather];
    m_fFogStart = CTimeCycle::m_fFogStart[Time][Weather];

    m_fLightsOnGroundBrightness = CTimeCycle::m_fLightsOnGroundBrightness[Time][Weather];

    m_nLowCloudsRed = CTimeCycle::m_nLowCloudsRed[Time][Weather];
    m_nLowCloudsGreen = CTimeCycle::m_nLowCloudsGreen[Time][Weather];
    m_nLowCloudsBlue = CTimeCycle::m_nLowCloudsBlue[Time][Weather];

    m_nFluffyCloudsBottomRed = CTimeCycle::m_nFluffyCloudsBottomRed[Time][Weather];
    m_nFluffyCloudsBottomGreen = CTimeCycle::m_nFluffyCloudsBottomGreen[Time][Weather];
    m_nFluffyCloudsBottomBlue = CTimeCycle::m_nFluffyCloudsBottomBlue[Time][Weather];

    m_fWaterRed = CTimeCycle::m_fWaterRed[Time][Weather];
    m_fWaterGreen = CTimeCycle::m_fWaterGreen[Time][Weather];
    m_fWaterBlue = CTimeCycle::m_fWaterBlue[Time][Weather];
    m_fWaterAlpha = CTimeCycle::m_fWaterAlpha[Time][Weather];

    m_fPostFx1Red = CTimeCycle::m_fPostFx1Red[Time][Weather];
    m_fPostFx1Green = CTimeCycle::m_fPostFx1Green[Time][Weather];
    m_fPostFx1Blue = CTimeCycle::m_fPostFx1Blue[Time][Weather];
    m_fPostFx1Alpha = CTimeCycle::m_fPostFx1Alpha[Time][Weather];

    m_fPostFx2Red = CTimeCycle::m_fPostFx2Red[Time][Weather];
    m_fPostFx2Green = CTimeCycle::m_fPostFx2Green[Time][Weather];
    m_fPostFx2Blue = CTimeCycle::m_fPostFx2Blue[Time][Weather];
    m_fPostFx2Alpha = CTimeCycle::m_fPostFx2Alpha[Time][Weather];

    m_fCloudAlpha = CTimeCycle::m_fCloudAlpha[Time][Weather];
    m_nHighLightMinIntensity = CTimeCycle::m_nHighLightMinIntensity[Time][Weather];
    m_nWaterFogAlpha = CTimeCycle::m_nWaterFogAlpha[Time][Weather];

    m_fDirectionalLightMultiplier = CTimeCycle::m_nDirectionalMult[Time][Weather] / 100.0f;
    m_fLODMultiplier = 1.0f;

}

// The three helpers' named results (color, f) are the original's: its DWARF lists them in every inlined copy. They're
// one more named symbol per copy in CalcColoursForPoint, which gives the bottom red channel's table read the original's
// stack slot (the #2132 local isn't needed with them, dconst 2026-11-14)
float InterpColorFloat(float val1, float mult1, float val2, float mult2)
{
    float color = val1 * mult1 + val2 * mult2;
    return color;
}

float InterpValFloat(float val1, float mult1, float val2, float mult2)
{
    const float f = (val1 * mult1) + (val2 * mult2);
    return f;
}

int InterpValInt(int val1, float mult1, int val2, float mult2)
{
    float f = (val1 * mult1) + (val2 * mult2);
    return f;
}

int InterpColorInt(int val1, float mult1, int val2, float mult2)
{
    float color = val1 * mult1 + val2 * mult2;
    return color;
}

// The products in InterpValInt and InterpValFloat are bracketed: without that, two of the sun core colours' member loads
// are scheduled round the other way
void CColourSet::Interpolate(CColourSet *pSet1, CColourSet *pSet2, float Mult1, float Mult2, bool bSkipSky)
{
    if (!bSkipSky)
    {
        m_nSkyTopRed = InterpValInt(pSet1->m_nSkyTopRed, Mult1, pSet2->m_nSkyTopRed, Mult2);
        m_nSkyTopGreen = InterpValInt(pSet1->m_nSkyTopGreen, Mult1, pSet2->m_nSkyTopGreen, Mult2);
        m_nSkyTopBlue = InterpValInt(pSet1->m_nSkyTopBlue, Mult1, pSet2->m_nSkyTopBlue, Mult2);

        m_nSkyBottomRed = InterpValInt(pSet1->m_nSkyBottomRed, Mult1, pSet2->m_nSkyBottomRed, Mult2);
        m_nSkyBottomGreen = InterpValInt(pSet1->m_nSkyBottomGreen, Mult1, pSet2->m_nSkyBottomGreen, Mult2);
        m_nSkyBottomBlue = InterpValInt(pSet1->m_nSkyBottomBlue, Mult1, pSet2->m_nSkyBottomBlue, Mult2);

        m_nSunCoreRed = InterpValInt(pSet1->m_nSunCoreRed, Mult1, pSet2->m_nSunCoreRed, Mult2);
        m_nSunCoreGreen = InterpValInt(pSet1->m_nSunCoreGreen, Mult1, pSet2->m_nSunCoreGreen, Mult2);
        m_nSunCoreBlue = InterpValInt(pSet1->m_nSunCoreBlue, Mult1, pSet2->m_nSunCoreBlue, Mult2);

        m_nSunCoronaRed = InterpValInt(pSet1->m_nSunCoronaRed, Mult1, pSet2->m_nSunCoronaRed, Mult2);
        m_nSunCoronaGreen = InterpValInt(pSet1->m_nSunCoronaGreen, Mult1, pSet2->m_nSunCoronaGreen, Mult2);
        m_nSunCoronaBlue = InterpValInt(pSet1->m_nSunCoronaBlue, Mult1, pSet2->m_nSunCoronaBlue, Mult2);

        m_fSunSize = InterpValFloat(pSet1->m_fSunSize, Mult1, pSet2->m_fSunSize, Mult2);

        m_nLowCloudsRed = InterpValInt(pSet1->m_nLowCloudsRed, Mult1, pSet2->m_nLowCloudsRed, Mult2);
        m_nLowCloudsGreen = InterpValInt(pSet1->m_nLowCloudsGreen, Mult1, pSet2->m_nLowCloudsGreen, Mult2);
        m_nLowCloudsBlue = InterpValInt(pSet1->m_nLowCloudsBlue, Mult1, pSet2->m_nLowCloudsBlue, Mult2);

        m_nFluffyCloudsBottomRed =
            InterpValInt(pSet1->m_nFluffyCloudsBottomRed, Mult1, pSet2->m_nFluffyCloudsBottomRed, Mult2);
        m_nFluffyCloudsBottomGreen =
            InterpValInt(pSet1->m_nFluffyCloudsBottomGreen, Mult1, pSet2->m_nFluffyCloudsBottomGreen, Mult2);
        m_nFluffyCloudsBottomBlue =
            InterpValInt(pSet1->m_nFluffyCloudsBottomBlue, Mult1, pSet2->m_nFluffyCloudsBottomBlue, Mult2);
    }

    m_fAmbientRed = InterpColorFloat(pSet1->m_fAmbientRed, Mult1, pSet2->m_fAmbientRed, Mult2);
    m_fAmbientGreen = InterpColorFloat(pSet1->m_fAmbientGreen, Mult1, pSet2->m_fAmbientGreen, Mult2);
    m_fAmbientBlue = InterpColorFloat(pSet1->m_fAmbientBlue, Mult1, pSet2->m_fAmbientBlue, Mult2);

    m_fAmbientRed_Obj = InterpColorFloat(pSet1->m_fAmbientRed_Obj, Mult1, pSet2->m_fAmbientRed_Obj, Mult2);
    m_fAmbientGreen_Obj = InterpColorFloat(pSet1->m_fAmbientGreen_Obj, Mult1, pSet2->m_fAmbientGreen_Obj, Mult2);
    m_fAmbientBlue_Obj = InterpColorFloat(pSet1->m_fAmbientBlue_Obj, Mult1, pSet2->m_fAmbientBlue_Obj, Mult2);

    m_fSpriteSize = InterpValFloat(pSet1->m_fSpriteSize, Mult1, pSet2->m_fSpriteSize, Mult2);
    m_fSpriteBrightness = InterpValFloat(pSet1->m_fSpriteBrightness, Mult1, pSet2->m_fSpriteBrightness, Mult2);

    m_nShadowStrength = InterpValInt(pSet1->m_nShadowStrength, Mult1, pSet2->m_nShadowStrength, Mult2);
    m_nLightShadowStrength = InterpValInt(pSet1->m_nLightShadowStrength, Mult1, pSet2->m_nLightShadowStrength, Mult2);
    m_nPoleShadowStrength = InterpValInt(pSet1->m_nPoleShadowStrength, Mult1, pSet2->m_nPoleShadowStrength, Mult2);

    m_fFarClip = InterpValFloat(pSet1->m_fFarClip, Mult1, pSet2->m_fFarClip, Mult2);

    m_fFogStart = InterpValFloat(pSet1->m_fFogStart, Mult1, pSet2->m_fFogStart, Mult2);

    m_fPostFx1Red = InterpColorFloat(pSet1->m_fPostFx1Red, Mult1, pSet2->m_fPostFx1Red, Mult2);
    m_fPostFx1Green = InterpColorFloat(pSet1->m_fPostFx1Green, Mult1, pSet2->m_fPostFx1Green, Mult2);
    m_fPostFx1Blue = InterpColorFloat(pSet1->m_fPostFx1Blue, Mult1, pSet2->m_fPostFx1Blue, Mult2);
    m_fPostFx1Alpha = InterpColorFloat(pSet1->m_fPostFx1Alpha, Mult1, pSet2->m_fPostFx1Alpha, Mult2);

    m_fPostFx2Red = InterpColorFloat(pSet1->m_fPostFx2Red, Mult1, pSet2->m_fPostFx2Red, Mult2);
    m_fPostFx2Green = InterpColorFloat(pSet1->m_fPostFx2Green, Mult1, pSet2->m_fPostFx2Green, Mult2);
    m_fPostFx2Blue = InterpColorFloat(pSet1->m_fPostFx2Blue, Mult1, pSet2->m_fPostFx2Blue, Mult2);
    m_fPostFx2Alpha = InterpColorFloat(pSet1->m_fPostFx2Alpha, Mult1, pSet2->m_fPostFx2Alpha, Mult2);

    m_fLightsOnGroundBrightness =
        InterpValFloat(pSet1->m_fLightsOnGroundBrightness, Mult1, pSet2->m_fLightsOnGroundBrightness, Mult2);
    m_fCloudAlpha = InterpColorFloat(pSet1->m_fCloudAlpha, Mult1, pSet2->m_fCloudAlpha, Mult2);
    m_nHighLightMinIntensity =
        InterpValInt(pSet1->m_nHighLightMinIntensity, Mult1, pSet2->m_nHighLightMinIntensity, Mult2);
    m_nWaterFogAlpha = InterpColorInt(pSet1->m_nWaterFogAlpha, Mult1, pSet2->m_nWaterFogAlpha, Mult2);

    m_fDirectionalLightMultiplier =
        InterpValFloat(pSet1->m_fDirectionalLightMultiplier, Mult1, pSet2->m_fDirectionalLightMultiplier, Mult2);
    m_fLODMultiplier = InterpValFloat(pSet1->m_fLODMultiplier, Mult1, pSet2->m_fLODMultiplier, Mult2);

    m_fWaterRed = InterpColorFloat(pSet1->m_fWaterRed, Mult1, pSet2->m_fWaterRed, Mult2);
    m_fWaterGreen = InterpColorFloat(pSet1->m_fWaterGreen, Mult1, pSet2->m_fWaterGreen, Mult2);
    m_fWaterBlue = InterpColorFloat(pSet1->m_fWaterBlue, Mult1, pSet2->m_fWaterBlue, Mult2);
    m_fWaterAlpha = InterpColorFloat(pSet1->m_fWaterAlpha, Mult1, pSet2->m_fWaterAlpha, Mult2);
}

void CTimeCycle::StartExtraColour(Int32 ExtraColour, bool bFade)
{
    m_ExtraColour = ExtraColour % NUM_TIMECYCLE_HOURS;
    m_ExtraColourWeatherType = ExtraColour / NUM_TIMECYCLE_HOURS + WEATHER_EXTRACOLOURS_1;
    m_bExtraColourOn = true;
    if (bFade)
        m_ExtraColourInter = 0.0f;
    else
        m_ExtraColourInter = 1.0f;
}

void CTimeCycle::StopExtraColour(bool bFade)
{
    m_bExtraColourOn = false;
    if (!bFade)
        m_ExtraColourInter = 0.0f;
}

void CTimeCycle::AddOne(CBox &bBox, Int16 farClip, Int32 index, float percentage, float range, float LODMult)
{
    m_aBoxes[m_NumBoxes].m_bBox = bBox;
    m_aBoxes[m_NumBoxes].m_farClip = farClip;
    m_aBoxes[m_NumBoxes].m_index = index;
    m_aBoxes[m_NumBoxes].m_percentage = percentage * 0.01f;
    m_aBoxes[m_NumBoxes].m_range = range;
    if (LODMult > 4.0f)
        LODMult = 4.0f;
    m_aBoxes[m_NumBoxes].m_lodMult = LODMult * 32.0f;
    m_NumBoxes++;
}

void CTimeCycle::FindTimeCycleBox(CVector vec, CTimeCycleBox **ppCurrentTCB, float *pBoxStrength, bool bLOD,
                                  bool bFarClip, CTimeCycleBox *pAlreadyFoundBox)
{
    *ppCurrentTCB = NULL;
    *pBoxStrength = 0.0f;

    for (Int32 i = 0; i < m_NumBoxes; i++)
    {
        CTimeCycleBox *pTestTCBox = &m_aBoxes[i];

        // the original tests the box's address (cmp r0, #0 at the top of the loop)
        if (pTestTCBox == NULL)
            continue;
        if (bLOD && pTestTCBox->m_lodMult == 32.0f)
            continue;
        if (bFarClip && pTestTCBox->m_farClip == 0)
            continue;
        if (pTestTCBox != pAlreadyFoundBox)
        {
            float range = pTestTCBox->m_range;
            if (pTestTCBox->m_bBox.m_vecMin.x - range <= vec.x && pTestTCBox->m_bBox.m_vecMin.y - range <= vec.y &&
                pTestTCBox->m_bBox.m_vecMin.z - range / 3.0f <= vec.z && pTestTCBox->m_bBox.m_vecMax.x + range >= vec.x &&
                pTestTCBox->m_bBox.m_vecMax.y + range >= vec.y && pTestTCBox->m_bBox.m_vecMax.z + range / 3.0f >= vec.z)
            {
                float DistX, DistY, DistZ;
                if (vec.x > pTestTCBox->m_bBox.m_vecMax.x)
                    DistX = vec.x - pTestTCBox->m_bBox.m_vecMax.x;
                else if (vec.x < pTestTCBox->m_bBox.m_vecMin.x)
                    DistX = pTestTCBox->m_bBox.m_vecMin.x - vec.x;
                else
                    DistX = 0.0f;
                if (vec.y > pTestTCBox->m_bBox.m_vecMax.y)
                    DistY = vec.y - pTestTCBox->m_bBox.m_vecMax.y;
                else if (vec.y < pTestTCBox->m_bBox.m_vecMin.y)
                    DistY = pTestTCBox->m_bBox.m_vecMin.y - vec.y;
                else
                    DistY = 0.0f;
                if (vec.z > pTestTCBox->m_bBox.m_vecMax.z)
                    DistZ = vec.z - pTestTCBox->m_bBox.m_vecMax.z;
                else if (vec.z < pTestTCBox->m_bBox.m_vecMin.z)
                    DistZ = pTestTCBox->m_bBox.m_vecMin.z - vec.z;
                else
                    DistZ = 0.0f;
                DistZ *= 3.0f;

                float Distance = CMaths::Sqrt(DistX * DistX + DistY * DistY + DistZ * DistZ);
                if (Distance <= 0.0f)
                {
                    *ppCurrentTCB = pTestTCBox;
                    *pBoxStrength = 1.0f;
                }
                else
                {
                    float Strength = 1.0f - Distance / range;
                    if (Strength > *pBoxStrength)
                    {
                        *ppCurrentTCB = pTestTCBox;
                        *pBoxStrength = Strength;
                    }
                }
            }
        }
    }
}

void CTimeCycle::Shutdown()
{
}

void CTimeCycle::InitForRestart()
{
    StopExtraColour(false);
}

void CTimeCycle::SetConstantParametersForPostFX()
{
    if (CPostEffects::IsVisionFXActive())
    {
        if (CPostEffects::m_bNightVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.4f;
            m_CurrentColours.m_fAmbientBlue = 0.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.4f;
            m_CurrentColours.m_fAmbientBlue_Obj = 0.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 128;
            m_CurrentColours.m_nSkyTopBlue = 0;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 128;
            m_CurrentColours.m_nSkyBottomBlue = 0;
        }
        if (CPostEffects::m_bInfraredVision)
        {
            m_CurrentColours.m_nShadowStrength = 0;
            m_CurrentColours.m_nLightShadowStrength = 0;
            m_CurrentColours.m_nPoleShadowStrength = 0;
            m_CurrentColours.m_fLightsOnGroundBrightness = 0.0f;
            m_CurrentColours.m_nHighLightMinIntensity = 0;
            m_CurrentColours.m_nWaterFogAlpha = 0;
            m_CurrentColours.m_fAmbientRed = 0.0f;
            m_CurrentColours.m_fAmbientGreen = 0.0f;
            m_CurrentColours.m_fAmbientBlue = 1.0f;
            m_CurrentColours.m_fAmbientRed_Obj = 0.0f;
            m_CurrentColours.m_fAmbientGreen_Obj = 0.0f;
            m_CurrentColours.m_fAmbientBlue_Obj = 1.0f;
            m_CurrentColours.m_nSkyTopRed = 0;
            m_CurrentColours.m_nSkyTopGreen = 0;
            m_CurrentColours.m_nSkyTopBlue = 128;
            m_CurrentColours.m_nSkyBottomRed = 0;
            m_CurrentColours.m_nSkyBottomGreen = 0;
            m_CurrentColours.m_nSkyBottomBlue = 128;
        }
    }
}

float CTimeCycle::GetAmbientRed()
{
    return m_CurrentColours.m_fAmbientRed * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen()
{
    return m_CurrentColours.m_fAmbientGreen * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue()
{
    return m_CurrentColours.m_fAmbientBlue * gfLaRiotsLightMult;
}

float CTimeCycle::GetAmbientRed_Obj()
{
    return m_CurrentColours.m_fAmbientRed_Obj;
}
float CTimeCycle::GetAmbientGreen_Obj()
{
    return m_CurrentColours.m_fAmbientGreen_Obj;
}
float CTimeCycle::GetAmbientBlue_Obj()
{
    return m_CurrentColours.m_fAmbientBlue_Obj;
}

// These three go by the member each reads, red first: this binary's labels have them as green, blue and red
float CTimeCycle::GetAmbientRed_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientRed_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientGreen_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientGreen_BeforeBrightness * gfLaRiotsLightMult;
}
float CTimeCycle::GetAmbientBlue_BeforeBrightness()
{
    return m_CurrentColours.m_fAmbientBlue_BeforeBrightness * gfLaRiotsLightMult;
}

// CalcColoursForPoint steps m_FogReduction once a 25 fps frame (#4956): this many times a time step
#define FOG_REDUCTION_FRAMES_PER_TIME_STEP 0.5f

// cl only emits the inline copy of CClock::GetGameClockSeconds (55f460) for this function (2026-11-11-1551).
// The underwater colours' sky and ambient members are multiplied by DarknessMult, a constant 1.0f that Android's text
// declares and never uses: cl folds each product away and keeps the assignment, a member copied onto itself in memory,
// which is what the original has there (docs/symptoms/2026-11-13-0504-a-member-copied-onto-itself-is-a-product-with-a-constant-one.md)
void CTimeCycle::CalcColoursForPoint(CVector Coors, CColourSet *pResult)
{
    float TimeInt, TimeInt2, WInt, WInt2;
    float BoxStrength, BoxStrengthLOD, BoxStrengthFarClip[2];
    CTimeCycleBox *currentTCB, *currentTCBLOD, *currentTCBFarClip[2];
    int16 extraWeather;
    int32 extraSample;

    FindTimeCycleBox(Coors, &currentTCBLOD, &BoxStrengthLOD, true, false, NULL);
    FindTimeCycleBox(Coors, &currentTCBFarClip[0], &BoxStrengthFarClip[0], false, true, NULL);
    if (currentTCBFarClip[0])
    {
        FindTimeCycleBox(Coors, &currentTCBFarClip[1], &BoxStrengthFarClip[1], false, true, currentTCBFarClip[0]);
        if (currentTCBFarClip[1])
        {
            if (currentTCBFarClip[0]->m_bBox.m_vecMax.x - currentTCBFarClip[0]->m_bBox.m_vecMin.x <
                currentTCBFarClip[1]->m_bBox.m_vecMax.x - currentTCBFarClip[1]->m_bBox.m_vecMin.x)
            {
                CTimeCycleBox *pTemp = currentTCBFarClip[0];
                currentTCBFarClip[0] = currentTCBFarClip[1];
                currentTCBFarClip[1] = pTemp;
                float Temp = BoxStrengthFarClip[0];
                BoxStrengthFarClip[0] = BoxStrengthFarClip[1];
                BoxStrengthFarClip[1] = Temp;
            }
        }
    }
    else
        currentTCBFarClip[1] = NULL;

    FindTimeCycleBox(Coors, &currentTCB, &BoxStrength, false, false, NULL);

    // the hours first, as libGTASA's line 732 has them (the hours' convert at :26 before the first add at :55, then the
    // minutes and seconds): r15c gives libGTASA's code only with this order, and the minutes-first one gives other code
    float TimeFloat = CMaths::Min(CClock::GetGameClockHours() + CClock::GetGameClockMinutes() / 60.0f +
                                      CClock::GetGameClockSeconds() / 3600.0f,
                                  23.999f);

    int32 nSample1, nSample2;
    for (nSample1 = 0; TimeFloat >= aTimeSamples[nSample1 + 1]; nSample1++)
        ;

    nSample2 = (nSample1 + 1) % NUM_TIMECYCLE_HOURS;

    TimeInt2 = (TimeFloat - aTimeSamples[nSample1]) / (aTimeSamples[nSample1 + 1] - aTimeSamples[nSample1]);
    TimeInt = 1.0f - TimeInt2;

    WInt = CWeather::InterpolationValue;

    oldWeather = CWeather::OldWeatherType;
    newWeather = CWeather::NewWeatherType;

    if (currentTCB)
    {
        if (currentTCB->m_index < NUM_TIMECYCLE_HOURS)
            extraWeather = WEATHER_EXTRACOLOURS_1;
        else
            extraWeather = WEATHER_EXTRACOLOURS_2;
        extraSample = currentTCB->m_index % NUM_TIMECYCLE_HOURS;
    }

    WInt2 = 1.0f - WInt;

    CColourSet OldWeather, NewWeather;
    CColourSet OldWeatherOldTime(nSample1, CWeather::OldWeatherType);
    CColourSet OldWeatherNewTime(nSample2, CWeather::OldWeatherType);
    CColourSet NewWeatherOldTime(nSample1, CWeather::NewWeatherType);
    CColourSet NewWeatherNewTime(nSample2, CWeather::NewWeatherType);

    // libGTASA's inlined Min and Max (782) have this argument order: an r15c splice of it gives their parameters'
    // location lists, where Android's `CMaths::Min(CMaths::Max(..., 0.0f), 1.0f)` gives the same code with other ones.
    // libGTASA's columns (z at :86, the subtract :88, the divide :97) are one more than this line's: something one
    // character long stands before the z (a bracket round the quotient, a space); the rows can't tell which
    float SmogReduction = CMaths::Min(1.0f, CMaths::Max(0.0f, (TheCamera.GetPosition().z - 20.0f) / 200.0f));
    if (SmogReduction > 0.0f)
    {
        float SmogReduction2 = 1.0f - SmogReduction;
        switch (CWeather::OldWeatherType)
        {
        case WEATHER_EXTRASUNNY_SMOG_LA:
        {
            CColourSet Temp1(nSample1, WEATHER_EXTRASUNNY_LA);
            OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp1, SmogReduction2, SmogReduction, false);
            CColourSet Temp2(nSample2, WEATHER_EXTRASUNNY_LA);
            OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp2, SmogReduction2, SmogReduction, false);
            break;
        }
        case WEATHER_SUNNY_SMOG_LA:
        {
            CColourSet Temp3(nSample1, WEATHER_SUNNY_LA);
            OldWeatherOldTime.Interpolate(&OldWeatherOldTime, &Temp3, SmogReduction2, SmogReduction, false);
            CColourSet Temp4(nSample2, WEATHER_SUNNY_LA);
            OldWeatherNewTime.Interpolate(&OldWeatherNewTime, &Temp4, SmogReduction2, SmogReduction, false);
            break;
        }
        }

        switch (CWeather::NewWeatherType)
        {
        case WEATHER_EXTRASUNNY_SMOG_LA:
        {
            CColourSet Temp5(nSample1, WEATHER_EXTRASUNNY_LA);
            NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp5, SmogReduction2, SmogReduction, false);
            CColourSet Temp6(nSample2, WEATHER_EXTRASUNNY_LA);
            NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp6, SmogReduction2, SmogReduction, false);
            break;
        }
        case WEATHER_SUNNY_SMOG_LA:
        {
            CColourSet Temp7(nSample1, WEATHER_SUNNY_LA);
            NewWeatherOldTime.Interpolate(&NewWeatherOldTime, &Temp7, SmogReduction2, SmogReduction, false);
            CColourSet Temp8(nSample2, WEATHER_SUNNY_LA);
            NewWeatherNewTime.Interpolate(&NewWeatherNewTime, &Temp8, SmogReduction2, SmogReduction, false);
            break;
        }
        }
    }

    OldWeather.Interpolate(&OldWeatherOldTime, &OldWeatherNewTime, TimeInt, TimeInt2, false);
    NewWeather.Interpolate(&NewWeatherOldTime, &NewWeatherNewTime, TimeInt, TimeInt2, false);
    pResult->Interpolate(&OldWeather, &NewWeather, WInt2, WInt, false);

    const float SkyLightsMult = (1.0f / CCoronas::LightsMult + 3.0f) * 0.25f;
    pResult->m_nSkyTopRed = SkyLightsMult * pResult->m_nSkyTopRed;
    pResult->m_nSkyTopGreen = SkyLightsMult * pResult->m_nSkyTopGreen;
    pResult->m_nSkyTopBlue = SkyLightsMult * pResult->m_nSkyTopBlue;
    pResult->m_nSkyBottomRed = SkyLightsMult * pResult->m_nSkyBottomRed;
    pResult->m_nSkyBottomGreen = SkyLightsMult * pResult->m_nSkyBottomGreen;
    pResult->m_nSkyBottomBlue = SkyLightsMult * pResult->m_nSkyBottomBlue;
    pResult->m_nSkyTopRed = MIN(pResult->m_nSkyTopRed, 255);
    pResult->m_nSkyTopGreen = MIN(pResult->m_nSkyTopGreen, 255);
    pResult->m_nSkyTopBlue = MIN(pResult->m_nSkyTopBlue, 255);
    pResult->m_nSkyBottomRed = MIN(pResult->m_nSkyBottomRed, 255);
    pResult->m_nSkyBottomGreen = MIN(pResult->m_nSkyBottomGreen, 255);
    pResult->m_nSkyBottomBlue = MIN(pResult->m_nSkyBottomBlue, 255);

    if (m_FogReduction)
        pResult->m_fFarClip = CMaths::Max(pResult->m_fFarClip, m_FogReduction * 10.15625f);

    m_CurrentStoredValue = (m_CurrentStoredValue + 1) & (TIMECYCLE_NUM_STORED_VALUES - 1);
    {
        const float Angle = CClock::GetMinutesSinceMidnight() * (6.2831855f / 1440.0f);
        m_VectorToSun[m_CurrentStoredValue] = CVector(0.7f + CMaths::Sin(Angle), -0.7f, 0.2f - CMaths::Cos(Angle));
    }
    m_VectorToSun[m_CurrentStoredValue].Normalise();

    if (currentTCB && currentTCB->m_index >= 0)
    {
        float Inter = currentTCB->m_percentage * BoxStrength;
        float InterOld = 1.0f - Inter;

        // each group's first channel interpolates the table's value first and the others the result's: the
        // original's vadd operand order (table + result for red, result + table for green and blue)
        if (m_nSkyTopRed[extraSample][extraWeather] != -1)
        {
            pResult->m_nSkyTopRed =
                InterpColorInt(pResult->m_nSkyTopRed, InterOld, m_nSkyTopRed[extraSample][extraWeather], Inter);
            pResult->m_nSkyTopGreen =
                InterpColorInt(pResult->m_nSkyTopGreen, InterOld, m_nSkyTopGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyTopBlue =
                InterpColorInt(pResult->m_nSkyTopBlue, InterOld, m_nSkyTopBlue[extraSample][extraWeather], Inter);
        }
        if (m_nSkyBottomRed[extraSample][extraWeather] != -1)
        {
            pResult->m_nSkyBottomRed =
                InterpColorInt(m_nSkyBottomRed[extraSample][extraWeather], Inter, pResult->m_nSkyBottomRed, InterOld);
            pResult->m_nSkyBottomGreen = InterpColorInt(pResult->m_nSkyBottomGreen, InterOld,
                                                        m_nSkyBottomGreen[extraSample][extraWeather], Inter);
            pResult->m_nSkyBottomBlue =
                InterpColorInt(pResult->m_nSkyBottomBlue, InterOld, m_nSkyBottomBlue[extraSample][extraWeather], Inter);
        }
        if (m_fWaterRed[extraSample][extraWeather] != -1)
        {
            pResult->m_fWaterRed =
                InterpColorFloat(m_fWaterRed[extraSample][extraWeather], Inter, pResult->m_fWaterRed, InterOld);
            pResult->m_fWaterGreen =
                InterpColorFloat(pResult->m_fWaterGreen, InterOld, m_fWaterGreen[extraSample][extraWeather], Inter);
            pResult->m_fWaterBlue =
                InterpColorFloat(pResult->m_fWaterBlue, InterOld, m_fWaterBlue[extraSample][extraWeather], Inter);
            pResult->m_fWaterAlpha =
                InterpColorFloat(pResult->m_fWaterAlpha, InterOld, m_fWaterAlpha[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed[extraSample][extraWeather] != -1)
        {
            pResult->m_fAmbientRed =
                InterpColorFloat(m_nAmbientRed[extraSample][extraWeather], Inter, pResult->m_fAmbientRed, InterOld);
            pResult->m_fAmbientGreen =
                InterpColorFloat(pResult->m_fAmbientGreen, InterOld, m_nAmbientGreen[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue =
                InterpColorFloat(pResult->m_fAmbientBlue, InterOld, m_nAmbientBlue[extraSample][extraWeather], Inter);
        }
        if (m_nAmbientRed_Obj[extraSample][extraWeather] != -1)
        {
            pResult->m_fAmbientRed_Obj = InterpColorFloat(m_nAmbientRed_Obj[extraSample][extraWeather], Inter,
                                                          pResult->m_fAmbientRed_Obj, InterOld);
            pResult->m_fAmbientGreen_Obj = InterpColorFloat(pResult->m_fAmbientGreen_Obj, InterOld,
                                                            m_nAmbientGreen_Obj[extraSample][extraWeather], Inter);
            pResult->m_fAmbientBlue_Obj = InterpColorFloat(pResult->m_fAmbientBlue_Obj, InterOld,
                                                           m_nAmbientBlue_Obj[extraSample][extraWeather], Inter);
        }
        if (m_fFarClip[extraSample][extraWeather] != -1)
        {
            pResult->m_fFarClip = InterpValFloat(pResult->m_fFarClip > m_fFarClip[extraSample][extraWeather]
                                                     ? m_fFarClip[extraSample][extraWeather]
                                                     : pResult->m_fFarClip,
                                                 Inter, pResult->m_fFarClip, InterOld);
        }
        if (m_fFogStart[extraSample][extraWeather] != -1)
        {
            pResult->m_fFogStart =
                InterpValFloat(m_fFogStart[extraSample][extraWeather], Inter, pResult->m_fFogStart, InterOld);
        }
        if (m_fPostFx1Red[extraSample][extraWeather] != -1)
        {
            pResult->m_fPostFx1Red =
                InterpColorFloat(m_fPostFx1Red[extraSample][extraWeather], Inter, pResult->m_fPostFx1Red, InterOld);
            pResult->m_fPostFx1Green =
                InterpColorFloat(pResult->m_fPostFx1Green, InterOld, m_fPostFx1Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Blue =
                InterpColorFloat(pResult->m_fPostFx1Blue, InterOld, m_fPostFx1Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx1Alpha =
                InterpColorFloat(pResult->m_fPostFx1Alpha, InterOld, m_fPostFx1Alpha[extraSample][extraWeather], Inter);
        }
        if (m_fPostFx2Red[extraSample][extraWeather] != -1)
        {
            pResult->m_fPostFx2Red =
                InterpColorFloat(m_fPostFx2Red[extraSample][extraWeather], Inter, pResult->m_fPostFx2Red, InterOld);
            pResult->m_fPostFx2Green =
                InterpColorFloat(pResult->m_fPostFx2Green, InterOld, m_fPostFx2Green[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Blue =
                InterpColorFloat(pResult->m_fPostFx2Blue, InterOld, m_fPostFx2Blue[extraSample][extraWeather], Inter);
            pResult->m_fPostFx2Alpha =
                InterpColorFloat(pResult->m_fPostFx2Alpha, InterOld, m_fPostFx2Alpha[extraSample][extraWeather], Inter);
        }
    }

    if (currentTCBLOD)
    {
        float LODMult = currentTCBLOD->m_lodMult / 32.0f;
        pResult->m_fLODMultiplier = InterpValFloat(LODMult, BoxStrengthLOD, pResult->m_fLODMultiplier, 1.0f - BoxStrengthLOD);
    }

    for (Int32 Box = 0; Box < 2; Box++)
    {
        if (currentTCBFarClip[Box])
            pResult->m_fFarClip = InterpValFloat(pResult->m_fFarClip, 1.0f - BoxStrengthFarClip[Box],
                                                 pResult->m_fFarClip > currentTCBFarClip[Box]->m_farClip
                                                     ? currentTCBFarClip[Box]->m_farClip
                                                     : pResult->m_fFarClip,
                                                 BoxStrengthFarClip[Box]);
    }

    if (m_bExtraColourOn)
    {
        m_ExtraColourInter = MIN(1.0f, m_ExtraColourInter + CTimer::GetTimeStep() / 120.0f);
    }
    else
    {
        m_ExtraColourInter = MAX(0.0f, m_ExtraColourInter - CTimer::GetTimeStep() / 120.0f);
    }

    if (m_ExtraColourInter > 0.0f)
    {
        const float Inter = 1.0f - m_ExtraColourInter;
        CColourSet Temp(m_ExtraColour, m_ExtraColourWeatherType);
        pResult->Interpolate(pResult, &Temp, Inter, m_ExtraColourInter,
                             !(m_nSkyTopRed[m_ExtraColour][m_ExtraColourWeatherType] ||
                               m_nSkyTopGreen[m_ExtraColour][m_ExtraColourWeatherType] ||
                               m_nSkyTopBlue[m_ExtraColour][m_ExtraColourWeatherType]));
    }

    if (CWeather::UnderWaterness > 0.0f)
    {
        CColourSet UnderWater1(nSample1, WEATHER_UNDERWATER);
        CColourSet UnderWater2(nSample2, WEATHER_UNDERWATER);
        CColourSet UnderWater;
        UnderWater.Interpolate(&UnderWater1, &UnderWater2, TimeInt, TimeInt2, false);
        const float DarknessMult = 1.0f;
        UnderWater.m_nSkyTopRed *= DarknessMult;
        UnderWater.m_nSkyTopGreen *= DarknessMult;
        UnderWater.m_nSkyTopBlue *= DarknessMult;
        UnderWater.m_nSkyBottomRed *= DarknessMult;
        UnderWater.m_nSkyBottomGreen *= DarknessMult;
        UnderWater.m_nSkyBottomBlue *= DarknessMult;
        UnderWater.m_fAmbientRed *= DarknessMult;
        UnderWater.m_fAmbientGreen *= DarknessMult;
        UnderWater.m_fAmbientBlue *= DarknessMult;
        UnderWater.m_fAmbientRed_Obj *= DarknessMult;
        UnderWater.m_fAmbientGreen_Obj *= DarknessMult;
        UnderWater.m_fAmbientBlue_Obj *= DarknessMult;
        pResult->Interpolate(pResult, &UnderWater, 1.0f - CWeather::UnderWaterness, CWeather::UnderWaterness,
                             false);
    }

    // Android's const local (TimeCycle.cpp:600). The original reads it from memory and has it in .data after
    // GreyValuesDuringDay (8cdee0), among this function's statics, so a static here
    static Int32 TUNNEL_EXTRA_COLOUR = 9;
    if (CWeather::InTunnelness > 0.0f)
    {
        const float Inter = 1.0f - CWeather::InTunnelness;
        Int32 ExtraColour = TUNNEL_EXTRA_COLOUR % NUM_TIMECYCLE_HOURS;
        Int32 ExtraColourWeather = TUNNEL_EXTRA_COLOUR / NUM_TIMECYCLE_HOURS + WEATHER_EXTRACOLOURS_1;
        CColourSet Temp(ExtraColour, ExtraColourWeather);
        pResult->Interpolate(pResult, &Temp, Inter, CWeather::InTunnelness,
                             !(m_nSkyTopRed[ExtraColour][ExtraColourWeather] ||
                               m_nSkyTopGreen[ExtraColour][ExtraColourWeather] ||
                               m_nSkyTopBlue[ExtraColour][ExtraColourWeather]));
    }

    pResult->m_fAmbientRed = (Int32)pResult->m_fAmbientRed / 255.0f;
    pResult->m_fAmbientGreen = (Int32)pResult->m_fAmbientGreen / 255.0f;
    pResult->m_fAmbientBlue = (Int32)pResult->m_fAmbientBlue / 255.0f;
    pResult->m_fAmbientRed_Obj = (Int32)pResult->m_fAmbientRed_Obj / 255.0f;
    pResult->m_fAmbientGreen_Obj = (Int32)pResult->m_fAmbientGreen_Obj / 255.0f;
    pResult->m_fAmbientBlue_Obj = (Int32)pResult->m_fAmbientBlue_Obj / 255.0f;

    CShadows::CalcPedShadowValues(m_VectorToSun[m_CurrentStoredValue], &m_fShadowFrontX[m_CurrentStoredValue],
                                  &m_fShadowFrontY[m_CurrentStoredValue], &m_fShadowSideX[m_CurrentStoredValue],
                                  &m_fShadowSideY[m_CurrentStoredValue], &m_fShadowDisplacementX[m_CurrentStoredValue],
                                  &m_fShadowDisplacementY[m_CurrentStoredValue]);

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC steps m_FogReduction 1 a
    // frame over its 0-64, so the faster the frame rate, the faster the far clip opened out (to 650 m) and the rain
    // streaks faded on entering a no-rain zone (a tunnel) or looking down, and back on leaving: 2.6 s at 25 fps, 1.1
    // at 60, 0.47 at 140, 0.22 at 300 and 0.03 uncapped. Here the step is taken FOG_REDUCTION_FRAMES_PER_TIME_STEP
    // (0.5) times a time step, once a frame at PC's 25 fps, the fraction carried to the next frame. At 25 fps nothing
    // changes
    static float fogReductionFramesDue;
    fogReductionFramesDue += FOG_REDUCTION_FRAMES_PER_TIME_STEP * CTimer::GetTimeStep();
    Int32 fogReductionFrames = (Int32)fogReductionFramesDue;
    fogReductionFramesDue -= fogReductionFrames;
    if (TheCamera.m_cameraMatrix.GetForward().z < -0.9f ||
        (!CWeather::bScriptsForceRain &&
         (CCullZones::PlayerNoRain() || CCullZones::CamNoRain() || CCutsceneMgr::IsCutsceneRunning())))
    {
        m_FogReduction = MIN(m_FogReduction + fogReductionFrames, 64);
    }
    else
    {
        m_FogReduction = MAX(m_FogReduction - fogReductionFrames, 0);
    }

    const float CamZ = TheCamera.GetPosition().z;
    if (!(CamZ < 200.0f))
    {
        if (CamZ > 500.0f)
            pResult->m_fFarClip = CMaths::Min(pResult->m_fFarClip, 1000.0f);
        else if (pResult->m_fFarClip > 1000.0f)
        {
            const float Interp = (CamZ - 200.0f) / 300.0f;
            pResult->m_fFarClip = Interp * 1000.0f + (1.0f - Interp) * pResult->m_fFarClip;
        }
    }

    static uint8 GreyValuesDuringDay[NUM_TIMECYCLE_HOURS] = {30, 30, 30, 50, 60, 60, 50, 35};
    const uint8 bhg = InterpValInt(GreyValuesDuringDay[nSample1], TimeInt, GreyValuesDuringDay[nSample2], TimeInt2);
    m_BelowHorizonGrey.red = InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogRed(), CWeather::UnderWaterness);
    m_BelowHorizonGrey.green =
        InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogGreen(), CWeather::UnderWaterness);
    m_BelowHorizonGrey.blue =
        InterpValInt(bhg, 1.0f - CWeather::UnderWaterness, GetFogBlue(), CWeather::UnderWaterness);

    pResult->m_fAmbientRed_BeforeBrightness = pResult->m_fAmbientRed;
    pResult->m_fAmbientGreen_BeforeBrightness = pResult->m_fAmbientGreen;
    pResult->m_fAmbientBlue_BeforeBrightness = pResult->m_fAmbientBlue;

    float AmbientMult = 1.0f;
    float brightnessSetting = FrontEndMenuManager.m_field3c;
    if (brightnessSetting < 256.0f)
    {
        float Fraction = brightnessSetting / 256.0f;
        AmbientMult = Fraction * 0.8f + 0.2f;
        pResult->m_fAmbientRed *= AmbientMult;
        pResult->m_fAmbientGreen *= AmbientMult;
        pResult->m_fAmbientBlue *= AmbientMult;
    }
    else
    {
        AmbientMult = (brightnessSetting - 256.0f) / 128.0f + 1.0f;
        float HighestColour =
            CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float ToAdd = HighestColour * AmbientMult - HighestColour;
        pResult->m_fAmbientRed += ToAdd;
        pResult->m_fAmbientGreen += ToAdd;
        pResult->m_fAmbientBlue += ToAdd;
    }

    if (AmbientMult > 1.0f)
    {
        float MinAmbientVal = (AmbientMult - 1.0f) * 0.12f * 0.5f;
        float MaxColour =
            CMaths::Max(CMaths::Max(pResult->m_fAmbientRed, pResult->m_fAmbientGreen), pResult->m_fAmbientBlue);
        float OldAmbientRed = pResult->m_fAmbientRed;
        float OldAmbientGreen = pResult->m_fAmbientGreen;
        float OldAmbientBlue = pResult->m_fAmbientBlue;
        if (MaxColour == 0.0f)
        {
            pResult->m_fAmbientRed = pResult->m_fAmbientGreen = pResult->m_fAmbientBlue = 0.001f;
            MaxColour = 0.001f;
        }
        if (MinAmbientVal > MaxColour)
        {
            float Mult = MinAmbientVal / MaxColour;
            pResult->m_fAmbientRed *= Mult;
            pResult->m_fAmbientGreen *= Mult;
            pResult->m_fAmbientBlue *= Mult;
        }
        m_BrightnessAddedToAmbientRed = pResult->m_fAmbientRed - OldAmbientRed;
        m_BrightnessAddedToAmbientGreen = pResult->m_fAmbientGreen - OldAmbientGreen;
        m_BrightnessAddedToAmbientBlue = pResult->m_fAmbientBlue - OldAmbientBlue;
    }

    float DistToMap = 0.0f;
    if (Coors.x < -3000.0f)
        DistToMap = -3000.0f - Coors.x;
    else if (Coors.x > 3000.0f)
        DistToMap = Coors.x - 3000.0f;
    if (Coors.y < -3000.0f)
        DistToMap -= Coors.y + 3000.0f;
    else if (Coors.y > 3000.0f)
        DistToMap += Coors.y - 3000.0f;

    if (DistToMap >= 1000.0f)
        pResult->m_fLODMultiplier *= 2.0f;
    else if (DistToMap >= 0.0f)
        pResult->m_fLODMultiplier *= DistToMap / 1000.0f + 1.0f;

    SetConstantParametersForPostFX();
}

float CTimeCycle::FindFarClipForCoors(CVector Coors)
{
    CColourSet Temp;
    bool bExtraCol = m_bExtraColourOn;
    m_bExtraColourOn = false;
    float fExtraColourInter = m_ExtraColourInter;
    m_ExtraColourInter = 0.0f;
    CalcColoursForPoint(Coors, &Temp);
    m_bExtraColourOn = bExtraCol;
    m_ExtraColourInter = fExtraColourInter;
    return Temp.m_fFarClip;
}

void CTimeCycle::Update()
{
    CalcColoursForPoint(TheCamera.GetPosition(), &m_CurrentColours);
}
