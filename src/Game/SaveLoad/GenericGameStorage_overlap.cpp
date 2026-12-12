// the original's file works out Camera.h and handlingMgr.h's constants at startup (850620-8506c0, #383)
#include "../Core/Camera.h"
#include <new>
#include "../Audio/AERadioTrackManager.h"
#include "../Buildings/IplStore.h"
#include "../Control/cheat.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Control/restart.h"
#include "../Control/script.h"
#include "../Control/setpieces.h"
#include "../Control/shopping.h"
#include "../Control/stuntjump.h"
#include "../Control/tag.h"
#include "../Core/FileMgr.h"
#include "../Core/General.h"
#include "../Core/KeyGen.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "pcsave.h"
#include "GenericGameStorage.h"
#include "../Core/Stats.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../FrontEnd/Radar.h"
#include "../Peds/Gangs.h"
#include "../Peds/PedType.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/specialfx.h"
#include "../Vehicles/cargen.h"
#include <stdio.h>
#include <string.h>

// PC's save is always this long (198 KB), the checksum in its last 4 bytes. Our name, not the original's
#define SAVE_FILE_SIZE 0x31800

// (fix) PC wrote a save straight over the slot's file: OpenFileForWriting emptied it ("wb") before a byte of the new
// save was written. A save cut short (the game killed or crashing, the power gone, a full disk) left a short file
// the menu shows as corrupted, and the slot's old save was lost with it. The new save is written to a file of its own
// beside the slot's, which replaces it only once it is whole; one cut short leaves the old save as it was. The file
// itself is PC's, byte for byte. Our name
static char SaveTempName[MAX_PATH + 4];

