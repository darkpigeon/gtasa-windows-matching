// The CD stream (IOP/cdstream/CdStream.h) on the PSP: gta3.img and the other images read by a thread of its own with
// sceIo, sector by sector as PC's overlapped reads (sa_modern's port/linux/platform/cdstream_linux.cpp, GPL-3, on the
// PSP's kernel: its thread runs above the game's, so a read starts at once and the game runs while the Memory Stick
// works). After the PSP's suspend the Memory Stick's files are closed under the game: a read that fails opens its
// image again and tries once more.
//
// A real PSP lets a program have only a few files open at once (PPSSPP allows 64; ScummVM's PSP port found 8 to 16).
// PC keeps every image open: the 9 sound packs from the audio's start, then gta3.img and gta_int.img, cutscene.img and
// player.img, and on a real PSP the next file the game opened was refused (stream.ini: a crash in
// CStreaming::ReadIniFile; the log's own writes, now and then). So an image is opened here only when the reader reads
// from it, and at most kImageFilesOpen are kept open, the least recently read closed first; and a file the PSP refuses
// to open anywhere else in the game has these closed for it (CdStreamCloseFiles, from paths_psp.cpp's sceIoOpen).
#include "platform.h"
#include "psptune.h"

#include "IOP/cdstream/CdStream.h"

#include <pspiofilemgr.h>
#include <pspkernel.h>

#include <stdio.h>
#include <string.h>

#define CDSTREAM_SECTOR_SIZE 2048
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff

char gCdImageNames[MAX_CDIMAGES][64];

namespace {

struct Channel
{
    unsigned int posn;
    unsigned int size;  // sectors still to read: nonzero while queued or reading
    void *buffer;
    int image;
    volatile bool loading;
    int error;
    SceUID done;  // signalled when the read ends
};

// gta3.img, the sound pack being read and the one before it, and one more: the reader rarely opens a file again
const int kImageFilesOpen = 4;

bool imageUsed[MAX_CDIMAGES];      // a slot CdStreamOpen gave out
SceUID imageFiles[MAX_CDIMAGES];   // open, or -1
std::string imagePaths[MAX_CDIMAGES];
unsigned int imageLastRead[MAX_CDIMAGES];
unsigned int readClock;
unsigned int imageOpens;           // for the log
SceUID filesLock = -1;             // imageFiles: the reader's reads, CdStreamOpen, CdStreamCloseFiles
int numChannels;
Channel *channels;
int lastPosnRead;

SceUID reader = -1;
volatile bool readerStopping;
SceUID lock = -1;    // the channels and the queue
SceUID queued = -1;  // a semaphore: one count a request
int *queue;          // channels in request order, a ring of numChannels + 1
int queueFirst, queueLast;

void Lock() { sceKernelWaitSema(lock, 1, NULL); }
void Unlock() { sceKernelSignalSema(lock, 1); }

// The PSP's "not found" (SCE_ERROR_ERRNO_ENOENT): anything else an open returns is taken as refused
const SceUID kNotFound = (SceUID)0x80010002;

void CloseImage(int image)
{
    if (imageFiles[image] >= 0)
        sceIoClose(imageFiles[image]);
    imageFiles[image] = -1;
}

// The image's file, opened if it isn't (the least recently read closed first while kImageFilesOpen are). With
// filesLock held
SceUID ImageFile(int image)
{
    imageLastRead[image] = ++readClock;
    if (imageFiles[image] >= 0)
        return imageFiles[image];
    for (;;) {
        int open = 0, oldest = -1;
        for (int i = 0; i < MAX_CDIMAGES; i++)
            if (imageFiles[i] >= 0) {
                open++;
                if (oldest < 0 || imageLastRead[i] < imageLastRead[oldest])
                    oldest = i;
            }
        if (open < kImageFilesOpen)
            break;
        CloseImage(oldest);
    }
    SceUID file = sceIoOpen(imagePaths[image].c_str(), PSP_O_RDONLY, 0);
    if (file < 0 && file != kNotFound) {
        // refused (the PSP's open files all taken): the others closed, and once more
        int closed = 0;
        for (int i = 0; i < MAX_CDIMAGES; i++)
            if (imageFiles[i] >= 0) {
                CloseImage(i);
                closed++;
            }
        file = sceIoOpen(imagePaths[image].c_str(), PSP_O_RDONLY, 0);
        pspLog("cdstream: %s refused, %d images closed, then %s (%08x)\n", imagePaths[image].c_str(), closed,
               file >= 0 ? "opened" : "refused again", (unsigned)file);
    }
    imageOpens++;
    if (pspTune.logMode >= 2 && imageOpens <= 40)
        pspLog("cdstream: %s opened (%u opens of the images so far)%s\n", imagePaths[image].c_str(), imageOpens,
               imageOpens == 40 ? "; no more logged" : "");
    imageFiles[image] = file >= 0 ? file : -1;
    return file;
}

bool ReadAt(int image, void *buffer, unsigned int bytes, unsigned int offset)
{
    sceKernelWaitSema(filesLock, 1, NULL);
    bool ok = false;
    for (int attempt = 0; attempt < 2 && !ok; attempt++) {
        SceUID file = ImageFile(image);
        if (file >= 0 && sceIoLseek32(file, offset, PSP_SEEK_SET) == (int)offset) {
            unsigned int total = 0;
            int got = 1;
            while (total < bytes) {
                got = sceIoRead(file, (char *)buffer + total, bytes - total);
                if (got <= 0)
                    break;
                total += got;
            }
            if (total == bytes)
                ok = true;
            else if (got == 0) {
                // the file's end: a read that runs past it gets what's there and zeros, as PC's ReadFile gives a short
                // read and no error (the sound banks' loader asks for two sectors more than a bank, the pack's last
                // bank's included)
                memset((char *)buffer + total, 0, bytes - total);
                ok = true;
            }
        }
        if (!ok) {
            // the suspend closed it (or the read failed): opened again, once
            CloseImage(image);
            if (attempt == 0)
                pspLog("cdstream: a read of %s failed (%d): opened again\n", imagePaths[image].c_str(), (int)file);
        }
    }
    sceKernelSignalSema(filesLock, 1);
    return ok;
}

}  // namespace

