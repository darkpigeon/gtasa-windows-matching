// The rasters on the GE (after reVC-psp's vendor/librw/src/psp/psp.cpp): textures in RAM in the GE's own formats (4- and
// 8-bit palettes, 16-bit colour, swizzled), camera textures in VRAM, the frame buffer as the camera raster. Locks give
// the game D3D9's pixel layout (B, G, R, A for 32 bits, R in the top bits for 16), as PC's code writes it, and an
// unlock that wrote puts the pixels back in the GE's.
//
// The native textures are the converter's (port/psp/tools/pspconv_sa.py, the "PSP" platform):
//   the struct chunk: RwUInt32 platform ("PSP\0"), RwUInt32 filter and addressing, char name[32], char mask[32],
//   RwUInt32 RenderWare raster format, RwUInt16 width, RwUInt16 height (the texture's, powers of two),
//   RwUInt8 GE pixel format, RwUInt8 levels, RwUInt8 swizzled, RwUInt8 has alpha, RwUInt32 palette entries (0, 16,
//   256), the palette (RGBA bytes), then for each level RwUInt32 size and the level's data as the GE reads it (its
//   buffer width the level's width, at least 16 bytes).
// PC's own (D3D9's) are read too, for files the converter hasn't been run on: decoded (DXT1/3/5 too), made at most
// rwPspMaxRuntimeTexture pixels a side, and kept as swizzled 16-bit colour. That costs time at every load and more
// memory than the converter's palettes: the converted data is what the PSP should be given.
#include "rwpsp.h"
#include "../platform/streamarena.h"
#include "../platform/psptune.h"

#include <rwcore.h>

#include <pspge.h>
#include <pspgu.h>
#include <pspkernel.h>

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

RwInt32 rwPspRasterOffset = -1;
#ifdef GTASA_PSP_LITE
int rwPspMaxRuntimeTexture = 64;
#else
int rwPspMaxRuntimeTexture = 128;
#endif

#define RWPSP_RASTER_PLUGIN_ID 0x0050535aU

// ---- memory ----

void rwPspFree16(void *p) { free(p); }

namespace {

// VRAM after the frame buffers: a first-fit list of blocks (camera textures, a handful)
const unsigned int VRAM_SIZE = 2 * 1024 * 1024;
const unsigned int VRAM_START = 3 * RWPSP_BUFFER_WIDTH * RWPSP_SCREEN_HEIGHT * 2;
struct VramBlock
{
    unsigned int start, size;
    bool used;
};
const int MAX_VRAM_BLOCKS = 768;
VramBlock vramBlocks[MAX_VRAM_BLOCKS];
int numVramBlocks;

void VramInit()
{
    if (numVramBlocks)
        return;
    vramBlocks[0].start = VRAM_START;
    vramBlocks[0].size = VRAM_SIZE - VRAM_START;
    vramBlocks[0].used = false;
    numVramBlocks = 1;
}

}  // namespace

unsigned int rwPspVramMinFree = ~0u;  // the least VRAM left after an allocation (the log's)
bool rwPspVramAutoStream = false;     // enabled after permanent TXDs claim VRAM first
extern "C" { RwUInt32 rwPspVramStreamBytes = 0; }

void *rwPspVramAlloc(unsigned int size)
{
    VramInit();
    size = (size + 15) & ~15u;
    for (int i = 0; i < numVramBlocks; i++) {
        VramBlock &b = vramBlocks[i];
        if (b.used || b.size < size)
            continue;
        if (b.size > size && numVramBlocks < MAX_VRAM_BLOCKS) {
            memmove(&vramBlocks[i + 2], &vramBlocks[i + 1], (numVramBlocks - i - 1) * sizeof(VramBlock));
            vramBlocks[i + 1].start = b.start + size;
            vramBlocks[i + 1].size = b.size - size;
            vramBlocks[i + 1].used = false;
            numVramBlocks++;
            b.size = size;
        }
        b.used = true;
        unsigned int left = rwPspVramFreeBytes();
        if (left < rwPspVramMinFree)
            rwPspVramMinFree = left;
        return (void *)((uintptr_t)sceGeEdramGetAddr() + b.start);
    }
    return NULL;
}

void rwPspVramFree(void *p)
{
    unsigned int start = (unsigned int)((uintptr_t)p - (uintptr_t)sceGeEdramGetAddr());
    for (int i = 0; i < numVramBlocks; i++) {
        if (vramBlocks[i].start != start)
            continue;
        vramBlocks[i].used = false;
        // join it with free neighbours
        if (i + 1 < numVramBlocks && !vramBlocks[i + 1].used) {
            vramBlocks[i].size += vramBlocks[i + 1].size;
            memmove(&vramBlocks[i + 1], &vramBlocks[i + 2], (numVramBlocks - i - 2) * sizeof(VramBlock));
            numVramBlocks--;
        }
        if (i > 0 && !vramBlocks[i - 1].used) {
            vramBlocks[i - 1].size += vramBlocks[i].size;
            memmove(&vramBlocks[i], &vramBlocks[i + 1], (numVramBlocks - i - 1) * sizeof(VramBlock));
            numVramBlocks--;
        }
        return;
    }
}

unsigned int rwPspVramFreeBytes()
{
    VramInit();
    unsigned int total = 0;
    for (int i = 0; i < numVramBlocks; i++)
        if (!vramBlocks[i].used)
            total += vramBlocks[i].size;
    return total;
}

