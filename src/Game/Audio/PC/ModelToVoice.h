// Partial: from the DWARF; declarations are added as decompiled units need them. The tables are defined in
// AEPedSpeechAudioEntity.cpp.
#pragma once

#include "../../Core/dma.h"

// the special peds with voices of their own (gSpecialPedVoiceNameLookup's names, gSpecialPedVoiceLookup's voices),
// and the longest name with its terminator. Real names unknown: Android has the literals
#define NUM_SPECIAL_PED_VOICES 45  // real name unknown
#define SPECIAL_PED_VOICE_NAME_LENGTH 20  // real name unknown
extern char gSpecialPedVoiceNameLookup[NUM_SPECIAL_PED_VOICES][SPECIAL_PED_VOICE_NAME_LENGTH];
// #4452: the tables' other sizes are Android's literals: a special ped's 3 columns, gModelVoiceLookup's 5, and the
// 360 global speech contexts of 8 columns (SPEECH_LOOKUP_REPEAT_TIME's row, below, is the last)
extern Int16 gSpecialPedVoiceLookup[NUM_SPECIAL_PED_VOICES][3];
extern short gModelVoiceLookup[1][5];
// gSpeechContextLookup's rows: the global context, then its context for each speech ped type (column m_PedType + 1),
// then how long (ms) before it can be said again. Real name unknown: Android has the literal
#define SPEECH_LOOKUP_REPEAT_TIME 6  // real name unknown
extern short gSpeechContextLookup[360][8];
extern UInt32 gGlobalSpeechContextNextPlayTime[360];