// the slot's file replaced by the whole new one, or (whole false: the save failed) the new one thrown away. Our name
static bool FinishSaveFile(bool whole, const char *slotFileName)
{
    if (whole && MoveFileExA(SaveTempName, slotFileName,
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;

    DeleteFileA(SaveTempName);
    return false;
}

static void MakeSaveNameSave(char *pName);

// The end is `if (!bCloseSuccess) return false;` with FixPadsAfterSave after it: Android's line table (libGTASA.so) has
// the test at line 392 and FixPadsAfterSave at 395 with one indent, outside the test. Written as
// `if (bCloseSuccess) { FixPadsAfterSave(); return true; } return false;` cl kept the wrong copy of the ms_bFailed exit.
bool CGenericGameStorage::GenericSave(int SlotNum)
{
    CSimpleVariablesSaveStructure simpleVars;

    ms_bFailed = false;

    if (!OpenFileForWriting())
        return false;

    ms_CheckSum = 0;

    for (int32 block = 0; block < BLOCK_NUMBLOCKS; block++)
    {
        if (!SaveDataToWorkBuffer(ms_BlockTagName, SAVE_BLOCK_TAG_LENGTH))
        {
            CloseFile();
            FinishSaveFile(false, ms_ValidSaveName);
            return false;
        }

        switch (block)
        {
        case BLOCK_SIMPLE_VARIABLES:
            simpleVars.Construct();
            ms_bFailed = !SaveDataToWorkBuffer(&simpleVars, sizeof(simpleVars));
            break;
        case BLOCK_SCRIPTS:
            CTheScripts::Save();
            break;
        case BLOCK_POOLS:
            CPools::Save();
            break;
        case BLOCK_GARAGES:
            CGarages::Save();
            break;
        case BLOCK_GAMELOGIC:
            CGameLogic::Save();
            break;
        case BLOCK_PATHS:
            ThePaths.Save();
            break;
        case BLOCK_PICKUPS:
            CPickups::Save();
            break;
        case BLOCK_PHONEINFO:
            break;
        case BLOCK_RESTART:
            CRestart::Save();
            break;
        case BLOCK_RADAR:
            CRadar::Save();
            break;
        case BLOCK_ZONES:
            CTheZones::Save();
            break;
        case BLOCK_GANGS:
            CGangs::Save();
            break;
        case BLOCK_CARGENERATORS:
            CTheCarGenerators::Save();
            break;
        case BLOCK_PEDGENERATORS:
            break;
        case BLOCK_AUDIOSCRIPTOBJECT:
            break;
        case BLOCK_PLAYERINFO:
            CWorld::Players[CWorld::PlayerInFocus].Save();
            break;
        case BLOCK_STATS:
            CStats::Save();
            break;
        case BLOCK_SETPIECES:
            CSetPieces::Save();
            break;
        case BLOCK_STREAMING:
            CStreaming::Save();
            break;
        case BLOCK_PEDTYPE:
            CPedType::Save();
            break;
        case BLOCK_TAGS:
            CTagManager::Save();
            break;
        case BLOCK_IPLS:
            CIplStore::Save();
            break;
        case BLOCK_SHOPPING:
            CShopping::Save();
            break;
        case BLOCK_GANGWARS:
            CGangWars::Save();
            break;
        case BLOCK_STUNTJUMPS:
            CStuntJumpManager::Save();
            break;
        case BLOCK_ENTRYEXIT:
            CEntryExitManager::Save();
            break;
        case BLOCK_RADIO:
            CAERadioTrackManager::Save();
            break;
        case BLOCK_USER_3DMARKERS:
            C3dMarkers::SaveUser3dMarkers();
            break;
        }

        if (ms_bFailed)
        {
            CloseFile();
            FinishSaveFile(false, ms_ValidSaveName);
            return false;
        }
    }

    // PC pads a save to SAVE_FILE_SIZE, writing out whole work buffers until the rest fits in this one
    while (ms_FilePos + ms_WorkBufferPos < SAVE_FILE_SIZE - SAVE_CHECKSUM_SIZE)
    {
        int diff = SAVE_FILE_SIZE - SAVE_CHECKSUM_SIZE - (ms_FilePos + ms_WorkBufferPos);
        if (ms_WorkBufferPos + diff >= SAVE_WORK_BUFFER_SIZE)
        {
            ms_WorkBufferPos = SAVE_WORK_BUFFER_SIZE;
            if (!SaveWorkBuffer(false))
            {
                CloseFile();
                FinishSaveFile(false, ms_ValidSaveName);
                return false;
            }
        }
        else
        {
            ms_WorkBufferPos += diff;
            break;
        }
    }

    if (!SaveWorkBuffer(true))
    {
        CloseFile();
        FinishSaveFile(false, ms_ValidSaveName);
        return false;
    }

    bool bCloseSuccess = CloseFile();

    strncpy(ms_SaveFileNameJustSaved, ms_ValidSaveName, MAX_PATH - 1);

    // (fix) the slot's file replaced by the new save, now that it's whole (SaveTempName above)
    if (!FinishSaveFile(bCloseSuccess, ms_ValidSaveName))
        return false;

    CPad::FixPadsAfterSave();
    return true;
}

bool CGenericGameStorage::GenericLoad(bool &bWrongVersion)
{
    CSimpleVariablesSaveStructure simpleVarsCurrent, simpleVarsToLoad;
    uint32 versionNum;

    bWrongVersion = false;
    ms_bFailed = false;

    ms_CheckSum = 0;

    CCheat::ResetCheats();

    if (!OpenFileForReading(NULL, 0))
        return false;

    ms_bLoading = true;

    char tag[SAVE_BLOCK_TAG_LENGTH];

    for (int32 block = 0; block < BLOCK_NUMBLOCKS; block++)
    {
        if (!LoadDataFromWorkBuffer(tag, SAVE_BLOCK_TAG_LENGTH))
        {
            CloseFile();
            return false;
        }

        if (CGeneral::faststrncmp(tag, ms_BlockTagName, SAVE_BLOCK_TAG_LENGTH) != 0)
        {
            if (block > 0)
                ReportError((eBlocks)(block - 1), SLERROR_SYNC);
            // the simple variables are already applied: put the running game's back
            if (block == BLOCK_SIMPLE_VARIABLES + 1)
                simpleVarsCurrent.Extract(versionNum);
            CloseFile();
            ms_bLoading = false;
            return false;
        }

        switch (block)
        {
        case BLOCK_SIMPLE_VARIABLES:
            simpleVarsCurrent.Construct();
            ms_bFailed = !LoadDataFromWorkBuffer(&simpleVarsToLoad, sizeof(simpleVarsToLoad));
            if (!ms_bFailed)
            {
                simpleVarsToLoad.Extract(versionNum);
                // PC checks no version: the key is made and thrown away, and bWrongVersion stays false
                GetCurrentVersionNumber();
            }
            break;
        case BLOCK_SCRIPTS:
            CTheScripts::Load();
            break;
        case BLOCK_POOLS:
            if (CPools::Load())
                CTheScripts::DoScriptSetupAfterPoolsHaveLoaded();
            break;
        case BLOCK_GARAGES:
            CGarages::Load();
            break;
        case BLOCK_GAMELOGIC:
            CGameLogic::Load();
            break;
        case BLOCK_PATHS:
            ThePaths.Load();
            break;
        case BLOCK_PICKUPS:
            CPickups::Load();
            break;
        case BLOCK_PHONEINFO:
            break;
        case BLOCK_RESTART:
            CRestart::Load();
            break;
        case BLOCK_RADAR:
            CRadar::Load();
            break;
        case BLOCK_ZONES:
            CTheZones::Load();
            break;
        case BLOCK_GANGS:
            CGangs::Load();
            break;
        case BLOCK_CARGENERATORS:
            CTheCarGenerators::Load();
            break;
        case BLOCK_PEDGENERATORS:
            break;
        case BLOCK_AUDIOSCRIPTOBJECT:
            break;
        case BLOCK_PLAYERINFO:
            CWorld::Players[CWorld::PlayerInFocus].Load();
            break;
        case BLOCK_STATS:
            CStats::Load();
            break;
        case BLOCK_SETPIECES:
            CSetPieces::Load();
            break;
        case BLOCK_STREAMING:
            CStreaming::Load();
            break;
        case BLOCK_PEDTYPE:
            CPedType::Load();
            break;
        case BLOCK_TAGS:
            CTagManager::Load();
            break;
        case BLOCK_IPLS:
            CIplStore::Load();
            break;
        case BLOCK_SHOPPING:
            CShopping::Load();
            break;
        case BLOCK_GANGWARS:
            CGangWars::Load();
            break;
        case BLOCK_STUNTJUMPS:
            CStuntJumpManager::Load();
            break;
        case BLOCK_ENTRYEXIT:
            CEntryExitManager::Load();
            break;
        case BLOCK_RADIO:
            CAERadioTrackManager::Load();
            break;
        case BLOCK_USER_3DMARKERS:
            C3dMarkers::LoadUser3dMarkers();
            break;
        }

        if (ms_bFailed)
        {
            ReportError((eBlocks)block, SLERROR_LOAD);
            CloseFile();
            ms_bLoading = false;
            return false;
        }
    }

    ms_bLoading = false;

    if (!CloseFile())
        return false;

    DoGameSpecificStuffAfterSucessLoad();

    return true;
}

// The numbers left bare in this file (#4452) are Android's literals too: ReportError's and GetCurrentVersionNumber's
// text buffers (40, 100), the test that a block read is a whole number of 4 bytes (Android's align4bytes),
// MakeValidSaveName's room for ".b" and its NUL (MAX_PATH - 3), and the GTA_PORT static_asserts' sizes, PC's as its
// saves have them
void CGenericGameStorage::ReportError(eBlocks block, eSaveLoadError error)
{
    char blockName[40];
    char message[100];

    switch (block)
    {
    case BLOCK_SIMPLE_VARIABLES:
        strcpy(blockName, "SIMPLE_VARIABLES");
        break;
    case BLOCK_SCRIPTS:
        strcpy(blockName, "SCRIPTS");
        break;
    case BLOCK_POOLS:
        strcpy(blockName, "POOLS");
        break;
    case BLOCK_GARAGES:
        strcpy(blockName, "GARAGES");
        break;
    case BLOCK_GAMELOGIC:
        strcpy(blockName, "GAMELOGIC");
        break;
    case BLOCK_PATHS:
        strcpy(blockName, "PATHS");
        break;
    case BLOCK_PICKUPS:
        strcpy(blockName, "PICKUPS");
        break;
    case BLOCK_PHONEINFO:
        strcpy(blockName, "PHONEINFO");
        break;
    case BLOCK_RESTART:
        strcpy(blockName, "RESTART");
        break;
    case BLOCK_RADAR:
        strcpy(blockName, "RADAR");
        break;
    case BLOCK_ZONES:
        strcpy(blockName, "ZONES");
        break;
    case BLOCK_GANGS:
        strcpy(blockName, "GANGS");
        break;
    case BLOCK_CARGENERATORS:
        strcpy(blockName, "CAR GENERATORS");
        break;
    case BLOCK_PEDGENERATORS:
        strcpy(blockName, "PED GENERATORS");
        break;
    case BLOCK_AUDIOSCRIPTOBJECT:
        strcpy(blockName, "AUDIO SCRIPT OBJECT");
        break;
    case BLOCK_PLAYERINFO:
        strcpy(blockName, "PLAYERINFO");
        break;
    case BLOCK_STATS:
        strcpy(blockName, "STATS");
        break;
    case BLOCK_SETPIECES:
        strcpy(blockName, "SET PIECES");
        break;
    case BLOCK_STREAMING:
        strcpy(blockName, "STREAMING");
        break;
    case BLOCK_PEDTYPE:
        strcpy(blockName, "PED TYPES");
        break;
    case BLOCK_TAGS:
        strcpy(blockName, "TAGS");
        break;
    case BLOCK_IPLS:
        strcpy(blockName, "IPLS");
        break;
    case BLOCK_SHOPPING:
        strcpy(blockName, "SHOPPING");
        break;
    case BLOCK_GANGWARS:
        strcpy(blockName, "GANGWARS");
        break;
    case BLOCK_STUNTJUMPS:
        strcpy(blockName, "STUNTJUMPS");
        break;
    case BLOCK_USER_3DMARKERS:
        strcpy(blockName, "USER3DMARKERS");
        break;
    }

    // the message is built but never shown; BLOCK_ENTRYEXIT and BLOCK_RADIO have no case, so blockName stays
    // uninitialised for them
    // the original's: saving errors say "Loading sync error" and sync errors "Saving error"
    switch (error)
    {
    case SLERROR_SAVE:
        sprintf(message, "Loading sync error: %s", blockName);
        break;
    case SLERROR_LOAD:
        sprintf(message, "Loading error: %s", blockName);
        break;
    case SLERROR_SYNC:
        sprintf(message, "Saving error: %s", blockName);
        break;
    }
}

bool CGenericGameStorage::SaveDataToWorkBuffer(void *pData, int32 SizeOfData)
{
    if (ms_bFailed)
        return false;

    if (SizeOfData <= 0)
        return true;

    if (ms_WorkBufferPos + SizeOfData > SAVE_WORK_BUFFER_SIZE)
    {
        int32 bufferSpaceLeft = SAVE_WORK_BUFFER_SIZE - ms_WorkBufferPos;

        if (!SaveDataToWorkBuffer(pData, bufferSpaceLeft))
            return false;

        SizeOfData -= bufferSpaceLeft;
        pData = (uint8 *)pData + bufferSpaceLeft;

        if (!SaveWorkBuffer(false))
            return false;
    }

    memcpy(&ms_WorkBuffer[ms_WorkBufferPos], pData, SizeOfData);
    ms_WorkBufferPos += SizeOfData;

    return true;
}

bool CGenericGameStorage::SaveWorkBuffer(bool bWithChecksum)
{
    if (ms_bFailed)
        return false;

    if (ms_WorkBufferPos > 0)
    {
        for (int32 i = 0; i < ms_WorkBufferPos; i++)
            ms_CheckSum += ms_WorkBuffer[i];

        if (bWithChecksum)
        {
            // no room left for the checksum: write this buffer out first
            if (ms_WorkBufferPos > SAVE_WORK_BUFFER_SIZE - SAVE_CHECKSUM_SIZE)
                SaveWorkBuffer(false);

            *(UInt32 *)&ms_WorkBuffer[ms_WorkBufferPos] = ms_CheckSum;
            ms_WorkBufferPos += SAVE_CHECKSUM_SIZE;
        }

        int32 amountWritten = CFileMgr::Write(ms_FileHandle, (char *)ms_WorkBuffer, ms_WorkBufferPos);

        if (CFileMgr::GetErrorReadWrite(ms_FileHandle) || amountWritten != ms_WorkBufferPos)
        {
            // the load codes, on the save path too
            PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_WRITE_ERR);
            if (!CloseFile())
                PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_CLOSE_ERR);

            strncpy(ms_SaveFileNameJustSaved, ms_ValidSaveName, MAX_PATH - 1);
            ms_bFailed = true;
            return false;
        }

        ms_FilePos += ms_WorkBufferPos;
        ms_WorkBufferPos = 0;
    }

    return true;
}

