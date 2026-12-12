// The PSP port's 4-bit ADPCM sound effects, shared by the game (src/Game/Audio, under PLATFORM_PSP) and the converter
// (port/psp/tools/pspconv). From reVC-psp's dca3-optimizations branch (d7460e3, c6de0b9, 20a688e), laid out for SA's
// sound banks.
//
// SA's sound effect packs (audio/SFX/*) are 16-bit mono PCM: a bank is a 4804-byte header (the number of sounds, then
// for each its offset in the bank's data, its loop start in samples, its sample rate and headroom) and the sounds'
// samples one after another; BANKLKUP.DAT has each bank's pack, offset and data size, BANKSLOT.DAT the size of each of
// the memory slots banks and single sounds are loaded into. The converter writes every sound as
//
//     u32 numSamples, then ceil(numSamples / 128) blocks of 68 bytes
//
// and the offsets, sizes and slot sizes for that, a quarter of the PCM's. A block: the first sample (s16), the step
// index (u8), a zero byte, then 127 IMA ADPCM nibbles (low nibble first), the samples after the first. Every block
// starts afresh, so any sample is reached by decoding one block. The game keeps the packs as they are in memory (the
// slots are a quarter of the size) and decodes where SA copies a sound into a channel's buffer (AEStaticChannel_PC.cpp),
// and the static channels and lengths go by the PCM sizes (SfxaPcmBytes). audio/config/sfxadpcm.dat marks the packs.
#ifndef GTASA_PSP_SFXADPCM_H
#define GTASA_PSP_SFXADPCM_H

#include <stdint.h>
#include <string.h>

#define SFXA_BLOCK 128  // samples a block
#define SFXA_BYTES 68   // bytes a block
#define SFXA_HEADER 4   // the sound's sample count before its blocks

static const int sfxaSteps[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int sfxaIndex[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

static inline int SfxaNibble(int nib, int *pred, int *idx)
{
    int step = sfxaSteps[*idx];
    int diff = step >> 3;
    if (nib & 1) diff += step >> 2;
    if (nib & 2) diff += step >> 1;
    if (nib & 4) diff += step;
    *pred += nib & 8 ? -diff : diff;
    if (*pred > 32767) *pred = 32767;
    if (*pred < -32768) *pred = -32768;
    *idx += sfxaIndex[nib];
    if (*idx < 0) *idx = 0;
    if (*idx > 88) *idx = 88;
    return *pred;
}

// the bytes a sound of numSamples takes
static inline uint32_t SfxaSoundBytes(uint32_t numSamples)
{
    return SFXA_HEADER + (numSamples + SFXA_BLOCK - 1) / SFXA_BLOCK * SFXA_BYTES;
}

// a block of up to 128 samples (n; the rest repeat the last); idx carries the step index from block to block so the
// encoder starts each where the last left off (the decoder reads it from the block)
static inline void SfxaEncodeBlock(const int16_t *pcm, uint32_t n, uint8_t *out, int *idx)
{
    int pred = pcm[0];
    out[0] = (uint8_t)(pred & 0xff);
    out[1] = (uint8_t)((pred >> 8) & 0xff);
    out[2] = (uint8_t)*idx;
    out[3] = 0;
    uint8_t *d = out + 4;
    memset(d, 0, SFXA_BYTES - 4);
    for (uint32_t i = 1; i < SFXA_BLOCK; i++) {
        int target = pcm[i < n ? i : n - 1];
        int step = sfxaSteps[*idx];
        int diff = target - pred;
        int nib = 0;
        if (diff < 0) {
            nib = 8;
            diff = -diff;
        }
        if (diff >= step) {
            nib |= 4;
            diff -= step;
        }
        if (diff >= step >> 1) {
            nib |= 2;
            diff -= step >> 1;
        }
        if (diff >= step >> 2)
            nib |= 1;
        SfxaNibble(nib, &pred, idx);  // (exactly what the decoder will get)
        uint32_t k = i - 1;
        d[k >> 1] |= (uint8_t)(k & 1 ? nib << 4 : nib);
    }
}

static inline void SfxaDecodeBlock(const uint8_t *blk, int16_t *out)
{
    int pred = (int16_t)(blk[0] | blk[1] << 8);
    int idx = blk[2] > 88 ? 88 : blk[2];
    const uint8_t *d = blk + 4;
    out[0] = (int16_t)pred;
    for (uint32_t i = 1; i < SFXA_BLOCK; i++) {
        uint32_t k = i - 1;
        int nib = k & 1 ? d[k >> 1] >> 4 : d[k >> 1] & 15;
        out[i] = (int16_t)SfxaNibble(nib, &pred, &idx);
    }
}

// a sound: numSamples of PCM into its bytes (SfxaSoundBytes of them); returns those
static inline uint32_t SfxaEncodeSound(const int16_t *pcm, uint32_t numSamples, uint8_t *out)
{
    out[0] = (uint8_t)numSamples;
    out[1] = (uint8_t)(numSamples >> 8);
    out[2] = (uint8_t)(numSamples >> 16);
    out[3] = (uint8_t)(numSamples >> 24);
    uint8_t *p = out + SFXA_HEADER;
    int idx = 0;
    for (uint32_t s = 0; s < numSamples; s += SFXA_BLOCK, p += SFXA_BYTES) {
        uint32_t n = numSamples - s < SFXA_BLOCK ? numSamples - s : SFXA_BLOCK;
        SfxaEncodeBlock(pcm + s, n, p, &idx);
    }
    return SfxaSoundBytes(numSamples);
}

// the PCM bytes of a sound whose ADPCM bytes start at sound (bytes of them: a sound cut short gives what it holds)
static inline uint32_t SfxaPcmBytes(const uint8_t *sound, uint32_t bytes)
{
    if (bytes < SFXA_HEADER)
        return 0;
    uint32_t n = sound[0] | sound[1] << 8 | sound[2] << 16 | (uint32_t)sound[3] << 24;
    uint32_t most = (bytes - SFXA_HEADER) / SFXA_BYTES * SFXA_BLOCK;
    return (n < most ? n : most) * 2;
}

// PCM bytes [offset, offset + count) of a sound into dst (offset and count even); what lies past its end is silence
static inline void SfxaRead(int16_t *dst, const uint8_t *sound, uint32_t offset, uint32_t count)
{
    uint32_t n = sound[0] | sound[1] << 8 | sound[2] << 16 | (uint32_t)sound[3] << 24;
    uint32_t s = offset / 2, end = s + count / 2;
    const uint8_t *blocks = sound + SFXA_HEADER;
    int16_t block[SFXA_BLOCK];
    while (s < end) {
        if (s >= n) {
            memset(dst, 0, (end - s) * 2);
            return;
        }
        uint32_t b = s / SFXA_BLOCK, first = s % SFXA_BLOCK;
        uint32_t take = SFXA_BLOCK - first;
        if (take > end - s)
            take = end - s;
        if (take > n - s)
            take = n - s;  // (the last block's padding isn't the sound's)
        if (first == 0 && take == SFXA_BLOCK) {
            SfxaDecodeBlock(blocks + b * SFXA_BYTES, dst);
        } else {
            SfxaDecodeBlock(blocks + b * SFXA_BYTES, block);
            memcpy(dst, block + first, take * 2);
        }
        dst += take;
        s += take;
    }
}

#endif