namespace {

// ---- formats ----

unsigned int BitsPerPixel(int psm)
{
    switch (psm) {
    case RWPSP_PSM_T4: return 4;
    case RWPSP_PSM_T8: return 8;
    case RWPSP_PSM_8888: return 32;
    default: return 16;
    }
}

unsigned int Pow2(unsigned int x)
{
    unsigned int p = 1;
    while (p < x)
        p <<= 1;
    return p;
}

// the GE's swizzle: 16 bytes by 8 rows blocks, in rows of blocks
void Swizzle(uint8_t *out, const uint8_t *in, unsigned int widthBytes, unsigned int height)
{
    unsigned int rowBlocks = widthBytes / 16;
    for (unsigned int by = 0; by < height / 8; by++)
        for (unsigned int bx = 0; bx < rowBlocks; bx++) {
            uint8_t *block = out + (by * rowBlocks + bx) * 128;
            for (unsigned int y = 0; y < 8; y++)
                memcpy(block + y * 16, in + (by * 8 + y) * widthBytes + bx * 16, 16);
        }
}

void Unswizzle(uint8_t *out, const uint8_t *in, unsigned int widthBytes, unsigned int height)
{
    unsigned int rowBlocks = widthBytes / 16;
    for (unsigned int by = 0; by < height / 8; by++)
        for (unsigned int bx = 0; bx < rowBlocks; bx++) {
            const uint8_t *block = in + (by * rowBlocks + bx) * 128;
            for (unsigned int y = 0; y < 8; y++)
                memcpy(out + (by * 8 + y) * widthBytes + bx * 16, block + y * 16, 16);
        }
}

// a level's buffer: its width in bytes (at least 16, the GE's), its rows (at least 8 when swizzled)
unsigned int LevelBufferBytes(int psm, unsigned int width)
{
    unsigned int bytes = width * BitsPerPixel(psm) / 8;
    return bytes < 16 ? 16 : (bytes + 15) & ~15u;
}

// sets up the levels of a texture raster of width x height (powers of two) in the format, with its memory
bool AllocateLevels(RwPspRaster *ext, int psm, unsigned int width, unsigned int height, int numLevels, bool swizzle)
{
    ext->psm = psm;
    ext->numLevels = 0;
    ext->swizzled = swizzle;
    unsigned int offset = 0;
    for (int i = 0; i < numLevels && i < RWPSP_MAXLEVELS; i++) {
        unsigned int w = width >> i, h = height >> i;
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        unsigned int bytes = LevelBufferBytes(psm, w);
        unsigned int rows = (h + 7) & ~7u;
        ext->levelWidth[i] = w;
        ext->levelHeight[i] = h;
        ext->levelBufWidth[i] = bytes * 8 / BitsPerPixel(psm);
        ext->levelOffset[i] = offset;
        offset += bytes * rows;
        ext->numLevels++;
        if (w == 1 && h == 1)
            break;
    }
    ext->dataSize = offset;
    ext->data = (uint8_t *)rwPspMalloc16(offset);
    if (!ext->data)
        return false;
    memset(ext->data, 0, offset);
    ext->ownsData = 1;
    if (psm == RWPSP_PSM_T4 || psm == RWPSP_PSM_T8) {
        int entries = psm == RWPSP_PSM_T4 ? 16 : 256;
        ext->palette = (uint32_t *)rwPspMalloc16(entries * 4);
        if (!ext->palette)
            return false;
        memset(ext->palette, 0xff, entries * 4);
    }
    return true;
}

void ShareRelease(RwPspRaster *ext);

void FreeLevels(RwPspRaster *ext)
{
    if (ext->share) {
        // shared levels: freed with the last raster that uses them
        ShareRelease(ext);
        ext->data = NULL;
        ext->palette = NULL;
    }
    // the GE may still be drawing with them: freed once its frame is done
    if (ext->ownsData && ext->data) {
        if (ext->vram)
            rwPspDeferVramFree(ext->data);
        else
            rwPspDeferFree(ext->data);
    }
    if (ext->palette)
        rwPspDeferFree(ext->palette);
    if (ext->lockBuffer)
        free(ext->lockBuffer);
    ext->data = NULL;
    ext->palette = NULL;
    ext->lockBuffer = NULL;
}

int PsmFromRwFormat(RwInt32 format, int *depth)
{
    switch (format & (rwRASTERFORMATPIXELFORMATMASK | rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)) {
    case rwRASTERFORMAT565: *depth = 16; return RWPSP_PSM_5650;
    case rwRASTERFORMAT1555: *depth = 16; return RWPSP_PSM_5551;
    case rwRASTERFORMAT4444: *depth = 16; return RWPSP_PSM_4444;
    default: break;
    }
    if (format & rwRASTERFORMATPAL8) { *depth = 8; return RWPSP_PSM_T8; }
    if (format & rwRASTERFORMATPAL4) { *depth = 4; return RWPSP_PSM_T4; }
    *depth = 32;
    return RWPSP_PSM_8888;
}

// D3D9's 16-bit layouts have red in the top bits, the GE's in the bottom: the same bits with red and blue swapped
inline uint16_t Swap565(uint16_t p) { return (p >> 11) | (p & 0x07e0) | (p << 11); }
inline uint16_t Swap1555(uint16_t p) { return ((p >> 10) & 0x1f) | (p & 0x83e0) | ((p & 0x1f) << 10); }
inline uint16_t Swap4444(uint16_t p) { return ((p >> 8) & 0xf) | (p & 0xf0f0) | ((p & 0xf) << 8); }
inline uint32_t Swap8888(uint32_t p) { return (p & 0xff00ff00u) | ((p >> 16) & 0xff) | ((p & 0xff) << 16); }

// a row of pixels between D3D9's layout and the GE's (each way is the same swap)
void SwapRow(int psm, uint8_t *row, unsigned int width)
{
    switch (psm) {
    case RWPSP_PSM_5650:
        for (unsigned int i = 0; i < width; i++) ((uint16_t *)row)[i] = Swap565(((uint16_t *)row)[i]);
        break;
    case RWPSP_PSM_5551:
        for (unsigned int i = 0; i < width; i++) ((uint16_t *)row)[i] = Swap1555(((uint16_t *)row)[i]);
        break;
    case RWPSP_PSM_4444:
        for (unsigned int i = 0; i < width; i++) ((uint16_t *)row)[i] = Swap4444(((uint16_t *)row)[i]);
        break;
    case RWPSP_PSM_8888:
        for (unsigned int i = 0; i < width; i++) ((uint32_t *)row)[i] = Swap8888(((uint32_t *)row)[i]);
        break;
    default:
        break;
    }
}

// ---- pixels in RGBA (bytes), for images and PC's textures ----

uint16_t To4444(const uint8_t *c) { return (c[0] >> 4) | (c[1] >> 4) << 4 | (c[2] >> 4) << 8 | (c[3] >> 4) << 12; }
uint16_t To5650(const uint8_t *c) { return (c[0] >> 3) | (c[1] >> 2) << 5 | (c[2] >> 3) << 11; }
uint16_t To5551(const uint8_t *c) { return (c[0] >> 3) | (c[1] >> 3) << 5 | (c[2] >> 3) << 10 | (c[3] >= 128) << 15; }

void FromGe(int psm, const uint8_t *src, unsigned int i, const uint32_t *palette, uint8_t *c)
{
    switch (psm) {
    case RWPSP_PSM_8888:
        memcpy(c, src + i * 4, 4);
        break;
    case RWPSP_PSM_5650: {
        uint16_t p = ((const uint16_t *)src)[i];
        c[0] = (p & 0x1f) << 3; c[1] = ((p >> 5) & 0x3f) << 2; c[2] = (p >> 11) << 3; c[3] = 255;
        break;
    }
    case RWPSP_PSM_5551: {
        uint16_t p = ((const uint16_t *)src)[i];
        c[0] = (p & 0x1f) << 3; c[1] = ((p >> 5) & 0x1f) << 3; c[2] = ((p >> 10) & 0x1f) << 3; c[3] = p & 0x8000 ? 255 : 0;
        break;
    }
    case RWPSP_PSM_4444: {
        uint16_t p = ((const uint16_t *)src)[i];
        c[0] = (p & 0xf) * 17; c[1] = ((p >> 4) & 0xf) * 17; c[2] = ((p >> 8) & 0xf) * 17; c[3] = (p >> 12) * 17;
        break;
    }
    case RWPSP_PSM_T8:
        memcpy(c, &palette[src[i]], 4);
        break;
    case RWPSP_PSM_T4:
        memcpy(c, &palette[(src[i / 2] >> ((i & 1) * 4)) & 0xf], 4);
        break;
    }
}

// a level's pixels unswizzled into rows of its buffer width
uint8_t *LevelRows(RwPspRaster *ext, int level, unsigned int *rowBytes)
{
    unsigned int bytes = LevelBufferBytes(ext->psm, ext->levelWidth[level]);
    unsigned int rows = (ext->levelHeight[level] + 7) & ~7u;
    *rowBytes = bytes;
    uint8_t *src = ext->data + ext->levelOffset[level];
    if (!ext->swizzled)
        return src;
    uint8_t *out = (uint8_t *)malloc(bytes * rows);
    if (out)
        Unswizzle(out, src, bytes, rows);
    return out;
}

// RGBA bytes (width x height) into a level of a 16- or 32-bit raster
void StoreRgba(RwPspRaster *ext, int level, const uint8_t *rgba, unsigned int width, unsigned int height)
{
    unsigned int bytes = LevelBufferBytes(ext->psm, ext->levelWidth[level]);
    unsigned int rows = (ext->levelHeight[level] + 7) & ~7u;
    uint8_t *linear = (uint8_t *)calloc(bytes, rows);
    if (!linear)
        return;
    for (unsigned int y = 0; y < height && y < ext->levelHeight[level]; y++)
        for (unsigned int x = 0; x < width && x < ext->levelWidth[level]; x++) {
            const uint8_t *c = rgba + (y * width + x) * 4;
            uint8_t *d = linear + y * bytes;
            switch (ext->psm) {
            case RWPSP_PSM_8888: memcpy(d + x * 4, c, 4); break;
            case RWPSP_PSM_4444: ((uint16_t *)d)[x] = To4444(c); break;
            case RWPSP_PSM_5551: ((uint16_t *)d)[x] = To5551(c); break;
            default: ((uint16_t *)d)[x] = To5650(c); break;
            }
        }
    uint8_t *dst = ext->data + ext->levelOffset[level];
    if (ext->swizzled)
        Swizzle(dst, linear, bytes, rows);
    else
        memcpy(dst, linear, bytes * rows);
    free(linear);
    sceKernelDcacheWritebackRange(dst, bytes * rows);
}

// halves an RGBA image (box filter)
uint8_t *Halve(const uint8_t *src, unsigned int width, unsigned int height)
{
    unsigned int w = width > 1 ? width / 2 : 1, h = height > 1 ? height / 2 : 1;
    uint8_t *out = (uint8_t *)malloc(w * h * 4);
    if (!out)
        return NULL;
    for (unsigned int y = 0; y < h; y++)
        for (unsigned int x = 0; x < w; x++)
            for (int k = 0; k < 4; k++) {
                unsigned int x0 = x * 2 < width ? x * 2 : width - 1, x1 = x0 + 1 < width ? x0 + 1 : x0;
                unsigned int y0 = y * 2 < height ? y * 2 : height - 1, y1 = y0 + 1 < height ? y0 + 1 : y0;
                out[(y * w + x) * 4 + k] = (src[(y0 * width + x0) * 4 + k] + src[(y0 * width + x1) * 4 + k] +
                                            src[(y1 * width + x0) * 4 + k] + src[(y1 * width + x1) * 4 + k] + 2) / 4;
            }
    return out;
}

// ---- DXT, for PC's compressed textures ----

void Colour565(uint16_t c, uint8_t *out)
{
    out[0] = (c >> 11) << 3 | (c >> 13);
    out[1] = ((c >> 5) & 0x3f) << 2 | ((c >> 9) & 3);
    out[2] = (c & 0x1f) << 3 | ((c >> 2) & 7);
    out[3] = 255;
}

void DecodeDxtColour(const uint8_t *block, uint8_t colours[4][4], bool dxt1)
{
    uint16_t c0 = block[0] | block[1] << 8, c1 = block[2] | block[3] << 8;
    Colour565(c0, colours[0]);
    Colour565(c1, colours[1]);
    if (c0 > c1 || !dxt1) {
        for (int k = 0; k < 3; k++) {
            colours[2][k] = (2 * colours[0][k] + colours[1][k]) / 3;
            colours[3][k] = (colours[0][k] + 2 * colours[1][k]) / 3;
        }
        colours[2][3] = colours[3][3] = 255;
    } else {
        for (int k = 0; k < 3; k++) {
            colours[2][k] = (colours[0][k] + colours[1][k]) / 2;
            colours[3][k] = 0;
        }
        colours[2][3] = 255;
        colours[3][3] = 0;
    }
}

// DXT1, DXT3 or DXT5 to RGBA bytes
void DecodeDxt(const uint8_t *src, uint8_t *rgba, unsigned int width, unsigned int height, int kind)
{
    unsigned int blockBytes = kind == 1 ? 8 : 16;
    for (unsigned int by = 0; by < (height + 3) / 4; by++)
        for (unsigned int bx = 0; bx < (width + 3) / 4; bx++) {
            const uint8_t *block = src + (by * ((width + 3) / 4) + bx) * blockBytes;
            const uint8_t *colourBlock = kind == 1 ? block : block + 8;
            uint8_t colours[4][4];
            DecodeDxtColour(colourBlock, colours, kind == 1);
            uint8_t alphas[8];
            if (kind == 5) {
                alphas[0] = block[0];
                alphas[1] = block[1];
                if (alphas[0] > alphas[1])
                    for (int k = 1; k < 7; k++) alphas[k + 1] = ((7 - k) * alphas[0] + k * alphas[1]) / 7;
                else {
                    for (int k = 1; k < 5; k++) alphas[k + 1] = ((5 - k) * alphas[0] + k * alphas[1]) / 5;
                    alphas[6] = 0;
                    alphas[7] = 255;
                }
            }
            uint32_t indices = colourBlock[4] | colourBlock[5] << 8 | colourBlock[6] << 16 | (uint32_t)colourBlock[7] << 24;
            uint64_t alphaBits = 0;
            if (kind == 5)
                for (int k = 0; k < 6; k++) alphaBits |= (uint64_t)block[2 + k] << (8 * k);
            for (unsigned int py = 0; py < 4; py++)
                for (unsigned int px = 0; px < 4; px++) {
                    unsigned int x = bx * 4 + px, y = by * 4 + py;
                    unsigned int i = py * 4 + px;
                    if (x >= width || y >= height)
                        continue;
                    uint8_t *d = rgba + (y * width + x) * 4;
                    memcpy(d, colours[(indices >> (i * 2)) & 3], 4);
                    if (kind == 3)
                        d[3] = ((block[i / 2] >> ((i & 1) * 4)) & 0xf) * 17;
                    else if (kind == 5)
                        d[3] = alphas[(alphaBits >> (i * 3)) & 7];
                }
        }
}

// ---- identical textures shared between TXDs (from dca3 by way of reVC-psp's dca3-optimizations, 7e5c04b) ----
//
// Every texture read from a TXD in the PSP's format is hashed (its layout, palette and levels); when an identical one is
// loaded already (compared byte for byte), the new raster uses that one's levels and its own copy is freed at once.
// The rasters sharing them are counted, and the last one frees them. Anything that writes into a raster (a write lock,
// a palette lock, an image set into it) gets its own copy first (Unshare). SA's TXDs repeat many textures (the same
// road, wall and vegetation textures in neighbouring areas' dictionaries). texture_sharing 0 turns it off.

}  // namespace