bool CGenericGameStorage::LoadDataFromWorkBuffer(void *pData, int32 SizeOfData)
{
    if (ms_bFailed)
        return false;

    if (SizeOfData <= 0)
        return true;

    if (ms_WorkBufferPos + SizeOfData > ms_WorkBufferSize)
    {
        // A memory-safety fix of PC's own code (#4427, saveA): PC takes what's left of the work buffer as its whole
        // size, SAVE_WORK_BUFFER_SIZE. The file's last piece is shorter (a save is 202,752 bytes, 3 pieces and 49,152),
        // so a read past the file's end, which a count from a broken save asks for, called itself with the same size
        // forever (a stack overflow); and a read longer than a piece copied past the work buffer. What's left is the
        // piece's own size here, a longer read goes on piece by piece, and the end of the file fails the load
        int32 bufferSpaceLeft = ms_WorkBufferSize - ms_WorkBufferPos;

        if (!LoadDataFromWorkBuffer(pData, bufferSpaceLeft))
            return false;

        SizeOfData -= bufferSpaceLeft;
        pData = (uint8 *)pData + bufferSpaceLeft;

        if (!LoadWorkBuffer())
        {
            ms_bFailed = true;
            return false;
        }
        return LoadDataFromWorkBuffer(pData, SizeOfData);
    }

    memcpy(pData, &ms_WorkBuffer[ms_WorkBufferPos], SizeOfData);
    ms_WorkBufferPos += SizeOfData;

    return true;
}

