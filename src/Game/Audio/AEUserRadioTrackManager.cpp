// PC only: the user track player (the asm's userTracksStuff, b6b970), which scans "User Tracks" in My Documents into
// sa-ufiles.dat (the paths) and sa-utrax.dat (where each one is in it), and makes a decoder for one. Written from the
// asm. The member names are what the labels and the other files' declarations already call them.
// The file is named after libGTASA's AEUserRadioTrackManager.cpp, a unit with no code and only the C library's types in
// its DWARF, as AEPCBankLoader.cpp's and AEPCTrackLoader.cpp's are (#3751), so all of it is under a PC define. The
// original's objects sort in plain ASCII order within a folder, and this object's code (4f2ee0), .rdata (860178), EH
// tables (8934e4), .data (8cbab8), .bss (b6b96c) and initialisers (84cd40) all sit between AETwinLoopSoundManager.cpp's
// and AEVehicleAudioEntity.cpp's, where that name sorts (#3750, nam). The class keeps the asm's name: PC's isn't known.
#include <windows.h>
// the original's file defines ShlGuid.h's 145 GUIDs (isguids.h's three among them) at 860178-860a88, after the
// Windows Media ones and before its strings, in its .rdata's run: ShlGuid.h read under INITGUID gives exactly those,
// in that order (cl emits the later definitions first, so it comes ahead of wmsdk.h), and ShlObj.h reads it only
// without INITGUID, so it comes before that. DirectInput's GUIDs aren't in the run (the original has them at 858634,
// among the first objects' data), so dinput.h, which Frontend.h reads through controllerconfig.h, was read before
// INITGUID. Uuid.lib's shguids.obj has the same GUIDs, which LINK would pull and put among the libraries' data
#include "../FrontEnd/Frontend.h"
// the Linux port has no shell links or Windows Media: its decoders are port/linux/audio/usertracks_ffmpeg.cpp's
#ifndef PLATFORM_LINUX
#include <initguid.h>
#include <shlguid.h>
#include <shlobj.h>
#endif
#include <stdio.h>
#include <string.h>
#include <vector>
#include "AEAudioUtility.h"
#include "AEDataStream.h"
#include "AEStreamingDecoder.h"
#include "AEWaveDecoder.h"
#include "../RwStuff/MemoryMgr.h"
// the original's file works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (84cd40, #383): its 0.005 at 85f43c comes
// after AETwinLoopSoundManager.cpp's .rdata and before this file's Windows Media GUIDs, and its store, b6b96c, right
// before userTracksStuff
#include "../Core/Camera.h"
#include "AEUserRadioTrackManager.h"
#include "AEVorbisDecoder.h"
#include "AudioFileQT.h"

#include "AEWMADecoder.h"

// the file types InitializeUtrax knows by their extension, and how deep writeSaUtraxDat follows folders. Real names
// unknown: Android has no user tracks
#define NUM_USER_TRACK_FILE_TYPES 8  // real name unknown
#define USER_TRACKS_MAX_FOLDER_DEPTH 15  // real name unknown

// The numbers left bare in this file (#4452): an extension's 8 bytes, and the paths' room for what's appended (6
// and 15 bytes, enough for "\\*.*" and "\\User Tracks\\" as the code writes them, and the terminator)
struct tUserTrackFileType
{
    char m_Extension[8];
    Int32 m_nType;
};

// 8cbb28: an mp3 is QuickTime's, or Windows Media's without it (InitializeUtrax)
tUserTrackFileType audioFileTypes[NUM_USER_TRACK_FILE_TYPES] = {
    {".ogg", USER_TRACK_OGG},       {".mp3", USER_TRACK_QUICKTIME}, {".wav", USER_TRACK_WAV},
    {".wma", USER_TRACK_WMA},       {".wmv", USER_TRACK_WMA},       {".aac", USER_TRACK_QUICKTIME},
    {".m4a", USER_TRACK_QUICKTIME}, {".mov", USER_TRACK_QUICKTIME},
};

void CUserTracksStuff::SetScanState(Int32 state)
{
    m_nScanState = state;
}

