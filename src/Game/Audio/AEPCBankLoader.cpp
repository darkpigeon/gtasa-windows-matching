// PC's bank loader file, named after libGTASA's AEPCBankLoader.cpp: that unit and AEPCTrackLoader.cpp are PC-only, with
// no code and only the C library's types in their DWARF. The original's objects are in case-insensitive alphabetical
// order within a folder, code and .rdata alike. This object's code (4dfb10-4e0930) and strings (85f118-85f178) sit
// between AEGlobalWeaponAudioEntity.cpp's and AEPedAudioEntity.cpp's, where those two units sort, and AEBankLoader.cpp's
// own slot, after AEAudioUtility.cpp's, is empty. The one object interleaves what Android splits between
// AEBankLoader.cpp and AEMP3BankLoader.cpp, so all those functions are here, in the original's order (#3751,
// docs/symptoms/2026-11-22-0700-*). The class names are Android's, as PC's aren't known: the PC units have no code, and
// the exe names no loader class.
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#include "../../../port/psp/common/sfxadpcm.h"
#include "../../../port/psp/platform/sfxcache.h"

#endif
#include <string.h>

#include "AEMP3BankLoader.h"
#include "AEAudioUtility.h"
#include "../Core/FileMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "../IOP/cdstream/CdStream.h"

#ifdef PLATFORM_PSP
// The sound effect cache (sfx_cache_kb, port/psp/platform/sfxcache.h). With it the slots get only their banks'
// headers (each sound's offset, loop, rate and headroom), not the sounds: a sound is read from its pack into the cache
// the first time it's played (CAEAudioHardware::PlaySound waits for it), and a lone sound (LoadSound: speech, the
// scripts' sounds) is read into the cache when it's loaded, as SA reads it into its slot. A slot's Sounds keep the
// bank's own offsets (SA moves a lone sound's to 0), so a sound's place in its pack is the bank's offset, the header
// and the sound's offset.
#define PSP_SLOT_MAX 128
#define PSP_FETCH_MAX 16
static Int16 pspSlotSounds[PSP_SLOT_MAX];  // a lone sound's slot: its bank's number of sounds (the slot says -1)
static int pspReqEntry[BANK_MAX_REQUESTS];   // a lone sound's read: its cache entry, and where its bytes start in it
static UInt32 pspReqSkip[BANK_MAX_REQUESTS];
struct PspFetch
{
    int Pack;
    UInt32 FileOffset;
    UInt32 NumBytes;
    UInt32 Order;
    Bool8 Queued;
};
static PspFetch pspFetches[PSP_FETCH_MAX];  // the sounds played that weren't in the cache, read in the order asked for
static UInt32 pspFetchOrder;
static int pspFetchEntry = -1;              // the one being read
static UInt32 pspFetchSkip;
bool pspSfxLastMiss;                         // GetSoundBuffer's NULL was a sound being read (AEAudioHardwarePC.cpp)
static bool pspSfxTooBigLogged;

static inline bool PspCacheOn()
{
    return pspSfxCacheActive();
}

// a sound's PCM bytes before it's read: its ADPCM blocks' samples (the last block's few short of it at most)
static inline UInt32 PspPcmBytesGuess(UInt32 Bytes)
{
    if (!pspSfxAdpcm())
        return Bytes;
    return Bytes < SFXA_HEADER ? 0 : (Bytes - SFXA_HEADER) / SFXA_BYTES * SFXA_BLOCK * 2;
}

Bool8 CAEBankLoader::PspSoundSpan(UInt16 SoundID, Int16 BankSlotID, int *pPack, UInt32 *pFileOffset,
                                  UInt32 *pNumBytes)
{
    if (!m_bInitialised || BankSlotID < 0 || BankSlotID >= m_nBankSlotCount)
        return false;
    tBankSlot &Slot = m_pBankSlotData[BankSlotID];
    if (Slot.Bank < 0 || Slot.Bank >= m_nBankCount)
        return false;
    int NumSounds = Slot.NumSounds;
    if (NumSounds == -1) {
        if (field_66c[BankSlotID] != SoundID || BankSlotID >= PSP_SLOT_MAX)
            return false;
        NumSounds = pspSlotSounds[BankSlotID];
    }
    if (SoundID >= NumSounds || SoundID >= SFX_BANK_MAX_SOUNDS)
        return false;
    tBankLookup &Lookup = m_pBankLookupData[Slot.Bank];
    UInt32 Offset = Slot.Sounds[SoundID].BankOffset;
    UInt32 End = SoundID == NumSounds - 1 ? Lookup.NumBytes : (UInt32)Slot.Sounds[SoundID + 1].BankOffset;
    if (End <= Offset || End > Lookup.NumBytes)
        return false;
    *pPack = Lookup.PackFile;
    *pFileOffset = Lookup.FileOffset + sizeof(tBankHeader) + Offset;
    *pNumBytes = End - Offset;
    return true;
}

void CAEBankLoader::PspFetchSound(int Pack, UInt32 FileOffset, UInt32 NumBytes)
{
    int Free = -1;
    for (int i = 0; i < PSP_FETCH_MAX; i++) {
        if (pspFetches[i].Queued) {
            if (pspFetches[i].Pack == Pack && pspFetches[i].FileOffset == FileOffset)
                return;
        } else if (Free < 0)
            Free = i;
    }
    if (Free < 0)
        return;  // the sound waiting for it gives up (PlaySound's wait)
    pspFetches[Free].Pack = Pack;
    pspFetches[Free].FileOffset = FileOffset;
    pspFetches[Free].NumBytes = NumBytes;
    pspFetches[Free].Order = pspFetchOrder++;
    pspFetches[Free].Queued = true;
}

Bool8 CAEBankLoader::PspSoundReady(UInt16 SoundID, Int16 BankSlotID)
{
    int Pack;
    UInt32 FileOffset, NumBytes;
    uint8_t *pData;
    if (!PspSoundSpan(SoundID, BankSlotID, &Pack, &FileOffset, &NumBytes))
        return false;
    return pspSfxCacheFind(Pack, FileOffset, &pData) == SFXC_READY;
}
#endif

