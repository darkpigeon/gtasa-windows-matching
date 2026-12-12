// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

// AEWeatherAudioEntity.h isn't included here, so the audio headers aren't in the precompiled header (precompiled.h);
// CWeather's static member needs only the class's name, and weather.cpp includes the header
class CAEWeatherAudioEntity;

// The weather types (indices into timecyc.dat's columns)
enum eWeatherType
{
    WEATHER_EXTRASUNNY_LA,
    WEATHER_SUNNY_LA,
    WEATHER_EXTRASUNNY_SMOG_LA,
    WEATHER_SUNNY_SMOG_LA,
    WEATHER_CLOUDY_LA,
    WEATHER_SUNNY_SF,
    WEATHER_EXTRASUNNY_SF,
    WEATHER_CLOUDY_SF,
    WEATHER_RAINY_SF,
    WEATHER_FOGGY_SF,
    WEATHER_SUNNY_VEGAS,
    WEATHER_EXTRASUNNY_VEGAS,
    WEATHER_CLOUDY_VEGAS,
    WEATHER_EXTRASUNNY_COUNTRYSIDE,
    WEATHER_SUNNY_COUNTRYSIDE,
    WEATHER_CLOUDY_COUNTRYSIDE,
    WEATHER_RAINY_COUNTRYSIDE,
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_SUNNY_DESERT,
    WEATHER_SANDSTORM_DESERT,
    WEATHER_UNDERWATER,
    WEATHER_EXTRACOLOURS_1,
    WEATHER_EXTRACOLOURS_2,
    WEATHER_LAST,
};

// CWeather::WeatherRegion: the enumerators are the DWARF's (an anonymous enum of weather.h)
enum eWeatherRegion
{
    WEATHERREGION_DEFAULT,
    WEATHERREGION_LA,
    WEATHERREGION_SF,
    WEATHERREGION_VEGAS,
    WEATHERREGION_DESERT,
};

// CWeather::Update: the weather region is looked up every WEATHER_REGION_FRAME_MASK + 1 frames; above World.h's
// WORLD_INTERIOR_MIN_Z the weather list doesn't move on, and above WEATHER_NO_RAIN_HEIGHT no rain falls; rain and
// sand storms change by WEATHER_RAIN_CHANGE_RATE per time step. Real names unknown: Android has the literals
#define WEATHER_REGION_FRAME_MASK 15  // real name unknown
#define WEATHER_NO_RAIN_HEIGHT 900.0f  // real name unknown
#define WEATHER_RAIN_CHANGE_RATE 0.005f  // real name unknown
// a lightning flash switches on or off at most every LIGHTNING_FLASH_CHANGE_TIME ms, a burst counts
// LIGHTNING_MAX_FRAMES frames at most, and its thunder is heard LIGHTNING_SOUND_DELAY_PER_FRAME ms later for every
// frame it falls short of that. Real names unknown: Android has the literals
#define LIGHTNING_FLASH_CHANGE_TIME 50  // real name unknown
#define LIGHTNING_MAX_FRAMES 20u  // real name unknown
#define LIGHTNING_SOUND_DELAY_PER_FRAME 150  // real name unknown
// the lightning's chances are drawn, and its burst's length counted, once for every 40 ms of the game clock (#4956):
// PC's frame at its 25 fps, where PC draws and counts once a frame
#define LIGHTNING_FRAME_MS 40
// the wind's variations (Update's WindVariation and DyingDown tables). Real name unknown
#define NUM_WIND_VARIATIONS 16  // real name unknown
// TwisterPos: the twisters' positions (unread on PC). Real name unknown: Android has the literal
#define NUM_TWISTERS 3  // real name unknown
// wind above this blows a sand storm's particles (AddRain). Real name unknown
#define WEATHER_SANDSTORM_MIN_WIND 1.01f  // real name unknown
// AddRain: how many calls the streams after rain keep going. Real name unknown
#define WEATHER_STREAM_AFTER_RAIN_TIME 800  // real name unknown
// RenderRainStreaks: a streak further than RAIN_STREAK_MAX_DIST from the camera starts again RAIN_STREAK_AHEAD_DIST
// ahead of it, up to RAIN_STREAK_SCATTER off each way. Real names unknown: Android has the literals
#define RAIN_STREAK_MAX_DIST 8.0f  // real name unknown
#define RAIN_STREAK_AHEAD_DIST 6.0f  // real name unknown
#define RAIN_STREAK_SCATTER 2.5f  // real name unknown
// UpdateInTunnelness: a tunnel's light at its ends is seen from this far, and InTunnelness changes this much per time
// step. Real names unknown
#define TUNNEL_LIGHT_DIST 100.0f  // real name unknown
#define TUNNEL_CHANGE_RATE 0.01f  // real name unknown