// FileMgr.h isn't in the unit's precompiled header (precompiled_vtimer.h): its line is where the original's run has
// CFileMgr::GetCurrentDirectory's copy (4f2f70), after this file's first function. Parsed after windows.h, its own
// #undef of GetCurrentDirectory runs here. A build that reads FileMgr.h before windows.h (tools/modern.py's forced
// precompiled.h) skips that #undef, and windows.h's macro would make CFileMgr::GetCurrentDirectory GetCurrentDirectoryA,
// so the file has its own as well (it calls the A functions by name; #4459)
#undef GetCurrentDirectory
#include "../Core/FileMgr.h"

#include "../win/osw.h"

// A fix of PC's own bug (#4427). The stream thread (CreateDecoder and GetTrackPath) and the scan's thread
// (writeUtraxThread) reached the tracks files by moving the process's current folder to the user's folder
// (CFileMgr::SetDirMyDocuments), opening them by their bare names, and moving it back to the game's (SetDir("")). The
// current folder is one for the whole process (Windows' SetCurrentDirectory as much as chdir), and the game's thread
// moves it for its own loads (LOAD_MISSION_TEXT's TEXT, the decision makers, DATA, the user folder). If it moved in
// between, the other thread's open missed: a user track didn't play (the radio skips to an advert), or the scan wrote
// its sa-ufiles.dat and sa-utrax.dat into the game's folder and InitializeUtrax found no tracks. The scan also built
// the "User Tracks" path from CFileMgr's current folder name, which the game's thread rewrites: sized for one name and
// copied from another, the copy could run past its heap block. The other way round, those threads' moves took the
// game's thread out of its folder in the middle of its own load, which then failed (as CAETrackLoader::GetDataStream's
// did, #5463). Here those threads open the files by their full paths and leave the current folder alone. The user's
// folder is taken once, on the game's thread, before either thread starts: by InitializeUtrax, which the audio's
// start-up calls before it starts the stream thread, or by the first scan's start
static char gUserFilesFolder[MAX_PATH];  // the fix's own

// the user's folder ("GTA San Andreas User Files"), without a separator at the end. PC's InitUserDirectories gave "data"
// when the registry had no documents folder, which PC's SetDirMyDocuments then took from the game's folder; the
// Windows exes' now give a full name (#4427, wdatA), but a relative one is still taken from the game's folder
static const char *UserFilesFolder()
{
    if (!gUserFilesFolder[0])
    {
        const char *pFolder = InitUserDirectories();

        if (pFolder[0] != '\\' && pFolder[0] != '/' && !(pFolder[0] && pFolder[1] == ':'))
            strcpy(gUserFilesFolder, CFileMgr::GetRootDirectory());
        strncat(gUserFilesFolder, pFolder, sizeof(gUserFilesFolder) - strlen(gUserFilesFolder) - 1);
    }
    return gUserFilesFolder;
}

// a new[] copy of the full path of pName in the user's folder
static char *UserFilePath(const char *pName)
{
    char *pPath = new char[lstrlenA(UserFilesFolder()) + lstrlenA(pName) + 2];

    lstrcpyA(pPath, UserFilesFolder());
    lstrcatA(pPath, "\\");
    lstrcatA(pPath, pName);
    return pPath;
}

// A fix of PC's own bug (#4427). PC's scan wrote sa-ufiles.dat and then sa-utrax.dat straight over the last scan's,
// and nothing stopped it when the game quit. A quit in the middle of it (the menu's Quit after leaving the scan's
// screen, the window closed, a logout's SIGTERM; or the game killed or crashing) left sa-ufiles.dat cut short beside
// the last scan's sa-utrax.dat, whose tracks past its end were read as garbage paths and never played, until the next
// scan. Here the scan writes both to files of their own beside them, which replace them only once both are whole, and
// the game's end stops a scan still running and waits a moment for its thread (Func4f2fb0). A stopped scan leaves the
// last one's files as they were. The files are PC's, byte for byte
static volatile bool gbStopScan;  // the fix's own
#define USER_TRACKS_SCAN_STOP_WAIT 5000  // the fix's own: how long the game's end waits for a stopped scan, in ms

