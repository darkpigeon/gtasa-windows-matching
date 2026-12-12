#include <new>
#include "weather.h"
#include "../Audio/AEWeatherAudioEntity.h"

#include <rwcore.h>

#include "PostEffects.h"
#include "Sprite.h"
#include "specialfx.h"
#include "zonecull.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Maths/Maths.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Task/Task.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Vehicle.h"
#include "../Control/replay.h"

// Names ours, not the original's (unconfirmed)
#define WEATHER_LIST_LENGTH 64  // a region's weather list: one entry per game hour, so a cycle of 64 hours
#define NUM_RAIN_STREAKS 32  // Android's has 128

float Windyness[WEATHER_LAST] = {0.0f, 0.25f, 0.0f, 0.2f, 0.7f, 0.25f, 0.0f, 0.7f, 1.0f, 0.0f, 0.2f, 0.0f,
                       0.4f, 0.0f,  0.3f, 0.7f, 1.0f, 0.0f,  0.3f, 1.5f, 0.0f, 0.0f, 0.0f};

// Android's definitions (its 42-84), in the order the original's .bss (c812a8-c81410) needs. Under the precompiled
// header the plain ones come out last defined first (TrafficLightsBrightness at c812a8 to OldWeatherType at c81320),
// then those with a zero initialiser in definition order (Rain at c81324 to Earthquake at c81340: class K, #3296),
// then the header constants and the constructed ones (m_WeatherAudioEntity, WindDir, TwisterPos). Rain and AddRain's
// pPrevRain lead the zero-initialised run, where Android has Rain after InTunnelness and pPrevRain at AddRain
CAEWeatherAudioEntity CWeather::m_WeatherAudioEntity;
Int16 CWeather::OldWeatherType;
Int16 CWeather::NewWeatherType;
Int16 CWeather::ForcedWeatherType;
short CWeather::WeatherRegion;
Int32 CWeather::WeatherTypeInList;
float CWeather::InterpolationValue;
float CWeather::WetRoads;
float CWeather::CloudCoverage;
float CWeather::Foggyness;
float CWeather::Foggyness_SF;
float CWeather::ExtraSunnyness;
float CWeather::Rain = 0.0f;
static bool32 pPrevRain = FALSE;
float CWeather::UnderWaterness = 0.0f;
float CWeather::WaterDepth = 0.0f;
float CWeather::InTunnelness = 0.0f;
float CWeather::Sandstorm;
float CWeather::Wind;
CVector CWeather::WindDir;
float CWeather::WindClipped;
float CWeather::Wavyness;
float CWeather::Rainbow;
float CWeather::SunGlare;
float CWeather::HeatHaze;
float CWeather::HeatHazeFXControl;
float CWeather::WaterFog;
float CWeather::WaterFogFXControl = 0.0f;
float CWeather::HeadLightsSpectrum;
bool CWeather::LightningBurst;
bool CWeather::LightningFlash;
UInt32 CWeather::LightningStart;
UInt32 CWeather::LightningDuration;
UInt32 CWeather::WhenToPlayLightningSound;
UInt32 CWeather::LightningFlashLastChange;
Int32 CWeather::LightningStartX;
Int32 CWeather::LightningStartY;
Int32 CWeather::CurrentRainParticleStrength;
// unread on PC, but the original has them: TwisterIndex at c8133c, TwisterPos at c813ec (libGTASA's weather.cpp:79-80)
CVector CWeather::TwisterPos[NUM_TWISTERS];
Int32 CWeather::TwisterIndex = 0;
float CWeather::Earthquake = 0.0f;
Int32 CWeather::StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
bool CWeather::bScriptsForceRain;
float CWeather::TrafficLightsBrightness;

// Each region's weather (WEATHER_* types) for each hour of the cycle

Int8 WeatherTypesListDefault[WEATHER_LIST_LENGTH] = 
{
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_CLOUDY_COUNTRYSIDE, 
    WEATHER_FOGGY_SF,  
    WEATHER_FOGGY_SF,  
    WEATHER_CLOUDY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE,
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE,
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_CLOUDY_COUNTRYSIDE, 
    WEATHER_FOGGY_SF,  
    WEATHER_FOGGY_SF,  
    WEATHER_CLOUDY_COUNTRYSIDE,
    WEATHER_RAINY_COUNTRYSIDE, 
    WEATHER_RAINY_COUNTRYSIDE, 
    WEATHER_RAINY_COUNTRYSIDE, 
    WEATHER_RAINY_COUNTRYSIDE, 
    WEATHER_CLOUDY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_SUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_COUNTRYSIDE,
};

Int8 WeatherTypesListLA[WEATHER_LIST_LENGTH] = 
{
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_SUNNY_SMOG_LA,  
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_CLOUDY_LA, 
    WEATHER_CLOUDY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA,
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_SUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_RAINY_COUNTRYSIDE, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_CLOUDY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_SUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA, 
    WEATHER_EXTRASUNNY_SMOG_LA,
};

Int8 WeatherTypesListSF[WEATHER_LIST_LENGTH] = 
{
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_FOGGY_SF, 
    WEATHER_FOGGY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_RAINY_SF, 
    WEATHER_RAINY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_FOGGY_SF, 
    WEATHER_FOGGY_SF,
    WEATHER_CLOUDY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF,
    WEATHER_CLOUDY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_RAINY_SF, 
    WEATHER_RAINY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_FOGGY_SF, 
    WEATHER_FOGGY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_SUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_CLOUDY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_EXTRASUNNY_SF, 
    WEATHER_SUNNY_SF,
};

