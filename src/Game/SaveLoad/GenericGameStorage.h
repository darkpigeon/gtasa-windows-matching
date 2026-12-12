// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include <windows.h>

// PC's slot strings are a byte a character, not GxtChar: ms_SlotSaveDate's rows are 70 bytes apart (imul 46h), and
// the 560 bytes of it and 2080 of ms_SlotFileName hold 8 slots, not Android's 9
char *GetSavedGameDateAndTime(int SlotNumber);

// the fade after a load (GenericGameStorage.cpp), which Main.cpp's frame loop runs
extern UInt32 TimeToStayFadedBeforeFadeOut;
extern bool JustLoadedDontFadeInYet;
extern bool StillToFadeOut;
extern uint32 TimeStartedCountingForFade;

// the work buffer's size: a save is written and read in pieces this big. PC's is 0xc800 (51200), Android's 65000.
// Name ours, as Android's, not the original's (unconfirmed)
#define SAVE_WORK_BUFFER_SIZE 0xc800

// the save slots (ms_Slots, ms_SlotFileName and ms_SlotSaveDate): PC's 8, Android's 9
#define NUM_SAVE_SLOTS 8  // real name unknown
// a slot's date and time line (ms_SlotSaveDate), and the load file's names (ms_LoadFileName and
// ms_LoadFileNameWithPath), MAX_PATH long as the other file names. (fix) PC's were 100 bytes (Android's MAX_PATH): a
// slot's full name, the user's folder with "\GTASAsf1.b", passed them from a folder of 89 bytes, and
// OpenFileForReading's strcpy and sprintf ran over the names after them
#define SAVE_SLOT_DATE_LENGTH 70  // real name unknown
#define SAVE_FILE_NAME_LENGTH MAX_PATH  // real name unknown
// the mission name a slot shows (CSimpleVariablesSaveStructure's m_MissionName is cut to it), the 0 included
#define SAVE_MISSION_NAME_LENGTH 24  // real name unknown
// the tag ahead of each block ("BLOCK", ms_BlockTagName without its 0), and the checksum at the file's end
#define SAVE_BLOCK_TAG_LENGTH 5  // real name unknown
#define SAVE_CHECKSUM_SIZE 4  // real name unknown
// the radio positions CSimpleVariablesSaveStructure has room for (Android's; nothing here writes them)
#define NUM_SAVED_RADIO_POSITIONS 11  // real name unknown

// DoGameSpecificStuffBeforeSave: the player's health is set to his MaxHealth, but no higher than this, and
// six hours (in game minutes) pass
#define SAVE_PLAYER_HEALTH_CAP 200  // real name unknown
#define SAVE_TIME_PASSED 360  // real name unknown

