#include <windows.h>

#include "AEAudioUtility.h"
#include "PC/SoundBanks.h"
#include "../Core/General.h"
#include "../Core/Physical.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84c2b0-84c350, #383)
#include "../Vehicles/handlingMgr.h"

int gScriptBanksLookup[30] = {
    SND_BANK_SCRIPT_VIDEO_POKER,   SND_BANK_SCRIPT_SHOOTING_RANGE,
    SND_BANK_SCRIPT_POOL_MINIGAME, SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_KEYPAD,        SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_GOGO,          SND_BANK_SCRIPT_DUALITY,
    SND_BANK_SCRIPT_NULL,          SND_BANK_SCRIPT_BLACK_PROJECT,
    SND_BANK_SCRIPT_BEE,           SND_BANK_SCRIPT_BASKETBALL,
    SND_BANK_SCRIPT_MEAT_BUSINESS, SND_BANK_SCRIPT_ROULETTE,
    SND_BANK_SCRIPT_BANDIT,        SND_BANK_SCRIPT_NULL,
    SND_BANK_SCRIPT_NULL,          SND_BANK_SCRIPT_OGLOC,
    SND_BANK_SCRIPT_CARGO_PLANE,   SND_BANK_SCRIPT_DA_NANG,
    SND_BANK_SCRIPT_GYM,           SND_BANK_SCRIPT_OTB,
    SND_BANK_SCRIPT_STINGER,       SND_BANK_SCRIPT_UNCLE_SAM,
    SND_BANK_SCRIPT_VERTICAL_BIRD, SND_BANK_SCRIPT_MECHANIC,
    SND_BANK_SCRIPT_CAT2_BANK,     SND_BANK_SCRIPT_AIR_HORN,
    SND_BANK_SCRIPT_RESTAURANT,    SND_BANK_SCRIPT_TEMPEST,
};

float CAEAudioUtility::m_sfLogLookup[AE_LOG_LOOKUP_SIZE][2];

// The numbers left bare in this file (#4452): the script bank events' 1800 (ScriptAudioEvents.h's
// SOUND_BANK_VIDEO_POKER, which this file doesn't include) and the mission audio slots' 4 (AEScriptAudioEntity.h's
// NUM_MISSION_AUDIO_SLOTS, likewise), AudioLog10's floor (log10 of 0.00001 is -5) and the 16-bit samples' 2 bytes
// per sample over 1000 ms (0.002f), all Android's literals too; and PC's own clock's 1000 ms a second

// Invented names: Android asks its OS layer for the time. Defined in the reverse of the original's .bss order, as the
// precompiled header lays out the last defined first
// real name unknown: named from its use in CAEAudioUtility::GetCurrentTimeInMilliseconds (was unk_b610f8)
uint64 StartTimeInMilliseconds;
LARGE_INTEGER Frequency;

Int32 CAEAudioUtility::GetRandomNumberInRange(Int32 Min, Int32 Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max + 1);
}

float CAEAudioUtility::GetRandomNumberInRange(float Min, float Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max);
}

Bool8 CAEAudioUtility::ResolveProbability(float Probability)
{
    if (Probability >= 1.0f)
        return true;

    return GetRandomNumberInRange(0.0f, 1.0f) < Probability;
}

Bool8 CAEAudioUtility::GetBankAndSoundFromScriptSlotAudioEvent(tAudioEvent *pScriptSlotAudioEvent, int *pBankID,
                                                               int *pSoundID, int Slot)
{
    if (*pScriptSlotAudioEvent < 1800)
        return false;

    if (*pScriptSlotAudioEvent < AE_SCRIPT_SOUND_EVENTS_START)
    {
        *pBankID = gScriptBanksLookup[*pScriptSlotAudioEvent - 1800];
        *pSoundID = -1;
    }
    else if (*pScriptSlotAudioEvent == 0xffff)
    {
        *pBankID = SND_BANK_SCRIPT_NULL;

        if (Slot >= 0 && Slot < 4)
            *pSoundID = (Slot % 2) * 2;
        else
            *pSoundID = 0;
    }
    else
    {
        *pBankID = (int)CMaths::Floor((*pScriptSlotAudioEvent - AE_SCRIPT_SOUND_EVENTS_START) /
                                      (float)AE_SCRIPT_SOUND_EVENTS_PER_BANK) +
                   SND_BANK_SCRIPT_SCANNER_AREAS;
        *pSoundID = (*pScriptSlotAudioEvent - AE_SCRIPT_SOUND_EVENTS_START) % AE_SCRIPT_SOUND_EVENTS_PER_BANK;
    }

    return true;
}