struct RwPspSharedTexture
{
    uint32_t hash;
    uint8_t *data;
    uint32_t *palette;
    unsigned int dataSize, paletteBytes;
    uint8_t psm, numLevels, swizzled;
    uint16_t width, height;
    int refs;
    RwPspSharedTexture *next;
    RwPspRaster *users;  // the rasters sharing them (shareNext)
    RwPspRaster *owner;  // the one whose TXD's load made them, in the streaming's area with that TXD's pieces
};

unsigned int rwPspShareStats[3];
unsigned int rwPspShareRehomed;  // shared textures moved out of a gone TXD's pieces (ShareRehome)

namespace {

RwPspSharedTexture *shareTable[256];

uint32_t HashBytes(uint32_t h, const uint8_t *p, unsigned int n)
{
    // FNV-1a a word at a time (the levels are 16-byte aligned, sizes multiples of 16)
    const uint32_t *w = (const uint32_t *)p;
    unsigned int words = n / 4;
    for (unsigned int i = 0; i < words; i++)
        h = (h ^ w[i]) * 16777619u;
    for (unsigned int i = words * 4; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

unsigned int PaletteBytes(const RwPspRaster *ext)
{
    return ext->palette ? (ext->psm == RWPSP_PSM_T4 ? 16 : 256) * 4 : 0;
}

// a texture just read: shares an identical one's levels, or is made the one others can share
void ShareTexture(RwPspRaster *ext)
{
    if (!pspTune.shareTextures || !ext->data || ext->vram || ext->share || !ext->ownsData)
        return;
    rwPspShareStats[0]++;
    unsigned int paletteBytes = PaletteBytes(ext);
    uint32_t h = 2166136261u;
    uint32_t layout[4] = {ext->psm | (uint32_t)ext->numLevels << 8 | (uint32_t)ext->swizzled << 16, ext->levelWidth[0],
                          ext->levelHeight[0], ext->dataSize};
    h = HashBytes(h, (const uint8_t *)layout, sizeof(layout));
    if (paletteBytes)
        h = HashBytes(h, (const uint8_t *)ext->palette, paletteBytes);
    h = HashBytes(h, ext->data, ext->dataSize);
    RwPspSharedTexture **bucket = &shareTable[h & 255];
    for (RwPspSharedTexture *e = *bucket; e; e = e->next) {
        if (e->hash != h || e->dataSize != ext->dataSize || e->psm != ext->psm || e->numLevels != ext->numLevels ||
            e->swizzled != ext->swizzled || e->width != ext->levelWidth[0] || e->height != ext->levelHeight[0] ||
            e->paletteBytes != paletteBytes)
            continue;
        if (memcmp(e->data, ext->data, ext->dataSize) != 0 ||
            (paletteBytes && memcmp(e->palette, ext->palette, paletteBytes) != 0))
            continue;
        // the same: this raster's copy was never given to the GE, so it goes now
        rwPspFree16(ext->data);
        if (ext->palette)
            rwPspFree16(ext->palette);
        ext->data = e->data;
        ext->palette = e->palette;
        ext->ownsData = 0;
        ext->share = e;
        ext->shareNext = e->users;
        e->users = ext;
        e->refs++;
        rwPspShareStats[1]++;
        rwPspShareStats[2] += ext->dataSize + paletteBytes;
        return;
    }
    RwPspSharedTexture *e = (RwPspSharedTexture *)malloc(sizeof(RwPspSharedTexture));
    if (!e)
        return;
    e->hash = h;
    e->data = ext->data;
    e->palette = ext->palette;
    e->dataSize = ext->dataSize;
    e->paletteBytes = paletteBytes;
    e->psm = ext->psm;
    e->numLevels = ext->numLevels;
    e->swizzled = ext->swizzled;
    e->width = ext->levelWidth[0];
    e->height = ext->levelHeight[0];
    e->refs = 1;
    e->next = *bucket;
    *bucket = e;
    e->users = ext;
    e->owner = ext;
    ext->shareNext = NULL;
    ext->ownsData = 0;
    ext->share = e;
}

void ShareRemoveUser(RwPspSharedTexture *e, RwPspRaster *ext)
{
    for (RwPspRaster **p = &e->users; *p; p = &(*p)->shareNext)
        if (*p == ext) {
            *p = ext->shareNext;
            break;
        }
    ext->shareNext = NULL;
    if (e->owner == ext)
        e->owner = NULL;
}

// The TXD whose load made a shared texture's levels has gone, and other TXDs use them still. They stayed where that
// load put them, among its other pieces, alone once those were freed: a PSP-1000's log (no extra memory) had 700-750 KB
// of blocks of TXDs long gone, 300-400 of them alone between free pieces, the area 2.3 MB free with nothing of 64 KB.
// They're copied to a block of their own, the area's highest that fits (where its small pieces gather), and the old
// one freed once the GE is done with it; every raster sharing them, the device's texture cache and the baked lists
// told. No room: they stay
void ShareRehomeHere(RwPspSharedTexture *e);

void ShareRehome(RwPspSharedTexture *e)
{
    // no load's, even when the TXD went to make room for one (or the load's pieces would hold them next)
    bool inLoad = pspArenaDepth > 0;
    if (inLoad)
        pspArenaEnterOwner(-1);
    ShareRehomeHere(e);
    if (inLoad)
        pspArenaLeave();
}

void ShareRehomeHere(RwPspSharedTexture *e)
{
    uint8_t *data = (uint8_t *)pspArenaAlloc(e->dataSize, 16);
    uint32_t *palette = NULL;
    if (data && e->paletteBytes) {
        palette = (uint32_t *)pspArenaAlloc(e->paletteBytes, 16);
        if (!palette) {
            pspArenaFree(data);
            data = NULL;
        }
    }
    if (!data)
        return;
    memcpy(data, e->data, e->dataSize);
    sceKernelDcacheWritebackRange(data, e->dataSize);
    if (palette) {
        memcpy(palette, e->palette, e->paletteBytes);
        sceKernelDcacheWritebackRange(palette, e->paletteBytes);
    }
    rwPspDeferFree(e->data);
    if (e->palette)
        rwPspDeferFree(e->palette);
    e->data = data;
    e->palette = palette;
    // the entry too: it was made in the same load (a pin of its own among the gone TXD's pieces)
    RwPspSharedTexture *moved = (RwPspSharedTexture *)pspArenaAlloc(sizeof(RwPspSharedTexture), 4);
    if (moved) {
        *moved = *e;
        for (RwPspSharedTexture **p = &shareTable[e->hash & 255]; *p; p = &(*p)->next)
            if (*p == e) {
                *p = moved;
                break;
            }
        free(e);
        e = moved;
    }
    for (RwPspRaster *u = e->users; u; u = u->shareNext) {
        u->share = e;
        u->data = data;
        u->palette = palette;
        rwPspForgetRaster((RwRaster *)((RwUInt8 *)u - rwPspRasterOffset));
    }
    rwPspBakeInvalidate();
    rwPspShareRehomed++;
}

void ShareUnlink(RwPspSharedTexture *e)
{
    for (RwPspSharedTexture **p = &shareTable[e->hash & 255]; *p; p = &(*p)->next)
        if (*p == e) {
            *p = e->next;
            return;
        }
}

void ShareRelease(RwPspRaster *ext)
{
    RwPspSharedTexture *e = ext->share;
    bool wasOwner = e->owner == ext;
    ShareRemoveUser(e, ext);
    ext->share = NULL;
    if (--e->refs > 0) {
        if (wasOwner)
            ShareRehome(e);
        return;
    }
    ShareUnlink(e);
    rwPspDeferFree(e->data);
    if (e->palette)
        rwPspDeferFree(e->palette);
    free(e);
}

// before a write into a raster's levels or palette: a copy of its own
bool Unshare(RwRaster *raster, RwPspRaster *ext)
{
    RwPspSharedTexture *e = ext->share;
    if (!e)
        return true;
    if (e->refs == 1) {
        // the only one: it keeps the memory, which no other texture may match from now on
        ShareUnlink(e);
        free(e);
        ext->share = NULL;
        ext->shareNext = NULL;
        ext->ownsData = 1;
        return true;
    }
    uint8_t *data = (uint8_t *)rwPspMalloc16(ext->dataSize);
    uint32_t *palette = e->paletteBytes ? (uint32_t *)rwPspMalloc16(e->paletteBytes) : NULL;
    if (!data || (e->paletteBytes && !palette)) {
        rwPspFree16(data);
        rwPspFree16(palette);
        return false;
    }
    memcpy(data, e->data, ext->dataSize);
    if (palette)
        memcpy(palette, e->palette, e->paletteBytes);
    sceKernelDcacheWritebackRange(data, ext->dataSize);
    if (palette)
        sceKernelDcacheWritebackRange(palette, e->paletteBytes);
    e->refs--;
    ShareRemoveUser(e, ext);
    ext->share = NULL;
    ext->data = data;
    ext->palette = palette;
    ext->ownsData = 1;
    rwPspForgetRaster(raster);  // (the device's texture cache had the shared address)
    rwPspBakeInvalidate();
    return true;
}

// alpha only 0 or 255, and some 0: the texture can be drawn as a cutout (alpha test, no blending)
bool PaletteIsCutout(const uint32_t *palette, int entries)
{
    bool any = false;
    for (int i = 0; i < entries; i++) {
        unsigned int a = palette[i] >> 24;
        if (a != 0 && a != 255)
            return false;
        any |= a == 0;
    }
    return any;
}

bool RgbaIsCutout(const uint8_t *rgba, unsigned int count)
{
    bool any = false;
    for (unsigned int i = 0; i < count; i++) {
        unsigned int a = rgba[i * 4 + 3];
        if (a > 8 && a < 247)
            return false;
        any |= a <= 8;
    }
    return any;
}

// ---- the texture coordinates' scale and offset ----

float rasterScale[2] = {1.0f, 1.0f};
float uvTransform[4] = {1.0f, 1.0f, 0.0f, 0.0f};
float sentTexScale[2] = {1.0f, 1.0f};
float sentTexOffset[2] = {0.0f, 0.0f};
bool texScaleValid;

void EmitTexScale()
{
    float su = rasterScale[0] * uvTransform[0], sv = rasterScale[1] * uvTransform[1];
    float ou = rasterScale[0] * uvTransform[2], ov = rasterScale[1] * uvTransform[3];
    if (!texScaleValid || sentTexScale[0] != su || sentTexScale[1] != sv) {
        sceGuTexScale(su, sv);
        sentTexScale[0] = su;
        sentTexScale[1] = sv;
    }
    if (!texScaleValid || sentTexOffset[0] != ou || sentTexOffset[1] != ov) {
        sceGuTexOffset(ou, ov);
        sentTexOffset[0] = ou;
        sentTexOffset[1] = ov;
    }
    texScaleValid = true;
}

}  // namespace

void rwPspResetTexScaleCache()
{
    sentTexScale[0] = sentTexScale[1] = 1.0f;
    sentTexOffset[0] = sentTexOffset[1] = 0.0f;
    texScaleValid = true;
    if (rasterScale[0] * uvTransform[0] != 1.0f || rasterScale[1] * uvTransform[1] != 1.0f ||
        rasterScale[0] * uvTransform[2] != 0.0f || rasterScale[1] * uvTransform[3] != 0.0f) {
        texScaleValid = false;
        EmitTexScale();
    }
}

void rwPspInvalidateTexScaleCache() { texScaleValid = false; }

// ---- the raster plugin ----

// RwRasterCreate calls the device's create (rwPspRasterCreate, which sets the extension up) before the plugins'
// constructors, as D3D9's RenderWare does: this one mustn't touch what the create made (it had wiped it: every raster
// lost its pixels, and the first lock, CPostEffects::Initialise's, gave NULL)
static void *RasterCtor(void *object, RwInt32, RwInt32)
{
    return object;
}

static void *RasterDtor(void *object, RwInt32 offset, RwInt32)
{
    FreeLevels((RwPspRaster *)((uint8_t *)object + offset));
    return object;
}

bool rwPspRasterPluginAttach()
{
    rwPspRasterOffset = RwRasterRegisterPlugin(sizeof(RwPspRaster), RWPSP_RASTER_PLUGIN_ID, RasterCtor, RasterDtor, NULL);
    return rwPspRasterOffset >= 0;
}

RwBool rwPspRasterCreate(void *, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwPspRaster *ext = RWPSPRASTER(raster);
    memset(ext, 0, sizeof(RwPspRaster));  // (the free list's memory: the last raster's)
    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFormat = (RwUInt8)((flags & rwRASTERFORMATMASK) >> 8);
    raster->cFlags = (RwUInt8)(flags & ~(rwRASTERTYPEMASK | rwRASTERFORMATMASK));
    raster->cpPixels = NULL;
    raster->palette = NULL;

    switch (raster->cType) {
    case rwRASTERTYPECAMERA:
    case rwRASTERTYPEZBUFFER:
        // the frame buffer and the depth buffer, in VRAM from the start
        if (raster->width == 0 || raster->height == 0) {
            raster->width = RWPSP_SCREEN_WIDTH;
            raster->height = RWPSP_SCREEN_HEIGHT;
        }
        raster->depth = raster->cType == rwRASTERTYPECAMERA ? 16 : 16;
        raster->cFormat = (RwUInt8)(rwRASTERFORMAT565 >> 8);
        raster->stride = 0;
        ext->psm = RWPSP_PSM_5650;
        ext->vram = 1;
        ext->levelWidth[0] = raster->width;
        ext->levelHeight[0] = raster->height;
        ext->levelBufWidth[0] = RWPSP_BUFFER_WIDTH;
        ext->numLevels = 1;
        return TRUE;

    case rwRASTERTYPECAMERATEXTURE: {
        // a render target in VRAM, 16-bit colour as the frame buffer (its copies are made with the GE's block copy)
        unsigned int width = Pow2(raster->width), height = Pow2(raster->height);
        if (width > 512 || height > 512)
            return FALSE;
        unsigned int bufWidth = width < 64 ? 64 : width;
        unsigned int size = bufWidth * height * 2;
        ext->data = (uint8_t *)rwPspVramAlloc(size);
        if (!ext->data) {
            // (once a 10 seconds: something may ask every frame)
            static unsigned lastLogged;
            unsigned now = sceKernelGetSystemTimeLow();
            if (!lastLogged || now - lastLogged > 10000000u) {
                lastLogged = now;
                pspLog("rwpsp: no VRAM for a %dx%d camera texture (%u KB left)\n", raster->width, raster->height,
                       rwPspVramFreeBytes() / 1024);
            }
            return FALSE;
        }
        pspLog("rwpsp: a %dx%d camera texture (%u KB of VRAM), %u KB left\n", raster->width, raster->height,
               size / 1024, rwPspVramFreeBytes() / 1024);
        ext->vram = 1;
        ext->ownsData = 1;
        ext->psm = RWPSP_PSM_5650;
        ext->numLevels = 1;
        ext->levelWidth[0] = width;
        ext->levelHeight[0] = height;
        ext->levelBufWidth[0] = bufWidth;
        ext->dataSize = size;
        raster->depth = 16;
        raster->cFormat = (RwUInt8)(rwRASTERFORMAT565 >> 8);
        raster->stride = raster->width * 4;
        return TRUE;
    }

    default: {
        if ((flags & rwRASTERDONTALLOCATE) || raster->width == 0 || raster->height == 0) {
            raster->stride = 0;
            return TRUE;
        }
        int depth;
        int psm = PsmFromRwFormat(flags & rwRASTERFORMATMASK, &depth);
        if (!(flags & (rwRASTERFORMATPIXELFORMATMASK | rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))) {
            // no format asked for: the raster's depth decides
            if (raster->depth == 8) { psm = RWPSP_PSM_T8; depth = 8; raster->cFormat |= rwRASTERFORMATPAL8 >> 8; }
            else if (raster->depth == 4) { psm = RWPSP_PSM_T4; depth = 4; raster->cFormat |= rwRASTERFORMATPAL4 >> 8; }
            else if (raster->depth == 16) { psm = RWPSP_PSM_4444; depth = 16; raster->cFormat |= rwRASTERFORMAT4444 >> 8; }
            else { psm = RWPSP_PSM_8888; depth = 32; raster->cFormat |= rwRASTERFORMAT8888 >> 8; }
        }
        raster->depth = depth;
        unsigned int width = Pow2(raster->width), height = Pow2(raster->height);
        int levels = (flags & rwRASTERFORMATMIPMAP) ? RWPSP_MAXLEVELS : 1;
        bool swizzle = LevelBufferBytes(psm, width) >= 16 && height >= 8;
        if (!AllocateLevels(ext, psm, width, height, levels, swizzle)) {
            FreeLevels(ext);
            return FALSE;
        }
        // a lock gives a level in D3D9's layout: its stride is the raster's own width's
        raster->stride = depth >= 8 ? raster->width * depth / 8 : (raster->width + 1) / 2;
        return TRUE;
    }
    }
}

RwBool rwPspRasterDestroy(void *, void *rasterIn, RwInt32)
{
    rwPspForgetRaster((RwRaster *)rasterIn);
    FreeLevels(RWPSPRASTER((RwRaster *)rasterIn));
    return TRUE;
}

RwBool rwPspRasterGetMipLevels(void *countOut, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwPspRaster *ext = RWPSPRASTER(raster->parent ? raster->parent : raster);
    *(RwInt32 *)countOut = ext->numLevels ? ext->numLevels : 1;
    return TRUE;
}

RwBool rwPspRasterSubRaster(void *subIn, void *parentIn, RwInt32)
{
    RwRaster *sub = (RwRaster *)subIn;
    RwRaster *parent = (RwRaster *)parentIn;
    sub->parent = parent->parent ? parent->parent : parent;
    return TRUE;
}

void rwPspRasterSize(RwRaster *raster, int *width, int *height)
{
    *width = raster->width;
    *height = raster->height;
}

// ---- locks: D3D9's layout for the game's code ----

RwBool rwPspRasterLock(void *pixelsOut, void *rasterIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    int level = (flags >> 8) & 0xff;
    if (level >= ext->numLevels)
        level = 0;

    if (top->cType == rwRASTERTYPECAMERA || top->cType == rwRASTERTYPECAMERATEXTURE) {
        // the frame buffer (a screenshot, the gallery): its 16-bit pixels as D3D9's X8R8G8B8, which a camera raster
        // gives on PC. The displayed buffer is read, the last frame whole, which the GE no longer draws into (no sync:
        // in a frame, waiting for the GE would wait for a list that isn't finished)
        const uint8_t *src = top->cType == rwRASTERTYPECAMERA
                                 ? (const uint8_t *)((uintptr_t)sceGeEdramGetAddr() + (uintptr_t)rwPspDisplayBuffer)
                                 : ext->data;
        unsigned int bufWidth = top->cType == rwRASTERTYPECAMERA ? RWPSP_BUFFER_WIDTH : ext->levelBufWidth[0];
        int width = raster->width, height = raster->height;
        uint32_t *out = (uint32_t *)malloc(width * height * 4);
        if (!out)
            return FALSE;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                uint8_t c[4];
                FromGe(RWPSP_PSM_5650, src + ((y + raster->nOffsetY) * bufWidth + raster->nOffsetX) * 2, x, NULL, c);
                out[y * width + x] = 0xff000000u | c[0] << 16 | c[1] << 8 | c[2];
            }
        if (ext->lockBuffer)
            free(ext->lockBuffer);
        ext->lockBuffer = (uint8_t *)out;
        ext->lockedLevel = 0;
        ext->lockedWrite = 0;
        raster->cpPixels = (RwUInt8 *)out;
        raster->stride = width * 4;
        raster->depth = 32;
        raster->cFormat = (RwUInt8)(rwRASTERFORMAT888 >> 8);
        *(RwUInt8 **)pixelsOut = (RwUInt8 *)out;
        return TRUE;
    }

    if (!ext->data)
        return FALSE;
    if ((flags & rwRASTERLOCKWRITE) && !Unshare(top, ext))
        return FALSE;
    unsigned int rowBytes;
    uint8_t *rows = LevelRows(ext, level, &rowBytes);
    if (!rows)
        return FALSE;
    // the level as the game sees it: its own width (not the GE's power of two), D3D9's layout
    int width = raster->width >> level, height = raster->height >> level;
    if (width < 1) width = 1;
    if (height < 1) height = 1;
    unsigned int bpp = BitsPerPixel(ext->psm);
    unsigned int stride = bpp >= 8 ? width * bpp / 8 : (width + 1) / 2;
    uint8_t *out = (uint8_t *)malloc(stride * height);
    if (!out) {
        if (rows != ext->data + ext->levelOffset[level])
            free(rows);
        return FALSE;
    }
    for (int y = 0; y < height; y++) {
        memcpy(out + y * stride, rows + y * rowBytes, stride);
        SwapRow(ext->psm, out + y * stride, width);
    }
    if (rows != ext->data + ext->levelOffset[level])
        free(rows);
    if (ext->lockBuffer)
        free(ext->lockBuffer);
    ext->lockBuffer = out;
    ext->lockedLevel = level;
    ext->lockedWrite = (flags & rwRASTERLOCKWRITE) != 0;
    raster->cpPixels = out;
    raster->stride = stride;
    *(RwUInt8 **)pixelsOut = out;
    return TRUE;
}

RwBool rwPspRasterUnlock(void *, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    if (ext->lockBuffer && ext->lockedWrite && (!ext->vram || top->cType == rwRASTERTYPETEXTURE) && ext->data) {
        int level = ext->lockedLevel;
        unsigned int rowBytes = LevelBufferBytes(ext->psm, ext->levelWidth[level]);
        unsigned int rows = (ext->levelHeight[level] + 7) & ~7u;
        uint8_t *linear = (uint8_t *)calloc(rowBytes, rows);
        if (linear) {
            int width = raster->width >> level, height = raster->height >> level;
            if (width < 1) width = 1;
            if (height < 1) height = 1;
            unsigned int stride = raster->stride;
            // A texture the game drew itself (the road signs' lines of letters, CCustomRoadsignMgr's 8888): its alpha
            // tells whether it's blended, as D3D9's driver blends a texture of an alpha format. It wasn't looked at,
            // and up close (alpha 255, no fading) a sign drew its letters' white without their alpha: white boards
            if (level == 0 && (ext->psm == RWPSP_PSM_8888 || ext->psm == RWPSP_PSM_4444 || ext->psm == RWPSP_PSM_5551)) {
                bool alpha = false;
                for (int y = 0; y < height && !alpha; y++) {
                    const uint8_t *row = ext->lockBuffer + y * stride;
                    for (int x = 0; x < width && !alpha; x++) {
                        if (ext->psm == RWPSP_PSM_8888)
                            alpha = row[x * 4 + 3] != 0xff;
                        else {
                            unsigned int v = row[x * 2] | row[x * 2 + 1] << 8;
                            alpha = ext->psm == RWPSP_PSM_4444 ? (v >> 12) != 0xf : !(v & 0x8000);
                        }
                    }
                }
                if (alpha != (ext->hasAlpha != 0)) {
                    ext->hasAlpha = alpha;
                    ext->cutout = 0;
                    rwPspForgetRaster(top);
                }
            }
            for (int y = 0; y < height; y++) {
                memcpy(linear + y * rowBytes, ext->lockBuffer + y * stride, stride);
                SwapRow(ext->psm, linear + y * rowBytes, width);
            }
            uint8_t *dst = ext->data + ext->levelOffset[level];
            if (ext->swizzled)
                Swizzle(dst, linear, rowBytes, rows);
            else
                memcpy(dst, linear, rowBytes * rows);
            free(linear);
            sceKernelDcacheWritebackRange(dst, rowBytes * rows);
            sceGuTexFlush();
        }
    }
    if (ext->lockBuffer) {
        free(ext->lockBuffer);
        ext->lockBuffer = NULL;
    }
    raster->cpPixels = NULL;
    return TRUE;
}

RwBool rwPspRasterLockPalette(void *paletteOut, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    if (!ext->palette || !Unshare(top, ext))
        return FALSE;
    // the GE's CLUT entries are RGBA bytes, as D3D9's PALETTEENTRY
    raster->palette = (RwUInt8 *)ext->palette;
    *(RwUInt8 **)paletteOut = (RwUInt8 *)ext->palette;
    return TRUE;
}

RwBool rwPspRasterUnlockPalette(void *, void *rasterIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwPspRaster *ext = RWPSPRASTER(raster->parent ? raster->parent : raster);
    if (ext->palette)
        sceKernelDcacheWritebackRange(ext->palette, (ext->psm == RWPSP_PSM_T4 ? 16 : 256) * 4);
    raster->palette = NULL;
    return TRUE;
}

// ---- images ----

RwBool rwPspImageFindRasterFormat(void *rasterOut, void *imageIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterOut;
    RwImage *image = (RwImage *)imageIn;
    raster->width = RwImageGetWidth(image);
    raster->height = RwImageGetHeight(image);
    raster->cType = (RwUInt8)(flags & rwRASTERTYPEMASK);
    raster->cFlags = 0;
    int depth = RwImageGetDepth(image);
    if (depth == 4 || depth == 8) {
        raster->depth = depth;
        raster->cFormat = (RwUInt8)((depth == 4 ? rwRASTERFORMATPAL4 : rwRASTERFORMATPAL8) >> 8 |
                                    (rwRASTERFORMAT8888 >> 8));
        return TRUE;
    }
    // 32-bit images: 16 bits on the PSP, with alpha if the image has any
    bool alpha = false;
    for (int y = 0; y < image->height && !alpha; y++) {
        const uint8_t *row = image->cpPixels + y * image->stride;
        for (int x = 0; x < image->width; x++)
            if (row[x * 4 + 3] != 255) {
                alpha = true;
                break;
            }
    }
    raster->depth = 16;
    raster->cFormat = (RwUInt8)((alpha ? rwRASTERFORMAT4444 : rwRASTERFORMAT565) >> 8);
    return TRUE;
}

RwBool rwPspRasterSetImage(void *rasterIn, void *imageIn, RwInt32)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwImage *image = (RwImage *)imageIn;
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    if (!ext->data || ext->vram || !Unshare(top, ext))
        return FALSE;
    int width = image->width < raster->width ? image->width : raster->width;
    int height = image->height < raster->height ? image->height : raster->height;
    if (ext->psm == RWPSP_PSM_T8 || ext->psm == RWPSP_PSM_T4) {
        if (image->depth > 8 || !image->palette)
            return FALSE;
        int entries = ext->psm == RWPSP_PSM_T4 ? 16 : 256;
        memcpy(ext->palette, image->palette, entries * 4);
        sceKernelDcacheWritebackRange(ext->palette, entries * 4);
        unsigned int rowBytes = LevelBufferBytes(ext->psm, ext->levelWidth[0]);
        unsigned int rows = (ext->levelHeight[0] + 7) & ~7u;
        uint8_t *linear = (uint8_t *)calloc(rowBytes, rows);
        if (!linear)
            return FALSE;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                uint8_t index = image->cpPixels[y * image->stride + x];
                if (ext->psm == RWPSP_PSM_T8)
                    linear[y * rowBytes + x] = index;
                else
                    linear[y * rowBytes + x / 2] |= (index & 0xf) << ((x & 1) * 4);
            }
        uint8_t *dst = ext->data + ext->levelOffset[0];
        if (ext->swizzled)
            Swizzle(dst, linear, rowBytes, rows);
        else
            memcpy(dst, linear, rowBytes * rows);
        free(linear);
        sceKernelDcacheWritebackRange(dst, rowBytes * rows);
        return TRUE;
    }
    // RGBA: from a 32-bit image, or a paletted one through its palette
    uint8_t *rgba = (uint8_t *)malloc(width * height * 4);
    if (!rgba)
        return FALSE;
    bool alpha = false;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            uint8_t *d = rgba + (y * width + x) * 4;
            if (image->depth == 32)
                memcpy(d, image->cpPixels + y * image->stride + x * 4, 4);
            else if (image->depth == 24) {
                memcpy(d, image->cpPixels + y * image->stride + x * 3, 3);
                d[3] = 255;
            } else
                memcpy(d, &image->palette[image->cpPixels[y * image->stride + x]], 4);
            alpha |= d[3] != 255;
        }
    StoreRgba(ext, 0, rgba, width, height);
    ext->hasAlpha = alpha;
    // the smaller levels, halved from it
    uint8_t *level = rgba;
    unsigned int w = width, h = height;
    for (int i = 1; i < ext->numLevels; i++) {
        uint8_t *next = Halve(level, w, h);
        if (level != rgba)
            free(level);
        if (!next)
            break;
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
        StoreRgba(ext, i, next, w, h);
        level = next;
    }
    if (level != rgba)
        free(level);
    free(rgba);
    return TRUE;
}