class CGenericGameStorage
{
public:
    // PC's has no BLOCK_POSTEFFECTS: ReportError's and the loops' tables stop at BLOCK_USER_3DMARKERS (27)
    enum eBlocks
    {
        BLOCK_SIMPLE_VARIABLES,
        BLOCK_SCRIPTS,
        BLOCK_POOLS,
        BLOCK_GARAGES,
        BLOCK_GAMELOGIC,
        BLOCK_PATHS,
        BLOCK_PICKUPS,
        BLOCK_PHONEINFO,
        BLOCK_RESTART,
        BLOCK_RADAR,
        BLOCK_ZONES,
        BLOCK_GANGS,
        BLOCK_CARGENERATORS,
        BLOCK_PEDGENERATORS,
        BLOCK_AUDIOSCRIPTOBJECT,
        BLOCK_PLAYERINFO,
        BLOCK_STATS,
        BLOCK_SETPIECES,
        BLOCK_STREAMING,
        BLOCK_PEDTYPE,
        BLOCK_TAGS,
        BLOCK_IPLS,
        BLOCK_SHOPPING,
        BLOCK_GANGWARS,
        BLOCK_STUNTJUMPS,
        BLOCK_ENTRYEXIT,
        BLOCK_RADIO,
        BLOCK_USER_3DMARKERS,
        BLOCK_NUMBLOCKS,
    };
    enum eSaveLoadError
    {
        SLERROR_SAVE,
        SLERROR_LOAD,
        SLERROR_SYNC,
    };
    static bool GenericSave(int SlotNum);
    static bool GenericLoad(bool &bWrongVersion);
    // PC's takes only the slot (CMenuManager::ProcessFileActions pushes one argument)
    static bool CheckSlotDataValid(int SlotNumber);
    static void DoGameSpecificStuffAfterSucessLoad();
    static uint32 GetCurrentVersionNumber();
    // PC's callers call it directly (Android's wraps _SaveDataToWorkBuffer in a template that copies the data); the
    // name is the asm's
    static bool SaveDataToWorkBuffer(void *pData, int32 SizeOfData);
    // the same: Android's is a template (T *) wrapping _LoadDataFromWorkBuffer, and PC's callers call 5d1300 itself.
    // Not a template, whose instances cl compiles at the unit's end, holding every caller for them, where the original
    // has savegame_overlay.cpp's Loads in place among the Saves (#3750); and not an inline wrapper either, which cl
    // writes out in every unit calling it, where the original has no copy of one (#3901)
    static bool LoadDataFromWorkBuffer(void *pData, int32 SizeOfData);
    static bool CheckDataNotCorrupt(int SlotNumber, char *FileName);
    static char *GetNameOfSavedGame(int SlotNumber);
    // inline (GenericGameStorage.h:140): by value, as Android's; Frontend.cpp's out-of-line copy is 572eb0 (PCSave.cpp's
    // 619020 returns &ms_Slots[i] and is another accessor, not this one)
    static int GetSlot(int32 i) { return ms_Slots[i]; }
    // libGTASA's DWARF declares this (GenericGameStorage.h:141); no libGTASA unit defines it
    static char *GetValidSaveName();
    // inline (GenericGameStorage.h:202, int32 *); PCSave.cpp's out-of-line copy is 619020
    static int32 *GetSlotPC(int slotNum) { return &ms_Slots[slotNum]; }
    // inline (GenericGameStorage.h:203)
    static char *GetSlotFileNamePC(int slotNum) { return ms_SlotFileName[slotNum]; }
    // inline (GenericGameStorage.h:204): libGTASA's GetSavedGameDateAndTime inlines it (GenericGameStorage.cpp:109),
    // and GenericGameStorage.cpp's out-of-line copy is 618cf0
    static char *GetSlotSaveDatePC(int slotNum) { return ms_SlotSaveDate[slotNum]; }
    // in-class bodies at libGTASA's DWARF places (GenericGameStorage.h:211-214 and :215-219, a declaration, braces and a
    // statement each), which nothing has code for, on PC's ms_bFailed. Their IL keeps GenericGameStorage.cpp's
    // Placeable.h GetPosition ahead of matrix.h's precompiled GetTranslate with Draw.h's InitialiseFog (pch7)
    static void SetStorageFailed(bool bFailed) { ms_bFailed = bFailed; }
    static bool GetStorageFailed() { return ms_bFailed; }
    static bool RestoreForStartLoad();
    static void InitNewSettingsAfterLoad();
    static void DoGameSpecificStuffBeforeSave();
    static void MakeValidSaveName(int SlotNumber);
    static void InitRadioStationPositionList();
    static UInt32 GetSavedRadioStationPosition(Int32 i);
    // libGTASA's DWARF declares these (GenericGameStorage.h:146, :192, :193); no libGTASA unit defines them
    static GxtChar *GetSlotSaveDate(int);
    static bool FileIsLoading();
    static float GetPercentageOfFileLoaded();

private:
    // not in the DWARF (friends never are): these read the private statics
    friend char *GetSavedGameDateAndTime(int SlotNumber);
    friend class C_PcSave;
    static UInt32 ms_CheckSum;
    // PC's are 100 bytes (c15fc8 and c15f60, 8-aligned, 0x68 apart), Android's 260
    static char ms_LoadFileName[SAVE_FILE_NAME_LENGTH];
    static char ms_LoadFileNameWithPath[SAVE_FILE_NAME_LENGTH];
    static char ms_ValidSaveName[MAX_PATH];
    static char ms_SaveFileNameJustSaved[MAX_PATH];
    static char ms_BlockTagName[SAVE_BLOCK_TAG_LENGTH + 1];
    // PC has no EndianBuffer: Android's _ms_WorkBuffer is this, under the asm's name
    static uint8 *ms_WorkBuffer;
    static uint32 ms_WorkBufferPos;
    static uint32 ms_WorkBufferSize;
    static s_native ms_FileHandle;
    static UInt32 ms_FilePos;
    static UInt32 ms_FileSize;
    static bool ms_bFailed;
    static bool ms_bLoading;
    static bool OpenFileForReading(char *FileName, UInt32 SlotNumber);
    static bool OpenFileForWriting();
    static bool CloseFile();
    static bool SaveWorkBuffer(bool bWithChecksum);
    static bool LoadWorkBuffer();
    static void ReportError(CGenericGameStorage::eBlocks block, CGenericGameStorage::eSaveLoadError error);
    static int32 ms_Slots[NUM_SAVE_SLOTS];
    static char ms_SlotFileName[NUM_SAVE_SLOTS][MAX_PATH];
    static char ms_SlotSaveDate[NUM_SAVE_SLOTS][SAVE_SLOT_DATE_LENGTH];
};

