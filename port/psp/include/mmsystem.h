/* The Linux port's stand-in for <mmsystem.h> (see windows.h): the wave format the audio channels keep. */
#ifndef GTASA_LINUX_MMSYSTEM_H
#define GTASA_LINUX_MMSYSTEM_H
#include "windows.h"
typedef UINT MMRESULT;
#define WAVE_FORMAT_PCM 1
#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
    WORD wFormatTag, nChannels;
    DWORD nSamplesPerSec, nAvgBytesPerSec;
    WORD nBlockAlign, wBitsPerSample, cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
#pragma pack(pop)
#endif