RwBool rwPspImageGetRaster(void *imageIn, void *rasterIn, RwInt32)
{
    RwImage *image = (RwImage *)imageIn;
    RwRaster *raster = (RwRaster *)rasterIn;
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    RwUInt8 *pixels = RwRasterLock(raster, 0, rwRASTERLOCKREAD);
    if (!pixels)
        return FALSE;
    int width = image->width < raster->width ? image->width : raster->width;
    int height = image->height < raster->height ? image->height : raster->height;
    int psm = (top->cType == rwRASTERTYPECAMERA || top->cType == rwRASTERTYPECAMERATEXTURE) ? -1 : ext->psm;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            uint8_t *d = image->cpPixels + y * image->stride + x * (image->depth / 8);
            uint8_t c[4];
            if (psm < 0) {
                uint32_t p = ((uint32_t *)(pixels + y * raster->stride))[x];
                c[0] = p >> 16; c[1] = p >> 8; c[2] = p; c[3] = 255;
            } else if (psm == RWPSP_PSM_T8 || psm == RWPSP_PSM_T4) {
                uint8_t index = psm == RWPSP_PSM_T8 ? pixels[y * raster->stride + x]
                                                    : (pixels[y * raster->stride + x / 2] >> ((x & 1) * 4)) & 0xf;
                memcpy(c, &ext->palette[index], 4);
            } else {
                // the lock's pixels are D3D9's: back to the GE's for FromGe
                uint8_t row[4];
                memcpy(row, pixels + y * raster->stride + x * BitsPerPixel(psm) / 8, BitsPerPixel(psm) / 8);
                SwapRow(psm, row, 1);
                FromGe(psm, row, 0, NULL, c);
            }
            if (image->depth == 32)
                memcpy(d, c, 4);
            else if (image->depth == 24)
                memcpy(d, c, 3);
        }
    RwRasterUnlock(raster);
    return TRUE;
}

