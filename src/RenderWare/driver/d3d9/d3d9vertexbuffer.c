#include "d3d9rendst.h"

/* The numbers left in this file: the default vertex buffer's 128 KB and the free lists' 4-byte alignment (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/driver/d3d9/d3d9vertexbuffer.c#3 $";

/* The D3D9 driver's vertex buffer manager (the SDK's driver/d3d9/d3d9vertexbuffer.obj in rwcore.lib, stamped 48 build
   9044, which has the game's bytes). Android's driver is OpenGL, so only RenderWare's names carry over: the names of
   functions and globals here are the SDK object's symbols, and the bodies come from the asm. The SDK's headers don't
   have the manager's structures, so their names are ours */

#define MAX_DYNAMIC_VERTEX_BUFFER_MANAGER 4
#define DYNAMIC_VERTEX_BUFFER_MANAGER_SIZE (256 * 1024)

/* The manager's free lists' block sizes, in entries */
#define STRIDE_FREE_LIST_BLOCK_SIZE 16 /* real name unknown */
#define FREE_VB_FREE_LIST_BLOCK_SIZE 100 /* real name unknown */
#define CREATED_VB_FREE_LIST_BLOCK_SIZE 100 /* real name unknown */
#define DYNAMIC_VERTEX_BUFFER_FREE_LIST_BLOCK_SIZE 42 /* real name unknown */

/* A free part of a vertex buffer */
typedef struct _rwD3D9FreeVBEntry _rwD3D9FreeVBEntry;

struct _rwD3D9FreeVBEntry
{
    RwUInt32 offset;
    RwUInt32 size;
    LPDIRECT3DVERTEXBUFFER9 vertexBuffer;
    _rwD3D9FreeVBEntry *next;
    _rwD3D9FreeVBEntry *prev;
};

/* A vertex buffer the manager created */
typedef struct _rwD3D9CreatedVBEntry _rwD3D9CreatedVBEntry;

struct _rwD3D9CreatedVBEntry
{
    LPDIRECT3DVERTEXBUFFER9 vertexBuffer;
    _rwD3D9CreatedVBEntry *next;
};

/* The vertex buffers of one stride */
typedef struct _rwD3D9StrideEntry _rwD3D9StrideEntry;

struct _rwD3D9StrideEntry
{
    RwUInt32 stride;
    _rwD3D9FreeVBEntry *freelist;
    _rwD3D9CreatedVBEntry *vblist;
    _rwD3D9StrideEntry *next;
};

/* A dynamic vertex buffer */
typedef struct _rwD3D9DynamicVertexBuffer _rwD3D9DynamicVertexBuffer;

struct _rwD3D9DynamicVertexBuffer
{
    RwUInt32 size;
    RwBool used;
    LPDIRECT3DVERTEXBUFFER9 vertexBuffer;
    void **variableAddress;
    _rwD3D9DynamicVertexBuffer *next;
};

static RwUInt32 DefaultVBSize = 128 * 1024; /* 128 KB */

static _rwD3D9StrideEntry *StrideList;
static RwFreeList *StrideFreeList;
/* Set to 0: the original's .bss has these after the stride list's, in this order (c97b84-c97bc4), which VC6 gives
   only to statics with an initialiser (symptom 2026-11-19-2241) */
static RwFreeList *FreeVBFreeList = NULL;
static RwFreeList *CreatedVBFreeList = NULL;
static _rwD3D9DynamicVertexBuffer *DynamicVertexBufferList = NULL;
static RwFreeList *DynamicVertexBufferFreeList = NULL;
static RwUInt32 CurrentDynamicVertexBufferManager = 0;
static RwUInt32 OffSetDynamicVertexBufferManager[MAX_DYNAMIC_VERTEX_BUFFER_MANAGER] = {0};
static RwUInt32 SizeDynamicVertexBufferManager[MAX_DYNAMIC_VERTEX_BUFFER_MANAGER] = {0};
static LPDIRECT3DVERTEXBUFFER9 DynamicVertexBufferManager[MAX_DYNAMIC_VERTEX_BUFFER_MANAGER] = {0};

