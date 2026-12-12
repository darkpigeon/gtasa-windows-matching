/* Direct3D 9's C interfaces (the DirectX 9 SDK's), first as in d3d9dxttex.c */
#include <d3d9.h>
#include <rwcore.h>
#include <stdint.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/d3d9/native.c#2 $";

/* PC's native geometry and world sector streaming, the D3D9 driver's (the SDK's world/pipe/p2/d3d9/native.obj in
   rpworld.lib, which has the game's bytes). Android's native.cpp is its OpenGL driver's, so only the names and signatures
   come from it, and the bodies come from the asm. */

#include "../../../../driver/d3d9/d3d9device.h"

/* defined in the D3D9 driver's rasters (the game's copy of d3d9raster.c) */
#include "../../../../driver/d3d9/d3d9raster.h"

/* The platform's ID, written before the instanced data: the SDK object's 4-byte .data (static there too). The exe's 8
   zero bytes after it, ahead of D3D9Transform, are the linker's padding, as d3d9vertexshaderutils.obj's .data is
   16-aligned. */
static RwUInt32 Id = rwID_PCD3D9;

/* the most elements a vertex declaration is read into or written out of here */
#define NATIVEMAXDECLARATIONELEMENTS 20  /* real name unknown */

RwStream *_rpGeometryNativeWrite(RwStream *stream, const RpGeometry *geometry)
{
    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
    {
        RxD3D9ResEntryHeader *resEntryHeader;
        RxD3D9InstanceData *instancedData;
        RxD3D9VertexStream *vertexStream;
        D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
        RwUInt32 numElements;
        RwUInt32 size;
        RwUInt32 numMeshes;
        RwUInt32 n;

        resEntryHeader = (RxD3D9ResEntryHeader *)(geometry->repEntry + 1);

        size = sizeof(RwUInt32) + sizeof(RwUInt32) + geometry->repEntry->size;

        IDirect3DVertexDeclaration9_GetDeclaration((IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration,
                                                   declaration, &numElements);

        size += sizeof(RwUInt32) + numElements * sizeof(D3DVERTEXELEMENT9);

        if (resEntryHeader->indexBuffer != NULL)
        {
            size += resEntryHeader->totalNumIndex * sizeof(RwUInt16);
        }

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            size += sizeof(RxD3D9VertexStream);

            if (resEntryHeader->vertexStream[n].vertexBuffer != NULL)
            {
                size += resEntryHeader->totalNumVertex * resEntryHeader->vertexStream[n].stride;
            }
        }

        /* the materials are written as their indices in the geometry's list */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            instancedData->material =
                (RpMaterial *)_rpMaterialListFindMaterialIndex(&geometry->matList, instancedData->material);
            instancedData++;
        }

        if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &Id, sizeof(Id)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &geometry->repEntry->size, sizeof(RwInt32)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, geometry->repEntry + 1, geometry->repEntry->size))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &numElements, sizeof(RwUInt32)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, declaration, numElements * sizeof(D3DVERTEXELEMENT9)))
        {
            return NULL;
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwUInt16 *indices = NULL;
            RwStream *written;

            IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer, 0, 0, (void **)&indices,
                                       0);

            written = NULL;
            if (indices != NULL)
            {
                written = RwStreamWrite(stream, indices, resEntryHeader->totalNumIndex * sizeof(RwUInt16));

                IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer);
            }

            if (written == NULL)
            {
                return NULL;
            }
        }

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            vertexStream = &resEntryHeader->vertexStream[n];

            if (!RwStreamWrite(stream, vertexStream, sizeof(RxD3D9VertexStream)))
            {
                return NULL;
            }

            if (vertexStream->vertexBuffer != NULL)
            {
                RwUInt8 *vertices;
                RwStream *written;

                if (IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer,
                                                vertexStream->offset,
                                                vertexStream->stride * resEntryHeader->totalNumVertex,
                                                (void **)&vertices, D3DLOCK_NOSYSLOCK) != D3D_OK)
                {
                    return NULL;
                }

                written = RwStreamWrite(stream, vertices, vertexStream->stride * resEntryHeader->totalNumVertex);

                IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer);

                if (written == NULL)
                {
                    return NULL;
                }
            }
        }

        /* and back to the materials */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            /* the ports' (#4835): the material's index, kept in the pointer, back through a pointer-sized integer */
            instancedData->material =
                _rpMaterialListGetMaterial(&geometry->matList, (RwInt32)(intptr_t)instancedData->material);
            instancedData++;
        }
    }

    return stream;
}