RwBool rwPspTextureSetRaster(void *textureIn, void *rasterIn, RwInt32)
{
    ((RwTexture *)textureIn)->raster = (RwRaster *)rasterIn;
    return TRUE;
}

// ---- the GE's texture state ----

// (A raster without pixels used to turn the GE's texturing off here, behind the device's record of it: the next
// texture drawn, the HUD's font or the colour filter's, kept it off and drew white blocks and dark frames. The
// caller turns it off now, through its record)
bool rwPspBindRaster(RwRaster *raster)
{
    RwRaster *top = raster->parent ? raster->parent : raster;
    RwPspRaster *ext = RWPSPRASTER(top);
    if (!ext->data && top->cType != rwRASTERTYPECAMERA) {
        static int logged;
        if (logged < 8) {
            logged++;
            pspLog("GE: a %dx%d texture (type %d) drawn without its pixels: drawn untextured\n", top->width,
                   top->height, top->cType);
        }
        return false;
    }
    if (!rwPspEmitBindRaster(top, ext))
        return false;
    if (top->cType == rwRASTERTYPECAMERA) {
        rasterScale[0] = (float)top->width / 512.0f;
        rasterScale[1] = (float)top->height / 512.0f;
    } else {
        rasterScale[0] = (float)top->width / ext->levelWidth[0];
        rasterScale[1] = (float)top->height / ext->levelHeight[0];
    }
    EmitTexScale();
    return true;
}

