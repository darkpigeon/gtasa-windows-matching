#include "AEWeatherAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/Game.h"
#include "../Maths/Maths.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
// for MIN_HORIZONTAL_ACCEL and handling.cfg's units: the original's file works them out at startup (84d410)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"
#include "../Collision/ColPoint.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"

// the weather's own tags for its sounds (CAESound::SetAudioEvent), which UpdateParameters tests: GameAudioEvents'
// values, but not its names (AddAudioEvent's AUDIO_EVENT_THUNDER is one); real names unknown: named as Android's
// AEWeatherAudioEntity.cpp:31-35, which marks them its own, the unit's DWARF having no enum for them (were 1-5)
#define AE_WEATHER_SOUND_THUNDER_NEAR 1
#define AE_WEATHER_SOUND_THUNDER_DISTANT 2
#define AE_WEATHER_SOUND_CITY_NOISE 3
#define AE_WEATHER_SOUND_WIND_LEFT 4
#define AE_WEATHER_SOUND_WIND_RIGHT 5
#include "../Core/Timer.h"
#define AE_WIND_FRAME_MS 40                        // PC's frame at its 25 fps (#4956): the wind gusts' draw
#define AE_RAIN_VOLUME_STEP_PER_TIME_STEP 0.25f    // the rain volume's 0.5 dB a frame at 25 fps (#4956)
// A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The city noise follows its level
// by 0.3 dB a frame and lets a passing car's boost go by up to 1.3 dB more a frame, and the wind and the city noise
// fade out by AE_WIND_VOLUME_STEP_DOWN_SIZE (0.6 dB) a frame once CJ leaves the main map (UpdateParameters, once a
// frame for each sound). So going indoors, the city noise stopped after 2.1 s at 25 fps, 0.39 s at 140 and 0.18 s at
// 300. Here each step is a time step's, half PC's a frame, so at 25 fps (2.0 of time step) nothing changes
#define AE_CITY_NOISE_STEP(step) ((step)*0.5f * CTimer::GetTimeStep())

CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundL;
CAETwinLoopSoundEntity CAEWeatherAudioEntity::m_sRainSoundR;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's AEWeatherAudioEntity.cpp has 87 of their 87 values as literals too,
// and no name is known for them, so they stay numbers (#4452).

void CAEWeatherAudioEntity::StaticReset()
{
    m_sfRainVolume = AE_VOLUME_SILENT;

    if (m_sRainSoundL.GetCurrentlyInUse())
        m_sRainSoundL.StopSoundAndForget();
    if (m_sRainSoundR.GetCurrentlyInUse())
        m_sRainSoundR.StopSoundAndForget();
}

