#include <rwcore.h>

#include "baerr.h"
#include "resmem.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/baresour.c#1 $";

/* PC's resources arena is a heap of its own (resmem), made at the arena's size, where Android's entries come from
   RwMalloc. The SDK's baresour.obj (rwcore.lib, stamped 48 build 9044) has the same bytes as the game, so the
   differences in the drafts below are that compiler's against cl 13.00.9466 */

RwModuleInfo resourcesModule;

#ifdef PLATFORM_PSP
/* the PSP's log: the most the entries held, and the ones still in use freed for room (each made again when next
   drawn) */
RwUInt32 gPspArenaPeakBytes, gPspArenaEvictions;

/* the arena now: the entries' bytes, the heap's used and free bytes (with the blocks' headers) and its largest free
   block */
void pspRwArenaStats(RwUInt32 *entries, RwUInt32 *used, RwUInt32 *freeBytes, RwUInt32 *largestFree)
{
    RwUInt32 largestUsed, smallestUsed, smallestFree;
    *entries = RWRESOURCESGLOBAL(res.currentSize);
    *used = *freeBytes = *largestFree = 0;
    if (RWRESOURCESGLOBAL(res.memHeap))
        _rwResHeapGetStats(RWRESOURCESGLOBAL(res.memHeap), used, freeBytes, &largestUsed, largestFree, &smallestUsed,
                           &smallestFree);
}
#endif

/* PC's makes the arena's heap here, at the size it's given, where Android's only sets the lists up */
static rwResources *ResourcesInit(rwResources *res, RwUInt32 size)
{
    if (size > 0)
    {
        res->memHeap = RwMalloc(size, rwID_RESOURCESMODULE | rwMEMHINTDUR_GLOBAL);
        if (!res->memHeap)
        {
            RWERRORCORE((E_RW_NOMEM, size));
            return NULL;
        }

        if (!_rwResHeapInit(res->memHeap, size))
        {
            RwFree(res->memHeap);
            RWERRORCORE((E_RW_INSUFFICIENTRESOURCES, 0));
            return NULL;
        }
    }
    else
    {
        res->memHeap = NULL;
    }

    rwLinkListInitialize(&res->entriesA);
    rwLinkListInitialize(&res->entriesB);
    res->usedEntries = &res->entriesA;
    res->freeEntries = &res->entriesB;
    res->maxSize = size;
    res->currentSize = 0;
    res->reusageSize = 0;

    return res;
}

/* _rwResourcesOpen (807c90), _rwResourcesClose (807d80) and RwResourcesFreeResEntry, from Android's baresour.cpp, are
   filed under #374's chunk (babinfrm.cpp). RwResourcesFreeResEntry is here as the functions below inline it */

void *_rwResourcesOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    RwUInt32 arenaSize;

    resourcesModule.globalsOffset = offset;

    arenaSize = RWSRCGLOBAL(resArenaInitSize);

    if (!ResourcesInit(&RWRESOURCESGLOBAL(res), arenaSize))
    {
        return NULL;
    }

    resourcesModule.numInstances++;

    return instance;
}

void *_rwResourcesClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwResourcesEmptyArena();

    _rwResHeapClose(RWRESOURCESGLOBAL(res.memHeap));
    RwFree(RWRESOURCESGLOBAL(res.memHeap));
    RWRESOURCESGLOBAL(res.memHeap) = NULL;

    resourcesModule.numInstances--;

    return instance;
}

RwBool RwResourcesFreeResEntry(RwResEntry *entry)
{
    if (entry->destroyNotify)
    {
        entry->destroyNotify(entry);
    }

    if (entry->ownerRef)
    {
        *entry->ownerRef = NULL;
    }

    /* an entry in a list is in the arena's heap */
    if (entry->link.next)
    {
        rwLinkListRemoveLLLink(&entry->link);
        RWRESOURCESGLOBAL(res.currentSize) -= entry->size;
        _rwResHeapFree(entry);
    }
    else
    {
        RwFree(entry);
    }

    return TRUE;
}

/* The free list is initialised again at the end of each arm, and the used list read first: VC6 then reloads
   RwEngineInstance and the offset where the paths join, as the original does */
void _rwResourcesPurge(void)
{
    RwLinkList *freeEntries, *usedEntries;

    usedEntries = RWRESOURCESGLOBAL(res.usedEntries);
    freeEntries = RWRESOURCESGLOBAL(res.freeEntries);

    /* move the free entries to the end of the used list, then swap the lists: everything ends up free again */
    if (!rwLinkListEmpty(freeEntries))
    {
        if (rwLinkListEmpty(usedEntries))
        {
            usedEntries->link.next = freeEntries->link.next;
            usedEntries->link.next->prev = &usedEntries->link;
            usedEntries->link.prev = freeEntries->link.prev;
            usedEntries->link.prev->next = &usedEntries->link;

            rwLinkListInitialize(freeEntries);
        }
        else
        {
            RwLLLink *first, *last;

            last = usedEntries->link.prev;
            first = freeEntries->link.next;

            last->next = first;
            first->prev = last;

            last = freeEntries->link.prev;

            last->next = &usedEntries->link;
            usedEntries->link.prev = last;

            rwLinkListInitialize(freeEntries);
        }
    }

    RWRESOURCESGLOBAL(res.usedEntries) = freeEntries;
    RWRESOURCESGLOBAL(res.freeEntries) = usedEntries;
    RWRESOURCESGLOBAL(res.reusageSize) = 0;
}