void rwPspSetUVTransform(float scaleU, float scaleV, float offsetU, float offsetV)
{
    if (uvTransform[0] == scaleU && uvTransform[1] == scaleV && uvTransform[2] == offsetU && uvTransform[3] == offsetV)
        return;
    uvTransform[0] = scaleU;
    uvTransform[1] = scaleV;
    uvTransform[2] = offsetU;
    uvTransform[3] = offsetV;
    EmitTexScale();
}

// ---- the permanent textures in VRAM (reVC-psp's dca3-optimizations, a56b272) ----

bool rwPspRasterToVram(RwRaster *raster, unsigned int reserveBytes)
{
    RwPspRaster *ext = RWPSPRASTER(raster);
    // RwRasterCreate sets raster->parent = raster for top-level rasters; only sub-rasters have parent != raster
    if ((raster->parent && raster->parent != raster) || !ext->data || ext->vram || raster->cType != rwRASTERTYPETEXTURE)
        return false;
    if (ext->share) {
        if (ext->share->refs > 1)
            return false;
        Unshare(raster, ext);
    }
    unsigned int size = (ext->dataSize + 15) & ~15u;
    if (rwPspVramFreeBytes() < size + reserveBytes)
        return false;
    uint8_t *vram = (uint8_t *)rwPspVramAlloc(size);
    if (!vram)
        return false;
    memcpy(vram, ext->data, ext->dataSize);
    sceKernelDcacheWritebackRange(vram, ext->dataSize);
    if (ext->ownsData)
        rwPspDeferFree(ext->data);
    ext->data = vram;
    ext->vram = 1;
    ext->ownsData = 1;
    rwPspForgetRaster(raster);
    rwPspBakeInvalidate();
    return true;
}

