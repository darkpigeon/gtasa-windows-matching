#include <rwcore.h>

#include <string.h>

#include "baerr.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/balist.c#1 $";

/* RwSList and the _rwSList functions' declarations come from rwplcore.h */

/* a new list's room, in entries, and its growth when full: by its size over this */
#define rwSLISTINITIALSIZE 20  /* real name unknown */
#define rwSLISTGROWTHDIVISOR 4  /* real name unknown */

RwSList *_rwSListCreate(RwInt32 size, RwUInt32 hint)
{
    RwSList *sList;

    /* PC allocates the list itself for the event, whatever hint says, and its elements as resizable */
    sList = (RwSList *)RwMalloc(sizeof(RwSList), rwMEMHINTDUR_EVENT);
    if (sList == NULL)
    {
        RWERRORCORE((E_RW_NOMEM, sizeof(RwSList)));
        return NULL;
    }

    /* room for 20 entries to start with; the list grows by a quarter when it fills up */
    sList->numElementsFilled = 0;
    sList->numElementsAlloced = rwSLISTINITIALSIZE;
    sList->entrySize = size;

    sList->listElements = (RwUInt8 *)RwMalloc(size * rwSLISTINITIALSIZE, hint | rwMEMHINTFLAG_RESIZABLE);
    if (sList->listElements == NULL)
    {
        RWERRORCORE((E_RW_NOMEM, sList->numElementsAlloced * sList->entrySize));
        RwFree(sList);
        return NULL;
    }

    return sList;
}

void _rwSListEmpty(RwSList *sList)
{
    sList->numElementsFilled = 0;
}

void *_rwSListGetNewEntry(RwSList *sList, RwUInt32 hint)
{
    void *pData;

    if (sList->numElementsFilled >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(
            sList->listElements,
            (sList->numElementsAlloced + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) * sList->entrySize, hint);
        if (cpNew == NULL)
        {
            RWERRORCORE((E_RW_NOMEM,
                         (sList->numElementsAlloced + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) *
                             sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced += sList->numElementsAlloced / rwSLISTGROWTHDIVISOR;
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled++;

    return pData;
}

void *_rwSListGetNewEntries(RwSList *sList, RwInt32 count, RwUInt32 hint)
{
    void *pData;

    if ((sList->numElementsFilled + count) >= sList->numElementsAlloced)
    {
        RwUInt8 *cpNew;

        cpNew = (RwUInt8 *)RwRealloc(
            sList->listElements,
            (sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) * sList->entrySize,
            hint);
        if (cpNew == NULL)
        {
            RWERRORCORE(
                (E_RW_NOMEM,
                 (sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR)) *
                     sList->entrySize));
            return NULL;
        }

        sList->listElements = cpNew;
        sList->numElementsAlloced =
            sList->numElementsAlloced + count + (sList->numElementsAlloced / rwSLISTGROWTHDIVISOR);
    }

    pData = &sList->listElements[sList->numElementsFilled * sList->entrySize];
    sList->numElementsFilled += count;

    return pData;
}

RwBool _rwSListDestroyEntry(RwSList *sList, RwInt32 entry)
{
    RwInt32 nAfter;
    RwUInt8 *listElements;

    /* move the entries after this one down by one */
    nAfter = sList->numElementsFilled - entry - 1;
    listElements = &sList->listElements[sList->entrySize * entry];

    while (nAfter > 0)
    {
        memcpy(listElements, listElements + sList->entrySize, sList->entrySize);
        listElements += sList->entrySize;
        nAfter--;
    }

    sList->numElementsFilled--;

    return TRUE;
}

void _rwSListDestroyEndEntries(RwSList *sList, RwInt32 amount)
{
    sList->numElementsFilled -= amount;
}

void *_rwSListGetArray(RwSList *sList)
{
    if (sList->numElementsFilled)
    {
        return sList->listElements;
    }

    return NULL;
}

RwBool _rwSListReleaseArray(RwSList *sList)
{
    return TRUE;
}

RwBool _rwSListDestroy(RwSList *sList)
{
    if (sList->listElements && sList->numElementsAlloced)
    {
        RwFree(sList->listElements);
        sList->listElements = NULL;
        sList->numElementsAlloced = 0;
    }

    RwFree(sList);

    return TRUE;
}

RwBool _rwSListDestroyArray(RwUInt8 *array)
{
    RwFree(array);

    return TRUE;
}

RwInt32 _rwSListGetNumEntries(const RwSList *sList)
{
    return sList->numElementsFilled;
}

void *_rwSListToArray(RwSList *sList)
{
    RwUInt8 *cpNew = NULL;

    if (sList->numElementsFilled)
    {
        cpNew = sList->listElements;
    }
    else
    {
        if (sList->listElements)
        {
            RwFree(sList->listElements);
            sList->listElements = NULL;
            /* cpNew is already NULL, and the game clears it again here (#496): the second xor edi, edi is this
               statement, a definition of cpNew in this block in VC6's allocator log, which VC6 doesn't make up.
               Android's cpNew = NULL at the start of the else is 34 bytes off, without this one 19 */
            cpNew = NULL;
        }
    }

    RwFree(sList);

    return cpNew;
}

void *_rwSListGetEntry(RwSList *sList, RwInt32 entry)
{
    return &sList->listElements[sList->entrySize * entry];
}

void *_rwSListGetBegin(RwSList *sList)
{
    return sList->listElements;
}

void *_rwSListGetEnd(RwSList *sList)
{
    return &sList->listElements[sList->entrySize * sList->numElementsFilled];
}