Int8 WeatherTypesListVegas[WEATHER_LIST_LENGTH] = 
{
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS,
    WEATHER_SUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS,
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_EXTRASUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS, 
    WEATHER_CLOUDY_VEGAS,
    WEATHER_CLOUDY_VEGAS,
    WEATHER_SUNNY_VEGAS, 
    WEATHER_CLOUDY_VEGAS,
    WEATHER_SUNNY_VEGAS, 
    WEATHER_SUNNY_VEGAS,
};

Int8 WeatherTypesListDesert[WEATHER_LIST_LENGTH] = 
{
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_SUNNY_DESERT,
    WEATHER_SUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_SUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT, 
    WEATHER_EXTRASUNNY_DESERT,
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_SANDSTORM_DESERT, 
    WEATHER_EXTRASUNNY_DESERT,
};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's weather.cpp has 94 of their 94 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: random chances out of 256 or 65536 (lightning's 24 and 200), the lightning's
// pad shake, the hours the sun glare shows, the water fog's 95 percent, and the wind variation's 1024 and 256 ms steps
// and table offsets

void CWeather::Init()
{
    NewWeatherType = WEATHER_EXTRASUNNY_LA;
    OldWeatherType = WEATHER_EXTRASUNNY_LA;
    WeatherRegion = WEATHERREGION_DEFAULT;
    InterpolationValue = 0.0f;
    WeatherTypeInList = WEATHER_EXTRASUNNY_LA;
    ForcedWeatherType = -1;  // none: the region's list decides
    WhenToPlayLightningSound = 0;

    bScriptsForceRain = false;
    Rain = 0.0f;
    Sandstorm = 0.0f;
    CurrentRainParticleStrength = 0;
    InTunnelness = 0.0f;

    LightningStartX = 0;
    LightningStartY = 0;
    StreamAfterRainTimer = 0;
}