// For a file the PSP refused to open (paths_psp.cpp's sceIoOpen): the images' files closed, so it can be opened (the
// reader opens what it needs again). Not from the reader, which holds filesLock while it reads; a read under way ends
// first. The number closed
int CdStreamCloseFiles()
{
    if (filesLock < 0 || (reader >= 0 && sceKernelGetThreadId() == reader))
        return 0;
    SceUInt timeout = 500000;
    if (sceKernelWaitSema(filesLock, 1, &timeout) < 0)
        return 0;
    int closed = 0;
    for (int i = 0; i < MAX_CDIMAGES; i++)
        if (imageFiles[i] >= 0) {
            CloseImage(i);
            closed++;
        }
    sceKernelSignalSema(filesLock, 1);
    return closed;
}

unsigned int CdStreamImageOpens() { return imageOpens; }

namespace {

int ReaderMain(SceSize, void *)
{
    pspInitFpu();
    for (;;) {
        sceKernelWaitSema(queued, 1, NULL);
        if (readerStopping)
            break;
        Lock();
        if (queueFirst == queueLast) {
            Unlock();
            continue;
        }
        Channel &channel = channels[queue[queueFirst]];
        channel.loading = true;
        int image = channel.image;
        void *buffer = channel.buffer;
        unsigned int bytes = channel.size * CDSTREAM_SECTOR_SIZE;
        unsigned int offset = channel.posn * CDSTREAM_SECTOR_SIZE;
        Unlock();

        unsigned int start = pspTimeUs();
        bool ok = ReadAt(image, buffer, bytes, offset);
        pspProf[PSPPROF_STREAM] += pspTimeUs() - start;

        Lock();
        channel.error = ok ? 0 : CDSTREAM_STATUS_READ_ERROR;
        channel.size = 0;
        channel.loading = false;
        queueFirst = (queueFirst + 1) % (numChannels + 1);
        sceKernelSignalSema(channel.done, 1);
        Unlock();
    }
    return 0;
}

}  // namespace

int32 GetGTA3ImgSize()
{
    if (!imageUsed[0])
        return 0;
    SceIoStat info;
    if (sceIoGetstat(imagePaths[0].c_str(), &info) < 0)
        return 0;
    return (int32)info.st_size;
}