// The numbers left bare in this file (#4452): the subscripts of UpdateVirtualChannels' FAKEMATCH block (the virtual
// channels written out, explained there), a lone sound's first 4 sectors, the headroom's hundredths, the sectors' >> 11
// (CDSTREAM_SECTOR_SIZE's 2048, as shifts) and the pak file name's buffer

CAEMP3BankLoader::CAEMP3BankLoader()
{
    m_bInitialised = false;
    field_66a = BANK_CDSTREAM_CHANNEL;
}

CAEMP3BankLoader::~CAEMP3BankLoader()
{
    if (m_bInitialised)
    {
        delete[] m_pBankSlotData;
        CMemoryMgr::Free(field_1c);
        delete[] m_pBankLookupData;
        delete[] field_20;
    }
}

void CAEBankLoader::InitialiseBankRequests()
{
    for (int i = 0; i < BANK_MAX_REQUESTS; i++)
    {
        field_24[i].Bank = -1;
        field_24[i].BankSlot = -1;
        field_24[i].Sound = -1;
        field_24[i].pBankSlot = NULL;
        field_24[i].Status = BANK_REQUEST_FREE;
    }

    field_664 = 0;
    field_666 = 0;
    field_668 = 0;
}

void CAEBankLoader::CalculateBankSlotAddresses()
{
    UInt32 Address = 0;

    for (int i = 0; i < m_nBankSlotCount; i++)
    {
        m_pBankSlotData[i].SRAMAddress = Address;
        Address += m_pBankSlotData[i].NumBytes;
    }
}