RwBool
RwD3D9CreateVertexBuffer(RwUInt32 stride, RwUInt32 size, void **vertexBuffer, RwUInt32 *offset)
{
    _rwD3D9StrideEntry *strideList;
    _rwD3D9FreeVBEntry *freelist;
    RwUInt32 newOffset;

    /* Find the list of this stride */
    strideList = StrideList;
    while (strideList != NULL)
    {
        if (stride == strideList->stride)
        {
            break;
        }

        strideList = strideList->next;
    }

    if (strideList == NULL)
    {
        strideList = (_rwD3D9StrideEntry *)RwFreeListAlloc(StrideFreeList, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);

        strideList->stride = stride;
        strideList->freelist = NULL;
        strideList->vblist = NULL;

        strideList->next = StrideList;
        StrideList = strideList;
    }

    /* Find a free part that's big enough */
    freelist = strideList->freelist;
    while (freelist != NULL)
    {
        if (freelist->size >= size)
        {
            break;
        }

        freelist = freelist->next;
    }

    if (freelist == NULL)
    {
        _rwD3D9CreatedVBEntry *newvb;

        freelist = (_rwD3D9FreeVBEntry *)RwFreeListAlloc(FreeVBFreeList, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);

        freelist->offset = 0;
        freelist->size = ((DefaultVBSize + (stride - 1)) / stride) * stride;

        if (size >= freelist->size)
        {
            freelist->size = size;
        }

        if (D3D_OK != IDirect3DDevice9_CreateVertexBuffer(_RwD3DDevice, freelist->size, D3DUSAGE_WRITEONLY, 0,
                                                          D3DPOOL_MANAGED, &freelist->vertexBuffer, NULL))
        {
            RwFreeListFree(FreeVBFreeList, freelist);

            return FALSE;
        }

        /* At the start of the free list */
        freelist->next = strideList->freelist;
        freelist->prev = NULL;

        if (strideList->freelist)
        {
            strideList->freelist->prev = freelist;
        }

        strideList->freelist = freelist;

        /* and of the created ones */
        newvb = (_rwD3D9CreatedVBEntry *)RwFreeListAlloc(CreatedVBFreeList, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);

        newvb->vertexBuffer = freelist->vertexBuffer;

        newvb->next = strideList->vblist;
        strideList->vblist = newvb;
    }

    *vertexBuffer = freelist->vertexBuffer;
    *offset = freelist->offset;

    newOffset = *offset + size;
    freelist->size -= newOffset - freelist->offset;
    freelist->offset = newOffset;

    if (freelist->size <= 0)
    {
        if (freelist->prev)
        {
            freelist->prev->next = freelist->next;
        }

        if (freelist->next)
        {
            freelist->next->prev = freelist->prev;
        }

        if (strideList->freelist == freelist)
        {
            strideList->freelist = freelist->next;
        }

        RwFreeListFree(FreeVBFreeList, freelist);
    }

    return TRUE;
}

/* The search for the stride's list jumps, when StrideList is NULL, to the new free part's epilogue: the joins are
   written under a positive test with the new free part in the else, so the new part and the end of the joins share
   one epilogue and the not-found return keeps its own. next is written before prev as RwD3D9CreateVertexBuffer does */
void
RwD3D9DestroyVertexBuffer(RwUInt32 stride, RwUInt32 size, void *vertexBuffer, RwUInt32 offset)
{
    _rwD3D9StrideEntry *strideList;
    _rwD3D9FreeVBEntry *freelist, *nextFreelist;

    /* Find the list of this stride */
    strideList = StrideList;
    while (strideList != NULL)
    {
        if (stride == strideList->stride)
        {
            break;
        }

        strideList = strideList->next;
    }

    if (strideList == NULL)
    {
        return;
    }

    /* Join the part to a free one next to it */
    freelist = strideList->freelist;
    while (freelist != NULL)
    {
        nextFreelist = freelist->next;

        if (freelist->vertexBuffer == (LPDIRECT3DVERTEXBUFFER9)vertexBuffer &&
            (freelist->offset + freelist->size == offset || offset + size == freelist->offset))
        {
            break;
        }

        freelist = nextFreelist;
    }

    if (freelist != NULL)
    {
        /* Join it, then join the result to the others it now touches, as long as there are some */
        for (;;)
        {
            _rwD3D9FreeVBEntry *oldFreelist;

            if (freelist->offset + freelist->size == offset)
            {
                freelist->size += size;
            }
            else if (offset + size == freelist->offset)
            {
                freelist->offset = offset;
                freelist->size += size;
            }

            offset = freelist->offset;
            size = freelist->size;

            oldFreelist = freelist;

            freelist = strideList->freelist;
            while (freelist != NULL)
            {
                nextFreelist = freelist->next;

                if (freelist->vertexBuffer == (LPDIRECT3DVERTEXBUFFER9)vertexBuffer &&
                    (freelist->offset + freelist->size == offset || offset + size == freelist->offset))
                {
                    break;
                }

                freelist = nextFreelist;
            }

            if (freelist == NULL)
            {
                break;
            }

            /* Take the one it joined out of the list */
            if (oldFreelist->prev)
            {
                oldFreelist->prev->next = oldFreelist->next;
            }

            if (oldFreelist->next)
            {
                oldFreelist->next->prev = oldFreelist->prev;
            }

            if (strideList->freelist == oldFreelist)
            {
                strideList->freelist = oldFreelist->next;
            }

            RwFreeListFree(FreeVBFreeList, oldFreelist);
        }
    }
    else
    {
        /* A new free part */
        freelist = (_rwD3D9FreeVBEntry *)RwFreeListAlloc(FreeVBFreeList, rwMEMHINTDUR_EVENT | rwID_DRIVERMODULE);

        freelist->offset = offset;
        freelist->size = size;
        freelist->vertexBuffer = (LPDIRECT3DVERTEXBUFFER9)vertexBuffer;

        freelist->next = strideList->freelist;
        freelist->prev = NULL;

        if (strideList->freelist)
        {
            strideList->freelist->prev = freelist;
        }

        strideList->freelist = freelist;
    }
}