void CAEWeatherAudioEntity::Service()
{
    Int16 RainDropSoundID;
    float fNewRainVolume, fRainDropVolume;
    CVector vLeft(-1.0f, 0.0f, 0.0f);
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vLeft115(-0.906f, -0.423f, 0.0f);
    CVector vRight(1.0f, 0.0f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CVector vRight115(0.906f, -0.423f, 0.0f);
    CVector vRainDropPosition;
    CAESound newSound;

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_CITY_NOISE, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                                    vLeft65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1005, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);

                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_CITY_NOISE_L, this,
                                    vRight65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1025, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_CITY_NOISE);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }

        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_WIND_LEFT, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WIND_L, this,
                                    vLeft65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1005, 0.0f, 0);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_WIND_LEFT);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }

        if (!AESoundManager.AreSoundsOfThisEventPlayingForThisEntity(AE_WEATHER_SOUND_WIND_RIGHT, this))
        {
            if (AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME))
            {
                newSound.Initialise(SND_BANK_SLOT_FRONTEND_GAME, SND_GENRL_FRONTEND_GAME_WIND_R, this,
                                    vRight65, -50.0f, 1.0f, 1.0f, 1.0f, 0, 0x1025, 0.0f, 50);
                newSound.SetAudioEvent(AE_WEATHER_SOUND_WIND_RIGHT);
                AESoundManager.RequestNewSound(&newSound);
            }
            else
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
        }
    }

    if (CWeather::Rain <= 0.0f || CCullZones::PlayerNoRain() || CCullZones::CamNoRain() || CGame::currArea)
        fNewRainVolume = AE_VOLUME_SILENT;
    else
    {
        // MAX and MIN as macros here and at the two steps below: libGTASA's rows 205, 217 and 219 have no column for
        // the compare (written out, each compare adds one)
        m_sfRainVolume = MAX(m_sfRainVolume, -50.0f);
        fNewRainVolume = m_pAudioEventVolumes[AUDIO_EVENT_RAIN] +
                         CMaths::Log10((CWeather::Rain - 0.2f > 0.0f ? CWeather::Rain - 0.2f : 0.0f) / 0.8f) * 20.0f;
    }

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The rain's volume follows the
    // rain by 0.5 dB a frame, so going under cover faded it out in 3.0 s at 25 fps, 0.53 s at 140 and 0.25 s at 300.
    // Here the step is AE_RAIN_VOLUME_STEP_PER_TIME_STEP (0.25) a time step, PC's a frame at 25 fps
    if (fNewRainVolume < m_sfRainVolume)
        m_sfRainVolume =
            MAX(m_sfRainVolume - AE_RAIN_VOLUME_STEP_PER_TIME_STEP * CTimer::GetTimeStep(), fNewRainVolume);
    else if (fNewRainVolume > m_sfRainVolume)
        m_sfRainVolume =
            MIN(m_sfRainVolume + AE_RAIN_VOLUME_STEP_PER_TIME_STEP * CTimer::GetTimeStep(), fNewRainVolume);

    if (fNewRainVolume == AE_VOLUME_SILENT && m_sfRainVolume <= -50.0f)
    {
        m_sfRainVolume = AE_VOLUME_SILENT;

        if (m_sRainSoundL.GetCurrentlyInUse())
            m_sRainSoundL.StopSoundAndForget();
        if (m_sRainSoundR.GetCurrentlyInUse())
            m_sRainSoundR.StopSoundAndForget();
    }
    else
    {
        if (!m_sRainSoundL.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundL.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINSHORT, SND_GENRL_RAIN_RAINLONG, this,
                                     65, 350, 0, 0);
            m_sRainSoundL.PlayTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundL.UpdateTwinLoopSound(vLeft65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundL.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vLeft65;
                else
                    vRainDropPosition = vLeft115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this,
                                    vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0,
                                    0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }

        if (!m_sRainSoundR.GetCurrentlyInUse())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER))
            {
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
                return;
            }

            m_sRainSoundR.Initialise(SND_BANK_SLOT_WEATHER, SND_GENRL_RAIN_RAINLONG, SND_GENRL_RAIN_RAINSHORT, this,
                                     65, 350, 50, 50);
            m_sRainSoundR.PlayTwinLoopSound(vRight65, m_sfRainVolume, 1.0f, 1.0f, 1.0f, 35);
        }
        else
        {
            m_sRainSoundR.UpdateTwinLoopSound(vRight65, m_sfRainVolume, 1.0f);

            if (m_sRainSoundR.DoSoundsSwitchThisFrame())
            {
                RainDropSoundID = m_snLastRainDropSoundID + 1;
                if (RainDropSoundID > SND_GENRL_RAIN_DROP10)
                    RainDropSoundID = SND_GENRL_RAIN_DROP01;

                fRainDropVolume = m_sfRainVolume + -15.0f + CAEAudioUtility::GetRandomNumberInRange(-6.0f, 6.0f);

                if (CAEAudioUtility::ResolveProbability(0.5f))
                    vRainDropPosition = vRight65;
                else
                    vRainDropPosition = vRight115;

                newSound.Initialise(SND_BANK_SLOT_WEATHER, RainDropSoundID, this,
                                    vRainDropPosition, fRainDropVolume, 1.0f, 1.0f, 1.0f, 0,
                                    0, 0.0f, 0);
                newSound.SetEnvironment(3);
                AESoundManager.RequestNewSound(&newSound);

                m_snLastRainDropSoundID = RainDropSoundID;
            }
        }
    }
}

// Per-sound tags 1-5 stay numeric: Android marks its AE_WEATHER_SOUND_* names unconfirmed.

