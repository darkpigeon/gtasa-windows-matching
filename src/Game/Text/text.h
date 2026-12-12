// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include <stddef.h>

// a mission text's key stem (MissionTextOffset's KeyStem, CText's LoadedMissionTextName): up to 7 characters and the 0
#define MISSION_TEXT_NAME_LENGTH 8  // real name unknown

// the mission text blocks a GXT's TABL chunk lists (CMissionTextOffsets's OffsetEntries)
#define MAX_MISSION_TEXT_OFFSETS 200  // real name unknown

// the CD error text CText keeps from the GXT's CDERROR (LoadedCDErrorText)
#define CD_ERROR_TEXT_LENGTH 255  // real name unknown

// the GXT's header (two UInt16s, which Load skips) before its first chunk
#define GXT_HEADER_SIZE 4  // real name unknown

// the size CText::Load hands CMissionTextOffsets::Load for the main GXT (ActualFileSize, which it doesn't read)
#define GXT_MAIN_FILE_SIZE 0x58000  // real name unknown

// the text strings the game builds GXT text in (gGxtString, gGxtString2), CText::Get's empty answer
// (GxtErrorString), and GxtCharToAscii's and GxtCharToAsciiForSaveLoad's results
#define GXT_STRING_LENGTH 550  // real name unknown
#define GXT_ERROR_STRING_LENGTH 25  // real name unknown
#define GXT_ASCII_STRING_LENGTH 256  // real name unknown

// PC's text is a byte a character: the labels of the functions here take char * (Pc) where Android's take GxtChar *
class CKeyEntry
{
public:
    char *pData;
    UInt32 TextHashKey;
};

class CKeyArray
{
public:
    CKeyEntry *pBuffer;
    UInt32 Count;

    CKeyArray()
    {
        pBuffer = NULL;
        Count = 0;
    }
    ~CKeyArray() { Unload(); }
    bool8 Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Unload();
    void Update(char *pDataBuffer);
    char *Search(const Char *pSearchKey, Bool8 *bFoundTheText);
    CKeyEntry *BinarySearch(const UInt32 hash_key, CKeyEntry *pBuffer, Int16 StartIndex, Int16 EndIndex);
};

class CData
{
public:
    char *pBuffer;
    Int32 Count;

    CData()
    {
        pBuffer = NULL;
        Count = 0;
    }
    ~CData() { Unload(); }
    bool8 Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Unload();
};

struct MissionTextOffset
{
    char KeyStem[MISSION_TEXT_NAME_LENGTH];
    UInt32 Offset;
};

struct ChunkHeader
{
    char Type[4];
    UInt32 Size;
};

class CMissionTextOffsets
{
public:
    MissionTextOffset OffsetEntries[MAX_MISSION_TEXT_OFFSETS];
    UInt16 NumberOfEntries;

    CMissionTextOffsets() { NumberOfEntries = 0; }
    void Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, int32 ActualFileSize);
};

class CText
{
    CKeyArray KeyArray;
    CData Data;
    CKeyArray MissionTextKeyArray;
    CData MissionTextData;
    UInt8 LanguageCode;
    Bool8 bUsesMultipleTextChunks;
    Bool8 bTextIsLoaded;
    Bool8 bMissionTextIsLoaded;
    Char LoadedMissionTextName[MISSION_TEXT_NAME_LENGTH];
    Char LoadedCDErrorText[CD_ERROR_TEXT_LENGTH];
    CMissionTextOffsets MissionTextOffsets;

    char GetUpperCase(const char C);
    // libGTASA's DWARF declares ChunkLoad, ReloadMissionText and IsJapanese (text.h:137, 148, 153), as Android's text.h
    // does, and no unit of libGTASA defines them; they pay for the count-fragile units' header moves (#3499)
    void ChunkLoad(Char *, UInt32);

public:
    CText();
    ~CText();
    void GetNameOfLoadedMissionText(char *pStringToFill);
    bool8 ReadChunkHeader(ChunkHeader *pHead, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard);
    void Load(bool8 bKeepMissionText);
    void LoadMissionPackText();
    void ReloadMissionText(Int16);
    void LoadMissionText(char *pMissionTextStem);
    void Unload(bool8 bKeepMissionText);
    char *Get(const char *Ident);
    Bool8 IsJapanese();
    bool8 IsBasicTextLoaded() { return bTextIsLoaded; }
    char *GetLoadedCDErrorText() { return LoadedCDErrorText; }
};

// defined in text.cpp
extern CText TheText;
extern "C" char GxtErrorString[GXT_ERROR_STRING_LENGTH];
char *GxtCharToAscii(char *pInString, UInt8 amount_to_shift);
extern "C" char gGxtString[GXT_STRING_LENGTH];
extern "C" char gGxtString2[GXT_STRING_LENGTH];
char *GxtCharToAsciiForSaveLoad(char *pInString);
void TextCopy(char *pOutStr, const char *pInStr);