Bool8 CAEBankLoader::LoadBankLookupFile()
{
    UInt32 dwBytesRead, dwFileSize;
    s_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\BANKLKUP.DAT", "rb");

    if (hFile <= 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize <= 0)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nBankCount = dwFileSize / sizeof(tBankLookup);
    m_pBankLookupData = new tBankLookup[m_nBankCount];

    dwBytesRead = CFileMgr::Read(hFile, (char *)m_pBankLookupData, dwFileSize);

    if (dwFileSize != dwBytesRead)
    {
        delete[] m_pBankLookupData;
        m_pBankLookupData = NULL;
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::CloseFile(hFile);

    return true;
}

Bool8 CAEBankLoader::LoadSFXPakLookupFile()
{
    UInt32 dwBytesRead, dwFileSize;
    char Filename[128];

    s_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\PAKFILES.DAT", "rb");

    if (hFile <= 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);
    if (dwFileSize <= 0)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    m_nSfxPakCount = dwFileSize / sizeof(tSfxPackFile);
    m_pSfxPakLookupData = new tSfxPackFile[m_nSfxPakCount];

    dwBytesRead = CFileMgr::Read(hFile, (char *)m_pSfxPakLookupData, dwFileSize);

    CFileMgr::CloseFile(hFile);

    if (dwFileSize != dwBytesRead)
    {
        delete[] m_pSfxPakLookupData;
        m_pSfxPakLookupData = NULL;
        return false;
    }

    field_20 = new int32[m_nSfxPakCount];

    for (int i = 0; i < m_nSfxPakCount; i++)
    {
        strcpy(Filename, "AUDIO\\SFX\\");
        strcat(Filename, m_pSfxPakLookupData[i].BaseFilename);
        field_20[i] = CdStreamOpen(Filename, false);
    }

    delete[] m_pSfxPakLookupData;
    m_pSfxPakLookupData = NULL;

    return true;
}

char *CAEBankLoader::GetBankSlotBuffer(UInt16 BankSlotID, UInt32 *pNumBytes)
{
    if (!m_bInitialised)
        return NULL;

    if (BankSlotID >= m_nBankSlotCount)
    {
        *pNumBytes = 0;
        return NULL;
    }

    *pNumBytes = m_pBankSlotData[BankSlotID].NumBytes;
    return m_pBankSlotData[BankSlotID].SRAMAddress + field_1c;
}

void CAEBankLoader::readAudioStreams()
{
#ifdef PLATFORM_PSP
    if (!m_bInitialised)
        return;
#endif
    // A fix of PC's own race (#4677, GTA_FIXES: docs/decompiling.md): the requests share one CD stream channel, and PC
    // asks for its status again at each request, in slot order. Two requests for the same bank slot can then end in the
    // wrong order: the loading tune's half, asked for first (slot 5, request 4), waits in state 3 for the channel while
    // the weapons bank (request 13) reads; that read ends between request 4's look and request 13's, so the bank is
    // copied first and the tune's half after it, over the slot's Bank. CAudioEngine::InitialisePostLoading then waits
    // for the weapons bank for good (4 of 14 headless x86-64 loads of a save; PC has the same race, rarer at its
    // speed). Here the channel's status is read once per pass and is busy after a read starts in it, and the requests
    // are served oldest first (from the next free one, field_668, round the ring), so a slot's requests end in the
    // order they were made.
    int ChannelStatus = CdStreamGetStatus(field_66a);

#ifdef PLATFORM_PSP
    // a sound played that wasn't in the cache: its read has ended
    if (pspFetchEntry >= 0 && ChannelStatus == 0)
    {
        pspSfxCacheDone(pspFetchEntry, pspFetchSkip);
        pspFetchEntry = -1;
    }
#endif
    for (int Age = 0; Age < BANK_MAX_REQUESTS; Age++)
    {
        int i = (field_668 + Age) % BANK_MAX_REQUESTS;
        tBankRequest *pRequest = &field_24[i];

        switch (pRequest->Status)
        {
        case BANK_REQUEST_READING_SOUND:
            if (ChannelStatus == 0 && pRequest->Sound != -1)
            {
#ifdef PLATFORM_PSP
                if (PspCacheOn())
                {
                    // the lone sound's read into the cache has ended: the slot's Sounds keep the bank's offsets
                    if (pspReqEntry[i] >= 0)
                        pspSfxCacheDone(pspReqEntry[i], pspReqSkip[i]);
                    pspReqEntry[i] = -1;
                    m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                    field_66c[pRequest->BankSlot] = pRequest->Sound;
                    pRequest->Bank = -1;
                    pRequest->BankSlot = -1;
                    pRequest->Sound = -1;
                    pRequest->pBuffer = NULL;
                    pRequest->Status = BANK_REQUEST_FREE;
                    field_666--;
                    if (field_664 == i)
                        field_664 = (field_664 + 1) % BANK_MAX_REQUESTS;
                    break;
                }
                if (pRequest->NumBytes > pRequest->pBankSlot->NumBytes)
                    pspLog("audio: sound %d of bank %d (%u bytes) is bigger than slot %d (%u bytes)\n",
                           (int)pRequest->Sound, (int)pRequest->Bank, (unsigned)pRequest->NumBytes,
                           (int)pRequest->BankSlot, (unsigned)pRequest->pBankSlot->NumBytes);
#endif
                memcpy(pRequest->pBankSlot->SRAMAddress + field_1c, pRequest->pData, pRequest->NumBytes);
                m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                m_pBankSlotData[pRequest->BankSlot].Sounds[pRequest->Sound].BankOffset = 0;
                m_pBankSlotData[pRequest->BankSlot].Sounds[(pRequest->Sound + 1) % SFX_BANK_MAX_SOUNDS].BankOffset =
                    pRequest->NumBytes;
                field_66c[pRequest->BankSlot] = pRequest->Sound;
                CMemoryMgr::Free(pRequest->pBuffer);
                pRequest->Bank = -1;
                pRequest->BankSlot = -1;
                pRequest->Sound = -1;
                pRequest->pBuffer = NULL;
                pRequest->Status = BANK_REQUEST_FREE;
                field_666--;
                if (field_664 == i)
                    field_664 = (field_664 + 1) % BANK_MAX_REQUESTS;
            }
            break;
        case BANK_REQUEST_READING:
            if (ChannelStatus == 0)
            {
                if (pRequest->Sound == -1)
                {
#ifdef PLATFORM_PSP
                    if (PspCacheOn())
                    {
                        // only the bank's header: its sounds are read when they're played
                        memcpy(m_pBankSlotData[pRequest->BankSlot].Sounds, ((tBankHeader *)pRequest->pData)->Sounds,
                               sizeof(tSound) * SFX_BANK_MAX_SOUNDS);
                        m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                        m_pBankSlotData[pRequest->BankSlot].NumSounds = ((tBankHeader *)pRequest->pData)->NumSounds;
                        field_66c[pRequest->BankSlot] = -1;
                        CMemoryMgr::Free(pRequest->pBuffer);
                        pRequest->Bank = -1;
                        pRequest->BankSlot = -1;
                        pRequest->Sound = -1;
                        pRequest->pBuffer = NULL;
                        pRequest->Status = BANK_REQUEST_FREE;
                        field_666--;
                        break;
                    }
                    if (pRequest->NumBytes > pRequest->pBankSlot->NumBytes)
                        pspLog("audio: bank %d (%u bytes) is bigger than slot %d (%u bytes)\n", (int)pRequest->Bank,
                               (unsigned)pRequest->NumBytes, (int)pRequest->BankSlot,
                               (unsigned)pRequest->pBankSlot->NumBytes);
#endif
                    memcpy(pRequest->pBankSlot->SRAMAddress + field_1c, pRequest->pData + sizeof(tBankHeader),
                           pRequest->NumBytes);
                    memcpy(m_pBankSlotData[pRequest->BankSlot].Sounds, ((tBankHeader *)pRequest->pData)->Sounds,
                           sizeof(tSound) * SFX_BANK_MAX_SOUNDS);
                    m_pBankSlotData[pRequest->BankSlot].Bank = pRequest->Bank;
                    m_pBankSlotData[pRequest->BankSlot].NumSounds = ((tBankHeader *)pRequest->pData)->NumSounds;
                    field_66c[pRequest->BankSlot] = -1;
                    CMemoryMgr::Free(pRequest->pBuffer);
                    pRequest->Bank = -1;
                    pRequest->BankSlot = -1;
                    pRequest->Sound = -1;
                    pRequest->pBuffer = NULL;
                    pRequest->Status = BANK_REQUEST_FREE;
                    field_666--;
                }
                else
                {
                    memcpy(m_pBankSlotData[pRequest->BankSlot].Sounds, ((tBankHeader *)pRequest->pData)->Sounds,
                           sizeof(tSound) * SFX_BANK_MAX_SOUNDS);
                    m_pBankSlotData[pRequest->BankSlot].Bank = -1;
                    m_pBankSlotData[pRequest->BankSlot].NumSounds = -1;
                    field_66c[pRequest->BankSlot] = -1;

                    tBankHeader *pHeader = (tBankHeader *)pRequest->pData;
                    tSound *pSound;

                    if (pRequest->Sound < pHeader->NumSounds - 1)
                    {
                        pSound = &pHeader->Sounds[pRequest->Sound];
                        pRequest->NumBytes = pHeader->Sounds[pRequest->Sound + 1].BankOffset - pSound->BankOffset;
                    }
                    else
                    {
                        pSound = &pHeader->Sounds[pRequest->Sound];
                        pRequest->NumBytes = m_pBankLookupData[pRequest->Bank].NumBytes - pSound->BankOffset;
                    }

                    UInt32 NumSectors = (pRequest->NumBytes >> 11) + 2;
                    pRequest->Offset += pSound->BankOffset + sizeof(tBankHeader);
                    UInt32 Sector = pRequest->Offset >> 11;

#ifdef PLATFORM_PSP
                    if (PspCacheOn() && pRequest->BankSlot < PSP_SLOT_MAX)
                        pspSlotSounds[pRequest->BankSlot] = pHeader->NumSounds;  // before the header's freed
#endif
                    CMemoryMgr::Free(pRequest->pBuffer);
#ifdef PLATFORM_PSP
                    if (PspCacheOn())
                    {
                        pRequest->pBuffer = NULL;
                        pspReqEntry[i] = -1;
                        uint8_t *pCached;
                        UInt32 Last = (pRequest->Offset + pRequest->NumBytes - 1) >> 11;
                        NumSectors = Last - Sector + 1;
                        if (pspSfxCacheFind(pRequest->PackFile, pRequest->Offset, &pCached) == SFXC_READY)
                        {
                            // already there: done at the next pass with nothing to read
                            pRequest->Status = BANK_REQUEST_READING_SOUND;
                            break;
                        }
                        uint8_t *pRoom = pspSfxCacheBegin(pRequest->PackFile, pRequest->Offset, pRequest->NumBytes,
                                                          NumSectors << 11, &pspReqEntry[i]);
                        if (!pRoom)
                        {
                            if (!pspSfxTooBigLogged)
                                pspLog("audio: sound %d of bank %d (%u bytes) doesn't fit the sound cache (%u KB): "
                                       "a bigger sfx_cache_kb plays it\n",
                                       (int)pRequest->Sound, (int)pRequest->Bank, (unsigned)pRequest->NumBytes,
                                       (unsigned)(pspSfxCacheSize() / 1024));
                            pspSfxTooBigLogged = true;
                            pRequest->Status = BANK_REQUEST_READING_SOUND;
                            break;
                        }
                        pspReqSkip[i] = pRequest->Offset - (Sector << 11);
                        pRequest->pData = (char *)pRoom + pspReqSkip[i];
                        CdStreamRead(field_66a, pRoom, field_20[pRequest->PackFile] | (Sector & CDSTREAM_SECTOR_MASK),
                                     NumSectors);
                        pRequest->Status = BANK_REQUEST_READING_SOUND;
                        ChannelStatus = CDSTREAM_STATUS_READING;
                        break;
                    }
#endif
                    pRequest->pBuffer = CMemoryMgr::Malloc(NumSectors << 11, 0);
                    pRequest->pData = (char *)pRequest->pBuffer + (pRequest->Offset - (Sector << 11));
                    CdStreamRead(field_66a, pRequest->pBuffer, field_20[pRequest->PackFile] | (Sector & CDSTREAM_SECTOR_MASK),
                                 NumSectors);
                    pRequest->Status = BANK_REQUEST_READING_SOUND;
                    ChannelStatus = CDSTREAM_STATUS_READING;
                }
            }
            break;
        case BANK_REQUEST_WAITING:
            if (ChannelStatus == 0)
            {
                UInt32 NumSectors;

                if (pRequest->Sound == -1)
                    NumSectors = ((pRequest->NumBytes + sizeof(tBankHeader)) >> 11) + 2;
                else
                    NumSectors = 4;  // a lone sound's header and its first sectors
#ifdef PLATFORM_PSP
                if (PspCacheOn())
                    NumSectors = 4;  // the header only (4804 bytes from anywhere in a sector)
#endif

                UInt32 Sector = pRequest->Offset >> 11;

                pRequest->pBuffer = CMemoryMgr::Malloc(NumSectors << 11, 0);
                pRequest->pData = (char *)pRequest->pBuffer + (pRequest->Offset - (Sector << 11));
                CdStreamRead(field_66a, pRequest->pBuffer, field_20[pRequest->PackFile] | (Sector & CDSTREAM_SECTOR_MASK),
                             NumSectors);
                pRequest->Status = BANK_REQUEST_READING;
                ChannelStatus = CDSTREAM_STATUS_READING;
            }
            break;
        }
    }
#ifdef PLATFORM_PSP
    // the channel's free: the oldest sound played that isn't in the cache
    if (PspCacheOn() && ChannelStatus == 0 && pspFetchEntry < 0)
    {
        for (;;)
        {
            int Next = -1;
            for (int f = 0; f < PSP_FETCH_MAX; f++)
                if (pspFetches[f].Queued && (Next < 0 || (Int32)(pspFetches[f].Order - pspFetches[Next].Order) < 0))
                    Next = f;
            if (Next < 0)
                break;
            PspFetch &Fetch = pspFetches[Next];
            Fetch.Queued = false;
            uint8_t *pCached;
            if (pspSfxCacheFind(Fetch.Pack, Fetch.FileOffset, &pCached) != SFXC_NONE)
                continue;
            UInt32 Sector = Fetch.FileOffset >> 11;
            UInt32 NumSectors = ((Fetch.FileOffset + Fetch.NumBytes - 1) >> 11) - Sector + 1;
            uint8_t *pRoom = pspSfxCacheBegin(Fetch.Pack, Fetch.FileOffset, Fetch.NumBytes, NumSectors << 11,
                                              &pspFetchEntry);
            if (!pRoom)
            {
                pspFetchEntry = -1;
                if (!pspSfxTooBigLogged)
                    pspLog("audio: a sound of %u bytes doesn't fit the sound cache (%u KB): a bigger sfx_cache_kb "
                           "plays it\n",
                           (unsigned)Fetch.NumBytes, (unsigned)(pspSfxCacheSize() / 1024));
                pspSfxTooBigLogged = true;
                continue;
            }
            pspFetchSkip = Fetch.FileOffset - (Sector << 11);
            CdStreamRead(field_66a, pRoom, field_20[Fetch.Pack] | (Sector & CDSTREAM_SECTOR_MASK), NumSectors);
            break;
        }
    }
#endif
}

tBankLookup *CAEBankLoader::GetBankLookup(UInt16 BankID)
{
    if (!m_bInitialised)
        return NULL;

    if (BankID >= m_nBankCount)
        return NULL;

    return &m_pBankLookupData[BankID];
}

float CAEBankLoader::GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return 0.0f;

    return m_pBankSlotData[BankSlotID].Sounds[SoundID].Headroom / 100.0f;  // stored in hundredths of a dB
}

