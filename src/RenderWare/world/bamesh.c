#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bamesh.c#1 $";

/* Android's (bamesh.h): not in the SDK's headers */
typedef struct binMeshHeader binMeshHeader;

struct binMeshHeader
{
    RwUInt32 flags;
    RwUInt32 numMeshes;
    RwUInt32 totalIndicesInMesh;
};

typedef struct binMesh binMesh;

struct binMesh
{
    RwUInt32 numIndices;
    RwInt32 matIndex;
};

typedef struct RpMeshStatic RpMeshStatic;

struct RpMeshStatic
{
    RwFreeList *BuildMeshFreeList;
};

/* how many indices a mesh streams at a time, as 32-bit values: name Android's, which says it's its own */
#define rpINDEXBUFFERLENGTH 256

typedef RwUInt32 RpIndexBuffer[rpINDEXBUFFERLENGTH];

/* the build meshes' free list: entries per block */
#define rpBUILDMESHFREELISTBLOCKSIZE 50  /* real name unknown */

RwModuleInfo meshModule;

static RpMeshStatic MeshStatic;

static void MeshFreeListsDestroy(void)
{
    if (MeshStatic.BuildMeshFreeList)
    {
        RwFreeListDestroy(MeshStatic.BuildMeshFreeList);
        MeshStatic.BuildMeshFreeList = NULL;
    }
}

static RwBool MeshFreeListsCreate(void)
{
    MeshStatic.BuildMeshFreeList = RwFreeListCreate(sizeof(RpBuildMesh), rpBUILDMESHFREELISTBLOCKSIZE, sizeof(RwUInt32),
                                                    rwMEMHINTDUR_GLOBAL | rwID_MESHMODULE);

    return MeshStatic.BuildMeshFreeList != NULL;
}

void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader)
{
    RwFree(meshHeader);
}

RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size)
{
    return (RpMeshHeader *)RwMalloc(size, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
}

void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.numInstances--;
    if (meshModule.numInstances == 0)
        MeshFreeListsDestroy();

    return instance;
}

void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    meshModule.globalsOffset = offset;

    if (meshModule.numInstances == 0)
    {
        if (!MeshFreeListsCreate())
            return NULL;
    }

    RPMESHGLOBAL(nextSerialNum) = 1;
    meshModule.numInstances++;

    RPMESHGLOBAL(meshFlagsToPrimType)[0] = rwPRIMTYPETRILIST;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRISTRIP] = rwPRIMTYPETRISTRIP;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERTRIFAN] = rwPRIMTYPETRIFAN;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERLINELIST] = rwPRIMTYPELINELIST;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOLYLINE] = rwPRIMTYPEPOLYLINE;
    RPMESHGLOBAL(meshFlagsToPrimType)[rpMESHHEADERPOINTLIST] = rwPRIMTYPEPOINTLIST;

    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPELINELIST] = rpMESHHEADERLINELIST;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOLYLINE] = rpMESHHEADERPOLYLINE;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRILIST] = 0;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRISTRIP] = rpMESHHEADERTRISTRIP;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPETRIFAN] = rpMESHHEADERTRIFAN;
    RPMESHGLOBAL(primTypeToMeshFlags)[rwPRIMTYPEPOINTLIST] = rpMESHHEADERPOINTLIST;

    return instance;
}

RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize)
{
    RpBuildMesh *mesh;

    mesh = (RpBuildMesh *)RwFreeListAlloc(MeshStatic.BuildMeshFreeList, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    if (mesh)
    {
        mesh->numTriangles = 0;

        if (bufferSize)
        {
            RwUInt32 size = sizeof(RpBuildMeshTriangle) * bufferSize;

            mesh->meshTriangles = (RpBuildMeshTriangle *)RwMalloc(size,
                rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
            if (!mesh->meshTriangles)
            {
                RwFreeListFree(MeshStatic.BuildMeshFreeList, mesh);
                RWERROR((E_RW_NOMEM, size));
                return NULL;
            }

            mesh->triangleBufferSize = bufferSize;
        }
        else
        {
            mesh->meshTriangles = NULL;
            mesh->triangleBufferSize = 0;
        }

        return mesh;
    }

    RWERROR((E_RW_NOMEM, sizeof(RpBuildMesh)));
    return NULL;
}

RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh)
{
    if (mesh->meshTriangles)
    {
        RwFree(mesh->meshTriangles);
        mesh->meshTriangles = NULL;
    }

    RwFreeListFree(MeshStatic.BuildMeshFreeList, mesh);

    return TRUE;
}

RwBool _rpMeshDestroy(RpMeshHeader *mesh)
{
    if (mesh->flags != 0 || mesh->numMeshes != 0 || mesh->serialNum != 0 || mesh->totalIndicesInMesh != 0 ||
        mesh->firstMeshOffset != 0)
        _rpMeshHeaderDestroy(mesh);

    return TRUE;
}

RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2,
                                     RwInt32 vert3, RwUInt16 matIndex, RwUInt16 textureIndex, RwUInt16 rasterIndex,
                                     RwUInt16 pipelineIndex)
{
    if (mesh->numTriangles >= mesh->triangleBufferSize)
    {
        RpBuildMeshTriangle *newMeshTriangles;
        RwUInt32 size = sizeof(RpBuildMeshTriangle) * (mesh->numTriangles + 1);

        if (mesh->numTriangles)
            newMeshTriangles = (RpBuildMeshTriangle *)RwRealloc(mesh->meshTriangles, size,
                rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
        else
            newMeshTriangles = (RpBuildMeshTriangle *)RwMalloc(size,
                rwMEMHINTDUR_EVENT | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);

        if (!newMeshTriangles)
        {
            RWERROR((E_RW_NOMEM, size));
            return NULL;
        }

        mesh->meshTriangles = newMeshTriangles;
        mesh->triangleBufferSize = mesh->numTriangles + 1;
    }

    mesh->meshTriangles[mesh->numTriangles].material = material;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[0] = (RwUInt16)vert1;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[1] = (RwUInt16)vert2;
    mesh->meshTriangles[mesh->numTriangles].vertIndex[2] = (RwUInt16)vert3;
    mesh->meshTriangles[mesh->numTriangles].matIndex = matIndex;
    mesh->meshTriangles[mesh->numTriangles].textureIndex = textureIndex;
    mesh->meshTriangles[mesh->numTriangles].rasterIndex = rasterIndex;
    mesh->meshTriangles[mesh->numTriangles].pipelineIndex = pipelineIndex;
    mesh->numTriangles++;

    return mesh;
}

RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData)
{
    RwInt32 numMeshes;
    RpMesh *mesh;

    numMeshes = meshHeader->numMeshes;
    mesh = (RpMesh *)((RwUInt8 *)(meshHeader + 1) + meshHeader->firstMeshOffset);
    while (numMeshes--)
    {
        if (!fpCallBack(mesh, meshHeader, pData))
            break;
        mesh++;
    }

    return meshHeader;
}