// the fix's own: the last scan's files replaced by the new, whole ones, or (whole false) the new ones thrown away. The
// old sa-utrax.dat goes first, so that a stop between the two moves leaves no tracks rather than its tracks over the
// new sa-ufiles.dat
static bool ReplaceScanFiles(bool whole)
{
    char *pFiles = UserFilePath("sa-ufiles.dat");
    char *pFilesTemp = UserFilePath("sa-ufiles.dat.tmp");
    char *pTracks = UserFilePath("sa-utrax.dat");
    char *pTracksTemp = UserFilePath("sa-utrax.dat.tmp");
    bool bReplaced = false;

    if (whole)
    {
        DeleteFileA(pTracks);
        bReplaced = MoveFileExA(pFilesTemp, pFiles, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) &&
                    MoveFileExA(pTracksTemp, pTracks, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
    if (!bReplaced)
    {
        DeleteFileA(pFilesTemp);
        DeleteFileA(pTracksTemp);
    }
    delete[] pFiles;
    delete[] pFilesTemp;
    delete[] pTracks;
    delete[] pTracksTemp;
    return bReplaced;
}

CUserTracksStuff::CUserTracksStuff()
{
    m_pTrackInfo = NULL;
    m_bTracksLoaded = false;
    m_bInitialised = false;
    m_nNumTracks = 0;
    m_nScanState = USER_TRACKS_SCAN_IDLE;
}

CUserTracksStuff userTracksStuff;

CUserTracksStuff::~CUserTracksStuff()
{
}

// AudioEngine's Shutdown calls it
void CUserTracksStuff::Func4f2fb0()
{
    // the fix's (see gbStopScan): a scan still running stops at its next file, and the game waits for its thread
    if (m_nScanState == USER_TRACKS_SCAN_RUNNING)
    {
        gbStopScan = true;
        WaitForSingleObject(m_hThread, USER_TRACKS_SCAN_STOP_WAIT);
    }
    if (m_bTracksLoaded && m_pTrackInfo)
        CMemoryMgr::Free(m_pTrackInfo);
    unloadWmvcore();
    unloadQuickTime();
}

// defined ahead of readSaUtraxDat, which it calls: the forward call holds it to cl 13's second pass, and the original
// has it there, after the first run of the std copies (4f3360-4f35a0) and with CreateDecoder, not right after
// SetLastTrackID (#3750, std)
bool CUserTracksStuff::InitializeUtrax()
{
    UserFilesFolder();  // taken here, on the game's thread, before the stream thread reads it (see above)
    m_bTracksLoaded = m_bInitialised = readSaUtraxDat();
    for (Int32 i = 0; i < NUM_USER_TRACK_TYPES; i++)
        m_bDecoderAvailable[i] = false;
    m_bDecoderAvailable[USER_TRACK_OGG] = true;
    m_bDecoderAvailable[USER_TRACK_WAV] = true;
    m_bDecoderAvailable[USER_TRACK_WMA] = loadWmvcore();
    m_bDecoderAvailable[USER_TRACK_QUICKTIME] = loadQuickTime();
    if (!m_bDecoderAvailable[USER_TRACK_QUICKTIME])
        audioFileTypes[1].m_nType = USER_TRACK_WMA;
    return true;
}

bool CUserTracksStuff::readSaUtraxDat()
{
    CFileMgr::SetDirMyDocuments();
    s_native file = CFileMgr::OpenFile("sa-utrax.dat", "rb");
    CFileMgr::SetDir("");
    // the ports': a FILE pointer above 2 GB (on 32-bit Linux, one from a thread's malloc arena: the stream thread's) is
    // negative as an s_native; PC's heap is below it
    if (!file)
        return false;

    Int32 size = CFileMgr::GetTotalSize(file);

    if (size == 0)
    {
        CFileMgr::CloseFile(file);
        return false;
    }
    // A fix of PC's own bug (#4427): PC took the tracks as the file had them. A damaged sa-utrax.dat (changed by
    // another tool, or beside an sa-ufiles.dat cut short by a crash or a full disk) gave a type past
    // m_bDecoderAvailable, which CreateDecoder reads on the stream thread (a crash when the radio picked a user
    // track), and a path's length or offset that GetTrackPath allocated and read with (a negative length ran its read
    // past the path's block). The tracks are taken up to the first that a scan can't have written (no path, a path
    // outside sa-ufiles.dat, or a type the scan doesn't give); with none, there are no tracks, as with no file, until
    // the next scan. PC's whole tracks of a scan are all taken, as before
    tUserTrackInfo *pTrackInfo = size > 0 ? (tUserTrackInfo *)CMemoryMgr::Malloc(size, 0) : NULL;
    UInt32 numTracks = 0;

    if (pTrackInfo && CFileMgr::Read(file, (char *)pTrackInfo, size) == size)
    {
        char *pFilesPath = UserFilePath("sa-ufiles.dat");
        s_native files = CFileMgr::OpenFile(pFilesPath, "rb");
        delete[] pFilesPath;
        Int32 filesSize = files ? CFileMgr::GetTotalSize(files) : 0;
        if (files)
            CFileMgr::CloseFile(files);
        while (numTracks < (UInt32)size / sizeof(tUserTrackInfo))
        {
            const tUserTrackInfo &Info = pTrackInfo[numTracks];
            if (Info.m_nPathOffset < 0 || Info.m_nPathLength <= 0 ||
                Info.m_nPathLength > filesSize - Info.m_nPathOffset || Info.m_nType <= USER_TRACK_NONE ||
                Info.m_nType >= NUM_USER_TRACK_TYPES)
                break;
            numTracks++;
        }
    }
    CFileMgr::CloseFile(file);
    if (numTracks == 0)
    {
        if (pTrackInfo)
            CMemoryMgr::Free(pTrackInfo);
        return false;
    }
    m_nNumTracks = numTracks;
    m_pTrackInfo = pTrackInfo;
    return true;
}

// a new[] copy of the track's path, or NULL
char *CUserTracksStuff::GetTrackPath(Int32 TrackID)
{
    if (TrackID >= m_nNumTracks)
        return NULL;

    // the stream thread's: by its full path, without moving the current folder (see UserFilesFolder)
    char *pFilesPath = UserFilePath("sa-ufiles.dat");
    s_native file = CFileMgr::OpenFile(pFilesPath, "rb");
    delete[] pFilesPath;
    if (!file)  // as in readSaUtraxDat
        return NULL;

    char *pPath = new char[m_pTrackInfo[TrackID].m_nPathLength + 1];

    CFileMgr::Seek(file, m_pTrackInfo[TrackID].m_nPathOffset, SEEK_SET);
    Int32 read = CFileMgr::Read(file, pPath, m_pTrackInfo[TrackID].m_nPathLength);
    CFileMgr::CloseFile(file);
    // (fix) no path when sa-ufiles.dat is shorter than the track says (changed since readSaUtraxDat checked it): PC
    // took the bytes the read left as they were
    if (read != m_pTrackInfo[TrackID].m_nPathLength)
    {
        delete[] pPath;
        return NULL;
    }
    pPath[m_pTrackInfo[TrackID].m_nPathLength] = '\0';
    return pPath;
}

// where a shortcut goes, a new[] copy, or NULL
char *CUserTracksStuff::RetrievePathFromShortcutFile(const char *pShortcut)
{
#if defined(PLATFORM_LINUX)
    // the Linux port has no shell links: a symbolic link in "User Tracks" stands for a shortcut, and the scan follows
    // it as a file or folder (the port's FindFirstFileA and GetFileAttributesA see through it)
    return NULL;
#else
    IShellLinkA *pShellLink;
    IPersistFile *pPersistFile;
    WIN32_FIND_DATAA FindData;
    WCHAR WidePath[MAX_PATH];

    if (FAILED(CoCreateInstance(CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, IID_IShellLinkA, (void **)&pShellLink)))
        return NULL;
    if (FAILED(pShellLink->QueryInterface(IID_IPersistFile, (void **)&pPersistFile)))
    {
        pShellLink->Release();
        return NULL;
    }
    MultiByteToWideChar(CP_ACP, 0, pShortcut, -1, WidePath, MAX_PATH);
    if (FAILED(pPersistFile->Load(WidePath, STGM_READ)))
    {
        pPersistFile->Release();
        pShellLink->Release();
        return NULL;
    }

    char *pPath = new char[MAX_PATH];
    HRESULT Result = pShellLink->GetPath(pPath, MAX_PATH, &FindData, SLGP_SHORTPATH);

    pPersistFile->Release();
    pShellLink->Release();
    return SUCCEEDED(Result) ? pPath : NULL;
#endif
}

Int32 CUserTracksStuff::getAudioFileTypeByName(const char *pName)
{
    const char *pExtension = strrchr(pName, '.');

    if (!pExtension)
        return USER_TRACK_NONE;
    for (UInt32 i = 0; i < NUM_USER_TRACK_FILE_TYPES; i++)
    {
        if (!_stricmp(audioFileTypes[i].m_Extension, pExtension))
            return audioFileTypes[i].m_nType;
    }
    return USER_TRACK_NONE;
}

// the next track by the play mode, or -1
Int32 CUserTracksStuff::GetNextTrackID()
{
    if (m_nNumTracks == 0)
        return -1;

    switch (FrontEndMenuManager.m_PrefsPlayMode)
    {
    case AE_PLAY_MODE_RADIO:
    case AE_PLAY_MODE_RANDOM:
    {
        Int32 TrackID;

        do
            TrackID = CAEAudioUtility::GetRandomNumberInRange(0, m_nNumTracks - 1);
        while (m_nNumTracks > 1 && TrackID == FrontEndMenuManager.m_PrefsLastUserTrackID);
        FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
        return TrackID;
    }
    case AE_PLAY_MODE_SEQUENTIAL:
        FrontEndMenuManager.m_PrefsLastUserTrackID = (FrontEndMenuManager.m_PrefsLastUserTrackID + 1) % m_nNumTracks;
        return FrontEndMenuManager.m_PrefsLastUserTrackID;
    }
    return -1;
}

bool CUserTracksStuff::IsShortcutFile(const char *pName)
{
    const char *pExtension = strrchr(pName, '.');

    if (pExtension && !_stricmp(pExtension, ".lnk"))
        return true;
    return false;
}

void CUserTracksStuff::CancelScan()
{
    TerminateThread(m_hThread, 0);
    // (fix) nothing deleted when the user's folder isn't there: PC deleted the current folder's, the game's
    // (CFileMgr::SetDirMyDocuments)
    if (CFileMgr::SetDirMyDocuments())
    {
        DeleteFileA("sa-ufiles.dat");
        DeleteFileA("sa-utrax.dat");
    }
    CFileMgr::SetDir("");
    m_nScanState = USER_TRACKS_SCAN_IDLE;
}

Int8 CUserTracksStuff::GetPlayMode()
{
    return FrontEndMenuManager.m_PrefsPlayMode;
}

void CUserTracksStuff::SetLastTrackID(Int32 TrackID)
{
    if (TrackID != -1)
        FrontEndMenuManager.m_PrefsLastUserTrackID = TrackID;
}

// a decoder for one of the tracks, or NULL
CAEStreamingDecoder *CUserTracksStuff::CreateDecoder(Int32 TrackID)
{
    if (!m_bTracksLoaded)
        return NULL;
    // PC's media scan at startup (AEAudioHardwarePC.cpp's, with the auto scan on) runs before InitializeUtrax, which is
    // what gives .mp3 to Windows Media when QuickTime isn't there, so that scan types an .mp3 QuickTime's and, without
    // QuickTime, it's never played (only a scan from the menu, after InitializeUtrax, types it Windows Media's): such a
    // track's type is taken again from its extension, as the table now has it
    if (TrackID >= 0 && TrackID < m_nNumTracks && m_pTrackInfo[TrackID].m_nType == USER_TRACK_QUICKTIME &&
        !m_bDecoderAvailable[USER_TRACK_QUICKTIME])
    {
        char *pTypePath = GetTrackPath(TrackID);

        if (pTypePath)
        {
            m_pTrackInfo[TrackID].m_nType = getAudioFileTypeByName(pTypePath);
            delete[] pTypePath;
        }
    }
    if (TrackID < 0 || TrackID >= m_nNumTracks || !m_bDecoderAvailable[m_pTrackInfo[TrackID].m_nType])
        return NULL;

    char *pPath = GetTrackPath(TrackID);

    if (!pPath)
        return NULL;
    CAEStreamingDecoder *pDecoder = NULL;

    if (m_pTrackInfo[TrackID].m_nType == USER_TRACK_QUICKTIME)
        pDecoder = new CAudioFileQT(pPath, TrackID);
    else
    {
        CAEDataStream *pStream = new CAEDataStream(TrackID, pPath, 0, 0, false);

        if (!pStream)
            return NULL;

        // the stream thread's: the scan wrote full paths (from the user's folder, or a shortcut's target), so the
        // open needs no current folder (see UserFilesFolder)
        bool bInitialised = pStream->Initialise();
        if (!bInitialised)
        {
            delete pStream;
            return NULL;
        }

        switch (m_pTrackInfo[TrackID].m_nType)
        {
        case USER_TRACK_OGG:
            pDecoder = new CAEVorbisDecoder(pStream, true);
            break;
        case USER_TRACK_WAV:
            pDecoder = new CAEWaveDecoder(pStream);
            break;
        case USER_TRACK_WMA:
            pDecoder = new CAEWMADecoder(pStream);
            break;
        }
        if (!pDecoder)
            delete pStream;
    }
    return pDecoder;
}

// writes the paths of the tracks in a folder, and in the folders in it, to sa-ufiles.dat, and adds a
// tUserTrackInfo for each one to pTracks; the shortcuts in "User Tracks" itself are followed. The number of tracks
Int32 CUserTracksStuff::writeSaUtraxDat(char *pPath, std::vector<tUserTrackInfo *> *pTracks, s_native file,
                                        Int32 *pOffset, Int32 depth)
{
    WIN32_FIND_DATAA FindData;

    if (depth >= USER_TRACKS_MAX_FOLDER_DEPTH)
        return 0;

    char *pSearch = new char[lstrlenA(pPath) + 6];

    lstrcpyA(pSearch, pPath);
    lstrcatA(pSearch, "\\*.*");
    Int32 numTracks = 0;
    HANDLE hFind = FindFirstFileA(pSearch, &FindData);
    delete[] pSearch;
    if (hFind != INVALID_HANDLE_VALUE)
    {
    do
    {
        if (FindData.cFileName[0] == '.')
            continue;
        if (FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            char *pFolder = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pFolder, pPath);
            lstrcatA(pFolder, "\\");
            lstrcatA(pFolder, FindData.cFileName);
            numTracks += writeSaUtraxDat(pFolder, pTracks, file, pOffset, depth + 1);
            delete[] pFolder;
        }
        else if (depth == 0 && IsShortcutFile(FindData.cFileName))
        {
            char *pShortcut = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pShortcut, pPath);
            lstrcatA(pShortcut, "\\");
            lstrcatA(pShortcut, FindData.cFileName);
            char *pTarget = RetrievePathFromShortcutFile(pShortcut);
            delete[] pShortcut;
            if (!pTarget)
                continue;

            DWORD attributes = GetFileAttributesA(pTarget);

            if (attributes != INVALID_FILE_ATTRIBUTES)
            {
                // the folder falls through to the delete below with the track: its own delete and `continue` give
                // other registers and the track's stores the other way round
                if (attributes & FILE_ATTRIBUTE_DIRECTORY)
                {
                    numTracks += writeSaUtraxDat(pTarget, pTracks, file, pOffset, 1);
                }
                else if (getAudioFileTypeByName(pTarget))
                {
                    UInt16 length = lstrlenA(pTarget);
                    tUserTrackInfo *pInfo = new tUserTrackInfo;

                    pInfo->m_nPathOffset = *pOffset;
                    pInfo->m_nPathLength = length;
                    pInfo->m_nType = getAudioFileTypeByName(pTarget);
                    CFileMgr::Write(file, pTarget, length);
                    pTracks->push_back(pInfo);
                    numTracks++;
                    *pOffset += length;
                }
            }
            delete[] pTarget;
        }
        else if (getAudioFileTypeByName(FindData.cFileName))
        {
            char *pFile = new char[lstrlenA(pPath) + lstrlenA(FindData.cFileName) + 2];

            lstrcpyA(pFile, pPath);
            lstrcatA(pFile, "\\");
            lstrcatA(pFile, FindData.cFileName);
            UInt16 length = lstrlenA(pFile);
            tUserTrackInfo *pInfo = new tUserTrackInfo;

            pInfo->m_nPathOffset = *pOffset;
            pInfo->m_nPathLength = length;
            pInfo->m_nType = getAudioFileTypeByName(pFile);
            CFileMgr::Write(file, pFile, length);
            delete[] pFile;
            pTracks->push_back(pInfo);
            numTracks++;
            *pOffset += length;
        }
    } while (!gbStopScan && FindNextFileA(hFind, &FindData));  // the fix's stop (see gbStopScan)
    FindClose(hFind);
    }
    return numTracks;
}

