/* Direct3D 9 first, so that rwcore.h gives the driver's state-caching macros (RwD3D9SetIndices and the rest) */
#include <d3d9.h>
#include "d3d9rendst.h"

#include <string.h>

/* The numbers left in this file are the Im3D vertex declarations' slots: position, normal, colour, texture
   coordinates and the D3DDECL_END entry (Stream 0xFF, D3DDECLTYPE_UNUSED) in declaration[4]; the other two drop the
   normal, then the texture coordinates, and end in declaration[3] and [2] (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/src/pipe/p2/d3d9/nodeD3D9SubmitNoLight.c#28 $";

/* The D3D9 driver's Im3D submit node (the SDK's driver/d3d9/nodeD3D9SubmitNoLight.obj in rwcore.lib, stamped 48 build
   9044, which has the same bytes as the game). Android's driver is OpenGL, so only RenderWare's names carry over: the
   names here are the SDK object's symbols, and the bodies come from the asm */

/* RenderWare's primitive types (RwPrimitiveType) as D3D's */
static const D3DPRIMITIVETYPE _RwD3D9PrimConv[] = {
    (D3DPRIMITIVETYPE)0, /* rwPRIMTYPENAPRIMTYPE */
    D3DPT_LINELIST,
    D3DPT_LINESTRIP,
    D3DPT_TRIANGLELIST,
    D3DPT_TRIANGLESTRIP,
    D3DPT_TRIANGLEFAN,
};

/* The vertices the node writes to the dynamic vertex buffer, with and without texture coordinates (the SDK's headers
   don't have them, so the names are ours) */
typedef struct _rwD3D9Im3DVertexTex _rwD3D9Im3DVertexTex;

struct _rwD3D9Im3DVertexTex
{
    RwReal x, y, z;
    RwUInt32 color;
    RwReal u, v;
};

typedef struct _rwD3D9Im3DVertexNoTex _rwD3D9Im3DVertexNoTex;

struct _rwD3D9Im3DVertexNoTex
{
    RwReal x, y, z;
    RwUInt32 color;
};

/* The most indices drawn by copying their vertices out rather than with the index buffer */
#define IM3DMAXINDEXEXPAND 8

/* How many indices the Im3D index buffer holds */
#define IM3DMAXINDICES 65535

/* Set to 0: the original's .bss has these in this order (c9ab30-c9ab4c), which VC6 gives only to definitions with an
   initialiser (symptom 2026-11-19-2241) */
rwIm3DPool *_rwD3D9ImmPool = NULL;
static RwUInt32 CurrentBaseIndex3D = 0;
static LPDIRECT3DVERTEXBUFFER9 CurrentVertexBuffer3D = NULL;
static RwUInt32 IB3DOffset = 0;
static LPDIRECT3DINDEXBUFFER9 IndexBuffer3D = NULL;
static void *VertexDeclIm3DOld = NULL;
static void *VertexDeclIm3D = NULL;
static void *VertexDeclIm3DNoTex = NULL;

void _rwD3D9Im3DRenderClose(void)
{
    if (IndexBuffer3D)
    {
        IDirect3DIndexBuffer9_Release(IndexBuffer3D);
        IndexBuffer3D = NULL;
    }

    if (VertexDeclIm3DNoTex)
    {
        RwD3D9DeleteVertexDeclaration(VertexDeclIm3DNoTex);
        VertexDeclIm3DNoTex = NULL;
    }

    if (VertexDeclIm3D)
    {
        RwD3D9DeleteVertexDeclaration(VertexDeclIm3D);
        VertexDeclIm3D = NULL;
    }

    if (VertexDeclIm3DOld)
    {
        RwD3D9DeleteVertexDeclaration(VertexDeclIm3DOld);
        VertexDeclIm3DOld = NULL;
    }
}

