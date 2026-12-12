#pragma once

#include "AEBankLoader.h"
#include "IOPAudioRPC.h"
#include "../Core/dma.h"

// This build keeps its banks in one block of memory and has no virtual functions, so this is Android's name for what
// shares CAEBankLoader's members.
class CAEMP3BankLoader : public CAEBankLoader
{
public:
    CAEMP3BankLoader();  // 4dfb10: m_bInitialised and field_66a, as Android's CAEBankLoader's sets the first
    // declared as Android's is (virtual there, and this build has no vtable), and like the constructor not defined here:
    // the original has one destructor, 4dfb20, in AEPCBankLoader.cpp's run, which CAEAudioHardware::Terminate calls.
    // Implicit, it was an inline copy of AEAudioHardwarePC.cpp's (#3751)
    ~CAEMP3BankLoader();
    Bool8 IsSoundBankLoaded(UInt16 BankID, Int16 BankSlotID);
    bool GetSoundBankLoadingStatus(UInt16 BankID, Int16 BankSlotID);
    void *GetSoundBuffer(UInt16 SoundID, Int16 BankSlotID, UInt32 *pNumBytes, UInt16 *pFrequency);
    int GetLoopOffset(UInt16 SoundID, Int16 BankSlotID);
    Bool8 IsSoundLoaded(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    UInt8 GetSoundLoadingStatus(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
    void LoadSoundBank(UInt16 BankID, Int16 BankSlotID);
    void LoadSound(UInt16 BankID, UInt16 SoundID, Int16 BankSlotID);
};