bool CGenericGameStorage::LoadWorkBuffer()
{
    if (ms_bFailed)
        return false;

    UInt32 SizeOfData;

    if (ms_FilePos + SAVE_WORK_BUFFER_SIZE > ms_FileSize)
        SizeOfData = ms_FileSize - ms_FilePos;
    else
        SizeOfData = SAVE_WORK_BUFFER_SIZE;

    if (SizeOfData <= 0)
        return false;

    // Android's align4bytes
    if (SizeOfData != ((SizeOfData + 3) & ~3))
        return false;

    {
        int32 AmountRead = CFileMgr::Read(ms_FileHandle, (char *)ms_WorkBuffer, SizeOfData);

        if (CFileMgr::GetErrorReadWrite(ms_FileHandle) || AmountRead != SizeOfData)
        {
            PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_READ_ERR);
            if (!CloseFile())
                PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_CLOSE_ERR);

            ms_bFailed = true;
            return false;
        }
    }

    ms_FilePos += SizeOfData;
    ms_WorkBufferSize = SizeOfData;
    ms_WorkBufferPos = 0;

    return true;
}

bool CGenericGameStorage::OpenFileForReading(char *FileName, UInt32 SlotNumber)
{
    if (FileName)
    {
        // (fix) bounded: SAVE_FILE_NAME_LENGTH
        strncpy(ms_LoadFileName, FileName, sizeof(ms_LoadFileName) - 1);
        ms_LoadFileName[sizeof(ms_LoadFileName) - 1] = '\0';
        snprintf(ms_LoadFileNameWithPath, sizeof(ms_LoadFileNameWithPath), "%s%i%s", DefaultPCSaveFileName,
                 SlotNumber + 1, ".b");
    }

    ms_FileHandle = CFileMgr::OpenFile(ms_LoadFileName, "rb");

    if (ms_FileHandle == 0)
    {
        PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_OPEN_ERR);
        return false;
    }

    ms_FileSize = CFileMgr::GetTotalSize(ms_FileHandle);

    ms_FilePos = 0;
    ms_WorkBufferPos = ms_WorkBufferSize = SAVE_WORK_BUFFER_SIZE;

    if (ms_WorkBuffer == NULL)
        ms_WorkBuffer = new uint8[SAVE_WORK_BUFFER_SIZE + 1];

    return true;
}

