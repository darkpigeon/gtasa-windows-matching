// PC's stream track loader file, named after libGTASA's PC-only, code-less AEPCTrackLoader.cpp. Its code (4e0930-4e0e80)
// and .rdata (85f178-85f1cc) come right after AEPCBankLoader.cpp's, where that unit sorts among the folder's objects
// (#3751, docs/symptoms/2026-11-22-0700-*). The class keeps this tree's name, as PC's isn't known: Android's build has
// CAEMP3TrackLoader in its place.
#include "AETrackLoader.h"
#include "../Core/FileMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "AEDataStream.h"
// not in Android's, but the original's file works out Camera.h's and handlingMgr.h's constants at startup (84c600-84c6a0,
// #383): their 0.005, 3.6 and 50 at 85f178 come right before this file's strings, after AEPCBankLoader.cpp's
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// getDvdGamePath
#include "../win/osw.h"

// The numbers left bare in this file (#4452): the file names' room past the pack's base name (47 and 21 characters,
// for the folders, the extension and the terminator)

CAETrackLoader::CAETrackLoader()
    : m_bInitialised(false),
      m_pDvdGamePath(NULL)
{
}

CAETrackLoader::~CAETrackLoader()
{
    if (m_bInitialised)
    {
        CMemoryMgr::Free(m_pTrackLookupTable);
        CMemoryMgr::Free(m_pStreamPackTable);
    }

    if (m_pDvdGamePath)
        delete[] m_pDvdGamePath;
}

// Android's order from here (its AEMP3TrackLoader.cpp: Initialise, LoadStreamPackTable, LoadTrackLookupTable,
// GetDataStream), then PC's own two. cl emits them in the original's order (4e0930-4e0d20), as Initialise and
// GetDataStream wait to the end: GetDataStream's `delete stream`, the unit's first, holds it for
// CAEDataStream's scalar deleting destructor, and ReadTrackHeader's then doesn't (#3751). In address order,
// ReadTrackHeader was the one held, and the object asked for lstrcatA before lstrcpyA (the IAT's last 2 slots)
bool CAETrackLoader::Initialise()
{
    if (!LoadStreamPackTable())
        return false;

    if (!LoadTrackLookupTable())
        return false;

    m_bStreamsOnDvd = false;

    char *fileName = new char[lstrlenA(m_pStreamPackTable->BaseFilename) + 47];

    lstrcpyA(fileName, "AUDIO\\STREAMS\\");
    lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

    s_native hFile = CFileMgr::OpenFile(fileName, "r");

    bool bFound = false;

    if (hFile > 0)
    {
        m_bStreamsOnDvd = false;
        CFileMgr::CloseFile(hFile);
        bFound = true;
    }
    else
    {
        m_pDvdGamePath = getDvdGamePath();

        if (m_pDvdGamePath)
        {
            lstrcpyA(fileName, m_pDvdGamePath);
            lstrcatA(fileName, "AUDIO\\STREAMS\\");
            lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

            hFile = CFileMgr::OpenFile(fileName, "r");

            if (hFile > 0)
            {
                m_bStreamsOnDvd = true;
                CFileMgr::CloseFile(hFile);
                bFound = true;
            }
        }
    }

    if (bFound)
    {
        delete[] fileName;

        m_bInitialised = true;

        return true;
    }

    delete[] fileName;

    return false;
}

bool CAETrackLoader::LoadStreamPackTable()
{
    DWORD dwSize;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\STRMPAKS.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    dwSize = GetFileSize(file, NULL);

    m_pStreamPackTable = (tStreamPackFile *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pStreamPackTable, dwSize, &dwSize, NULL);

    CloseHandle(file);

    m_numPacks = dwSize / sizeof(tStreamPackFile);

    return true;
}

bool CAETrackLoader::LoadTrackLookupTable()
{
    DWORD dwRead;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\TRAKLKUP.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    DWORD dwSize = GetFileSize(file, NULL);

    m_pTrackLookupTable = (tTrackLookup *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pTrackLookupTable, dwSize, &dwRead, NULL);

    m_numTracks = dwSize / sizeof(tTrackLookup);

    CloseHandle(file);

    return true;
}

CAEDataStream *CAETrackLoader::GetDataStream(unsigned int TrackID)
{
    char *fileName;

    if (TrackID >= m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;

    unsigned int size;

    // A fix of PC's own bug (#4427). This runs on the stream thread (CAEStreamThread::Service), and PC's opens the pack
    // by a path relative to the process's current folder, after a CFileMgr::SetDir("") of its own. The current folder is
    // one for the whole process (Windows' SetCurrentDirectory as much as chdir), and the game's thread moves it for its
    // own loads (LOAD_MISSION_TEXT's TEXT, the decision makers' data\decision\allowed, DATA, the user folder). If it
    // moved between that SetDir and the open, the open failed: the stream thread marks the track invalid, and
    // GetTrackPlayTime gives STREAM_STATUS_NO_TRACK until the next track opens. A track waiting to stop then never sees
    // STREAM_STATUS_STOPPED, and CAudioEngine::PreloadCutsceneTrack, which waits for the ambience track to stop (or the
    // radio, or a cutscene track to stop or load), spun for good: a mission's LOAD_CUTSCENE froze the game. The other
    // way round, the SetDir took the game's thread back to the game's folder in the middle of its load. Here the pack
    // is opened by its full path (the DVD's already is), and the current folder is left alone
    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(CFileMgr::GetRootDirectory()) + 21;

    fileName = new char[size];

    if (m_bStreamsOnDvd)
        lstrcpyA(fileName, m_pDvdGamePath);
    else
        lstrcpyA(fileName, CFileMgr::GetRootDirectory());
    lstrcatA(fileName, "AUDIO\\STREAMS\\");

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    CAEDataStream *stream =
        new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset + sizeof(tTrackHeader),
                          m_pTrackLookupTable[TrackID].NumBytes, true);

    if (!stream->Initialise())
    {
        if (stream)
            delete stream;

        stream = NULL;
    }

    return stream;
}

tTrackHeader *CAETrackLoader::ReadTrackHeader(unsigned int TrackID)
{
    char *fileName;

    if (TrackID > m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;

    int size;

    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21;

    fileName = new char[size];

    if (m_bStreamsOnDvd)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
    else
        lstrcpyA(fileName, "AUDIO\\STREAMS\\");

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    tTrackHeader *header = new tTrackHeader;

    CAEDataStream *stream = new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset,
                                              m_pTrackLookupTable[TrackID].NumBytes, true);

    stream->Initialise();
    stream->FillBuffer(header, sizeof(tTrackHeader));

    if (stream)
        delete stream;

    return header;
}

bool CAETrackLoader::isCurrentAudioStreamAvailable()
{
    char fileName[MAX_PATH];

    m_pDvdGamePath = getDvdGamePath();

    if (m_pDvdGamePath)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
        lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

        s_native hFile = CFileMgr::OpenFile(fileName, "r");

        if (hFile > 0)
        {
            m_bStreamsOnDvd = true;
            CFileMgr::CloseFile(hFile);
        }
        else
            m_bStreamsOnDvd = false;
    }
    else
        m_bStreamsOnDvd = false;

    return m_bStreamsOnDvd;
}