// .data (8cc2a4 on) and .bss (b6baf8, b6bafc), in Android's order
static float AE_WIND_MIN_VOLUME = -33.0f;
static float AE_WIND_VOLUME_STEP_UP_SIZE = 0.6f;
static float AE_WIND_VOLUME_STEP_DOWN_SIZE = 0.6f;
static float AE_WIND_MAX_VOLUME = 21.0f;
static float AE_WIND_MAX_FREQ = 1.2f;
static float AE_WIND_FREQ_STEP_UP_SIZE = 0.1f;
static float AE_WIND_FREQ_STEP_DOWN_SIZE = 0.1f;
static float sfWindOffset;
static bool sbWindOffset = true;
static float sfWindFreq;
static float sfOldFreqLeft = 1.0f;
// 1.0 too, which nothing reads (Android has nothing here)
// real name unknown: nothing reads it; a gap in the DWARF's order after sfOldFreqLeft, named after it (was unk_8cc2c8)
static float sfOldFreqRight = 1.0f;
static float AE_SWITCH_PROBABILITY = 0.07f;
static float fWindRatioLowerRange[3][2] = {{0.0f, 0.0f}, {0.3f, 0.4f}, {1.0001f, 0.5f}};
static float fWindRatioUpperRange[3][2] = {{0.0f, 0.5f}, {0.3f, 1.0f}, {1.0001f, 1.0f}};

// the original's .data has these after the wind's values (8cc300 on)
float gfThunderFrequencyVariations[3] = {1.15f, 1.0f, 0.85f};

float CAEWeatherAudioEntity::m_sfRainVolume = AE_VOLUME_SILENT;
Int16 CAEWeatherAudioEntity::m_snLastRainDropSoundID = SND_GENRL_RAIN_DROP01;

