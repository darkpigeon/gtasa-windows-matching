#include <string.h>

/* Direct3D 9 first, so that rwcore.h gives the driver's macros */
#include <d3d9.h>
#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>

#include "../skin.h"
#include "skind3d9.h"
#include "skind3d9instance.h"
#include "skind3d9plain.h"

/* The skin plugin's D3D9 instancing (the SDK's plugin/skin2/d3d9/skind3d9instance.obj in rpskin.lib, which has the
   game's bytes). Android's driver is OpenGL, so only the names come from it and the SDK object, and the bodies come from
   the asm.

   Its bare numbers are D3D9's: a stride grows by the chosen type's size (8 bytes for USHORT4N and SHORT4N, 4 for
   UBYTE4N, D3DCOLOR and DEC3N), three weights fit DEC3N's three fields, a triangle list has 3 indices a triangle, the
   declarations have room for 18 elements and indexRemap one byte-sized entry for each of the 255 bone indices a byte
   holds (#4452) */

/* d3d9raster.c's (the game's copy) and D3D9pipe.c's */
#include "../../../driver/d3d9/d3d9raster.h"
#include "../../../driver/d3d9/D3D9pipe.h"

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

/* The header is worked out from resEntry again after the vertex stream loop and before the triangle list test, as
   the original reloads it there (its slot holds the index copy's count in between). numMeshes is a RwUInt16, as the
   mesh header's count: the original tests it as a word. The original unlocks the index buffer through
   the address of the header's indexBuffer it worked out when clearing it, kept in a slot of its own through the mesh
   loop; reading it through a copy of the header from before the reassignments is one form that gives that, and reading
   it through resEntry + 1 is 4 bytes of frame and 2 instructions off, and through resEntryHeader 50. (fmb,
   2026-11-20) Was FAKEMATCH #1973, accepted by the maintainer as one of equal forms (class T on #3296): `void **ib =
   &resEntryHeader->indexBuffer` gives the same bytes and the same $L lists (rwl), and no witness can choose */