/* Written as _rwD3D9Im2DRenderOpen is (rwblk, VC6 blocks log): the index buffer's test only sets result, and a second
   test of result picks the arm. VC6 threads the first test's failure straight to the inlined Close (`retarget known`),
   and in the success arm result is known TRUE, so VC6 gives that TRUE a register of its own (ebp, set ahead of the
   declarations' calls) and the Close arm returns the FALSE one (esi), each path with its own epilogue, as the original
   has them. The old notes' "two ranges in two registers" was this form; with one if/else on the call VC6 kept one
   register for both (425 bytes) */
RwBool _rwD3D9Im3DRenderOpen(void)
{
    RwBool result = FALSE;
    D3DVERTEXELEMENT9 declaration[5]; /* position, normal, colour, texture coordinates and D3DDECL_END's */
    D3DPOOL pool;

    IB3DOffset = 0;

    pool = (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ? D3DPOOL_DEFAULT : D3DPOOL_SYSTEMMEM;

    if (D3D_OK == IDirect3DDevice9_CreateIndexBuffer(
                      _RwD3DDevice, IM3DMAXINDICES * sizeof(RxVertexIndex), D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC,
                      D3DFMT_INDEX16,
                      pool,
                      &IndexBuffer3D, NULL))
    {
        result = TRUE;
    }

    if (!result)
    {
        _rwD3D9Im3DRenderClose();
    }
    else
    {
        /* The whole RwIm3DVertex, for DrawIndexedPrimitiveUP */
        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;

        declaration[1].Stream = 0;
        declaration[1].Offset = offsetof(RwIm3DVertex, objNormal);
        declaration[1].Type = D3DDECLTYPE_FLOAT3;
        declaration[1].Method = D3DDECLMETHOD_DEFAULT;
        declaration[1].Usage = D3DDECLUSAGE_NORMAL;
        declaration[1].UsageIndex = 0;

        declaration[2].Stream = 0;
        declaration[2].Offset = offsetof(RwIm3DVertex, color);
        declaration[2].Type = D3DDECLTYPE_D3DCOLOR;
        declaration[2].Method = D3DDECLMETHOD_DEFAULT;
        declaration[2].Usage = D3DDECLUSAGE_COLOR;
        declaration[2].UsageIndex = 0;

        declaration[3].Stream = 0;
        declaration[3].Offset = offsetof(RwIm3DVertex, u);
        declaration[3].Type = D3DDECLTYPE_FLOAT2;
        declaration[3].Method = D3DDECLMETHOD_DEFAULT;
        declaration[3].Usage = D3DDECLUSAGE_TEXCOORD;
        declaration[3].UsageIndex = 0;

        declaration[4].Stream = 0xFF;
        declaration[4].Offset = 0;
        declaration[4].Type = D3DDECLTYPE_UNUSED;
        declaration[4].Method = 0;
        declaration[4].Usage = 0;
        declaration[4].UsageIndex = 0;

        RwD3D9CreateVertexDeclaration(declaration, &VertexDeclIm3DOld);

        /* Position, color and texture coordinates */
        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;

        declaration[1].Stream = 0;
        declaration[1].Offset = offsetof(_rwD3D9Im3DVertexTex, color);
        declaration[1].Type = D3DDECLTYPE_D3DCOLOR;
        declaration[1].Method = D3DDECLMETHOD_DEFAULT;
        declaration[1].Usage = D3DDECLUSAGE_COLOR;
        declaration[1].UsageIndex = 0;

        declaration[2].Stream = 0;
        declaration[2].Offset = offsetof(_rwD3D9Im3DVertexTex, u);
        declaration[2].Type = D3DDECLTYPE_FLOAT2;
        declaration[2].Method = D3DDECLMETHOD_DEFAULT;
        declaration[2].Usage = D3DDECLUSAGE_TEXCOORD;
        declaration[2].UsageIndex = 0;

        declaration[3].Stream = 0xFF;
        declaration[3].Offset = 0;
        declaration[3].Type = D3DDECLTYPE_UNUSED;
        declaration[3].Method = 0;
        declaration[3].Usage = 0;
        declaration[3].UsageIndex = 0;

        RwD3D9CreateVertexDeclaration(declaration, &VertexDeclIm3D);

        /* Position and color */
        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;

        declaration[1].Stream = 0;
        declaration[1].Offset = offsetof(_rwD3D9Im3DVertexNoTex, color);
        declaration[1].Type = D3DDECLTYPE_D3DCOLOR;
        declaration[1].Method = D3DDECLMETHOD_DEFAULT;
        declaration[1].Usage = D3DDECLUSAGE_COLOR;
        declaration[1].UsageIndex = 0;

        declaration[2].Stream = 0xFF;
        declaration[2].Offset = 0;
        declaration[2].Type = D3DDECLTYPE_UNUSED;
        declaration[2].Method = 0;
        declaration[2].Usage = 0;
        declaration[2].UsageIndex = 0;

        RwD3D9CreateVertexDeclaration(declaration, &VertexDeclIm3DNoTex);
    }

    return result;
}

/* How many primitives of a type the vertices or indices make. The strip and the fan are cases of their own, as in
   _rxD3D9SkinInstance's switch: the SDK object (rwcore.lib's nodeD3D9SubmitNoLight.obj, the original's bytes) numbers
   the shared target's $L two after the triangle list's in both expansions, which a `case D3DPT_TRIANGLESTRIP: case
   D3DPT_TRIANGLEFAN:` pair numbers one after (rwsdk, 2026-11-18) */
#define IM3DPRIMCOUNT(_primCount, _primType, _num) \
    switch (_primType) \
    { \
        case D3DPT_LINELIST: \
            _primCount = (_num) / 2; \
            break; \
        case D3DPT_LINESTRIP: \
            _primCount = (_num) - 1; \
            break; \
        case D3DPT_TRIANGLELIST: \
            _primCount = (_num) / 3; \
            break; \
        case D3DPT_TRIANGLESTRIP: \
            _primCount = (_num) - 2; \
            break; \
        case D3DPT_TRIANGLEFAN: \
            _primCount = (_num) - 2; \
            break; \
    }

/* The Im3D submit node: the stash's state, then the pool's vertices drawn through the dynamic vertex buffer, copied out
   by their indices (a few indices), with the index buffer (more), or in order (none), and drawn from the pool's own
   vertices with the UP calls if a lock or the draw fails.

   Where it differs from the SDK's text (not available; its object is byte-identical to the exe): three parts are VC6
   register and layout forms, each read off the object. The maintainer accepted them as the original's (class O on
   #3296, 2026-11-20). The large path's counter is a plain copy of numVertices, as in the unindexed path: fwd's
   identical-arms `?:` on useTexCoords (#3002) isn't needed with the parts below, and VC6 gives the same code either
   way (rwx; the `?:` only moved the jump tables' `$L` numbers up 2, where the object has 11 more than ours anyway):
   - one lockedVertices per path: VC6 gives the bottom frame slot to the 4-byte local that reaches the top reference
     count first, and the object shares its slot between two sibling-scope variables (73 -> 31, fwd);
   - the indexed fallback inside `if (FAILED(hr))`: with `if (SUCCEEDED(hr)) return TRUE;` VC6 inverts the test and
     copies the epilogue in where the object jumps (31 -> 1, fwd);
   - a `return TRUE;` closing the indexed path (1 -> 0, r80g). Without it, when VC6 drops the twelve ranges that
     indices takes ebp from, vc6split_GroupBlocksAndMark27 (C2 10743bda) groups the final return's block with the
     indexed path's end (its first grouped pred), so the numVertices test's edge to it gets a kill marker (an
     opcode-27 tuple); the marker goes after that block's last instruction, the jcc, which is the indices test's
     fall-through, so the zero's piece ends there and `indices != NULL` is `test ebp, ebp` where the object has
     `cmp ebp, ebx`. With the return, the final return's block joins the numVertices test's group (the unindexed
     path's), none of its preds is in another group, and no marker cuts the zero. */
RwBool rxD3D9SubmitNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params)
{
    const _rwIm3DPoolStash *stash = &_rwD3D9ImmPool->stash;
    RwIm3DVertex *vertices = (RwIm3DVertex *)_rwD3D9ImmPool->elements;
    RwBool useTexCoords;
    RwUInt32 vertexSize;
    void *vertexDecl;
    D3DPRIMITIVETYPE primType;
    RwUInt32 numVertices;
    RwUInt32 primCount;
    /* A failure for the paths that never draw: the object jumps from a failed lock (80e48a, 80e5a3) and from the
       unmet path tests (80e572, 80e57e) straight to the fallback, which only a hr known to have failed there gives
       (without the initialiser 925 bytes differ, fm6); any failing HRESULT compiles the same, the threaded jumps
       leave no constant */
    HRESULT hr = E_FAIL;

    if (stash->flags & rwIM3D_VERTEXUV)
    {
        vertexDecl = VertexDeclIm3D;
        useTexCoords = TRUE;
        vertexSize = sizeof(_rwD3D9Im3DVertexTex);
    }
    else
    {
        vertexDecl = VertexDeclIm3DNoTex;
        useTexCoords = FALSE;
        vertexSize = sizeof(_rwD3D9Im3DVertexNoTex);
    }

    if (stash->flags & rwIM3D_ALLOPAQUE)
    {
        _rwD3D9RenderStateVertexAlphaEnable(FALSE);
    }
    else
    {
        _rwD3D9RenderStateVertexAlphaEnable(TRUE);
    }

    RwD3D9SetTransformWorld(stash->ltm);

    RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);
    RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
    if (stash->flags & rwIM3D_NOCLIP)
    {
        RwD3D9SetRenderState(D3DRS_CLIPPING, FALSE);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_CLIPPING, TRUE);
    }

    if (_rwD3D9RWGetRasterStage(0) == NULL)
    {
        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    else
    {
        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }

    RwD3D9SetVertexDeclaration(vertexDecl);
    RwD3D9SetVertexShader(NULL);
    RwD3D9SetPixelShader(NULL);

    primType = _RwD3D9PrimConv[stash->primType];

    numVertices = _rwD3D9ImmPool->numElements;
    if (numVertices > 0)
    {
        RxVertexIndex *indices = stash->indices;
        RwUInt32 numIndices;

        if (indices != NULL && (numIndices = stash->numIndices) > 0)
        {
            IM3DPRIMCOUNT(primCount, primType, numIndices);

            if (numIndices <= numVertices && numIndices <= IM3DMAXINDEXEXPAND)
            {
                /* A few indices: their vertices are copied out in order and drawn unindexed */
                /* One lockedVertices per path, for the object's frame slots (class O, #3296) */
                void *lockedVertices;

                if (RwD3D9DynamicVertexBufferLock(vertexSize, numIndices, (void **)&CurrentVertexBuffer3D,
                                                  &lockedVertices, &CurrentBaseIndex3D))
                {
                    RwUInt32 i;

                    if (useTexCoords)
                    {
                        _rwD3D9Im3DVertexTex *vertex = (_rwD3D9Im3DVertexTex *)lockedVertices;

                        for (i = 0; i < numIndices; i++)
                        {
                            const RwIm3DVertex *src = &vertices[indices[i]];

                            vertex->x = src->objVertex.x;
                            vertex->y = src->objVertex.y;
                            vertex->z = src->objVertex.z;
                            vertex->color = src->color;
                            vertex->u = src->u;
                            vertex->v = src->v;
                            vertex++;
                        }
                    }
                    else
                    {
                        _rwD3D9Im3DVertexNoTex *vertex = (_rwD3D9Im3DVertexNoTex *)lockedVertices;

                        for (i = 0; i < numIndices; i++)
                        {
                            const RwIm3DVertex *src = &vertices[indices[i]];

                            vertex->x = src->objVertex.x;
                            vertex->y = src->objVertex.y;
                            vertex->z = src->objVertex.z;
                            vertex->color = src->color;
                            vertex++;
                        }
                    }

                    RwD3D9DynamicVertexBufferUnlock(CurrentVertexBuffer3D);

                    RwD3D9SetStreamSource(0, CurrentVertexBuffer3D, 0, vertexSize);

                    _rwD3D9RenderStateFlushCache();

                    hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, primType, CurrentBaseIndex3D, primCount);
                }
            }
            else if (IndexBuffer3D != NULL && numIndices <= IM3DMAXINDICES)
            {
                /* One lockedVertices per path (class O, #3296) */
                void *lockedVertices;

                if (RwD3D9DynamicVertexBufferLock(vertexSize, numVertices, (void **)&CurrentVertexBuffer3D,
                                                  &lockedVertices, &CurrentBaseIndex3D))
                {
                    const RwIm3DVertex *src = vertices;
                    RwUInt32 i = numVertices;

                    if (useTexCoords)
                    {
                        _rwD3D9Im3DVertexTex *vertex = (_rwD3D9Im3DVertexTex *)lockedVertices;

                        do
                        {
                            vertex->x = src->objVertex.x;
                            vertex->y = src->objVertex.y;
                            vertex->z = src->objVertex.z;
                            vertex->color = src->color;
                            vertex->u = src->u;
                            vertex->v = src->v;
                            vertex++;
                            src++;
                        } while (--i);
                    }
                    else
                    {
                        _rwD3D9Im3DVertexNoTex *vertex = (_rwD3D9Im3DVertexNoTex *)lockedVertices;

                        do
                        {
                            vertex->x = src->objVertex.x;
                            vertex->y = src->objVertex.y;
                            vertex->z = src->objVertex.z;
                            vertex->color = src->color;
                            vertex++;
                            src++;
                        } while (--i);
                    }

                    RwD3D9DynamicVertexBufferUnlock(CurrentVertexBuffer3D);

                    if (IB3DOffset + numIndices > IM3DMAXINDICES)
                    {
                        IB3DOffset = 0;

                        hr = IDirect3DIndexBuffer9_Lock(IndexBuffer3D, 0, numIndices * sizeof(RxVertexIndex),
                                                        &lockedVertices, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
                    }
                    else
                    {
                        hr = IDirect3DIndexBuffer9_Lock(IndexBuffer3D, IB3DOffset * sizeof(RxVertexIndex),
                                                        numIndices * sizeof(RxVertexIndex), &lockedVertices,
                                                        D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
                    }

                    if (SUCCEEDED(hr))
                    {
                        memcpy(lockedVertices, indices, numIndices * sizeof(RxVertexIndex));

                        IDirect3DIndexBuffer9_Unlock(IndexBuffer3D);

                        RwD3D9SetStreamSource(0, CurrentVertexBuffer3D, 0, vertexSize);

                        RwD3D9SetIndices(IndexBuffer3D);

                        _rwD3D9RenderStateFlushCache();

                        hr = IDirect3DDevice9_DrawIndexedPrimitive(_RwD3DDevice, primType, CurrentBaseIndex3D, 0,
                                                                   numVertices, IB3DOffset, primCount);

                        IB3DOffset += numIndices;
                    }
                }
            }

            /* The fallback inside the test, for the object's jumps (not its own epilogue; class O, #3296) */
            if (FAILED(hr))
            {
                /* Anything else is drawn from the pool's own vertices */
                RwD3D9SetVertexDeclaration(VertexDeclIm3DOld);

                RwD3D9DrawIndexedPrimitiveUP(primType, 0, numVertices, primCount, indices, vertices,
                                             sizeof(RwIm3DVertex));
            }

            /* The indexed path's own return (class O, #3296), so that no kill marker cuts the zero's register at
               the numVertices test (see above) */
            return TRUE;
        }
        else
        {
            void *lockedVertices;

            IM3DPRIMCOUNT(primCount, primType, numVertices);

            if (RwD3D9DynamicVertexBufferLock(vertexSize, numVertices, (void **)&CurrentVertexBuffer3D,
                                              &lockedVertices, &CurrentBaseIndex3D))
            {
                const RwIm3DVertex *src = vertices;
                RwUInt32 i = numVertices;

                if (useTexCoords)
                {
                    _rwD3D9Im3DVertexTex *vertex = (_rwD3D9Im3DVertexTex *)lockedVertices;

                    do
                    {
                        vertex->x = src->objVertex.x;
                        vertex->y = src->objVertex.y;
                        vertex->z = src->objVertex.z;
                        vertex->color = src->color;
                        vertex->u = src->u;
                        vertex->v = src->v;
                        vertex++;
                        src++;
                    } while (--i);
                }
                else
                {
                    _rwD3D9Im3DVertexNoTex *vertex = (_rwD3D9Im3DVertexNoTex *)lockedVertices;

                    do
                    {
                        vertex->x = src->objVertex.x;
                        vertex->y = src->objVertex.y;
                        vertex->z = src->objVertex.z;
                        vertex->color = src->color;
                        vertex++;
                        src++;
                    } while (--i);
                }

                RwD3D9DynamicVertexBufferUnlock(CurrentVertexBuffer3D);

                RwD3D9SetStreamSource(0, CurrentVertexBuffer3D, 0, vertexSize);

                _rwD3D9RenderStateFlushCache();

                hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, primType, CurrentBaseIndex3D, primCount);

                if (SUCCEEDED(hr))
                {
                    return TRUE;
                }
            }

            /* Drawn from the pool's own vertices if the vertex buffer fails */
            RwD3D9SetVertexDeclaration(VertexDeclIm3DOld);

            RwD3D9DrawPrimitiveUP(primType, primCount, vertices, sizeof(RwIm3DVertex));
        }
    }

    return TRUE;
}

