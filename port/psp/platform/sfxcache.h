// The PSP-1000's sound effect cache (sfx_cache_kb in psp_settings.txt): the sound effects are read one at a time when
// they're played, into a small ring of memory, instead of SA's whole banks into their slots (BANKSLOT.DAT's 1.1 to
// 2.2 MB of converted packs). From the Nintendo DS port of SA (jhelb1993/jans-gtasands), which fetches each sound
// when it's played into a 256 KB cache.
//
// The ring keeps the sounds in the order they were read; when it's full the oldest go first. A sound played again
// while it's in the older half of the ring is copied to the front, so the ones played often (footsteps, guns, the
// engine) stay. A sound being read is held until its read ends. The pointers it gives stay good until the next
// pspSfxCacheBegin or pspSfxCacheFind (both may move or drop sounds): the channels decode a sound into their own buffer
// as soon as they get it (AEStaticChannel_PC.cpp).
#ifndef GTASA_PSP_SFXCACHE_H
#define GTASA_PSP_SFXCACHE_H

#include <stddef.h>
#include <stdint.h>

#define SFXC_NONE 0
#define SFXC_LOADING 1
#define SFXC_READY 2

// the ring's memory (64-byte aligned); 0 bytes turns it off
void pspSfxCacheSetup(void *memory, size_t bytes);
bool pspSfxCacheActive(void);
size_t pspSfxCacheSize(void);

// a sound (its pack and byte offset there): SFXC_NONE, SFXC_LOADING or SFXC_READY with *ppData its bytes
int pspSfxCacheFind(int pack, uint32_t offset, uint8_t **ppData);
// room for a sound's read of allocBytes (whole sectors); the sound's bytes go at the returned memory + skip once read
// (pspSfxCacheDone moves them down). NULL if the sound can't fit (bigger than the ring)
uint8_t *pspSfxCacheBegin(int pack, uint32_t offset, uint32_t bytes, uint32_t allocBytes, int *pEntry);
void pspSfxCacheDone(int entry, uint32_t skip);
void pspSfxCacheCancel(int entry);

struct PspSfxCacheStats
{
    unsigned hits, misses, reads, dropped, refreshed, tooBig;
    unsigned usedKB, sounds;
};
void pspSfxCacheGetStats(PspSfxCacheStats *pStats);

#endif