void CWeather::Update()
{
    float NewInterpolationValue;
    float DesiredRain, DesiredSandstorm, NewWindyness, OldWindyness;

    if (!(CTimer::m_FrameCounter & WEATHER_REGION_FRAME_MASK))
        UpdateWeatherRegion(NULL);

    // PC only: a replay doesn't move the weather on
    if (CReplay::Mode != REPLAY_MODE_PLAYBACK)
    {
        NewInterpolationValue = (CClock::GetGameClockMinutes() + CClock::GetGameClockSeconds() / 60.0f) / 60.0f;

        if (NewInterpolationValue < InterpolationValue)
        {
            UpdateWeatherRegion(NULL);

            OldWeatherType = NewWeatherType;

            if (ForcedWeatherType < 0)
            {
                if (TheCamera.GetPosition().z < WORLD_INTERIOR_MIN_Z)
                {
                    WeatherTypeInList = (WeatherTypeInList + 1) % WEATHER_LIST_LENGTH;

                    Int8 *pWeatherList = FindWeatherTypesList();
                    NewWeatherType = pWeatherList[WeatherTypeInList];
                }
            }
            else
            {
                NewWeatherType = ForcedWeatherType;
            }
        }

        InterpolationValue = NewInterpolationValue;
    }

    if (IsRainy(NewWeatherType) && IsRainy(OldWeatherType) && !CCullZones::CamNoRain() &&
        !(CCullZones::PlayerNoRain()) && UnderWaterness <= 0.0f && CGame::currArea == AREA_MAIN_MAP)
    {
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC draws a burst's start
        // (200 in 65536) and end (24 in 256) once a frame and counts its length in frames, so in a storm lightning
        // came 9 times a minute at 25 fps and 107 at 300, each burst a few frames, with 31 thunders a minute. Here
        // they're drawn on a frame that starts a new 40 ms of the game clock (PC's 25 fps frame) and the length is
        // counted in those, so at 25 fps, where every frame starts one, nothing changes
        if (CTimer::IsNewStep(LIGHTNING_FRAME_MS))
        {
            if (LightningBurst)
            {
                if ((CGeneral::GetRandomNumber() & 255) < 24)
                {
                    LightningBurst = false;
                    LightningDuration = MIN(LIGHTNING_MAX_FRAMES,
                                            CTimer::GetTimeInMilliseconds() / LIGHTNING_FRAME_MS - LightningStart);
                    WhenToPlayLightningSound =
                        CTimer::GetTimeInMilliseconds() +
                        (LIGHTNING_MAX_FRAMES - LightningDuration) * LIGHTNING_SOUND_DELAY_PER_FRAME;
                    LightningFlash = false;
                }
                else
                {
                    if (CTimer::GetTimeInMilliseconds() - LightningFlashLastChange > LIGHTNING_FLASH_CHANGE_TIME)
                    {
                        bool OldLightingFlash = LightningFlash;
                        LightningFlash = CGeneral::GetRandomNumber() & 1;
                        if (OldLightingFlash != LightningFlash)
                            LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
                    }
                }
            }
            else
            {
                if ((CGeneral::GetRandomNumber() & 0xffff) < 200)
                {
                    LightningBurst = true;
                    LightningStart = CTimer::GetTimeInMilliseconds() / LIGHTNING_FRAME_MS;
                    LightningFlash = true;
                    LightningFlashLastChange = CTimer::GetTimeInMilliseconds();
                }
                else
                {
                    LightningFlash = false;
                }
            }
        }
    }
    else
    {
        LightningBurst = LightningFlash = false;
    }

    // PC: `GetTimeInMilliseconds() > WhenToPlayLightningSound`, so thunder due when the clock wrapped at 2^32 ms
    // (49.7 days) didn't come until the next lightning (#4427, wrapA): the signed difference
    if (WhenToPlayLightningSound != 0 && CTimer::HasPassed(WhenToPlayLightningSound))
    {
        m_WeatherAudioEntity.AddAudioEvent(AUDIO_EVENT_THUNDER);

        CPad::GetPad(0)->StartShake(40 * LightningDuration + 100, 2 * LightningDuration + 80, 0);

        WhenToPlayLightningSound = 0;
    }

    if (IsRainy(OldWeatherType))
    {
        if (IsRainy(NewWeatherType))
            WetRoads = 1.0f;
        else
            WetRoads = 1.0f - InterpolationValue;
    }
    else
    {
        if (IsRainy(NewWeatherType))
            WetRoads = InterpolationValue;
        else
            WetRoads = 0.0f;
    }

    DesiredRain = 0.0f;
    if (IsRainy(NewWeatherType))
        DesiredRain = InterpolationValue;
    if (IsRainy(OldWeatherType))
        DesiredRain += 1.0f - InterpolationValue;

    DesiredRain *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxRainChange = CTimer::GetTimeStep() * WEATHER_RAIN_CHANGE_RATE;
    float Diff = DesiredRain - Rain;
    if (CMaths::Abs(Diff) < MaxRainChange)
        Rain = DesiredRain;
    else if (Diff > 0.0f)
        Rain += MaxRainChange;
    else
        Rain -= MaxRainChange;

    DesiredSandstorm = 0.0f;
    if (NewWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm = InterpolationValue;
    if (OldWeatherType == WEATHER_SANDSTORM_DESERT)
        DesiredSandstorm += 1.0f - InterpolationValue;

    DesiredSandstorm *= 0.7f + 0.1f * ((CTimer::GetTimeInMilliseconds() >> 13) & 3);

    float MaxSandstormChange = CTimer::GetTimeStep() * WEATHER_RAIN_CHANGE_RATE;
    Diff = DesiredSandstorm - Sandstorm;
    if (CMaths::Abs(Diff) < MaxSandstormChange)
        Sandstorm = DesiredSandstorm;
    else if (Diff > 0.0f)
        Sandstorm += MaxSandstormChange;
    else
        Sandstorm -= MaxSandstormChange;

    if (IsSunny(OldWeatherType) || IsExtraSunny(OldWeatherType))
        CloudCoverage = 0.0f;
    else
        CloudCoverage = 1.0f - InterpolationValue;
    if (!IsSunny(NewWeatherType) && !IsExtraSunny(NewWeatherType))
        CloudCoverage += InterpolationValue;

    if (OldWeatherType == WEATHER_FOGGY_SF || OldWeatherType == WEATHER_SANDSTORM_DESERT)
        Foggyness = 1.0f - InterpolationValue;
    else
        Foggyness = 0.0f;
    if (NewWeatherType == WEATHER_FOGGY_SF || NewWeatherType == WEATHER_SANDSTORM_DESERT)
        Foggyness += InterpolationValue;

    // PC writes the 0.0f arm first, as for CloudCoverage above (Android tests it the other way round): cl keeps an
    // if/else's arms in source order, and the original falls into the 0.0f store
    if (!IsFoggy(OldWeatherType))
        Foggyness_SF = 0.0f;
    else
        Foggyness_SF = 1.0f - InterpolationValue;
    if (IsFoggy(NewWeatherType))
        Foggyness_SF += InterpolationValue;

    // the 0.0f arm first again, as Foggyness_SF's
    if (!IsExtraSunny(OldWeatherType))
        ExtraSunnyness = 0.0f;
    else
        ExtraSunnyness = 1.0f - InterpolationValue;
    if (IsExtraSunny(NewWeatherType))
        ExtraSunnyness += InterpolationValue;

    if (IsCloudy(OldWeatherType) && IsSunny(NewWeatherType) && InterpolationValue < 0.5f &&
        CClock::GetGameClockHours() > 6 && CClock::GetGameClockHours() < 21)
        Rainbow = 1.0f - ABS(InterpolationValue - 0.25f) * 4.0f;
    else
        Rainbow = 0.0f;

    if (IsExtraSunny(OldWeatherType) || IsSunny(OldWeatherType))
        SunGlare = 1.0f - InterpolationValue;
    else
        SunGlare = 0.0f;
    if (IsExtraSunny(NewWeatherType) || IsSunny(NewWeatherType))
        SunGlare += InterpolationValue;

    if (SunGlare > 0.0f)
    {
        float SunHeight = CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].z;
        SunGlare *= MIN(1.0f, SunHeight * 7.0f);
        SunGlare = MIN(1.0f, MAX(0.0f, SunGlare));

        if (!CSpecialFX::bSnapShotActive)
            SunGlare *= 1.0f - (CGeneral::GetRandomNumber() & 31) * 0.007f;
    }

    Int32 hhw01 = WEATHER_SUNNY_DESERT;
    Int32 hhw02 = WEATHER_EXTRASUNNY_DESERT;
    Int32 hhw03 = WEATHER_EXTRASUNNY_VEGAS;
    Int32 hhw04 = WEATHER_EXTRASUNNY_LA;

    if (OldWeatherType == hhw01 || OldWeatherType == hhw02 || OldWeatherType == hhw03 || OldWeatherType == hhw04)
        HeatHaze = 1.0f - InterpolationValue;
    else
        HeatHaze = 0.0f;
    if (NewWeatherType == hhw01 || NewWeatherType == hhw02 || NewWeatherType == hhw03 || NewWeatherType == hhw04)
        HeatHaze += InterpolationValue;

    if (HeatHaze > 0.0f)
    {
        Int32 hStart = CPostEffects::m_HeatHazeFXHourOfDayStart;
        Int32 hEnd = CPostEffects::m_HeatHazeFXHourOfDayEnd;

        Int32 hCurrent = CClock::ms_nGameClockHours;
        Int32 mCurrent = CClock::ms_nGameClockMinutes;
        static Int32 mLast = -1;

        static float fHeatHaze;

        bool bMinuteUpdate = false;
        if (mCurrent != mLast)
            bMinuteUpdate = true;

        HeatHazeFXControl = 0.0f;

        bool bFadeIn = false;
        bool bFadeOut = false;
        float fFadeSpeed = CPostEffects::m_fHeatHazeFXFadeSpeed;

        if (hCurrent >= hStart && hCurrent < hEnd)
            bFadeIn = true;
        if (hCurrent >= hEnd)
            bFadeOut = true;

        if (CGame::currArea != AREA_MAIN_MAP || FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP ||
            CCullZones::CamNoRain() || CCullZones::PlayerNoRain())
        {
            bFadeIn = false;
            bFadeOut = true;
            fFadeSpeed = CPostEffects::m_fHeatHazeFXInsideBuildingFadeSpeed;
        }

        if (bFadeIn)
        {
            if (bMinuteUpdate)
                fHeatHaze += fFadeSpeed;
            if (fHeatHaze > 1.0f)
                fHeatHaze = 1.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        if (bFadeOut)
        {
            if (bMinuteUpdate)
                fHeatHaze -= fFadeSpeed;
            if (fHeatHaze < 0.0f)
                fHeatHaze = 0.0f;

            HeatHazeFXControl = fHeatHaze;
        }

        HeatHazeFXControl *= HeatHaze;

        mLast = mCurrent;
    }

    static bool bMaximumWaterFogIntensityReached;
    static float fWaterFogProcessed;
    float fWaterFogCurrent = CTimeCycle::GetWaterFogIntensityPercent() / 100.0f;

    if (CTimeCycle::GetWaterFogIntensityPercent() == 0)
        fWaterFogProcessed = 0.0f;
    if (CTimeCycle::GetWaterFogIntensityPercent() >= 95)
        bMaximumWaterFogIntensityReached = true;

    if (!bMaximumWaterFogIntensityReached)
    {
        if (fWaterFogCurrent > fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
    }
    else
    {
        if (fWaterFogCurrent < fWaterFogProcessed)
            fWaterFogProcessed = fWaterFogCurrent;
        if (fWaterFogProcessed <= 0.0f)
            bMaximumWaterFogIntensityReached = false;
    }

    WaterFogFXControl = fWaterFogProcessed * 1.4f;

    if (WaterFogFXControl < 0.0f)
        WaterFogFXControl = 0.0f;
    if (WaterFogFXControl > 1.0f)
        WaterFogFXControl = 1.0f;

    OldWindyness = Windyness[OldWeatherType];
    NewWindyness = Windyness[NewWeatherType];
    Wind = (1.0f - InterpolationValue) * OldWindyness + InterpolationValue * NewWindyness;

    WindClipped = MIN(1.0f, Wind);

    static float WindVariation[NUM_WIND_VARIATIONS] = {0.5f,  -0.3f, 0.8f, 0.0f, -0.4f, -0.8f, 0.3f, -0.1f,
                                      -0.9f, -0.5f, 0.7f, 0.7f, 0.3f,  0.7f,  0.0f, -0.5f};
    static float DyingDown[NUM_WIND_VARIATIONS] = {1.0f, 0.5f, 1.0f, 0.2f, 0.4f, 1.0f, 1.0f, 1.0f,
                                  1.0f, 0.8f, 0.0f, 1.0f, 1.0f, 0.7f, 1.0f, 1.0f};

    WindDir.x = WindClipped * 0.7f;
    WindDir.y = WindClipped * 0.7f;
    WindDir.z = 0.0f;

    // Accepted as the original's: RV, PC's own code excludes mobile's form
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3324).
    // libGTASA's DWARF declares VarIndex Int32 (line 794); the original reduces `(VarIndex + n) % NUM_WIND_VARIATIONS` with a plain
    // `and 0xf`, an unsigned remainder, where an Int32 gives cl's signed one (`and 0x8000000f; jns; dec; or -16; inc`,
    // the form this function uses for its signed `% 64` earlier) and is 793 bytes off
    UInt32 VarIndex;
    float VarInterp, Erratic;

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 10) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 1023) / 1024.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir.x += WindClipped * 0.4f *
                 (WindVariation[VarIndex] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.y += WindClipped * 0.4f *
                 (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
    WindDir.z += WindClipped * 0.2f *
                 (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                  WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);

    Erratic = (WindClipped - 0.5f) * 0.4f;
    if (Erratic > 0.0f)
    {
        VarIndex = (CTimer::GetTimeInMilliseconds() >> 8) % NUM_WIND_VARIATIONS;
        VarInterp = (CTimer::GetTimeInMilliseconds() & 255) / 256.0f;
        WindDir.x += Erratic * (WindVariation[VarIndex] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.y += Erratic * (WindVariation[(VarIndex + 3) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 4) % NUM_WIND_VARIATIONS] * VarInterp);
        WindDir.z += Erratic * (WindVariation[(VarIndex + 6) % NUM_WIND_VARIATIONS] * (1.0f - VarInterp) +
                                WindVariation[(VarIndex + 7) % NUM_WIND_VARIATIONS] * VarInterp);
    }

    VarIndex = (CTimer::GetTimeInMilliseconds() >> 11) % NUM_WIND_VARIATIONS;
    VarInterp = (CTimer::GetTimeInMilliseconds() & 2047) / 2048.0f;
    VarInterp = 0.5f - 0.5f * CMaths::Cos(VarInterp * PI);
    WindDir *= DyingDown[VarIndex] * (1.0f - VarInterp) + DyingDown[(VarIndex + 1) % NUM_WIND_VARIATIONS] * VarInterp;

    Wavyness = MIN(1.0f, WindClipped + 0.3f);

    Rain = MIN(Rain, 1.0f - UnderWaterness);

    if (CClock::GetGameClockHours() > 20)
        TrafficLightsBrightness = 1.0f;
    else if (CClock::GetGameClockHours() > 19)
        TrafficLightsBrightness = CClock::GetGameClockMinutes() / 60.0f;
    else if (CClock::GetGameClockHours() > 6)
        TrafficLightsBrightness = 0.0f;
    else if (CClock::GetGameClockHours() > 5)
        TrafficLightsBrightness = 1.0f - CClock::GetGameClockMinutes() / 60.0f;
    else
        TrafficLightsBrightness = 1.0f;

    HeadLightsSpectrum = MIN(1.0f, MAX(Foggyness, Rain));

    TrafficLightsBrightness = MAX(TrafficLightsBrightness, WetRoads);
    TrafficLightsBrightness = MAX(TrafficLightsBrightness, Foggyness);
    TrafficLightsBrightness = MAX(TrafficLightsBrightness, Rain);

    AddRain();

    // (rvs) libGTASA's bPlayerInAir (DWARF 856) is set when the player is climbing, as PC's code has it: under r15c
    // this text gives libGTASA's instructions (the cbz at 858:2, the `&&` leading the second line at the if's column;
    // the select at 858:82, one column left of ours, `)==`) and its location list (const 0 for 0x34 bytes from the
    // first call, then const 1). Was an RV note (aud7; maintainer 2026-11-20, #3296) that took the select's register
    // for the local, so read the local as its negation
    bool bPlayerInAir = false;
    if (FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest()
    && FindPlayerPed()->GetPedIntelligence()->GetTaskActiveSimplest()->GetTaskType() == CTaskTypes::TASK_SIMPLE_CLIMB)
        bPlayerInAir = true;

    if ((IsSunny(NewWeatherType) || IsExtraSunny(NewWeatherType)) && CGame::currArea == AREA_MAIN_MAP &&
        !CCutsceneMgr::IsCutsceneRunning())
    {
        if (EVERY_N_FRAMES(8) && bPlayerInAir)
            FindPlayerPed();
    }

    AddHeatHaze();

    UpdateInTunnelness();

    m_WeatherAudioEntity.Service();
}

void CWeather::UpdateWeatherRegion(CVector *pCoors)
{
    CVector Coors = TheCamera.GetPosition();
    if (pCoors)
        Coors = *pCoors;

    // each region's box in world coordinates, tested in this order, as Android writes them
    if (Coors.x > 1000.0f && Coors.y > 910.0f)
        WeatherRegion = WEATHERREGION_VEGAS;
    else if (Coors.x > -850.0f && Coors.x < 1000.0f && Coors.y > 1280.0f)
        WeatherRegion = WEATHERREGION_DESERT;
    else if (Coors.x < -1430.0f && Coors.y > -580.0f && Coors.y < 1430.0f)
        WeatherRegion = WEATHERREGION_SF;
    else if (Coors.x > 250.0f && Coors.x < 3000.0f && Coors.y > -3000.0f && Coors.y < -850.0f)
        WeatherRegion = WEATHERREGION_LA;
    else
        WeatherRegion = WEATHERREGION_DEFAULT;
}

void CWeather::ForceWeather(Int16 Type)
{
    ForcedWeatherType = Type;
}

void CWeather::ForceWeatherNow(Int16 Type)
{
    ForcedWeatherType = Type;
    NewWeatherType = OldWeatherType = Type;
}

void CWeather::SetWeatherToAppropriateTypeNow()
{
    Int8 *pWeatherList;

    CVector Coors = FindPlayerCoors();
    UpdateWeatherRegion(&Coors);

    pWeatherList = FindWeatherTypesList();

    ForcedWeatherType = -1;
    NewWeatherType = OldWeatherType = pWeatherList[0];
}

void CWeather::ReleaseWeather()
{
    ForcedWeatherType = -1;
}

Int8 *CWeather::FindWeatherTypesList()
{
    switch (WeatherRegion)
    {
    case WEATHERREGION_LA:
        return WeatherTypesListLA;
    case WEATHERREGION_SF:
        return WeatherTypesListSF;
    case WEATHERREGION_VEGAS:
        return WeatherTypesListVegas;
    case WEATHERREGION_DESERT:
        return WeatherTypesListDesert;
    // the jump table has an entry for the default region as well as the default label
    case WEATHERREGION_DEFAULT:
        return WeatherTypesListDefault;
    default:
        return WeatherTypesListDefault;
    }
}

void CWeather::AddStreamAfterRain()
{
}

void CWeather::AddSandStormParticles()
{
    FxPrtMult_c fxMults(0.67f, 0.65f, 0.55f, 0.25f, 1.0f, 0.0f, 0.2f);
    CVector RoughPos, Pos;

    RoughPos = TheCamera.GetPosition();
    RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
    RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

    // Accepted as the original's, one of equal forms: class T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2933).
    // The bare braces give vel libGTASA's block scope (DWARF 1110); there the block is the arm of a mobile settings
    // test (row 1102, the Pos statements two tabs in) that PC doesn't have. The alternative, vel at function level,
    // gives the same bytes.
    {
        Pos = RoughPos;
        Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
        Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

        CVector vel;
        vel = WindDir * 25.0f;

        g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                       FX_LIGHT_MULT_LIMIT, 0);
    }
}