RwResEntry *
_rxD3D9SkinInstance(RpAtomic *atomic, void *owner, RwResEntry **resEntryPoint, RpMeshHeader *meshHeader)
{
    RpGeometry *geometry;
    RpHAnimHierarchy *hierarchy;
    RpSkin *skin;
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9ResEntryHeader *firstHeader;
    RxD3D9InstanceData *instancedData;
    RwResEntry *resEntry;
    const RpMesh *mesh;
    RxVertexIndex *indexBuffer;
    RwUInt16 numMeshes;
    RwUInt32 startIndex;
    RwUInt32 size;
    RwUInt32 lockFlags;
    RwInt32 i;

    /* Get the instance data size */
    size = sizeof(RxD3D9ResEntryHeader) + sizeof(RxD3D9InstanceData) * meshHeader->numMeshes;

    resEntry = RwResourcesAllocateResEntry(owner, resEntryPoint, size, _rwD3D9ResourceEntryInstanceDataDestroy);

    /* Blank the RxD3D9ResEntryHeader & RxD3D9InstanceData's to '0' */
    resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);
    memset(resEntryHeader, 0, size);
    firstHeader = resEntryHeader;

    /* Set the serial number */
    resEntryHeader->serialNumber = meshHeader->serialNum;

    /* Set the number of meshes */
    resEntryHeader->numMeshes = meshHeader->numMeshes;

    /* Create the index buffer */
    indexBuffer = NULL;
    resEntryHeader->indexBuffer = NULL;
    resEntryHeader->totalNumIndex = 0;

    /* Calculate total num indices */
    mesh = (const RpMesh *)(meshHeader + 1);
    numMeshes = meshHeader->numMeshes;
    while (numMeshes--)
    {
        resEntryHeader->totalNumIndex += mesh->numIndices;
        mesh++;
    }

    if (resEntryHeader->totalNumIndex)
    {
        if (RwD3D9IndexBufferCreate(resEntryHeader->totalNumIndex, &(resEntryHeader->indexBuffer)))
        {
            IDirect3DIndexBuffer9_Lock((LPDIRECT3DINDEXBUFFER9)resEntryHeader->indexBuffer, 0, 0, (void **)&indexBuffer,
                                       0);
        }
    }

    /* Primitive type */
    resEntryHeader->primType = _RwD3D9PrimConvTable[RpMeshHeaderGetPrimType(meshHeader)];

    /* Initialize the vertex buffers pointers */
    for (i = 0; i < RWD3D9_MAX_VERTEX_STREAMS; i++)
    {
        resEntryHeader->vertexStream[i].vertexBuffer = NULL;
        resEntryHeader->vertexStream[i].offset = 0;
        resEntryHeader->vertexStream[i].stride = 0;
        resEntryHeader->vertexStream[i].managed = FALSE;
        resEntryHeader->vertexStream[i].geometryFlags = 0;
    }

    /* Vertex Declaration */
    resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);
    resEntryHeader->vertexDeclaration = NULL;

    /* Get the first RxD3D9InstanceData pointer */
    instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

    /* Fill instance data and indices */
    startIndex = 0;
    mesh = (const RpMesh *)(meshHeader + 1);
    numMeshes = meshHeader->numMeshes;
    while (numMeshes--)
    {
        RwUInt32 numIndices = mesh->numIndices;

        /* Number of vertices and Min vertex index */
        _rwD3D9MeshGetNumVerticesMinIndex(mesh->indices, numIndices, &instancedData->numVertices,
                                          &instancedData->minVert);

        /* Primitives */
        switch (resEntryHeader->primType)
        {
            case D3DPT_LINELIST:
                instancedData->numPrimitives = numIndices / 2;
                break;

            case D3DPT_LINESTRIP:
                instancedData->numPrimitives = numIndices - 1;
                break;

            case D3DPT_TRIANGLELIST:
                instancedData->numPrimitives = numIndices / 3;
                break;

            case D3DPT_TRIANGLESTRIP:
                instancedData->numPrimitives = numIndices - 2;
                break;

            case D3DPT_TRIANGLEFAN:
                instancedData->numPrimitives = numIndices - 2;
                break;

            default:
                instancedData->numPrimitives = 0;
                break;
        }

        /* Material */
        instancedData->material = mesh->material;

        /* Vertex shader */
        instancedData->vertexShader = NULL;

        /* The vertex buffer offset */
        instancedData->baseIndex = 0;

        /* Vertex alpha */
        instancedData->vertexAlpha = FALSE;

        /* Set the index buffer */
        if (indexBuffer)
        {
            instancedData->numIndex = numIndices;
            instancedData->startIndex = startIndex;

            /* Fill the index buffer */
            if (instancedData->minVert)
            {
                const RxVertexIndex *indexSrc = mesh->indices;
                RxVertexIndex *indexDst = indexBuffer;
                RwUInt32 n = numIndices;

                while (n--)
                {
                    *indexDst = (RxVertexIndex)(*indexSrc - (RxVertexIndex)instancedData->minVert);
                    indexSrc++;
                    indexDst++;
                }
            }
            else
            {
                memcpy(indexBuffer, mesh->indices, sizeof(RxVertexIndex) * numIndices);
            }

            resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);
            if (resEntryHeader->primType == D3DPT_TRIANGLELIST)
            {
                _rwD3D9SortTriListIndices(indexBuffer, numIndices);
            }

            indexBuffer += numIndices;
            startIndex += numIndices;
        }
        else
        {
            instancedData->numIndex = 0;
            instancedData->startIndex = 0;
        }

        instancedData++;
        mesh++;
    }

    if (indexBuffer)
    {
        IDirect3DIndexBuffer9_Unlock((LPDIRECT3DINDEXBUFFER9)firstHeader->indexBuffer);
    }

    geometry = RpAtomicGetGeometry(atomic);
    hierarchy = RPSKINATOMICGETDATA(atomic)->hierarchy;
    skin = *RPSKINGEOMETRYGETDATA(geometry);

    if (skin)
    {
        /* The vertex shader needs the bone matrices of a mesh at a time when the skin is split */
        if (skin->skinSplitData.meshRLECount)
        {
            skin->platformData.numShaderBones = skin->skinSplitData.boneLimit;
        }
        else
        {
            skin->platformData.numShaderBones = skin->boneData.numUsedBones;
        }

        if (hierarchy)
        {
            skin->platformData.useVertexShader = _rwD3D9SkinUseVertexShader(atomic);
        }
        else
        {
            skin->platformData.useVertexShader = FALSE;
        }
    }

    resEntryHeader->totalNumVertex = geometry->numVertices;

    _rpD3D9SkinAtomicCreateVertexBuffer(atomic, resEntryHeader, (hierarchy != NULL));

    /* What to instance: everything for the vertex shader, and otherwise what the CPU doesn't skin */
    if (!skin->platformData.useVertexShader)
    {
        RwUInt32 flags = RpGeometryGetFlags(geometry);

        lockFlags = rpGEOMETRYLOCKVERTICES;

        if ((flags & rpGEOMETRYNORMALS) == rpGEOMETRYNORMALS)
        {
            lockFlags = rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS;
        }

        if ((flags & rpGEOMETRYPRELIT) == rpGEOMETRYPRELIT)
        {
            lockFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        for (i = 0; i < geometry->numTexCoordSets; i++)
        {
            lockFlags |= (rpGEOMETRYLOCKTEXCOORDS1 << i);
        }

        resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

        if (!resEntryHeader->vertexStream[0].managed)
        {
            lockFlags &= ~resEntryHeader->vertexStream[0].geometryFlags;
        }
    }
    else
    {
        lockFlags = rpGEOMETRYLOCKALL;
    }

    _rpD3D9SkinGeometryReinstance(atomic, resEntryHeader, hierarchy, lockFlags);

    return resEntry;
}