// ms_Slots' states (anonymous in the DWARF, GenericGameStorage.h:263)
enum
{
    SLOT_FILLED,
    SLOT_FREE,
    SLOT_CORRUPTED,
    SLOT_DATA_OLD,
};

// PC's is 0x138 bytes (C_PcSave::PopulateSlotInfo reads that much): Android's up to the radio positions, then the
// cut-scene message flag, the time of the save (a SYSTEMTIME Android's hasn't) and Android's last four, without its
// menu preferences and CPIndex
class CSimpleVariablesSaveStructure
{
public:
    uint32 m_VersionNumber;  // 0x00
    char m_MissionName[100];  // 0x04: a byte a character, as the 26-byte strncmp reads it
    uint8 m_MissionPackGame;  // 0x68
    int32 m_CurrLevel;  // 0x6c: an eLevelName
    CVector m_CameraPosition;  // 0x70
    UInt32 m_MillisecondsPerGameMinute;  // 0x7c
    UInt32 m_LastClockTick;  // 0x80
    UInt8 m_GameClockMonths;  // 0x84
    UInt8 m_GameClockDays;  // 0x85
    UInt8 m_GameClockHours;  // 0x86
    UInt8 m_GameClockMinutes;  // 0x87
    UInt8 m_CurrentDay;  // 0x88
    UInt8 m_StoredGameClockMonths;  // 0x89
    UInt8 m_StoredGameClockDays;  // 0x8a
    UInt8 m_StoredGameClockHours;  // 0x8b
    UInt8 m_StoredGameClockMinutes;  // 0x8c
    UInt8 m_ClockStored;  // 0x8d
    UInt16 m_PadMode;  // 0x8e
    bool m_bHasPlayerCheated;  // 0x90
    UInt32 m_TimeInMilliseconds;  // 0x94
    float m_TimeScale;  // 0x98
    float m_TimeStep;  // 0x9c
    float m_TimeStepNonClipped;  // 0xa0
    UInt32 m_FrameCounter;  // 0xa4
    UInt16 m_OldWeatherType;  // 0xa8
    UInt16 m_NewWeatherType;  // 0xaa
    UInt16 m_ForcedWeatherType;  // 0xac
    float m_InterpolationValue;  // 0xb0
    Int32 m_WeatherTypeInList;  // 0xb4
    float m_Rain;  // 0xb8
    Int32 m_CarZoom;  // 0xbc
    Int32 m_PedZoom;  // 0xc0
    int32 m_CurrArea;  // 0xc4
    bool m_InvertLook4Pad;  // 0xc8
    Int32 m_ExtraColour;  // 0xcc
    bool m_ExtraColourOn;  // 0xd0
    float m_ExtraColourInter;  // 0xd4
    Int32 m_ExtraColourWeatherType;  // 0xd8
    Int32 m_WaterConfiguration;  // 0xdc
    bool m_bLARiots;  // 0xe0
    bool m_bLARiots_NoPoliceCars;  // 0xe1
    int32 m_MaximumWantedLevel;  // 0xe4: an eWantedLevel
    int32 m_nMaximumWantedLevel;  // 0xe8
    bool8 m_frenchGame;  // 0xec
    bool8 m_germanGame;  // 0xed
    bool8 m_nastyGame;  // 0xee
    UInt32 m_SavedRadioPosition[NUM_SAVED_RADIO_POSITIONS];  // 0xf0: Android's; neither function here writes it
    int8 m_bCineyCamMessageDisplayed;  // 0x11c
    SYSTEMTIME m_SaveTime;  // 0x11e
    int32 m_waypoint_blip;  // 0x130
    bool m_bHasDisplayedPlayerQuitEnterCarHelpText;  // 0x134
    bool m_bTaxiNitroCheat;  // 0x135
    bool m_bPimpCheat;  // 0x136

    void Construct();
    void Extract(uint32 &versionNum);
};

class CDate
{
public:
    UInt32 Sec;
    UInt32 Min;
    UInt32 Hour;
    UInt32 Day;
    UInt32 Month;
    UInt32 Year;
    CDate();
    void PopulateDateFields(const char &SecPara, const char &MinPara, const char &HourPara, const char &DayPara,
                            const char &MonthPara, const short YearPara);
    bool operator<(const CDate &RhsDate) const;
    bool operator>(const CDate &RhsDate) const;
    bool operator==(const CDate &RhsDate) const;
};