// ---- native textures ----

namespace {

struct PspNativeHeader
{
    RwUInt32 platform;
    RwUInt32 filterAddressing;
    char name[32];
    char mask[32];
    RwUInt32 rasterFormat;
    RwUInt16 width, height;
    RwUInt8 psm, numLevels, swizzled, hasAlpha;
    RwUInt32 paletteEntries;
};

struct D3D9NativeHeader
{
    RwUInt32 platform;
    RwUInt32 filterAddressing;
    char name[32];
    char mask[32];
    RwInt32 format;
    RwUInt32 d3dFormat;
    RwUInt16 width, height;
    RwUInt8 depth, numMipLevels, type, flags;
};

RwTexture *MakeTexture(RwRaster *raster, RwUInt32 filterAddressing, char *name, char *mask)
{
    RwTexture *texture = RwTextureCreate(raster);
    if (!texture) {
        RwRasterDestroy(raster);
        return NULL;
    }
    name[31] = mask[31] = '\0';
    RwTextureSetName(texture, name);
    RwTextureSetMaskName(texture, mask);
    RwTextureSetFilterMode(texture, (RwTextureFilterMode)(filterAddressing & 0xff));
    RwTextureSetAddressingU(texture, (RwTextureAddressMode)((filterAddressing >> 8) & 0xf));
    RwTextureSetAddressingV(texture, (RwTextureAddressMode)((filterAddressing >> 12) & 0xf));
    return texture;
}

RwBool ReadPspTexture(RwStream *stream, RwUInt32 length, RwTexture **out)
{
    PspNativeHeader header;
    if (RwStreamRead(stream, &header, sizeof(header)) != sizeof(header))
        return FALSE;
    RwUInt32 left = length - sizeof(header);
    RwRaster *raster = RwRasterCreate(header.width, header.height, 0, rwRASTERTYPETEXTURE | rwRASTERDONTALLOCATE);
    if (!raster)
        return FALSE;
    RwPspRaster *ext = RWPSPRASTER(raster);
    int levels = header.numLevels ? header.numLevels : 1;
    if (!AllocateLevels(ext, header.psm, Pow2(header.width), Pow2(header.height), levels, header.swizzled != 0)) {
        RwRasterDestroy(raster);
        return FALSE;
    }
    ext->hasAlpha = header.hasAlpha;
    if (header.paletteEntries) {
        unsigned int room = ext->palette ? (ext->psm == RWPSP_PSM_T4 ? 16 : 256) : 0;
        unsigned int take = header.paletteEntries < room ? header.paletteEntries : room;
        if (take && RwStreamRead(stream, ext->palette, take * 4) != take * 4) {
            RwRasterDestroy(raster);
            return FALSE;
        }
        if (header.paletteEntries > take)
            RwStreamSkip(stream, (header.paletteEntries - take) * 4);
        left -= header.paletteEntries * 4;
        if (take)
            sceKernelDcacheWritebackRange(ext->palette, take * 4);
    }
    for (int i = 0; i < ext->numLevels; i++) {
        RwUInt32 size;
        if (RwStreamRead(stream, &size, 4) != 4) {
            RwRasterDestroy(raster);
            return FALSE;
        }
        left -= 4;
        unsigned int room = (i + 1 < ext->numLevels ? ext->levelOffset[i + 1] : ext->dataSize) - ext->levelOffset[i];
        unsigned int take = size < room ? size : room;
        if (RwStreamRead(stream, ext->data + ext->levelOffset[i], take) != take) {
            RwRasterDestroy(raster);
            return FALSE;
        }
        if (size > take)
            RwStreamSkip(stream, size - take);
        left -= size;
    }
    if ((int)left > 0)
        RwStreamSkip(stream, left);
    // the converter writes has alpha 2 for a texture whose alpha is only 0 or 255; a palette tells it too
    ext->cutout = header.hasAlpha == 2 ||
                  (header.hasAlpha && ext->palette && PaletteIsCutout(ext->palette, ext->psm == RWPSP_PSM_T4 ? 16 : 256));
    ext->hasAlpha = header.hasAlpha != 0;
    sceKernelDcacheWritebackRange(ext->data, ext->dataSize);
    ShareTexture(ext);
#ifdef GTASA_PSP_LITE
    // Spill streamed/cutscene native textures into any remaining free VRAM (after permanent TXDs claim VRAM first),
    // reclaiming up to ~467 KB of main heap and reducing dlmalloc fragmentation.
    if (pspTune.vramTextures && rwPspVramAutoStream && !ext->vram && ext->data &&
        (!ext->share || ext->share->refs == 1)) {
        unsigned int reserve = (pspTune.shadows < 2 && !pspTune.heatHaze) ? 64 * 1024 : 192 * 1024;
        unsigned int sz = (ext->dataSize + 15) & ~15u;
        if (rwPspVramFreeBytes() >= sz + reserve) {
            uint8_t *vram = (uint8_t *)rwPspVramAlloc(sz);
            if (vram) {
                if (ext->share) {
                    ShareUnlink(ext->share);
                    free(ext->share);
                    ext->share = NULL;
                }
                memcpy(vram, ext->data, ext->dataSize);
                sceKernelDcacheWritebackRange(vram, ext->dataSize);
                rwPspFree16(ext->data);
                ext->data = vram;
                ext->vram = 1;
                ext->ownsData = 1;
                rwPspVramStreamBytes += ext->dataSize;
            }
        }
    }
#endif
    // the raster's format, as the game asks it (RwRasterGetFormat): the GE's in RenderWare's terms
    RwUInt32 format = header.rasterFormat & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP);
    switch (header.psm) {
    case RWPSP_PSM_T8: format |= rwRASTERFORMATPAL8 | rwRASTERFORMAT8888; raster->depth = 8; break;
    case RWPSP_PSM_T4: format |= rwRASTERFORMATPAL4 | rwRASTERFORMAT8888; raster->depth = 4; break;
    case RWPSP_PSM_5650: format |= rwRASTERFORMAT565; raster->depth = 16; break;
    case RWPSP_PSM_5551: format |= rwRASTERFORMAT1555; raster->depth = 16; break;
    case RWPSP_PSM_4444: format |= rwRASTERFORMAT4444; raster->depth = 16; break;
    default: format |= rwRASTERFORMAT8888; raster->depth = 32; break;
    }
    raster->cFormat = (RwUInt8)(format >> 8);
    raster->cFlags &= ~rwRASTERDONTALLOCATE;
    raster->stride = raster->depth >= 8 ? raster->width * raster->depth / 8 : (raster->width + 1) / 2;
    *out = MakeTexture(raster, header.filterAddressing, header.name, header.mask);
    return *out != NULL;
}