/* The declaration element of a usage, which has to be there */
#define D3D9FINDELEMENT(_n, _usage, _usageIndex)                                                                       \
    do                                                                                                                 \
    {                                                                                                                  \
        (_n) = 0;                                                                                                      \
        while (declaration[(_n)].Usage != (_usage) || declaration[(_n)].UsageIndex != (_usageIndex))                   \
        {                                                                                                              \
            (_n)++;                                                                                                    \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

/* Matches rpskin.lib's skind3d9instance.obj (the game's bytes) under VC6 (asm26, 2026-11-16). What the earlier
   colouring passes were missing was in the source, read off the SDK object with registers masked: the tangents' lock
   mask is VERTICES | TEXCOORDSALL (`test ..., 0FF2h`), the texture coordinates loop counts with a variable of its own
   (n, whose address GetDeclaration is given, is never stored there; with n the loop also indexed texCoords where the
   SDK walks a pointer, and the frame came out 4 bytes off), lockedVertexBuffer is cleared with a memset (a zero of
   its own, eax, apart from n's), and the remap clamp reads matrixRemapIndices through skin again after its store.
   Then 369 -> 0 lines off; the prelight's setup is tagged (#2854), and the remap pointer's order is the one of its
   two that gives the SDK object's code (fm8) */
void
_rpD3D9SkinGeometryReinstance(RpAtomic *atomic, RxD3D9ResEntryHeader *resEntryHeader, RpHAnimHierarchy *hierarchy,
                              RwUInt32 lockedSinceLastInst)
{
    RpGeometry *geometry;
    RpSkin *skin;
    RwUInt32 usageFlags;
    RwInt32 numTextureCoords;
    D3DVERTEXELEMENT9 declaration[18];
    RwUInt8 *lockedVertexBuffer[RWD3D9_MAX_VERTEX_STREAMS];
    RwUInt32 numStreams;
    RwUInt32 n;
    RwUInt32 declarationIndex;

    geometry = RpAtomicGetGeometry(atomic);

    usageFlags = RpD3D9GeometryGetUsageFlags(geometry);

    skin = *RPSKINGEOMETRYGETDATA(geometry);

    numTextureCoords = RpGeometryGetNumTexCoordSets(geometry);

    /* Get the vertex declaration */
    IDirect3DVertexDeclaration9_GetDeclaration((LPDIRECT3DVERTEXDECLARATION9)resEntryHeader->vertexDeclaration,
                                               declaration, &n);

    /* Count the streams */
    numStreams = 0;
    n = 0;
    while (declaration[n].Type != D3DDECLTYPE_UNUSED)
    {
        if (declaration[n].Stream >= numStreams)
        {
            numStreams = declaration[n].Stream + 1;
        }

        n++;
    }

    /* Lock the vertex buffers */
    memset(lockedVertexBuffer, 0, sizeof(lockedVertexBuffer));

    for (n = 0; n < numStreams; n++)
    {
        RxD3D9VertexStream *vertexStream = &resEntryHeader->vertexStream[n];

        if (lockedSinceLastInst == rpGEOMETRYLOCKALL || (lockedSinceLastInst & vertexStream->geometryFlags))
        {
            const RwUInt32 lockSize = vertexStream->stride * resEntryHeader->totalNumVertex;

            if (!vertexStream->managed && !vertexStream->offset)
            {
                lockedSinceLastInst |= vertexStream->geometryFlags;

                IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer, 0, 0,
                                            (void **)&lockedVertexBuffer[n], D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
            }
            else
            {
                IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer, vertexStream->offset,
                                            lockSize, (void **)&lockedVertexBuffer[n], D3DLOCK_NOSYSLOCK);
            }
        }
    }

    /* Positions */
    if (lockedSinceLastInst & rpGEOMETRYLOCKVERTICES)
    {
        D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_POSITION, 0);

        _rpD3D9VertexDeclarationInstV3d(declaration[declarationIndex].Type,
                                        lockedVertexBuffer[declaration[declarationIndex].Stream] +
                                            declaration[declarationIndex].Offset,
                                        geometry->morphTarget[0].verts, resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[declarationIndex].Stream].stride);
    }

    /* Weights and indices, for the vertex shader */
    if (skin && skin->platformData.useVertexShader && lockedSinceLastInst == rpGEOMETRYLOCKALL)
    {
        const RwUInt32 numUsedBones = skin->boneData.numUsedBones;
        RwUInt8 indexRemap[255];
        RwUInt32 stream;

        if (skin->vertexMaps.maxWeights > 1)
        {
            RwMatrixWeights *weights;

            D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_BLENDWEIGHT, 0);

            weights = skin->vertexMaps.matrixWeights;
            stream = declaration[declarationIndex].Stream;

            /* A weight over 1 is clamped */
            for (n = 0; n < resEntryHeader->totalNumVertex; n++)
            {
                if (weights[n].w0 > 1.0f)
                {
                    weights[n].w0 = 1.0f;
                    weights[n].w1 = 0.0f;
                    weights[n].w2 = 0.0f;
                    weights[n].w3 = 0.0f;
                }
            }

            _rpD3D9VertexDeclarationInstWeights(declaration[declarationIndex].Type,
                                                lockedVertexBuffer[stream] + declaration[declarationIndex].Offset,
                                                (const RwV4d *)weights, resEntryHeader->totalNumVertex,
                                                resEntryHeader->vertexStream[stream].stride);
        }

        D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_BLENDINDICES, 0);

        memset(indexRemap, 0, sizeof(indexRemap));

        stream = declaration[declarationIndex].Stream;

        /* Each bone's first constant, 3 a bone */
        if (skin->skinSplitData.meshRLECount)
        {
            RwUInt8 *matrixRemapIndices;
            RwUInt32 numNodes;

            if (skin->skinSplitData.matrixRemapIndices[0] >= hierarchy->numNodes)
            {
                skin->skinSplitData.matrixRemapIndices[0] = 0;
            }

            /* The SDK object reads the pointer through skin again after the clamp's store (`mov esi, [edi+30h]`
               twice), so the local is assigned here and not before the clamp. Of the two orders of these plain
               assignments only this one gives its code (numNodes first: 18 lines off) */
            matrixRemapIndices = skin->skinSplitData.matrixRemapIndices;
            numNodes = hierarchy->numNodes;

            for (n = 0; n < numNodes; n++)
            {
                if (matrixRemapIndices[n] < 0xff)
                {
                    indexRemap[n] = (RwUInt8)(matrixRemapIndices[n] * rpSKIND3D9CONSTANTSPERBONE);
                }
            }
        }
        else
        {
            const RwUInt32 numNodes = hierarchy->numNodes;

            if (numNodes <= _rpSkinGlobals.platform.maxNumBones)
            {
                for (n = 0; n < numNodes; n++)
                {
                    indexRemap[n] = (RwUInt8)(n * rpSKIND3D9CONSTANTSPERBONE);
                }
            }
            else
            {
                const RwUInt8 *usedBoneList = skin->boneData.usedBoneList;

                indexRemap[0] = 0;

                for (n = 0; n < numUsedBones; n++)
                {
                    indexRemap[usedBoneList[n]] = (RwUInt8)(n * rpSKIND3D9CONSTANTSPERBONE);
                }
            }
        }

        _rpD3D9VertexDeclarationInstIndicesRemap(declaration[declarationIndex].Type,
                                                 lockedVertexBuffer[stream] + declaration[declarationIndex].Offset,
                                                 skin->vertexMaps.matrixIndices, indexRemap,
                                                 resEntryHeader->totalNumVertex,
                                                 resEntryHeader->vertexStream[stream].stride);
    }

    /* Normals */
    if ((RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS) && (lockedSinceLastInst & rpGEOMETRYLOCKNORMALS))
    {
        D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_NORMAL, 0);

        _rpD3D9VertexDeclarationInstV3d(declaration[declarationIndex].Type,
                                        lockedVertexBuffer[declaration[declarationIndex].Stream] +
                                            declaration[declarationIndex].Offset,
                                        geometry->morphTarget[0].normals, resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[declarationIndex].Stream].stride);
    }

    /* Tangents */
    if ((usageFlags & rpD3D9GEOMETRYUSAGE_CREATETANGENTS) &&
        (lockedSinceLastInst & (rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKTEXCOORDSALL)))
    {
        D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_TANGENT, 0);

        _rpD3D9VertexDeclarationInstTangent(declaration[declarationIndex].Type,
                                            lockedVertexBuffer[declaration[declarationIndex].Stream] +
                                                declaration[declarationIndex].Offset,
                                            geometry->morphTarget[0].verts, geometry->texCoords[numTextureCoords - 1],
                                            resEntryHeader,
                                            resEntryHeader->vertexStream[declaration[declarationIndex].Stream].stride);
    }

    /* Texture coordinates */
    if (numTextureCoords && (lockedSinceLastInst & rpGEOMETRYLOCKTEXCOORDSALL))
    {
        RwUInt32 i;

        for (i = 0; i < (RwUInt32)numTextureCoords; i++)
        {
            if (lockedSinceLastInst & (rpGEOMETRYLOCKTEXCOORDS1 << i))
            {
                D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_TEXCOORD, i);

                _rpD3D9VertexDeclarationInstV2d(
                    declaration[declarationIndex].Type,
                    lockedVertexBuffer[declaration[declarationIndex].Stream] + declaration[declarationIndex].Offset,
                    (const RwV2d *)geometry->texCoords[i], resEntryHeader->totalNumVertex,
                    resEntryHeader->vertexStream[declaration[declarationIndex].Stream].stride);
            }
        }
    }

    /* Prelight */
    if ((RpGeometryGetFlags(geometry) & rpGEOMETRYPRELIT) && (lockedSinceLastInst & rpGEOMETRYLOCKPRELIGHT))
    {
        RxD3D9InstanceData *instancedData;
        RwUInt8 **vertexBuffer;
        RwUInt32 offset;
        RwUInt32 stride;
        RwUInt32 numMeshes;

        D3D9FINDELEMENT(declarationIndex, D3DDECLUSAGE_COLOR, 0);

        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #2854). */
        /* This order of the five assignments, and the colour pointer as a local, are only what VC6
           needs (the SDK object works the colour argument out ahead of the vertex count) */
        offset = declaration[declarationIndex].Offset;
        stride = resEntryHeader->vertexStream[declaration[declarationIndex].Stream].stride;
        numMeshes = resEntryHeader->numMeshes;
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        vertexBuffer = &lockedVertexBuffer[declaration[declarationIndex].Stream];

        do
        {
            const RwRGBA *color = geometry->preLitLum + instancedData->minVert;

            instancedData->vertexAlpha = _rpD3D9VertexDeclarationInstColor(
                *vertexBuffer + offset + instancedData->minVert * stride, color,
                instancedData->numVertices, stride);

            instancedData++;
        }
        while (--numMeshes);
    }

    /* Unlock the vertex buffers */
    for (n = 0; n < numStreams; n++)
    {
        if (lockedVertexBuffer[n])
        {
            IDirect3DVertexBuffer9_Unlock((LPDIRECT3DVERTEXBUFFER9)resEntryHeader->vertexStream[n].vertexBuffer);
        }
    }
}