// AddRain's particle block a time step (#4799): once a frame at PC's 25 fps, a frame being 2.0 of time step
#define RAIN_FRAMES_PER_TIME_STEP 0.5f

void CWeather::AddRain()
{
    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f ||
        CGame::currArea != AREA_MAIN_MAP || (FindPlayerPed() && FindPlayerPed()->GetAreaCode() != AREA_MAIN_MAP))
        return;

    if (TheCamera.GetPosition().z > WEATHER_NO_RAIN_HEIGHT)
        return;

    if (TheCamera.GetLookingLRBFirstPerson())
    {
        CVehicle *vehicle = FindPlayerVehicle();
        if (vehicle && vehicle->CarHasRoof())
            return;
    }

    if (Rain > 0.0f)
    {
        StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
        pPrevRain = true;
    }
    else if (pPrevRain)
    {
        if (StreamAfterRainTimer > 0)
        {
            StreamAfterRainTimer--;
        }
        else
        {
            StreamAfterRainTimer = WEATHER_STREAM_AFTER_RAIN_TIME;
            pPrevRain = false;
        }
    }

    if (Wind > WEATHER_SANDSTORM_MIN_WIND && !CCullZones::CamNoRain() && !CCullZones::PlayerNoRain() &&
        UnderWaterness <= 0.0f)
        AddSandStormParticles();

    static float rainAlpha;

    // A fix of PC's own frame-rate dependence (#4799, GTA_FIXES: docs/decompiling.md): PC runs the block below once a
    // frame, adding one prt_sand2 haze sprite (5 s life) and Rain * 5 drops of 15 + Rain * 2 prt_splash particles
    // (3.5 s life) each time, and the particles age by the time step, so the number alive, and the haze, go with the
    // frame rate (90 fps is far hazier than 30). Here it runs RAIN_FRAMES_PER_TIME_STEP times a time step: once a
    // frame at PC's default frame limiter's 25 fps (a frame of 2.0 of time step), so the default look is PC's, the
    // fraction carried to the next frame: 0, 1 or more times a frame. The streaks (RenderRainStreaks, a fixed number
    // drawn each frame) are left as they are
    static float rainFramesDue;
    rainFramesDue += RAIN_FRAMES_PER_TIME_STEP * CTimer::GetTimeStep();
    int32 rainFrames = (int32)rainFramesDue;
    rainFramesDue -= rainFrames;
    for (; rainFrames > 0; rainFrames--)
    if (Rain > 0.1f || rainAlpha != 0.0f)
    {
        // RV: libGTASA declares unused CRGBA dummyCol (DWARF line 1208); declared, it calls PC's out-of-line
        // CRGBA::CRGBA(r, g, b, a) (7170c0), and PC's code here makes no such call, so PC's source didn't have it
        const int32 NumOfRainDrop = Rain * 5.0f;
        const float range = MAX(40.0f, Rain * 10.0f);
        const int32 Splash_Num = 15 + (int32)(CWeather::Rain * 2.0f);
        Int32 i, j;
        Int16 Random;
        float Distance, Angle;
        CVector Pos, Speed, SplashPos;
        CColPoint TestColPoint;
        CEntity *TestEntity;

        for (i = 0; i < NumOfRainDrop; i++)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.25f, 0.02f, 0.0f, 0.03f);
            RwV3d zeroVec = {0.0f, 0.0f, 0.0f};

            Distance = CGeneral::GetRandomNumberInRange(0.0f, range * 0.5f);

            Random = CGeneral::GetRandomNumber();
            if (Random & 1)
                Angle = (CGeneral::GetRandomNumber() & 255) * (6.28f / 256.0f);
            else
                Angle = ((Random & 255) - 128) * 0.00625f + TheCamera.Orientation;

            Pos.x = TheCamera.GetPosition().x + Distance * CMaths::Sin(Angle);
            Pos.y = TheCamera.GetPosition().y + Distance * CMaths::Cos(Angle);
            Pos.z = 0.0f;

            if (CWorld::ProcessVerticalLine(Pos + CVector(0.0f, 0.0f, 40.0f), -40.0f, TestColPoint, TestEntity, true,
                                            false, false, false, true, false, NULL))
            {
                Pos.z = TestColPoint.GetPosition().z + 0.1f;

                for (j = 0; j < Splash_Num; j++)
                {
                    SplashPos = Pos;
                    SplashPos.x += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                    SplashPos.y += CGeneral::GetRandomNumberInRange(-15.0f, 15.0f);
                    // Two arms that compile the same: the `test al, 1` left with no jump is a branch the cross-jumper
                    // removed after register allocation (`merge hoisted` of the two calls, then `merge sunk` of the jump),
                    // so the original tested the bit too; Android keeps only the bare GetRandomNumber() call
                    if (CGeneral::GetRandomNumber() & 1)
                        g_fx.m_fxSysSplash->AddParticle(&SplashPos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT,
                                                        FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                    else
                        g_fx.m_fxSysSplash->AddParticle(&SplashPos, &zeroVec, 0.0f, &fxMults, FX_NO_ZROT,
                                                        FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                }
            }
        }

        {
            if (rainAlpha < Rain * 0.2f)
                rainAlpha += 0.0025f;
            if (rainAlpha > Rain * 0.2f)
                rainAlpha -= 0.0025f;
            rainAlpha = MAX(0.0f, rainAlpha);

            static float rainAlphaMult = 1.0f;
            rainAlpha = MIN(1.0f, rainAlpha * rainAlphaMult);

            FxPrtMult_c fxMults(0.9f, 0.9f, 1.0f, rainAlpha, 1.0f, 0.0f, 0.2f);

            CVector vel;
            CVector RoughPos;
            RoughPos = TheCamera.GetPosition();
            RoughPos.x += TheCamera.GetMatrix().GetForward().x * 10.0f;
            RoughPos.y += TheCamera.GetMatrix().GetForward().y * 10.0f;

            Pos = RoughPos;
            Pos.x += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
            Pos.y += CGeneral::GetRandomNumberInRange(-20.0f, 20.0f);
            Pos.z += CGeneral::GetRandomNumberInRange(-2.0f, 5.0f);

            vel = WindDir * 15.0f;

            g_fx.m_fxSysSand2->AddParticle(&Pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                           FX_LIGHT_MULT_LIMIT, 0);
        }
    }
}

