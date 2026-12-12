/* rtdict.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTDICT_H
#define RTDICT_H

#include "rwcore.h"


typedef struct RtDict RtDict;
typedef struct RtDictSchema RtDictSchema;

struct RtDict
{
    RtDictSchema *schema;
    RwSList *entries;
};

typedef RtDict *RtDictCallBack(RtDict *, void *);

typedef void *RtDictEntryType;

typedef void *RtDictEntryAddRefCallBack(RtDictEntryType);

typedef RtDictEntryType RtDictEntryCallBack(RtDictEntryType, void *);

typedef const void *RtDictEntryConstType;

typedef RwBool RtDictEntryDestroyCallBack(RtDictEntryType);

typedef const RwChar *RtDictEntryGetNameCallBack(RtDictEntryConstType);

typedef RwUInt32 RtDictEntryStreamGetSizeCallBack(RtDictEntryConstType);

typedef RtDictEntryType RtDictEntryStreamReadCallBack(RwStream *);

typedef const RtDictEntryType RtDictEntryStreamWriteCallBack(RtDictEntryConstType, RwStream *);

typedef RtDict *RtDictStreamReadCompatibilityCallBack(RwStream *);

struct RtDictSchema
{
    const RwChar *name;
    RwUInt32 dictChunkType;
    RwUInt32 entryChunkType;
    RwUInt32 compatibilityVersion;
    RwSList *dictionaries;
    RtDict *current;
    RtDictEntryAddRefCallBack *addRefCB;
    RtDictEntryDestroyCallBack *destroyCB;
    RtDictEntryGetNameCallBack *getNameCB;
    RtDictEntryStreamGetSizeCallBack *streamGetSizeCB;
    RtDictEntryStreamReadCallBack *streamReadCB;
    RtDictStreamReadCompatibilityCallBack *streamReadCompatibilityCB;
    RtDictEntryStreamWriteCallBack *streamWriteCB;
};

#ifdef __cplusplus
extern "C" {
#endif

RtDictEntryType RtDictAddEntry(RtDict *dict, RtDictEntryType entry);
RwBool RtDictDestroy(RtDict *dict);
RtDictEntryType RtDictFindNamedEntry(RtDict *dict, const RwChar *name);
const RtDict *RtDictForAllEntries(const RtDict *dict, RtDictEntryCallBack *callBack, void *data);
RtDict *RtDictRemoveEntry(RtDict *dict, RtDictEntryType entry);
RtDictSchema *RtDictSchemaAddDict(RtDictSchema *schema, RtDict *dict);
RtDict *RtDictSchemaCreateDict(RtDictSchema *schema);
RwBool RtDictSchemaDestruct(RtDictSchema *schema);
RwBool RtDictSchemaForAllDictionaries(RtDictSchema *schema, RtDictCallBack *callBack, void *data);
RtDict *RtDictSchemaGetCurrentDict(RtDictSchema *schema);
RtDictSchema *RtDictSchemaInit(RtDictSchema *schema);
RtDictSchema *RtDictSchemaRemoveDict(RtDictSchema *schema, RtDict *dict);
RtDictSchema *RtDictSchemaSetCurrentDict(RtDictSchema *schema, RtDict *dict);
RtDict *RtDictSchemaStreamReadDict(RtDictSchema *schema, RwStream *stream);
RwUInt32 RtDictStreamGetSize(const RtDict *dict);
const RtDict *RtDictStreamWrite(const RtDict *dict, RwStream *stream);
RwBool _rtDictDestruct(RtDict *dict);
RtDict *_rtDictSchemaInitDict(RtDictSchema *schema, RtDict *dict);

#ifdef __cplusplus
}
#endif

#endif /* RTDICT_H */