Bool8 CAEMP3BankLoader::IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID)
{
#ifdef PLATFORM_PSP
    // audio 0 skips allocating the SFX bank buffer; report banks ready so InitialisePostLoading and scripts don't wait forever
    if (!pspTune.audio)
        return true;
#endif
    if (!m_bInitialised)
        return false;

    return m_pBankSlotData[BankSlotID].Bank == BankID;
}

bool CAEMP3BankLoader::GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID)
{
#ifdef PLATFORM_PSP
    if (!pspTune.audio)
        return true;
#endif
    if (!m_bInitialised)
        return false;

    return IsSoundBankLoaded(BankID, BankSlotID);
}

void *CAEMP3BankLoader::GetSoundBuffer(UInt16 SoundID, Int16 BankSlotID, UInt32 *pNumBytes, UInt16 *pFrequency)
{
    if (!m_bInitialised)
        return NULL;

#ifdef PLATFORM_PSP
    pspSfxLastMiss = false;
    if (PspCacheOn())
    {
        int Pack;
        UInt32 FileOffset, NumBytes;
        uint8_t *pData;
        if (!PspSoundSpan(SoundID, BankSlotID, &Pack, &FileOffset, &NumBytes))
            return NULL;
        if (pspSfxCacheFind(Pack, FileOffset, &pData) != SFXC_READY)
        {
            PspFetchSound(Pack, FileOffset, NumBytes);
            pspSfxLastMiss = true;
            return NULL;
        }
        *pFrequency = m_pBankSlotData[BankSlotID].Sounds[SoundID].Frequency;
        *pNumBytes = pspSfxAdpcm() ? SfxaPcmBytes(pData, NumBytes) : NumBytes;
        return pData;
    }
#endif
    short Bank = m_pBankSlotData[BankSlotID].Bank;

    if (Bank == -1 ||
        (m_pBankSlotData[BankSlotID].NumSounds != -1 && m_pBankSlotData[BankSlotID].NumSounds <= SoundID) ||
        (m_pBankSlotData[BankSlotID].NumSounds == -1 && field_66c[BankSlotID] != SoundID))
        return NULL;

    if ((SoundID < SFX_BANK_MAX_SOUNDS && m_pBankSlotData[BankSlotID].NumSounds == -1) ||
        SoundID < m_pBankSlotData[BankSlotID].NumSounds - 1)
        *pNumBytes = m_pBankSlotData[BankSlotID].Sounds[(SoundID + 1) % SFX_BANK_MAX_SOUNDS].BankOffset -
                     m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset;
    else
        *pNumBytes = m_pBankLookupData[m_pBankSlotData[BankSlotID].Bank].NumBytes -
                     m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset;

    *pFrequency = m_pBankSlotData[BankSlotID].Sounds[SoundID].Frequency;

#ifdef PLATFORM_PSP
    // the converter's ADPCM packs: the channels get the sound's PCM size and decode it (AEStaticChannel_PC.cpp)
    if (pspSfxAdpcm())
        *pNumBytes = SfxaPcmBytes((const uint8_t *)(m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset +
                                                    m_pBankSlotData[BankSlotID].SRAMAddress + field_1c),
                                  *pNumBytes);
#endif
    return m_pBankSlotData[BankSlotID].Sounds[SoundID].BankOffset + m_pBankSlotData[BankSlotID].SRAMAddress + field_1c;
}

