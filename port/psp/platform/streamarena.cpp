// The streaming's own area of memory (streamarena.h). On the PSP-1000 the streaming loads and lets go of hundreds of
// models a minute; from the same heap as the game's long-lived data (peds, cars, tasks, RenderWare's objects, the
// cutscenes' animations) its blocks were left as gaps between those, and the heap was cut into pieces: 4.9 MB free
// with the largest piece 105 KB after the first cutscene, and the next cutscene's 171 KB refused (the game exited).
// In an area of its own, what a dropped model leaves is filled by the next model, and the heap keeps its large pieces.
//
// The allocator: blocks with a 16-byte header (the size of the block before, for merging, and its own size with a
// used bit), free blocks in 32 lists by the power of two of their size, the best fit taken (the smallest block that
// fits, from the first list that has one) for anything over 8 KB, and the highest block that fits for anything
// smaller, the rest split off, and a freed block merged with free neighbours. A semaphore guards it: the main thread
// allocates in it, and anything may free into it.
//
// (It took the first block that fitted, from the front of its list, the last one freed: a model's small pieces
// (frames, atomics, materials, a small texture) were cut out of whatever large piece was freed last, and left in its
// middle when the rest of that model went. A PSP-1000's log after 8 minutes of driving: 650-3000 KB free in the area,
// the largest piece 24-65 KB, and loads spilling into the heap with 345 KB free there. The best fit keeps the large
// pieces for what needs them, and the small pieces gather at the area's top end, out of the large pieces' way. In a
// simulation of models (one large piece and a few small ones each, loaded and let go of at random, the area kept 90%
// full) the allocations that found no room fell by 42% and the largest free piece grew by a quarter; with models of
// smaller pieces, by 91% and 2.2 times. The best fit alone gave 6% and 5%)
#include "streamarena.h"
#include <pspkernel.h>
#include <stdint.h>
#include <string.h>

extern "C" void *__real_memalign(size_t align, size_t size);

volatile int pspArenaDepth;
volatile unsigned int pspArenaLoadSerial;
volatile unsigned int pspArenaToHeap, pspHeapToArena;
volatile int pspArenaLongLived;
volatile unsigned int pspArenaLongBlocks, pspArenaLongKB;

