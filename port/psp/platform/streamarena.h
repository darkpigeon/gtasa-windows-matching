// The streaming's own area of memory (streamarena.cpp): one block taken from the heap when the streaming's budget is
// worked out, from which the models, textures, collision, animations and scripts the streaming loads are allocated.
// The rest of the game allocates from the heap as before; either overflows into the other when it's full.
#ifndef PSP_STREAMARENA_H
#define PSP_STREAMARENA_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// made once (later calls keep the first area): bytes of the heap. false if the heap couldn't give them
int pspArenaInit(size_t bytes);
int pspArenaActive(void);
// another region for the area (the PSP's volatile 4 MB, main_psp.cpp): before or after pspArenaInit
int pspArenaAddRegion(void *p, size_t bytes);
// on the main thread inside a streaming load (pspArenaEnter/Leave, streaming.cpp): allocations go to the area
extern volatile int pspArenaDepth;
extern volatile unsigned int pspArenaLoadSerial;  // counts the streaming loads (pspArenaEnter at depth 0)
void pspArenaEnter(void);
void pspArenaEnterOwner(int owner);  // the same, for this model (the streaming's index): its blocks are tagged with it
void pspArenaLeave(void);
int pspArenaWanted(void);  // this allocation is the area's (a streaming load under way on this thread)
// above 0: an allocation every load shares (RenderWare's free lists' blocks, bamemory.c: every load's textures,
// rasters, materials and atomics live in them, so they outlive the one that grew them): no load's, and at the area's top
// with the small blocks, not among the models' pieces. With how many were grown in loads, for the log
extern volatile int pspArenaLongLived;
extern volatile unsigned int pspArenaLongBlocks, pspArenaLongKB;

void *pspArenaAlloc(size_t size, size_t align);  // NULL when it has no room
int pspArenaOwns(const void *p);
void pspArenaFree(void *p);
size_t pspArenaUsable(const void *p);

// KB: the area's size, what's free in it, its largest free piece
int pspArenaSizeKB(void);
int pspArenaFreeKB(void);
int pspArenaLargestKB(void);
void pspArenaPieces(int *pieces, int *large);
// the cheapest run of neighbouring blocks adding up to bytes, free or of models cost(owner) >= 0 allows: those models,
// each once, in owners; -1 when there's none (streamarena.cpp)
int pspArenaFindWindow(unsigned int bytes, int (*cost)(int owner, void *ctx), void *ctx, int *owners, int maxOwners);
// what holds the area (the log's "streaming area holds" line): its used blocks by whose they are (no streaming load's;
// a load's whose model is still loaded; a load's whose model has gone, which should never be), the small ones among
// them alone between free pieces (what keeps two free pieces from joining), a few gone models' indices, and the free
// pieces by size (under 1, 4, 16, 64 KB, and more)
struct PspArenaCensus
{
    unsigned int blocks[3], kb[3];   // 0 no load's, 1 a loaded model's, 2 a gone model's
    unsigned int islands[3];         // of them, blocks of 4 KB or less with free pieces on both sides
    int goneOwners[4];               // the gone models holding the most (-1 none), and their KB
    unsigned int goneOwnerKB[4];
    unsigned int freePieces[5], freeKB[5];
};
void pspArenaCensus(struct PspArenaCensus *c, int (*isLoaded)(int owner));
// counts for the log: allocations that didn't fit and went to the heap, and the heap's that went to the area
extern volatile unsigned int pspArenaToHeap, pspHeapToArena;

#ifdef __cplusplus
}

struct PspArenaScope
{
    PspArenaScope() { pspArenaEnter(); }
    explicit PspArenaScope(int owner) { pspArenaEnterOwner(owner); }
    ~PspArenaScope() { pspArenaLeave(); }
};
#endif

#endif
