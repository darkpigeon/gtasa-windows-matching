// FinishedPlayingScannerDialogue's (4e6c30) eax and ecx follow AudioEngine's symbol number mod 64 against its timer's
// and AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE's (#802): with AudioEngine.h at its place in this list it matches (m65, on
// 6557b10d2: top-of-file shifts of 0-5, 34-45 and 61-63 kept it; by crU's cwprobe on main 85dc4753c after #3777, with
// AudioEngine at 22 mod 64, 0-26 and 42-63 keep it, a room of -22..+26), so a header change ahead of it can swap them
// again
#include "AEPoliceScannerAudioEntity.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "PC/Sounds.h"
#include "AEAudioHardware.h"
#include "AEAudioUtility.h"
#include "AESoundManager.h"
#include "AEVehicleAudioEntity.h"
#include "AudioEngine.h"
#include "../Core/Camera.h"
#include "../Core/Crime.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "AEVehicleAudioEntity.h"

// The numbers left bare in this file (#4452) are Android's literals too: a zone's quarters (0.25f) that pick the
// direction said with its name, the zones' 8-character text labels and the two players

// the delays and volumes, from this binary: Android has them as constants
int AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE = 10000;
int AE_PS_WAIT_A_WEE_WHILE_GAP = 2000;
int AE_PS_CALL_IT_QUITS_GAP = 5000;
Int16 AE_PS_OVERLAP = 40;
float AE_PS_VOL_FADE_STEP = 6.0f;
int AE_PS_GAP_AFTER_ON_CLICK_START = 300;
float AE_PS_NOISE_VOL = -6.0f;
float AE_PS_ON_FOOT_VOLUME = -8.0f;
float AE_PS_CLICK_VOL;

enum ePoliceScannerPlaybackState
{
    AE_PS_IDLE,
    AE_PS_INITIALISED,
    AE_PS_LOADING,
    AE_PS_LOADED,
    AE_PS_WAITING_TO_PLAY,
    AE_PS_WAITING_TO_PLAY_SPEECH,
    AE_PS_REQUESTED,
    AE_PS_PLAYING,
    AE_PS_FINISHED_PLAYING,
};

enum ePoliceScannerSlotState
{
    AE_PS_SLOT_EMPTY,
    AE_PS_SLOT_UNUSED,
    AE_PS_SLOT_LOADING,
    AE_PS_SLOT_LOADED,
    AE_PS_SLOT_REQUESTED,
    AE_PS_SLOT_PLAYING,
    AE_PS_SLOT_PLAYED,
};

enum ePoliceScannerCrimeSlots
{
    AE_PS_INSTRUCTION_SLOT,
    AE_PS_NUMBER_SLOT,
    AE_PS_DIRECTION_SLOT1,
    AE_PS_DIRECTION_SLOT2,
    AE_PS_AREA_SLOT,
};

// the "suspect last seen" report's slots that are used (slot 2 never is): its opening line, "in a" or "on a", the
// vehicle's colour, and the vehicle (or on foot, in water). Real names unknown: Android has the literals
#define AE_PS_LAST_SEEN_SLOT 0  // real name unknown
#define AE_PS_IN_A_SLOT 1  // real name unknown
#define AE_PS_COLOUR_SLOT 3  // real name unknown
#define AE_PS_VEHICLE_SLOT 4  // real name unknown


uint32 CAEPoliceScannerAudioEntity::s_NextNewScannerDialogueTime;
Bool8 CAEPoliceScannerAudioEntity::s_bScannerDisabled;
Int16 CAEPoliceScannerAudioEntity::s_nScannerPlaybackState;
CAEPoliceScannerAudioEntity *CAEPoliceScannerAudioEntity::s_pPSControlling;
tScannerSlot CAEPoliceScannerAudioEntity::s_ScannerSlotFirst[AE_PS_NUM_SLOTS];
tScannerSlot CAEPoliceScannerAudioEntity::s_ScannerSlotSecond[AE_PS_NUM_SLOTS];
Int16 CAEPoliceScannerAudioEntity::s_SlotState[AE_PS_NUM_SLOTS];
tScannerSlot *CAEPoliceScannerAudioEntity::s_pCurrentSlots;
uint32 CAEPoliceScannerAudioEntity::s_nPlaybackStartTime;
uint32 CAEPoliceScannerAudioEntity::s_nAbortPlaybackTime;
Int16 CAEPoliceScannerAudioEntity::s_nSectionPlaying;
CAESound *CAEPoliceScannerAudioEntity::s_pSound;
Bool8 CAEPoliceScannerAudioEntity::s_bStoppingScanner;
float CAEPoliceScannerAudioEntity::s_fVolumeOffset;

