// Optimisations from reVC-psp's dca3-optimizations branch that are the PSP port's own rather than the renderer's or
// the game's (docs/psp-port.md, "Optimisations"): the permanent textures moved into VRAM, and finding out whether the
// sound effect packs are the converter's ADPCM.
#include "platform.h"
#include "psptune.h"
#include "../renderer/rwpsp.h"

#include <stdio.h>
#include <string.h>

#include "RwStuff/TxdStore.h"

namespace {

int movedTextures, keptTextures;
unsigned int movedBytes;

RwTexture *MoveTexture(RwTexture *texture, void *)
{
    RwRaster *raster = RwTextureGetRaster(texture);
    // (a quarter of the VRAM that was free stays free: the post effects' and shadows' camera textures, made later
    // when the settings change, need it)
    if (raster && rwPspRasterToVram(raster, 192 * 1024)) {
        movedTextures++;
        movedBytes += RWPSPRASTER(raster)->dataSize;
    } else
        keptTextures++;
    return texture;
}

}  // namespace

// (reVC-psp's dca3-optimizations, a56b272) The VRAM holds the frame buffers, the depth buffer and the camera textures
// of the post effects and shadows; the rest of it was never used. The texture dictionaries loaded for the whole game -
// the fonts, the HUD and radar's, the particles' - are moved there once loaded: their main memory goes back to the heap
// (the streaming's), and the GE reads VRAM faster than main memory. One that doesn't fit stays where it is.
void pspTexturesToVram(void)
{
    static bool done;
    if (done || !pspTune.vramTextures)
        return;
    done = true;
    static const char *const names[] = {"fonts", "hud", "particle"};
    unsigned int before = rwPspVramFreeBytes();
    for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        int32 slot = CTxdStore::FindTxdSlot(names[i]);
        if (slot < 0)
            continue;
        RwTexDictionary *txd = CTxdStore::GetTxd(slot);
        if (txd)
            RwTexDictionaryForAllTextures(txd, MoveTexture, NULL);
    }
    pspLog("VRAM: %d textures (%u KB) moved there, %d kept in main memory; VRAM free %u KB -> %u KB\n", movedTextures,
           movedBytes / 1024, keptTextures, before / 1024, rwPspVramFreeBytes() / 1024);
    pspLog("TEX shared: %u of %u textures read so far were copies of loaded ones (%u KB saved)\n", rwPspShareStats[1],
           rwPspShareStats[0], rwPspShareStats[2] / 1024);
}

// The converter writes audio/config/sfxadpcm.dat beside the ADPCM sound packs (port/psp/common/sfxadpcm.h)
bool pspSfxAdpcm(void)
{
    static int state = -1;
    if (state < 0) {
        FILE *f = fopen("AUDIO/CONFIG/SFXADPCM.DAT", "rb");
        if (!f)
            f = fopen("audio/config/sfxadpcm.dat", "rb");
        state = f != NULL;
        if (f)
            fclose(f);
        pspLog("sound effects: %s\n", state ? "4-bit ADPCM packs (the converter's)" : "16-bit PCM packs (PC's)");
    }
    return state != 0;
}