RwStream *_rpMeshWrite(const RpMeshHeader *meshHeader, const void *object, RwStream *stream,
                       const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RwUInt32 numMeshes;
    const RpMesh *mesh;

    bmh.flags = meshHeader->flags;
    bmh.numMeshes = meshHeader->numMeshes;
    bmh.totalIndicesInMesh = meshHeader->totalIndicesInMesh;
    if (!RwStreamWriteInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    numMeshes = meshHeader->numMeshes;
    mesh = (const RpMesh *)(meshHeader + 1);
    while (numMeshes--)
    {
        binMesh bm;

        bm.numIndices = mesh->numIndices;
        bm.matIndex = _rpMaterialListFindMaterialIndex(matList, mesh->material);
        if (bm.matIndex < 0)
            bm.matIndex = 0;
        if (!RwStreamWriteInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
            return NULL;

        if ((RwObjectGetType(object) == rpGEOMETRY &&
             !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
            (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        {
            RwUInt32 numIndices = mesh->numIndices;
            RxVertexIndex *meshIndices = mesh->indices;

            while (numIndices > 0)
            {
                RpIndexBuffer IndexBuffer;
                RwUInt32 writeIndices = numIndices < rpINDEXBUFFERLENGTH ? numIndices : rpINDEXBUFFERLENGTH;
                RwUInt32 i;

                for (i = 0; i < writeIndices; i++)
                    IndexBuffer[i] = *meshIndices++;

                if (!RwStreamWriteInt32(stream, (RwInt32 *)IndexBuffer, writeIndices * sizeof(RwUInt32)))
                    return NULL;

                numIndices -= writeIndices;
            }
        }

        mesh++;
    }

    return stream;
}

/* source is set at its declaration: assigned after the read, VC6 keeps the mesh in ebp and copies through eax (0x41c
 * frame) where the original copies through esi and keeps the mesh in a stack slot (0x420) */
#ifdef PLATFORM_PSP
/* the PSP converter's bin mesh flag: its indices are 16-bit (port/psp/tools/pspconv/dffconv.h) */
#define rpPSPMESHINDEX16 0x40000000
#endif

RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *matList)
{
    binMeshHeader bmh;
    RpMeshHeader *meshHeader;
    RwUInt32 size;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&bmh, sizeof(bmh)))
        return NULL;

    size = sizeof(RpMeshHeader) + (sizeof(RpMesh) + sizeof(RwUInt32)) * bmh.numMeshes;
    if ((RwObjectGetType(object) == rpGEOMETRY &&
         !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
        (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        size += sizeof(RxVertexIndex) * bmh.totalIndicesInMesh;

    meshHeader = _rpMeshHeaderCreate(size);
    if (meshHeader)
    {
        RpMesh *mesh;
        RxVertexIndex *meshIndices;
        RwUInt32 numMeshes;

        mesh = (RpMesh *)(meshHeader + 1);
        meshIndices = (RxVertexIndex *)(mesh + bmh.numMeshes);

#ifdef PLATFORM_PSP
        meshHeader->flags = bmh.flags & ~rpPSPMESHINDEX16;
#else
        meshHeader->flags = bmh.flags;
#endif
        meshHeader->numMeshes = (RwUInt16)bmh.numMeshes;
        meshHeader->serialNum = RPMESHGLOBAL(nextSerialNum);
        meshHeader->totalIndicesInMesh = bmh.totalIndicesInMesh;
        meshHeader->firstMeshOffset = 0;
        RPMESHGLOBAL(nextSerialNum)++;

        numMeshes = meshHeader->numMeshes;
        while (numMeshes-- > 0)
        {
            binMesh bm;

            if (!RwStreamReadInt32(stream, (RwInt32 *)&bm, sizeof(bm)))
                return NULL;

            mesh->numIndices = bm.numIndices;
            mesh->material = _rpMaterialListGetMaterial(matList, bm.matIndex);
            mesh->indices = meshIndices;

            if ((RwObjectGetType(object) == rpGEOMETRY &&
                 !(RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
                (RwObjectGetType(object) == rpWORLD && !(RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
            {
                RwUInt32 remainingIndices = mesh->numIndices;

#ifdef PLATFORM_PSP
                /* the PSP converter's 16-bit indices, each mesh's padded to 4 bytes (pspconv's dffconv.h) */
                if (bmh.flags & rpPSPMESHINDEX16)
                {
                    RwUInt8 pad[2];

                    if (RwStreamRead(stream, meshIndices, remainingIndices * 2) != remainingIndices * 2 ||
                        ((remainingIndices & 1) && RwStreamRead(stream, pad, 2) != 2))
                        return NULL;
                    meshIndices += remainingIndices;
                    remainingIndices = 0;
                }
#endif
                while (remainingIndices > 0)
                {
                    RpIndexBuffer IndexBuffer;
                    RwInt32 *source = (RwInt32 *)IndexBuffer;
                    RwUInt32 readIndices =
                        remainingIndices < rpINDEXBUFFERLENGTH ? remainingIndices : rpINDEXBUFFERLENGTH;
                    RwUInt32 i;

                    if (!RwStreamReadInt32(stream, (RwInt32 *)IndexBuffer, readIndices * sizeof(RwInt32)))
                        return NULL;

                    remainingIndices -= readIndices;

                    for (i = 0; i < readIndices; i++)
                        *meshIndices++ = (RxVertexIndex)*source++;
                }
            }

            mesh++;
        }
    }

    return meshHeader;
}

RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object)
{
    if ((RwObjectGetType(object) == rpGEOMETRY &&
         (RpGeometryGetFlags((const RpGeometry *)object) & rpGEOMETRYNATIVE)) ||
        (RwObjectGetType(object) == rpWORLD && (RpWorldGetFlags((const RpWorld *)object) & rpWORLDNATIVE)))
        return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes;

    return sizeof(binMeshHeader) + sizeof(binMesh) * meshHeader->numMeshes +
           sizeof(RwUInt32) * meshHeader->totalIndicesInMesh;
}

RwInt16 _rpMeshGetNextSerialNumber(void)
{
    RwInt16 serialNum;

    serialNum = RPMESHGLOBAL(nextSerialNum);
    RPMESHGLOBAL(nextSerialNum)++;

    return serialNum;
}