CAEPoliceScannerAudioEntity::~CAEPoliceScannerAudioEntity()
{
    if (s_pPSControlling == this)
        StopScanner(true);
}

void CAEPoliceScannerAudioEntity::Reset()
{
    StopScanner(true);
    FinishedPlayingScannerDialogue();
}

void CAEPoliceScannerAudioEntity::UpdateParameters(CAESound *pSound, Int16 PlayTime)
{
    if (PlayTime == -1)
    {
        s_pSound = NULL;

        if (s_bStoppingScanner)
            StopScanner(true);
        else
            PlayLoadedDialogue();
    }
    else if (s_bStoppingScanner)
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). A scanner report cut off
        // (CJ out of the car, the wanted level gone) fades by AE_PS_VOL_FADE_STEP (6 dB) a frame until its sound ends,
        // so 30 dB down in 0.2 s at 25 fps and 0.04 s at 140. Here the step is a time step's, half PC's a frame, so at
        // 25 fps (2.0 of time step) nothing changes
        pSound->SetEmittedVolume(pSound->GetEmittedVolume() - AE_PS_VOL_FADE_STEP * 0.5f * CTimer::GetTimeStep());
    else if (pSound->GetLength() > 0 && PlayTime > pSound->GetLength() - AE_PS_OVERLAP &&
             pSound->GetBankSlotID() != SND_BANK_SLOT_SCANNER_AREA)
    {
        pSound->SetIndividualEnvironment(SOUND_REQUEST_UPDATES, false);
        s_pSound = NULL;
        PlayLoadedDialogue();
    }
}

// The four FinishedPlayingScannerDialogue tail calls are cross-jumped into the last case's, which the original keeps at
// the top of that case (blk2, block-layout log). Which copy survives follows how each arm reaches the switch's end: with
// Android's else-if arms cl kept the waiting-to-play case's copy (`merge tail ... -> L79057@157`); with the two stop
// tests as `{ ...; break; }` and the loading case's two tests joined by `||`, it keeps the last case's
// (`... -> L79053@171`), and the function matches. Either change alone isn't enough.
void CAEPoliceScannerAudioEntity::Service()
{
    if (TheCamera.m_WideScreenOn)
        StopScanner(false);

    switch (s_nScannerPlaybackState)
    {
    case AE_PS_IDLE:
    case AE_PS_INITIALISED:
    case AE_PS_LOADED:
    case AE_PS_REQUESTED:
    case AE_PS_PLAYING:
        return;
    case AE_PS_LOADING:
        // A fix of PC's own (#4427, wrapA): PC compares these times with the clock as plain numbers (`now > abort`,
        // `now >= start`, `now < next`). The game clock is saved and wraps to 0 after 2^32 ms (49.7 days of play):
        // a time from before the wrap stayed above the clock after it (a dialogue never loading, never starting, or
        // no new one for up to 49.7 days) and one overflowing past it came out small. The signed difference is PC's
        // answer for these times of seconds ahead
        if (CTimer::HasPassed(s_nAbortPlaybackTime) || s_bStoppingScanner)
            FinishedPlayingScannerDialogue();
        else
            LoadSlots();
        break;
    case AE_PS_WAITING_TO_PLAY:
        if (s_bStoppingScanner)
        {
            FinishedPlayingScannerDialogue();
            break;
        }
        if (s_nPlaybackStartTime == 0 || CTimer::HasReached(s_nPlaybackStartTime))
        {
            // libGTASA's select row 1282:8 is an if's condition; `= AE_PS_ON_FOOT_VOLUME; if (...) = 0.0f;` fits it too
            if (CAEVehicleAudioEntity::s_pPlayerAttachedForRadio)
                s_fVolumeOffset = 0.0f;
            else
                s_fVolumeOffset = AE_PS_ON_FOOT_VOLUME;
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_CLICK, s_fVolumeOffset + AE_PS_CLICK_VOL,
                                                 1.0f);
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_START,
                                                 s_fVolumeOffset + AE_PS_NOISE_VOL, 1.0f);
            s_nPlaybackStartTime = CTimer::GetTimeInMilliseconds() + AE_PS_GAP_AFTER_ON_CLICK_START;
            s_nScannerPlaybackState = AE_PS_WAITING_TO_PLAY_SPEECH;
        }
        break;
    case AE_PS_WAITING_TO_PLAY_SPEECH:
        if (s_bStoppingScanner)
        {
            FinishedPlayingScannerDialogue();
            break;
        }
        if (s_nPlaybackStartTime == 0 || CTimer::HasReached(s_nPlaybackStartTime))
        {
            if (s_pPSControlling)
            {
                s_nScannerPlaybackState = AE_PS_PLAYING;
                s_pPSControlling->PlayLoadedDialogue();
            }
        }
        break;
    }
}