RpGeometry *_rpGeometryNativeRead(RwStream *stream, RpGeometry *geometry)
{
    RwUInt32 size;
    RwUInt32 version;
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RxD3D9VertexStream *vertexStream;
    D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
    RwUInt32 id;
    RwUInt32 resEntrySize;
    RwUInt32 numElements;
    RwUInt32 numStreams;
    RwUInt32 numMeshes;
    RwBool failed;
    RwUInt32 n;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &id, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        if (id != rwID_PCD3D9)
        {
            return NULL;
        }

        if (RwStreamRead(stream, &resEntrySize, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        geometry->repEntry =
            (RwResEntry *)RwMalloc(sizeof(RwResEntry) + resEntrySize, rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
        geometry->repEntry->link.next = NULL;
        geometry->repEntry->link.prev = NULL;
        geometry->repEntry->owner = (void *)geometry;
        geometry->repEntry->size = resEntrySize;
        geometry->repEntry->ownerRef = &geometry->repEntry;
        geometry->repEntry->destroyNotify = _rwD3D9ResourceEntryInstanceDataDestroy;

        if (RwStreamRead(stream, geometry->repEntry + 1, resEntrySize) != resEntrySize)
        {
            return NULL;
        }

        size -= resEntrySize;

        resEntryHeader = (RxD3D9ResEntryHeader *)(geometry->repEntry + 1);

        /* none of the pointers that were written are any good */
        resEntryHeader->indexBuffer = NULL;
        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            resEntryHeader->vertexStream[n].vertexBuffer = NULL;
        }
        resEntryHeader->vertexDeclaration = NULL;

        if (RwStreamRead(stream, &numElements, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        if (RwStreamRead(stream, declaration, numElements * sizeof(D3DVERTEXELEMENT9)) !=
            numElements * sizeof(D3DVERTEXELEMENT9))
        {
            return NULL;
        }

        size -= numElements * sizeof(D3DVERTEXELEMENT9);

        RwD3D9CreateVertexDeclaration(declaration, &resEntryHeader->vertexDeclaration);

        if (resEntryHeader->totalNumIndex != 0)
        {
            if (!RwD3D9IndexBufferCreate(resEntryHeader->totalNumIndex, &resEntryHeader->indexBuffer))
            {
                _rwD3D9ResourceEntryInstanceDataDestroy(geometry->repEntry);
                return NULL;
            }
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwUInt16 *indices = NULL;
            RwUInt32 bytesRead = 0;
            RwUInt32 indicesSize;

            IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer, 0, 0, (void **)&indices,
                                       0);

            indicesSize = resEntryHeader->totalNumIndex * sizeof(RwUInt16);

            if (indices != NULL)
            {
                bytesRead = RwStreamRead(stream, indices, indicesSize);

                IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer);
            }

            if (bytesRead == indicesSize)
            {
                size -= bytesRead;
            }
            else
            {
                _rwD3D9ResourceEntryInstanceDataDestroy(geometry->repEntry);
                return NULL;
            }
        }

        numStreams = 0;
        failed = TRUE;
        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            vertexStream = &resEntryHeader->vertexStream[n];

            if (RwStreamRead(stream, vertexStream, sizeof(RxD3D9VertexStream)) != sizeof(RxD3D9VertexStream))
            {
                failed = TRUE;
                break;
            }

            size -= sizeof(RxD3D9VertexStream);

            if (vertexStream->vertexBuffer != NULL)
            {
                RwUInt32 vertexBufferSize;
                RwBool created;

                numStreams++;

                vertexBufferSize = resEntryHeader->totalNumVertex * vertexStream->stride;

                if (geometry->numMorphTargets > 1)
                {
                    vertexStream->managed = FALSE;
                    created = RwD3D9DynamicVertexBufferCreate(vertexBufferSize, &vertexStream->vertexBuffer);
                }
                else
                {
                    vertexStream->managed = TRUE;
                    created = RwD3D9CreateVertexBuffer(vertexStream->stride, vertexBufferSize,
                                                       &vertexStream->vertexBuffer, &vertexStream->offset);
                }

                /* a stream that can't be created is skipped, unless the one before it was read (and then it's locked
                   anyway): that's what the game does */
                if (created || !failed)
                {
                    RwUInt8 *vertices;
                    RwUInt32 bytesRead;

                    failed = TRUE;

                    if (vertexStream->managed)
                    {
                        IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer,
                                                    vertexStream->offset, vertexBufferSize, (void **)&vertices,
                                                    D3DLOCK_NOSYSLOCK);
                    }
                    else
                    {
                        IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer,
                                                    vertexStream->offset, vertexBufferSize, (void **)&vertices,
                                                    D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK);
                    }

                    bytesRead = RwStreamRead(stream, vertices, vertexBufferSize);

                    IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer);

                    if (bytesRead == vertexBufferSize)
                    {
                        failed = FALSE;
                        size -= bytesRead;
                    }
                }
            }
        }

        if (failed)
        {
            _rwD3D9ResourceEntryInstanceDataDestroy(geometry->repEntry);
            return NULL;
        }

        /* with more than one stream, each mesh's base index is in its own vertices */
        if (numStreams > 1)
        {
            if (_RwD3D9DeviceCaps.DevCaps2 & D3DDEVCAPS2_STREAMOFFSET)
            {
                resEntryHeader->useOffsets = TRUE;
            }

            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            numMeshes = resEntryHeader->numMeshes;
            do
            {
                instancedData->baseIndex = instancedData->minVert;
                instancedData++;
            }
            while (--numMeshes);
        }
        else
        {
            resEntryHeader->useOffsets = FALSE;

            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            numMeshes = resEntryHeader->numMeshes;
            do
            {
                instancedData->baseIndex =
                    instancedData->minVert + resEntryHeader->vertexStream[0].offset / resEntryHeader->vertexStream[0].stride;
                instancedData++;
            }
            while (--numMeshes);
        }

        /* the materials were written as their indices in the geometry's list */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            /* the ports' (#4835): the material's index, kept in the pointer, back through a pointer-sized integer */
            instancedData->material =
                _rpMaterialListGetMaterial(&geometry->matList, (RwInt32)(intptr_t)instancedData->material);
            instancedData++;
        }

        return geometry;
    }

    RWERROR((E_RW_BADVERSION));

    return NULL;
}