RwResEntry *RwResourcesAllocateResEntry(void *owner, RwResEntry **ownerRef, RwInt32 size,
                                        RwResEntryDestroyNotify destroyNotify)
{
    RwResEntry *entry;
    RwBool exhaustedOptions = FALSE;

    while (!exhaustedOptions)
    {
        RwLLLink *end, *cur;

        entry = (RwResEntry *)_rwResHeapAlloc(RWRESOURCESGLOBAL(res.memHeap), sizeof(RwResEntry) + size);

        if (entry)
        {
            rwLinkListAddLLLink(RWRESOURCESGLOBAL(res.usedEntries), &entry->link);
            entry->owner = owner;
            entry->size = size;
            entry->ownerRef = ownerRef;
            entry->destroyNotify = destroyNotify;
            RWRESOURCESGLOBAL(res.currentSize) += size;
#ifdef PLATFORM_PSP
            if (RWRESOURCESGLOBAL(res.currentSize) > gPspArenaPeakBytes)
                gPspArenaPeakBytes = RWRESOURCESGLOBAL(res.currentSize);
#endif

            if (ownerRef)
            {
                *ownerRef = entry;
            }

            return entry;
        }

        cur = rwLinkListGetLastLLLink(RWRESOURCESGLOBAL(res.freeEntries));
        end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.freeEntries));
        if (cur != end)
        {
            entry = rwLLLinkGetData(cur, RwResEntry, link);
            RwResourcesFreeResEntry(entry);
        }
        else
        {
            cur = rwLinkListGetLastLLLink(RWRESOURCESGLOBAL(res.usedEntries));
            end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.usedEntries));
            if (cur != end)
            {
                entry = rwLLLinkGetData(cur, RwResEntry, link);
                RWRESOURCESGLOBAL(res.reusageSize) += entry->size;
#ifdef PLATFORM_PSP
                gPspArenaEvictions++;
#endif
                RwResourcesFreeResEntry(entry);
            }
            else
            {
                exhaustedOptions = TRUE;
            }
        }
    }

    if (ownerRef)
    {
        *ownerRef = NULL;
    }

    RWERRORCORE((E_RW_INSUFFICIENTRESOURCES, size));
    return NULL;
}

RwBool RwResourcesSetArenaSize(RwUInt32 size)
{
    rwResources *res;

    if (!resourcesModule.numInstances)
    {
        RWSRCGLOBAL(resArenaInitSize) = size;
        return TRUE;
    }

    res = &RWRESOURCESGLOBAL(res);

    res->maxSize = size;

    /* empty the arena and make its heap again at the new size */
    RwResourcesEmptyArena();
    _rwResHeapClose(res->memHeap);
    RwFree(res->memHeap);

    res->memHeap = RwMalloc(size, rwID_RESOURCESMODULE | rwMEMHINTDUR_EVENT);
    if (!res->memHeap)
    {
        res->maxSize = 0;
        RWERRORCORE((E_RW_NOMEM, size));
        return FALSE;
    }

    if (!_rwResHeapInit(res->memHeap, size))
    {
        RwFree(res->memHeap);
        RWERRORCORE((E_RW_INSUFFICIENTRESOURCES, 0));
        return FALSE;
    }

    return TRUE;
}

RwInt32 RwResourcesGetArenaSize(void)
{
    return RWRESOURCESGLOBAL(res.maxSize);
}

RwInt32 RwResourcesGetArenaUsage(void)
{
    RwLLLink *cur, *end;
    RwInt32 usage = RWRESOURCESGLOBAL(res.reusageSize);

    cur = rwLinkListGetFirstLLLink(RWRESOURCESGLOBAL(res.usedEntries));
    end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.usedEntries));
    while (cur != end)
    {
        RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

        usage += entry->size;
        cur = rwLLLinkGetNext(cur);
    }

    return usage;
}

RwBool RwResourcesEmptyArena(void)
{
    RwLLLink *cur, *end;

    rwLinkListGetLastLLLink(&RWRESOURCESGLOBAL(res.entriesA))->next =
        rwLinkListGetFirstLLLink(&RWRESOURCESGLOBAL(res.entriesB));

    cur = rwLinkListGetFirstLLLink(&RWRESOURCESGLOBAL(res.entriesA));
    end = rwLinkListGetTerminator(&RWRESOURCESGLOBAL(res.entriesB));

    while (cur != end)
    {
        RwResEntry *entry = rwLLLinkGetData(cur, RwResEntry, link);

        cur = rwLLLinkGetNext(cur);
        RwResourcesFreeResEntry(entry);
    }

    rwLinkListInitialize(&RWRESOURCESGLOBAL(res.entriesA));
    rwLinkListInitialize(&RWRESOURCESGLOBAL(res.entriesB));
    RWRESOURCESGLOBAL(res.reusageSize) = 0;

    return TRUE;
}

#ifdef PLATFORM_PSP
RwBool pspRwArenaEvictOldest(void)
{
    RwLLLink *cur = rwLinkListGetLastLLLink(RWRESOURCESGLOBAL(res.freeEntries));
    RwLLLink *end = rwLinkListGetTerminator(RWRESOURCESGLOBAL(res.freeEntries));
    if (cur != end)
    {
        RwResourcesFreeResEntry(rwLLLinkGetData(cur, RwResEntry, link));
        return TRUE;
    }
    return FALSE;
}
#endif