void CAEPoliceScannerAudioEntity::PlayPoliceScannerDialogue(tScannerSlot *pCrimeSlots, tScannerSlot *pLastSeenSlots)
{
    if (CanWePlayNewScannerDialogue())
    {
        PopulateScannerDialogueLists(pCrimeSlots, pLastSeenSlots);
        s_pPSControlling = this;
        s_nSectionPlaying = 0;
        s_pCurrentSlots = s_ScannerSlotFirst;
        PrepSlots();
        s_nScannerPlaybackState = AE_PS_LOADING;
        s_nPlaybackStartTime = CTimer::GetTimeInMilliseconds() + AE_PS_WAIT_A_WEE_WHILE_GAP;
        s_nAbortPlaybackTime = CTimer::GetTimeInMilliseconds() + AE_PS_CALL_IT_QUITS_GAP;
    }
}

void CAEPoliceScannerAudioEntity::PopulateScannerDialogueLists(tScannerSlot *pScannerSlotFirst,
                                                               tScannerSlot *pScannerSlotSecond)
{
    Int16 i;
    if (s_nScannerPlaybackState == AE_PS_IDLE)
    {
        for (i = 0; i < AE_PS_NUM_SLOTS; i++)
        {
            s_ScannerSlotFirst[i] = pScannerSlotFirst[i];
            s_ScannerSlotSecond[i] = pScannerSlotSecond[i];
        }
    }
}

void CAEPoliceScannerAudioEntity::PrepSlots()
{
    Int16 i;
    if (s_pCurrentSlots)
    {
        for (i = 0; i < AE_PS_NUM_SLOTS; i++)
        {
            if (s_pCurrentSlots[i].BankID < 0 || s_pCurrentSlots[i].SoundID < 0)
                s_SlotState[i] = AE_PS_SLOT_UNUSED;
            else
                s_SlotState[i] = AE_PS_SLOT_EMPTY;
        }
    }
}

Bool8 CAEPoliceScannerAudioEntity::CanWePlayNewScannerDialogue()
{
    if (s_nScannerPlaybackState != AE_PS_IDLE)
        return false;

    // PC: `now < next`, the next set AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE ahead (0 before any) (#4427, wrapA): the time
    // since that was set, unsigned, is PC's answer below the wrap however long ago it was
    if (CTimer::GetTimeInMilliseconds() - (s_NextNewScannerDialogueTime - AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE) <
        AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE)
        return false;

    if (TheCamera.m_WideScreenOn)
        return false;

    if (s_bScannerDisabled)
        return false;

    return true;
}

