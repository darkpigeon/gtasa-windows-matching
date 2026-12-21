// pspconv: the converter from the command line (Windows, Linux, macOS). The window is gui.cpp (SAPSPConverter.exe);
// both do the same (conv.cpp).
//
//   pspconv <GTA San Andreas folder> <output folder> [lite] [options]
//   pspconv <GTA San Andreas folder> <file.iso or file.cso> [lite] [options]
//
// A folder: ready to copy to PSP/GAME/ (EBOOT.PBP in it). An ISO or CSO: the game as a disc image for a custom
// firmware that starts them (the output's ending, or --iso / --cso).
#include "conv.h"
#include "fsutil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Printer : conv::Listener {
    int lastPercent = -1;
    void line(const std::string &text) override
    {
        if (lastPercent >= 0) {
            printf("\n");
            lastPercent = -1;
        }
        printf("%s\n", text.c_str());
        fflush(stdout);
    }
    void progress(double f) override
    {
        int p = (int)(f * 100);
        if (p != lastPercent) {
            lastPercent = p;
            printf("\r%3d%%", p);
            fflush(stdout);
        }
    }
};

static void usage(const char *me)
{
    printf("usage: %s <GTA San Andreas folder> <output folder> [lite] [options]\n"
           "       %s <GTA San Andreas folder> <name.iso or name.cso> [lite] [options]\n"
           "  (nothing)  for the PSP-2000/3000/Go/Street\n"
           "  lite       for the PSP-1000 (its EBOOT, 64 px textures, 64 kbit/s streams)\n"
           "options:\n"
           "  --textures 64|128|256  the models' textures' largest side (default 128; lite 64)\n"
           "  --ui 128|256|512       the fonts', HUD's, menus' and loading screens' (default 256)\n"
           "  --colours auto|16|256  the models' textures' palette: auto (the default) 16 colours\n"
           "                         for each that looks the same with them, else 256\n"
           "  --no-mips              no smaller texture levels (less memory, more shimmer)\n"
           "  --no-model-packing     the models' geometry as PC has it (bigger, the same game)\n"
           "  --audio all|sfx        all the sound (default), or the sound effects with silent\n"
           "                         streams: no radio, about 1.5 GB smaller\n"
           "  --bitrate 64|80|96|128 the streams' MP3s, kbit/s (default 96; lite 64; 80 saves\n"
           "                         about 95 MB, 64 about 190 MB)\n"
           "  --sfx-rate full|half   the sound effects' sample rate: half takes half the game's\n"
           "                         sound memory, a little duller (default full; PSP-1000 half)\n"
           "  --threads N            (default: all the computer's)\n"
           "  --eboot <EBOOT.PBP>    the port's EBOOT that goes in (default: EBOOT.PBP, or\n"
           "                         EBOOT-PSP1000.PBP with lite, next to this program)\n"
           "  --assets <folder>      the port's own files (default: assets next to this program,\n"
           "                         or port/psp/assets in the repository); --assets none\n"
           "  --iso, --cso           a disc image whatever the output's name ends with\n",
           me, me);
}

static std::string Beside(const std::string &me, const char *name)
{
    size_t cut = me.find_last_of("/\\");
    return cut == std::string::npos ? std::string(name) : fs::join(me.substr(0, cut), name);
}

int main(int argc, char *argv[])
{
    if (argc < 3) {
        usage(argv[0]);
        return 1;
    }
    conv::Options opt;
    opt.src = argv[1];
    opt.dst = argv[2];
    bool lite = false;
    for (int i = 3; i < argc; i++)
        if (fs::lower(argv[i]) == "lite")
            lite = true;
    conv::defaultsFor(lite ? conv::PSP_1000 : conv::PSP_2000, opt);
    bool ebootGiven = false, assetsGiven = false;
    for (int i = 3; i < argc; i++) {
        std::string a = fs::lower(argv[i]);
        bool more = i + 1 < argc;
        if (a == "lite") {
        } else if (a == "--textures" && more) {
            opt.worldSize = atoi(argv[++i]);
        } else if (a == "--ui" && more) {
            opt.uiSize = atoi(argv[++i]);
        } else if (a == "--colours" && more) {
            std::string v = fs::lower(argv[++i]);
            opt.lowColours = v == "16";
            opt.sixteenWhenClose = v == "auto";
        } else if (a == "--no-model-packing") {
            opt.packModels = false;
        } else if (a == "--no-mips") {
            opt.mips = false;
        } else if (a == "--audio" && more) {
            std::string v = fs::lower(argv[++i]);
            opt.audio = v == "sfx" ? conv::AUDIO_SFX_ONLY : conv::AUDIO_ALL;
        } else if (a == "--bitrate" && more) {
            opt.bitrate = atoi(argv[++i]);
        } else if (a == "--sfx-rate" && more) {
            opt.sfxHalfRate = std::string(argv[++i]) == "half";
        } else if (a == "--threads" && more) {
            opt.threads = atoi(argv[++i]);
        } else if (a == "--eboot" && more) {
            opt.eboot = argv[++i];
            ebootGiven = true;
        } else if (a == "--assets" && more) {
            opt.assets = argv[++i];
            if (fs::lower(opt.assets) == "none")
                opt.assets.clear();
            assetsGiven = true;
        } else if (a == "--iso") {
            opt.output = conv::OUT_ISO;
        } else if (a == "--cso") {
            opt.output = conv::OUT_CSO;
        } else {
            usage(argv[0]);
            return 1;
        }
    }
    if (opt.output == conv::OUT_FOLDER) {
        if (fs::endsWithNoCase(opt.dst, ".iso"))
            opt.output = conv::OUT_ISO;
        else if (fs::endsWithNoCase(opt.dst, ".cso"))
            opt.output = conv::OUT_CSO;
    }
    if (!ebootGiven) {
        std::string e = Beside(argv[0], lite ? "EBOOT-PSP1000.PBP" : "EBOOT.PBP");
        if (fs::exists(e))
            opt.eboot = e;
        else
            printf("note: no %s next to this program%s\n", lite ? "EBOOT-PSP1000.PBP" : "EBOOT.PBP",
                   opt.output == conv::OUT_FOLDER ? ": copy the port's EBOOT.PBP into the output yourself" : "");
    }
    if (!assetsGiven) {
        std::string a = Beside(argv[0], "assets");
        if (!fs::isDir(a))
            a = Beside(argv[0], "../../assets");  // (built in the repository: port/psp/tools/pspconv/...)
        if (!fs::isDir(a))
            a = Beside(argv[0], "../../../assets");
        opt.assets = fs::isDir(a) ? a : std::string();
    }
    Printer p;
    return conv::run(opt, p) ? 0 : 2;
}
