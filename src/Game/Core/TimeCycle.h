// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Collision/ColBox.h"
#include "../Maths/Vector.h"
#include "../Renderer/color.h"
#include "dma.h"
#include "../Renderer/color.h"

class CTimeCycleBox
{
public:
    CBox m_bBox;  // 0x0
    Int16 m_farClip;  // 0x18
    UInt8 m_lodMult;  // 0x1a
    Int32 m_index;  // 0x1c
    float m_percentage;  // 0x20
    float m_range;  // 0x24
};

class CColourSet
{
public:
    float m_fAmbientRed;  // 0x0
    float m_fAmbientGreen;  // 0x4
    float m_fAmbientBlue;  // 0x8
    float m_fAmbientRed_Obj;  // 0xc
    float m_fAmbientGreen_Obj;  // 0x10
    float m_fAmbientBlue_Obj;  // 0x14
    float m_fAmbientRed_BeforeBrightness;  // 0x18
    float m_fAmbientGreen_BeforeBrightness;  // 0x1c
    float m_fAmbientBlue_BeforeBrightness;  // 0x20
    uint16 m_nSkyTopRed;  // 0x24
    uint16 m_nSkyTopGreen;  // 0x26
    uint16 m_nSkyTopBlue;  // 0x28
    uint16 m_nSkyBottomRed;  // 0x2a
    uint16 m_nSkyBottomGreen;  // 0x2c
    uint16 m_nSkyBottomBlue;  // 0x2e
    uint16 m_nSunCoreRed;  // 0x30
    uint16 m_nSunCoreGreen;  // 0x32
    uint16 m_nSunCoreBlue;  // 0x34
    uint16 m_nSunCoronaRed;  // 0x36
    uint16 m_nSunCoronaGreen;  // 0x38
    uint16 m_nSunCoronaBlue;  // 0x3a
    float m_fSunSize;  // 0x3c
    float m_fSpriteSize;  // 0x40
    float m_fSpriteBrightness;  // 0x44
    Int16 m_nShadowStrength;  // 0x48
    Int16 m_nLightShadowStrength;  // 0x4a
    Int16 m_nPoleShadowStrength;  // 0x4c
    float m_fFarClip;  // 0x50
    float m_fFogStart;  // 0x54
    float m_fLightsOnGroundBrightness;  // 0x58
    uint16 m_nLowCloudsRed;  // 0x5c
    uint16 m_nLowCloudsGreen;  // 0x5e
    uint16 m_nLowCloudsBlue;  // 0x60
    uint16 m_nFluffyCloudsBottomRed;  // 0x62
    uint16 m_nFluffyCloudsBottomGreen;  // 0x64
    uint16 m_nFluffyCloudsBottomBlue;  // 0x66
    float m_fWaterRed;  // 0x68
    float m_fWaterGreen;  // 0x6c
    float m_fWaterBlue;  // 0x70
    float m_fWaterAlpha;  // 0x74
    float m_fPostFx1Red;  // 0x78
    float m_fPostFx1Green;  // 0x7c
    float m_fPostFx1Blue;  // 0x80
    float m_fPostFx1Alpha;  // 0x84
    float m_fPostFx2Red;  // 0x88
    float m_fPostFx2Green;  // 0x8c
    float m_fPostFx2Blue;  // 0x90
    float m_fPostFx2Alpha;  // 0x94
    float m_fCloudAlpha;  // 0x98
    int32 m_nHighLightMinIntensity;  // 0x9c
    uint16 m_nWaterFogAlpha;  // 0xa0
    float m_fDirectionalLightMultiplier;  // 0xa4
    float m_fLODMultiplier;  // 0xa8
    CColourSet()
    {
    }
    CColourSet(Int32 Time, Int32 Weather);
    void Interpolate(CColourSet *pSet1, CColourSet *pSet2, float Mult1, float Mult2, bool bSkipSky);
};

// timecyc.dat's tables: a colour set for each of the day's time samples (aTimeSamples: midnight, 5, 6, 7, midday, 19,
// 20 and 22) and each weather type, eWeatherType's up to WEATHER_LAST (the extra colour sets', a time sample each,
// included). Real names unknown: Android has the literals
#define NUM_TIMECYCLE_HOURS 8  // real name unknown
#define NUM_TIMECYCLE_WEATHERS 23  // real name unknown

// The timecyc boxes AddOne takes, and the ring of sun directions and ped shadow values CalcColoursForPoint keeps (the
// last 16 calls', m_CurrentStoredValue the newest). Real names unknown: Android has the literals
#define TIMECYCLE_MAX_BOXES 32  // real name unknown
#define TIMECYCLE_NUM_STORED_VALUES 16  // real name unknown
// The numbers left bare in this header (#4452), as Android has them: the directional light's multiplier in 256ths of
// a 255 colour, and timecyc.dat's sun, sprite and light sizes and brightnesses in tenths