namespace {

const uint32_t kHeader = 16;
const uint32_t kMinBlock = 32;
const uint32_t kUsed = 1;
const int kBins = 32;

struct Block
{
    uint32_t prevSize;  // the block before's size (0 for the first)
    uint32_t size;      // with the header; bit 0: used
    int32_t owner;      // a used block's: the streaming's index of the model it was loaded for (-1 none)
    int32_t cost;       // pspArenaFindWindow's, while it looks
};
struct Links  // in a free block's payload
{
    Block *next, *prev;
};

// the area's regions: the heap's block, and the PSP's volatile 4 MB when it could be had (pspArenaAddRegion). A
// region's first block has prevSize 0 and its last is a used sentinel, so nothing merges across regions
const int kRegions = 2;
uint8_t *regionBase[kRegions], *regionEnd[kRegions];
int numRegions;
bool heapRegion;
uint8_t *base;  // the first region's (non-null: the area exists)
uint32_t arenaBytes, freeBytes;
Block *bins[kBins];
SceUID lock = -1;
SceUID arenaThread = -1;
// the model each nested streaming load is for (pspArenaEnterOwner): its blocks are tagged with it
const int kOwnerDepth = 8;
int ownerStack[kOwnerDepth];

inline uint32_t SizeOf(const Block *b) { return b->size & ~15u; }
inline bool IsUsed(const Block *b) { return (b->size & kUsed) != 0; }
inline Block *NextOf(Block *b) { return (Block *)((uint8_t *)b + SizeOf(b)); }
inline Block *PrevOf(Block *b) { return (Block *)((uint8_t *)b - b->prevSize); }
inline Links *LinksOf(Block *b) { return (Links *)((uint8_t *)b + kHeader); }
inline Block *HeaderOf(const void *p) { return (Block *)((uint8_t *)p - kHeader); }

int BinOf(uint32_t size)
{
    int b = 31 - __builtin_clz(size) - 5;
    return b < 0 ? 0 : (b >= kBins ? kBins - 1 : b);
}

void Insert(Block *b)
{
    int i = BinOf(SizeOf(b));
    Links *l = LinksOf(b);
    l->prev = NULL;
    l->next = bins[i];
    if (bins[i])
        LinksOf(bins[i])->prev = b;
    bins[i] = b;
}

void Unlink(Block *b)
{
    int i = BinOf(SizeOf(b));
    Links *l = LinksOf(b);
    if (l->prev)
        LinksOf(l->prev)->next = l->next;
    else
        bins[i] = l->next;
    if (l->next)
        LinksOf(l->next)->prev = l->prev;
}

// a block's size and state, and the next block's note of it
void SetBlock(Block *b, uint32_t size, bool used)
{
    b->size = size | (used ? kUsed : 0);
    NextOf(b)->prevSize = size;
}

void Lock()
{
    if (lock >= 0)
        sceKernelWaitSema(lock, 1, NULL);
}
void Unlock()
{
    if (lock >= 0)
        sceKernelSignalSema(lock, 1);
}

void *AllocLocked(size_t size, size_t align)
{
    if (align < 16)
        align = 16;
    if (size > 0x7fffffff)
        return NULL;
    uint32_t need = (((uint32_t)size + 15) & ~15u) + kHeader;
    if (need < kMinBlock)
        need = kMinBlock;
    uint32_t want = need + (align > 16 ? (uint32_t)align + kMinBlock : 0);
    // a block every load shares (pspArenaLongLived): no load's, at the very top with the small ones, out of the way
    // of the models' pieces (in the heap they took 0.5-1.5 MB of it, which then had 316 KB free)
    bool longLived = pspArenaLongLived > 0 && align <= 16;
    bool small = longLived || (need <= 8 * 1024 && align <= 16);
    Block *found = NULL;
    if (small) {
        // the highest free block that fits, in any list from its own up
        for (int i = BinOf(want); i < kBins; i++)
            for (Block *b = bins[i]; b; b = LinksOf(b)->next)
                if (SizeOf(b) >= want && (!found || (uintptr_t)b > (uintptr_t)found))
                    found = b;
    } else {
        // the best fit: a list holds the sizes from one power of two to the next, so the smallest that fits in the
        // first list with one is the smallest of all; of the same size, the lowest
        for (int i = BinOf(want); i < kBins && !found; i++)
            for (Block *b = bins[i]; b; b = LinksOf(b)->next) {
                uint32_t sz = SizeOf(b);
                if (sz < want)
                    continue;
                if (!found || sz < SizeOf(found) || (sz == SizeOf(found) && (uintptr_t)b < (uintptr_t)found))
                    found = b;
                if (sz == want)
                    break;
            }
    }
    if (!found)
        return NULL;
    Unlink(found);
    freeBytes -= SizeOf(found);
    Block *b = found;
    if (align > 16) {
        // the payload moved up to the alignment; what's before it a free block of its own
        uintptr_t payload = ((uintptr_t)b + kHeader + align - 1) & ~(uintptr_t)(align - 1);
        uint32_t gap = (uint32_t)(payload - kHeader - (uintptr_t)b);
        if (gap && gap < kMinBlock)
            gap += (uint32_t)align;
        if (gap) {
            uint32_t total = SizeOf(b);
            Block *moved = (Block *)((uint8_t *)b + gap);
            SetBlock(b, gap, false);
            SetBlock(moved, total - gap, false);
            Insert(b);
            freeBytes += gap;
            b = moved;
        }
    }
    uint32_t have = SizeOf(b);
    int32_t owner = (!longLived && pspArenaDepth > 0 && pspArenaDepth <= kOwnerDepth &&
                     sceKernelGetThreadId() == arenaThread)
                        ? ownerStack[pspArenaDepth - 1]
                        : -1;
    if (longLived && have - need >= kMinBlock) {
        // from the free block's top end
        SetBlock(b, have - need, false);
        Insert(b);
        freeBytes += have - need;
        b = NextOf(b);
        SetBlock(b, need, true);
        b->owner = owner;
        return (uint8_t *)b + kHeader;
    }
    b->owner = owner;
    if (have - need >= kMinBlock) {
        SetBlock(b, need, true);
        Block *rest = NextOf(b);
        SetBlock(rest, have - need, false);
        Insert(rest);
        freeBytes += have - need;
    } else
        SetBlock(b, have, true);
    return (uint8_t *)b + kHeader;
}

// a region of memory made one free block (its first) and a used sentinel at its end
bool AddRegion(uint8_t *p, size_t bytes)
{
    bytes &= ~(size_t)15;
    if (numRegions >= kRegions || bytes < 256 * 1024)
        return false;
    if (lock < 0)
        lock = sceKernelCreateSema("stream arena", 0, 1, 1, NULL);
    Lock();
    regionBase[numRegions] = p;
    regionEnd[numRegions] = p + bytes;
    numRegions++;
    if (!base)
        base = p;
    arenaBytes += (uint32_t)bytes;
    Block *first = (Block *)p;
    Block *sentinel = (Block *)(p + bytes - kHeader);
    uint32_t firstSize = (uint32_t)((uint8_t *)sentinel - p);
    first->prevSize = 0;
    first->size = firstSize;
    sentinel->prevSize = firstSize;
    sentinel->size = 0 | kUsed;
    Insert(first);
    freeBytes += firstSize;
    Unlock();
    return true;
}

}  // namespace

