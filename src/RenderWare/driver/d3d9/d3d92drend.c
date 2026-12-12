#include "d3d9rendst.h"
#include "../common/barwtyp.h"

#include <string.h>

/* The numbers left in this file are the formats': the 2D vertex's declaration (a position of 4 floats, a colour,
   the UVs, then the D3DDECL_END entry in declaration[3]) and a triangle's 3 vertices or indices (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/d3d9/d3d92drend.c#1 $";

/* The D3D9 driver's Im2D rendering (the SDK's driver/d3d9/d3d92drend.obj in rwcore.lib, stamped 48 build 9044, which
   has the game's bytes). Android's driver is OpenGL, so only RenderWare's names carry over: the names here are the SDK
   object's symbols, and the bodies come from the asm */

/* The size of the driver's own vertex buffer, and how many Im2D vertices it holds */
#define IM2DVERTEXBUFFERSIZE (256 * 1024)
#define IM2DMAXVERTICES (IM2DVERTEXBUFFERSIZE / sizeof(RwIm2DVertex))

/* How many indices the Im2D index buffer holds */
#define IM2DMAXINDICES 10000

/* Without hardware transform and lighting, the driver only takes a vertex buffer of its own when the card has more
   texture memory than this */
#define IM2DOWNVERTEXBUFFERMINTEXTUREMEM (8 * 1024 * 1024) /* real name unknown */

/* RenderWare's primitive types (RwPrimitiveType) as D3D's */
static const D3DPRIMITIVETYPE _RwD3D9PrimConvTable[] = {
    (D3DPRIMITIVETYPE)0, /* rwPRIMTYPENAPRIMTYPE */
    D3DPT_LINELIST,
    D3DPT_LINESTRIP,
    D3DPT_TRIANGLELIST,
    D3DPT_TRIANGLESTRIP,
    D3DPT_TRIANGLEFAN,
    D3DPT_POINTLIST,
};

static RwBool UseOwnVertexBuffer;
/* Set to 0: the original's .bss has these after UseOwnVertexBuffer, in this order (c980e4-c980f4), which VC6 gives only
   to statics with an initialiser (symptom 2026-11-19-2241) */
static RwUInt32 CurrentBaseIndex = 0;
static LPDIRECT3DVERTEXBUFFER9 CurrentVertexBuffer = NULL;
static RwUInt32 IB2DOffset = 0;
static LPDIRECT3DINDEXBUFFER9 IndexBuffer2D = NULL;
static void *VertexDeclIm2D = NULL;

void _rwD3D9Im2DRenderClose(void);

/* The original's layout (rwblk, VC6 blocks log): the index buffer's test only sets result, and a second test of result
   picks the arm, as VC6 then threads the first test's failure straight to the Close arm (`retarget known`) and `pull`s
   the success arm up after the test, so the success arm falls into the shared return and the Close arm, laid out last,
   ends in the return's copy (`copy ... cost=8`), with its last NULL test jumping back to the shared one. One if/else on
   the call gave the success arm the copy instead, whichever way round or wherever the return was (9 bytes) */
