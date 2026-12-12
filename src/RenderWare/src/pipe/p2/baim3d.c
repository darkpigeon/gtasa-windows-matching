#include "baim3d.h"

#include <string.h>

#include "d3d9/im3dpipe.h"
#include "../../plcore/baerr.h"

/* The number left in this file is a triangle's 3 indices (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/baim3d.c#1 $";

/* The SDK's own baim3d.obj (rwcore.lib) has the game's bytes for every function here, and the same members */

/* the most vertices RwIm3DTransform takes (its indices are 16 bits: 65536 pass, and numElements then holds 0) */
#define rwIM3DMAXVERTICES 65536  /* real name unknown */

RwModuleInfo _rwIm3DModule;

rwImmediGlobals *_rwIm3DGlobals = NULL;

void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags)
{
    if (numVerts > rwIM3DMAXVERTICES)
    {
        RWERRORCORE((E_RX_TOOMANYVERTS));
    }
    else
    {
        RWIM3DGLOBAL(curPool).numElements = (RwUInt16)numVerts;
        RWIM3DGLOBAL(curPool).elements = (void *)pVerts;
        RWIM3DGLOBAL(curPool).stride = sizeof(RwIm3DVertex);

        RWIM3DGLOBAL(curPool).stash.ltm = ltm;
        RWIM3DGLOBAL(curPool).stash.flags = flags | rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA;

        if (RxPipelineExecute(RWIM3DGLOBAL(im3DTransformPipeline), (void *)&RWIM3DGLOBAL(curPool), TRUE))
        {
            return pVerts;
        }
    }

    return NULL;
}

RwBool RwIm3DEnd(void)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (!im3dactive)
    {
        return FALSE;
    }

    memset(&RWIM3DGLOBAL(curPool), 0, sizeof(rwIm3DPool));

    return TRUE;
}

RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = indices;
        stash->numIndices = numIndices;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            stash->numIndices = numIndices - (numIndices % 3); /* whole triangles */
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            stash->numIndices = numIndices - (numIndices % 2);
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            RWERRORCORE((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        RWERRORCORE((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = NULL;
        stash->primType = primType;
        stash->indices = NULL;
        stash->numIndices = RWIM3DGLOBAL(curPool).numElements;

        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
            break;
        }
        default:
        {
            RWERRORCORE((E_RX_INVALIDPRIMTYPE, primType));
            break;
        }
        }

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            return TRUE;
        }
    }
    else
    {
        RWERRORCORE((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3)
{
    RwBool im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);
    RxHeap *heap = RxHeapGetGlobalHeap();

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        stash->primType = rwPRIMTYPETRILIST;
        stash->indices = NULL;
        stash->numIndices = 3; /* one triangle */

        stash->indices = (RxVertexIndex *)RxHeapAlloc(heap, 3 * sizeof(RxVertexIndex));

        stash->indices[0] = (RxVertexIndex)vert1;
        stash->indices[1] = (RxVertexIndex)vert2;
        stash->indices[2] = (RxVertexIndex)vert3;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        RWERRORCORE((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2)
{
    RwBool im3dactive;
    RxHeap *heap;

    heap = RxHeapGetGlobalHeap();

    im3dactive = (RWIM3DGLOBAL(curPool).elements != NULL);

    if (im3dactive)
    {
        _rwIm3DPoolStash *stash = &RWIM3DGLOBAL(curPool).stash;

        stash->pipeline = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        stash->primType = rwPRIMTYPELINELIST;
        stash->indices = NULL;
        stash->numIndices = 2;

        stash->indices = (RxVertexIndex *)RxHeapAlloc(heap, 2 * sizeof(RxVertexIndex));

        stash->indices[0] = (RxVertexIndex)vert1;
        stash->indices[1] = (RxVertexIndex)vert2;

        if (RxPipelineExecute(stash->pipeline, (void *)stash, FALSE))
        {
            RxHeapFree(heap, stash->indices);
            return TRUE;
        }

        RxHeapFree(heap, stash->indices);
    }
    else
    {
        RWERRORCORE((E_RX_IM3DNOTACTIVE));
    }

    return FALSE;
}

RxPipeline *RwIm3DGetTransformPipeline(void)
{
    return RWIM3DGLOBAL(im3DTransformPipeline);
}

RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType)
{
    RxPipeline *result = NULL;

    switch (primType)
    {
    case rwPRIMTYPETRILIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triList;
        break;
    }
    case rwPRIMTYPETRIFAN:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
        break;
    }
    case rwPRIMTYPETRISTRIP:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).triStrip;
        break;
    }
    case rwPRIMTYPELINELIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).lineList;
        break;
    }
    case rwPRIMTYPEPOLYLINE:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).polyLine;
        break;
    }
    case rwPRIMTYPEPOINTLIST:
    {
        result = RWIM3DGLOBAL(im3DRenderPipelines).pointList;
        break;
    }
    default:
    {
        RWERRORCORE((E_RX_INVALIDPRIMTYPE, primType));
        break;
    }
    }

    return result;
}

RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline)
{
    RWIM3DGLOBAL(im3DTransformPipeline) = pipeline != NULL ? pipeline : RWIM3DGLOBAL(platformIm3DTransformPipeline);

    return RWIM3DGLOBAL(im3DTransformPipeline);
}

RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType)
{
    if (pipeline != NULL)
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triList = pipeline;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triFan = pipeline;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).triStrip = pipeline;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).lineList = pipeline;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).polyLine = pipeline;
            break;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            RWIM3DGLOBAL(im3DRenderPipelines).pointList = pipeline;
            break;
        }
        default:
        {
            RWERRORCORE((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
        }
    }
    else
    {
        switch (primType)
        {
        case rwPRIMTYPETRILIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triList = RWIM3DGLOBAL(platformIm3DRenderPipelines).triList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triList = NULL;
            }
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triList;
            break;
        }
        case rwPRIMTYPETRIFAN:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triFan = RWIM3DGLOBAL(platformIm3DRenderPipelines).triFan;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triFan = NULL;
            }
            pipeline = RWIM3DGLOBAL(im3DRenderPipelines).triFan;
            break;
        }
        case rwPRIMTYPETRISTRIP:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triStrip = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).triStrip = NULL;
            }
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).triStrip;
            break;
        }
        case rwPRIMTYPELINELIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).lineList = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).lineList = NULL;
            }
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).lineList;
            break;
        }
        case rwPRIMTYPEPOLYLINE:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).polyLine = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).polyLine = NULL;
            }
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).polyLine;
            break;
        }
        case rwPRIMTYPEPOINTLIST:
        {
            if (RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList != NULL)
            {
                RWIM3DGLOBAL(im3DRenderPipelines).pointList = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            }
            else
            {
                RWIM3DGLOBAL(im3DRenderPipelines).pointList = NULL;
            }
            pipeline = RWIM3DGLOBAL(platformIm3DRenderPipelines).pointList;
            break;
        }
        default:
        {
            RWERRORCORE((E_RX_INVALIDPRIMTYPE, primType));
            return NULL;
        }
        }
    }

    return pipeline;
}

rwIm3DPool *_rwIm3DGetPool(void)
{
    rwIm3DPool *pool = &RWIM3DGLOBAL(curPool);

    return pool;
}

void *_rwIm3DClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DDestroyPlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines));
    _rwIm3DDestroyPlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline));

    _rwIm3DModule.numInstances--;

    return instance;
}

void *_rwIm3DOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rwIm3DModule.globalsOffset = offset;

    _rwIm3DGlobals = RWPLUGINOFFSET(rwImmediGlobals, RwEngineInstance, offset);

    _rwIm3DModule.numInstances++;

    memset(_rwIm3DGlobals, 0, sizeof(rwImmediGlobals));

    if (_rwIm3DCreatePlatformTransformPipeline(&RWIM3DGLOBAL(platformIm3DTransformPipeline)) &&
        _rwIm3DCreatePlatformRenderPipelines(&RWIM3DGLOBAL(platformIm3DRenderPipelines)))
    {
        return instance;
    }

    _rwIm3DClose(instance, offset, size);

    return NULL;
}