RwInt32 _rpGeometryNativeSize(const RpGeometry *geometry)
{
    RwInt32 size = 0;

    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
    {
        const RxD3D9ResEntryHeader *resEntryHeader;
        D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
        RwUInt32 numElements;
        RwUInt32 n;

        resEntryHeader = (const RxD3D9ResEntryHeader *)(geometry->repEntry + 1);

        size = rwCHUNKHEADERSIZE + sizeof(RwUInt32) + sizeof(RwUInt32) + geometry->repEntry->size;

        IDirect3DVertexDeclaration9_GetDeclaration((IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration,
                                                   declaration, &numElements);

        size += sizeof(RwUInt32) + numElements * sizeof(D3DVERTEXELEMENT9);

        size += resEntryHeader->totalNumIndex * sizeof(RwUInt16);

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            size += sizeof(RxD3D9VertexStream);

            if (resEntryHeader->vertexStream[n].vertexBuffer != NULL)
            {
                size += resEntryHeader->totalNumVertex * resEntryHeader->vertexStream[n].stride;
            }
        }
    }

    return size;
}

RwStream *_rpWorldSectorNativeWrite(RwStream *stream, const RpWorldSector *sector)
{
    RpWorld *world;

    world = RpWorldSectorGetWorld(sector);

    if (RpWorldGetFlags(world) & rpWORLDNATIVE)
    {
        RxD3D9ResEntryHeader *resEntryHeader;
        RxD3D9InstanceData *instancedData;
        RxD3D9VertexStream *vertexStream;
        D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
        RwUInt32 numElements;
        RwUInt32 size;
        RwUInt32 numMeshes;
        RwUInt32 n;

        resEntryHeader = (RxD3D9ResEntryHeader *)(sector->repEntry + 1);

        size = sizeof(RwUInt32) + sizeof(RwUInt32) + sector->repEntry->size;

        IDirect3DVertexDeclaration9_GetDeclaration((IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration,
                                                   declaration, &numElements);

        size += sizeof(RwUInt32) + numElements * sizeof(D3DVERTEXELEMENT9);

        if (resEntryHeader->indexBuffer != NULL)
        {
            size += resEntryHeader->totalNumIndex * sizeof(RwUInt16);
        }

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            size += sizeof(RxD3D9VertexStream);

            if (resEntryHeader->vertexStream[n].vertexBuffer != NULL)
            {
                size += resEntryHeader->totalNumVertex * resEntryHeader->vertexStream[n].stride;
            }
        }

        /* the materials are written as their indices in the world's list */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            instancedData->material =
                (RpMaterial *)_rpMaterialListFindMaterialIndex(&world->matList, instancedData->material);
            instancedData++;
        }

        if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, size))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &Id, sizeof(Id)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &sector->repEntry->size, sizeof(RwInt32)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, sector->repEntry + 1, sector->repEntry->size))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, &numElements, sizeof(RwUInt32)))
        {
            return NULL;
        }

        if (!RwStreamWrite(stream, declaration, numElements * sizeof(D3DVERTEXELEMENT9)))
        {
            return NULL;
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwUInt16 *indices = NULL;
            RwStream *written = NULL;

            IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer, 0, 0, (void **)&indices,
                                       0);

            if (indices != NULL)
            {
                written = RwStreamWrite(stream, indices, resEntryHeader->totalNumIndex * sizeof(RwUInt16));
            }

            IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer);

            if (written == NULL)
            {
                return NULL;
            }
        }

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            vertexStream = &resEntryHeader->vertexStream[n];

            if (!RwStreamWrite(stream, vertexStream, sizeof(RxD3D9VertexStream)))
            {
                return NULL;
            }

            if (vertexStream->vertexBuffer != NULL)
            {
                RwUInt8 *vertices;
                RwStream *written;

                /* a buffer that won't lock is skipped, not a failure */
                if (IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer,
                                                vertexStream->offset,
                                                vertexStream->stride * resEntryHeader->totalNumVertex,
                                                (void **)&vertices, D3DLOCK_NOSYSLOCK) == D3D_OK)
                {
                    written = RwStreamWrite(stream, vertices, vertexStream->stride * resEntryHeader->totalNumVertex);

                    IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer);

                    if (written == NULL)
                    {
                        return NULL;
                    }
                }
            }
        }

        /* and back to the materials */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            /* the ports' (#4835): the material's index, kept in the pointer, back through a pointer-sized integer */
            instancedData->material =
                _rpMaterialListGetMaterial(&world->matList, (RwInt32)(intptr_t)instancedData->material);
            instancedData++;
        }
    }

    return stream;
}