/* (r7c9b, 2026-11-17) _rpD3D9SkinAtomicCreateVertexBuffer matches rpskin.lib's skind3d9instance.obj (byte-identical
   to the exe). What got it there:
   - (asm26) the tangents' stream test is `usageFlags & (DYNAMICPOSITIONS | DYNAMICTEXCOORDSALL)` (`test eax, 0FF2h`),
     as in D3D9AtomicDefaultInstanceCallback;
   - (rw25) the destroy loop is a for with the stream pointer set at the top of each pass;
   - (r7c9) the frame follows the SDK object's base registers: the create loop sets
     `vertexStream = &resEntryHeader->vertexStream[n]` on each pass and the meshes' base index reads
     resEntryHeader->vertexStream[0], which keeps numStreams in memory with its edx pieces; the one-stream call's size
     is the create loop's `size`, one function-scope variable;
   - (r26a) the texture coordinates' _rpD3D9FindFormatV2d argument is read at its push (`geometry->texCoords[n]`);
   - (r7c9b) the CPU normals: VC6 writes `stride += 12` as the SDK's memory add (`add [ebp+8], eax`) only when no
     register is free for a load, add and store. With `declarationIndex++` ahead of the stride and flags updates, as
     the prelight block writes it, declarationIndex's 2 holds esi across them, and esi was the last free register;
     with the increment after them the add goes through esi (`mov esi, eax; add esi, eax; mov [ebp+8], esi`).
     Every CPU-skinned block has that order: the positions too fill declaration[declarationIndex] from 0 and
     increment it ahead of their two stream stores (#2971);
   - (fm8) the CPU normals pick stream 0 and work through vertexStream[stream], as every other declaration block
     here picks its stream first (#2971). */