// Written from Android's source and the asm. PC's events are tested with an if chain, each case returns, the
// city noise's boost and frequency scaling are set at the top, and the volume steps down by
// AE_WIND_VOLUME_STEP_DOWN_SIZE outside the main map, for the city noise too. The right side's distance is from
// vLeftStartOffset, as in Android. The thunder's Log10 argument is bracketed: without the brackets cl schedules
// FadeInMs's multiply after the Log10, where the original has it before.
void CAEWeatherAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    UInt32 FadeInMs;
    float fCityNoiseVolumeBoost = 0.0f;
    float fCityNoiseFrequencyScaling = 1.0f;
    float fEventVolume, fLinearVolume, fMaxWindVolume, fOldEmittedVolume, fMaxCityNoiseVolume;
    float fRelativeVelocity = 0.0f;
    static float fCityNoiseVolumeBoostResidueLeft = 0.0f;
    static float fCityNoiseVolumeBoostResidueRight = 0.0f;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65;
    CVector vPlayerMoveSpeed(0.0f, 0.0f, 0.0f);
    CVector vEntityMoveSpeed(0.0f, 0.0f, 0.0f);
    CVector vRelativeMoveSpeed;
    static CEntity *pLastEntityLeft = NULL;
    static CEntity *pLastEntityRight = NULL;
    float fHeightRatio, fWindRatioLower, fWindRatioUpper, fWind, fWindRatio, fWindFreq;

    if (PlayTime <= 0)
        return;

    if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_THUNDER_NEAR)
    {
        fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] +
                       CMaths::Log10((CWeather::LightningDuration * 0.75f / 20.0f + 0.25)) * 20.0f;
        FadeInMs = (1 - CWeather::LightningDuration / 20) * 500 + 100;

        if (PlayTime <= FadeInMs)
            pSound->SetEmittedVolume(fEventVolume + CMaths::Log10((float)PlayTime / FadeInMs) * 20.0f);
        else if (PlayTime <= FadeInMs + 200 && fEventVolume > 0.0f)
        {
            fLinearVolume = CMaths::Pow(10.0f, fEventVolume / 20.0f);
            pSound->SetEmittedVolume(
                CMaths::Log10(fLinearVolume + (1.0f - fLinearVolume) * (PlayTime - FadeInMs) / 200.0f) * 20.0f);
        }
        else
            // MIN: libGTASA's row 365 has one column (written out, the compare adds one)
            pSound->SetEmittedVolume(MIN(fEventVolume, 0.0f));
        return;
    }
    else if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_WIND_LEFT ||
             pSound->GetAudioEvent() == AE_WEATHER_SOUND_WIND_RIGHT)
    {
        fHeightRatio =
            0.0f > ((TheCamera.GetPosition().z / 500.0f) > 1.0f ? 1.0f : (TheCamera.GetPosition().z / 500.0f))
                ? 0.0f
                : ((TheCamera.GetPosition().z / 500.0f) > 1.0f ? 1.0f : (TheCamera.GetPosition().z / 500.0f));
        fWindRatioLower = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioLowerRange);
        fWindRatioUpper = CAEAudioUtility::GetPiecewiseLinear(fHeightRatio, 3, fWindRatioUpperRange);
        fWind = 0.0f > (1.0f < CWeather::WindClipped ? 1.0f : CWeather::WindClipped)
                    ? 0.0f
                    : (1.0f < CWeather::WindClipped ? 1.0f : CWeather::WindClipped);
        fWindRatio = fWindRatioLower + (fWindRatioUpper - fWindRatioLower) * fWind;

        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). Each of the two wind
        // sounds draws the 7% chance of a gust toggling once a frame, and their volume and pitch follow it by 0.6 dB
        // and 0.1 a frame, so the gusts came 3.4 times a second at 25 fps, 21 at 140, 42 at 300 and 260 uncapped (a
        // slow swell turned into a warble). Here the chance is drawn on frames that start a new AE_WIND_FRAME_MS (40)
        // of the game clock, PC's 25 fps frame, and the steps are a time step's (half PC's a frame), so at 25 fps
        // nothing changes
        if (CTimer::IsNewStep(AE_WIND_FRAME_MS) &&
            CAEAudioUtility::ResolveProbability(AE_SWITCH_PROBABILITY))
            sbWindOffset = !sbWindOffset;

        sfWindOffset = AE_WIND_MAX_VOLUME * sbWindOffset * fWindRatio;
        sfWindFreq = AE_WIND_MAX_FREQ * sbWindOffset * fWindRatio;

        if (CGame::currArea == AREA_MAIN_MAP)
        {
            fMaxWindVolume = AE_WIND_MIN_VOLUME + sfWindOffset;

            fOldEmittedVolume = pSound->GetEmittedVolume();
            // the steps a time step (#4956, above): PC's a frame at 25 fps, 2.0 of time step
            if (fOldEmittedVolume < fMaxWindVolume)
                pSound->SetEmittedVolume(
                    MIN(fOldEmittedVolume + AE_WIND_VOLUME_STEP_UP_SIZE * 0.5f * CTimer::GetTimeStep(),
                        fMaxWindVolume));
            else if (fOldEmittedVolume > fMaxWindVolume)
                pSound->SetEmittedVolume(
                    MAX(fOldEmittedVolume - AE_WIND_VOLUME_STEP_DOWN_SIZE * 0.5f * CTimer::GetTimeStep(),
                        fMaxWindVolume));

            if (sfOldFreqLeft < sfWindFreq)
                sfOldFreqLeft =
                    MIN(sfOldFreqLeft + AE_WIND_FREQ_STEP_UP_SIZE * 0.5f * CTimer::GetTimeStep(), sfWindFreq);
            else if (sfOldFreqLeft > sfWindFreq)
                sfOldFreqLeft =
                    MAX(sfOldFreqLeft - AE_WIND_FREQ_STEP_DOWN_SIZE * 0.5f * CTimer::GetTimeStep(), 1.0f);

            pSound->SetRelativeFrequency(sfOldFreqLeft);
            return;
        }
    }
    else if (pSound->GetAudioEvent() == AE_WEATHER_SOUND_CITY_NOISE)
    {
        if (CGame::currArea == AREA_MAIN_MAP)
        {
            fMaxCityNoiseVolume = m_pAudioEventVolumes[AUDIO_EVENT_CITY_NOISE];

            CVector vCentre = TheCamera.GetPosition();
            CPlayerPed *pPlayerPed = FindPlayerPed();
            if (pPlayerPed)
                vCentre.z = pPlayerPed->GetPosition().z;

            CVector vLeftStartOffset = TheCamera.GetRight();
            vLeftStartOffset.Normalise();
            CVector vLeftEndOffset = vLeftStartOffset * 4.0f;

            CEntity *pEntity = NULL;
            CColPoint CamColPoint;

            if (*pSound->GetpPosition() == vLeft65)
            {
                CWorld::ProcessLineOfSight(vCentre + vLeftStartOffset, vCentre + vLeftEndOffset, CamColPoint, pEntity,
                                           true, true, false, true, true, false, false, false);

                if (pEntity && pEntity != pLastEntityLeft &&
                    CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < 6.0f)
                {
                    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                        vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                    if (pEntity->GetIsPhysical())
                        vEntityMoveSpeed = ((CPhysical *)pEntity)->GetMoveSpeed();

                    CVector vFront = TheCamera.GetForward();
                    vFront.Normalise();
                    vRelativeMoveSpeed =
                        DotProduct(vPlayerMoveSpeed, vFront) * vFront - DotProduct(vEntityMoveSpeed, vFront) * vFront;
                    fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                    if (fRelativeVelocity > 0.35f)
                    {
                        float fVelocityScalingFactor = (fRelativeVelocity - 0.35f) / (1.3f - 0.35f);
                        CVector vRelativeDistance = vCentre + vLeftStartOffset - CamColPoint.GetPosition();
                        float fDistanceScalingFactor = 1.0f - vRelativeDistance.Magnitude() / 6.0f;
                        fCityNoiseVolumeBoost =
                            CMaths::Log10(fDistanceScalingFactor * fVelocityScalingFactor) * 20.0f + 30.0f;
                        fCityNoiseFrequencyScaling = (fVelocityScalingFactor * 1.75f) + 1.75f;
                    }
                }

                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    pSound->SetEmittedVolume(MIN(fOldEmittedVolume + fCityNoiseVolumeBoost + AE_CITY_NOISE_STEP(0.3f),
                                                 fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                    fCityNoiseVolumeBoostResidueLeft = fCityNoiseVolumeBoost;
                }
                else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    if (fCityNoiseVolumeBoostResidueLeft > 0.0f)
                    {
                        pSound->SetEmittedVolume(MAX(
                            fOldEmittedVolume - AE_CITY_NOISE_STEP(0.3f) -
                                MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueLeft),
                            fMaxCityNoiseVolume - MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueLeft)));
                        fCityNoiseVolumeBoostResidueLeft -=
                            MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueLeft);
                    }
                    else
                        pSound->SetEmittedVolume(
                            MAX(fOldEmittedVolume - AE_CITY_NOISE_STEP(0.3f), fMaxCityNoiseVolume));
                }
                pLastEntityLeft = pEntity;
                pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
            }
            else
            {

                CVector vRightStartOffset = vLeftStartOffset * -1.0f;
                CVector vRightEndOffset = vLeftEndOffset * -1.0f;
                CWorld::ProcessLineOfSight(vCentre + vRightStartOffset, vCentre + vRightEndOffset, CamColPoint, pEntity,
                                           true, true, false, true, true, false, false, false);

                if (pEntity && pEntity != pLastEntityRight &&
                    CMaths::Abs(TheCamera.GetPosition().z - vCentre.z) < 6.0f)
                {
                    if (pPlayerPed && pPlayerPed->m_nPedFlags.bInVehicle && pPlayerPed->m_pMyVehicle)
                        vPlayerMoveSpeed = pPlayerPed->m_pMyVehicle->GetMoveSpeed();

                    if (pEntity->GetIsPhysical())
                        vEntityMoveSpeed = ((CPhysical *)pEntity)->GetMoveSpeed();

                    CVector vFront = TheCamera.GetForward();
                    vFront.Normalise();
                    vRelativeMoveSpeed =
                        DotProduct(vPlayerMoveSpeed, vFront) * vFront - DotProduct(vEntityMoveSpeed, vFront) * vFront;
                    fRelativeVelocity = vRelativeMoveSpeed.Magnitude();

                    if (fRelativeVelocity > 0.35f)
                    {
                        float fVelocityScalingFactor = (fRelativeVelocity - 0.35f) / (1.3f - 0.35f);
                        CVector vRelativeDistance = vCentre + vLeftStartOffset - CamColPoint.GetPosition();
                        float fDistanceScalingFactor = 1.0f - vRelativeDistance.Magnitude() / 6.0f;
                        fCityNoiseVolumeBoost =
                            CMaths::Log10(fDistanceScalingFactor * fVelocityScalingFactor) * 20.0f + 30.0f;
                        fCityNoiseFrequencyScaling = (fVelocityScalingFactor * 1.75f) + 1.75f;
                    }
                }

                fOldEmittedVolume = pSound->GetEmittedVolume();
                if (fOldEmittedVolume < fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    pSound->SetEmittedVolume(MIN(fOldEmittedVolume + fCityNoiseVolumeBoost + AE_CITY_NOISE_STEP(0.3f),
                                                 fMaxCityNoiseVolume + fCityNoiseVolumeBoost));
                    fCityNoiseVolumeBoostResidueRight = fCityNoiseVolumeBoost;
                }
                else if (fOldEmittedVolume > fMaxCityNoiseVolume + fCityNoiseVolumeBoost)
                {
                    if (fCityNoiseVolumeBoostResidueRight > 0.0f)
                    {
                        pSound->SetEmittedVolume(MAX(
                            fOldEmittedVolume - AE_CITY_NOISE_STEP(0.3f) -
                                MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueRight),
                            fMaxCityNoiseVolume - MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueRight)));
                        fCityNoiseVolumeBoostResidueRight -=
                            MIN(AE_CITY_NOISE_STEP(1.3f), fCityNoiseVolumeBoostResidueRight);
                    }
                    else
                        pSound->SetEmittedVolume(
                            MAX(fOldEmittedVolume - AE_CITY_NOISE_STEP(0.3f), fMaxCityNoiseVolume));
                }
                pLastEntityRight = pEntity;
                pSound->SetRelativeFrequency(fCityNoiseFrequencyScaling);
            }
            return;
        }
    }
    else
        return;

    fOldEmittedVolume = pSound->GetEmittedVolume();
    if (fOldEmittedVolume > -50.0f)
        pSound->SetEmittedVolume(MAX(fOldEmittedVolume - AE_CITY_NOISE_STEP(AE_WIND_VOLUME_STEP_DOWN_SIZE), -50.0f));
    else
        pSound->StopSoundAndForget();
}

