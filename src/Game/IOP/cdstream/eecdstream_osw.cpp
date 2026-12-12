// The CD image streaming layer. Android's is built on its OS wrapper; PC's uses Win32 directly: a reader thread and
// semaphores, and overlapped file reads that CdStreamInit turns off when a test read fails.
// MemoryMgr.h before windows.h, whose MoveMemory macro would rename CMemoryMgr::MoveMemory
#include "../../Core/dma.h"
#include "../../RwStuff/MemoryMgr.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "CdStream.h"


typedef struct
{
    unsigned int posn;
    unsigned int size;
    void *pBuffer;
    char dmaToEE;
    char sync;
    char loading;
    int error;
    HANDLE semaphore;
    HANDLE hImgFile;
    OVERLAPPED field_1c;  // PC's own: the overlapped read's position and state
} CdStreamReadInfo;

// A ring buffer of channel ids waiting for the stream thread; one slot more than the channels, so first == last
// always means empty
typedef struct
{
    int *pMem;
    int first;
    int last;
    int size;
} Queue;

// Android's definitions in Android's order, with PC's own (named after the asm's labels) among them. The original's
// .bss is the plain ones reversed, from streamCreateFlags (8e3fe0) to gCdImageNames (8e4098), then lastPosnRead
// (8e4898). lastPosnRead's `= 0` stands for that: under /Yu, a zero-initialised global comes after the plain ones
// (docs/symptoms/2026-11-20-1342-*). Android's has no initialiser (K, #3296).
// The numbers left bare in this file (#4452): an image name's 64 bytes, the semaphore's most count 5 and the streaming
// thread's 64 KB stack (0x10000)
char gCdImageNames[MAX_CDIMAGES][64];
int openStreamCount;
static int gNumChannels;
static HANDLE gImgHandleArray[MAX_CDIMAGES];
static HANDLE cdThread;
HANDLE cdSemaphore;
DWORD streamingThreadId;
static CdStreamReadInfo *gpReadInfo;
static Queue gChannelRequestQ;
BOOL overlappedIO;  // without the thread, reads are overlapped
BOOL streamingInitialized;  // the reader thread runs the reads
DWORD streamCreateFlags;  // CreateFileA's flags for the images, besides FILE_FLAG_RANDOM_ACCESS and read-only
static int lastPosnRead = 0;

// Fix from SilentPatch (MIT, by Silent): CdStreamSync and the stream thread under one lock. PC's CdStreamSync tests the
// channel's size and then sets sync and waits on its semaphore, while the thread clears the size and then posts only if
// sync is set: a read that ends between the test and the set is never posted, and the wait never ends (the black screen
// entering or leaving an interior that setting the game to one CPU core used to hide; the Linux port's cdstream
// waits on a condition under a mutex instead). Held, the test and the set and the thread's clear and test can't
// interleave.
static CRITICAL_SECTION cdStreamSyncLock;

int32 GetGTA3ImgSize()
{
    return GetFileSize(gImgHandleArray[0], NULL);
}

void CdStreamShutdown()
{
    if (streamingInitialized)
    {
        LocalFree(gChannelRequestQ.pMem);
        CloseHandle(cdSemaphore);
        CloseHandle(cdThread);
        DeleteCriticalSection(&cdStreamSyncLock);

        {
            int32 i;

            for (i = 0; i < gNumChannels; i++)
                CloseHandle(gpReadInfo[i].semaphore);
        }
    }

    LocalFree(gpReadInfo);
}

// Equivalent (try-func.py --equivalent): the crack moved this function, and put it back with WaitForSingleObjectEx's
// TRUE pushed as `68 01 00 00 00`, the long form of `push 1`, where cl gives `6a 01`; everything else is cl's.
// CDSTREAM_STATUS_READING while the thread is reading, CDSTREAM_STATUS_QUEUED while queued, else the last read's
// error once (CDSTREAM_STATUS_READ_ERROR for a failed read), 0 when idle
int CdStreamGetStatus(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];
    int error;

    if (streamingInitialized)
    {
        if (pReadInfo->loading)
            return CDSTREAM_STATUS_READING;

        if (pReadInfo->size)
            return CDSTREAM_STATUS_QUEUED;

        if (pReadInfo->error)
        {
            error = pReadInfo->error;
            pReadInfo->error = 0;
            return error;
        }
    }
    else if (overlappedIO)
    {
        return WaitForSingleObjectEx(pReadInfo->hImgFile, 0, TRUE) != WAIT_OBJECT_0 ? CDSTREAM_STATUS_READING : 0;
    }

    return 0;
}

int CdStreamGetLastPosn()
{
    return lastPosnRead;
}