RpWorldSector *_rpWorldSectorNativeRead(RwStream *stream, RpWorldSector *sector)
{
    RpWorld *world;
    RwUInt32 size;
    RwUInt32 version;

    world = RpWorldSectorGetWorld(sector);

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RxD3D9ResEntryHeader *resEntryHeader;
        RxD3D9InstanceData *instancedData;
        RxD3D9VertexStream *vertexStream;
        D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
        RwUInt32 id;
        RwUInt32 resEntrySize;
        RwUInt32 numElements;
        RwUInt32 numStreams;
        RwUInt32 numMeshes;
        RwBool failed;
        RwUInt32 n;

        if (RwStreamRead(stream, &id, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        if (id != rwID_PCD3D9)
        {
            return NULL;
        }

        if (RwStreamRead(stream, &resEntrySize, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        sector->repEntry =
            (RwResEntry *)RwMalloc(sizeof(RwResEntry) + resEntrySize, rwMEMHINTDUR_EVENT | rwID_WORLDPIPEMODULE);
        sector->repEntry->link.next = NULL;
        sector->repEntry->link.prev = NULL;
        sector->repEntry->owner = (void *)sector;
        sector->repEntry->size = resEntrySize;
        sector->repEntry->ownerRef = &sector->repEntry;
        sector->repEntry->destroyNotify = _rwD3D9ResourceEntryInstanceDataDestroy;

        if (RwStreamRead(stream, sector->repEntry + 1, resEntrySize) != resEntrySize)
        {
            return NULL;
        }

        size -= resEntrySize;

        resEntryHeader = (RxD3D9ResEntryHeader *)(sector->repEntry + 1);

        /* none of the pointers that were written are any good */
        resEntryHeader->indexBuffer = NULL;
        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            resEntryHeader->vertexStream[n].vertexBuffer = NULL;
        }
        resEntryHeader->vertexDeclaration = NULL;

        if (RwStreamRead(stream, &numElements, sizeof(RwUInt32)) != sizeof(RwUInt32))
        {
            return NULL;
        }

        size -= sizeof(RwUInt32);

        if (RwStreamRead(stream, declaration, numElements * sizeof(D3DVERTEXELEMENT9)) !=
            numElements * sizeof(D3DVERTEXELEMENT9))
        {
            return NULL;
        }

        size -= numElements * sizeof(D3DVERTEXELEMENT9);

        RwD3D9CreateVertexDeclaration(declaration, &resEntryHeader->vertexDeclaration);

        if (resEntryHeader->totalNumIndex != 0)
        {
            if (!RwD3D9IndexBufferCreate(resEntryHeader->totalNumIndex, &resEntryHeader->indexBuffer))
            {
                _rwD3D9ResourceEntryInstanceDataDestroy(sector->repEntry);
                return NULL;
            }
        }

        if (resEntryHeader->indexBuffer != NULL)
        {
            RwUInt16 *indices = NULL;
            RwUInt32 bytesRead = 0;
            RwUInt32 indicesSize;

            IDirect3DIndexBuffer9_Lock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer, 0, 0, (void **)&indices,
                                       0);

            indicesSize = resEntryHeader->totalNumIndex * sizeof(RwUInt16);

            if (indices != NULL)
            {
                bytesRead = RwStreamRead(stream, indices, indicesSize);

                IDirect3DIndexBuffer9_Unlock((IDirect3DIndexBuffer9 *)resEntryHeader->indexBuffer);
            }

            if (bytesRead == indicesSize)
            {
                size -= bytesRead;
            }
            else
            {
                _rwD3D9ResourceEntryInstanceDataDestroy(sector->repEntry);
                return NULL;
            }
        }

        numStreams = 0;
        failed = TRUE;
        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            vertexStream = &resEntryHeader->vertexStream[n];

            if (RwStreamRead(stream, vertexStream, sizeof(RxD3D9VertexStream)) != sizeof(RxD3D9VertexStream))
            {
                failed = TRUE;
                break;
            }

            /* unlike the geometry's, size isn't kept up to date here */

            if (vertexStream->vertexBuffer != NULL)
            {
                RwUInt32 vertexBufferSize;

                numStreams++;

                vertexBufferSize = resEntryHeader->totalNumVertex * vertexStream->stride;

                vertexStream->managed = TRUE;

                /* as the geometry's: a stream that can't be created is skipped, unless the one before it was read */
                if (RwD3D9CreateVertexBuffer(vertexStream->stride, vertexBufferSize, &vertexStream->vertexBuffer,
                                             &vertexStream->offset) ||
                    !failed)
                {
                    RwUInt8 *vertices;
                    RwUInt32 bytesRead;

                    failed = TRUE;

                    IDirect3DVertexBuffer9_Lock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer,
                                                vertexStream->offset, vertexBufferSize, (void **)&vertices,
                                                D3DLOCK_NOSYSLOCK);

                    bytesRead = RwStreamRead(stream, vertices, vertexBufferSize);

                    IDirect3DVertexBuffer9_Unlock((IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer);

                    if (bytesRead == vertexBufferSize)
                    {
                        failed = FALSE;
                        size -= bytesRead;
                    }
                }
            }
        }

        if (failed)
        {
            _rwD3D9ResourceEntryInstanceDataDestroy(sector->repEntry);
            return NULL;
        }

        /* with more than one stream, each mesh's base index is in its own vertices */
        if (numStreams > 1)
        {
            if (_RwD3D9DeviceCaps.DevCaps2 & D3DDEVCAPS2_STREAMOFFSET)
            {
                resEntryHeader->useOffsets = TRUE;
            }

            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            numMeshes = resEntryHeader->numMeshes;
            do
            {
                instancedData->baseIndex = instancedData->minVert;
                instancedData++;
            }
            while (--numMeshes);
        }
        else
        {
            resEntryHeader->useOffsets = FALSE;

            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            numMeshes = resEntryHeader->numMeshes;
            do
            {
                instancedData->baseIndex =
                    instancedData->minVert + resEntryHeader->vertexStream[0].offset / resEntryHeader->vertexStream[0].stride;
                instancedData++;
            }
            while (--numMeshes);
        }

        /* the materials were written as their indices in the world's list */
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes--)
        {
            /* the ports' (#4835): the material's index, kept in the pointer, back through a pointer-sized integer */
            instancedData->material =
                _rpMaterialListGetMaterial(&world->matList, (RwInt32)(intptr_t)instancedData->material);
            instancedData++;
        }

        return sector;
    }

    RWERROR((E_RW_BADVERSION));

    return NULL;
}

