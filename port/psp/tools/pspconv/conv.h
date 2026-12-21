// The converter: makes GTA San Andreas for PC (1.0, your own copy) the PSP port's, ready to play: a game folder (for
// PSP/GAME/, with EBOOT.PBP), or a disc image (ISO, or CSO compressed) for a custom firmware that starts them. Used by
// the window (gui.cpp, Windows) and the command line (pspconv.cpp). Adapted from reVC-psp's converter
// (dca3-optimizations branch, utils/pspconv) for SA's files.
#pragma once

#include <stdint.h>
#include <string>

namespace conv {

enum Target {
    PSP_2000,  // PSP-2000/3000/Go/Street (64 MB): EBOOT.PBP
    PSP_1000,  // PSP-1000 (32 MB): EBOOT-PSP1000.PBP, smaller textures
};

enum Output {
    OUT_FOLDER,  // a game folder (copied to PSP/GAME/), with EBOOT.PBP
    OUT_ISO,     // a disc image with the EBOOT's program in it (isowrite.h)
    OUT_CSO,     // the same, compressed
};

enum Audio {
    AUDIO_ALL,       // sound effects (ADPCM) and the streams (MP3): radio, cutscenes' music, mission streams
    AUDIO_SFX_ONLY,  // sound effects; every stream a second of silence (about 1.5 GB smaller)
};

struct Options {
    std::string src;     // the PC game's folder (only read)
    std::string dst;     // the game folder to make, or the ISO or CSO file
    Output output = OUT_FOLDER;
    std::string eboot;   // the EBOOT.PBP that goes in ("" in a folder: copy one in yourself)
    std::string assets;  // the port's own files (port/psp/assets: the PSP buttons' textures), "" to leave out
    Target target = PSP_2000;
    int worldSize = 128;  // the models' textures' largest side: 64, 128 or 256
    int uiSize = 256;     // the fonts', HUD's, menus' and loading screens'
    bool lowColours = false;  // the models' textures with 16 colours (half the memory)
    bool sixteenWhenClose = true;  // (not lowColours) 16 colours for each texture that looks the same with them
    bool mips = true;
    Audio audio = AUDIO_ALL;
    int bitrate = 96;     // the streams' MP3s, kbit/s
    bool sfxHalfRate = false;  // the sound effects at half their sample rate: half the game's sound memory
    bool packModels = true;  // the models' geometry packed for the PSP (dffconv.h)
    int threads = 0;      // 0: as many as the computer has
};

struct Listener {
    virtual ~Listener() {}
    virtual void line(const std::string &text) = 0;  // a line for the log
    virtual void progress(double fraction) = 0;      // 0..1
    virtual bool cancelled() { return false; }
};

// the defaults for a PSP model (texture sizes, colours, bit rate)
void defaultsFor(Target target, Options &opt);

// checks the choices before starting: "" when fine, else what's wrong
std::string checkFolders(const Options &opt);

// does the whole conversion; false when it stopped (error or cancelled)
bool run(const Options &opt, Listener &listener);

}  // namespace conv