// Equivalent: three differences: the original pushes GetOverlappedResult's TRUE as `68 01 00 00 00` (cl gives `6a 01`), its last
// `xor eax, eax` is `31 c0` (cl gives `33 c0`, and it's the only `31 c0` in the binary), and it computes the channel's
// address as `lea esi, [ecx + eax]` (base first) where this gives `lea esi, [eax + ecx]`. The first two look like a
// site patched in the binary, which cl can't reproduce.
// Wait for the channel's read to finish (the stream thread posts its semaphore when sync is set) and return its
// error
int CdStreamSync(int cid)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];

    if (streamingInitialized)
    {
        // Fix from SilentPatch (MIT, by Silent): the size's test and sync's set under the thread's lock (above)
        EnterCriticalSection(&cdStreamSyncLock);
        if (pReadInfo->size)
        {
            pReadInfo->sync = true;
            LeaveCriticalSection(&cdStreamSyncLock);
            WaitForSingleObject(pReadInfo->semaphore, INFINITE);
            EnterCriticalSection(&cdStreamSyncLock);
        }

        pReadInfo->loading = false;
        LeaveCriticalSection(&cdStreamSyncLock);
        return pReadInfo->error;
    }

    if (overlappedIO && pReadInfo->hImgFile)
    {
        DWORD BytesRead;

        return GetOverlappedResult(pReadInfo->hImgFile, &gpReadInfo[cid].field_1c, &BytesRead, TRUE) == TRUE
                   ? 0
                   : CDSTREAM_STATUS_READ_ERROR;
    }

    return 0;
}

void AddToQueue(Queue *pQ, int value)
{
    pQ->pMem[pQ->last] = value;
    pQ->last = (pQ->last + 1) % pQ->size;
}

int GetFirstInQueue(Queue *pQ)
{
    int value;

    if (pQ->first == pQ->last)
        return -1;

    value = pQ->pMem[pQ->first];
    return value;
}

// not in Android's source: the last value queued
// real name unknown: named from what it does, after Android's GetFirstInQueue (was sub_406520)
int GetLastInQueue(Queue *pQ)
{
    int i;

    if (pQ->first == pQ->last)
        return -1;

    i = pQ->last - 1;
    if (i == -1)
        i = pQ->size - 1;

    return pQ->pMem[i];
}

void RemoveFirstInQueue(Queue *pQ)
{
    if (pQ->first == pQ->last)
        return;

    pQ->first = (pQ->first + 1) % pQ->size;
}

DWORD WINAPI CdStreamThread(LPVOID data)
{
    volatile CdStreamReadInfo *pReadInfo;
    DWORD BytesRead;
    DWORD BytesTransferred;
    int32 i;

    while (true)
    {
        WaitForSingleObject(cdSemaphore, INFINITE);

        i = GetFirstInQueue(&gChannelRequestQ);
        pReadInfo = &gpReadInfo[i];
        // Android writes pReadInfo->loading. The original indexes gpReadInfo[i] a second time before the first call
        // (#675): the commute log shows the address as a common subexpression (tv198) that pReadInfo is copied from,
        // which is what computes the offset in a scratch register before loading gpReadInfo. The second indexing here
        // or in the error test below gives the same code (CdStreamRead also indexes gpReadInfo[cid] directly)
        gpReadInfo[i].loading = true;

        if (pReadInfo->error == 0)
        {
            if (overlappedIO)
            {
                pReadInfo->field_1c.Offset = pReadInfo->posn * CDSTREAM_SECTOR_SIZE;
                if (ReadFile(pReadInfo->hImgFile, pReadInfo->pBuffer, pReadInfo->size * CDSTREAM_SECTOR_SIZE, NULL,
                             (LPOVERLAPPED)&pReadInfo->field_1c) == TRUE)
                    pReadInfo->error = 0;
                else if (GetLastError() == ERROR_IO_PENDING)
                    pReadInfo->error = GetOverlappedResult(pReadInfo->hImgFile, (LPOVERLAPPED)&pReadInfo->field_1c,
                                                           &BytesTransferred, TRUE) == TRUE
                                           ? 0
                                           : CDSTREAM_STATUS_READ_ERROR;
                else
                    pReadInfo->error = CDSTREAM_STATUS_READ_ERROR;
            }
            else
            {
                SetFilePointer(pReadInfo->hImgFile, pReadInfo->posn * CDSTREAM_SECTOR_SIZE, NULL, FILE_BEGIN);
                pReadInfo->error = ReadFile(pReadInfo->hImgFile, pReadInfo->pBuffer,
                                            pReadInfo->size * CDSTREAM_SECTOR_SIZE, &BytesRead, NULL)
                                       ? 0
                                       : CDSTREAM_STATUS_READ_ERROR;
            }
        }

        RemoveFirstInQueue(&gChannelRequestQ);

        // Fix from SilentPatch (MIT, by Silent): the size's clear and sync's test under CdStreamSync's lock (above)
        EnterCriticalSection(&cdStreamSyncLock);
        pReadInfo->size = 0;
        if (pReadInfo->sync)
            ReleaseSemaphore(pReadInfo->semaphore, 1, NULL);
        pReadInfo->loading = false;
        LeaveCriticalSection(&cdStreamSyncLock);
    }
}

