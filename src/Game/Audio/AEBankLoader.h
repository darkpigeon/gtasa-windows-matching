// Partial: declarations are added as decompiled units need them.
#pragma once

#include "IOPAudioRPC.h"
#include "../Core/dma.h"

// Android's AEBankLoader.h (its name, unconfirmed): the most sounds a bank holds
#define SFX_BANK_MAX_SOUNDS 400
// the bank and sound load requests queued at once, a ring (field_24). Real name unknown: Android has the literal
#define BANK_MAX_REQUESTS 50  // real name unknown
// a request's Status: free, waiting for the stream channel, reading the bank (or the sound's header) and reading a lone
// sound's data. Real names unknown: Android's loader reads its banks another way
#define BANK_REQUEST_FREE 0  // real name unknown
#define BANK_REQUEST_WAITING 1  // real name unknown
#define BANK_REQUEST_READING 2  // real name unknown
#define BANK_REQUEST_READING_SOUND 3  // real name unknown
// the CdStream channel the bank loader reads on (field_66a). Real name unknown: Android's
// loader reads its banks another way
#define BANK_CDSTREAM_CHANNEL 4  // real name unknown

typedef struct
{
    int BankOffset;
    int LoopStartOffset;
    unsigned short Frequency;
    short Headroom;
} tSound;

typedef struct
{
    unsigned int SRAMAddress;
    unsigned int NumBytes;
    int LoadSemaID;
    int PlaySemaID;
    short Bank;
    short NumSounds;
    tSound Sounds[SFX_BANK_MAX_SOUNDS];
} tBankSlot;

typedef struct
{
    unsigned char PackFile;
    unsigned int FileOffset;
    unsigned int NumBytes;
} tBankLookup;

typedef struct
{
    char BaseFilename[9];  // #4452: 8 characters and the terminator, as Android has it
    unsigned int FileCopyLSNs[10];  // #4452: the copies' disc sectors, as Android has them
} tSfxPackFile;

typedef struct
{
    tBankSlot *pBankSlot;
    UInt32 Offset;
    UInt32 NumBytes;
    char *pData;
    void *pBuffer;
    int32 Status;
    Int16 Bank;
    Int16 BankSlot;
    Int16 Sound;
    UInt8 PackFile;
} tBankRequest;

typedef struct
{
    Int16 NumSounds;
    tSound Sounds[SFX_BANK_MAX_SOUNDS];
} tBankHeader;

// Android's loader reads its banks another way, so what's past m_bInitialised comes from this binary, with invented
// names.
class CAEBankLoader
{
protected:
    tBankSlot *m_pBankSlotData;
    tBankLookup *m_pBankLookupData;
    tSfxPackFile *m_pSfxPakLookupData;
    Int16 m_nBankSlotCount;
    Int16 m_nBankCount;
    Int16 m_nSfxPakCount;
    Int16 m_lastBankSlotLoaded;
    Bool8 m_bInitialised;
    UInt32 field_18;
    char *field_1c;
    int32 *field_20;
    tBankRequest field_24[BANK_MAX_REQUESTS];
    Int16 field_664;
    Int16 field_666;
    Int16 field_668;
    Int16 field_66a;
    Int16 field_66c[60];  // a bank slot's: 60 from the 0x6e4 bytes CAEAudioHardware::Initialise allocates

public:
    Bool8 Initialise();
    void readAudioStreams();
    // real name unknown: named from what it does: a bank slot's buffer and size (was sub_4DFDE0)
    char *GetBankSlotBuffer(UInt16 BankSlotID, UInt32 *pNumBytes);
    float GetSoundHeadroom(UInt16 SoundID, Int16 BankSlotID);
    void UpdateVirtualChannels(tVirtualChannelSettings *pSettings, Int16 *pSoundLengths, Int16 *pLoopTimes);
#ifdef PLATFORM_PSP
    // the sound effect cache (sfx_cache_kb, port/psp/platform/sfxcache.h): a sound's place in its pack, and the reads
    // of the sounds played that aren't in it
    Bool8 PspSoundSpan(UInt16 SoundID, Int16 BankSlotID, int *pPack, UInt32 *pFileOffset, UInt32 *pNumBytes);
    void PspFetchSound(int Pack, UInt32 FileOffset, UInt32 NumBytes);
    Bool8 PspSoundReady(UInt16 SoundID, Int16 BankSlotID);
#endif

protected:
    tBankLookup *GetBankLookup(UInt16 BankID);
    Bool8 LoadBankSlotFile();
    Bool8 LoadBankLookupFile();
    Bool8 LoadSFXPakLookupFile();
    // real name unknown: named from what it does: empties the 50 bank requests (was sub_4dfb60)
    void InitialiseBankRequests();
    // real name unknown: named from what it does: lays the bank slots out in SRAMAddress order (was sub_4dfba0)
    void CalculateBankSlotAddresses();
};
