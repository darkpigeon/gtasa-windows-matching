// Texture dictionaries (.txd) made the PSP's: every PC (D3D9) texture decoded, shrunk to a power of two each side,
// quantised to a palette of 256 or 16 colours, given smaller levels and swizzled the way the GE reads it fastest. The
// PSP port's renderer reads them (port/psp/renderer/rwpsp_raster.cpp, ReadPspTexture). A texture already the PSP's
// is kept.
//
// The PSP's native texture struct (88 bytes, then the palette and the levels):
//   u32 platform 0x00505350 ("PSP\0"), u32 filter and addressing, char name[32], char mask[32],
//   u32 RenderWare raster format, u16 width, u16 height (powers of two), u8 GE pixel format (4: 4-bit palette,
//   5: 8-bit palette), u8 levels, u8 swizzled, u8 has alpha (2: its alpha is only 0 or 255, a cutout: drawn with the
//   alpha test, no blending), u32 palette entries; the palette (RGBA bytes); then for each level u32 size and its data
//   (rows of max(16, width * bits / 8) bytes, the height rounded up to 8 rows, in the GE's 16 byte by 8 row blocks).
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace txdconv {

struct Settings {
    int maxSize = 128;   // the largest side (a power of two)
    int colours = 256;   // 256 or 16
    // 256 colours: a texture whose 16-colour version is this close to its 256-colour one is made 16 colours (half
    // the memory): the RMS difference, per channel, at most this, with at most 2% of its pixels off by more than 24
    // in a channel. 0: never. (On a PSP-1000 conversion of PC's textures, 5 took 85% of them, 51% of the memory)
    float sixteenWhenClose = 0.0f;
    bool mips = true;    // smaller levels (up to 4 in all, down to 16 pixels)
    int iconSize = 128;  // a texture named ...icon (the HUD's weapon icons, in the weapons' dictionaries): at least
                         // this big whatever maxSize is
    std::vector<std::string> keepOnly;  // when not empty, only the textures with these names (no case) are kept
    // 32-bit (the GE's 8888, no palette, no smaller levels): textures the game's own code reads and writes pixel by
    // pixel as PC's 32-bit ones (CJ's clothes, the cars' dirt, the plates' and road signs' letters). trueColourAll
    // for every texture (player.img's), trueColour for those named, each with its largest side (0: PC's size kept)
    bool trueColourAll = false;
    std::vector<std::pair<std::string, int>> trueColour;
    // a texture with only 0 or 255 alpha keeps its shrunk alpha's in-between values (not cut at 128 into a cutout):
    // the fonts' and menus' letters and symbols, whose thin strokes the cut broke up at half size
    bool softShrunkAlpha = false;
    // the game's fonts (fonts.txd's font1 and font2, white with their letters in the alpha): kept up to this size
    // (0: not treated apart) in 16 colours (16 levels of alpha), blended, and drawn with bilinear filtering, PC's
    // nearest being made for its 1:1 size: the PSP draws the letters at 1.5 times a 256 font's texels
    int fontSize = 0;
};

// the textures the game's code edits as 32-bit pixels wherever they are, and their largest side (0: PC's own; the
// letters are found by their place in the picture)
const std::vector<std::pair<std::string, int>> &RuntimeTrueColour();

struct Stats {
    int textures = 0, kept = 0;
    int sixteen = 0;  // of the textures, those made 16 colours by sixteenWhenClose
    int64_t bytesIn = 0, bytesOut = 0;
};

// the dictionary's bytes with every texture converted; false (and why) when it isn't one this can read, out untouched
bool convert(const uint8_t *data, size_t size, const Settings &settings, std::vector<uint8_t> &out, Stats &stats,
             std::string &error);

}  // namespace txdconv