void CWeather::RenderRainStreaks()
{
    Int32 RainStrength = Rain * 110.0f;

    if (CTimer::m_CodePause)
        return;

    RainStrength = (64.0f - CTimeCycle::m_FogReduction) / 64.0f * RainStrength;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC steps the streaks once a
    // frame: the strength 1 toward its target, and each streak down by a random 0.01-0.1 m (to a whole metre, the
    // coordinates being integers) and its alpha by 2-5. So the faster the frame rate, the faster the streaks fell and
    // the sooner they were gone: a streak lived 132 ms at 25 fps, 56 at 60, 24 at 140, 11 at 300 and 2 uncapped,
    // falling 25 m/s at 25 fps and 300 at 300. Here the steps are taken RAIN_FRAMES_PER_TIME_STEP times a time step
    // (as AddRain's particles are): once a frame at PC's 25 fps, the fraction carried to the next frame, so 0, 1 or
    // more times a frame. The streaks are still drawn every frame. At 25 fps nothing changes
    static float rainStreakFramesDue;
    rainStreakFramesDue += RAIN_FRAMES_PER_TIME_STEP * CTimer::GetTimeStep();
    Int32 rainStreakFrames = (Int32)rainStreakFramesDue;
    rainStreakFramesDue -= rainStreakFrames;
    if (CurrentRainParticleStrength < RainStrength)
        CurrentRainParticleStrength = MIN(CurrentRainParticleStrength + rainStreakFrames, RainStrength);
    if (CurrentRainParticleStrength > RainStrength)
        CurrentRainParticleStrength = MAX(CurrentRainParticleStrength - rainStreakFrames, RainStrength);
    CurrentRainParticleStrength = MAX(0, CurrentRainParticleStrength);
    if (CurrentRainParticleStrength == 0)
        return;

    if (CCullZones::CamNoRain() || CCullZones::PlayerNoRain() || UnderWaterness > 0.0f ||
        CGame::currArea != AREA_MAIN_MAP || TheCamera.GetPosition().z > WEATHER_NO_RAIN_HEIGHT)
        return;

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;

    static RwInt32 *yCoor = NULL;
    static RwInt32 *xCoor = NULL;
    static RwInt32 *zCoor = NULL;
    static RwUInt8 *rainAlpha = NULL;
    int32 i;

    if (xCoor == NULL)
    {
        yCoor = new RwInt32[NUM_RAIN_STREAKS];
        xCoor = new RwInt32[NUM_RAIN_STREAKS];
        zCoor = new RwInt32[NUM_RAIN_STREAKS];
        rainAlpha = new RwUInt8[NUM_RAIN_STREAKS];

        for (i = 0; i < NUM_RAIN_STREAKS; i++)
        {
            yCoor[i] = 0;
            xCoor[i] = 0;
            zCoor[i] = 0;
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }
    }

    float x, z, y;
    float ySize;

    CVector vec;

    for (i = 0; i < NUM_RAIN_STREAKS; i++)
    {
        vec.x = xCoor[i] - TheCamera.GetPosition().x;
        vec.y = yCoor[i] - TheCamera.GetPosition().y;
        vec.z = zCoor[i] - TheCamera.GetPosition().z;
        if (rainAlpha[i] <= 0 || zCoor[i] <= 0.0f || vec.Magnitude() > RAIN_STREAK_MAX_DIST)
        {
            xCoor[i] = TheCamera.GetPosition().x + TheCamera.GetMatrix().GetForward().x * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            yCoor[i] = TheCamera.GetPosition().y + TheCamera.GetMatrix().GetForward().y * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            zCoor[i] = TheCamera.GetPosition().z + TheCamera.GetMatrix().GetForward().z * RAIN_STREAK_AHEAD_DIST +
                       CGeneral::GetRandomNumberInRange(-RAIN_STREAK_SCATTER, RAIN_STREAK_SCATTER);
            rainAlpha[i] = CurrentRainParticleStrength * 0.6f;
        }

        if (i & 1)
        {
            x = xCoor[i] - Wind * WindDir.x * 0.1f;
            y = yCoor[i] - Wind * WindDir.y * 0.1f;
            z = zCoor[i] - Wind * WindDir.z * 0.1f;
        }
        else
        {
            x = xCoor[i] - Wind * WindDir.x * Rain * 0.1f;
            y = yCoor[i] - Wind * WindDir.y * Rain * 0.1f;
            z = zCoor[i] - Wind * WindDir.z * Rain * 0.1f;
        }

        ySize = CGeneral::GetRandomNumberInRange(0.1f, 0.5f);

        TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
        TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 1;

        CVector ShiftRandom;
        float fDropRandom = 0.2f;  // unused (libGTASA's DWARF declares it, its location list 0.2f from here on)
        ShiftRandom.x = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.y = CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
        ShiftRandom.z = CGeneral::GetRandomNumberInRange(-0.1f, 0.1f);

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored], 210, 210, 230, rainAlpha[i]);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], ShiftRandom.x + xCoor[i],
                           ShiftRandom.y + yCoor[i], ShiftRandom.z + zCoor[i]);
        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], 210, 210, 230, rainAlpha[i] / 2);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], x + ShiftRandom.x, y + ShiftRandom.y,
                           z + ySize + ShiftRandom.z);

        TempBufferVerticesStored += 2;
        TempBufferIndicesStored += 2;

        // the streak's fall and fade, RAIN_FRAMES_PER_TIME_STEP times a time step (above)
        for (Int32 step = 0; step < rainStreakFrames; step++)
        {
            zCoor[i] -= CGeneral::GetRandomNumberInRange(0.01f, 0.1f);

            int32 alphaSub = CGeneral::GetRandomNumberInRange(2, 5);
            if (rainAlpha[i] <= alphaSub)
                rainAlpha[i] = 0;
            else
                rainAlpha[i] -= alphaSub;
        }
    }

    if (TempBufferIndicesStored)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEFOGTYPE, (void *)rwFOGTYPELINEAR);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXXYZ))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }

        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    }

    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void CWeather::AddHeatHaze()
{
}