// PC's: decoded to RGBA, shrunk, kept as swizzled 16-bit colour
RwBool ReadD3D9Texture(RwStream *stream, RwUInt32 length, RwTexture **out)
{
    D3D9NativeHeader header;
    if (RwStreamRead(stream, &header, sizeof(header)) != sizeof(header))
        return FALSE;
    RwUInt32 left = length - sizeof(header);
    unsigned int width = header.width, height = header.height;
    uint32_t palette[256];
    bool paletted = (header.format & (rwRASTERFORMATPAL8 | rwRASTERFORMATPAL4)) != 0;
    if (paletted) {
        unsigned int entries = (header.format & rwRASTERFORMATPAL4) ? 32 : 256;
        if (RwStreamRead(stream, palette, entries * 4) != entries * 4)
            return FALSE;
        left -= entries * 4;
    }
    RwUInt32 size;
    if (RwStreamRead(stream, &size, 4) != 4)
        return FALSE;
    left -= 4;
    uint8_t *data = (uint8_t *)malloc(size);
    if (!data)
        return FALSE;
    if (RwStreamRead(stream, data, size) != size) {
        free(data);
        return FALSE;
    }
    left -= size;
    // the other levels are made again from the first
    if ((int)left > 0)
        RwStreamSkip(stream, left);

    uint8_t *rgba = (uint8_t *)malloc(width * height * 4);
    if (!rgba) {
        free(data);
        return FALSE;
    }
    const uint32_t DXT1 = 0x31545844, DXT3 = 0x33545844, DXT5 = 0x35545844;
    bool alpha = (header.flags & 1) != 0;
    if (header.d3dFormat == DXT1 || header.d3dFormat == DXT3 || header.d3dFormat == DXT5)
        DecodeDxt(data, rgba, width, height, header.d3dFormat == DXT1 ? 1 : header.d3dFormat == DXT3 ? 3 : 5);
    else {
        unsigned int count = width * height;
        for (unsigned int i = 0; i < count; i++) {
            uint8_t *d = rgba + i * 4;
            if (paletted) {
                uint8_t index = size >= count ? data[i] : (data[i / 2] >> ((i & 1) * 4)) & 0xf;
                memcpy(d, &palette[index], 4);
                continue;
            }
            switch (header.format & rwRASTERFORMATPIXELFORMATMASK) {
            case rwRASTERFORMAT8888:
            case rwRASTERFORMAT888:
                d[0] = data[i * 4 + 2]; d[1] = data[i * 4 + 1]; d[2] = data[i * 4];
                d[3] = (header.format & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT888 ? 255 : data[i * 4 + 3];
                break;
            case rwRASTERFORMAT565: {
                uint16_t p = data[i * 2] | data[i * 2 + 1] << 8;
                d[0] = (p >> 11) << 3; d[1] = ((p >> 5) & 0x3f) << 2; d[2] = (p & 0x1f) << 3; d[3] = 255;
                break;
            }
            case rwRASTERFORMAT1555: {
                uint16_t p = data[i * 2] | data[i * 2 + 1] << 8;
                d[0] = ((p >> 10) & 0x1f) << 3; d[1] = ((p >> 5) & 0x1f) << 3; d[2] = (p & 0x1f) << 3;
                d[3] = p & 0x8000 ? 255 : 0;
                break;
            }
            case rwRASTERFORMAT4444: {
                uint16_t p = data[i * 2] | data[i * 2 + 1] << 8;
                d[0] = ((p >> 8) & 0xf) * 17; d[1] = ((p >> 4) & 0xf) * 17; d[2] = (p & 0xf) * 17; d[3] = (p >> 12) * 17;
                break;
            }
            case rwRASTERFORMATLUM8:
                d[0] = d[1] = d[2] = data[i]; d[3] = 255;
                break;
            default:
                d[0] = d[1] = d[2] = d[3] = 255;
                break;
            }
        }
    }
    free(data);
    // shrunk to the runtime limit
    while (width > (unsigned)rwPspMaxRuntimeTexture || height > (unsigned)rwPspMaxRuntimeTexture) {
        uint8_t *half = Halve(rgba, width, height);
        if (!half)
            break;
        free(rgba);
        rgba = half;
        width = width > 1 ? width / 2 : 1;
        height = height > 1 ? height / 2 : 1;
    }
    RwRaster *raster = RwRasterCreate(width, height, 16,
                                      rwRASTERTYPETEXTURE | (alpha ? rwRASTERFORMAT4444 : rwRASTERFORMAT565) |
                                          ((header.format & rwRASTERFORMATMIPMAP) ? rwRASTERFORMATMIPMAP : 0));
    if (!raster) {
        free(rgba);
        return FALSE;
    }
    RwImage image;
    memset(&image, 0, sizeof(image));
    image.width = width;
    image.height = height;
    image.depth = 32;
    image.stride = width * 4;
    image.cpPixels = rgba;
    rwPspRasterSetImage(raster, &image, 0);
    RWPSPRASTER(raster)->hasAlpha = alpha;
    RWPSPRASTER(raster)->cutout = alpha && RgbaIsCutout(rgba, width * height);
    free(rgba);
    ShareTexture(RWPSPRASTER(raster));
    *out = MakeTexture(raster, header.filterAddressing, header.name, header.mask);
    return *out != NULL;
}

}  // namespace

RwBool rwPspNativeTextureRead(void *streamIn, void *textureOut, RwInt32)
{
    RwStream *stream = (RwStream *)streamIn;
    RwUInt32 length, version;
    if (!RwStreamFindChunk(stream, rwID_STRUCT, &length, &version) || length < 8)
        return FALSE;
    // the struct is read whole and given to the platform's reader as a stream of its own (its platform id first)
    RwUInt32 platform;
    if (RwStreamRead(stream, &platform, 4) != 4)
        return FALSE;
    RwTexture *texture = NULL;
    RwBool ok = FALSE;
    RwUInt8 *rest = (RwUInt8 *)malloc(length);
    if (!rest)
        return FALSE;
    memcpy(rest, &platform, 4);
    if (RwStreamRead(stream, rest + 4, length - 4) != length - 4) {
        free(rest);
        return FALSE;
    }
    RwMemory memory = {rest, length};
    RwStream *sub = RwStreamOpen(rwSTREAMMEMORY, rwSTREAMREAD, &memory);
    if (sub) {
        if (platform == RWPSP_PLATFORM_ID)
            ok = ReadPspTexture(sub, length, &texture);
        else if (platform == RWPSP_PLATFORM_D3D9)
            ok = ReadD3D9Texture(sub, length, &texture);
        else
            pspLog("rwpsp: a native texture of platform %u, not the PSP's or PC's\n", (unsigned)platform);
        RwStreamClose(sub, NULL);
    }
    free(rest);
    if (!ok || !texture)
        return FALSE;
    *(RwTexture **)textureOut = texture;
    return TRUE;
}

RwBool rwPspNativeTextureGetSize(void *sizeOut, void *textureIn, RwInt32)
{
    RwTexture *texture = (RwTexture *)textureIn;
    RwRaster *raster = texture->raster;
    RwPspRaster *ext = RWPSPRASTER(raster);
    RwUInt32 size = sizeof(PspNativeHeader);
    if (ext->palette)
        size += (ext->psm == RWPSP_PSM_T4 ? 16 : 256) * 4;
    size += ext->numLevels * 4 + ext->dataSize;
    *(RwUInt32 *)sizeOut = size;
    return TRUE;
}

RwBool rwPspNativeTextureWrite(void *streamIn, void *textureIn, RwInt32)
{
    RwStream *stream = (RwStream *)streamIn;
    RwTexture *texture = (RwTexture *)textureIn;
    RwRaster *raster = texture->raster;
    RwPspRaster *ext = RWPSPRASTER(raster);
    RwUInt32 size;
    rwPspNativeTextureGetSize(&size, texture, 0);
    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        return FALSE;
    PspNativeHeader header;
    memset(&header, 0, sizeof(header));
    header.platform = RWPSP_PLATFORM_ID;
    header.filterAddressing = texture->filterAddressing;
    memcpy(header.name, texture->name, 32);
    memcpy(header.mask, texture->mask, 32);
    header.rasterFormat = RwRasterGetFormat(raster);
    header.width = ext->levelWidth[0];
    header.height = ext->levelHeight[0];
    header.psm = ext->psm;
    header.numLevels = ext->numLevels;
    header.swizzled = ext->swizzled;
    header.hasAlpha = ext->cutout ? 2 : ext->hasAlpha;
    header.paletteEntries = ext->palette ? (ext->psm == RWPSP_PSM_T4 ? 16 : 256) : 0;
    RwStreamWrite(stream, &header, sizeof(header));
    if (ext->palette)
        RwStreamWrite(stream, ext->palette, header.paletteEntries * 4);
    for (int i = 0; i < ext->numLevels; i++) {
        RwUInt32 levelSize = (i + 1 < ext->numLevels ? ext->levelOffset[i + 1] : ext->dataSize) - ext->levelOffset[i];
        RwStreamWrite(stream, &levelSize, 4);
        RwStreamWrite(stream, ext->data + ext->levelOffset[i], levelSize);
    }
    return TRUE;
}