RwBool
_rwD3D9Im2DRenderOpen(void)
{
    RwBool result = FALSE;

    UseOwnVertexBuffer = FALSE;

    if ((_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) == 0 &&
        IDirect3DDevice9_GetAvailableTextureMem(_RwD3DDevice) > IM2DOWNVERTEXBUFFERMINTEXTUREMEM)
    {
        if (D3D_OK == IDirect3DDevice9_CreateVertexBuffer(_RwD3DDevice, IM2DVERTEXBUFFERSIZE,
                                                          D3DUSAGE_WRITEONLY | D3DUSAGE_DONOTCLIP | D3DUSAGE_DYNAMIC,
                                                          0, D3DPOOL_DEFAULT, &CurrentVertexBuffer, NULL))
        {
            UseOwnVertexBuffer = TRUE;
            CurrentBaseIndex = 0;
        }
    }

    IB2DOffset = 0;

    if (D3D_OK == IDirect3DDevice9_CreateIndexBuffer(_RwD3DDevice, IM2DMAXINDICES * sizeof(RwImVertexIndex),
                                                     D3DUSAGE_WRITEONLY | D3DUSAGE_DONOTCLIP | D3DUSAGE_DYNAMIC,
                                                     D3DFMT_INDEX16, D3DPOOL_DEFAULT, &IndexBuffer2D, NULL))
    {
        result = TRUE;
    }

    if (!result)
    {
        _rwD3D9Im2DRenderClose();
    }
    else
    {
        D3DVERTEXELEMENT9 declaration[4];

        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT4;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITIONT;
        declaration[0].UsageIndex = 0;

        declaration[1].Stream = 0;
        declaration[1].Offset = 4 * sizeof(RwReal);
        declaration[1].Type = D3DDECLTYPE_D3DCOLOR;
        declaration[1].Method = D3DDECLMETHOD_DEFAULT;
        declaration[1].Usage = D3DDECLUSAGE_COLOR;
        declaration[1].UsageIndex = 0;

        declaration[2].Stream = 0;
        declaration[2].Offset = 4 * sizeof(RwReal) + sizeof(RwUInt32);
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

        RwD3D9CreateVertexDeclaration(declaration, &VertexDeclIm2D);
    }

    return result;
}

void
_rwD3D9Im2DRenderClose(void)
{
    if (VertexDeclIm2D)
    {
        RwD3D9DeleteVertexDeclaration(VertexDeclIm2D);
        VertexDeclIm2D = NULL;
    }

    if (UseOwnVertexBuffer && CurrentVertexBuffer)
    {
        IDirect3DVertexBuffer9_Release(CurrentVertexBuffer);
        CurrentVertexBuffer = NULL;
    }

    if (IndexBuffer2D)
    {
        IDirect3DIndexBuffer9_Release(IndexBuffer2D);
        IndexBuffer2D = NULL;
    }
}

static void rxD3D9Im2DRenderFlush(void);

RwBool
_rwD3D9Im2DRenderLine(RwIm2DVertex *verts, RwInt32 numVerts, RwInt32 vert1, RwInt32 vert2)
{
    RwRaster *raster;
    RwIm2DVertex *bufferMem;

    bufferMem = NULL;
    raster = RwCameraGetRaster(dgGGlobals.curCamera);

    if (UseOwnVertexBuffer)
    {
        if (CurrentBaseIndex + 2 > IM2DMAXVERTICES)
        {
            CurrentBaseIndex = 0;

            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, 0, 2 * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
        }
        else
        {
            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, CurrentBaseIndex * sizeof(RwIm2DVertex),
                                        2 * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
        }
    }
    else
    {
        RwD3D9DynamicVertexBufferLock(sizeof(RwIm2DVertex), 2, (void **)&CurrentVertexBuffer, (void **)&bufferMem,
                                      &CurrentBaseIndex);
    }

    if (bufferMem != NULL)
    {
        const RwReal offsetX = raster->nOffsetX;
        const RwReal offsetY = raster->nOffsetY;
        HRESULT hr;

        bufferMem[0].x = verts[vert1].x + offsetX;
        bufferMem[0].y = verts[vert1].y + offsetY;
        bufferMem[0].z = verts[vert1].z;
        bufferMem[0].rhw = verts[vert1].rhw;
        bufferMem[0].emissiveColor = verts[vert1].emissiveColor;
        bufferMem[0].u = verts[vert1].u;
        bufferMem[0].v = verts[vert1].v;

        bufferMem[1].x = verts[vert2].x + offsetX;
        bufferMem[1].y = verts[vert2].y + offsetY;
        bufferMem[1].z = verts[vert2].z;
        bufferMem[1].rhw = verts[vert2].rhw;
        bufferMem[1].emissiveColor = verts[vert2].emissiveColor;
        bufferMem[1].u = verts[vert2].u;
        bufferMem[1].v = verts[vert2].v;

        IDirect3DVertexBuffer9_Unlock(CurrentVertexBuffer);

        rxD3D9Im2DRenderFlush();

        hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, D3DPT_LINELIST, CurrentBaseIndex, 1);

        CurrentBaseIndex += 2;

        return SUCCEEDED(hr);
    }

    return FALSE;
}

