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
bool loggedOnce;

RwTexture *MoveTexture(RwTexture *texture, void *reservePtr)
{
    RwRaster *raster = RwTextureGetRaster(texture);
    if (!raster)
        return texture;
    RwPspRaster *ext = RWPSPRASTER(raster);
    if (ext->vram)
        return texture;
    unsigned int reserve = *(const unsigned int *)reservePtr;
    if (rwPspRasterToVram(raster, reserve)) {
        movedTextures++;
        movedBytes += ext->dataSize;
    } else
        keptTextures++;
    return texture;
}

}  // namespace

// (reVC-psp's dca3-optimizations, a56b272) The VRAM holds the frame buffers, the depth buffer and the camera textures
// of the post effects and shadows; the rest of it was never used. The texture dictionaries loaded for the whole game -
// the fonts, the HUD and radar's, the particles' and generic's - are moved there once loaded: their main memory goes
// back to the heap (the streaming's), and the GE reads VRAM faster than main memory. One that doesn't fit stays where
// it is.
void pspTexturesToVram(void)
{
    if (!pspTune.vramTextures) {
        if (!loggedOnce) {
            loggedOnce = true;
            pspLog("VRAM: texture migration off (vram_textures 0), VRAM free %u KB\n", rwPspVramFreeBytes() / 1024);
        }
        return;
    }
    static const char *const names[] = {
        "fonts", "hud", "particle", "generic", "ps2btns",
        "padbtns", "fx", "vehicle", "grass_pc",
        "frontend1", "frontend2", "frontend_pc"
    };
    unsigned int reserve = (pspTune.shadows < 2 && !pspTune.heatHaze) ? 64 * 1024 : 192 * 1024;
    unsigned int before = rwPspVramFreeBytes();
    int prevMoved = movedTextures;
    int foundSlots = 0;
    keptTextures = 0;
    for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        int32 slot = CTxdStore::FindTxdSlot(names[i]);
        if (slot < 0)
            continue;
        RwTexDictionary *txd = CTxdStore::GetTxd(slot);
        if (txd) {
            foundSlots++;
            RwTexDictionaryForAllTextures(txd, MoveTexture, &reserve);
        }
    }
    if (movedTextures > prevMoved) {
        // Reclaim the moved textures' main-RAM copies immediately (critical before PED.IFP loads on PSP-1000)
        rwPspSyncAndFlushFrees();
    }
    rwPspVramAutoStream = true;
    if (!loggedOnce || movedTextures > prevMoved) {
        loggedOnce = true;
        pspLog("VRAM: %d textures (+%d this pass, %u KB total) moved there from %d TXDs, %d kept in main memory; "
               "VRAM free %u KB -> %u KB (reserve %u KB)\n",
               movedTextures, movedTextures - prevMoved, movedBytes / 1024, foundSlots, keptTextures, before / 1024,
               rwPspVramFreeBytes() / 1024, reserve / 1024);
        pspLog("TEX shared: %u of %u textures read so far were copies of loaded ones (%u KB saved)\n",
               rwPspShareStats[1], rwPspShareStats[0], rwPspShareStats[2] / 1024);
    }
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