int CAEMP3BankLoader::GetLoopOffset(UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return -1;

    return m_pBankSlotData[BankSlotID].Sounds[SoundID].LoopStartOffset;
}

Bool8 CAEMP3BankLoader::IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
#ifdef PLATFORM_PSP
    if (!pspTune.audio)
        return true;
#endif
    if (m_bInitialised && m_pBankSlotData[BankSlotID].Bank == BankID && field_66c[BankSlotID] == SoundID)
        return true;

    return false;
}

UInt8 CAEMP3BankLoader::GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
#ifdef PLATFORM_PSP
    if (!pspTune.audio)
        return 1;
#endif
    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return 1;

    return 0;
}

// Matched (asm11, 2026-11-16) with two dead flag blocks, FAKEMATCH #2740: asm8's block at the top (below) for the
// address sum's wrap, and a dead read of LoopStartOffset after `LoopStartOffset *= 2;` and the call (now a dead store, below), which keeps the
// doubled value a def of LoopStartOffset, coloured in edi: `add edi, edi; push edi` with no scratch pick, so the two
// stores after it take the original's edx/ecx. `LoopStartOffset * 2` passed directly (or `*=` with nothing reading it
// after) is a scratch temporary: `lea edx, [edi + edi]`. Without the top block 15 bytes are off, without the read 9
// masked instructions. The notes below are from before.
// (fm-2740, 2026-11-18) The dead read's flag is gone: `pLoopTimes[VirtualChannel] = LoopStartOffset;` after the
// if/else, a store the next statements overwrite (dead-store eliminated, no code), also keeps the doubled value a def
// of LoopStartOffset and matches. Not it: the same store inside the else arm after the call (77 bytes), the -1 arm
// as `= LoopStartOffset`, a ternary, `!=` first, `-1 ==`, a UInt32 local, the result stored back in LoopStartOffset,
// LoopStartTime declared -1, or pLoopTimes written -1 (or the offset) first and overwritten in an `if (!= -1)`.
// (asm8, 2026-11-16) The address sum's order is a wrap: tv301 (slot offset) and tv303 (base) are 2 apart, so with the
// slot at tv1022 or tv1023 the base's rank wraps past 1024 and the slot is added first. A dead flag block ahead of the
// loop of 48 `pSoundLengths[i] = pLoopTimes[i] * pSoundLengths[i];` (i = 0..47; 7 temporaries each, slot 1020) and one
// `pSoundLengths[100] = 1;` (+2, slot 1022, base 1024) gives the original's sum and the SoundBytes arm and takes the
// draft from 16 masked instructions to 9 (not kept: not exact). Left: `add edi, edi; push edi` for LoopStartOffset * 2,
// where cl writes `lea edx, [edi + edi]; push edx`, and the stores after it are one scratch turn off from that lea.
// Unchanged at 9 by: `<< 1`, `+ LoopStartOffset`, `2 *`, a UInt32 cast, `LoopStartOffset *= 2` (or `+=`) in the else
// arm before the call, the member read twice with no local, and LoopStartTime = -1 written before an `if (!= -1)`
// (49), declared with -1 (42) or as `= LoopStartOffset` in the -1 arm.
// (asm4, 2026-11-15) The commute log's late line for line 361 sums tv303 (the CSE'd m_pBankSlotData load) ahead of tv301
// (curBankSlot * 0x12d4): the original's `[eax + edx + 10h]` needs the slot offset's temporary numbered above the base's,
// i.e. made after it. KeepIt round m_pBankSlotData, the Bank read, curSound or curBankSlot, a false bDebug flag's dead
// def ahead of the Bank read, `(m_pBankSlotData + curBankSlot)->Bank` and an int index all leave the numbers and the
// code as they are (16 masked).
// (rotsweep, 2026-11-15) cl 13's picker log (#2612): the scratch renames all follow from the address sum's order
// below, not from a turn of their own. Summing (slot + sound * 12) first, as the original does, frees the slot
// offset's eax at that lea while the base holds edx, so the round-robin pick from edx wraps to eax; replaying the
// picks from there gives the original's registers in the SoundBytes arm (lea edx / load eax) and at the two stores
// (edx, ecx). Fix the commute and the renames go with it.
// (fresh, 2026-11-15) 37 -> 16 masked instructions: Android's SoundBytes local set by an if/else whose two arms each
// subtract the sound's own BankOffset (NumBytes - Sounds[c].BankOffset, Sounds[c + 1].BankOffset - Sounds[c].BankOffset).
// The block log shows the jump optimiser's `merge hoisted` taking the arms' identical address of Sounds[c] (slot +
// sound * 12 + base) ahead of the test and `merge sunk` their identical load-and-subtract tails after it, so the
// value is read as [+20h]/[+14h]/[+1Ch] as the original does (a ternary with the subtraction in both arms gives the
// same code). Left (the commute log): the address
// is summed (base + sound * 12) + slot where the original sums (slot + sound * 12) + base, so the CSE'd base load
// (tv303) and slot offset (tv301) are the other way round in the late commute: the original numbers the base's temporary
// below the slot offset's (symbol numbers, not source order: line 339's front-end order is slot, sound, base in both);
// the end's `lea edx, [edi+edi]` and the two stores' registers follow.
// (tri2, 2026-11-13) Triage, first difference by the stage that decides it: colour. dx/cx, edi/edx, bx/di swaps from
// the second test on: two ranges taken off in the other order [50/193]
// (gp3e, 2026-11-12) Statement generators found nothing (42 normalised).
// The original works out base + slot + sound * 12 before the comparison with NumSounds - 1, without the 0x14 of Sounds, and
// reads [+0x20], [+0x14] and [+0x1c] from it, so that it's in ecx on both sides. Everything past the first call matches. A
// tSound pointer takes the 0x14 with it, and array expressions compute it in each arm. It also has the base in edx
// where this has edi.
// Tried (n4a): the next offset through a local or an if, the size through a local (45 instructions), the subtraction
// turned round, Sounds[curSound + 1] through the current entry's address: the entry's address still isn't worked out
// ahead of the ternary.
// (asm2, 2026-11-15) A `tBankSlot &Slot = m_pBankSlotData[curBankSlot];` reference for every use is 27 masked; brackets
// round each early read, compare and subtraction leave it at 16 (integer brackets add no node).
void CAEBankLoader::UpdateVirtualChannels(tVirtualChannelSettings *pSettings, Int16 *pSoundLengths, Int16 *pLoopTimes)
{
#ifdef PLATFORM_PSP
    if (!m_bInitialised)
    {
        for (int VirtualChannel = 0; VirtualChannel < AE_NUM_VIRTUAL_CHANNELS; VirtualChannel++)
        {
            pSoundLengths[VirtualChannel] = -1;
            pLoopTimes[VirtualChannel] = -1;
        }
        return;
    }
#endif
    // FAKEMATCH (#2740): a dead debug block, folded away with no code. Its flag survives to value numbering, so its 49
    // statements move C2's late temporaries by +721 and the slot offset's and bank-slot base's straddle the 1024 wrap:
    // the address is summed as the original's. Without it, 15 bytes at +5b; pointer locals 202+ (pal, 7208039294).
    // The block's subscripts are the virtual channels, 0 to 47, written out one statement each.
    bool bDebug = false;
    if (bDebug)
    {
        pSoundLengths[0] = pLoopTimes[0] * pSoundLengths[0];
        pSoundLengths[1] = pLoopTimes[1] * pSoundLengths[1];
        pSoundLengths[2] = pLoopTimes[2] * pSoundLengths[2];
        pSoundLengths[3] = pLoopTimes[3] * pSoundLengths[3];
        pSoundLengths[4] = pLoopTimes[4] * pSoundLengths[4];
        pSoundLengths[5] = pLoopTimes[5] * pSoundLengths[5];
        pSoundLengths[6] = pLoopTimes[6] * pSoundLengths[6];
        pSoundLengths[7] = pLoopTimes[7] * pSoundLengths[7];
        pSoundLengths[8] = pLoopTimes[8] * pSoundLengths[8];
        pSoundLengths[9] = pLoopTimes[9] * pSoundLengths[9];
        pSoundLengths[10] = pLoopTimes[10] * pSoundLengths[10];
        pSoundLengths[11] = pLoopTimes[11] * pSoundLengths[11];
        pSoundLengths[12] = pLoopTimes[12] * pSoundLengths[12];
        pSoundLengths[13] = pLoopTimes[13] * pSoundLengths[13];
        pSoundLengths[14] = pLoopTimes[14] * pSoundLengths[14];
        pSoundLengths[15] = pLoopTimes[15] * pSoundLengths[15];
        pSoundLengths[16] = pLoopTimes[16] * pSoundLengths[16];
        pSoundLengths[17] = pLoopTimes[17] * pSoundLengths[17];
        pSoundLengths[18] = pLoopTimes[18] * pSoundLengths[18];
        pSoundLengths[19] = pLoopTimes[19] * pSoundLengths[19];
        pSoundLengths[20] = pLoopTimes[20] * pSoundLengths[20];
        pSoundLengths[21] = pLoopTimes[21] * pSoundLengths[21];
        pSoundLengths[22] = pLoopTimes[22] * pSoundLengths[22];
        pSoundLengths[23] = pLoopTimes[23] * pSoundLengths[23];
        pSoundLengths[24] = pLoopTimes[24] * pSoundLengths[24];
        pSoundLengths[25] = pLoopTimes[25] * pSoundLengths[25];
        pSoundLengths[26] = pLoopTimes[26] * pSoundLengths[26];
        pSoundLengths[27] = pLoopTimes[27] * pSoundLengths[27];
        pSoundLengths[28] = pLoopTimes[28] * pSoundLengths[28];
        pSoundLengths[29] = pLoopTimes[29] * pSoundLengths[29];
        pSoundLengths[30] = pLoopTimes[30] * pSoundLengths[30];
        pSoundLengths[31] = pLoopTimes[31] * pSoundLengths[31];
        pSoundLengths[32] = pLoopTimes[32] * pSoundLengths[32];
        pSoundLengths[33] = pLoopTimes[33] * pSoundLengths[33];
        pSoundLengths[34] = pLoopTimes[34] * pSoundLengths[34];
        pSoundLengths[35] = pLoopTimes[35] * pSoundLengths[35];
        pSoundLengths[36] = pLoopTimes[36] * pSoundLengths[36];
        pSoundLengths[37] = pLoopTimes[37] * pSoundLengths[37];
        pSoundLengths[38] = pLoopTimes[38] * pSoundLengths[38];
        pSoundLengths[39] = pLoopTimes[39] * pSoundLengths[39];
        pSoundLengths[40] = pLoopTimes[40] * pSoundLengths[40];
        pSoundLengths[41] = pLoopTimes[41] * pSoundLengths[41];
        pSoundLengths[42] = pLoopTimes[42] * pSoundLengths[42];
        pSoundLengths[43] = pLoopTimes[43] * pSoundLengths[43];
        pSoundLengths[44] = pLoopTimes[44] * pSoundLengths[44];
        pSoundLengths[45] = pLoopTimes[45] * pSoundLengths[45];
        pSoundLengths[46] = pLoopTimes[46] * pSoundLengths[46];
        pSoundLengths[47] = pLoopTimes[47] * pSoundLengths[47];
        pSoundLengths[100] = 1;
    }

    for (int VirtualChannel = 0; VirtualChannel < AE_NUM_VIRTUAL_CHANNELS; VirtualChannel++)
    {
        short curBankSlot = pSettings->BankSlotIDs[VirtualChannel];

        if (curBankSlot >= 0)
        {
            short curSound = pSettings->SoundIDs[VirtualChannel];

            if (curSound >= 0)
            {
                short Bank = m_pBankSlotData[curBankSlot].Bank;

                if (Bank != -1)
                {
                    short NumSounds = m_pBankSlotData[curBankSlot].NumSounds;

                    if (curSound < NumSounds || NumSounds < 0)
                    {
                        int SoundBytes;
                        if (curSound == NumSounds - 1)
                            SoundBytes = m_pBankLookupData[Bank].NumBytes - m_pBankSlotData[curBankSlot].Sounds[curSound].BankOffset;
                        else
                            SoundBytes = m_pBankSlotData[curBankSlot].Sounds[curSound + 1].BankOffset - m_pBankSlotData[curBankSlot].Sounds[curSound].BankOffset;
#ifdef PLATFORM_PSP
                        int PspPack;
                        UInt32 PspOffset, PspBytes;
                        if (PspCacheOn())
                            SoundBytes = PspSoundSpan(curSound, curBankSlot, &PspPack, &PspOffset, &PspBytes)
                                             ? PspPcmBytesGuess(PspBytes)
                                             : 0;
                        else if (pspSfxAdpcm())
                            SoundBytes = SfxaPcmBytes(
                                (const uint8_t *)(field_1c + m_pBankSlotData[curBankSlot].SRAMAddress +
                                                  m_pBankSlotData[curBankSlot].Sounds[curSound].BankOffset),
                                SoundBytes);
#endif
                        Int16 SoundLength = CAEAudioUtility::ConvertFromBytesToMS(SoundBytes,
                            m_pBankSlotData[curBankSlot].Sounds[curSound].Frequency, 1);
                        Int16 LoopStartTime;

                        int LoopStartOffset = m_pBankSlotData[pSettings->BankSlotIDs[VirtualChannel]]
                                             .Sounds[pSettings->SoundIDs[VirtualChannel]]
                                             .LoopStartOffset;

                        if (LoopStartOffset == -1)
                            LoopStartTime = -1;
                        else
                        {
                            LoopStartOffset *= 2;
                            LoopStartTime = CAEAudioUtility::ConvertFromBytesToMS(
                                LoopStartOffset,
                                m_pBankSlotData[pSettings->BankSlotIDs[VirtualChannel]]
                                    .Sounds[pSettings->SoundIDs[VirtualChannel]]
                                    .Frequency,
                                1);
                        }

                        // A stand-in for code the PC binary proves was there and neither binary's text recovers (was
                        // FAKEMATCH #2740), on class K's footing (#3296, 2026-11-20: a dead store the PC binary proves,
                        // in PC-only code). The original doubles the offset in LoopStartOffset's own register (`add
                        // edi, edi; push edi`), so the doubled value was LoopStartOffset's def, read again after the
                        // call: with nothing reading it, `*= 2` is a scratch temporary, `lea edx, [edi + edi]`, whose
                        // pick also turns the pSoundLengths/pLoopTimes reloads' edx and ecx round
                        // (docs/symptoms/2026-11-16-0048-*). Nothing in the binary reads it there, so that later
                        // reference left no code; this store, overwritten below with no call between, stands in for it
                        // (dbg, 2026-11-26: without it the 72 differing bytes are only the lea, those reloads and the
                        // branch displacements the lea's extra byte moves, from +38)
                        pLoopTimes[VirtualChannel] = LoopStartOffset;
                        pSoundLengths[VirtualChannel] = SoundLength;
                        pLoopTimes[VirtualChannel] = LoopStartTime;
                        continue;
                    }
                }
            }
        }

        pSoundLengths[VirtualChannel] = -1;
        pLoopTimes[VirtualChannel] = -1;
    }
}