void CdStreamRemoveImages()
{
    {
        int i;

        for (i = 0; i < gNumChannels; i++)
            CdStreamSync(i);
    }

    {
        int i;

        for (i = 0; i < openStreamCount; i++)
        {
            SetLastError(0);
            if (gImgHandleArray[i])
                CloseHandle(gImgHandleArray[i]);
            gImgHandleArray[i] = NULL;
            gCdImageNames[i][0] = '\0';
        }
    }

    openStreamCount = 0;
}

void CdStreamSuspend()
{
    int i;

    for (i = 0; i < openStreamCount; i++)
    {
        SetLastError(0);
        if (gImgHandleArray[i])
            CloseHandle(gImgHandleArray[i]);
    }
}

void CdStreamResume()
{
    int i;

    for (i = 0; i < openStreamCount; i++)
    {
        SetLastError(0);
        if (gCdImageNames[i][0])
            gImgHandleArray[i] = CreateFileA(gCdImageNames[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                             streamCreateFlags | FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_READONLY,
                                             NULL);
    }
}

// Equivalent: the original's first `je` out of the unrolled search (to the code after the loop, 0x76 bytes on) is the near form,
// `0f 84`, where cl gives the short `74` it fits in; everything else is the same. The loop written as a for with a
// break, with the test in its condition, as a while, or with a goto all give the short jump, and so do /Os, /Ox, /G5,
// /G6 and /d2inlS100 (/Os changes more).
int CdStreamOpen(const char *pFilename, bool bUseHardDrive)
{
    int i;

    for (i = 0; i < MAX_CDIMAGES; i++)
    {
        if (gImgHandleArray[i] == NULL)
            break;
    }

    // original bug: with all MAX_CDIMAGES slots in use, i is 32 and this writes past the end of gImgHandleArray
    SetLastError(0);
    gImgHandleArray[i] = CreateFileA(pFilename, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                     streamCreateFlags | FILE_FLAG_RANDOM_ACCESS | FILE_ATTRIBUTE_READONLY, NULL);

    if (gImgHandleArray[i] == INVALID_HANDLE_VALUE)
        return 0;

    strcpy(gCdImageNames[i], pFilename);

    // the handle is the image's index in the top 8 bits of a stream position
    return i << CDSTREAM_IMAGE_SHIFT;
}

bool CdStreamClose(int32 image)
{
    int32 i = image >> CDSTREAM_IMAGE_SHIFT;

    if (gImgHandleArray[i] == NULL)
        return false;

    SetLastError(0);
    CloseHandle(gImgHandleArray[i]);
    gImgHandleArray[i] = NULL;
    gCdImageNames[i][0] = '\0';

    return true;
}

void CdStreamInitThread()
{
    SetLastError(0);
    InitializeCriticalSection(&cdStreamSyncLock);  // CdStreamSync's and the thread's (above)

    {
        int i;

        for (i = 0; i < gNumChannels; i++)
        {
            gpReadInfo[i].semaphore = CreateSemaphoreA(NULL, 0, 2, NULL);
            if (gpReadInfo[i].semaphore == NULL)
            {
                printf("%s: failed to create sync semaphore\n", "cdvd_stream");
                return;
            }
        }
    }

    gChannelRequestQ.pMem = (int *)LocalAlloc(LMEM_ZEROINIT, sizeof(int) * (gNumChannels + 1));
    gChannelRequestQ.first = 0;
    gChannelRequestQ.last = 0;
    gChannelRequestQ.size = gNumChannels + 1;

    // Fix from SilentPatch (MIT, by Silent): the stream semaphore has no name. PC named it "CdStream", as GTA III and
    // Vice City name theirs, and a named semaphore is one object for every process that creates it: with two of the
    // games running, each one's stream thread took the other's posts, and a read that lost its post never started,
    // so the game froze on a load
    cdSemaphore = CreateSemaphoreA(NULL, 0, 5, NULL);
    if (cdSemaphore == NULL)
    {
        printf("%s: failed to create stream semaphore\n", "cdvd_stream");
        return;
    }

    cdThread = CreateThread(NULL, 0x10000, CdStreamThread, NULL, CREATE_SUSPENDED, &streamingThreadId);
    if (cdThread == NULL)
    {
        printf("%s: failed to create streaming thread\n", "cdvd_stream");
        return;
    }

    SetThreadPriority(cdThread, GetThreadPriority(GetCurrentThread()));
    ResumeThread(cdThread);
}

// Equivalent: two `lea`s have their registers the other way round: the original computes the channel's address as
// `lea edi, [ebp + eax]` (offset first, so with a zero byte of displacement) and posn + size as `lea ecx, [ebx + esi]`,
// where this gives `[eax + ebp]` and `[esi + ebx]`, and its overlapped branch's `[ebp + eax + 0x1c]` likewise. The
// byte this saves turns the original's near `je`s into short ones. Swapping the operands, a non-volatile pointer, the
// offset or the parameter in a local, and the statements in another order didn't change them.
// Queue a read on channel cid. posn holds the image (the CdStreamOpen handle) in its top 8 bits and the start
// sector in the low 24; posn and size count CDSTREAM_SECTOR_SIZE-byte sectors. Returns 0 if the channel is still busy
int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    volatile CdStreamReadInfo *pReadInfo = &gpReadInfo[cid];

    lastPosnRead = posn + size;

    HANDLE hFile = gImgHandleArray[posn >> CDSTREAM_IMAGE_SHIFT];
    posn &= CDSTREAM_SECTOR_MASK;

    pReadInfo->hImgFile = hFile;

    SetLastError(0);

    if (streamingInitialized)
    {
        if (pReadInfo->size || pReadInfo->loading)
            return 0;

        pReadInfo->error = 0;
        pReadInfo->posn = posn;
        pReadInfo->size = size;
        pReadInfo->pBuffer = pBuffer;
        pReadInfo->sync = false;

        AddToQueue(&gChannelRequestQ, cid);

        if (!ReleaseSemaphore(cdSemaphore, 1, NULL))
            printf("Signal Sema Error\n");

        return 1;
    }

    if (overlappedIO)
    {
        gpReadInfo[cid].field_1c.Offset = posn * CDSTREAM_SECTOR_SIZE;
        if (ReadFile(hFile, pBuffer, size * CDSTREAM_SECTOR_SIZE, NULL, &gpReadInfo[cid].field_1c) ||
            GetLastError() == ERROR_IO_PENDING)
            return 1;
        return 0;
    }

    SetFilePointer(hFile, posn * CDSTREAM_SECTOR_SIZE, NULL, FILE_BEGIN);
    {
        DWORD BytesRead;

        return ReadFile(hFile, pBuffer, size * CDSTREAM_SECTOR_SIZE, &BytesRead, NULL);
    }
}

