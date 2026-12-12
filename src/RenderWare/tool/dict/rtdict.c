#include <rwcore.h>
#include <rpcriter.h>
#include <rtdict.h>
/* RWERROR: rpdbgerr.h's release one, with the dictionary toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes (a path but no revision) */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/uvanim/dict.c";

/* The dictionary toolkit (the SDK's tool/dict/rtdict.obj in rtdict.lib, which has the game's bytes). Its functions were
   filed under rtbmp's chunk (#355), as they follow rtbmp.obj in the game. */

typedef union _rwPtrDictEntry _rwPtrDictEntry;
union _rwPtrDictEntry
{
    RtDictEntryType ptrEntry;
    RtDictEntryConstType constptrEntry;
};

typedef union _rwPtrDict _rwPtrDict;
union _rwPtrDict
{
    RtDict *ptrDict;
    const RtDict *constptrDict;
};

typedef struct BinaryDict BinaryDict;
struct BinaryDict
{
    RwUInt32 size;
};

typedef struct Iterator Iterator;
struct Iterator
{
    void **cur;
    void **end;
};

/* the memory hint for a dictionary and its lists; the schema's list of dictionaries is rwMEMHINTDUR_GLOBAL */
#define rtDICTSLISTHINT rwMEMHINTDUR_EVENT

RtDictSchema *RtDictSchemaInit(RtDictSchema *schema)
{
    schema->dictionaries = _rwSListCreate(sizeof(RtDict *), schema->dictChunkType | rwMEMHINTDUR_GLOBAL);
    if (schema->dictionaries == NULL)
        return NULL;
    schema->current = NULL;
    return schema;
}

RwBool RtDictSchemaDestruct(RtDictSchema *schema)
{
    _rwSListDestroy(schema->dictionaries);
    return TRUE;
}

RtDict *RtDictSchemaCreateDict(RtDictSchema *schema)
{
    RtDict *dict;
    RwUInt32 size = sizeof(RtDict);

    dict = (RtDict *)RwMalloc(size, schema->dictChunkType | rtDICTSLISTHINT);
    if (dict == NULL)
    {
        RWERROR((E_RW_NOMEM, size));
        return NULL;
    }

    if (_rtDictSchemaInitDict(schema, dict) == NULL)
    {
        RwFree(dict);
        return NULL;
    }

    return dict;
}

RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict)
{
    RtDict **placeInSchemaDictList =
        (RtDict **)_rwSListGetNewEntry(schema->dictionaries, schema->dictChunkType | rtDICTSLISTHINT);

    if (placeInSchemaDictList == NULL)
        return NULL;

    *placeInSchemaDictList = dict;
    return schema;
}

RtDictSchema *RtDictSchemaRemoveDict(RtDictSchema *schema, RtDict *dict)
{
    RtDict **current = (RtDict **)_rwSListGetBegin(schema->dictionaries);
    RtDict **end = (RtDict **)_rwSListGetEnd(schema->dictionaries);

    while (current != end)
    {
        if (dict == *current)
        {
            /* the last dictionary takes the removed one's place */
            *current =
                *(RtDict **)_rwSListGetEntry(schema->dictionaries, _rwSListGetNumEntries(schema->dictionaries) - 1);
            _rwSListDestroyEndEntries(schema->dictionaries, 1);
            return schema;
        }
        current++;
    }

    return NULL;
}

RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema)
{
    return schema->current;
}

RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict)
{
    schema->current = dict;
    return schema;
}

RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict)
{
    dict->entries = _rwSListCreate(sizeof(RtDictEntryType), schema->dictChunkType | rtDICTSLISTHINT);
    if (dict->entries == NULL)
        return NULL;

    dict->schema = schema;

    if (RtDictSchemaAddDict(schema, dict) == NULL)
    {
        _rwSListDestroy(dict->entries);
        return NULL;
    }

    return dict;
}

RwBool _rtDictDestruct(RtDict *dict)
{
    Iterator iter;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        _rwPtrDictEntry ptrDictEntry;
        ptrDictEntry.ptrEntry = *iter.cur++;
        dict->schema->destroyCB(ptrDictEntry.ptrEntry);
    }

    _rwSListDestroy(dict->entries);
    return TRUE;
}

RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry)
{
    *(RtDictEntryType *)_rwSListGetNewEntry(dict->entries, dict->schema->dictChunkType | rtDICTSLISTHINT) = entry;
    dict->schema->addRefCB(entry);

    return (RtDictEntryType)dict;
}

RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name)
{
    Iterator iter;

    {
        RtDictEntryGetNameCallBack *getNameCB = dict->schema->getNameCB;

        iter.end = (void **)_rwSListGetEnd(dict->entries);
        iter.cur = (void **)_rwSListGetBegin(dict->entries);
        while (iter.cur != iter.end)
        {
            _rwPtrDictEntry ptrDictEntry;
            ptrDictEntry.ptrEntry = *iter.cur;
            if (rwstrcmp(getNameCB(ptrDictEntry.constptrEntry), name) == 0)
                return ptrDictEntry.ptrEntry;
            iter.cur++;
        }
    }

    return NULL;
}

/* returning in the loop, not breaking out of it: the original has a return of its own there */
const RtDict *RtDictForAllEntries(const RtDict *dict, RtDictEntryCallBack *callBack, void *data)
{
    Iterator iter;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        _rwPtrDictEntry ptrDictEntry;
        ptrDictEntry.ptrEntry = *iter.cur++;
        if (callBack(ptrDictEntry.ptrEntry, data) == NULL)
            return dict;
    }

    return dict;
}

RtDict *RtDictRemoveEntry(RtDict *dict, RtDictEntryType entry)
{
    Iterator iter;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        RtDictEntryType *dictEntry = (RtDictEntryType *)iter.cur;
        if (*dictEntry == entry)
        {
            dict->schema->destroyCB(*dictEntry);

            /* original bug: meant to move the last entry into the removed one's place (as RtDictSchemaRemoveDict
               does), this stores the address of the slot one past the last instead */
            *dictEntry = _rwSListGetEntry(dict->entries, _rwSListGetNumEntries(dict->entries));
            _rwSListDestroyEndEntries(dict->entries, 1);
            return dict;
        }
        iter.cur++;
    }

    return NULL;
}

RwBool RtDictDestroy(RtDict *dict)
{
    if (dict == dict->schema->current)
        dict->schema->current = NULL;

    RtDictSchemaRemoveDict(dict->schema, dict);
    _rtDictDestruct(dict);

    RwFree(dict);

    return TRUE;
}

RwUInt32 RtDictStreamGetSize(const RtDict *dict)
{
    RwUInt32 size = sizeof(BinaryDict) + rwCHUNKHEADERSIZE;
    Iterator iter;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        RtDictEntryConstType entry = *iter.cur;

        size += dict->schema->streamGetSizeCB(entry) + rwCHUNKHEADERSIZE;
        iter.cur++;
    }

    return size;
}

RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream)
{
    RwUInt32 size, version;
    BinaryDict binDict;
    RtDict *dict;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
        return NULL;

    if (version < schema->compatibilityVersion)
        return schema->streamReadCompatibilityCB(stream);

    if (!RwStreamRead(stream, &binDict, size))
        return NULL;

    (void)RwMemNative32(&binDict, sizeof(BinaryDict));

    dict = RtDictSchemaCreateDict(schema);
    if (dict == NULL)
        return NULL;

    while (binDict.size--)
    {
        RtDictEntryType entry;

        if (!RwStreamFindChunk(stream, schema->entryChunkType, &size, &version) ||
            (entry = schema->streamReadCB(stream)) == NULL)
        {
            RtDictDestroy(dict);
            return NULL;
        }

        RtDictAddEntry(dict, entry);
        schema->destroyCB(entry);
    }

    return dict;
}

const RtDict *RtDictStreamWrite(const RtDict *dict, RwStream *stream)
{
    RwUInt32 length;
    BinaryDict binDict;
    Iterator iter;

    length = RtDictStreamGetSize(dict);
    if (!length)
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, dict->schema->dictChunkType, length))
        return NULL;

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(BinaryDict)))
        return NULL;

    binDict.size = 0;
    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        binDict.size++;
        iter.cur++;
    }

    (void)RwMemLittleEndian32(&binDict, sizeof(BinaryDict));
    if (!RwStreamWrite(stream, &binDict, sizeof(BinaryDict)))
        return NULL;

    iter.end = (void **)_rwSListGetEnd(dict->entries);
    iter.cur = (void **)_rwSListGetBegin(dict->entries);
    while (iter.cur != iter.end)
    {
        RtDictEntryConstType entry = *iter.cur;

        if (!dict->schema->streamWriteCB(entry, stream))
            return NULL;
        iter.cur++;
    }

    return dict;
}

RwBool RtDictSchemaForAllDictionaries(RtDictSchema *schema, RtDictCallBack *callBack, void *data)
{
    Iterator iter;

    iter.end = (void **)_rwSListGetEnd(schema->dictionaries);
    iter.cur = (void **)_rwSListGetBegin(schema->dictionaries);
    while (iter.cur != iter.end)
    {
        _rwPtrDict ptrDict;
        ptrDict.ptrDict = (RtDict *)*iter.cur++;
        if (callBack(ptrDict.ptrDict, data) == NULL)
            break;
    }

    return TRUE;
}