void CAEPoliceScannerAudioEntity::PlayLoadedDialogue()
{
    Int16 i;
    CAESound newSound;
    CVector vFront(0.0f, 1.0f, 0.0f);

    for (i = 0; i < AE_PS_NUM_SLOTS; i++)
    {
        if (s_SlotState[i] == AE_PS_SLOT_PLAYING)
            break;
    }

    if (i == AE_PS_NUM_SLOTS)
        i = 0;

    for (; i < AE_PS_NUM_SLOTS; i++)
    {
        if (s_SlotState[i] == AE_PS_SLOT_LOADED)
            break;
    }

    if (i < AE_PS_NUM_SLOTS)
    {
        float fEventVolume = s_fVolumeOffset + m_pAudioEventVolumes[AUDIO_EVENT_CRIME_COMMITTED];

        newSound.Initialise(i + SND_BANK_SLOT_SCANNER_INSTRUCTION, s_pCurrentSlots[i].SoundID, this, vFront,
                            fEventVolume, 1.0f, 1.0f, 1.0f, 0, 0, 0.0f, 0);
        newSound.SetEnvironment(SOUND_FRONT_END | SOUND_UNCANCELLABLE | SOUND_REQUEST_UPDATES | SOUND_UNDUCKABLE);
        newSound.SetAudioEvent(AUDIO_EVENT_CRIME_COMMITTED);
        newSound.SetClientVariable(i);

        s_pSound = AESoundManager.RequestNewSound(&newSound);
        if (s_pSound)
        {
            s_SlotState[i] = AE_PS_SLOT_PLAYING;
            s_nScannerPlaybackState = AE_PS_PLAYING;
        }
    }
    else
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_CLICK, s_fVolumeOffset + AE_PS_CLICK_VOL,
                                             1.0f);
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_STOP, 0.0f, 1.0f);

        if (s_nSectionPlaying == 0)
        {
            s_pCurrentSlots = s_ScannerSlotSecond;
            s_nSectionPlaying = 1;
            PrepSlots();
            s_nPlaybackStartTime = 0;
            s_nAbortPlaybackTime = AE_PS_CALL_IT_QUITS_GAP + CTimer::GetTimeInMilliseconds();
            s_nScannerPlaybackState = AE_PS_LOADING;
        }
        else
            FinishedPlayingScannerDialogue();
    }
}

void CAEPoliceScannerAudioEntity::FinishedPlayingScannerDialogue()
{
    Int16 i;

    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SCANNER_NOISE_STOP, 0.0f, 1.0f);

    s_NextNewScannerDialogueTime = CTimer::GetTimeInMilliseconds() + AE_PS_GAP_BETWEEN_SCANNER_DIALOGUE;
    s_nScannerPlaybackState = AE_PS_IDLE;
    s_pPSControlling = NULL;
    s_pCurrentSlots = NULL;
    s_bStoppingScanner = false;
    s_fVolumeOffset = 0.0f;

    for (i = 0; i < AE_PS_NUM_SLOTS; i++)
    {
        s_ScannerSlotFirst[i].BankID = s_ScannerSlotFirst[i].SoundID = -1;
        s_ScannerSlotSecond[i].BankID = s_ScannerSlotSecond[i].SoundID = -1;
        s_SlotState[i] = AE_PS_SLOT_UNUSED;
    }
}

void CAEPoliceScannerAudioEntity::LoadSlots()
{
    Int16 i;
    Bool8 bAllLoaded = true;

    if (!s_pCurrentSlots)
        return;

    for (i = 0; i < AE_PS_NUM_SLOTS; i++)
    {
        switch (s_SlotState[i])
        {
        case AE_PS_SLOT_EMPTY:
            if (s_pCurrentSlots[i].BankID >= 0 && s_pCurrentSlots[i].SoundID >= 0)
            {
                if (!CStreaming::IsVeryBusy())
                {
                    AEAudioHardware.LoadSound(s_pCurrentSlots[i].BankID, s_pCurrentSlots[i].SoundID,
                                              i + SND_BANK_SLOT_SCANNER_INSTRUCTION);
                    s_SlotState[i] = AE_PS_SLOT_LOADING;
                }
                bAllLoaded = false;
            }
            else
                s_SlotState[i] = AE_PS_SLOT_UNUSED;
            break;
        case AE_PS_SLOT_LOADING:
            if (AEAudioHardware.IsSoundLoaded(s_pCurrentSlots[i].BankID, s_pCurrentSlots[i].SoundID,
                                              i + SND_BANK_SLOT_SCANNER_INSTRUCTION))
                s_SlotState[i] = AE_PS_SLOT_LOADED;
            else
                bAllLoaded = false;
            break;
        }
    }

    if (bAllLoaded)
        s_nScannerPlaybackState = AE_PS_WAITING_TO_PLAY;
}

void CAEPoliceScannerAudioEntity::DisableScanner(Bool8 bCurtail, Bool8 bInstantCurtail)
{
    s_bScannerDisabled = true;

    if (bCurtail)
    {
        if (s_nScannerPlaybackState != AE_PS_IDLE && s_pPSControlling)
            StopScanner(bInstantCurtail);
    }
}

void CAEPoliceScannerAudioEntity::EnableScanner()
{
    s_bScannerDisabled = false;
}