Bool8 CAEBankLoader::LoadBankSlotFile()
{
    UInt32 dwBytesRead, dwFileSize;

    s_native hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\BANKSLOT.DAT", "rb");

    if (hFile <= 0)
        return false;

    dwFileSize = CFileMgr::GetTotalSize(hFile);

    if (dwFileSize <= 2)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    CFileMgr::Read(hFile, (char *)&m_nBankSlotCount, sizeof(m_nBankSlotCount));

    m_pBankSlotData = new tBankSlot[m_nBankSlotCount];

    if (m_pBankSlotData == NULL)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }

    dwBytesRead = CFileMgr::Read(hFile, (char *)m_pBankSlotData, dwFileSize - 2);

    if (dwFileSize - 2 != dwBytesRead)
    {
        CFileMgr::CloseFile(hFile);
        delete[] m_pBankSlotData;
        m_pBankSlotData = NULL;
        return false;
    }

    CFileMgr::CloseFile(hFile);

    CalculateBankSlotAddresses();

    field_18 = m_pBankSlotData[m_nBankSlotCount - 1].SRAMAddress + m_pBankSlotData[m_nBankSlotCount - 1].NumBytes;
#ifdef PLATFORM_PSP
    // the sound effect cache in place of the slots' memory (sfx_cache_kb: -1 the build's choice, 0 none, or KB). The
    // build's choice: 384 KB (the DS port's is 256 KB of 8-bit sound; the converter's ADPCM at half rate is ~60 KB for
    // ten seconds of speech), none if that's most of the slots anyway. A sound bigger than the cache isn't played
    // (the log says): the loading tune's halves are, so loading_music 1 wants sfx_cache_kb 0
    {
        UInt32 Largest = 0;
        for (int i = 0; i < m_nBankSlotCount; i++)
            if (m_pBankSlotData[i].NumBytes > Largest)
                Largest = m_pBankSlotData[i].NumBytes;
        int CacheKB = pspTune.sfxCacheKB;
        if (CacheKB < 0)
        {
#ifdef GTASA_PSP_LITE
            CacheKB = 384;
#else
            CacheKB = 0;
#endif
            if ((UInt32)CacheKB * 1024 > field_18 * 3 / 4)
                CacheKB = 0;
        }
        void *pCache = CacheKB > 0 ? CMemoryMgr::Malloc((UInt32)CacheKB * 1024 + 64, 0) : NULL;
        pspSfxCacheSetup(pCache, pCache ? (size_t)CacheKB * 1024 + 64 : 0);
        if (pspSfxCacheActive())
        {
            field_1c = NULL;
            pspLog("audio: sound effect cache %u KB in place of the bank slots' %u KB (the biggest slot %u KB); the "
                   "sounds are read when they're played\n",
                   (unsigned)(pspSfxCacheSize() / 1024), (unsigned)(field_18 / 1024), (unsigned)(Largest / 1024));
            return true;
        }
        pspLog("audio: the bank slots' %u KB (no sound effect cache)\n", (unsigned)(field_18 / 1024));
    }
