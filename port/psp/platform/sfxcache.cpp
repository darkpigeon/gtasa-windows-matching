// The sound effect cache's ring (sfxcache.h)
#include "sfxcache.h"

#include <string.h>

#define SFXC_ENTRIES 512  // sounds held at once
#define SFXC_ALIGN 64

struct SfxEntry
{
    uint32_t offset;   // the sound's byte offset in its pack
    uint32_t bytes;    // its bytes
    uint32_t pos;      // where it is in the ring
    uint32_t len;      // the ring's bytes it takes
    int16_t pack;
    uint8_t state;     // SFXC_LOADING or SFXC_READY
    uint8_t live;      // 0: dropped or copied to the front, the room is given back when the ring's tail passes it
};

static uint8_t *ring;
static uint32_t ringSize;
static SfxEntry entries[SFXC_ENTRIES];  // a queue, oldest first: tail .. tail + count - 1 (round the array)
static int tail, count;
static PspSfxCacheStats stats;

void pspSfxCacheSetup(void *memory, size_t bytes)
{
    uintptr_t p = ((uintptr_t)memory + SFXC_ALIGN - 1) & ~(uintptr_t)(SFXC_ALIGN - 1);
    if (!memory || bytes < (size_t)(p - (uintptr_t)memory) + 4096) {
        ring = NULL;
        ringSize = 0;
    } else {
        ring = (uint8_t *)p;
        ringSize = (uint32_t)((bytes - (p - (uintptr_t)memory)) & ~(size_t)(SFXC_ALIGN - 1));
    }
    tail = 0;
    count = 0;
    memset(&stats, 0, sizeof(stats));
}

bool pspSfxCacheActive(void)
{
    return ring != NULL;
}

size_t pspSfxCacheSize(void)
{
    return ringSize;
}

static inline int At(int i)
{
    return (tail + i) % SFXC_ENTRIES;
}

// drops the oldest; false if it's being read
static bool DropTail(void)
{
    SfxEntry &e = entries[tail];
    if (e.state == SFXC_LOADING)
        return false;
    if (e.live)
        stats.dropped++;
    e.live = 0;
    tail = (tail + 1) % SFXC_ENTRIES;
    count--;
    return true;
}

// a new newest entry with n bytes of the ring, or -1
static int Allocate(uint32_t n)
{
    n = (n + SFXC_ALIGN - 1) & ~(uint32_t)(SFXC_ALIGN - 1);
    if (!ring || n > ringSize)
        return -1;
    for (;;) {
        int found = -1;
        uint32_t pos = 0;
        if (count == 0) {
            tail = 0;
            found = 0;
            pos = 0;
        } else if (count < SFXC_ENTRIES) {
            const SfxEntry &newest = entries[At(count - 1)];
            const SfxEntry &oldest = entries[tail];
            uint32_t end = newest.pos + newest.len;
            if (newest.pos >= oldest.pos) {
                // in one piece: free after the newest and before the oldest
                if (ringSize - end >= n) {
                    found = At(count);
                    pos = end;
                } else if (oldest.pos >= n) {
                    found = At(count);
                    pos = 0;
                }
            } else if (oldest.pos - end >= n) {
                // wrapped round: free between the newest and the oldest
                found = At(count);
                pos = end;
            }
        }
        if (found >= 0) {
            SfxEntry &e = entries[found];
            e.pos = pos;
            e.len = n;
            e.live = 1;
            e.state = SFXC_LOADING;
            count++;
            return found;
        }
        if (count == 0 || !DropTail())
            return -1;
    }
}

int pspSfxCacheFind(int pack, uint32_t offset, uint8_t **ppData)
{
    if (!ring)
        return SFXC_NONE;
    for (int i = 0; i < count; i++) {
        int id = At(i);
        SfxEntry &e = entries[id];
        if (!e.live || e.pack != pack || e.offset != offset)
            continue;
        if (e.state != SFXC_READY)
            return e.state;
        stats.hits++;
        // in the older half: copied to the front so it isn't the next to go (small ones only, so the copy doesn't push
        // out much)
        if (i < count / 2 && e.len <= ringSize / 8) {
            e.state = SFXC_LOADING;  // held while the room is found
            int to = Allocate(e.len);
            SfxEntry &old = entries[id];
            old.state = SFXC_READY;
            if (to >= 0) {
                SfxEntry &n = entries[to];
                memcpy(ring + n.pos, ring + old.pos, old.bytes);
                n.pack = old.pack;
                n.offset = old.offset;
                n.bytes = old.bytes;
                n.state = SFXC_READY;
                old.live = 0;
                stats.refreshed++;
                *ppData = ring + n.pos;
                return SFXC_READY;
            }
        }
        *ppData = ring + e.pos;
        return SFXC_READY;
    }
    stats.misses++;
    return SFXC_NONE;
}

uint8_t *pspSfxCacheBegin(int pack, uint32_t offset, uint32_t bytes, uint32_t allocBytes, int *pEntry)
{
    int id = Allocate(allocBytes);
    if (id < 0) {
        if (allocBytes > ringSize)
            stats.tooBig++;
        return NULL;
    }
    SfxEntry &e = entries[id];
    e.pack = (int16_t)pack;
    e.offset = offset;
    e.bytes = bytes;
    stats.reads++;
    *pEntry = id;
    return ring + e.pos;
}

void pspSfxCacheDone(int entry, uint32_t skip)
{
    SfxEntry &e = entries[entry];
    if (skip)
        memmove(ring + e.pos, ring + e.pos + skip, e.bytes);
    e.state = SFXC_READY;
    // the newest gives back the read's sector padding
    if (entry == At(count - 1)) {
        uint32_t n = (e.bytes + SFXC_ALIGN - 1) & ~(uint32_t)(SFXC_ALIGN - 1);
        if (n < e.len)
            e.len = n;
    }
}

void pspSfxCacheCancel(int entry)
{
    SfxEntry &e = entries[entry];
    e.state = SFXC_READY;
    e.live = 0;
}

void pspSfxCacheGetStats(PspSfxCacheStats *pStats)
{
    *pStats = stats;
    unsigned used = 0, sounds = 0;
    for (int i = 0; i < count; i++) {
        const SfxEntry &e = entries[At(i)];
        if (e.live) {
            used += e.len;
            sounds++;
        }
    }
    pStats->usedKB = used / 1024;
    pStats->sounds = sounds;
}
