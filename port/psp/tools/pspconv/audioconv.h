// SA's sound made the PSP port's:
//
// - the sound effect packs (audio/SFX/*: 16-bit PCM banks, with speech) as 4-bit ADPCM (port/psp/common/sfxadpcm.h),
//   a quarter of the memory in the game's bank slots and of the space; BANKLKUP.DAT and BANKSLOT.DAT made to match,
//   and audio/CONFIG/SFXADPCM.DAT written to tell the game;
// - the streams (audio/streams/*: the radio, the cutscenes' music, the mission streams; Ogg Vorbis tracks behind a
//   header, XORed) as MP3s (CBR, no Xing frame, 44.1 kHz stereo), which the PSP's Media Engine decodes, and
//   TRAKLKUP.DAT made to match. Or, to leave them out, each track a second of silence (no radio, a 2 GB smaller
//   game).
#pragma once

#include <stdint.h>
#include <functional>
#include <string>

namespace audioconv {

struct Report {
    std::function<void(const std::string &)> line;      // a line for the log
    std::function<void(int64_t)> advance;               // source bytes done (for the progress bar)
    std::function<bool()> cancelled;
};

struct SfxStats {
    int banks = 0, sounds = 0, halved = 0;
    int64_t pcmBytes = 0, adpcmBytes = 0, slotsBefore = 0, slotsAfter = 0;
};

// the source bytes the sound effect packs have (for the progress bar)
int64_t sfxBytes(const std::string &srcAudio);
int64_t streamBytes(const std::string &srcAudio);

// srcAudio, dstAudio: the game's audio folder and the output's
// halfRate: each sound above 16 kHz at half its rate (two samples averaged, its frequency and loop start halved in
// the bank's header): about half the game's sound memory, the PSP-1000's
bool convertSfx(const std::string &srcAudio, const std::string &dstAudio, Report &report, SfxStats &stats,
                std::string &error, bool halfRate = false);

struct StreamSettings {
    int bitrate = 96;   // kbit/s
    bool silent = false; // each track a second of silence
    int threads = 2;
};

bool convertStreams(const std::string &srcAudio, const std::string &dstAudio, const StreamSettings &settings,
                    Report &report, std::string &error);

}  // namespace audioconv