bool CWeather::ForecastWeather(Int32 WeatherType, Int32 HoursAhead)
{
    for (Int32 C = 0; C <= HoursAhead; C++)
    {
        Int32 Index = (WeatherTypeInList + C) % WEATHER_LIST_LENGTH;
        Int8 *pWeatherList = FindWeatherTypesList();
        Int32 PredictedWeatherType = pWeatherList[Index];
        if (PredictedWeatherType == WeatherType)
            return true;
    }

    return false;
}

void CWeather::UpdateInTunnelness()
{
    float RequestedInTunnelness = 0.0f;

    if (CCullZones::CurrentFlags_Camera & ATTRZONE_INTUNNELNESS)
    {
        RequestedInTunnelness = 1.0f;
        float DistFromTheLight = TUNNEL_LIGHT_DIST;
        CVector LineStart = TheCamera.GetPosition();
        LineStart.z = 0.0f;
        CVector LineEnd = TheCamera.GetForward();
        LineEnd.z = 0.0f;
        LineEnd.Normalise();
        LineEnd *= TUNNEL_LIGHT_DIST;
        LineEnd += LineStart;

        static CVector TunnelEnd1(85.0f, -1020.0f, 0.0f);
        static CVector TunnelEnd2(1683.0f, -1956.0f, 0.0f);

        DistFromTheLight = CMaths::Min(DistFromTheLight, CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd1));
        DistFromTheLight = CMaths::Min(DistFromTheLight, CCollision::DistToLine(&LineStart, &LineEnd, &TunnelEnd2));

        RequestedInTunnelness = CMaths::Min(RequestedInTunnelness, DistFromTheLight / TUNNEL_LIGHT_DIST);
    }

    float Diff = RequestedInTunnelness - InTunnelness;
    float MaxChange = CTimer::GetTimeStep() * TUNNEL_CHANGE_RATE;

    if (CMaths::Abs(Diff) < MaxChange)
        InTunnelness = RequestedInTunnelness;
    else if (Diff < 0.0f)
        InTunnelness -= MaxChange;
    else
        InTunnelness += MaxChange;
}
