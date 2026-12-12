#include "AEDataStream.h"
#include "AEStreamTransformer.h"

CAEStreamTransformer AEStreamTransformer;

// First, as libGTASA defines it (AEDataStream.cpp:17, FillBuffer :46): IUnknown's implicit constructor then comes out
// at its slot, ahead of FillBuffer, as the original's 4dc1b0 does, and the constructor waits for it (4dc620)
CAEDataStream::CAEDataStream(int ID, char *file, int start, int size, bool encrypted)
    : m_bInitialised(false),
      m_pFileName(file),
      m_ID(ID),
      m_start(start),
      m_size(size),
      m_cur(0),
      m_cRefs(1),
      m_bEncrypted(encrypted)
{
}

// Second, as libGTASA defines it (AEDataStream.cpp:31): it inlines Close, defined later, so it waits a round and comes
// out after ISequentialStream(), with its vtable's in-class methods and ??_G (4dc480-4dc550); Release, which inlines
// ??_G, then waits one more and comes after IStream() (4dc5a0, 4dc5b0)
CAEDataStream::~CAEDataStream()
{
    if (m_bInitialised)
        Close();

    if (m_pFileName)
    {
        delete[] m_pFileName;
        m_pFileName = NULL;
    }
}

size_t CAEDataStream::FillBuffer(void *dest, size_t destSize)
{
    DWORD dwBytes;

    DWORD toRead = MIN((DWORD)destSize, m_cur - m_size - m_start);

    if (!ReadFile(m_File, dest, toRead, &dwBytes, NULL))
        GetLastError();

    if (m_bEncrypted)
        AEStreamTransformer.TransformBuffer(dest, dwBytes, m_cur);

    m_cur += dwBytes;

    return dwBytes;
}

long CAEDataStream::GetCurrentPosition()
{
    return SetFilePointer(m_File, 0, NULL, FILE_CURRENT) - m_start;
}

int CAEDataStream::Seek(long pos, int whence)
{
    switch (whence)
    {
    case FILE_BEGIN:
        pos += m_start;
        break;
    case FILE_END:
        pos = m_size + m_start - pos;
        whence = FILE_BEGIN;
        break;
    }

    m_cur = SetFilePointer(m_File, pos, NULL, whence);

    return m_cur - m_start;
}

void CAEDataStream::Close()
{
    m_bInitialised = false;
    CloseHandle(m_File);
}

bool CAEDataStream::Initialise()
{
    if (m_bInitialised)
        return true;

    bool ret = false;

    m_File = CreateFileA(m_pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (m_File != INVALID_HANDLE_VALUE)
    {
        Seek(0, FILE_BEGIN);
        ret = true;
        m_bInitialised = true;
    }

    if (m_size == 0)
        m_size = GetFileSize(m_File, NULL);

    return ret;
}

HRESULT CAEDataStream::Read(void *pv, ULONG cb, ULONG *pcbRead)
{
    *pcbRead = (ULONG)FillBuffer(pv, cb);
    return S_OK;
}

HRESULT CAEDataStream::Seek(LARGE_INTEGER dlibMove, DWORD dwOrigin, ULARGE_INTEGER *plibNewPosition)
{
    int pos = Seek(dlibMove.LowPart, dwOrigin);

    if (plibNewPosition)
    {
        memset(plibNewPosition, 0, sizeof(ULARGE_INTEGER));
        plibNewPosition->LowPart = pos;
    }

    return S_OK;
}

HRESULT CAEDataStream::Stat(STATSTG *pstatstg, DWORD grfStatFlag)
{
    if (pstatstg == NULL || grfStatFlag != STATFLAG_NONAME)
        return E_INVALIDARG;

    DWORD size = GetFileSize(m_File, NULL);

    if (size == INVALID_FILE_SIZE)
        return HRESULT_FROM_WIN32(GetLastError());

    memset(pstatstg, 0, sizeof(STATSTG));
    pstatstg->type = STGTY_STREAM;
    pstatstg->cbSize.LowPart = size;

    return S_OK;
}

HRESULT CAEDataStream::QueryInterface(REFIID riid, void **ppvObject)
{
    if (IID_IUnknown == riid || IID_IStream == riid)
    {
        *ppvObject = this;
        AddRef();
        return S_OK;
    }

    return E_NOINTERFACE;
}

ULONG CAEDataStream::AddRef()
{
    return InterlockedIncrement(&m_cRefs);
}

ULONG CAEDataStream::Release()
{
    if (InterlockedDecrement(&m_cRefs) == 0)
    {
        delete this;
        return 0;
    }

    // 0xbad: a marker where COM's Release returns the count left (meant only for tests); no name is known (#4452)
    return 0xbad;
}