#endif
    field_1c = (char *)CMemoryMgr::Malloc(field_18, 0);

    return true;
}

void CAEMP3BankLoader::LoadSoundBank(UInt16 BankID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return;

    if (BankID > m_nBankCount || BankSlotID < 0 || BankSlotID > m_nBankSlotCount)
        return;

    if (IsSoundBankLoaded(BankID, BankSlotID))
        return;

    // PC only (Android's LoadRequest asks HasLoadTask instead). Written as a `for`, the block after it is common enough
    // for cl to inline GetBankLookup (weighted 56 against inlT 74), where the original calls it (4e06dd). This `while`
    // and a `do`/`while` both keep the call and give the original's bytes. LoadSound's loop is written the same way,
    // and there a `for` gives the same bytes too.
    int i = 0;
    while (i < BANK_MAX_REQUESTS)
    {
        if (field_24[i].Bank == BankID && field_24[i].BankSlot == BankSlotID)
            return;
        i++;
    }

    tBankLookup *pLookup = GetBankLookup(BankID);

    field_24[field_668].Bank = BankID;
    field_24[field_668].BankSlot = BankSlotID;
    field_24[field_668].Sound = -1;
    field_24[field_668].pBankSlot = &m_pBankSlotData[BankSlotID];
    field_24[field_668].PackFile = pLookup->PackFile;
    field_24[field_668].Offset = pLookup->FileOffset;
    field_24[field_668].NumBytes = pLookup->NumBytes;
    field_24[field_668].Status = BANK_REQUEST_WAITING;
    field_666++;
    field_668 = (field_668 + 1) % BANK_MAX_REQUESTS;
}