// The lightning's share is bracketed and the double 0.25 added outside the brackets: the other forms of Log10's
// argument (the whole argument bracketed, or none of it) left the volume's int store a cycle late in cl's schedule,
// after the `fadd 0.25` where the original has it before (logging compiler, `sched`). One bracket pair moved and one
// removed together, so single-bracket searches didn't reach it.
void CAEWeatherAudioEntity::AddAudioEvent(tAudioEvent AudioEvent)
{
    Int8 ThunderFrequencyIndex;
    float fEventVolume;
    CVector vLeft65(-0.906f, 0.423f, 0.0f);
    CVector vRight65(0.906f, 0.423f, 0.0f);
    CAESound LocalSound;

    if (AudioEvent == AUDIO_EVENT_THUNDER)
    {
        if (CGame::currArea == AREA_MAIN_MAP && !CCullZones::PlayerNoRain() && !CCullZones::CamNoRain())
        {
            if (!AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS))
                AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
            else
            {
                fEventVolume = m_pAudioEventVolumes[AUDIO_EVENT_THUNDER] +
                               20.0f * CMaths::Log10((CWeather::LightningDuration * 0.75f / 20.0f) + 0.25);

                ThunderFrequencyIndex = (m_nLastThunderFrequencyIndex + 1) % 3;
                m_nLastThunderFrequencyIndex = ThunderFrequencyIndex;

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this,
                                      vLeft65, AE_VOLUME_SILENT, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0, 7,
                                      0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_NEAR_L, this,
                                      vRight65, AE_VOLUME_SILENT, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 7, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_NEAR);
                AESoundManager.RequestNewSound(&LocalSound);

                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                                      vLeft65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f * 0.8909f, 1.0f, 0,
                                      0x407, 0.0f, 0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
                LocalSound.Initialise(SND_BANK_SLOT_EXPLOSIONS, SND_GENRL_EXPLOSIONS_DISTANT_L, this,
                                      vRight65, fEventVolume < 0.0f ? fEventVolume : 0.0f, 1.0f,
                                      gfThunderFrequencyVariations[ThunderFrequencyIndex] * 0.4f, 1.0f, 0, 0x407, 0.0f,
                                      0);
                LocalSound.SetAudioEvent(AE_WEATHER_SOUND_THUNDER_DISTANT);
                AESoundManager.RequestNewSound(&LocalSound);
            }
        }
    }
}