void CdStreamInit(int count)
{
    for (int i = 0; i < MAX_CDIMAGES; i++) {
        imageUsed[i] = false;
        imageFiles[i] = -1;
        gCdImageNames[i][0] = '\0';
    }
    if (filesLock < 0)
        filesLock = sceKernelCreateSema("cdstream files", 0, 1, 1, NULL);
    numChannels = count;
    channels = new Channel[count];
    memset(channels, 0, sizeof(Channel) * count);
    for (int i = 0; i < count; i++)
        channels[i].done = sceKernelCreateSema("cdstream channel", 0, 0, 1, NULL);
    queue = new int[count + 1];
    queueFirst = queueLast = 0;
    readerStopping = false;
    lock = sceKernelCreateSema("cdstream lock", 0, 1, 1, NULL);
    queued = sceKernelCreateSema("cdstream queue", 0, 0, 0x7fffffff, NULL);
    // above the game's main thread (0x20): it starts each read at once, then waits on the Memory Stick
    reader = sceKernelCreateThread("cdstream", ReaderMain, 0x18, 0x4000, PSP_THREAD_ATTR_USER, NULL);
    if (reader < 0 || sceKernelStartThread(reader, 0, NULL) < 0)
        pspLog("%s: failed to create streaming thread\n", "cdvd_stream");
}

void CdStreamShutdown()
{
    if (reader >= 0) {
        readerStopping = true;
        sceKernelSignalSema(queued, 1);
        sceKernelWaitThreadEnd(reader, NULL);
        sceKernelDeleteThread(reader);
        reader = -1;
    }
    for (int i = 0; i < numChannels; i++)
        sceKernelDeleteSema(channels[i].done);
    sceKernelDeleteSema(lock);
    sceKernelDeleteSema(queued);
    delete[] queue;
    delete[] channels;
    queue = NULL;
    channels = NULL;
}

int CdStreamOpen(const char *pFilename, bool)
{
    int i;
    for (i = 0; i < MAX_CDIMAGES; i++)
        if (!imageUsed[i])
            break;
    if (i == MAX_CDIMAGES)
        return 0;
    // looked for, and closed: the reader opens it when it reads from it
    std::string path = ResolvePath(pFilename);
    SceUID file = sceIoOpen(path.c_str(), PSP_O_RDONLY, 0);
    if (file < 0) {
        pspLog("cdstream: no %s (%08x)\n", path.c_str(), (unsigned)file);
        return 0;
    }
    sceIoClose(file);
    sceKernelWaitSema(filesLock, 1, NULL);
    imageUsed[i] = true;
    imagePaths[i] = path;
    imageFiles[i] = -1;
    imageLastRead[i] = 0;
    sceKernelSignalSema(filesLock, 1);
    strncpy(gCdImageNames[i], pFilename, sizeof(gCdImageNames[i]) - 1);
    gCdImageNames[i][sizeof(gCdImageNames[i]) - 1] = '\0';
    return i << CDSTREAM_IMAGE_SHIFT;
}

int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size)
{
    lastPosnRead = posn + size;
    int image = posn >> CDSTREAM_IMAGE_SHIFT;
    Lock();
    Channel &channel = channels[cid];
    if (channel.size || channel.loading) {
        Unlock();
        return 0;
    }
    channel.image = image;
    channel.error = 0;
    channel.posn = posn & CDSTREAM_SECTOR_MASK;
    channel.size = size;
    channel.buffer = pBuffer;
    // a finished read's signal not waited for is dropped
    sceKernelPollSema(channel.done, 1);
    queue[queueLast] = cid;
    queueLast = (queueLast + 1) % (numChannels + 1);
    Unlock();
    sceKernelSignalSema(queued, 1);
    return 1;
}

int CdStreamGetStatus(int cid)
{
    int status = 0;
    Lock();
    Channel &channel = channels[cid];
    if (channel.loading)
        status = CDSTREAM_STATUS_READING;
    else if (channel.size)
        status = CDSTREAM_STATUS_QUEUED;
    else if (channel.error) {
        status = channel.error;
        channel.error = 0;
    }
    Unlock();
    return status;
}

int CdStreamGetLastPosn() { return lastPosnRead; }

int CdStreamSync(int cid)
{
    Channel &channel = channels[cid];
    for (;;) {
        Lock();
        bool pending = channel.size != 0;
        Unlock();
        if (!pending)
            break;
        sceKernelWaitSema(channel.done, 1, NULL);
    }
    Lock();
    channel.loading = false;
    int error = channel.error;
    Unlock();
    return error;
}

void CdStreamRemoveImages()
{
    for (int i = 0; i < numChannels; i++)
        CdStreamSync(i);
    sceKernelWaitSema(filesLock, 1, NULL);
    for (int i = 0; i < MAX_CDIMAGES; i++) {
        CloseImage(i);
        imageUsed[i] = false;
        gCdImageNames[i][0] = '\0';
    }
    sceKernelSignalSema(filesLock, 1);
}