void
RwD3D9VertexBufferManagerChangeDefaultSize(RwUInt32 defaultSize)
{
    DefaultVBSize = defaultSize;
}

/* A loop over the offsets: written out as four stores, VC6 loads and increments CurrentDynamicVertexBufferManager ahead
   of them and resets it with the 0 it keeps in eax */
void
_rwD3D9DynamicVertexBufferManagerForceDiscard(void)
{
    RwUInt32 n;

    for (n = 0; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
    {
        OffSetDynamicVertexBufferManager[n] = 0;
    }

    if (++CurrentDynamicVertexBufferManager >= MAX_DYNAMIC_VERTEX_BUFFER_MANAGER)
    {
        CurrentDynamicVertexBufferManager = 0;
    }
}

void
RwD3D9DynamicVertexBufferDestroy(void *vertexBuffer);

void
_rwD3D9DynamicVertexBufferRelease(void)
{
    RwUInt32 n;
    _rwD3D9DynamicVertexBuffer *currentVertexBuffer;

    CurrentDynamicVertexBufferManager = 0;

    for (n = 0; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
    {
        OffSetDynamicVertexBufferManager[n] = 0;
        SizeDynamicVertexBufferManager[n] = 0;

        if (DynamicVertexBufferManager[n] != NULL)
        {
            RwD3D9DynamicVertexBufferDestroy(DynamicVertexBufferManager[n]);

            DynamicVertexBufferManager[n] = NULL;
        }
    }

    if (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        currentVertexBuffer = DynamicVertexBufferList;
        while (currentVertexBuffer)
        {
            _rwD3D9DynamicVertexBuffer *next = currentVertexBuffer->next;

            if (currentVertexBuffer->vertexBuffer)
            {
                IDirect3DVertexBuffer9_Release(currentVertexBuffer->vertexBuffer);
                currentVertexBuffer->vertexBuffer = NULL;

                if (currentVertexBuffer->variableAddress)
                {
                    *currentVertexBuffer->variableAddress = NULL;
                }
            }

            currentVertexBuffer = next;
        }
    }
}

static RwBool D3D9DynamicVertexBufferManagerCreate(void);

RwBool
_rwD3D9DynamicVertexBufferRestore(void)
{
    HRESULT hr = D3D_OK;

    if (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        _rwD3D9DynamicVertexBuffer *currentVertexBuffer;

        currentVertexBuffer = DynamicVertexBufferList;
        while (currentVertexBuffer)
        {
            _rwD3D9DynamicVertexBuffer *next = currentVertexBuffer->next;

            if (currentVertexBuffer->vertexBuffer == NULL)
            {
                hr = IDirect3DDevice9_CreateVertexBuffer(_RwD3DDevice, currentVertexBuffer->size,
                                                         D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0, D3DPOOL_DEFAULT,
                                                         &currentVertexBuffer->vertexBuffer, NULL);

                if (currentVertexBuffer->variableAddress)
                {
                    *currentVertexBuffer->variableAddress = currentVertexBuffer->vertexBuffer;
                }
            }

            if (FAILED(hr))
            {
                return FALSE;
            }

            currentVertexBuffer = next;
        }
    }

    return D3D9DynamicVertexBufferManagerCreate();
}

RwBool
RwD3D9DynamicVertexBufferCreate(RwUInt32 size, void **vertexBuffer);

static RwBool
D3D9DynamicVertexBufferManagerCreate(void)
{
    RwUInt32 n;

    CurrentDynamicVertexBufferManager = 0;

    if (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        for (n = 0; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
        {
            OffSetDynamicVertexBufferManager[n] = 0;
            SizeDynamicVertexBufferManager[n] = DYNAMIC_VERTEX_BUFFER_MANAGER_SIZE;

            if (!RwD3D9DynamicVertexBufferCreate(SizeDynamicVertexBufferManager[n],
                                                 (void **)&DynamicVertexBufferManager[n]))
            {
                return FALSE;
            }
        }
    }
    else
    {
        OffSetDynamicVertexBufferManager[0] = 0;
        SizeDynamicVertexBufferManager[0] = DYNAMIC_VERTEX_BUFFER_MANAGER_SIZE;

        if (!RwD3D9DynamicVertexBufferCreate(SizeDynamicVertexBufferManager[0],
                                             (void **)&DynamicVertexBufferManager[0]))
        {
            return FALSE;
        }

        for (n = 1; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
        {
            OffSetDynamicVertexBufferManager[n] = 0;
            SizeDynamicVertexBufferManager[n] = 0;
            DynamicVertexBufferManager[n] = NULL;
        }
    }

    return TRUE;
}

/* The pool is worked out in a local of its own, just before the call */
RwBool
RwD3D9DynamicVertexBufferCreate(RwUInt32 size, void **vertexBuffer)
{
    _rwD3D9DynamicVertexBuffer *currentVertexBuffer;
    _rwD3D9DynamicVertexBuffer *freeVertexBuffer = NULL;
    D3DPOOL pool;

    /* An unused one of this size, or the biggest unused one smaller than it */
    currentVertexBuffer = DynamicVertexBufferList;
    while (currentVertexBuffer)
    {
        _rwD3D9DynamicVertexBuffer *next = currentVertexBuffer->next;

        if (!currentVertexBuffer->used)
        {
            if (currentVertexBuffer->size == size)
            {
                currentVertexBuffer->used = TRUE;
                *vertexBuffer = currentVertexBuffer->vertexBuffer;
                currentVertexBuffer->variableAddress = vertexBuffer;

                return TRUE;
            }

            if (freeVertexBuffer == NULL || freeVertexBuffer->size < currentVertexBuffer->size)
            {
                freeVertexBuffer = currentVertexBuffer;
            }
        }

        currentVertexBuffer = next;
    }

    if (freeVertexBuffer)
    {
        IDirect3DVertexBuffer9_Release(freeVertexBuffer->vertexBuffer);
        freeVertexBuffer->vertexBuffer = NULL;
    }
    else
    {
        freeVertexBuffer = (_rwD3D9DynamicVertexBuffer *)RwFreeListAlloc(DynamicVertexBufferFreeList,
                                                                         rwMEMHINTDUR_GLOBAL | rwID_DRIVERMODULE);

        freeVertexBuffer->next = DynamicVertexBufferList;
        DynamicVertexBufferList = freeVertexBuffer;
    }

    if (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        pool = D3DPOOL_DEFAULT;
    }
    else
    {
        pool = D3DPOOL_SYSTEMMEM;
    }

    if (D3D_OK != IDirect3DDevice9_CreateVertexBuffer(_RwD3DDevice, size, D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC, 0, pool,
                                                      (LPDIRECT3DVERTEXBUFFER9 *)vertexBuffer, NULL))
    {
        return FALSE;
    }

    freeVertexBuffer->size = size;
    freeVertexBuffer->used = TRUE;
    freeVertexBuffer->vertexBuffer = *(LPDIRECT3DVERTEXBUFFER9 *)vertexBuffer;
    freeVertexBuffer->variableAddress = vertexBuffer;

    return TRUE;
}

void
RwD3D9DynamicVertexBufferDestroy(void *vertexBuffer)
{
    _rwD3D9DynamicVertexBuffer *currentVertexBuffer;

    currentVertexBuffer = DynamicVertexBufferList;
    while (currentVertexBuffer)
    {
        if (currentVertexBuffer->vertexBuffer == (LPDIRECT3DVERTEXBUFFER9)vertexBuffer)
        {
            currentVertexBuffer->used = FALSE;
            currentVertexBuffer->variableAddress = NULL;

            break;
        }

        currentVertexBuffer = currentVertexBuffer->next;
    }
}

/* (rwcol2, 2026-11-15) Matches the SDK object (0 off). The gap was the global's priority, not vertexSize's: in
   VC6's first colouring pass CurrentDynamicVertexBufferManager's web was 47 against vertexSize's 57, so vertexSize
   took ebp and the global failed and was split. Each lock passes the manager's buffer straight to the D3D macro, which
   names its pointer twice (`(p)->lpVtbl->Lock(p, ...)`), so the global is read in both arms and its web outranks
   vertexSize. With it in ebp from the entry, the inlined Destroy's argument and the zero get registers ahead of its
   loop, as in the SDK object. A `vertexBuffer` local for the two locks has the same code in C but not these bytes;
   the form rests on the SDK object's bytes only (the D3D9 driver has no Android or libGTASA counterpart) */
RwBool
RwD3D9DynamicVertexBufferLock(RwUInt32 vertexSize, RwUInt32 numVertex, void **vertexBufferOut,
                              void **vertexDataOut, RwUInt32 *baseIndexOut)
{
    RwUInt32 lockSize = vertexSize * numVertex;
    RwUInt32 offset, newOffset;
    HRESULT hr;

    if (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
    {
        offset = ((OffSetDynamicVertexBufferManager[CurrentDynamicVertexBufferManager] + vertexSize - 1) /
                  vertexSize) * vertexSize;
        newOffset = offset + lockSize;

        if (newOffset > SizeDynamicVertexBufferManager[CurrentDynamicVertexBufferManager])
        {
            RwUInt32 n;

            /* Another manager with room, or the next one discarded */
            for (n = 0; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
            {
                if (n != CurrentDynamicVertexBufferManager)
                {
                    offset = ((OffSetDynamicVertexBufferManager[n] + vertexSize - 1) / vertexSize) * vertexSize;
                    newOffset = offset + lockSize;

                    if (newOffset <= SizeDynamicVertexBufferManager[n])
                    {
                        CurrentDynamicVertexBufferManager = n;
                        break;
                    }
                }
            }

            if (n >= MAX_DYNAMIC_VERTEX_BUFFER_MANAGER)
            {
                CurrentDynamicVertexBufferManager++;

                if (CurrentDynamicVertexBufferManager >= MAX_DYNAMIC_VERTEX_BUFFER_MANAGER)
                {
                    CurrentDynamicVertexBufferManager = 0;
                }

                offset = 0;
                newOffset = lockSize;
            }
        }
    }
    else
    {
        offset = 0;
        newOffset = lockSize;
    }

    if (lockSize > SizeDynamicVertexBufferManager[CurrentDynamicVertexBufferManager])
    {
        RwD3D9DynamicVertexBufferDestroy(DynamicVertexBufferManager[CurrentDynamicVertexBufferManager]);

        SizeDynamicVertexBufferManager[CurrentDynamicVertexBufferManager] = lockSize;

        RwD3D9DynamicVertexBufferCreate(lockSize,
                                        (void **)&DynamicVertexBufferManager[CurrentDynamicVertexBufferManager]);
    }

    if (offset == 0)
    {
        hr = IDirect3DVertexBuffer9_Lock(DynamicVertexBufferManager[CurrentDynamicVertexBufferManager], 0, lockSize,
                                         vertexDataOut, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);

        OffSetDynamicVertexBufferManager[CurrentDynamicVertexBufferManager] = lockSize;

        *baseIndexOut = 0;
    }
    else
    {
        hr = IDirect3DVertexBuffer9_Lock(DynamicVertexBufferManager[CurrentDynamicVertexBufferManager], offset,
                                         lockSize, vertexDataOut, D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);

        OffSetDynamicVertexBufferManager[CurrentDynamicVertexBufferManager] = newOffset;

        *baseIndexOut = offset / vertexSize;
    }

    *vertexBufferOut = DynamicVertexBufferManager[CurrentDynamicVertexBufferManager];

    return SUCCEEDED(hr);
}

RwBool
RwD3D9DynamicVertexBufferUnlock(void *vertexBuffer)
{
    return SUCCEEDED(IDirect3DVertexBuffer9_Unlock((LPDIRECT3DVERTEXBUFFER9)vertexBuffer));
}

void _rwD3D9VertexBufferManagerClose(void);

RwBool
_rwD3D9VertexBufferManagerOpen(void)
{
    _rwD3D9VertexBufferManagerClose();

    StrideFreeList = RwFreeListCreate(sizeof(_rwD3D9StrideEntry), STRIDE_FREE_LIST_BLOCK_SIZE, 4, rwMEMHINTDUR_GLOBAL | rwID_DRIVERMODULE);

    FreeVBFreeList = RwFreeListCreate(sizeof(_rwD3D9FreeVBEntry), FREE_VB_FREE_LIST_BLOCK_SIZE, 4, rwMEMHINTDUR_GLOBAL | rwID_DRIVERMODULE);

    CreatedVBFreeList = RwFreeListCreate(sizeof(_rwD3D9CreatedVBEntry), CREATED_VB_FREE_LIST_BLOCK_SIZE, 4,
                                         rwMEMHINTDUR_GLOBAL | rwID_DRIVERMODULE);

    DynamicVertexBufferFreeList = RwFreeListCreate(sizeof(_rwD3D9DynamicVertexBuffer), DYNAMIC_VERTEX_BUFFER_FREE_LIST_BLOCK_SIZE, 4,
                                                   rwMEMHINTDUR_GLOBAL | rwID_DRIVERMODULE);

    D3D9DynamicVertexBufferManagerCreate();

    return TRUE;
}

void
_rwD3D9VertexBufferManagerClose(void)
{
    RwUInt32 n;

    CurrentDynamicVertexBufferManager = 0;

    for (n = 0; n < MAX_DYNAMIC_VERTEX_BUFFER_MANAGER; n++)
    {
        OffSetDynamicVertexBufferManager[n] = 0;
        SizeDynamicVertexBufferManager[n] = 0;

        if (DynamicVertexBufferManager[n] != NULL)
        {
            RwD3D9DynamicVertexBufferDestroy(DynamicVertexBufferManager[n]);

            DynamicVertexBufferManager[n] = NULL;
        }
    }

    /* Dynamic vertex buffers */
    while (DynamicVertexBufferList)
    {
        _rwD3D9DynamicVertexBuffer *next = DynamicVertexBufferList->next;

        if (DynamicVertexBufferList->vertexBuffer)
        {
            IDirect3DVertexBuffer9_Release(DynamicVertexBufferList->vertexBuffer);
            DynamicVertexBufferList->vertexBuffer = NULL;

            if (DynamicVertexBufferList->variableAddress)
            {
                *DynamicVertexBufferList->variableAddress = NULL;
            }
        }

        RwFreeListFree(DynamicVertexBufferFreeList, DynamicVertexBufferList);

        DynamicVertexBufferList = next;
    }

    if (DynamicVertexBufferFreeList)
    {
        RwFreeListDestroy(DynamicVertexBufferFreeList);
        DynamicVertexBufferFreeList = NULL;
    }

    /* Vertex buffers */
    while (StrideList)
    {
        _rwD3D9StrideEntry *next = StrideList->next;

        while (StrideList->freelist)
        {
            _rwD3D9FreeVBEntry *freelist = StrideList->freelist->next;

            RwFreeListFree(FreeVBFreeList, StrideList->freelist);

            StrideList->freelist = freelist;
        }

        while (StrideList->vblist)
        {
            _rwD3D9CreatedVBEntry *vblist = StrideList->vblist->next;

            if (StrideList->vblist->vertexBuffer)
            {
                IDirect3DVertexBuffer9_Release(StrideList->vblist->vertexBuffer);
            }

            RwFreeListFree(CreatedVBFreeList, StrideList->vblist);

            StrideList->vblist = vblist;
        }

        RwFreeListFree(StrideFreeList, StrideList);

        StrideList = next;
    }

    if (CreatedVBFreeList)
    {
        RwFreeListDestroy(CreatedVBFreeList);
        CreatedVBFreeList = NULL;
    }

    if (FreeVBFreeList)
    {
        RwFreeListDestroy(FreeVBFreeList);
        FreeVBFreeList = NULL;
    }

    if (StrideFreeList)
    {
        RwFreeListDestroy(StrideFreeList);
        StrideFreeList = NULL;
    }
}