bool CGenericGameStorage::OpenFileForWriting()
{
    // (fix) PC opened the slot's own file: the save goes to a file beside it first (SaveTempName above)
    sprintf(SaveTempName, "%s.tmp", ms_ValidSaveName);
    ms_FileHandle = CFileMgr::OpenFile(SaveTempName, "wb");
    if (ms_FileHandle == 0)
    {
        PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_OPEN_ERR);
        return false;
    }

    ms_FilePos = 0;
    ms_WorkBufferPos = 0;

    if (ms_WorkBuffer == NULL)
        ms_WorkBuffer = new uint8[SAVE_WORK_BUFFER_SIZE + 1];

    return true;
}

bool CGenericGameStorage::CloseFile()
{
    if (ms_WorkBuffer)
    {
        delete[] ms_WorkBuffer;
        ms_WorkBuffer = NULL;
    }

    // (fix) PC closed ms_FileHandle again when a failed write or read had closed it already: SaveWorkBuffer and
    // LoadWorkBuffer close the file on an error, then GenericSave and GenericLoad close it on their way out. A save to a
    // full disk closed the same FILE twice, which frees it twice (glibc aborts the game). The handle is cleared once
    // closed, and closing it again does nothing
    if (ms_FileHandle == 0)
        return true;

    s_native file = ms_FileHandle;
    ms_FileHandle = 0;

    if (CFileMgr::CloseFile(file) != 0)
        return false;
    return true;
}