static void
rxD3D9Im2DRenderFlush(void)
{
    _rwD3D9SetVertexDeclaration(VertexDeclIm2D);
    _rwD3D9SetVertexShader(NULL);
    _rwD3D9SetPixelShader(NULL);

    RwD3D9SetRenderState(D3DRS_CLIPPING, FALSE);
    RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);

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

    RwD3D9SetStreamSource(0, CurrentVertexBuffer, 0, sizeof(RwIm2DVertex));

    _rwD3D9RenderStateFlushCache();
}

RwBool
_rwD3D9Im2DRenderTriangle(RwIm2DVertex *verts, RwInt32 numVerts, RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    RwRaster *raster;
    RwIm2DVertex *bufferMem;

    bufferMem = NULL;
    raster = RwCameraGetRaster(dgGGlobals.curCamera);

    if (UseOwnVertexBuffer)
    {
        if (CurrentBaseIndex + 3 > IM2DMAXVERTICES)
        {
            CurrentBaseIndex = 0;

            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, 0, 3 * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
        }
        else
        {
            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, CurrentBaseIndex * sizeof(RwIm2DVertex),
                                        3 * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
        }
    }
    else
    {
        RwD3D9DynamicVertexBufferLock(sizeof(RwIm2DVertex), 3, (void **)&CurrentVertexBuffer, (void **)&bufferMem,
                                      &CurrentBaseIndex);
    }

    if (bufferMem != NULL)
    {
        const RwReal offsetX = raster->nOffsetX;
        const RwReal offsetY = raster->nOffsetY;
        HRESULT hr;

        bufferMem[0].x = verts[vert1].x + offsetX;
        bufferMem[0].y = verts[vert1].y + offsetY;
        bufferMem[0].z = verts[vert1].z;
        bufferMem[0].rhw = verts[vert1].rhw;
        bufferMem[0].emissiveColor = verts[vert1].emissiveColor;
        bufferMem[0].u = verts[vert1].u;
        bufferMem[0].v = verts[vert1].v;

        bufferMem[1].x = verts[vert2].x + offsetX;
        bufferMem[1].y = verts[vert2].y + offsetY;
        bufferMem[1].z = verts[vert2].z;
        bufferMem[1].rhw = verts[vert2].rhw;
        bufferMem[1].emissiveColor = verts[vert2].emissiveColor;
        bufferMem[1].u = verts[vert2].u;
        bufferMem[1].v = verts[vert2].v;

        bufferMem[2].x = verts[vert3].x + offsetX;
        bufferMem[2].y = verts[vert3].y + offsetY;
        bufferMem[2].z = verts[vert3].z;
        bufferMem[2].rhw = verts[vert3].rhw;
        bufferMem[2].emissiveColor = verts[vert3].emissiveColor;
        bufferMem[2].u = verts[vert3].u;
        bufferMem[2].v = verts[vert3].v;

        IDirect3DVertexBuffer9_Unlock(CurrentVertexBuffer);

        rxD3D9Im2DRenderFlush();

        hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, D3DPT_TRIANGLELIST, CurrentBaseIndex, 1);

        CurrentBaseIndex += 3;

        return SUCCEEDED(hr);
    }

    return FALSE;
}