void CAEMP3BankLoader::LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID)
{
    if (!m_bInitialised)
        return;

    if (SoundID >= SFX_BANK_MAX_SOUNDS || BankID > m_nBankCount || BankSlotID < 0 || BankSlotID > m_nBankSlotCount)
        return;

    if (IsSoundLoaded(BankID, SoundID, BankSlotID))
        return;

    int i = 0;
    while (i < BANK_MAX_REQUESTS)
    {
        if (field_24[i].Sound == SoundID && field_24[i].Bank == BankID && field_24[i].BankSlot == BankSlotID)
            return;
        i++;
    }

    tBankLookup *pLookup = GetBankLookup(BankID);

    field_24[field_668].Bank = BankID;
    field_24[field_668].BankSlot = BankSlotID;
    field_24[field_668].Sound = SoundID;
    field_24[field_668].pBankSlot = &m_pBankSlotData[BankSlotID];
    field_24[field_668].PackFile = pLookup->PackFile;
    field_24[field_668].Offset = pLookup->FileOffset;
    field_24[field_668].Status = BANK_REQUEST_WAITING;
    field_666++;
    field_668 = (field_668 + 1) % BANK_MAX_REQUESTS;
}

Bool8 CAEBankLoader::Initialise()
{
    InitialiseBankRequests();
#ifdef PLATFORM_PSP
    if (!pspTune.audio)
    {
        m_pBankSlotData = NULL;
        m_pBankLookupData = NULL;
        field_18 = 0;
        field_1c = NULL;
        field_20 = NULL;
        m_nBankSlotCount = 0;
        m_nBankCount = 0;
        m_nSfxPakCount = 0;
        m_bInitialised = false;
        pspLog("audio: audio=0, skipped SFX bank buffer allocation\n");
        return true;
    }
#endif

    if (!LoadBankSlotFile())
        return false;

    if (!LoadBankLookupFile())
        return false;

    if (!LoadSFXPakLookupFile())
        return false;

    m_bInitialised = true;

    return true;
}