RwBool
_rpD3D9SkinAtomicCreateVertexBuffer(RpAtomic *atomic, RxD3D9ResEntryHeader *resEntryHeader, RwBool hasHierarchy)
{
    const D3DCAPS9 *d3dCaps;
    RpGeometry *geometry;
    RpSkin *skin;
    RwUInt32 geometryFlags;
    RwUInt32 usageFlags;
    RwInt32 numTextureCoords;
    RxD3D9VertexStream *vertexStream;
    D3DVERTEXELEMENT9 declaration[18];
    RwUInt32 declarationIndex;
    RwUInt32 numStreams;
    RwUInt32 stream;
    RwUInt32 n;
    RwUInt32 size;

    d3dCaps = (const D3DCAPS9 *)RwD3D9GetCaps();

    geometry = RpAtomicGetGeometry(atomic);

    skin = *RPSKINGEOMETRYGETDATA(geometry);

    geometryFlags = RpGeometryGetFlags(geometry);

    usageFlags = RpD3D9GeometryGetUsageFlags(geometry);

    numTextureCoords = RpGeometryGetNumTexCoordSets(geometry);

    /* Destroy the old vertex buffers */
    for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
    {
        vertexStream = &resEntryHeader->vertexStream[n];

        if (vertexStream->vertexBuffer != NULL)
        {
            if (vertexStream->managed)
            {
                RwD3D9DestroyVertexBuffer(vertexStream->stride, vertexStream->stride * resEntryHeader->totalNumVertex,
                                          vertexStream->vertexBuffer, vertexStream->offset);
            }
            else if (vertexStream->offset == 0 && !vertexStream->dynamicLock)
            {
                RwD3D9DynamicVertexBufferDestroy(vertexStream->vertexBuffer);
            }

            vertexStream->vertexBuffer = NULL;
        }

        vertexStream->offset = 0;
        vertexStream->stride = 0;
        vertexStream->geometryFlags = 0;
        vertexStream->managed = FALSE;
        vertexStream->dynamicLock = FALSE;
    }

    vertexStream = &resEntryHeader->vertexStream[0];

    /* What's skinned by the CPU goes in a dynamic stream of its own */
    if (!(usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICMASK) &&
        (skin == NULL || skin->platformData.useVertexShader || !hasHierarchy ||
         _rwD3D9SkinNeedsAManagedVertexBuffer(atomic, resEntryHeader)))
    {
        numStreams = 1;
        vertexStream[0].managed = TRUE;
    }
    else
    {
        numStreams = 2;
        vertexStream[0].managed = FALSE;
        vertexStream[1].managed = TRUE;

        _rpD3D9AddDynamicGeometry(geometry);
    }

    if (skin && skin->platformData.useVertexShader)
    {
        /* Positions */
        stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS) ? 0 : numStreams - 1;

        declaration[0].Stream = (WORD)stream;
        declaration[0].Offset = (WORD)vertexStream[stream].stride;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;

        vertexStream[stream].stride = sizeof(RwV3d);
        vertexStream[stream].geometryFlags = rpGEOMETRYLOCKVERTICES;

        declarationIndex = 1;

        /* Normals */
        if (geometryFlags & rpGEOMETRYNORMALS)
        {
            stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICNORMALS) ? 0 : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;

            if (d3dCaps->DeclTypes & D3DDTCAPS_DEC3N)
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                vertexStream[stream].stride += sizeof(RwUInt32);
            }
            else
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
                vertexStream[stream].stride += sizeof(RwV3d);
            }

            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_NORMAL;
            declaration[declarationIndex].UsageIndex = 0;

            vertexStream[stream].geometryFlags |= rpGEOMETRYLOCKNORMALS;

            declarationIndex++;
        }

        /* Tangents */
        if (usageFlags & rpD3D9GEOMETRYUSAGE_CREATETANGENTS)
        {
            stream = (usageFlags & (rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS | rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDSALL))
                         ? 0
                         : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;

            if (d3dCaps->DeclTypes & D3DDTCAPS_DEC3N)
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                vertexStream[stream].stride += sizeof(RwUInt32);
            }
            else
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
                vertexStream[stream].stride += sizeof(RwV3d);
            }

            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TANGENT;
            declaration[declarationIndex].UsageIndex = 0;

            declarationIndex++;
        }

        /* Prelight */
        if (geometryFlags & rpGEOMETRYPRELIT)
        {
            stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT) ? 0 : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_COLOR;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;

            vertexStream[stream].stride += sizeof(RwRGBA);
            vertexStream[stream].geometryFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        /* Texture coordinates */
        for (n = 0; n < (RwUInt32)numTextureCoords; n++)
        {
            stream = (usageFlags & (rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS1 << n)) ? 0 : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;
            declaration[declarationIndex].Type =
                _rpD3D9FindFormatV2d((const RwV2d *)geometry->texCoords[n], resEntryHeader->totalNumVertex);
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = (BYTE)n;

            vertexStream[stream].stride += _rpD3D9VertexDeclarationGetSize(declaration[declarationIndex].Type);
            vertexStream[stream].geometryFlags |= (rpGEOMETRYLOCKTEXCOORDS1 << n);

            declarationIndex++;
        }

        /* The bones, in the last stream */
        stream = numStreams - 1;

        if (skin->vertexMaps.maxWeights > 1)
        {
            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;

            if (skin->vertexMaps.maxWeights >= rpSKINMAXWEIGHTS)
            {
                if (d3dCaps->DeclTypes & D3DDTCAPS_USHORT4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_USHORT4N;
                    vertexStream[stream].stride += 8;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_SHORT4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_SHORT4N;
                    vertexStream[stream].stride += 8;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_UBYTE4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_UBYTE4N;
                    vertexStream[stream].stride += 4;
                }
                else
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
                    vertexStream[stream].stride += 4;
                }
            }
            else if (skin->vertexMaps.maxWeights >= 3)
            {
                if (d3dCaps->DeclTypes & D3DDTCAPS_DEC3N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                    vertexStream[stream].stride += 4;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_USHORT4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_USHORT4N;
                    vertexStream[stream].stride += 8;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_SHORT4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_SHORT4N;
                    vertexStream[stream].stride += 8;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_UBYTE4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_UBYTE4N;
                    vertexStream[stream].stride += 4;
                }
                else
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
                    vertexStream[stream].stride += 4;
                }
            }
            else
            {
                if (d3dCaps->DeclTypes & D3DDTCAPS_USHORT2N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_USHORT2N;
                    vertexStream[stream].stride += 4;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_SHORT2N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_SHORT2N;
                    vertexStream[stream].stride += 4;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_DEC3N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                    vertexStream[stream].stride += 4;
                }
                else if (d3dCaps->DeclTypes & D3DDTCAPS_UBYTE4N)
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_UBYTE4N;
                    vertexStream[stream].stride += 4;
                }
                else
                {
                    declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
                    vertexStream[stream].stride += 4;
                }
            }

            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_BLENDWEIGHT;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
        }

        declaration[declarationIndex].Stream = (WORD)stream;
        declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;

        if (skin->vertexMaps.maxWeights >= 3)
        {
            if (d3dCaps->DeclTypes & D3DDTCAPS_UBYTE4)
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_UBYTE4;
                vertexStream[stream].stride += 4;
            }
            else
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_SHORT4;
                vertexStream[stream].stride += 8;
            }
        }
        else
        {
            declaration[declarationIndex].Type = D3DDECLTYPE_SHORT2;
            vertexStream[stream].stride += 4;
        }

        declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
        declaration[declarationIndex].Usage = D3DDECLUSAGE_BLENDINDICES;
        declaration[declarationIndex].UsageIndex = 0;
        declarationIndex++;
    }
    else
    {
        /* Positions */
        declarationIndex = 0;

        declaration[declarationIndex].Stream = 0;
        declaration[declarationIndex].Offset = (WORD)vertexStream[0].stride;
        declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
        declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
        declaration[declarationIndex].Usage = D3DDECLUSAGE_POSITION;
        declaration[declarationIndex].UsageIndex = 0;
        declarationIndex++;

        vertexStream[0].stride = sizeof(RwV3d);
        vertexStream[0].geometryFlags = rpGEOMETRYLOCKVERTICES;

        /* Normals */
        if (geometryFlags & rpGEOMETRYNORMALS)
        {
            /* The block picks its stream first and works through vertexStream[stream], as every other declaration
               block of this function does: the shader branch's normals with the same statements under
               `stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICNORMALS) ? 0 : numStreams - 1;`, its bones under
               a fixed `stream = numStreams - 1;`, and this branch's prelight and texture coordinates. CPU-skinned
               normals always go in the dynamic stream, so here the pick is 0. Through [0] or ->, VC6 folds the
               positions' stored 12 into the stride (59 masked off, #2941/#2964); through [stream] it gives the SDK
               object's `mov si, ax` and `or word ptr [ebp+0ch], cx`. */
            stream = 0;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_NORMAL;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;

            vertexStream[stream].stride += sizeof(RwV3d);
            vertexStream[stream].geometryFlags |= rpGEOMETRYLOCKNORMALS;
        }

        /* Prelight */
        if (geometryFlags & rpGEOMETRYPRELIT)
        {
            stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT) ? 0 : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_COLOR;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;

            vertexStream[stream].stride += sizeof(RwRGBA);
            vertexStream[stream].geometryFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        /* Texture coordinates */
        for (n = 0; n < (RwUInt32)numTextureCoords; n++)
        {
            stream = (usageFlags & (rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS1 << n)) ? 0 : numStreams - 1;

            declaration[declarationIndex].Stream = (WORD)stream;
            declaration[declarationIndex].Offset = (WORD)vertexStream[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT2;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = (BYTE)n;
            declarationIndex++;

            vertexStream[stream].stride += sizeof(RwV2d);
            vertexStream[stream].geometryFlags |= (rpGEOMETRYLOCKTEXCOORDS1 << n);
        }
    }

    /* The end */
    declaration[declarationIndex].Stream = 0xff;
    declaration[declarationIndex].Offset = 0;
    declaration[declarationIndex].Type = D3DDECLTYPE_UNUSED;
    declaration[declarationIndex].Method = 0;
    declaration[declarationIndex].Usage = 0;
    declaration[declarationIndex].UsageIndex = 0;

    RwD3D9CreateVertexDeclaration(declaration, &resEntryHeader->vertexDeclaration);

    /* Streams with nothing in them aren't used */
    while (numStreams > 1 && vertexStream[numStreams - 1].stride == 0)
    {
        numStreams--;
    }

    if (numStreams == 1 && vertexStream[0].managed)
    {
        size = vertexStream[0].stride * resEntryHeader->totalNumVertex;

        if (!RwD3D9CreateVertexBuffer(vertexStream[0].stride, size, &vertexStream[0].vertexBuffer,
                                      &vertexStream[0].offset))
        {
            return FALSE;
        }
    }
    else
    {
        for (n = 0; n < numStreams; n++)
        {
            vertexStream = &resEntryHeader->vertexStream[n];

            size = vertexStream->stride * resEntryHeader->totalNumVertex;

            if (vertexStream->managed && (d3dCaps->DevCaps2 & D3DDEVCAPS2_STREAMOFFSET))
            {
                if (!RwD3D9CreateVertexBuffer(vertexStream->stride, size, &vertexStream->vertexBuffer,
                                              &vertexStream->offset))
                {
                    return FALSE;
                }
            }
            else
            {
                if (!skin->platformData.useVertexShader &&
                    ((d3dCaps->DevCaps2 & D3DDEVCAPS2_STREAMOFFSET) || numStreams == 1))
                {
                    vertexStream->dynamicLock = TRUE;
                }
                else if (!RwD3D9DynamicVertexBufferCreate(size, &vertexStream->vertexBuffer))
                {
                    return FALSE;
                }

                vertexStream->managed = FALSE;
                vertexStream->offset = 0;
            }
        }

        if (numStreams > 1)
        {
            RxD3D9InstanceData *instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

            if (d3dCaps->DevCaps2 & D3DDEVCAPS2_STREAMOFFSET)
            {
                resEntryHeader->useOffsets = TRUE;
            }

            n = resEntryHeader->numMeshes;
            do
            {
                instancedData->baseIndex = instancedData->minVert;
                instancedData++;
            }
            while (--n);

            return TRUE;
        }
    }

    /* The meshes' first vertex in the vertex buffer */
    {
        RxD3D9InstanceData *instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

        resEntryHeader->useOffsets = FALSE;

        n = resEntryHeader->numMeshes;
        do
        {
            instancedData->baseIndex = instancedData->minVert +
                                       resEntryHeader->vertexStream[0].offset / resEntryHeader->vertexStream[0].stride;
            instancedData++;
        }
        while (--n);
    }

    return TRUE;
}