RwBool
_rwD3D9Im2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *verts, RwInt32 numVerts)
{
    RwRaster *raster;
    RwIm2DVertex *bufferMem = NULL;
    RwInt32 primCount;

    if (dgGGlobals.curCamera)
    {
        raster = RwCameraGetRaster(dgGGlobals.curCamera);
    }
    else
    {
        raster = RwRasterGetCurrentContext();
    }

    switch (primType)
    {
    case rwPRIMTYPELINELIST:
        primCount = numVerts / 2;
        break;

    case rwPRIMTYPEPOLYLINE:
        primCount = numVerts - 1;
        break;

    case rwPRIMTYPETRILIST:
        primCount = numVerts / 3;
        break;

    case rwPRIMTYPETRISTRIP:
        primCount = numVerts - 2;
        break;

    case rwPRIMTYPETRIFAN:
        primCount = numVerts - 2;
        break;

    default:
        primCount = 0;
        break;
    }

    if (UseOwnVertexBuffer)
    {
        if (CurrentBaseIndex + numVerts > IM2DMAXVERTICES)
        {
            CurrentBaseIndex = 0;

            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, 0, numVerts * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
        }
        else
        {
            IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, CurrentBaseIndex * sizeof(RwIm2DVertex),
                                        numVerts * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                        D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
        }
    }
    else
    {
        RwD3D9DynamicVertexBufferLock(sizeof(RwIm2DVertex), numVerts, (void **)&CurrentVertexBuffer,
                                      (void **)&bufferMem, &CurrentBaseIndex);
    }

    if (bufferMem != NULL)
    {
        HRESULT hr;

        if (raster->nOffsetX == 0 && raster->nOffsetY == 0)
        {
            memcpy(bufferMem, verts, numVerts * sizeof(RwIm2DVertex));
        }
        else
        {
            const RwReal offsetX = raster->nOffsetX;
            const RwReal offsetY = raster->nOffsetY;
            RwInt32 i;

            for (i = 0; i < numVerts; i++)
            {
                bufferMem[i].x = verts[i].x + offsetX;
                bufferMem[i].y = verts[i].y + offsetY;
                bufferMem[i].z = verts[i].z;
                bufferMem[i].rhw = verts[i].rhw;
                bufferMem[i].emissiveColor = verts[i].emissiveColor;
                bufferMem[i].u = verts[i].u;
                bufferMem[i].v = verts[i].v;
            }
        }

        IDirect3DVertexBuffer9_Unlock(CurrentVertexBuffer);

        rxD3D9Im2DRenderFlush();

        hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, _RwD3D9PrimConvTable[primType], CurrentBaseIndex,
                                            primCount);

        CurrentBaseIndex += numVerts;

        return SUCCEEDED(hr);
    }

    return FALSE;
}

/* The index buffer is locked through bufferMem as well: with a pointer of its own VC6 gives it a stack slot of its own,
   where the original's frame has the one */