void CAEPoliceScannerAudioEntity::StopScanner(Bool8 bInstantStop)
{
    if (s_nScannerPlaybackState != AE_PS_IDLE)
    {
        s_bStoppingScanner = true;

        if (bInstantStop)
        {
            if (s_pSound)
            {
                s_pSound->StopSoundAndForget();
                s_pSound = NULL;
            }

            FinishedPlayingScannerDialogue();
        }
    }
}

// Android's tables, which this build keeps in .data
// the sizes of the opening lines', the zones' and the colours' tables. Real names unknown: Android has the literals
#define AE_PS_NUM_CRIME_INSTRUCTIONS 3  // real name unknown
#define AE_PS_NUM_CRIME_AREAS 194  // real name unknown
#define AE_PS_NUM_COLOURS 127  // real name unknown: the car colours with a sound, 0 to 126
// the opening line of a report (SCRIPT_SCANNER_INSTRUCTIONS), one picked at random
static short gnCrimeInstructions[AE_PS_NUM_CRIME_INSTRUCTIONS] = {SND_SCRIPT_SCANNER_INSTRUCTIONS_HEAD_TO_A_10,
                                             SND_SCRIPT_SCANNER_INSTRUCTIONS_RESPOND_TO_A_10,
                                             SND_SCRIPT_SCANNER_INSTRUCTIONS_WEVE_GOT_A_10_};