class CTimeCycle
{
public:
    static uint8 m_nAmbientRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nAmbientGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nAmbientBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nAmbientRed_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nAmbientGreen_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nAmbientBlue_Obj[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyTopRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyTopGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyTopBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSkyBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoreRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoreGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoreBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoronaRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoronaGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nSunCoronaBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static Int8 m_fSunSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static Int8 m_fSpriteSize[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static Int8 m_fSpriteBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nLightShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nPoleShadowStrength[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static Int16 m_fFarClip[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static Int16 m_fFogStart[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fLightsOnGroundBrightness[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nLowCloudsRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nLowCloudsGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nLowCloudsBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nFluffyCloudsBottomRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nFluffyCloudsBottomGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static uint8 m_nFluffyCloudsBottomBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fWaterRed[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fWaterGreen[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fWaterBlue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fWaterAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx1Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx1Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx1Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx1Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx2Red[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx2Green[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx2Blue[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fPostFx2Alpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_fCloudAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nHighLightMinIntensity[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nWaterFogAlpha[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static UInt8 m_nDirectionalMult[NUM_TIMECYCLE_HOURS][NUM_TIMECYCLE_WEATHERS];
    static CColourSet m_CurrentColours;
    static Int16 GetShadowStrength() { return m_CurrentColours.m_nShadowStrength; }
    static float GetWaterRed() { return m_CurrentColours.m_fWaterRed; }
    static float GetWaterGreen() { return m_CurrentColours.m_fWaterGreen; }
    static float GetWaterBlue() { return m_CurrentColours.m_fWaterBlue; }
    static float GetWaterAlpha() { return m_CurrentColours.m_fWaterAlpha; }
    static CTimeCycleBox m_aBoxes[TIMECYCLE_MAX_BOXES];
    static Int32 m_NumBoxes;
    static Int32 m_FogReduction;
    static Int32 m_ExtraColour;
    static Int32 m_ExtraColourWeatherType;
    static bool32 m_bExtraColourOn;
    static float m_ExtraColourInter;
    static CVector m_vecDirnLightToSun;
    static CRGBA m_BelowHorizonGrey;
    static float m_BrightnessAddedToAmbientRed;
    static float m_BrightnessAddedToAmbientGreen;
    static float m_BrightnessAddedToAmbientBlue;
    static UInt32 m_CurrentStoredValue;
    static CVector m_VectorToSun[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowFrontX[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowFrontY[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowSideX[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowSideY[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowDisplacementX[TIMECYCLE_NUM_STORED_VALUES];
    static float m_fShadowDisplacementY[TIMECYCLE_NUM_STORED_VALUES];

    static uint16 GetSkyTopRed() { return m_CurrentColours.m_nSkyTopRed; }
    static uint16 GetSkyTopGreen() { return m_CurrentColours.m_nSkyTopGreen; }
    static uint16 GetSkyTopBlue() { return m_CurrentColours.m_nSkyTopBlue; }
    static uint16 GetSkyBottomRed() { return m_CurrentColours.m_nSkyBottomRed; }
    static uint16 GetSkyBottomGreen() { return m_CurrentColours.m_nSkyBottomGreen; }
    static uint16 GetSkyBottomBlue() { return m_CurrentColours.m_nSkyBottomBlue; }
    static uint16 GetFogRed() { return m_CurrentColours.m_nSkyBottomRed; }
    static uint16 GetFogGreen() { return m_CurrentColours.m_nSkyBottomGreen; }
    static uint16 GetFogBlue() { return m_CurrentColours.m_nSkyBottomBlue; }
    static uint16 GetLowCloudsRed() { return m_CurrentColours.m_nLowCloudsRed; }
    static uint16 GetLowCloudsGreen() { return m_CurrentColours.m_nLowCloudsGreen; }
    static uint16 GetLowCloudsBlue() { return m_CurrentColours.m_nLowCloudsBlue; }
    static uint16 GetFluffyCloudsBottomRed() { return m_CurrentColours.m_nFluffyCloudsBottomRed; }
    static uint16 GetFluffyCloudsBottomGreen() { return m_CurrentColours.m_nFluffyCloudsBottomGreen; }
    static uint16 GetFluffyCloudsBottomBlue() { return m_CurrentColours.m_nFluffyCloudsBottomBlue; }
    static float GetCloudAlpha() { return m_CurrentColours.m_fCloudAlpha; }
    static float GetPostFx1Red() { return m_CurrentColours.m_fPostFx1Red; }
    static float GetPostFx1Green() { return m_CurrentColours.m_fPostFx1Green; }
    static float GetPostFx1Blue() { return m_CurrentColours.m_fPostFx1Blue; }
    static float GetPostFx1Alpha() { return m_CurrentColours.m_fPostFx1Alpha; }
    static float GetPostFx2Red() { return m_CurrentColours.m_fPostFx2Red; }
    static float GetPostFx2Green() { return m_CurrentColours.m_fPostFx2Green; }
    static float GetPostFx2Blue() { return m_CurrentColours.m_fPostFx2Blue; }
    static float GetPostFx2Alpha() { return m_CurrentColours.m_fPostFx2Alpha; }
    static Int32 GetHighLightMinIntensity() { return m_CurrentColours.m_nHighLightMinIntensity; }
    static UInt8 GetBelowHorizonGreyRed() { return m_BelowHorizonGrey.red; }
    static UInt8 GetBelowHorizonGreyGreen() { return m_BelowHorizonGrey.green; }
    static UInt8 GetBelowHorizonGreyBlue() { return m_BelowHorizonGrey.blue; }
    static void Initialise(bool bPalFile);
    static void InitForRestart();
    static void Shutdown();
    static void Update();
    static void CalcColoursForPoint(CVector Coors, CColourSet *pResult);
    static float FindFarClipForCoors(CVector Coors);
    static void StartExtraColour(Int32 ExtraColour, bool bFade);
    static void StopExtraColour(bool bFade);
    static void AddOne(CBox &bBox, Int16 farClip, Int32 index, float percentage, float range, float LODMult);
    static void FindTimeCycleBox(CVector vec, CTimeCycleBox **ppCurrentTCB, float *pBoxStrength, bool bLOD,
                                 bool bFarClip, CTimeCycleBox *pAlreadyFoundBox);
    static void SetConstantParametersForPostFX();

    static uint16 GetWaterFogIntensityPercent() { return m_CurrentColours.m_nWaterFogAlpha; }
    static float GetDirectionalRed() { return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f); }
    static float GetDirectionalGreen() { return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f); }
    static float GetDirectionalBlue() { return (m_CurrentColours.m_fDirectionalLightMultiplier * 255.0f / 256.0f); }
    static float GetAmbientRed();
    static float GetAmbientGreen();
    static float GetAmbientBlue();
    static float GetAmbientRed_Obj();
    static float GetAmbientGreen_Obj();
    static float GetAmbientBlue_Obj();
    static uint16 GetSunCoreRed() { return m_CurrentColours.m_nSunCoreRed; }
    static uint16 GetSunCoreGreen() { return m_CurrentColours.m_nSunCoreGreen; }
    static uint16 GetSunCoreBlue() { return m_CurrentColours.m_nSunCoreBlue; }
    static uint16 GetSunCoronaRed() { return m_CurrentColours.m_nSunCoronaRed; }
    static uint16 GetSunCoronaGreen() { return m_CurrentColours.m_nSunCoronaGreen; }
    static uint16 GetSunCoronaBlue() { return m_CurrentColours.m_nSunCoronaBlue; }
    // PC divides here, where Android returns m_fSunSize: the out-of-line copy before CCoronas' functions (6fa9f0)
    // multiplies by 0.1, and DoSunAndMoon's sizes are m_fSunSize times 2.7335 and 6
    static float GetSunSize() { return m_CurrentColours.m_fSunSize / 10.0f; }
    static float GetLODMultiplier() { return m_CurrentColours.m_fLODMultiplier; }
    static float GetSpriteSize() { return m_CurrentColours.m_fSpriteSize / 10.0f; }
    static float GetSpriteBrightness() { return m_CurrentColours.m_fSpriteBrightness / 10.0f; }
    static float GetLightsOnGroundBrightness() { return m_CurrentColours.m_fLightsOnGroundBrightness / 10.0f; }
    // Green before Red. cl calls the three of a flat sum in the reverse of their declaration order, whatever order the
    // sum has (the commute log ranks them by it), and CPhysical::GetLightingFromCol calls Blue, Red, then Green. With
    // libGTASA's flat R + G + B (its columns), only this order gives that, so PC's header had it; Android's DWARF
    // declares them Red, Green, Blue (TimeCycle.h 313-315), a later revision's header
    static float GetAmbientGreen_BeforeBrightness();
    static float GetAmbientRed_BeforeBrightness();
    static float GetAmbientBlue_BeforeBrightness();
    static Int16 GetLightShadowStrength() { return m_CurrentColours.m_nLightShadowStrength; }
    static Int16 GetPoleShadowStrength() { return m_CurrentColours.m_nPoleShadowStrength; }
    static float GetFarClip() { return m_CurrentColours.m_fFarClip; }
    static float GetFogStart() { return m_CurrentColours.m_fFogStart; }
    // after the getters, where libGTASA's DWARF declares them (TimeCycle.h:382-384, GetFarClip :344): Main.obj's copies
    // come after GetFarClip's and GetFogStart's in the original (53d550-53d570)
    static void SetFogRed(uint16 Fog) { m_CurrentColours.m_nSkyBottomRed = Fog; }
    static void SetFogGreen(uint16 Fog) { m_CurrentColours.m_nSkyBottomGreen = Fog; }
    static void SetFogBlue(uint16 Fog) { m_CurrentColours.m_nSkyBottomBlue = Fog; }
};