// startUtraxThread's thread: the scan of My Documents' "User Tracks"
DWORD WINAPI writeUtraxThread(LPVOID pParam)
{
    CUserTracksStuff *pUserTracks = (CUserTracksStuff *)pParam;
    Int32 offset = 0;

    CoInitialize(NULL);
    std::vector<tUserTrackInfo *> tracks;

    // this thread's files and folder by their full paths, without moving the current folder (see UserFilesFolder). The
    // folder's path is PC's, separators and all, so sa-ufiles.dat holds the same paths. Both files are written beside
    // the last scan's, which they replace once both are whole (see gbStopScan)
    char *pFilesPath = UserFilePath("sa-ufiles.dat.tmp");
    s_native file = CFileMgr::OpenFile(pFilesPath, "wb");
    delete[] pFilesPath;

    if (!file)
    {
        pUserTracks->m_nScanState = USER_TRACKS_SCAN_FAILED;
        return 0;
    }

    char *pPath = UserFilePath("User Tracks\\");
    Int32 numTracks = pUserTracks->writeSaUtraxDat(pPath, &tracks, file, &offset, 0);
    delete[] pPath;
    CFileMgr::CloseFile(file);
    pFilesPath = UserFilePath("sa-utrax.dat.tmp");
    file = gbStopScan ? 0 : CFileMgr::OpenFile(pFilesPath, "wb");
    delete[] pFilesPath;
    if (file)
    {
        if (numTracks == 1)
            CFileMgr::Write(file, (char *)tracks[0], sizeof(tUserTrackInfo));
        for (UInt32 i = 0; i < tracks.size(); i++)
            CFileMgr::Write(file, (char *)tracks[i], sizeof(tUserTrackInfo));
        CFileMgr::CloseFile(file);
    }
    for (UInt32 i = 0; i < tracks.size(); i++)
        delete tracks[i];
    if (ReplaceScanFiles(file && !gbStopScan))
    {
        FrontEndMenuManager.m_PrefsLastUserTrackID = 0;
        pUserTracks->m_nScanState = USER_TRACKS_SCAN_DONE;
    }
    else
        pUserTracks->m_nScanState = USER_TRACKS_SCAN_FAILED;
    CoUninitialize();
    return 0;
}

// true when the scan has finished, either way; the first call starts it
bool CUserTracksStuff::startUtraxThread()
{
    bool bFinished = false;

    switch (m_nScanState)
    {
    case USER_TRACKS_SCAN_IDLE:
        UserFilesFolder();  // taken here, on the game's thread, before the scan's thread reads it (see above)
        m_nScanState = USER_TRACKS_SCAN_RUNNING;
        m_hThread = CreateThread(NULL, 0, writeUtraxThread, this, 0, &m_ThreadID);
        return false;
    case USER_TRACKS_SCAN_RUNNING:
        return false;
    case USER_TRACKS_SCAN_DONE:
    case USER_TRACKS_SCAN_FAILED:
        bFinished = true;
        break;
    }
    return bFinished;
}