// each crime's sound in SND_BANK_SCRIPT_SCANNER_NUMBERS (the police code), by eCrimeType
static short gnCrimeNumberLookup[23] = {
    -1, -1, 0, 7, 5, 8, 2, 1, 1, 1, 0, 8, 10, 3, 8, 3, 10, 4, 5, 8, 9, 6, 6,
};
// the zones the scanner can name, by their text label; per zone, its sound in SND_BANK_SCRIPT_SCANNER_AREAS (-1: none)
// and whether a direction (north, east...) is said with it
static char gszCrimeAreaNameLookup[AE_PS_NUM_CRIME_AREAS][8] = {
    "ALDEA",  "ANGPI",  "ARCO",   "CUNTC",  "BACKO",  "BATTP",  "SUNNN",  "SUNMA",  "BYTUN",  "BEACO", "BFLD",
    "BFC",    "BINT",   "BLUAC",  "BLUEB",  "BONE",   "CALI",   "CALT",   "CALT",   "CITYS",  "LOT",   "COM",
    "CONF",   "CRANB",  "DILLI",  "DOH",    "SFDWT",  "LDT",    "ELS",    "EBE",    "EASB",   "SFAIR", "EBAY",
    "ETUNN",  "ELCA",   "ELCO",   "ELQUE",  "ESPE",   "ESPN",   "HAUL",   "FALLO",  "FERN",   "FINA",  "FISH",
    "FLINTC", "FLINTI", "FLINTR", "FLINW",  "CARSO",  "SILLY",  "FRED",   "GAN",    "GANTB",  "GARC",  "GARV",
    "GLN",    "GGC",    "PALMS",  "HBARNS", "HANKY",  "HGP",    "HASH",   "TOPFA",  "QUARY",  "IWD",   "JTE",
    "JTN",    "JTS",    "JTW",    "JUNIHI", "JUNIHO", "KACC",   "KINC",   "THEA",   "BARRA",  "BRUJA", "PAYAS",
    "LDM",    "LEAFY",  "PROBE",  "LDS",    "LINDEN", "LMEX",   "CHC",    "LFL",    "LSINL",  "LAIR",  "???",
    "VAIR",   "LVA",    "MAR",    "MKT",    "MARKST", "MART",   "HILLP",  "MONT",   "MONINT", "MTCHI", "MUL",
    "MULINT", "NROCK",  "LDOC",   "OCEAF",  "OCTAN",  "OVS",    "OPEN",   "BAYV",   "PALO",   "PARA",  "PILG",
    // Fix from SilentPatch (MIT, by Silent): the scanner names Queens and Temple right. The area sounds are in their
    // names' alphabetical order, and this entry's (115, between Prickle Pine and Randolph Industrial Estate) is Queens,
    // but PC's label here was "????", which no zone has, while Queens's zones (label WESTP) found only the WESTP entry
    // further down, which has no sound, so Queens went unnamed. Temple's zones (label SUN) found the first of two SUN
    // entries, the sound before Temple's: that one is "????" now, so they find the second
    "PINT",   "PLS",    "PRP",    "WESTP",  "RIE",    "RED",    "REDE",   "REDW",   "TOM",    "RIH",   "ROCE",
    "RSE",    "RSW",    "ROD",    "ROY",    "SASO",   "SANB",   "CIVI",   "SMB",    "CREEK",  "SHERR", "SRY",
    "SPIN",   "STAR",   "????",   "SUN",    "BIGE",   "CAM",    "RING",   "ISLE",   "FARM",   "DRAG",  "HIGH",
    "MAKO",   "PANOP",  "PINK",   "PIRA",   "DAM",    "VISA",   "ROBAD",  "UNITY",  "VALLE",  "BLUF",  "MEAD",
    "VERO",   "VIN",    "WHET",   "WWE",    "LIND",   "YBELL",  "YELLOW", "VE",     "LA",     "SF",    "SAN_AND",
    "JEF",    "PER1",   "YBELL1", "YBELL2", "STRIP",  "WESTP",  "CUNTC1", "CUNTC2", "CUNTC3", "KINC1", "KINC2",
    "GARV1",  "GARV2",  "MONT1",  "MTCHI1", "MTCHI2", "MTCHI3", "MTCHI4", "SHACA",  "REST",   "SANB2", "SFBAG1",
    "SFBAG2", "SFBAG3", "LVBAG",  "LBAG1",  "LBAG2",  "LBAG3",  "CONST1",
};
static short gnCrimeAreaSoundLookup[AE_PS_NUM_CRIME_AREAS] = {
    0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,  11,  12,  13,  14,  15,  16,  17,  18,  19,  20,  21,
    22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,
    44,  45,  46,  47,  48,  49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,  65,
    66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  79,  80,  81,  82,  83,  84,  85,  87,  88,  89,
    90,  91,  92,  93,  94,  95,  96,  97,  98,  99,  100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
    112, 113, 114, 115, 116, 117, 118, 119, 120, 121, 122, 123, 124, 125, 126, 127, 129, 130, 131, 132, 133, 134,
    135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149, 150, 151, 152, 153, 154, 155, 156,
    157, 158, 159, 160, 161, 162, 163, 78,  86,  128, -1,  -1,  86,  162, 162, 78,  -1,  3,   3,   3,   72,  72,
    54,  54,  97,  99,  99,  99,  99,  -1,  -1,  129, 31,  31,  31,  90,  88,  88,  88,  78,
};
static Bool8 gbCrimeAreaWithDirectionsLookup[AE_PS_NUM_CRIME_AREAS] = {
    1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0,
    1, 0, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 1, 1, 1, 1, 0,
    1, 0, 1, 0, 1, 1, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 0,
    0, 0, 1, 1, 0, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 1, 1, 1,
    1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// per vehicle audio type for names (AE_VAT_*), its sound in SND_BANK_SCRIPT_SCANNER_VEHICLES (-1: none)
static short gnPlayerVehicleTypeLookup[AE_VAT_END] = {
    34, 0,  47, 44, 49, -1, 56, 17, 20, 30, 31, 57, 2,  25, 52, 36, 27, 7,  39, 6,  11, 51, 14,
    24, 56, 32, 55, 22, 37, 33, 40, 15, 8,  18, 53, 12, 23, 29, 38, 54, 26, 5,  43, 41, 10, 1,
};
static Bool8 gbColouredVehicleTypeLookup[AE_VAT_END] = {
    1, 1, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1, 0, 1,
    0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 1, 1,
};
// per car colour, its sound in SND_BANK_SCRIPT_SCANNER_COLOURS (SND_SCRIPT_SCANNER_COLOURS_*; -1: none)
static short gnPlayerVehicleColourLookup[AE_PS_NUM_COLOURS] = {
    0,  14, 1,  12, 1,  6,  -1, 1,  1,  10, 1,  9,  1,  9,  10, 9,  8,  12, 12, 10, 1,  12, 12, 9, 9,  6,
    9,  9,  1,  9,  6,  12, 1,  9,  10, 9,  6,  8,  10, 1,  6,  6,  12, 12, 12, 12, 10, 8,  10, 9, 9,  8,
    8,  1,  1,  6,  1,  10, 12, 1,  10, 10, 12, 9,  9,  10, 6,  1,  10, 10, 12, 1,  9,  10, 12, 6, 9,  10,
    12, 1,  12, 10, 12, 8,  6,  12, 10, 1,  12, 10, 13, 1,  9,  10, 1,  1,  13, 1,  1,  10, 1,  6, 10, 1,
    10, 9,  1,  10, 10, 9,  6,  9,  1,  6,  8,  12, 1,  12, 10, 6,  10, 12, 9,  6,  12, 1,  11,
};

void CAEPoliceScannerAudioEntity::AddAudioEvent(tAudioEvent AudioEvent, int CrimeType, const CVector &vPosition)
{
    Bool8 bNorthOrSouthUsed = false;
    int i, nPlayer, PlayerVehicleType;
    float fNorthSouthSize, fEastWestSize, fNorthSouthSegmentSize, fCentreY, fEastWestSegmentSize, fCentreX;
    CZone *pZone;
    CPlayerPed *pPlayerPed = NULL;
    CVehicle *pPlayerVehicle;

    tScannerSlot CrimeSlots[AE_PS_NUM_SLOTS] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}};
    tScannerSlot LastSeenSlots[AE_PS_NUM_SLOTS] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}};

    if (AudioEvent != AUDIO_EVENT_CRIME_COMMITTED)
        return;

    if (CrimeType <= CRIME_POSSESSION_GUN || CrimeType >= MAX_CRIMES)
        return;

    CrimeSlots[AE_PS_INSTRUCTION_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
    // A fix of PC's own read past the array (#4427, GTA_FIXES: the wiki's Fixes page). CAEAudioUtility's
    // GetRandomNumberInRange includes its maximum, so PC's 0 to 3 picks index 3 one report in four: on PC that's the
    // array's two padding bytes, 0, so "head to a 10" twice as often; elsewhere whatever the compiler puts after the
    // array. Android's range is 0 to 2, as here
    CrimeSlots[AE_PS_INSTRUCTION_SLOT].SoundID =
        gnCrimeInstructions[CAEAudioUtility::GetRandomNumberInRange(0, AE_PS_NUM_CRIME_INSTRUCTIONS - 1)];
    CrimeSlots[AE_PS_NUMBER_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_NUMBERS;
    CrimeSlots[AE_PS_NUMBER_SLOT].SoundID = gnCrimeNumberLookup[CrimeType];

    pZone = CTheZones::FindSmallestZoneForPosition(&vPosition, true);
    if (!pZone)
        return;

    for (i = 0; i < AE_PS_NUM_CRIME_AREAS; i++)
    {
        if (pZone->TextLabel == *(UInt64 *)gszCrimeAreaNameLookup[i] && gnCrimeAreaSoundLookup[i] >= 0)
        {
            if (gbCrimeAreaWithDirectionsLookup[i])
            {
                fEastWestSize = pZone->x2 - pZone->x1;
                fNorthSouthSize = pZone->y2 - pZone->y1;
                fCentreX = pZone->x1 + fEastWestSize * 0.5f;
                fCentreY = pZone->y1 + fNorthSouthSize * 0.5f;
                fEastWestSegmentSize = fEastWestSize * 0.25f;
                fNorthSouthSegmentSize = fNorthSouthSize * 0.25f;

                if (vPosition.y > fCentreY + fNorthSouthSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_NORTH;
                    bNorthOrSouthUsed = true;
                }
                else if (vPosition.y < fCentreY - fNorthSouthSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT1].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_SOUTH;
                    bNorthOrSouthUsed = true;
                }

                if (vPosition.x > fCentreX + fEastWestSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_EAST;
                }
                else if (vPosition.x < fCentreX - fEastWestSegmentSize)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_WEST;
                }
                else if (!bNorthOrSouthUsed)
                {
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].BankID = SND_BANK_SCRIPT_SCANNER_DIRECTIONS;
                    CrimeSlots[AE_PS_DIRECTION_SLOT2].SoundID = SND_SCRIPT_SCANNER_DIRECTIONS_CENTRAL;
                }
            }

            CrimeSlots[AE_PS_AREA_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_AREAS;
            CrimeSlots[AE_PS_AREA_SLOT].SoundID = gnCrimeAreaSoundLookup[i];

            // PC takes the member's address with no test of the pointer: with no second player, FindPlayerWanted(1)
            // is NULL and the address is the member's offset, which is never this. Forming it is undefined (#4427,
            // msnSan: UBSan, a crime reported in STEAL1), so a player with no wanted record is now skipped
            for (nPlayer = 0; nPlayer < 2; nPlayer++)
            {
                CWanted *pWanted = FindPlayerWanted(nPlayer);
                if (pWanted && &pWanted->m_PoliceScannerAudioEntity == this)
                    pPlayerPed = FindPlayerPed(nPlayer);
            }

            if (pPlayerPed)
            {
                if (pPlayerPed->m_nPedFlags.bInVehicle)
                {
                    pPlayerVehicle = pPlayerPed->m_pMyVehicle;

                    if (pPlayerVehicle)
                    {
                        PlayerVehicleType =
                            pPlayerVehicle->m_VehicleAudioEntity.m_VehicleAudioSetting.VehicleAudioTypeForName;

                        if (PlayerVehicleType >= 0 && PlayerVehicleType < AE_VAT_END &&
                            gnPlayerVehicleTypeLookup[PlayerVehicleType] >= 0)
                        {
                            LastSeenSlots[AE_PS_LAST_SEEN_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                            LastSeenSlots[AE_PS_LAST_SEEN_SLOT].SoundID =
                                SND_SCRIPT_SCANNER_INSTRUCTIONS_SUSPECT_LAST_SEEN;
                            LastSeenSlots[AE_PS_IN_A_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;

                            if (PlayerVehicleType == AE_VAT_MOPED || PlayerVehicleType == AE_VAT_BIKE ||
                                PlayerVehicleType == AE_VAT_QUADBIKE || PlayerVehicleType == AE_VAT_MOWER ||
                                PlayerVehicleType == AE_VAT_BICYCLE || PlayerVehicleType == AE_VAT_TRACTOR)
                                LastSeenSlots[AE_PS_IN_A_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_ON_A;
                            else
                                LastSeenSlots[AE_PS_IN_A_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_IN_A_;

                            if (gbColouredVehicleTypeLookup[PlayerVehicleType])
                            {
                                if (pPlayerVehicle->GetRemapIndex() != -1)
                                {
                                    LastSeenSlots[AE_PS_COLOUR_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_COLOURS;
                                    LastSeenSlots[AE_PS_COLOUR_SLOT].SoundID = SND_SCRIPT_SCANNER_COLOURS_CUSTOM;
                                }
                                else if (pPlayerVehicle->m_colour1 > 0 &&
                                         pPlayerVehicle->m_colour1 < AE_PS_NUM_COLOURS &&
                                         gnPlayerVehicleColourLookup[pPlayerVehicle->m_colour1] >= 0)
                                {
                                    LastSeenSlots[AE_PS_COLOUR_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_COLOURS;
                                    LastSeenSlots[AE_PS_COLOUR_SLOT].SoundID =
                                        gnPlayerVehicleColourLookup[pPlayerVehicle->m_colour1];
                                }
                            }

                            LastSeenSlots[AE_PS_VEHICLE_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_VEHICLES;
                            LastSeenSlots[AE_PS_VEHICLE_SLOT].SoundID = gnPlayerVehicleTypeLookup[PlayerVehicleType];
                        }
                    }
                }
                else if (pPlayerPed->GetPedIntelligence()->GetTaskSwim())
                {
                    LastSeenSlots[AE_PS_LAST_SEEN_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                    LastSeenSlots[AE_PS_LAST_SEEN_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_SUSPECT_LAST_SEEN;
                    LastSeenSlots[AE_PS_VEHICLE_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                    LastSeenSlots[AE_PS_VEHICLE_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_IN_WATER;
                }
                else if (!pPlayerPed->GetPedIntelligence()->GetTaskJetPack())
                {
                    LastSeenSlots[AE_PS_LAST_SEEN_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                    LastSeenSlots[AE_PS_LAST_SEEN_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_SUSPECT_LAST_SEEN;
                    LastSeenSlots[AE_PS_VEHICLE_SLOT].BankID = SND_BANK_SCRIPT_SCANNER_INSTRUCTIONS;
                    LastSeenSlots[AE_PS_VEHICLE_SLOT].SoundID = SND_SCRIPT_SCANNER_INSTRUCTIONS_ON_FOOT;
                }
            }

            PlayPoliceScannerDialogue(CrimeSlots, LastSeenSlots);
            break;
        }
    }
}