bool CGenericGameStorage::CheckSlotDataValid(int SlotNumber)
{
    char fileName[MAX_PATH];

    PcSaveHelper.GenerateGameFilename(SlotNumber, fileName);

    if (CheckDataNotCorrupt(SlotNumber, fileName))
    {
        CStreaming::DeleteAllRwObjects();
        return true;
    }

    PcSaveHelper.SetErrorCode(LOAD_NOT_SUCCESS_FILE_CORRUPT);
    return false;
}

static void MakeSaveNameSave(char *pName)
{
    while (*pName != '\0' && *pName != '\n')
    {
        if (*pName == '?')
            *pName = ' ';
        pName++;
    }
}

void CGenericGameStorage::MakeValidSaveName(int SlotNumber)
{
    char BuildSaveName[MAX_PATH];

    BuildSaveName[0] = '\0';

    snprintf(BuildSaveName, sizeof(BuildSaveName), "%s%i", DefaultPCSaveFileName, SlotNumber + 1);  // (fix) bounded

    if (strlen(BuildSaveName) >= MAX_PATH - 3)
        BuildSaveName[MAX_PATH - 3] = '\0';

    strcat(BuildSaveName, ".b");

    strcpy(ms_ValidSaveName, BuildSaveName);

    MakeSaveNameSave(ms_ValidSaveName);
}

char *CGenericGameStorage::GetNameOfSavedGame(int SlotNumber)
{
    return ms_SlotFileName[SlotNumber];
}

uint32 CGenericGameStorage::GetCurrentVersionNumber()
{
    char versionStr[40];

    // PC's version is the key of the build's date and time: the original used __DATE__ and __TIME__, and these literals
    // are the original build's values (no redefinition of the macros or other system for them; maintainer, #3296,
    // closing #775)
    sprintf(versionStr, "%s%s", "Apr 28 2005", "10:28:55");

    return CKeyGen::GetKey(versionStr);
}

bool CGenericGameStorage::CheckDataNotCorrupt(int SlotNumber, char *FileName)
{
    int32 OurCheckSum = 0;
    int32 RealCheckSum;
    int32 i;
    bool bFailed = false;

    ms_bFailed = false;

    if (!OpenFileForReading(FileName, SlotNumber))
        return false;

    while (LoadWorkBuffer())
    {
        for (i = 0; i < ms_WorkBufferSize; i++)
            OurCheckSum += ms_WorkBuffer[i];
    }

    if (PcSaveHelper.GetErrorCode() != NO_ERR_SUCCESS)
        bFailed = true;

    // the file's last four bytes are the checksum of all the bytes before them: take them out of the sum.
    // (fix) PC tested only the last buffer's size, which OpenFileForReading sets to a whole buffer before any read: a
    // file with nothing in it (an empty or not 4-byte aligned first buffer: a save made on a full disk by PC's exe,
    // which emptied the slot's file before writing) read no buffer, and its "checksum" was compared with whatever the
    // fresh work buffer held. Zeroed memory passed, so the menu listed the empty file as a good save and loading it
    // started a new game. A file of which no buffer was read is corrupted
    if (ms_FilePos == 0 || ms_WorkBufferSize < SAVE_CHECKSUM_SIZE)
        bFailed = true;

    if (bFailed)
    {
        CloseFile();
        return false;
    }

    RealCheckSum = *(int32 *)&ms_WorkBuffer[ms_WorkBufferSize - SAVE_CHECKSUM_SIZE];

    for (i = 1; i <= SAVE_CHECKSUM_SIZE; i++)
        OurCheckSum -= ms_WorkBuffer[ms_WorkBufferSize - i];

    CloseFile();

    if (OurCheckSum == RealCheckSum)
        return true;
    return false;
}

// the ports read and write PC's saves (#4421, #4468): the simple variables open each one, with a SYSTEMTIME at 0x11e
// (16 bytes of WORDs; a platform layer that defines its own must keep that)
static_assert(sizeof(SYSTEMTIME) == 0x10, "SYSTEMTIME is 0x10 bytes in PC's saves");
static_assert(sizeof(CSimpleVariablesSaveStructure) == 0x138, "CSimpleVariablesSaveStructure is 0x138 bytes in PC's saves");