void CdStreamInit(int numChannels)
{
    char *pTempBuffer;
    int rt;
    DWORD SectorsPerCluster, BytesPerSector, NumberOfFreeClusters, TotalNumberOfClusters;

    {
        int i;

        for (i = 0; i < MAX_CDIMAGES; i++)
        {
            gImgHandleArray[i] = NULL;
            gCdImageNames[i][0] = '\0';
        }
    }

    GetDiskFreeSpaceA(NULL, &SectorsPerCluster, &BytesPerSector, &NumberOfFreeClusters, &TotalNumberOfClusters);

    streamCreateFlags = 0;
    if (BytesPerSector <= CDSTREAM_SECTOR_SIZE)
        streamCreateFlags = FILE_FLAG_NO_BUFFERING;

    overlappedIO = TRUE;
    streamCreateFlags |= FILE_FLAG_OVERLAPPED;
    streamingInitialized = FALSE;

    pTempBuffer = (char *)CMemoryMgr::MallocAlign(CDSTREAM_SECTOR_SIZE, BytesPerSector, 0);

    SetLastError(0);

    openStreamCount = 0;
    gNumChannels = numChannels;
    gpReadInfo = (CdStreamReadInfo *)LocalAlloc(LMEM_ZEROINIT, sizeof(CdStreamReadInfo) * numChannels);

    CdStreamOpen("MODELS\\GTA3.IMG", false);
    rt = CdStreamRead(0, pTempBuffer, 0, 1);
    CdStreamRemoveImages();

    // The store in both arms is the original's: the two copies are only joined after register allocation (`merge
    // hoisted`), and the rt == 1 arm is a block pTempBuffer lives through, which gives rt esi and pTempBuffer edi.
    if (rt == 1)
    {
        streamingInitialized = TRUE;
    }
    else
    {
        streamingInitialized = TRUE;
        overlappedIO = FALSE;
        streamCreateFlags &= ~FILE_FLAG_OVERLAPPED;
    }

    CdStreamInitThread();
    CMemoryMgr::FreeAlign(pTempBuffer);
}