extern "C" {

int pspArenaInit(size_t bytes)
{
    // the heap's block, made once (the volatile region, added before, doesn't count)
    if (heapRegion)
        return 1;
    bytes &= ~(size_t)15;
    if (bytes < 256 * 1024)
        return 0;
    void *p = __real_memalign(64, bytes);
    if (!p)
        return 0;
    if (!AddRegion((uint8_t *)p, bytes))
        return 0;
    heapRegion = true;
    return 1;
}

int pspArenaAddRegion(void *p, size_t bytes)
{
    return AddRegion((uint8_t *)p, bytes) ? 1 : 0;
}

int pspArenaActive(void) { return base != NULL; }

void pspArenaEnterOwner(int owner)
{
    if (pspArenaDepth < kOwnerDepth)
        ownerStack[pspArenaDepth] = owner;
    if (pspArenaDepth++ == 0) {
        arenaThread = sceKernelGetThreadId();
        pspArenaLoadSerial++;
    }
}

void pspArenaEnter(void) { pspArenaEnterOwner(-1); }

void pspArenaLeave(void)
{
    if (pspArenaDepth > 0)
        pspArenaDepth--;
}

// the area's for this allocation: a streaming load under way on this thread
int pspArenaWanted(void)
{
    return base && pspArenaDepth > 0 && sceKernelGetThreadId() == arenaThread;
}

void *pspArenaAlloc(size_t size, size_t align)
{
    if (!base)
        return NULL;
    Lock();
    void *p = AllocLocked(size ? size : 1, align);
    Unlock();
    return p;
}

int pspArenaOwns(const void *p)
{
    for (int i = 0; i < numRegions; i++)
        if ((const uint8_t *)p >= regionBase[i] && (const uint8_t *)p < regionEnd[i])
            return 1;
    return 0;
}

void pspArenaFree(void *p)
{
    if (!p)
        return;
    Lock();
    Block *b = HeaderOf(p);
    uint32_t size = SizeOf(b);
    freeBytes += size;
    Block *next = NextOf(b);
    if (!IsUsed(next)) {
        Unlink(next);
        size += SizeOf(next);
    }
    if (b->prevSize) {  // (a region's first block has none)
        Block *prev = PrevOf(b);
        if (!IsUsed(prev)) {
            Unlink(prev);
            size += SizeOf(prev);
            b = prev;
        }
    }
    SetBlock(b, size, false);
    Insert(b);
    Unlock();
}

size_t pspArenaUsable(const void *p)
{
    return SizeOf(HeaderOf(p)) - kHeader;
}

// The cheapest run of neighbouring blocks, free or used by models cost() says may go (>= 0; < 0 may not), whose
// sizes add up to bytes: the models in it, each once, go into owners. A full area is in pieces between models that
// stay: letting go of the least used ones anywhere (RemoveLeastUsedModel) seldom joins two pieces, and it went on
// letting go, the models in view among them, while 2-4 MB were free in pieces of 40-60 KB
int pspArenaFindWindow(unsigned int bytes, int (*cost)(int owner, void *ctx), void *ctx, int *owners, int maxOwners)
{
    if (!base || maxOwners <= 0)
        return -1;
    Lock();
    Block *bestFirst = NULL, *bestLast = NULL;
    long bestCost = 0x7fffffff;
    uint32_t bestBytes = 0;
    for (int r = 0; r < numRegions; r++) {
        Block *first = (Block *)regionBase[r];
        Block *end = (Block *)(regionEnd[r] - kHeader);  // the sentinel
        uint32_t sum = 0;
        long sumCost = 0;
        for (Block *b = first; b < end; b = NextOf(b)) {
            int c = 0;
            if (IsUsed(b)) {
                c = cost(b->owner, ctx);
                if (c < 0) {
                    first = NextOf(b);  // the run starts again after a block that stays
                    sum = 0;
                    sumCost = 0;
                    continue;
                }
            }
            b->cost = c;
            sum += SizeOf(b);
            sumCost += c;
            while (sum >= bytes) {
                if (sumCost < bestCost || (sumCost == bestCost && sum < bestBytes)) {
                    bestCost = sumCost;
                    bestBytes = sum;
                    bestFirst = first;
                    bestLast = b;
                }
                sum -= SizeOf(first);
                sumCost -= IsUsed(first) ? first->cost : 0;
                first = NextOf(first);
            }
        }
    }
    int n = 0;
    if (bestFirst) {
        for (Block *b = bestFirst;; b = NextOf(b)) {
            if (IsUsed(b)) {
                int k = 0;
                while (k < n && owners[k] != b->owner)
                    k++;
                if (k == n && n < maxOwners)
                    owners[n++] = b->owner;
            }
            if (b == bestLast)
                break;
        }
    }
    Unlock();
    return bestFirst ? n : -1;
}

int pspArenaSizeKB(void) { return (int)(arenaBytes / 1024); }
int pspArenaFreeKB(void) { return (int)(freeBytes / 1024); }

// the free pieces: how many, and how many of 64 KB or more (the log's streaming area line)
void pspArenaPieces(int *pieces, int *large)
{
    *pieces = *large = 0;
    if (!base)
        return;
    Lock();
    for (int i = 0; i < kBins; i++)
        for (Block *b = bins[i]; b; b = LinksOf(b)->next) {
            (*pieces)++;
            if (SizeOf(b) >= 64 * 1024)
                (*large)++;
        }
    Unlock();
}

void pspArenaCensus(struct PspArenaCensus *c, int (*isLoaded)(int owner))
{
    memset(c, 0, sizeof(*c));
    for (int i = 0; i < 4; i++)
        c->goneOwners[i] = -1;
    if (!base)
        return;
    // the gone models' blocks added up by model (the first 64 met)
    const int kGone = 64;
    int goneOwner[kGone];
    uint32_t goneBytes[kGone];
    int gone = 0;
    Lock();
    unsigned int bytes[3] = {0, 0, 0}, freeBytesBy[5] = {0, 0, 0, 0, 0};
    for (int r = 0; r < numRegions; r++) {
        Block *end = (Block *)(regionEnd[r] - kHeader);  // the sentinel
        bool prevFree = false;
        for (Block *b = (Block *)regionBase[r]; b < end; b = NextOf(b)) {
            uint32_t sz = SizeOf(b);
            if (!IsUsed(b)) {
                int k = sz < 1024 ? 0 : sz < 4096 ? 1 : sz < 16384 ? 2 : sz < 65536 ? 3 : 4;
                c->freePieces[k]++;
                freeBytesBy[k] += sz;
                prevFree = true;
                continue;
            }
            int k = b->owner < 0 ? 0 : isLoaded(b->owner) ? 1 : 2;
            c->blocks[k]++;
            bytes[k] += sz;
            Block *next = NextOf(b);
            if (sz <= 4096 && prevFree && next < end && !IsUsed(next))
                c->islands[k]++;
            if (k == 2) {
                int j = 0;
                while (j < gone && goneOwner[j] != b->owner)
                    j++;
                if (j == gone && gone < kGone) {
                    goneOwner[gone] = b->owner;
                    goneBytes[gone++] = 0;
                }
                if (j < gone)
                    goneBytes[j] += sz;
            }
            prevFree = false;
        }
    }
    Unlock();
    for (int t = 0; t < 4; t++) {
        int best = -1;
        for (int j = 0; j < gone; j++)
            if (goneBytes[j] && (best < 0 || goneBytes[j] > goneBytes[best]))
                best = j;
        if (best < 0)
            break;
        c->goneOwners[t] = goneOwner[best];
        c->goneOwnerKB[t] = (goneBytes[best] + 1023) / 1024;
        goneBytes[best] = 0;
    }
    for (int k = 0; k < 3; k++)
        c->kb[k] = bytes[k] / 1024;
    for (int k = 0; k < 5; k++)
        c->freeKB[k] = freeBytesBy[k] / 1024;
}

int pspArenaLargestKB(void)
{
    if (!base)
        return 0;
    Lock();
    uint32_t largest = 0;
    for (int i = kBins - 1; i >= 0 && !largest; i--)
        for (Block *b = bins[i]; b; b = LinksOf(b)->next)
            if (SizeOf(b) > largest)
                largest = SizeOf(b);
    Unlock();
    return largest > kHeader ? (int)((largest - kHeader) / 1024) : 0;
}

}  // extern "C"