RwInt32 _rpWorldSectorNativeSize(const RpWorldSector *sector)
{
    RwInt32 size = 0;

    if (sector->repEntry != NULL && (RpWorldGetFlags(RpWorldSectorGetWorld(sector)) & rpWORLDNATIVE))
    {
        const RxD3D9ResEntryHeader *resEntryHeader;
        D3DVERTEXELEMENT9 declaration[NATIVEMAXDECLARATIONELEMENTS];
        RwUInt32 numElements;
        RwUInt32 n;

        resEntryHeader = (const RxD3D9ResEntryHeader *)(sector->repEntry + 1);

        size = rwCHUNKHEADERSIZE + sizeof(RwUInt32) + sizeof(RwUInt32) + sector->repEntry->size;

        IDirect3DVertexDeclaration9_GetDeclaration((IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration,
                                                   declaration, &numElements);

        size += sizeof(RwUInt32) + numElements * sizeof(D3DVERTEXELEMENT9);

        size += resEntryHeader->totalNumIndex * sizeof(RwUInt16);

        for (n = 0; n < RWD3D9_MAX_VERTEX_STREAMS; n++)
        {
            size += sizeof(RxD3D9VertexStream);

            if (resEntryHeader->vertexStream[n].vertexBuffer != NULL)
            {
                size += resEntryHeader->totalNumVertex * resEntryHeader->vertexStream[n].stride;
            }
        }
    }

    return size;
}