RwBool
_rwD3D9Im2DRenderIndexedPrimitive(RwPrimitiveType primType, RwIm2DVertex *verts, RwInt32 numVerts,
                                  RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwIm2DVertex *bufferMem = NULL;
    RwRaster *raster = RwCameraGetRaster(dgGGlobals.curCamera);
    RwInt32 primCount;

    switch (primType)
    {
    case rwPRIMTYPELINELIST:
        primCount = numIndices / 2;
        break;

    case rwPRIMTYPEPOLYLINE:
        primCount = numIndices - 1;
        break;

    case rwPRIMTYPETRILIST:
        primCount = numIndices / 3;
        break;

    case rwPRIMTYPETRISTRIP:
        primCount = numIndices - 2;
        break;

    case rwPRIMTYPETRIFAN:
        primCount = numIndices - 2;
        break;

    default:
        primCount = 0;
        break;
    }

    if (numIndices <= numVerts)
    {
        /* Fewer indices than vertices: send the indexed vertices one after the other */
        if (UseOwnVertexBuffer)
        {
            if (CurrentBaseIndex + numIndices > IM2DMAXVERTICES)
            {
                CurrentBaseIndex = 0;

                IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, 0, numIndices * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                            D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
            }
            else
            {
                IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, CurrentBaseIndex * sizeof(RwIm2DVertex),
                                            numIndices * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                            D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
            }
        }
        else
        {
            RwD3D9DynamicVertexBufferLock(sizeof(RwIm2DVertex), numIndices, (void **)&CurrentVertexBuffer,
                                          (void **)&bufferMem, &CurrentBaseIndex);
        }

        if (bufferMem != NULL)
        {
            HRESULT hr;

            if (raster->nOffsetX == 0 && raster->nOffsetY == 0)
            {
                RwInt32 i;

                for (i = 0; i < numIndices; i++)
                {
                    bufferMem[i] = verts[indices[i]];
                }
            }
            else
            {
                const RwReal offsetX = raster->nOffsetX;
                const RwReal offsetY = raster->nOffsetY;
                RwInt32 i;

                for (i = 0; i < numIndices; i++)
                {
                    const RwIm2DVertex *vert = &verts[indices[i]];

                    bufferMem[i].x = vert->x + offsetX;
                    bufferMem[i].y = vert->y + offsetY;
                    bufferMem[i].z = vert->z;
                    bufferMem[i].rhw = vert->rhw;
                    bufferMem[i].emissiveColor = vert->emissiveColor;
                    bufferMem[i].u = vert->u;
                    bufferMem[i].v = vert->v;
                }
            }

            IDirect3DVertexBuffer9_Unlock(CurrentVertexBuffer);

            rxD3D9Im2DRenderFlush();

            hr = IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, _RwD3D9PrimConvTable[primType], CurrentBaseIndex,
                                                primCount);

            CurrentBaseIndex += numIndices;

            return SUCCEEDED(hr);
        }
    }
    else
    {
        /* The vertices as they are, and the indices in the index buffer */

        if (UseOwnVertexBuffer)
        {
            if (CurrentBaseIndex + numVerts > IM2DMAXVERTICES)
            {
                CurrentBaseIndex = 0;

                IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, 0, numVerts * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                            D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
            }
            else
            {
                IDirect3DVertexBuffer9_Lock(CurrentVertexBuffer, CurrentBaseIndex * sizeof(RwIm2DVertex),
                                            numVerts * sizeof(RwIm2DVertex), (void **)&bufferMem,
                                            D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
            }
        }
        else
        {
            RwD3D9DynamicVertexBufferLock(sizeof(RwIm2DVertex), numVerts, (void **)&CurrentVertexBuffer, (void **)&bufferMem,
                                          &CurrentBaseIndex);
        }

        if (bufferMem != NULL)
        {
            if (raster->nOffsetX == 0 && raster->nOffsetY == 0)
            {
                memcpy(bufferMem, verts, numVerts * sizeof(RwIm2DVertex));
            }
            else
            {
                const RwReal offsetX = raster->nOffsetX;
                const RwReal offsetY = raster->nOffsetY;
                RwInt32 i;

                for (i = 0; i < numVerts; i++)
                {
                    bufferMem[i].x = verts[i].x + offsetX;
                    bufferMem[i].y = verts[i].y + offsetY;
                    bufferMem[i].z = verts[i].z;
                    bufferMem[i].rhw = verts[i].rhw;
                    bufferMem[i].emissiveColor = verts[i].emissiveColor;
                    bufferMem[i].u = verts[i].u;
                    bufferMem[i].v = verts[i].v;
                }
            }

            IDirect3DVertexBuffer9_Unlock(CurrentVertexBuffer);

            if (IndexBuffer2D != NULL && numIndices <= IM2DMAXINDICES)
            {
                HRESULT hr;

                if (IB2DOffset + numIndices > IM2DMAXINDICES)
                {
                    IB2DOffset = 0;

                    hr = IDirect3DIndexBuffer9_Lock(IndexBuffer2D, 0, numIndices * sizeof(RwImVertexIndex), (void **)&bufferMem,
                                                    D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
                }
                else
                {
                    hr = IDirect3DIndexBuffer9_Lock(IndexBuffer2D, IB2DOffset * sizeof(RwImVertexIndex),
                                                    numIndices * sizeof(RwImVertexIndex), (void **)&bufferMem,
                                                    D3DLOCK_NOOVERWRITE | D3DLOCK_NOSYSLOCK);
                }

                if (SUCCEEDED(hr))
                {
                    memcpy(bufferMem, indices, numIndices * sizeof(RwImVertexIndex));

                    IDirect3DIndexBuffer9_Unlock(IndexBuffer2D);

                    rxD3D9Im2DRenderFlush();

                    _rwD3D9SetIndices(IndexBuffer2D);

                    hr = IDirect3DDevice9_DrawIndexedPrimitive(_RwD3DDevice, _RwD3D9PrimConvTable[primType], CurrentBaseIndex,
                                                               0, numVerts, IB2DOffset, primCount);

                    IB2DOffset += numIndices;
                }

                CurrentBaseIndex += numVerts;

                return SUCCEEDED(hr);
            }
        }
    }

    return FALSE;
}