float CAEAudioUtility::GetPiecewiseLinear(float fRatio, Int16 Nodes, float (*Graph)[2])
{
    float fLinearRatio;
    float fOutput;
    Int16 i;

    if (fRatio > Graph[Nodes - 1][0])
        return Graph[Nodes - 1][1];

    if (fRatio <= Graph[0][0])
        return Graph[0][1];

    for (i = 0; i < Nodes; i++)
    {
        if (Graph[i][0] >= fRatio)
            break;
    }

    fLinearRatio = (fRatio - Graph[i - 1][0]) / (Graph[i][0] - Graph[i - 1][0]);

    fOutput = Graph[i - 1][1] + fLinearRatio * (Graph[i][1] - Graph[i - 1][1]);

    return fOutput;
}

CVehicle *CAEAudioUtility::FindVehicleOfPlayer()
{
    CVehicle *pVehicle;
    CPed *pPlayerPed;

    pVehicle = FindPlayerVehicle(CWorld::PlayerInFocus, true);
    pPlayerPed = FindPlayerPed();

    if (!pVehicle && pPlayerPed && pPlayerPed->m_pAttachToEntity)
    {
        if (pPlayerPed->m_pAttachToEntity->GetIsTypeVehicle())
            pVehicle = (CVehicle *)pPlayerPed->m_pAttachToEntity;
    }

    return pVehicle;
}

float CAEAudioUtility::AudioLog10(float fRatio)
{
    if (fRatio >= 0.00001f)
        return CMaths::Log10(fRatio);

    return -5.0f;
}

uint64 CAEAudioUtility::GetCurrentTimeInMilliseconds()
{
    LARGE_INTEGER Counter;

    QueryPerformanceCounter(&Counter);

    // Fix from SilentPatch (MIT, by Silent): the audio clock keeps its precision however long the PC has been up. PC
    // divided the counter by the frequency as floats, whose 24 bits leave the milliseconds since boot in steps of 8 ms
    // after a day of uptime, 64 ms after a week and so on, and the music's play time between the stream's
    // updates (the dance minigame's beats) is reckoned from this clock. Whole numbers now: seconds, then the rest's
    // milliseconds, so the product can't overflow. With no frequency (asked before CAEAudioUtility::StaticInitialise,
    // or none given) it's 0, where whole numbers would divide by zero
    if (Frequency.QuadPart == 0)
        return 0;
    return (uint64)(Counter.QuadPart / Frequency.QuadPart * 1000 +
                    Counter.QuadPart % Frequency.QuadPart * 1000 / Frequency.QuadPart) -
           StartTimeInMilliseconds;
}

Int32 CAEAudioUtility::ConvertFromBytesToMS(UInt32 NumBytes, UInt32 SamplesPerSecond, UInt16 NumChannels)
{
    Int32 ReturnVal = -1;

    ReturnVal = (Int32)CMaths::Floor(NumBytes / (SamplesPerSecond * NumChannels * 0.002f));

    return ReturnVal;
}

Int32 CAEAudioUtility::ConvertFromMSToBytes(UInt32 NumMilliseconds, UInt32 SamplesPerSecond, UInt16 NumChannels)
{
    Int32 ReturnVal = -1;

    ReturnVal = (Int32)CMaths::Floor(NumMilliseconds * (SamplesPerSecond * NumChannels * 0.002f));

    ReturnVal += ReturnVal % (2 * NumChannels);

    return ReturnVal;
}