class CWeather
{
public:
    static short WeatherRegion;
    static Int16 OldWeatherType;
    static Int16 NewWeatherType;
    static float CloudCoverage;
    static float Foggyness;
    static float ExtraSunnyness;
    static float Rainbow;
    static float InterpolationValue;
    static float InTunnelness;
    static bool bScriptsForceRain;
    static float UnderWaterness;
    static float Wind;
    static float SunGlare;
    static float HeadLightsSpectrum;
    static bool LightningFlash;
    static float Foggyness_SF;
    static CVector WindDir;
    static float Rain;
    static float Sandstorm;
    static float WetRoads;
    static UInt32 LightningDuration;
    static Int16 ForcedWeatherType;
    static Int32 WeatherTypeInList;
    static float WaterDepth;
    static float WindClipped;
    static float Wavyness;
    static float HeatHaze;
    static float HeatHazeFXControl;
    static float WaterFog;
    static float WaterFogFXControl;
    static bool LightningBurst;
    static UInt32 LightningStart;
    static UInt32 WhenToPlayLightningSound;
    static UInt32 LightningFlashLastChange;
    static Int32 LightningStartX;
    static Int32 LightningStartY;
    static Int32 CurrentRainParticleStrength;
    static float Earthquake;
    static Int32 StreamAfterRainTimer;
    static float TrafficLightsBrightness;
private:
    // Android's: PC defines them (c813ec, c8133c) but nothing reads them
    static CVector TwisterPos[NUM_TWISTERS];
    static Int32 TwisterIndex;
    static CAEWeatherAudioEntity m_WeatherAudioEntity;
public:
    static void Init();
    static void Update();
    static void UpdateWeatherRegion(CVector *pCoors);
    static void UpdateInTunnelness();
    static void ForceWeather(Int16 Type);
    static void ForceWeatherNow(Int16 Type);
    static void ReleaseWeather();
    static Int8 *FindWeatherTypesList();
    static void SetWeatherToAppropriateTypeNow();
    static void AddStreamAfterRain();
    static void AddSandStormParticles();
    static void AddRain();
    static void AddHeatHaze();
    static void RenderRainStreaks();
    static bool ForecastWeather(Int32 WeatherType, Int32 HoursAhead);
    static bool IsRaining() { return Rain >= 0.2f; }  // #4452: Android's threshold
};

inline bool IsSandStorm(Int16 WeatherType)
{
    return WeatherType == WEATHER_SANDSTORM_DESERT;
}

// PC tests the types in another order than Android's for IsSunny, IsExtraSunny and IsCloudy (from the inlined copies
// in CWeather::Update and IsCloudy's own copy, 0x72a410)
inline bool IsSunny(Int16 WeatherType)
{
    return WeatherType == WEATHER_SUNNY_LA || WeatherType == WEATHER_SUNNY_SMOG_LA ||
           WeatherType == WEATHER_SUNNY_COUNTRYSIDE || WeatherType == WEATHER_SUNNY_SF ||
           WeatherType == WEATHER_SUNNY_VEGAS || WeatherType == WEATHER_SUNNY_DESERT;
}

// the countryside's test comes third here, sixth in Android's (CClouds::Render)
inline bool IsExtraSunny(Int16 WeatherType)
{
    return WeatherType == WEATHER_EXTRASUNNY_LA || WeatherType == WEATHER_EXTRASUNNY_SMOG_LA ||
           WeatherType == WEATHER_EXTRASUNNY_COUNTRYSIDE || WeatherType == WEATHER_EXTRASUNNY_SF ||
           WeatherType == WEATHER_EXTRASUNNY_VEGAS || WeatherType == WEATHER_EXTRASUNNY_DESERT;
}

inline bool IsCloudy(Int16 WeatherType)
{
    return WeatherType == WEATHER_CLOUDY_LA || WeatherType == WEATHER_CLOUDY_COUNTRYSIDE ||
           WeatherType == WEATHER_CLOUDY_VEGAS || WeatherType == WEATHER_CLOUDY_SF;
}

inline bool IsRainy(Int16 WeatherType)
{
    return WeatherType == WEATHER_RAINY_COUNTRYSIDE || WeatherType == WEATHER_RAINY_SF;
}

// Not in Android's header: weather.cpp's inline copies have it after IsRainy (0x72a460); its name is unknown
inline bool IsFoggy(Int16 WeatherType) // real name unknown: named from what it does, after IsRainy (was sub_72A460)
{
    return WeatherType == WEATHER_FOGGY_SF;
}