static RwBool D3D9ImmInstanceNode(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params)
{
    _rwD3D9ImmPool = (rwIm3DPool *)RxPipelineNodeParamGetData(params);

    return TRUE;
}

RxNodeDefinition *RxNodeDefinitionGetD3D9ImmInstance(void)
{
    static RwChar _ImmInstance_csl[] = "ImmInstance.csl";

    static RxNodeDefinition nodeImmInstanceCSL = {
        _ImmInstance_csl,    /* Name */
        {                    /* Nodemethods */
         D3D9ImmInstanceNode, /* +-- nodebody */
         NULL,               /* +-- nodeinit */
         NULL,               /* +-- nodeterm */
         NULL,               /* +-- pipelinenodeinit */
         NULL,               /* +-- pipelineNodeTerm */
         NULL,               /* +-- pipelineNodeConfig */
         NULL},              /* +-- configMsgHandler */
        {                    /* Io */
         0,                  /* +-- NumClustersOfInterest */
         NULL,               /* +-- ClustersOfInterest */
         NULL,               /* +-- InputRequirements */
         0,                  /* +-- NumOutputs */
         NULL},              /* +-- Outputs */
        0,                   /* PipelineNodePrivateDataSize */
        rxNODEDEFCONST,      /* editable */
        0                    /* inPipes */
    };

    return &nodeImmInstanceCSL;
}

RxNodeDefinition *RxNodeDefinitionGetD3D9SubmitNoLight(void)
{
    static RwChar _SubmitNoLight_csl[] = "nodeD3D9SubmitNoLight.csl";

    static RxNodeDefinition nodeD3D9SubmitNoLight = {
        _SubmitNoLight_csl, /* Name */
        {                   /* Nodemethods */
         rxD3D9SubmitNode,  /* +-- nodebody */
         NULL,              /* +-- nodeinit */
         NULL,              /* +-- nodeterm */
         NULL,              /* +-- pipelinenodeinit */
         NULL,              /* +-- pipelineNodeTerm */
         NULL,              /* +-- pipelineNodeConfig */
         NULL},             /* +-- configMsgHandler */
        {                   /* Io */
         0,                 /* +-- NumClustersOfInterest */
         NULL,              /* +-- ClustersOfInterest */
         NULL,              /* +-- InputRequirements */
         0,                 /* +-- NumOutputs */
         NULL},             /* +-- Outputs */
        0,                  /* PipelineNodePrivateDataSize */
        rxNODEDEFCONST,      /* editable */
        0                   /* inPipes */
    };

    return &nodeD3D9SubmitNoLight;
}
