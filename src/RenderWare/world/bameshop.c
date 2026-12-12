#include <math.h>
#include <stdlib.h>
#include <string.h>

#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which rpworld.lib's bameshop.obj has as _rcsid at .rdata+0 and the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bameshop.c#1 $";

/* The default and exhaustive tristrippers (TriStripMeshGenerate, BuildMeshGenerateExhaustiveTriStrip) work on these
 * (Android's bameshop.cpp, from its DWARF) */

typedef struct TriStripListEntry TriStripListEntry;

struct TriStripListEntry
{
    RwUInt16 *strip;
    RwUInt32 stripLen;
    RwUInt32 stripSize;
    TriStripListEntry *next;
};

typedef struct TriStripList TriStripList;

struct TriStripList
{
    TriStripListEntry *head;
};

typedef struct TriBinEntry TriBinEntry;

typedef struct Edge Edge;

struct Edge
{
    RwUInt16 v1;
    RwUInt16 v2;
    TriBinEntry *tri1;
    TriBinEntry *tri2;
    Edge *next;
};

struct TriBinEntry
{
    RwUInt32 tri;
    Edge *edge[3];
    TriBinEntry *next;
    TriBinEntry *prev;
    RwBool used;
    RwBool used2;
    RwUInt8 adjCount;
};

typedef struct TriBinList TriBinList;

struct TriBinList
{
    TriBinEntry *head;
};

typedef struct MeshOpFreeLists MeshOpFreeLists;

struct MeshOpFreeLists
{
    RwFreeList *binEntryFreeList;
    RwFreeList *edgeFreeList;
};

typedef struct RpMeshopStatic RpMeshopStatic;

struct RpMeshopStatic
{
    RpMeshHeader nullMeshHeader;
    RpTriStripMeshCallBack meshTristripMethod;
    void *data;
};

typedef struct _rpTriStripTunnel _rpTriStripTunnel;

struct _rpTriStripTunnel
{
    RwUInt32 length;
    RwUInt32 maxLength;
    RpTriStripEdge **edges;
    RpTriStripPolygon **polygons;
};

typedef struct _rpTriStripTunnelStack _rpTriStripTunnelStack;

struct _rpTriStripTunnelStack
{
    RpTriStripEdge *edge;
    RpTriStripPolygon *polygon;
    RwUInt32 length;
};

typedef struct _rpTriStripVertex _rpTriStripVertex;

struct _rpTriStripVertex
{
    RwUInt32 numEdges;
    RwLinkList triangleList;
};

typedef struct _rpTriStripEdge _rpTriStripEdge;

struct _rpTriStripEdge
{
    RpTriStripEdge *edge;
    RwLLLink inVertexLink;
};

/* Android's (not in its DWARF): what's free for a trial (currentAttempt up to 3) and for real */
#define EDGEFREE2(edge) (((edge)->tri1 && !(edge)->tri1->used2) + ((edge)->tri2 && !(edge)->tri2->used2))
#define EDGEFREE(edge) (((edge)->tri1 && !(edge)->tri1->used) + ((edge)->tri2 && !(edge)->tri2->used))
#define EDGEAVAIL(e) (((e)->tri1 && !(e)->tri1->used) + ((e)->tri2 && !(e)->tri2->used))

#define RwMin(a, b) (((a) > (b)) ? (b) : (a))

/* The tristrippers' constants (all real names unknown):
   - the passes before the real one (currentAttempt 0 to 3), which only try strips out (EDGEFREE2, used2);
   - the triangles' bins, by how many free neighbours they have (0 to 3);
   - _rpTriStripPolygonWindingCorrect's windings are 1 and 2, and a strip's turn swaps them;
   - the cache-aware stripper's mark for a triangle already taken;
   - the fill of a new tristrip mesh header, before it's written. */
#define TRISTRIPNUMTRIALS 4  /* real name unknown */
#define TRISTRIPNUMBINS 4  /* real name unknown */
#define TRISTRIPWINDINGSWAP 3  /* real name unknown */
#define TRISTRIPTAKENINDEX 0xFFFF  /* real name unknown */
#define TRISTRIPMESHFILL 0xCD  /* real name unknown */

/* RpTriStripDefaultCost's weights: a strip's base cost and what each fan in it adds (#4452) */
#define TRISTRIPCOSTBASE 40000  /* real name unknown */
#define TRISTRIPCOSTFAN 10000  /* real name unknown */

/* TriStripJoin's room for the stitching, a strip: the repeated vertices it writes between two strips (#4452) */
#define TRISTRIPJOINEXTRA 6  /* real name unknown */

/* The bare numbers left (#4452) are a triangle's: its 3 vertices, indices and edges (`% 3`, `numIndices / 3`, `* 3`),
   the three trial offsets (cases 0-2), and RpTriStripMeshQuick's 6 directions, each edge both ways (j < 3 the first
   vertex, else the second), with its adjList by neighbour count as the bins are (TRISTRIPNUMBINS); the bins' and
   adjList's heads are cleared one subscript a line; TriStripMeshGenerate's vertex tags are a bitset of 32-bit words
   (`>> 5`, `& 31`, `+ 31) / 8` bytes); the free lists' sizes are tuning (a tenth of the triangles plus 5, blocks of 4);
   and the tunneller's 0.001f is its quality's base (minCoeff = 0.001 to the quality) */

/* The drafts are compiled in the matching build too, though not linked: the static helpers here are only kept, out of
 * line as in the original, while their callers are compiled. All are static, as in Android and in the SDK's
 * bameshop.obj (#850): _rpTriStripTunnelEdges, _rpTriStripPolygonNumStripEdges and _rpTriStripTunnelCheckStrips match
 * as statics too. */
static RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *mesh, RwBool preprocess, RwBool maintainWinding);
static RwBool TriStripStripTris(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList,
                                RwBool preprocess);
static TriBinEntry **TriStripBinEntryArrayCreate(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge **edgelist,
                                                 RpBuildMeshTriangle *triList);
static Edge *TriStripAddEdge(RwFreeList *edgeFreeList, Edge **edgelist, RwUInt16 v1, RwUInt16 v2, RwUInt32 tri,
                             TriBinEntry **binEntryArray);
static void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt);
static RwUInt32 TriStripFollow(TriStripListEntry *strip, Edge *nextEdge, TriBinList *binListArray,
                               RpBuildMeshTriangle *triList, RwInt32 currentAttempt);
static RwBool TriStripJoin(TriStripList *stripList, RwBool maintainWinding);
static RpMeshHeader *BuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding);
static void _rpTriStripTunnelEdges(_rpTriStripTunnel *tunnel);
static RwUInt32 _rpTriStripPolygonNumStripEdges(RpTriStripPolygon *polygon);
static RwBool _rpTriStripTunnelCheckStrips(_rpTriStripTunnel *tunnel);
static RwUInt32 _rpTriStripTunnelCost(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData);
static RpTriStripEdge *_rpTriStripEdgeFindNext(RpTriStripEdge *edge, RpTriStripPolygon *polygon,
                                               RxVertexIndex otherIndex, RwUInt32 testFrame);
static RpTriStripMesh *_rpTriStripMeshCreate(RpBuildMeshTriangle **triangles, RwUInt32 numTriangles);
static void _rpTriStripMeshCreateOutput(RpTriStripMesh *inMesh, RpMesh *outMesh, RpTriStripData *data);
static void _rpTriStripGetStrip(RwLLLink *link, RpTriStripPolygon **polygon1, RpTriStripPolygon **polygon2,
                                RpTriStripPolygon **polygon3, RxVertexIndex *index1, RxVertexIndex *index2,
                                RxVertexIndex *index3);
static RpMesh *SortPolygonsInTriListMesh(RpMesh *mesh, RpMeshHeader *meshHeader, void *pData);
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags);

static RpMeshopStatic MeshopStatic = {{0, 0, 0, 0, 0}, RpBuildMeshGenerateDefaultTriStrip, NULL};

/* The order of two triangles for the mesh builder's sort: translucent materials last, then by raster, pipeline,
 * texture and material index. The SDK's bameshop.obj (48 build 9044) has the game's bytes. PC compares the triangles'
 * indices where Android's text compares the pointers. The pixel format is tested with an if chain that reads the
 * raster's format each time, where Android has a switch: the original keeps each raster in a register of its own past
 * the format's load (`mov edi, [edx]; mov dl, [edi+23h]`, taking the zero's register, so that B's tests are `test`s),
 * which one read of it doesn't do (the texture's register is reused for the raster and the zero lives on) */
static int SortPolygons(const void *pA, const void *pB)
{
    const RwUInt32 transBIT = 16;
    const RwUInt32 rastBIT = 8;
    const RwUInt32 pipeBIT = 4;
    const RwUInt32 texBIT = 2;
    const RwUInt32 matBIT = 1;
    const RpBuildMeshTriangle *mtpA = *(const RpBuildMeshTriangle *const *)pA;
    const RpBuildMeshTriangle *mtpB = *(const RpBuildMeshTriangle *const *)pB;
    RpMaterial *materialA = mtpA->material;
    RpMaterial *materialB = mtpB->material;
    RwRaster *rasterA;
    RwRaster *rasterB;
    RwUInt32 orderA = 0;
    RwUInt32 orderB = 0;

    if (materialA == materialB)
    {
        return 0;
    }

    if (materialA)
    {
        if (materialA->texture)
        {
            rasterA = materialA->texture->raster;
            if ((RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555 ||
                (RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT4444 ||
                (RwRasterGetFormat(rasterA) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
            {
                orderA |= transBIT;
            }
        }

        if (materialA->color.alpha != 0xFF)
        {
            orderA |= transBIT;
        }
    }

    if (materialB)
    {
        if (materialB->texture)
        {
            rasterB = materialB->texture->raster;
            if ((RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT1555 ||
                (RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT4444 ||
                (RwRasterGetFormat(rasterB) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
            {
                orderB |= transBIT;
            }
        }

        if (materialB->color.alpha != 0xFF)
        {
            orderB |= transBIT;
        }
    }

    orderA |= (mtpA->rasterIndex > mtpB->rasterIndex) ? rastBIT : 0;
    orderB |= (mtpA->rasterIndex < mtpB->rasterIndex) ? rastBIT : 0;
    orderA |= (mtpA->pipelineIndex > mtpB->pipelineIndex) ? pipeBIT : 0;
    orderB |= (mtpA->pipelineIndex < mtpB->pipelineIndex) ? pipeBIT : 0;
    orderA |= (mtpA->textureIndex > mtpB->textureIndex) ? texBIT : 0;
    orderB |= (mtpA->textureIndex < mtpB->textureIndex) ? texBIT : 0;
    orderA |= (mtpA->matIndex > mtpB->matIndex) ? matBIT : 0;
    orderB |= (mtpA->matIndex < mtpB->matIndex) ? matBIT : 0;

    return orderA - orderB;
}

static RpMesh *SortPolygonsInTriListMesh(RpMesh *mesh, RpMeshHeader *meshHeader, void *pData)
{
    RwUInt32 *vertexTagBuffer;
    RwUInt32 maxVertex, i, numTriangles;
    RxVertexIndex *indices;

    indices = mesh->indices;
    numTriangles = mesh->numIndices / 3;

    maxVertex = 0;
    for (i = 0; i < mesh->numIndices; i++)
    {
        maxVertex |= indices[i];
    }

    vertexTagBuffer = (RwUInt32 *)RwMalloc((maxVertex + 31) / 8, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (vertexTagBuffer)
    {
        RxVertexIndex *oldIndices;
        RwUInt32 arraySize;

        arraySize = mesh->numIndices * sizeof(RxVertexIndex);
        oldIndices = (RxVertexIndex *)RwMalloc(arraySize, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        if (oldIndices)
        {
            RwUInt32 outIndex;

            memcpy(oldIndices, indices, arraySize);

            outIndex = 0;
            while (outIndex < numTriangles)
            {
                RwUInt32 inIndex;

                {
                    RwUInt32 count = (maxVertex + 31) / 8;
                    char *cs = (char *)vertexTagBuffer;
                    char c = 0;

                    while (count--)
                    {
                        *cs++ = c;
                    }
                }

                for (inIndex = 0; inIndex < numTriangles; inIndex++)
                {
                    RxVertexIndex *testInds = &oldIndices[inIndex * 3];

                    /* A fix of PC's own shifts (#4427, ubF; GTA_FIXES: the wiki's Fixes page): `1 << 31`, for the
                     * 32nd vertex of each word, overflows a signed int, which is undefined in C. The tags are bits of
                     * an RwUInt32, so the shifts are unsigned; cl's shl gives the same bits */
                    if ((testInds[0] & testInds[1] & testInds[2]) != TRISTRIPTAKENINDEX &&
                        !(vertexTagBuffer[testInds[0] >> 5] & (1U << (testInds[0] & 31))) &&
                        !(vertexTagBuffer[testInds[1] >> 5] & (1U << (testInds[1] & 31))) &&
                        !(vertexTagBuffer[testInds[2] >> 5] & (1U << (testInds[2] & 31))))
                    {
                        vertexTagBuffer[testInds[0] >> 5] |= 1U << (testInds[0] & 31);
                        vertexTagBuffer[testInds[1] >> 5] |= 1U << (testInds[1] & 31);
                        vertexTagBuffer[testInds[2] >> 5] |= 1U << (testInds[2] & 31);

                        *indices++ = testInds[0];
                        *indices++ = testInds[1];
                        *indices++ = testInds[2];

                        testInds[0] = testInds[1] = testInds[2] = TRISTRIPTAKENINDEX;

                        outIndex++;
                    }
                }
            }

            RwFree(oldIndices);
        }

        RwFree(vertexTagBuffer);
    }

    return mesh;
}

static Edge *TriStripAddEdge(RwFreeList *edgeFreeList, Edge **edgelist, RwUInt16 v1, RwUInt16 v2, RwUInt32 tri,
                             TriBinEntry **binEntryArray)
{
    Edge *temp;
    Edge *newEdge;

    temp = *edgelist;
    while (temp)
    {
        if (v1 == temp->v2 && v2 == temp->v1 && !temp->tri2)
        {
            temp->tri1->adjCount++;
            binEntryArray[tri]->adjCount++;
            temp->tri2 = binEntryArray[tri];
            return temp;
        }
        temp = temp->next;
    }

    newEdge = (Edge *)RwFreeListAlloc(edgeFreeList, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    newEdge->v1 = v1;
    newEdge->v2 = v2;
    newEdge->tri1 = binEntryArray[tri];
    newEdge->tri2 = NULL;
    newEdge->next = *edgelist;
    *edgelist = newEdge;

    return newEdge;
}

/* inlined into drafts only, in the SDK's object as here */
static TriBinEntry **TriStripBinEntryArrayDestroy(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge *edge,
                                                  TriBinEntry **binEntryArray)
{
    RwUInt32 i;

    while (edge)
    {
        Edge *next = edge->next;

        RwFreeListFree(meshOpFreeLists->edgeFreeList, edge);
        edge = next;
    }
    RwFreeListDestroy(meshOpFreeLists->edgeFreeList);
    meshOpFreeLists->edgeFreeList = NULL;

    for (i = 0; i < numTris; i++)
    {
        RwFreeListFree(meshOpFreeLists->binEntryFreeList, binEntryArray[i]);
        binEntryArray[i] = NULL;
    }
    RwFreeListDestroy(meshOpFreeLists->binEntryFreeList);
    meshOpFreeLists->binEntryFreeList = NULL;
    RwFree(binEntryArray);

    return NULL;
}

static TriBinEntry **TriStripBinEntryArrayCreate(RwUInt32 numTris, MeshOpFreeLists *meshOpFreeLists, Edge **edgelist,
                                                 RpBuildMeshTriangle *triList)
{
    TriBinEntry **binEntryArray;
    RwUInt32 i;

    binEntryArray = (TriBinEntry **)RwMalloc(numTris * sizeof(TriBinEntry *), rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    meshOpFreeLists->binEntryFreeList =
        RwFreeListCreate(sizeof(TriBinEntry), numTris, 4, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    meshOpFreeLists->edgeFreeList =
        RwFreeListCreate(sizeof(Edge), numTris / 2 + 1, 4, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i] = (TriBinEntry *)RwFreeListAlloc(meshOpFreeLists->binEntryFreeList,
                                                          rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
        binEntryArray[i]->adjCount = 0;
        binEntryArray[i]->tri = i;
        binEntryArray[i]->prev = NULL;
        binEntryArray[i]->next = NULL;
        binEntryArray[i]->used = FALSE;

        binEntryArray[i]->edge[0] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[0],
                                                    triList[i].vertIndex[1], i, binEntryArray);
        binEntryArray[i]->edge[1] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[1],
                                                    triList[i].vertIndex[2], i, binEntryArray);
        binEntryArray[i]->edge[2] = TriStripAddEdge(meshOpFreeLists->edgeFreeList, edgelist, triList[i].vertIndex[2],
                                                    triList[i].vertIndex[0], i, binEntryArray);
    }

    return binEntryArray;
}

/* inlined, in the SDK's object as here */
static Edge *TriStripGetTriEdge(TriBinEntry *binEntry, RwUInt16 v1, RwUInt16 v2)
{
    if ((binEntry->edge[0]->v1 == v1 && binEntry->edge[0]->v2 == v2) ||
        (binEntry->edge[0]->v1 == v2 && binEntry->edge[0]->v2 == v1))
    {
        return binEntry->edge[0];
    }

    if ((binEntry->edge[1]->v1 == v1 && binEntry->edge[1]->v2 == v2) ||
        (binEntry->edge[1]->v1 == v2 && binEntry->edge[1]->v2 == v1))
    {
        return binEntry->edge[1];
    }

    if ((binEntry->edge[2]->v1 == v1 && binEntry->edge[2]->v2 == v2) ||
        (binEntry->edge[2]->v1 == v2 && binEntry->edge[2]->v2 == v1))
    {
        return binEntry->edge[2];
    }

    return NULL;
}

static void TriStripMarkTriUsed(TriBinEntry *tri, TriBinList *binListArray, RwInt32 currentAttempt)
{
    RwUInt8 i;
    TriBinEntry *newTri;

    if (currentAttempt < TRISTRIPNUMTRIALS)
    {
        tri->used2 = TRUE;
        return;
    }

    tri->used = TRUE;

    if (binListArray[tri->adjCount].head == tri)
    {
        binListArray[tri->adjCount].head = binListArray[tri->adjCount].head->next;
        if (binListArray[tri->adjCount].head)
        {
            binListArray[tri->adjCount].head->prev = NULL;
        }
    }
    else
    {
        if (tri->next)
        {
            tri->next->prev = tri->prev;
        }
        if (tri->prev)
        {
            tri->prev->next = tri->next;
        }
    }

    for (i = 0; i < 3; i++)
    {
        newTri = NULL;
        if (tri->edge[i]->tri1 && tri->edge[i]->tri1 != tri && !tri->edge[i]->tri1->used)
        {
            newTri = tri->edge[i]->tri1;
        }
        else if (tri->edge[i]->tri2 && !tri->edge[i]->tri2->used)
        {
            newTri = tri->edge[i]->tri2;
        }

        if (!newTri)
        {
            continue;
        }

        if (binListArray[newTri->adjCount].head == newTri)
        {
            binListArray[newTri->adjCount].head = binListArray[newTri->adjCount].head->next;
            if (binListArray[newTri->adjCount].head)
            {
                binListArray[newTri->adjCount].head->prev = NULL;
            }
        }
        else
        {
            if (newTri->next)
            {
                newTri->next->prev = newTri->prev;
            }
            if (newTri->prev)
            {
                newTri->prev->next = newTri->next;
            }
        }

        newTri->adjCount--;
        newTri->next = binListArray[newTri->adjCount].head;
        if (newTri->next)
        {
            newTri->next->prev = newTri;
        }
        binListArray[newTri->adjCount].head = newTri;
        newTri->prev = NULL;
    }
}

static RwUInt32 TriStripFollow(TriStripListEntry *strip, Edge *nextEdge, TriBinList *binListArray,
                               RpBuildMeshTriangle *triList, RwInt32 currentAttempt)
{
    RwUInt32 addedTris;
    Edge *prevEdge;
    Edge *otherEdge;
    RwBool turnResult;

    addedTris = 0;
    otherEdge = NULL;

    while (nextEdge)
    {
        TriBinEntry *bestTri;
        RwInt32 edgeIndex;
        Edge *thirdEdge;
        RwUInt16 v3;

        edgeIndex = -1;

        bestTri = NULL;
        if (currentAttempt < TRISTRIPNUMTRIALS)
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used2)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used2)
            {
                bestTri = nextEdge->tri2;
            }
        }
        else
        {
            if (nextEdge->tri1 && !nextEdge->tri1->used)
            {
                bestTri = nextEdge->tri1;
            }
            else if (nextEdge->tri2 && !nextEdge->tri2->used)
            {
                bestTri = nextEdge->tri2;
            }
        }

        if (!bestTri)
        {
            return addedTris;
        }

        addedTris++;

        TriStripMarkTriUsed(bestTri, binListArray, currentAttempt);

        /* PC's (not Android's): the new triangle's third vertex is the one its edge after nextEdge doesn't share with
         * nextEdge, found from the edges rather than from triList */
        if (nextEdge == bestTri->edge[0])
        {
            edgeIndex = 0;
        }
        else if (nextEdge == bestTri->edge[1])
        {
            edgeIndex = 1;
        }
        else if (nextEdge == bestTri->edge[2])
        {
            edgeIndex = 2;
        }

        thirdEdge = bestTri->edge[(edgeIndex + 1) % 3];
        if (thirdEdge->tri1 == bestTri)
        {
            v3 = thirdEdge->v2;
        }
        else
        {
            v3 = thirdEdge->v1;
        }

        prevEdge = nextEdge;
        nextEdge = TriStripGetTriEdge(bestTri, strip->strip[strip->stripLen - 1], v3);

        if ((currentAttempt < TRISTRIPNUMTRIALS) ? (!nextEdge || !EDGEFREE2(nextEdge))
                                                 : (!nextEdge || !EDGEFREE(nextEdge)))
        {
            turnResult = FALSE;

            if (bestTri->edge[0] != prevEdge && bestTri->edge[0] != nextEdge)
            {
                otherEdge = bestTri->edge[0];
            }
            else if (bestTri->edge[1] != prevEdge && bestTri->edge[1] != nextEdge)
            {
                otherEdge = bestTri->edge[1];
            }
            else if (bestTri->edge[2] != prevEdge && bestTri->edge[2] != nextEdge)
            {
                otherEdge = bestTri->edge[2];
            }

            if (!((currentAttempt < TRISTRIPNUMTRIALS) ? (!otherEdge || !EDGEFREE2(otherEdge))
                                                       : (!otherEdge || !EDGEFREE(otherEdge))))
            {
                turnResult = TRUE;
            }

            if (turnResult)
            {
                if (strip->stripLen & 1)
                {
                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = NULL;
                }
                else
                {
                    strip->strip[strip->stripLen] = strip->strip[strip->stripLen - 2];
                    strip->stripLen++;

                    strip->strip[strip->stripLen] = v3;
                    strip->stripLen++;
                    nextEdge = otherEdge;
                }
            }
            else
            {
                strip->strip[strip->stripLen] = v3;
                strip->stripLen++;
                nextEdge = NULL;
            }
        }
        else
        {
            strip->strip[strip->stripLen] = v3;
            strip->stripLen++;
        }
    }

    return addedTris;
}

/* (fwd, 2026-11-17) Unchanged (176 / 38 masked). Of the copies, cacheOffset = bestOffset has a range of its own
 * (bestOffset changes in the attempts loop, so VC6 can't forward it) and the others are loop-carried. Identical-arms
 * forms all fold back to these bytes: `offset = C ? bestOffset : bestOffset` in the default arm even with
 * `switch (offset)` right after it (C = bestOffset, currentAttempt, preprocess, i, cacheOffset), cacheOffset's under
 * preprocess, i or currentAttempt, trisUsedTemp's. Under bestOffset, cacheOffset's keeps a compare (430 / 87). With the
 * SDK's if/else select (301 / 61) they fold or get worse. bestOffset's arm defs are constants stored to its home, not
 * copies, so #2993's lever doesn't reach them */
/* (r759, 2026-11-16, VC6 colour log with sphook) Where it differs from the SDK's text: the select. The SDK's text
 * (`if (preprocess) currentAttempt = 0; else currentAttempt = 3;`) written at the top of the pass, ahead of
 * `bestSize = 0;`, gives the SDK object's neg/sbb/and/add in ebp and its store to [esp+34h], the slot the SDK
 * then reuses for bestOffset, but it is 301 raw / 61 masked against this form's 176 / 38: the zero loses its
 * register (`mov [esp+28h], 0`, `test eax, eax`) and the first if's four `->used` loads keep registers
 * (`mov r, [r+18h]; test r, r`) where the SDK object, short of registers there, folds them into compares
 * (`cmp [esi+18h], ecx`, `cmp [edx+18h], 0`). `bestOffset = 0;` at the top (Android's) is removed as dead (same
 * bytes); `?:` is hoisted (432); arms that set cacheOffset with `bestOffset = cacheOffset;` after keep it in memory.
 * Why bestOffset has no register in the arms: its whole range (weight 48, 9 references) reaches pass 9 with only
 * ebp free and is dropped when currentAttempt (prio 52) takes ebp. In the split that follows, the piece over the
 * five arms and the join counts a def (2 x 2) only in the first arm (`= 1`); the other four arms show `uses ...
 * refs=0` (a reference that adds nothing, the arm's value going to the home), so the piece is 4 + 4 - 20 = -12
 * and goes to memory. The SDK object's eax piece needs those four arm defs counted (+16, weight 4): that, not the
 * select, is the requirement, and the duplicated tail and the [esp+34h] sharing follow from it */
/* (r26a, 2026-11-16, VC6 block log) The SDK's copies of `(a+b > c+d) + 1` in both arms of the last EDGEAVAIL term's
 * ?: (the pass-20 lead) are the late layout pass's `copy` of a join into each jump to it, not source: the block log
 * here has `copy ... cost=21 limit=20 -> kept` for that join, and the one instruction over the limit is the store of
 * bestOffset (`mov [esp+6ch], eax`), which the SDK object doesn't have because its arms keep bestOffset in eax. So
 * the copies follow from the colouring (bestOffset's node has weight -12 here, so it never gets a register), as in
 * decompiling.md's block-order section. The select is now `currentAttempt = 3; if (preprocess) currentAttempt = 0;`,
 * which stops VC6 hoisting it out of the pass loop: against the SDK object (= the exe) that's 176 instructions off
 * against 432 with the ?: (38 against 43 with registers and esp slots masked), though it isn't the original's form
 * at that line (no neg/sbb; an if/else is if-converted to the SDK's neg/sbb but is 301 / 61). Left: bestOffset in a
 * register in the arms, and the zero in ecx through the first EDGEAVAIL pair */
/* (rwworld, 2026-11-15) 432 instructions off rpworld.lib's object (69 masked). The first hunk is loop-invariant
 * hoisting: VC6 computes `preprocess ? 0 : 3` once ahead of the pass loop into a slot of its own and copies it into
 * currentAttempt's slot each pass, where the SDK object reads preprocess and computes it (neg/sbb/and/add) in ebp at
 * the top of EVERY pass, after the zero for bestSize (ecx). So in the original something stops VC6 hoisting that
 * expression. `currentAttempt = 3; if (preprocess) currentAttempt = 0;` keeps it in the loop and gives the SDK's zero
 * in ecx with `cmp eax, ecx` (176 off, but 91 masked: not if-converted); if/else forms 301 (96). */
/* (vc6licm, 2026-11-15) Why VC6 hoists the ?: (the rule is in docs/symptoms/2026-11-15-0420-*). VC6's
 * invariant hoisting has no cost or select test. The ?: is the loop body's first statement, so its block dominates
 * the loop's only exit, and preprocess is a parameter whose address is never taken and which is never assigned, so
 * nothing in the loop can change it. Hoisting is stopped by an if/else, which is if-converted to the same
 * neg/sbb/and/add only after the hoisting pass, or by anything that makes preprocess changeable (a volatile probe).
 * Either one gives the original's per-pass select in ebp stored to [esp+34h], but then the constant 0 loses its
 * register at the top (`mov [esp+28h], 0` and `test eax, eax` against the SDK's `xor ecx, ecx` and `cmp eax, ecx`).
 * Masked: if/else 96, `currentAttempt = 3; if (preprocess) currentAttempt = 0;` 91, volatile 96. With the select
 * or the select and bestSize moved into the else arm it is 108/109. `!preprocess ? 3 : 0` is still hoisted (69). So
 * the select needs one of those forms, and something else gives the original's zero its range back */
/* (zcmp, 2026-11-14) The zero-compare hunks: the SDK object's zero (ecx) lives from the store to bestSize down to
 * the first EDGEAVAIL count only, and isn't in a register in the first arm (`test eax, eax` and an immediate store
 * for `head->prev = NULL`), where ours (ebp) covers the whole pass. The SDK compares the cached `tri1` (a CSE temp
 * it keeps for the second else-if) with it, so a temp that's used again is admitted like a named variable; ours ends
 * the zero before the counts and tests them. The statements are libGTASA's (see below), so it's the zero's split and
 * not a local to add */
/* (solo73, 2026-11-14) libGTASA inlines this into TriStripMeshGenerate (lines 1050-1402 of the original's file), and its
 * DWARF has this draft's locals (tri in the first arm's block, source abstract only) and its rows the same statements:
 * each `>= 2 && >= 2` edge test on two lines (1174/1175, 1179/1180, 1184/1185), the else's comparisons on two lines
 * (1191/1192), `switch (currentAttempt++)` at 1237, the two TriStripFollow arms (1286-1356, 1375-1385). preprocess
 * is abstract only there, so the ?: has no rows. `bestSize = 0;` ahead of the ?: is the same 84. What's left is VC6's
 * allocator: the original keeps currentAttempt and bestOffset in one slot ([esp+34h]) and currentAttempt in ebp
 * through the attempts, where ours gives the ?: a slot of its own and copies it */
/* The SDK's bameshop.obj (48 build 9044) has the game's bytes. Draft under VC6: 52 of 782 instructions off with
 * registers masked (63 before), 105 unmasked (205), with the original's frame (0x4c). Read off the original, where
 * it differs from Android's text:
 * - what is zeroed at the top of each pass is bestSize (the slot the `trisUsed > bestSize` tests read), not
 *   bestOffset, which every arm of the edge tests sets and whose slot is another one;
 * - currentAttempt is worked out there too (neg/sbb), with the edge counts tested `>= 2` (cmp 2; jl);
 * - the first attempt's offset is `cacheOffset % 3` like the other two (the three cases share one division);
 * - the first edge's test is `currentAttempt < 4` (cmp 4; jge) and a `> 0` on the count in each arm (one setg after
 *   the two arms' sums).
 * Left: the original works currentAttempt out in ebp and stores it once (an if/else for the ?: does that, but then
 * the zero is an immediate: 69 off), and keeps a zero in ecx from the store to bestSize down to the first edge count,
 * comparing with it (`cmp eax, ecx`, `cmp [esi+18h], ecx`) and using it for that count's second term; ours has the
 * zero in ebp and works currentAttempt out in eax through a slot of its own. bestOffset reaches the attempts' loop
 * in eax in the original and through a slot here. */
/* (r759b, 2026-11-17, grphook/t27b on the colour log) Still 88 / 36. Why bestOffset can't keep a register in the
   arms: it is dropped together with 15 other ranges when currentAttempt takes ebp, so vc6split_GroupBlocksAndMark27
   groups the blocks that reference them. The five arm blocks get groups 1 to 5: their preds are the EDGEAVAIL test
   blocks, which reference none of the dropped ranges (group 0, skipped), and the join comes after them in block
   order. The join takes arm 1's group through its first pred. So arms 2 to 5 each get a kill at their entry and at
   their exit, their stores go straight to the home, and only arm 1's def reaches the join in a register. No
   ordering of the arms or the tests changes that. The SDK object's `mov eax, K; jmp` arms need bestOffset dropped
   in a round of 2 ranges or fewer, which skips the grouping, so the difference starts in an earlier pick. Not
   kept: the whole chain as one ?: (99 / 39; it carries the zero through the second count's first half, one test
   further than the SDK object), with the if/else or ?: select (102 / 39, 84 / 41), `<= 3` for the testResult test
   (139 / 58), plain testResult (92 / 39), bestSize or the select moved into the else arm (89 / 37, 93 / 39, 93 / 47).
   The declaration order, a for loop for i, and swapping the join's two copies all give the same bytes. */
/* (arms, 2026-11-17) Still 88 / 36 masked against the exe. `cacheOffset = bestOffset;` written in each of the seven
   bestOffset arms 177/76 (VC6 forwards the constants into it), with trisUsedTemp too 186/77; the SDK's if/else select
   with bestSize in each arm is this form's bytes; a generated sweep of the other joins (10 sites) gives nothing below
   88/36. */
/* (r759c, 2026-11-17, logging VC6 with the gate patched in a scratch copy) Still 88 / 36. #3031's grouping is not
   what keeps bestOffset out of a register in arms 2 to 5. The block counter is 127 or more here (with the gate's
   100 raised to 127 the grouping still runs and the bytes don't change), so no block merging gets under it. With the
   grouping skipped for the 16-range round only, bestOffset is split on its own: 34 masked against the SDK object (38
   now), but arms 2 to 5 still store to the home, and the piece over the arms prints refs=0 for them (weight -20)
   with no kill tuple at any arm. In the first pass all nine references count 2, so the split itself drops those
   four defs, grouped or not. With no grouping at all it is 144 masked. Not kept: the join ahead of the tests through
   gotos (VC6's block order before colouring puts it after the arms again: same bytes, or 37 masked with one shared
   goto); trisUsedTemp = trisUsed ahead of the tests (bestOffset then drops with currentAttempt in a round of 9, and
   some arms get eax, but 145 masked); Android's bestOffset = 0 ahead of the tests with the zero arms left empty
   (the zero gets the SDK's register compares through the first pair, but 85 to 199 masked); bestSize = 0 just
   before or after the i loop (44). */
/* (r759d, 2026-11-17, mask and kill-tuple hook on the logging VC6) Still 88 / 36. Arms 2 to 5 lose bestOffset's
   register to a kill tuple placed after their def, and arm 1 has none. With the grouping, that kill is a group
   boundary. Without it, VC6 grows regions forward from the first live block in block order, so arm 1's region
   takes the join, and each later arm then starts a region of its own and gets a kill at its exit (107453f8). The
   piece builder counts a def only when no kill follows it, which is the refs=0 seen in the arms. No form of the
   chain alone can change this: one region has to reach every arm, so a dropped range must be live in the test
   blocks. The SDK object points to currentAttempt dropping in the same round as bestOffset (it keeps currentAttempt
   in ebp through the first two tests and reloads it for arms 3 to 5), where ours gives currentAttempt ebp on its
   own. The rule is in symptom 2026-11-17-1246. */
/* (sp2-346, 2026-11-17) Still 88 / 36. The arms' `mov eax, K; jmp` and the else's setg/inc into eax look like a
   return value, but the chain can't be a static helper: with it in one (returns or a local, either select), VC6's
   inliner sees this function at size 1754 against TriStripMeshGenerate's budget of 2498 and inlines it there (the
   draft is 2776, and the exe has the call), so the original body is over 2498 nodes. The SDK's if/else select is now
   85 / 40 (it was 102 / 39). The else written as two else-ifs gives this form's bytes; its two inner ifs as ?: 99 / 39.
   With the if/else select, none of `bestOffset = 0;` at the top, an unsigned currentAttempt, a chained
   `stripSize = stripLen = 3`, the two copies swapped or `== NULL` in the i loop gets under 85 / 40. */
/* (hd31, 2026-11-18) Still 88 / 36. Nothing outside this function's body moves it. Our object and rpworld.lib's
   bameshop.obj have the same symbol table, entry for entry: .data's testFrame and MeshopStatic, every function in the
   same order with the same storage class, the same externals first referenced at the same places, the same __real
   constant and no COMDATs. The only differences were the SDK's _rcsid (.rdata+0, now above, with the exe's bytes)
   and our .drectve, as the SDK was built with /Zl. The compile records are byte for byte the same (/G5, C, same C1
   and C2), and /Zl gives the same bytes. The logging VC6's `constants` line for this function has only value
   constants, all of them referenced, and no symbol: so no declaration count can move it. Measured, all 88 / 36: 0 to
   63 extern pads ahead of the file, 40 extern variables and functions, 20 static functions defined ahead of it, and
   the prototype list removed. What's left is in the body. */
/* (hd29, 2026-11-18) Still 88 / 36. The SDK's own bameshop.obj (rpworld.lib) is this function's bytes, all 0x900 of
   them with relocations masked, so it can't say anything the exe doesn't. Its compile record gives the same tools as
   deps/vc6 (front end 12.00.8867, back end 9044), and it carries no locals: its .debug$S is just the object's name
   and that record, its .debug$F is FPO data (19 dwords of locals, 4 registers, a 15-byte prologue, as ours), and
   this function's section has no $L labels. The headers have no EDGEAVAIL. What it does show is the file's order:
   TriStripJoin comes after this function, which libGTASA's line table backs too (this function 1056-1403, Join
   1733-1899, TriStripMeshGenerate 1916-2149), so Join now follows it here. That changes no bytes. With the chain in
   a static helper and this function defined after TriStripMeshGenerate, VC6 still inlines it there (it inlines a
   static defined after its caller), so the order doesn't lift sp2's size limit. */
/* (hd28, 2026-11-18) Still 88 / 36. With the if/else select at the pass top (85 / 40, the exe's `neg; sbb; and ebp,
   -3; add ebp, 3` with currentAttempt's home at [esp + 34h], which the exe shares with bestOffset's home from the
   join on), these give that form's bytes: bestOffset declared in the else block (before or after `source`),
   offset and cacheOffset there too, `currentAttempt, bestOffset` swapped, bestOffset RwUInt32, bestSize ahead of the
   select, and `if (!preprocess)` with the arms swapped. The pass-top `?:` (84 / 41) keeps a spilled temporary of its
   own (`mov [esp + 3ch], eax; mov ecx, [esp + 3ch]; mov [esp + 40h], ecx`), which the if/else doesn't, and there the
   zero takes ebp. What's left on the if/else is hd17's: the zero in ecx through the first EDGEAVAIL pair and
   bestOffset in eax in the arms. */
/* (hd17, 2026-11-18) Still 88 / 36. The inlining is not what differs. In the logging VC6's log this function is 2772
   nodes, and its only expanded callee is TriStripBinEntryArrayDestroy (158, go=1 against a budget of 5544).
   TriStripBinEntryArrayCreate (365), TriStripMarkTriUsed (546) and TriStripFollow (789) have no caller lines: each is
   175 or more with two callers (this function and TriStripStripTrisExhaustive), so VC6 never offers them. That gives
   the exe's calls (one Create, one MarkTriUsed, two Follow) and the inlined Destroy whatever this body's size. The
   size only matters for TriStripMeshGenerate (1249, budget 2498), which must keep the call: the body has to stay over
   2498 nodes, the sp2 limit. So the 36 masked lines are colouring and what follows from it: the zero in ecx through
   the first EDGEAVAIL pair, currentAttempt in ebp, bestOffset in eax in the arms, and the late layout's copy of the
   else's join. Not kept (ranked as here): explicit `!= NULL` / `== FALSE` / `NULL !=` forms of EDGEAVAIL give this
   form's bytes (VC6 folds them before the constant temporaries); `used != TRUE` 400 masked (diff lines);
   bestOffset or both unsigned, currentAttempt `register` give the same bytes, an RwUInt8 currentAttempt is worse; a
   100-variant sweep of the select's four forms and bestSize = 0 at five places each (pass top, else top, after the
   bin search, after the chain, after trisUsedTemp) gives nothing below 88 / 36: the if/else select at the pass top
   with bestSize after the bin search is 97 / 40, the ?: at the top 84 / 41, this form with bestSize at the else's
   top 89 / 37. Android's placement (bestOffset = 0 at the top, the select and bestSize after the chain) is further
   off. The cacheOffset / trisUsedTemp order changes nothing. */
/* (hd38, 2026-11-18) Still 88 / 36, notes. hd37's lead (bestSize a memory variable in the IL) checked on the exe and
   tried, all 88 / 36 with the zero's pass-top block still refs 0:
   - The exe never takes bestSize's address. Its slot, [esp + 24h] after the four pushes (local +14h), has five
     references, all direct: the pass top's `mov [esp + 24h], ecx` and the two `cmp edi, [esp + 24h]; jbe; mov
     [esp + 24h], edi`. The function's only frame addresses are &edgelist (+30h) and &meshOpFreeLists (+34h), pushed to
     TriStripBinEntryArrayCreate, &binListArray (+3Ch), pushed to TriStripMarkTriUsed and both TriStripFollow calls,
     and &binListArray[i], cached at +0Ch. Those calls push the same arguments as this draft's, every scalar by value;
     no helper here or in rpworld.lib's exports takes an RwUInt32 * or RwInt32 *. bestSize is no field either: no
     aggregate is next to its slot.
   - An inlined static helper given &bestSize (with &bestOffset, or returning the offset) for the two `trisUsed >
     bestSize` tests: VC6 inlines it (size 37) and scalar-replaces bestSize again, so the IL is this form's. So do
     `(void)&bestSize;`, a pointer to it in a block, a one-field struct, and 8 to 100 unused locals ahead of it. A
     two-field struct with bestOffset is 114 / 43.
   So nothing natural makes bestSize memory: only an address that reaches a call would, and the exe has none. */
/* (hd37, 2026-11-18) Still 88 / 36, notes. The zero's references counted block by block, with a hook that adds each
   block's source lines to VC6's `block` lines (10707b6e; the block is [esp + 30h] there, its tuples +1Ch to +20h). In
   round one the zero (range 1) weighs only where 0 is stored to memory: the seven initialisations of binListArray's
   heads, meshOpFreeLists and edgelist (refs 7), the two `stripLen = 0` (2), `binListArray[0].head->prev = NULL` (1),
   the loop's `->prev = NULL` and three later ones. Every compare against 0 is `refs=0`, and so is every 0 given to a
   register-candidate local: the pass top's `currentAttempt = 0` and `bestSize = 0` are refs 0. So from the pass top
   (955) through the first pair (994) the zero has no positive block at all (+0 at each use, -4 to -8 at each block it
   lives through, -54 in all), in this form and in the `?:` one (-82).
   - Natural zeros added at the pass top, on the `?:` select and on the if/else: `bestOffset = 0`, `offset = 0`,
     `cacheOffset = 0`, `testResult = FALSE`, `newStrip = NULL`, `trisUsedTemp = 0`, `nextEdge = firstEdge = NULL`,
     `bestSize = 0` first. None adds a reference: they're constant copies or dead (84 / 41 on `?:`, 88 / 36 on
     if/else, 86 / 43 for the edges). bestSize as a one-element array is scalar-replaced too (unchanged).
   - `volatile RwUInt32 bestSize` makes the pass top's store count (+6 at 960), but with code (114 / 56).
   So no zeroed local supplies the reference. The exe's only store in that region is bestSize's
   (`mov [esp + 24h], ecx`), the same as ours. It would count if bestSize were a memory variable in the IL, as an
   address-taken local is. Nothing in this function takes its address, so this is a guess, not a lead. */
/* (hd40, 2026-11-18) Still 88 / 36, notes. Other flags as a clue to a pragma (raw / masked for this function, and how
   many of the file's 33 matched functions stop matching):
   - The same 88 / 36 with all others matching: /G3, /G4, /GB, no /G, /G7, /Ox, /Ot, /Gs-, /Gs4096, /GF, /Gf, /Gd, /J,
     /Zp4, /Zp8, /Zp16, /Zi, /Z7, /GA, /GR, /Gi, /Gm, /GX-, /ML, /arch:SSE, /QI0f, the /O2 switches spelt out. /Op,
     /QIfdiv and /QIfist are 88 / 36 with 1 or 2 others off; /MD with 4.
   - Worse: /G6 170 / 109, /Ob1 or /Ob0 123 / 71, /Oy- 315, /Og- 1014, /Oa 331, /Ow 299, /Oi- 237, /O1 and /Os 547,
     /Zp1 or /Zp2 99 / 47, /Ge and /Gs0 90 / 38 (15 others off), /Gh 89 / 37 (all others off). /Gr, /Gz and /Za don't
     compile.
   - In the file, around this function only: `#pragma inline_depth(1 to 255)`, `inline_recursion(on)`,
     `optimize("p"/"t"/"y"/"g"/"", on)` and `pack(1)` give 88 / 36; inline_depth(0) 123 / 71, optimize("s", on)
     547 / 433. `#pragma function(memset, memcpy)` at the top is 237 / 128. The SDK headers' own pragmas are a
     `pack(push, 1)` / `pack(pop)` pair in rwcore.h, `function(acos, ...)` in rwplcore.h and warnings: none is in effect
     here. So nothing points to a pragma or to other flags.
   - The maintainer's Hex-Rays reading: the exe doesn't compute currentAttempt's select twice. It stores it at the pass
     top (`mov [esp + 34h], ebp`) and reloads it at the join of arms 3 to 5 (`mov ebp, [esp + 34h]`, 759c46) before the
     slot is reused for bestOffset; Hex-Rays reads the reload as the expression. The select written again at the end
     of arms 3 to 5 is 162 / 85 (if/else), 215 / 108 (`?:`), 170 / 70 (`?:` at both places).
   - The first pair's `mov ecx, 1` with the zero left in ecx is the colouring (hd34): EDGEAVAIL spelt with `? 1 : 0`
     on both terms (114 / 35), the second only (88 / 36), the first only (114 / 35), with the terms swapped (95 / 49),
     `(RwInt32)` casts or `!= NULL && == FALSE` (88 / 36), or `tri ? !used : 0` (246 / 147) don't give it. The function
     top (the zeroed locals, the free lists, the bin heads, before TriStripBinEntryArrayCreate) already matches: the
     first difference is at the pass top, 7598bb. */
/* (hd46, 2026-11-18) Still 88 / 36, notes.
   - Three permuters ran side by side for about 85 minutes, about 22,000 variants each, with hd32's natural mutations
     and hd44's select and `bestSize = 0` moves. Each was scored by masked count first and raw count second. The bases
     were this draft (88 / 36), the pass-top if/else select (85 / 40) and the chain assigning cacheOffset (83 / 40).
     None improved on its base. The if/else run's first step went to this draft's 88 / 36, a third of every run's
     variants scored the base's own count, and nothing went lower.
   - The inner if/elses' spellings, on all three bases: the if/else with `<=` and its arms swapped compiles to the
     same bytes. `(a > b) + 1` / `(c <= d)`, `1 + (a > b)` / `!(c > d)`, `?: 2 : 1` / `?: 0 : 1` and their `<=` forms
     all compile alike, to setg/inc and setle, but are worse: draft 99 / 39, if/else 102 / 39, cacheOffset 114 / 52.
     They move the pass-top select (the 3 takes ebp, and neg/sbb come first), and don't change the zero.
     Writing `b < a` for `a > b` is 131 / 75 on all three. So the plain if/else is the arms' form, and it already
     gives setg/inc and setle.
   - Android's `> 1` for `>= 2` in the chain's tests: draft 100 / 48, if/else 97 / 52, cacheOffset 95 / 52. The exe
     has `cmp r, 2; jl`.
   - The exe's first inner if/else copies its tail (`add; add; [xor]; cmp; setg al; inc eax; jmp 759c46`) into both
     arms of the last EDGEAVAIL term, whose 0/1 is in eax, the result register. Ours keeps one tail after a join.
     hd42's forced results (45 / 4) don't list it among what's left, so it most likely follows the colouring and
     isn't a separate source difference.
   - libGTASA's DWARF (inlined into TriStripMeshGenerate): bestOffset and currentAttempt are RwInt32, offset and
     bestSize RwUInt32 as here, and cacheOffset has no location. That fits a cacheOffset copied from bestOffset and
     propagated away, but doesn't rule out the cacheOffset chain. */
/* (hd44, 2026-11-18) Still 88 / 36, notes. Android's `bestOffset = 0;` read against the exe, on the pass-top
   if/else select (85 / 40):
   - The exe assigns bestOffset in every arm of the chain. Arm 3 is `xor eax, eax; jmp 759c46`, and the two inner
     if/elses are `setg al; inc eax` (2 or 1) and `setle al` (0 or 1), so both of their arms are written. With every
     arm kept, Android's `= 0` at the pass top (ahead of the select or after bestSize) is dead and gives this form's
     bytes (85 / 40), so it can't be what makes bestOffset live in the chain's tests.
   - The liveness needs an arm that doesn't write it, and each costs code the exe has: arm 3 left empty is 190 / 79
     (the `xor eax, eax` arm becomes a memory store), the inner `= 0` arm left empty 186 / 50 (the setle goes, and
     the 0 is stored to bestOffset's slot), both 200 / 53. Android's whole pass (bestSize, trisUsedTemp and the select
     after the chain, `offset = cacheOffset`, `<= 3`, EDGEFREE2 without `> 0`) is 205 / 117, and with the exe's
     select and bestSize at the pass top 166 / 85, with either arm empty 288 / 166.
   - In the one-arm-empty forms the hooked VC6's drops change as hd42 wanted (bestOffset leaves the 17-range set:
     its top piece goes in the second round's 30-range set), but the zero then takes ebp at the pass top.
   - A permuter (hd32's, masked count first, with the select and `bestSize = 0` / `bestOffset = 0` moves) from the
     inner-empty form went 50 -> 43 masked (43 / 80) in its first 500 variants and found nothing better in the five
     minutes after: the empty arm's store stays.
   - Other chain spellings on the if/else select: the inner if/elses as `?:` (alone, or the whole else, or the whole
     chain as one `?:`) 102 / 39; the inner else's `if` lifted into the chain (`else if (e0 > e1) {...} else if (e1 >
     e2)`) 85 / 40; the chain assigning cacheOffset and `bestOffset = cacheOffset;` after it 83 / 40 (84 / 40 with
     the copy after trisUsedTemp), and 43 / 4 with hd42's best split forcing (path `......1..1`, its kill skips, ranges
     66 and 67 last), against 45 / 4 for this select: the arms' register is still edx for eax.
   So Android's text doesn't supply the liveness either; the region property hd42 found must come from elsewhere. */
/* (hd42, 2026-11-18) Still 88 / 36, notes. Split forcing (symptom 2026-11-18-1327), on the SDK's if/else select
   (85 / 40). Two hooks on the scratch VC6 C2 send the n-th drop set to the one-by-one split or to the grouping
   (10743bf5), and skip the n-th kill the one-by-one split makes (the kill tuples at 1074560f and 1074563b, the jump
   bits at 107455f2 and 10745623). A greedy over those and hd35's priorities, over 4,000 compiles:
   - The drop path alone: only the 17-range set (bestOffset, cacheOffset, trisUsedTemp, pieces of bestSize, tv1241
     and tv1251) sent one by one helps, 57 / 22, and 48 / 15 with a later one too. The zero then keeps ecx from the
     pass top through the first EDGEAVAIL pair, compared against the flags as in the exe (`cmp [esi + 18h], ecx`),
     which no priority did. On this draft's select the best path is 79 / 34 (everything one by one is 210 / 133,
     everything grouped 93 / 41), and on the `?:` select nothing beats 84 / 41.
   - Then bestOffset: its first one-by-one region starts at arm 1 and floods the join, and the later arms start
     regions of their own, with kills at their exits (a kill tuple, then five jump bits). Skipping the tuple and the
     first four jump bits lets those arms' defs count, and the arms get a register (`mov edx, K` for `mov [esp +
     10h], K`): 50 / 4. The five jump bits without the tuple, four of them, or any one alone change nothing.
   - With two first-round priorities forced as well (temporaries tv532 and tv533 put last), 45 / 4. No path, kill or
     priority move (+-8, +-60, +-5000) improves on that. Left: edx where the exe has eax in the arms and the else's
     setg tail, the zero's `xor ecx, ecx` one instruction ahead of bestSize's store, and the frame's slots.
   So the split is the difference, and these knobs don't reach a forced 0. The IL property they point to is
   bestOffset live in the chain's test blocks, so that one region reaches all five arms, plus a drop set the
   grouping doesn't take. Android's `bestOffset = 0;` at the pass top with the two `= 0` arms left empty makes
   bestOffset live there, but it's 200 / 53 stock and no better than 113 / 23 forced. */
/* (hd41, 2026-11-18) Still 88 / 36, notes. Precedents in matched VC6 code (RenderWare's .c functions that match,
   with a scanner that follows a `xor r, r`'s zero through the control flow until r is written):
   - No matched function uses a zero register as the false value of a boolean term. Of the 16 terms of the form
     `(p && !p->f)` that end in `jne L; mov r, 1` (TriStripFollow's 8, BuildMeshGenerateExhaustiveTriStrip's 4,
     RwD3D9RasterStreamReadDDS's 3, RwD3D9SetTextureStageState's 1), 14 load the flag and test it, and 2 compare it
     with an immediate 0. None compares it with a register. The exe's first pair (`cmp [esi + 18h], ecx` and `cmp [eax
     + 18h], ecx; jne; mov ecx, 1`) has no precedent, even in the Exhaustive function, which has the same struct and
     macros.
   - A zero register compared with memory is common: 60 functions. In each of them the zero has several stores or
     compares near its compares with memory. Examples are TriStripMarkTriUsed's edi (`prev = NULL` stores, the NULL
     tests and `!...->used`, across its loop), the D3D9 render-state caches (rendst.c's ZWrite and ZTest:
     a zero global stored and compared), and p2altmdl.c's packet clears. In 759790 the zero's uses from the pass top to
     the first pair are one store (bestSize) and three compares (the head test and the bin search's two), in ours
     and in the exe. With
     currentAttempt's if, ours adds a store of currentAttempt's 0.
   - The select changes which range gets ebp. With `preprocess ? 0 : 3` (84 / 41), the zero gets ebp and
     currentAttempt goes to memory, where the exe has the zero in ecx and currentAttempt in ebp. On that form none of
     `bestOffset = 0;` at the pass top, a `for` bin search, bestSize and currentAttempt declared in the loop (either
     order), bestSize first, no bestSize initialiser (all 84 / 41) or an unsigned currentAttempt (87 / 44) changes
     it. `(!preprocess) * 3` is 77 / 40, which isn't a natural form and is worse masked. */
/* (hd35, 2026-11-18) Still 88 / 36. Forced in a scratch copy of the logging VC6 C2. One hook on the sorted insert
   (10708a6e: ecx = the range, edx = the list) sets a range's priority by its number and the how-manyth insert of it.
   Others log each set of ranges dropped at once (10743bda), the one-by-one split (107453f8), the region growth
   (10745670, with the block's source lines and its result) and the kills it makes (1074527d). All on the pass-top
   if/else select (85 / 40):
   - The drops: 15 ranges at once with the zero (constant id 1), then 11 with currentAttempt, bestSize, tv1241,
     tv1251, tv1259, tv1293 and tv1301, then 17 with bestOffset, cacheOffset, trisUsedTemp and pieces of bestSize,
     tv1241 and tv1251. All three go through the grouping (3 or more). The one-by-one path runs 8 times here,
     never for currentAttempt, bestOffset or the zero, so 10745670 doesn't decide them in this form.
   - currentAttempt's first-round priority (-254) forced: -200 and -100 change nothing; at 0 or more it's coloured
     in round one (154 / 94, 167 / 94).
   - A greedy search over every insert's priority (+-5000, then +-8 and +-60), one at a time: two of them help.
     tv1243 (the head's address, round one, -50) put last gives 76; tv1251's piece in the 17-range drop (-48) put
     last as well gives 70 / 25. With those, tv1251 drops later, with tv1241. Nothing else improved.
   - What the 25 masked lines left are: the zero at the pass top (`mov [esp + S], 0` for `xor ecx, ecx`) and its
     compares through the first EDGEAVAIL pair, bestOffset's arm stores (`mov [esp + S], K` for `mov eax, K`), the
     four memory compares and the else's setg tail.
   - The zero's pieces (followed by their symbol) all have a weight of 0 or less after its first drop, except two
     in edi and esi elsewhere. So no colouring order gives it ecx through the pass top: its piece there has no
     references to weigh. That's the split, not a priority. So the priorities alone don't reach 0, and the
     theory is incomplete.
   Next: the zero's piece from the pass top to the first pair. Find which IL references the exe has there that
   this IL doesn't (hd33: refs 0 in every block of the pass top, the bin search and the first pair). */
/* (hd34, 2026-11-18) Still 88 / 36. The used flags' memory compares are not a spelling, and not the field's type:
   - libGTASA's DWARF has TriBinEntry as declared here: tri, edge[3], next, prev, used and used2 as RwBool, adjCount
     as RwUInt8 (no bitfield, no char). libGTASA has no macro info, so EDGEAVAIL's own text isn't there.
   - The matched functions of this file compile the same `!p->used` text both ways. TriStripMarkTriUsed (75a250)
     tests `tri->edge[i]->tri1 && tri->edge[i]->tri1 != tri && !tri->edge[i]->tri1->used` as `cmp eax, edi; ...;
     cmp dword ptr [eax + 18h], edi`, with the zero in edi (newTri's NULL, live there). TriStripFollow (75a370)
     expands EDGEFREE2 and EDGEFREE, this file's macros of EDGEAVAIL's shape, as `mov ecx, [eax + 1Ch]; test ecx,
     ecx` for the first term (into the term's own result register) and `cmp dword ptr [eax + 1Ch], 0` for the
     second (eax holds tri2 and becomes its result, ecx holds the first term), in one expression.
   - So one IL compare gives all three: `cmp [mem], reg` where a register holds the zero, `cmp [mem], 0` (here,
     where the term's result register is the pointer's) and `mov r, [mem]; test r, r` otherwise. hd17's `!= NULL`,
     `== FALSE` and `NULL !=` forms fold to the same IL, and `used != TRUE` isn't the test.
   - The exe's first pair also uses the zero as the second term's false value: `cmp eax, ecx; je L; cmp [eax + 18h],
     ecx; jne L; mov ecx, 1; L: add edx, ecx`, where the first term has `xor edx, edx`. So the zero's piece ends in
     the first pair because it becomes that term, which is VC6's own coalescing once the zero has ecx there.
   What's left is hd33's: the zero has to get ecx from the pass top through the bin search to the first pair, and
   currentAttempt ebp through the first two tests, which is colouring. The region growth at 10745670 isn't hooked
   yet. */
/* (hd33, 2026-11-18) Still 88 / 36. The logging VC6's colour log, read for this draft and for the pass-top if/else
   select (85 / 40). A range's logged prio is the sum, over the `block` lines, of the block's `weight` (already the
   loop weight times its range count) times the range's `uses` refs, less the weight of each block it's `live`
   through. Summed that way, the first round's numbers:
   - None of them is coloured in round one. currentAttempt is -432 (if/else -254), bestOffset -312, the zero
     (constant id 1, referenced in 106 blocks and live through 86 more) -478 (-479) and bestSize -866 (-850), so all
     four are split.
   - The zero's refs are 0 in every block of the pass top, the bin search and the first EDGEAVAIL pair, in both
     forms. Its one ref there is the then-arm's `head->prev = NULL` store.
   - currentAttempt is coloured late in both forms, as a piece whose only free register is ebp: ours at prio 52,
     weight 60, and the if/else form's at prio -24, weight 76 (its weight is positive, so it still takes ebp).
     bestOffset's piece is prio 12 (if/else 8) with weight -12, so it goes to memory both times.
   - The exe tests four used flags in memory: the first pair's two as `cmp [esi + 18h], ecx` and `cmp [eax + 18h],
     ecx` (against the zero in ecx), and the second test's edge[0] pair as `cmp dword ptr [edx + 18h], 0` and `cmp
     dword ptr [ecx + 18h], 0`. Ours, and the if/else form, load every used flag into a register first (`mov r, [p +
     18h]; test r, r`), and no used flag is compared in memory. In the if/else form the zero gets no register at the
     top at all (`mov [esp + 28h], 0`, `test eax, eax`).
   - The commute lines name the chain's temporaries: tv1248 is edge[2], tv1251 its tri1 (`tv1248 + 4`) and tv1259
     its tri2 (`+ 8`). The used flags are memory operands in the IL (`[tv1251 + 24]`), so ours's `mov r, [p + 18h];
     test r, r` is the code generator's split of a memory compare with a free register. The exe's two immediate
     compares in the second test come where all seven registers are live: ecx (edge[0]), edx (its tri1), esi
     (edge[2]'s tri1, reloaded from [esp + 30h] at 759a1e), eax (edge[2]'s tri2), edi (the head), ebx (buildStrip)
     and ebp (currentAttempt, which arms 1 and 2 take to the join in ebp). Ours has edge[2]'s tri1 in ebp and esi
     free there, so it splits the compare through esi.
   - In ours, tv1251's third piece (prio -48, weight 16, only ebp free) takes ebp in the third round, from the first
     pair to the second test's `test ebp, ebp`. The exe keeps that pointer in esi for the first pair only.
   - In the if/else form, the third round gives ebp to tv1280 instead (prio -68, weight 28), which is the exe's
     `mov ebp, [ecx + 8]` in the third test. currentAttempt's loop piece then starts with a reload at the join
     (`mov ebp, [esp + 34h]` at 759c5c), where the exe keeps ebp from the pass top through the first two tests and
     arms 1 and 2, and reloads it in arms 3 to 5 only.
   So the number to change, on the if/else form, is currentAttempt's piece at the pass top. It has to reach the join
   through the first two tests, with the zero's in ecx. Which split decides where it stops is still open. */
/* (hd32, 2026-11-18) Still 88 / 36. A source permuter on this body under VC6 (/G5 /Ob2), scored by rank-drafts'
   streams, ran two 20-minute hill climbs, about 37,000 variants. The mutations were adjacent statements swapped,
   declarations reordered, split or `register`, compares commuted, `&&` operands swapped and `if (p)` written as
   `if (p != NULL)`. The second run could also turn the currentAttempt select into an if/else, a `?:` or `!preprocess`,
   and move `bestSize = 0;` to any statement boundary. The best were 85 / 39 (the first run) and 82 / 41 (the second:
   the `?:` select, `register` i and j, some `!= NULL` tests and a constant-first `4 > currentAttempt`). Neither is
   better on both counts, so the draft is unchanged. In matched VC6 code, a `?:` of two constants gives
   neg/sbb/and/add, as in _rpD3D9FindFormatV2d's DEC3N select. So the exe's select at the pass top is most likely a
   `?:` or an if/else, and the colouring difference is somewhere else. */
static RwBool TriStripStripTris(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList,
                                RwBool preprocess)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i, j;
    RwUInt32 trisUsed = 0;
    RwUInt32 trisUsedTemp = 0;
    TriBinList binListArray[TRISTRIPNUMBINS];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset, cacheOffset;
    MeshOpFreeLists meshOpFreeLists;
    RwInt32 bestOffset, currentAttempt;
    RwUInt32 bestSize = 0;
    RwBool testResult;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                      rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize,
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize,
                                                rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    while (trisUsed < numTris)
    {
        /* libGTASA's DWARF (TriStripStripTris inlined into TriStripMeshGenerate) has bestOffset `= 0` from the loop
           header on, so the pass starts by clearing it; VC6 drops the store as dead. */
        bestOffset = 0;
        /* `bestSize = 0;` and the if/else select are at the pass top, where Android has them at the join. The SDK
           object stores both here, ahead of the binListArray[0] test, so on the first bin's path too, where the
           join's statements don't run; VC6 adds no store to a path the source doesn't have it on, so they're
           statements the asm shows. libGTASA can't place them (clang hoists the select out of the loop with no
           row, and bestSize is a constant there), so Android's place is its decompiler's. */
        bestSize = 0;
        if (preprocess)
        {
            currentAttempt = 0;
        }
        else
        {
            currentAttempt = TRISTRIPNUMTRIALS - 1;
        }
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                            rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head->used2 = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;

            i = 1;
            while (!binListArray[i].head)
            {
                i++;
            }

            if (EDGEAVAIL(binListArray[i].head->edge[2]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[1]) >= 2)
            {
                offset = 1;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[0]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[2]) >= 2)
            {
                offset = 2;
            }
            else if (EDGEAVAIL(binListArray[i].head->edge[1]) >= 2 && EDGEAVAIL(binListArray[i].head->edge[0]) >= 2)
            {
                offset = 0;
            }
            else
            {
                if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[1]))
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[0]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        offset = 2;
                    }
                    else
                    {
                        offset = 1;
                    }
                }
                else
                {
                    if (EDGEAVAIL(binListArray[i].head->edge[1]) > EDGEAVAIL(binListArray[i].head->edge[2]))
                    {
                        offset = 0;
                    }
                    else
                    {
                        offset = 1;
                    }
                }
            }

            /* The selection writes offset and the join copies it to cacheOffset, then bestOffset: libGTASA's location
               lists (bestOffset `=0 sp+0x84 r4 sp+0xac`, none for cacheOffset, none for offset before the switch)
               come out of r15c exactly so, and not from Android's `cacheOffset = bestOffset;` after a selection into
               bestOffset. */
            /* trisUsedTemp is saved first: of the six orders of these three copies, only this one gives the SDK
               object's code (the others are 4 to 9 bytes off, fm8), and libGTASA has trisUsedTemp as a constant with
               no row, so nothing contradicts it. */
            trisUsedTemp = trisUsed;
            cacheOffset = offset;
            bestOffset = offset;
        nextAttempt:
            trisUsed = trisUsedTemp;
            for (j = 0; j < numTris; j++)
            {
                binEntryArray[j]->used2 = binEntryArray[j]->used;
            }

            switch (currentAttempt++)
            {
            case 0:
                offset = cacheOffset % 3;
                break;
            case 1:
                offset = (cacheOffset + 1) % 3;
                break;
            case 2:
                offset = (cacheOffset + 2) % 3;
                break;
            default:
                offset = bestOffset;
                break;
            }

            switch (offset)
            {
            case 0:
                nextEdge = binListArray[i].head->edge[1];
                firstEdge = binListArray[i].head->edge[0];
                break;
            case 1:
                nextEdge = binListArray[i].head->edge[2];
                firstEdge = binListArray[i].head->edge[1];
                break;
            case 2:
                nextEdge = binListArray[i].head->edge[0];
                firstEdge = binListArray[i].head->edge[2];
                break;
            }

            source = &triList[binListArray[i].head->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(binListArray[i].head, binListArray, currentAttempt);
            trisUsed++;

            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, currentAttempt);

            if (currentAttempt < TRISTRIPNUMTRIALS)
            {
                testResult = EDGEFREE2(firstEdge) > 0;
            }
            else
            {
                testResult = EDGEFREE(firstEdge) > 0;
            }
            if (testResult)
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, currentAttempt);

                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < TRISTRIPNUMTRIALS)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                if (trisUsed > bestSize)
                {
                    bestSize = trisUsed;
                    bestOffset = offset;
                }

                if (currentAttempt < TRISTRIPNUMTRIALS)
                {
                    goto nextAttempt;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), buildStrip);

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

static RwBool TriStripJoin(TriStripList *stripList, RwBool maintainWinding)
{
    RwUInt32 i;
    TriStripListEntry *newStrip;
    TriStripListEntry *stripPtr;
    TriStripListEntry *next;

    if (!stripList->head)
    {
        return FALSE;
    }

    newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                    rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    newStrip->stripLen = 0;
    newStrip->stripSize = 0;
    for (stripPtr = stripList->head; stripPtr; stripPtr = stripPtr->next)
    {
        newStrip->stripSize += stripPtr->stripLen + TRISTRIPJOINEXTRA;
    }
    newStrip->strip = (RwUInt16 *)RwMalloc(newStrip->stripSize * sizeof(RwUInt32), rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    stripPtr = stripList->head;
    for (i = 0; i < stripPtr->stripLen; i++)
    {
        newStrip->strip[newStrip->stripLen] = stripPtr->strip[i];
        newStrip->stripLen++;
    }
    RwFree(stripPtr->strip);
    stripPtr->strip = NULL;
    next = stripPtr->next;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
    stripPtr = next;

    while (stripPtr)
    {
        TriStripListEntry *tempStrip;

        /* PC's (not Android's): the next strip starts on the joined strip's last vertex, else on its second-to-last,
         * else it's the first left, and the repeated vertices are written straight in */
        tempStrip = stripPtr;
        while (tempStrip)
        {
            if (newStrip->strip[newStrip->stripLen - 1] == tempStrip->strip[0])
            {
                if ((newStrip->stripLen & 1) && maintainWinding)
                {
                    newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                    newStrip->stripLen++;
                }
                break;
            }
            tempStrip = tempStrip->next;
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            while (tempStrip)
            {
                if (newStrip->strip[newStrip->stripLen - 2] == tempStrip->strip[0])
                {
                    if (!(newStrip->stripLen & 1) && maintainWinding)
                    {
                        newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                        newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                        newStrip->stripLen += 2;
                    }
                    else
                    {
                        newStrip->strip[newStrip->stripLen] = tempStrip->strip[0];
                        newStrip->stripLen++;
                    }
                    break;
                }
                tempStrip = tempStrip->next;
            }
        }

        if (!tempStrip)
        {
            tempStrip = stripPtr;
            if ((newStrip->stripLen & 1) && maintainWinding)
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                newStrip->strip[newStrip->stripLen + 2] = tempStrip->strip[0];
                newStrip->stripLen += 3;
            }
            else
            {
                newStrip->strip[newStrip->stripLen] = newStrip->strip[newStrip->stripLen - 1];
                newStrip->strip[newStrip->stripLen + 1] = tempStrip->strip[0];
                newStrip->stripLen += 2;
            }
        }

        for (i = 0; i < tempStrip->stripLen; i++)
        {
            newStrip->strip[newStrip->stripLen] = tempStrip->strip[i];
            newStrip->stripLen++;
        }
        RwFree(tempStrip->strip);
        tempStrip->strip = NULL;

        if (stripPtr == tempStrip)
        {
            stripPtr = stripPtr->next;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), tempStrip);
        }
        else
        {
            TriStripListEntry *tempStrip2;

            for (tempStrip2 = stripPtr; tempStrip2->next != tempStrip; tempStrip2 = tempStrip2->next)
            {
            }
            tempStrip2->next = tempStrip->next;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), tempStrip);
        }
    }

    stripList->head = newStrip;
    newStrip->next = NULL;

    return TRUE;
}

/* Written `>= 2`, VC6 keeps the original's two tests of numTriangles (774 bytes off with `> 1`). meshEl steps before
 * the RwFree call: VC6 doesn't move the step across it */
static RpMeshHeader *TriStripMeshGenerate(RpBuildMesh *mesh, RwBool preprocess, RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * mesh->numTriangles,
                                                   rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < mesh->numTriangles; i++)
    {
        triPointers[i] = &(mesh->meshTriangles[i]);
    }

    qsort(triPointers, mesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (mesh->numTriangles >= 2)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < mesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                lastMat = triPointers[i]->material;
                numMats++;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats,
                                    rwMEMHINTDUR_FUNCTION | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (mesh->numTriangles >= 2)
    {
        for (i = 0; i < mesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = mesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RPMESHGLOBAL(triStripListEntryFreeList) = RwFreeListCreate(sizeof(TriStripListEntry), (mesh->numTriangles / 10) + 5,
                                                               4, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    tempTriPtr = triPointers;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices,
                                                  rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTris(triList, outMeshInfo[i].numIndices, &stripList, preprocess);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
        }

        RwFree(triList);
    }

    RwFreeListDestroy(RPMESHGLOBAL(triStripListEntryFreeList));
    RPMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RPMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RPMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        meshEl++;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
    }

    RwFree(triPointers);
    RwFree(outMeshes);
    RwFree(outMeshInfo);

    return result;
}


/* compiled in the matching build too, for RpTriStripDefaultCost, which inlines it (it has no address of its own) */
static RwBool _rpTriStripPolygonSharedVertex4(RpTriStripPolygon *poly1, RpTriStripPolygon *poly2,
                                              RpTriStripPolygon *poly3, RpTriStripPolygon *poly4)
{
    RwUInt32 i, j, k, l;

    for (i = 0; i < poly1->numEdges; i++)
    {
        for (j = 0; j < poly2->numEdges; j++)
        {
            if (poly1->vertIndex[i] == poly2->vertIndex[j])
            {
                break;
            }
        }

        if (j < poly2->numEdges)
        {
            for (k = 0; k < poly3->numEdges; k++)
            {
                if (poly1->vertIndex[i] == poly3->vertIndex[k])
                {
                    break;
                }
            }

            if (k < poly3->numEdges)
            {
                for (l = 0; l < poly4->numEdges; l++)
                {
                    if (poly1->vertIndex[i] == poly4->vertIndex[l])
                    {
                        break;
                    }
                }

                if (l < poly3->numEdges)
                {
                    return TRUE;
                }
            }
        }
    }

    return FALSE;
}

/* inlined into _rpTriStripGetStrip, in the SDK's object as here */
static RxVertexIndex _rpTriStripPolygonSharedVertex3(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                     RpTriStripPolygon *polygon3)
{
    RwUInt32 i, j, k;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                for (k = 0; k < polygon3->numEdges; k++)
                {
                    if (polygon1->vertIndex[i] == polygon3->vertIndex[k])
                    {
                        goto found;
                    }
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

/* inlined into _rpTriStripGetStrip, in the SDK's object as here */
static RxVertexIndex _rpTriStripPolygonSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                goto found;
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

/* inlined into _rpTriStripGetStrip, in the SDK's object as here */
static RxVertexIndex _rpTriStripPolygonOtherSharedVertex2(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2,
                                                          RxVertexIndex index)
{
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        if (index != polygon1->vertIndex[i])
        {
            for (j = 0; j < polygon2->numEdges; j++)
            {
                if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
                {
                    goto found;
                }
            }
        }
    }

found:
    return polygon1->vertIndex[i];
}

/* inlined into _rpTriStripGetStrip, in the SDK's object as here */
static RxVertexIndex _rpTriStripPolygonOtherVertex(RpTriStripPolygon *polygon, RxVertexIndex index1,
                                                   RxVertexIndex index2)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 != polygon->vertIndex[i] && index2 != polygon->vertIndex[i])
        {
            break;
        }
    }

    return polygon->vertIndex[i];
}

static void _rpTriStripTunnelEdges(_rpTriStripTunnel *tunnel)
{
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i++)
    {
        if (tunnel->edges[i]->strip)
        {
            tunnel->edges[i]->strip = FALSE;
        }
        else
        {
            tunnel->edges[i]->strip = TRUE;
        }
    }
}

static RwUInt32 _rpTriStripPolygonNumStripEdges(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 numStripEdges = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (polygon->edges[i]->strip)
        {
            numStripEdges++;
        }
    }

    return numStripEdges;
}

/* inlined into drafts only, in the SDK's object as here */
static void _rpTriStripMeshComplementTunnel(RpTriStripMesh *mesh, _rpTriStripTunnel *tunnel)
{
    RwUInt32 i;
    RpTriStripPolygon *polygon;
    RwUInt32 numStripEdges;

    _rpTriStripTunnelEdges(tunnel);

    for (i = 0; i <= tunnel->length; i++)
    {
        polygon = tunnel->polygons[i];
        numStripEdges = _rpTriStripPolygonNumStripEdges(polygon);

        if (polygon->inEndLink.next)
        {
            if (numStripEdges > 1)
            {
                rwLinkListRemoveLLLink(&polygon->inEndLink);
                rwLLLinkInitialize(&polygon->inEndLink);
            }
        }
        else if (numStripEdges < 2)
        {
            rwLinkListAddLLLink(&mesh->polygonEndList, &polygon->inEndLink);
        }
    }
}

static RwBool _rpTriStripTunnelCheckStrips(_rpTriStripTunnel *tunnel)
{
    RpTriStripPolygon *curr, *polygon, *next, *temp;
    RwUInt32 i;

    for (i = 0; i < tunnel->length; i += 2)
    {
        polygon = tunnel->polygons[i];
        curr = tunnel->polygons[i + 1];
        next = RpTriStripPolygonFollowStrip(curr, polygon);

        while (next && polygon != next)
        {
            temp = RpTriStripPolygonFollowStrip(next, curr);
            curr = next;
            next = temp;
        }

        if (next)
        {
            return FALSE;
        }
    }

    return TRUE;
}

static RwUInt32 _rpTriStripTunnelCost(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData)
{
    static RwUInt32 testFrame = 1;
    RwUInt32 i;
    RwUInt32 cost;
    RpTriStripPolygon *polygon, *next, *next2;

    cost = 0;
    for (i = 0; i <= tunnel->length; i++)
    {
        polygon = tunnel->polygons[i];
        if (testFrame != polygon->testFrame)
        {
            next = RpTriStripPolygonFollowStrip(polygon, NULL);
            while (next)
            {
                next2 = RpTriStripPolygonFollowStrip(next, polygon);
                polygon = next;
                next = next2;
            }

            cost += tunnelData->costCB(polygon, testFrame, tunnelData->data);
        }
    }

    testFrame++;

    return cost;
}

/* inlined into drafts only, in the SDK's object as here */
static RwBool _rpTriStripTunnelValid(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData)
{
    RwBool result;

    if ((tunnel->length & 1) && !tunnel->polygons[tunnel->length]->inEndLink.next)
    {
        return FALSE;
    }

    _rpTriStripTunnelEdges(tunnel);
    result = _rpTriStripTunnelCheckStrips(tunnel);

    if (!result || tunnel->length < 2)
    {
        _rpTriStripTunnelEdges(tunnel);
    }
    else
    {
        RwUInt32 oldCost, newCost;

        newCost = _rpTriStripTunnelCost(tunnel, tunnelData);
        _rpTriStripTunnelEdges(tunnel);
        oldCost = _rpTriStripTunnelCost(tunnel, tunnelData);

        result = oldCost > newCost;
    }

    return result;
}

/* inlined into RpTriStripMeshTunnel only, in the SDK's object as here. A plain static, as Android has it: VC6 inlines
   it by itself (__forceinline was cl 13's need) */
static RwBool _rpTriStripTunnelFind(_rpTriStripTunnel *tunnel, RpTriStripTunnelData *tunnelData,
                                    _rpTriStripTunnelStack *stack)
{
    _rpTriStripTunnelStack *top;
    RpTriStripPolygon *polygon;
    RpTriStripEdge *edge;
    RwBool strip;
    RwUInt32 i, j;

    top = stack;
    for (i = 0; i < tunnel->polygons[0]->numEdges; i++)
    {
        edge = tunnel->polygons[0]->edges[i];

        if (!edge->strip)
        {
            polygon = tunnel->polygons[0] == edge->poly1 ? edge->poly2 : edge->poly1;

            if (polygon)
            {
                top->edge = edge;
                top->polygon = polygon;
                top->length = 1;
                top++;
            }
        }
    }

    while (stack < top)
    {
        top--;

        tunnel->length = top->length;
        tunnel->edges[tunnel->length - 1] = top->edge;
        tunnel->polygons[tunnel->length] = top->polygon;
        strip = tunnel->length & 1;

        if (_rpTriStripTunnelValid(tunnel, tunnelData))
        {
            return TRUE;
        }

        if (tunnel->length < tunnel->maxLength)
        {
            polygon = tunnel->polygons[tunnel->length];
            for (i = 0; i < polygon->numEdges; i++)
            {
                edge = polygon->edges[i];

                if (strip == edge->strip && edge != tunnel->edges[tunnel->length - 1])
                {
                    top->polygon = polygon == edge->poly1 ? edge->poly2 : edge->poly1;

                    if (top->polygon)
                    {
                        for (j = 0; j <= tunnel->length; j++)
                        {
                            if (top->polygon == tunnel->polygons[j])
                            {
                                break;
                            }
                        }

                        if (j > tunnel->length)
                        {
                            top->length = tunnel->length + 1;
                            top->edge = edge;
                            top++;
                        }
                    }
                }
            }
        }
    }

    return FALSE;
}

/* inlined into drafts only, in the SDK's object as here */
static RwBool _rpTriStripPolygonWindingCorrect(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                               RwUInt32 winding)
{
    RwUInt32 i;

    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 == polygon->vertIndex[i])
        {
            break;
        }
    }

    if (index2 == polygon->vertIndex[(i + 1) % polygon->numEdges])
    {
        return (winding == 1);
    }

    return (winding == 2);
}

/* inlined into drafts only, in the SDK's object as here */
static RwBool _rpTriStripPolygonStripIndex(RpTriStripPolygon *polygon, RxVertexIndex index1, RxVertexIndex index2,
                                           RxVertexIndex index3, RxVertexIndex *index)
{
    RwUInt32 i;
    RwBool tristrip = FALSE;

    *index = index1;
    for (i = 0; i < polygon->numEdges; i++)
    {
        if (index1 == polygon->vertIndex[i] || index2 == polygon->vertIndex[i] || index3 == polygon->vertIndex[i])
        {
            if (index2 == polygon->vertIndex[i])
            {
                tristrip = TRUE;
            }
        }
        else
        {
            *index = polygon->vertIndex[i];
        }
    }

    return tristrip;
}

/* inlined into drafts only, in the SDK's object as here */

/* compiled in the matching build too, for _rpTriStripMeshCreate and RpTriStripDefaultCost, which inline it (it has no
   address of its own) */
static RwUInt32 _rpTriStripPolygonSharedVertices(RpTriStripPolygon *polygon1, RpTriStripPolygon *polygon2)
{
    RwUInt32 numShared = 0;
    RwUInt32 i, j;

    for (i = 0; i < polygon1->numEdges; i++)
    {
        for (j = 0; j < polygon2->numEdges; j++)
        {
            if (polygon1->vertIndex[i] == polygon2->vertIndex[j])
            {
                numShared++;
                break;
            }
        }
    }

    return numShared;
}


/* inlined into drafts only, in the SDK's object as here */
static RwUInt32 _rpTriStripPolygonAdjCount(RpTriStripPolygon *polygon)
{
    RwUInt32 i;
    RwUInt32 adj = 0;

    for (i = 0; i < polygon->numEdges; i++)
    {
        RpTriStripEdge *edge = polygon->edges[i];

        if ((edge->poly1 && polygon != edge->poly1 && edge->poly1->inFreeLink.next) ||
            (edge->poly2 && polygon != edge->poly2 && edge->poly2->inFreeLink.next))
        {
            adj++;
        }
    }

    return adj;
}


static RpTriStripEdge *_rpTriStripEdgeFindNext(RpTriStripEdge *edge, RpTriStripPolygon *polygon,
                                               RxVertexIndex otherIndex, RwUInt32 testFrame)
{
    RwUInt32 i;
    RpTriStripEdge *testEdge;
    RpTriStripPolygon *testPolygon;

    for (i = 0; i < 3; i++)
    {
        testEdge = polygon->edges[i];
        if (edge != testEdge && otherIndex != testEdge->vert1 && otherIndex != testEdge->vert2)
        {
            testPolygon = polygon == testEdge->poly1 ? testEdge->poly2 : testEdge->poly1;
            if (testPolygon && testFrame != testPolygon->testFrame && testPolygon->inFreeLink.next)
            {
                break;
            }
        }
    }

    if (i != 3)
    {
        return testEdge;
    }

    for (i = 0; i < 3; i++)
    {
        testEdge = polygon->edges[i];
        if (edge != testEdge)
        {
            testPolygon = polygon == testEdge->poly1 ? testEdge->poly2 : testEdge->poly1;
            if (testPolygon && testFrame != testPolygon->testFrame && testPolygon->inFreeLink.next)
            {
                break;
            }
        }
    }

    if (i == 3)
    {
        testEdge = NULL;
    }

    return testEdge;
}

static RpTriStripMesh *_rpTriStripMeshCreate(RpBuildMeshTriangle **triangles, RwUInt32 numTriangles)
{
    RwUInt32 i, j;
    RpTriStripMesh *mesh;
    RpTriStripEdge *edge, *testEdge;
    RpTriStripPolygon *poly;
    _rpTriStripVertex *vertices;
    _rpTriStripEdge *edges, *nextEdge;
    RwUInt32 numVertices;

    numVertices = 0;
    for (i = 0; i < numTriangles; i++)
    {
        for (j = 0; j < 3; j++)
        {
            /* the index first, as the original's cmp eax, esi has it: VC6 keeps a compare's operands in the source's
               order (Android's numVertices < vertIndex[j] gives cmp esi, eax, #1854) */
            if (triangles[i]->vertIndex[j] > numVertices)
            {
                numVertices = triangles[i]->vertIndex[j];
            }
        }
    }

    vertices = (_rpTriStripVertex *)RwMalloc(numVertices * sizeof(_rpTriStripVertex),
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    for (i = 0; i < numVertices; i++)
    {
        rwLinkListInitialize(&vertices[i].triangleList);
    }

    edges = (_rpTriStripEdge *)RwMalloc(numTriangles * 3 * sizeof(_rpTriStripEdge),
                                        rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    /* set here, between the two RwMallocs, where the original stores it; VC6 doesn't move the store across a call, and
       Android's, after poly and edge, is stored after the mesh's RwMalloc in another slot (#1854) */
    nextEdge = edges;

    mesh = (RpTriStripMesh *)RwMalloc(
        sizeof(RpTriStripMesh) + numTriangles * (sizeof(RpTriStripPolygon) + 3 * sizeof(RpTriStripEdge)),
        rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    mesh->numPolygons = numTriangles;
    rwLinkListInitialize(&mesh->polygonEndList);
    rwLinkListInitialize(&mesh->polygonFreeList);
    rwLinkListInitialize(&mesh->polygonUsedList);
    rwLinkListInitialize(&mesh->edgeFreeList);
    rwLinkListInitialize(&mesh->edgeUsedList);

    poly = (RpTriStripPolygon *)(mesh + 1);
    edge = (RpTriStripEdge *)(poly + numTriangles);

    for (i = 0; i < numTriangles; i++)
    {
        poly->vertIndex[0] = triangles[i]->vertIndex[0];
        poly->vertIndex[1] = triangles[i]->vertIndex[1];
        poly->vertIndex[2] = triangles[i]->vertIndex[2];

        rwLinkListAddLLLink(&mesh->polygonUsedList, &poly->inUsedLink);
        rwLinkListAddLLLink(&mesh->polygonEndList, &poly->inEndLink);
        poly->numEdges = 3;
        poly->testFrame = 0;

        for (j = 0; j < 3; j++)
        {
            RxVertexIndex index1, index2;
            _rpTriStripVertex *vertex;
            RwLLLink *curr, *end;

            index1 = poly->vertIndex[j];
            index2 = poly->vertIndex[(j + 1) % 3];
            if (index1 > index2)
            {
                RxVertexIndex temp = index1;

                index1 = index2;
                index2 = temp;
            }
            vertex = &vertices[index1];

            curr = rwLinkListGetFirstLLLink(&vertex->triangleList);
            end = rwLinkListGetTerminator(&vertex->triangleList);
            while (curr != end)
            {
                testEdge = rwLLLinkGetData(curr, _rpTriStripEdge, inVertexLink)->edge;
                if (index2 == testEdge->vert2 && NULL == testEdge->poly2 &&
                    2 == _rpTriStripPolygonSharedVertices(poly, testEdge->poly1))
                {
                    break;
                }
                curr = rwLLLinkGetNext(curr);
            }

            if (curr != end)
            {
                poly->edges[j] = testEdge;
                testEdge->poly2 = poly;
            }
            else
            {
                rwLinkListAddLLLink(&mesh->edgeUsedList, &edge->inUsedLink);
                poly->edges[j] = edge;
                edge->poly1 = poly;
                edge->poly2 = NULL;
                edge->vert1 = index1;
                edge->vert2 = index2;
                edge->strip = FALSE;

                nextEdge->edge = edge;
                rwLinkListAddLLLink(&vertex->triangleList, &nextEdge->inVertexLink);
                nextEdge++;
                edge++;
            }
        }

        poly++;
    }

    RwFree(edges);
    RwFree(vertices);

    return mesh;
}

static void _rpTriStripGetStrip(RwLLLink *link, RpTriStripPolygon **polygon1, RpTriStripPolygon **polygon2,
                                RpTriStripPolygon **polygon3, RxVertexIndex *index1, RxVertexIndex *index2,
                                RxVertexIndex *index3)
{
    *polygon1 = rwLLLinkGetData(link, RpTriStripPolygon, inEndLink);
    *polygon2 = RpTriStripPolygonFollowStrip(*polygon1, NULL);
    if (!*polygon2)
    {
        *index1 = (*polygon1)->vertIndex[0];
        *index2 = (*polygon1)->vertIndex[1];
        *index3 = (*polygon1)->vertIndex[2];
        *polygon3 = NULL;
    }
    else
    {
        *polygon3 = RpTriStripPolygonFollowStrip(*polygon2, *polygon1);
        if (!*polygon3)
        {
            *index3 = _rpTriStripPolygonSharedVertex2(*polygon1, *polygon2);
        }
        else
        {
            *index3 = _rpTriStripPolygonSharedVertex3(*polygon1, *polygon2, *polygon3);
        }

        *index2 = _rpTriStripPolygonOtherSharedVertex2(*polygon1, *polygon2, *index3);

        *index1 = _rpTriStripPolygonOtherVertex(*polygon1, *index2, *index3);
    }
}

/* The polygons aren't initialised, the indices copied at fixed offsets before one step of the pointer, and winding
 * tested before curr in the second search: VC6 then gives the original's code */
static void _rpTriStripMeshCreateOutput(RpTriStripMesh *inMesh, RpMesh *outMesh, RpTriStripData *data)
{
    RwLLLink *curr, *end;
    RpTriStripPolygon *polygon1, *polygon2, *polygon3;
    RwUInt32 winding;
    RxVertexIndex *indices;
    RxVertexIndex index1, index2, index3;
    RxVertexIndex index, testIndex;

    winding = data->ignoreWinding ? 0 : 1;
    indices = outMesh->indices;
    curr = end = rwLinkListGetTerminator(&inMesh->polygonEndList);

    for (;;)
    {
        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }

                    if (indices != outMesh->indices)
                    {
                        indices[0] = indices[-1];
                        indices[1] = index1;
                        indices += 2;
                    }

                    break;
                }
            }
        }

        if (curr == end)
        {
            curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList);
            if (curr == end)
            {
                break;
            }

            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (indices != outMesh->indices)
            {
                indices[0] = indices[-1];
                indices[1] = index1;
                indices += 2;
            }
            *indices++ = index1;
        }

        *indices++ = index1;
        *indices++ = index2;
        *indices++ = index3;

        while (NULL != polygon2)
        {
            polygon1 = polygon2;
            polygon2 = polygon3;
            polygon3 = polygon2 ? RpTriStripPolygonFollowStrip(polygon2, polygon1) : NULL;

            if (polygon1->inEndLink.next)
            {
                rwLinkListRemoveLLLink(&polygon1->inEndLink);
                rwLLLinkInitialize(&polygon1->inEndLink);
            }

            if (_rpTriStripPolygonStripIndex(polygon1, indices[-3], indices[-2], indices[-1], &index))
            {
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1], winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        indices[0] = indices[-2];
                        indices[1] = indices[-2];
                        indices[2] = indices[-1];
                        indices += 3;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon2 ||
                     _rpTriStripPolygonStripIndex(polygon2, indices[-3], indices[-1], index, &testIndex))
            {
                indices[0] = indices[-1];
                indices[-1] = indices[-3];
                indices++;
                if (winding)
                {
                    if (!_rpTriStripPolygonWindingCorrect(polygon1, indices[-2], indices[-1],
                                                          winding ^ TRISTRIPWINDINGSWAP))
                    {
                        indices[1] = indices[-2];
                        indices[2] = indices[-1];
                        indices[0] = indices[-1];
                        indices[-2] = indices[-1];
                        indices += 3;
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                }
                *indices++ = index;
            }
            else if (NULL == polygon3 ||
                     _rpTriStripPolygonStripIndex(polygon3, indices[-3], index, testIndex, &testIndex))
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index1, winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index1;
                *indices++ = index;
            }
            else
            {
                index1 = indices[-3];
                *indices = indices[-1];
                indices++;
                if (winding)
                {
                    if (_rpTriStripPolygonWindingCorrect(polygon1, indices[-1], index, winding))
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }
                    else
                    {
                        *indices = indices[-1];
                        indices++;
                    }
                }
                *indices++ = index;
                *indices++ = index1;
            }
        }

        rwLinkListRemoveLLLink(curr);
        rwLLLinkInitialize(curr);

        for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
        {
            _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
            if (index1 == indices[-1])
            {
                if (!winding || _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding))
                {
                    if (winding)
                    {
                        winding ^= TRISTRIPWINDINGSWAP;
                    }

                    break;
                }
            }
        }

        if (winding && curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-1])
                {
                    *indices++ = index1;
                    break;
                }
            }
        }

        if (curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    if (!winding ||
                        _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ TRISTRIPWINDINGSWAP))
                    {
                        *indices++ = index1;
                        break;
                    }
                }

                if (index2 == indices[-1])
                {
                    if (!winding ||
                        _rpTriStripPolygonWindingCorrect(polygon1, index1, index2, winding ^ TRISTRIPWINDINGSWAP))
                    {
                        *indices++ = index2;
                        break;
                    }
                }
            }
        }

        if (winding && curr == end)
        {
            for (curr = rwLinkListGetFirstLLLink(&inMesh->polygonEndList); curr != end; curr = rwLLLinkGetNext(curr))
            {
                _rpTriStripGetStrip(curr, &polygon1, &polygon2, &polygon3, &index1, &index2, &index3);
                if (index1 == indices[-2])
                {
                    winding ^= TRISTRIPWINDINGSWAP;
                    *indices++ = index1;
                    *indices++ = index1;
                    break;
                }

                if (index2 == indices[-1])
                {
                    winding ^= TRISTRIPWINDINGSWAP;
                    *indices++ = index2;
                    *indices++ = index2;
                    break;
                }
            }
        }
    }

    outMesh->numIndices = (RwUInt32)(indices - outMesh->indices);
}

RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle *meshTriangles;
    RwUInt32 numIndices;
    RwUInt32 numTriangles;
    RwInt32 numStrips;
    RwUInt32 meshSize;
    RxVertexIndex *FillStripInds;
    RpMesh *FillStripEl;

    numTriangles = buildMesh->numTriangles;
    meshTriangles = buildMesh->meshTriangles;
    numStrips = numTriangles;
    numIndices = numTriangles * 3;

    meshSize = sizeof(RpMeshHeader) + numStrips * sizeof(RpMesh) + numIndices * sizeof(RxVertexIndex);
    result = _rpMeshHeaderCreate(meshSize);
    memset(result, TRISTRIPMESHFILL, meshSize);

    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = (RwUInt16)numStrips;
    result->serialNum = 0;
    result->totalIndicesInMesh = numIndices;
    result->firstMeshOffset = 0;

    FillStripEl = (RpMesh *)(result + 1);
    FillStripInds = (RxVertexIndex *)(FillStripEl + numStrips);
    while (--numStrips >= 0)
    {
        FillStripEl->indices = FillStripInds;
        FillStripEl->numIndices = 3;
        FillStripEl->material = meshTriangles->material;
        *FillStripInds++ = meshTriangles->vertIndex[0];
        *FillStripInds++ = meshTriangles->vertIndex[1];
        *FillStripInds++ = meshTriangles->vertIndex[2];
        meshTriangles++;
        FillStripEl++;
    }

    return result;
}

RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, FALSE, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, FALSE, FALSE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, TRUE, TRUE);
}

RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return TriStripMeshGenerate(buildMesh, TRUE, FALSE);
}

/* Inlined into BuildMeshGenerateExhaustiveTriStrip, its only caller, in the SDK's object as here (VC6 does so by itself).
 * Each trial strip counts from a copy of trisUsed, as libGTASA's DWARF and columns give it (rwline2): startTrisUsed
 * (line 1512 of its source, beside source), `trisUsed = startTrisUsed + 1 +` with TriStripFollow on the next line
 * (column 33), and the score written out over three lines, `length =`, `(trisUsed - startTrisUsed) -` (columns 43 and
 * 60) and `(buildStrip->stripLen - (trisUsed - startTrisUsed));` (stripLen at 46). That keeps the original's
 * uncancelled `lea eax, [eax + ecx + 1]; sub eax, ecx` and its frame; bestTri is set before bestLength, and bestLength
 * before bestTri and offset when a trial wins, for the order of the original's stores. */
static RwBool TriStripStripTrisExhaustive(RpBuildMeshTriangle *triList, RwUInt32 numTris, TriStripList *stripList)
{
    Edge *edgelist = NULL;
    TriStripListEntry *newStrip, *buildStrip, *revBuildStrip;
    RwUInt32 i;
    RwUInt32 trisUsed = 0;
    TriBinList binListArray[TRISTRIPNUMBINS];
    TriBinEntry **binEntryArray;
    Edge *nextEdge = NULL;
    Edge *firstEdge = NULL;
    RwUInt32 offset = 0;
    MeshOpFreeLists meshOpFreeLists;
    TriBinEntry *bestTri;
    RwInt32 bestLength = 0;

    binListArray[0].head = NULL;
    binListArray[1].head = NULL;
    binListArray[2].head = NULL;
    binListArray[3].head = NULL;

    meshOpFreeLists.binEntryFreeList = NULL;
    meshOpFreeLists.edgeFreeList = NULL;

    binEntryArray = TriStripBinEntryArrayCreate(numTris, &meshOpFreeLists, &edgelist, triList);

    for (i = 0; i < numTris; i++)
    {
        binEntryArray[i]->next = binListArray[binEntryArray[i]->adjCount].head;
        if (binEntryArray[i]->next)
        {
            binEntryArray[i]->next->prev = binEntryArray[i];
        }
        binListArray[binEntryArray[i]->adjCount].head = binEntryArray[i];
        binEntryArray[i]->prev = NULL;
    }

    buildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                      rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    buildStrip->stripSize = (numTris * 2) + 2;
    buildStrip->stripLen = 0;
    buildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripSize,
                                             rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    revBuildStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    revBuildStrip->stripSize = (numTris * 2) + 2;
    revBuildStrip->stripLen = 0;
    revBuildStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * revBuildStrip->stripSize,
                                                rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    while (trisUsed < numTris)
    {
        if (binListArray[0].head)
        {
            RwUInt32 tri = binListArray[0].head->tri;

            newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                            rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->next = stripList->head;
            stripList->head = newStrip;
            newStrip->stripSize = 3;
            newStrip->stripLen = 3;
            newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * 3, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            newStrip->strip[0] = triList[tri].vertIndex[0];
            newStrip->strip[1] = triList[tri].vertIndex[1];
            newStrip->strip[2] = triList[tri].vertIndex[2];
            binListArray[0].head->used = TRUE;
            binListArray[0].head = binListArray[0].head->next;
            if (binListArray[0].head)
            {
                binListArray[0].head->prev = NULL;
            }
            trisUsed++;
        }
        else
        {
            RpBuildMeshTriangle *source;
            RwInt32 startTrisUsed = trisUsed;

            bestTri = NULL;
            bestLength = RwInt32MINVAL;
            for (i = 1; i < TRISTRIPNUMBINS; i++)
            {
                TriBinEntry *entry = binListArray[i].head;

                while (entry)
                {
                    RwUInt32 j;
                    RwInt32 length;

                    for (j = 0; j < 3; j++)
                    {
                        if (EDGEAVAIL(entry->edge[(1 + j) % 3]))
                        {
                            RwUInt32 k;

                            for (k = 0; k < numTris; k++)
                            {
                                binEntryArray[k]->used2 = binEntryArray[k]->used;
                            }

                            switch (j)
                            {
                            case 0:
                                nextEdge = entry->edge[1];
                                firstEdge = entry->edge[0];
                                break;
                            case 1:
                                nextEdge = entry->edge[2];
                                firstEdge = entry->edge[1];
                                break;
                            case 2:
                                nextEdge = entry->edge[0];
                                firstEdge = entry->edge[2];
                                break;
                            }

                            source = &triList[entry->tri];

                            buildStrip->strip[0] = source->vertIndex[(0 + j) % 3];
                            buildStrip->strip[1] = source->vertIndex[(1 + j) % 3];
                            buildStrip->strip[2] = source->vertIndex[(2 + j) % 3];
                            buildStrip->stripLen = 3;

                            TriStripMarkTriUsed(entry, binListArray, 1);
                            trisUsed = startTrisUsed + 1 +
                                TriStripFollow(buildStrip, nextEdge, binListArray, triList, 1);
                            length =
                                (trisUsed - startTrisUsed) -
                                (buildStrip->stripLen - (trisUsed - startTrisUsed));

                            if (length > bestLength)
                            {
                                bestLength = length;
                                bestTri = entry;
                                offset = j;
                            }
                        }
                    }

                    entry = entry->next;
                }
            }

            switch (offset)
            {
            case 0:
                nextEdge = bestTri->edge[1];
                firstEdge = bestTri->edge[0];
                break;
            case 1:
                nextEdge = bestTri->edge[2];
                firstEdge = bestTri->edge[1];
                break;
            case 2:
                nextEdge = bestTri->edge[0];
                firstEdge = bestTri->edge[2];
                break;
            }

            source = &triList[bestTri->tri];

            buildStrip->strip[0] = source->vertIndex[(0 + offset) % 3];
            buildStrip->strip[1] = source->vertIndex[(1 + offset) % 3];
            buildStrip->strip[2] = source->vertIndex[(2 + offset) % 3];
            buildStrip->stripLen = 3;

            TriStripMarkTriUsed(bestTri, binListArray, TRISTRIPNUMTRIALS);
            trisUsed = startTrisUsed + 1;
            trisUsed += TriStripFollow(buildStrip, nextEdge, binListArray, triList, TRISTRIPNUMTRIALS);

            if (EDGEAVAIL(firstEdge))
            {
                revBuildStrip->strip[0] = buildStrip->strip[1];
                revBuildStrip->strip[1] = buildStrip->strip[0];
                revBuildStrip->stripLen = 2;
                trisUsed += TriStripFollow(revBuildStrip, firstEdge, binListArray, triList, TRISTRIPNUMTRIALS);

                if (revBuildStrip->stripLen & 1)
                {
                    revBuildStrip->strip[revBuildStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 2];
                    revBuildStrip->stripLen++;
                }

                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen + revBuildStrip->stripLen - 2;
                newStrip->stripLen = 0;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * newStrip->stripSize,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                while (revBuildStrip->stripLen > 2)
                {
                    newStrip->strip[newStrip->stripLen] = revBuildStrip->strip[revBuildStrip->stripLen - 1];
                    newStrip->stripLen++;
                    revBuildStrip->stripLen--;
                }
                memcpy(&newStrip->strip[newStrip->stripLen], buildStrip->strip,
                       sizeof(RwUInt32) * buildStrip->stripLen);
                newStrip->stripLen = newStrip->stripSize;
            }
            else
            {
                newStrip = (TriStripListEntry *)RwFreeListAlloc(RPMESHGLOBAL(triStripListEntryFreeList),
                                                                rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                newStrip->next = stripList->head;
                stripList->head = newStrip;
                newStrip->stripSize = buildStrip->stripLen;
                newStrip->stripLen = buildStrip->stripLen;
                newStrip->strip = (RwUInt16 *)RwMalloc(sizeof(RwUInt32) * buildStrip->stripLen,
                                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
                memcpy(newStrip->strip, buildStrip->strip, buildStrip->stripLen * sizeof(RwUInt32));
            }
        }
    }

    RwFree(revBuildStrip->strip);
    revBuildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), revBuildStrip);

    RwFree(buildStrip->strip);
    buildStrip->strip = NULL;
    RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), buildStrip);

    TriStripBinEntryArrayDestroy(numTris, &meshOpFreeLists, edgelist, binEntryArray);

    return TRUE;
}

/* Matches against rpworld.lib's bameshop.obj (the game's bytes) with TriStripStripTrisExhaustive's trials counted from
   startTrisUsed (see there; rwline2). Before: rw5a's TriStripMeshGenerate fixes (`>= 2`, lastMat set before numMats++,
   meshEl stepped before the RwFree) and rw26's and rwl's reading of the trial's score, which the original keeps
   uncancelled with startTrisUsed in a slot of its own. */
static RpMeshHeader *BuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data, RwBool maintainWinding)
{
    RpMeshHeader *result;
    RpBuildMeshTriangle **triPointers;
    RpMesh *meshEl;
    RwUInt32 i;
    RwUInt32 j;
    RwUInt32 numMats;
    RwUInt32 meshSize;
    RpBuildMeshTriangle **tempTriPtr;
    RpBuildMeshTriangle *triList;
    TriStripList stripList;
    TriStripListEntry *stripPtr;
    RwUInt16 numOutMeshes = 0;
    RxVertexIndex *stripMeshInds;
    RpMesh **outMeshes;
    RpMesh *outMeshInfo = NULL;
    RwUInt32 totalIndices;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                   rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    if (!triPointers)
    {
        return NULL;
    }

    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        triPointers[i] = &(buildMesh->meshTriangles[i]);
    }

    qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMats = 1;
    if (buildMesh->numTriangles >= 2)
    {
        RpMaterial *lastMat = triPointers[0]->material;

        for (i = 1; i < buildMesh->numTriangles; i++)
        {
            if (triPointers[i]->material != lastMat)
            {
                lastMat = triPointers[i]->material;
                numMats++;
            }
        }
    }

    outMeshes = (RpMesh **)RwMalloc(sizeof(RpMesh *) * numMats,
                                    rwMEMHINTDUR_FUNCTION | rwMEMHINTFLAG_RESIZABLE | rwID_MESHMODULE);
    outMeshInfo = (RpMesh *)RwMalloc(sizeof(RpMesh) * numMats, rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    numMats = 1;
    outMeshInfo[0].material = triPointers[0]->material;
    outMeshInfo[0].numIndices = 0;
    outMeshInfo[0].indices = NULL;
    if (buildMesh->numTriangles >= 2)
    {
        for (i = 0; i < buildMesh->numTriangles - 1; i++)
        {
            if (triPointers[i]->material != triPointers[i + 1]->material)
            {
                outMeshInfo[numMats].material = triPointers[i + 1]->material;
                outMeshInfo[numMats].numIndices = i + 1;
                outMeshInfo[numMats].indices = NULL;
                outMeshInfo[numMats - 1].numIndices = (i + 1) - outMeshInfo[numMats - 1].numIndices;
                numMats++;
            }
        }
    }
    outMeshInfo[numMats - 1].numIndices = buildMesh->numTriangles - outMeshInfo[numMats - 1].numIndices;

    RPMESHGLOBAL(triStripListEntryFreeList) =
        RwFreeListCreate(sizeof(TriStripListEntry), (buildMesh->numTriangles / 10) + 5, 4,
                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    tempTriPtr = triPointers;
    stripList.head = NULL;
    for (i = 0; i < numMats; i++)
    {
        triList = (RpBuildMeshTriangle *)RwMalloc(sizeof(RpBuildMeshTriangle) * outMeshInfo[i].numIndices,
                                                  rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        for (j = 0; j < outMeshInfo[i].numIndices; j++)
        {
            triList[j] = **tempTriPtr++;
        }

        TriStripStripTrisExhaustive(triList, outMeshInfo[i].numIndices, &stripList);
        TriStripJoin(&stripList, maintainWinding);

        stripPtr = stripList.head;
        while (stripPtr)
        {
            RwUInt32 bytes;

            bytes = sizeof(RpMesh) + (stripPtr->stripLen * sizeof(RxVertexIndex));
            meshEl = (RpMesh *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
            meshEl->material = outMeshInfo[i].material;
            meshEl->numIndices = stripPtr->stripLen;
            meshEl->indices = (RxVertexIndex *)(meshEl + 1);
            for (j = 0; j < meshEl->numIndices; j++)
            {
                meshEl->indices[j] = stripPtr->strip[j];
            }

            outMeshes[numOutMeshes] = meshEl;
            numOutMeshes++;
            stripPtr = stripPtr->next;
        }

        while (NULL != stripList.head)
        {
            stripPtr = stripList.head;
            stripList.head = stripPtr->next;
            RwFree(stripPtr->strip);
            stripPtr->strip = NULL;
            RwFreeListFree(RPMESHGLOBAL(triStripListEntryFreeList), stripPtr);
        }

        RwFree(triList);
    }

    RwFreeListDestroy(RPMESHGLOBAL(triStripListEntryFreeList));
    RPMESHGLOBAL(triStripListEntryFreeList) = NULL;

    meshSize = sizeof(RpMeshHeader);
    totalIndices = 0;
    for (i = 0; i < numOutMeshes; i++)
    {
        RwUInt32 indexSize;

        indexSize = sizeof(RxVertexIndex) * outMeshes[i]->numIndices;
        meshSize += sizeof(RpMesh) + indexSize;
        totalIndices += outMeshes[i]->numIndices;
    }

    result = _rpMeshHeaderCreate(meshSize);
    result->flags = rpMESHHEADERTRISTRIP;
    result->numMeshes = numOutMeshes;
    result->serialNum = RPMESHGLOBAL(nextSerialNum);
    result->firstMeshOffset = 0;
    result->totalIndicesInMesh = totalIndices;
    RPMESHGLOBAL(nextSerialNum)++;

    meshEl = (RpMesh *)(result + 1);
    stripMeshInds = (RxVertexIndex *)(meshEl + numOutMeshes);
    for (i = 0; i < numOutMeshes; i++)
    {
        meshEl->indices = stripMeshInds;
        meshEl->numIndices = outMeshes[i]->numIndices;
        meshEl->material = outMeshes[i]->material;
        meshSize = (sizeof(RxVertexIndex) * outMeshes[i]->numIndices);
        memcpy(stripMeshInds, outMeshes[i]->indices, meshSize);
        stripMeshInds += meshEl->numIndices;
        meshEl++;
        RwFree(outMeshes[i]);
        outMeshes[i] = NULL;
    }

    RwFree(triPointers);
    RwFree(outMeshes);
    RwFree(outMeshInfo);

    return result;
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, TRUE);
}

RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data)
{
    return BuildMeshGenerateExhaustiveTriStrip(buildMesh, data, FALSE);
}

RwUInt32 RpTriStripDefaultCost(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data)
{
    RwUInt32 cost;
    RpTriStripPolygon *polygon, *next, *next2, *next3;
    RwUInt32 beforeFan, afterFan;

    cost = TRISTRIPCOSTBASE;
    beforeFan = 1;
    afterFan = 0;

    polygon = startPolygon;
    polygon->testFrame = testFrame;
    next = RpTriStripPolygonFollowStrip(polygon, NULL);
    if (next)
    {
        next->testFrame = testFrame;
        next2 = RpTriStripPolygonFollowStrip(next, polygon);
        if (next2)
        {
            next2->testFrame = testFrame;
            next3 = RpTriStripPolygonFollowStrip(next2, next);
        }
        else
        {
            next3 = NULL;
        }
    }
    else
    {
        next2 = NULL;
        next3 = NULL;
    }

    while (next3)
    {
        next3->testFrame = testFrame;
        if (_rpTriStripPolygonSharedVertex4(polygon, next, next2, next3))
        {
            cost += TRISTRIPCOSTFAN;
            afterFan = 1;
        }
        else if (afterFan)
        {
            afterFan++;
        }
        else
        {
            beforeFan++;
        }

        polygon = next;
        next = next2;
        next2 = next3;
        next3 = RpTriStripPolygonFollowStrip(next2, next);
    }

    return cost + RwMin(afterFan, beforeFan);
}


/* Matches against rpworld.lib's bameshop.obj (the game's bytes). The pass is an endless loop: the list walk breaks out
   when _rpTriStripTunnelFind succeeds, `curr == end` after it picks the arm (the coefficient update, with the loop's
   exit test, laid out first; the complement in the else), and the complement's arm goes back to the walk's start.
   That is what the SDK object shows: a found tunnel re-tests the list end, the walk's own exit skips that test (VC6
   threads it), and the found arm jumps to the loop's top instead of through a do-while test. maxLength is stepped
   ahead of numTunnels' zero (the other order copies the stepped value into a second register). Edges' toggle is the
   if/else (rwinl's note below: the form that gives every function of the file the SDK object's inline verdicts).
   Android's tunnel loop is a later revision (its found branch inside the walk), as libGTASA's line numbers show.
   (rwinl, 2026-11-14) Exact VC6 inliner replay (#2450), with every function's size from the logging compiler: with
   Edges' if/else toggle (90) every function of the file gets the SDK object's calls; with libGTASA's toggle
   (`strip = !strip`, 66) the complement's Edges is called. */
RpTriStripMesh *RpTriStripMeshTunnel(RpTriStripMesh *mesh, void *data)
{
    RpTriStripTunnelData *tunnelData;
    _rpTriStripTunnel *tunnel;
    RwLLLink *curr, *end;
    _rpTriStripTunnelStack *stack;
    RwUInt32 numTunnels;
    RwReal coeff;
    RwReal minCoeff;

    tunnelData = (RpTriStripTunnelData *)data;
    if (tunnelData->lengthLimit)
    {
        tunnel = (_rpTriStripTunnel *)RwMalloc(sizeof(_rpTriStripTunnel) +
                                                   tunnelData->lengthLimit * sizeof(RpTriStripEdge *) +
                                                   (tunnelData->lengthLimit + 1) * sizeof(RpTriStripPolygon *),
                                               rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
        tunnel->edges = (RpTriStripEdge **)(tunnel + 1);
        tunnel->polygons = (RpTriStripPolygon **)(tunnel->edges + tunnelData->lengthLimit);
        tunnel->length = 0;
        tunnel->maxLength = 1;
        stack = (_rpTriStripTunnelStack *)RwMalloc(3 * tunnelData->lengthLimit * sizeof(_rpTriStripTunnelStack),
                                                   rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

        numTunnels = 0;
        coeff = 0.0f;
        minCoeff = (RwReal)pow(0.001f, tunnelData->quality);
        for (;;)
        {
            curr = rwLinkListGetFirstLLLink(&mesh->polygonEndList);
            end = rwLinkListGetTerminator(&mesh->polygonEndList);
            while (curr != end)
            {
                tunnel->polygons[0] = rwLLLinkGetData(curr, RpTriStripPolygon, inEndLink);
                if (_rpTriStripTunnelFind(tunnel, tunnelData, stack))
                {
                    break;
                }
                curr = rwLLLinkGetNext(curr);
            }

            if (curr == end)
            {
                coeff = coeff * 0.5f + (RwReal)numTunnels / (RwReal)mesh->numPolygons;
                tunnel->maxLength++;
                numTunnels = 0;
                if ((coeff < minCoeff) || tunnel->maxLength >= tunnelData->lengthLimit)
                {
                    break;
                }
            }
            else
            {
                _rpTriStripMeshComplementTunnel(mesh, tunnel);
                tunnel->length = 0;
                numTunnels++;
            }
        }

        RwFree(stack);
        RwFree(tunnel);
    }

    return mesh;
}

/* adjList initialised list by list, edge stepped to next before the test polygon is taken from it, and bestDir set
 * before bestLength: VC6 then gives the original's order and registers */
RpTriStripMesh *RpTriStripMeshQuick(RpTriStripMesh *mesh, void *data)
{
    RwLLLink *end, *curr;
    RwLinkList adjList[TRISTRIPNUMBINS];
    RwUInt32 i, j;
    RpTriStripPolygon *polygon;
    RwUInt32 bestLength, bestDir;
    RwUInt32 testFrame;

    rwLinkListInitialize(&adjList[0]);
    rwLinkListInitialize(&adjList[1]);
    rwLinkListInitialize(&adjList[2]);
    rwLinkListInitialize(&adjList[3]);

    curr = rwLinkListGetFirstLLLink(&mesh->polygonUsedList);
    end = rwLinkListGetTerminator(&mesh->polygonUsedList);
    while (curr != end)
    {
        RwUInt32 adj;
        RpTriStripEdge *edge;

        polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inUsedLink);
        adj = 0;
        for (i = 0; i < polygon->numEdges; i++)
        {
            edge = polygon->edges[i];

            if ((NULL != edge->poly1 && polygon != edge->poly1) || (NULL != edge->poly2 && polygon != edge->poly2))
            {
                adj++;
            }
        }

        rwLinkListAddLLLink(&adjList[adj], &polygon->inFreeLink);
        curr = rwLLLinkGetNext(curr);
    }

    testFrame = 0;

    i = 0;
    while (i < TRISTRIPNUMBINS)
    {
        curr = rwLinkListGetFirstLLLink(&adjList[i]);
        end = rwLinkListGetTerminator(&adjList[i]);

        if (curr != end)
        {
            RpTriStripEdge *edge, *next;
            RpTriStripPolygon *test;
            RxVertexIndex oldIndex;

            bestLength = 0;
            bestDir = 0;
            polygon = rwLLLinkGetData(curr, RpTriStripPolygon, inFreeLink);

            for (j = 0; j < 6; j++)
            {
                RwUInt32 length;

                length = 1;
                edge = polygon->edges[j % 3];
                test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
                if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
                {
                    oldIndex = j < 3 ? edge->vert1 : edge->vert2;
                    testFrame++;
                    if (!testFrame)
                    {
                        testFrame = 1;
                    }
                    polygon->testFrame = testFrame;

                    while (test != NULL && testFrame != test->testFrame)
                    {
                        test->testFrame = testFrame;
                        length++;

                        next = _rpTriStripEdgeFindNext(edge, test, oldIndex, testFrame);

                        if (next)
                        {
                            if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                            {
                                oldIndex = edge->vert1;
                            }
                            else
                            {
                                oldIndex = edge->vert2;
                            }

                            edge = next;
                            test = test == edge->poly1 ? edge->poly2 : edge->poly1;
                        }
                        else
                        {
                            test = NULL;
                        }
                    }
                }

                if (length > bestLength)
                {
                    bestDir = j;
                    bestLength = length;
                }
            }

            rwLinkListRemoveLLLink(&polygon->inFreeLink);
            rwLLLinkInitialize(&polygon->inFreeLink);

            edge = polygon->edges[bestDir % 3];
            test = polygon == edge->poly1 ? edge->poly2 : edge->poly1;
            if (test != NULL && rwLLLinkAttached(&test->inFreeLink))
            {
                oldIndex = bestDir < 3 ? edge->vert1 : edge->vert2;

                while (test != NULL && 0 != test->testFrame)
                {
                    edge->strip = TRUE;
                    test->testFrame = 0;

                    rwLinkListRemoveLLLink(&test->inFreeLink);
                    rwLLLinkInitialize(&test->inFreeLink);

                    next = _rpTriStripEdgeFindNext(edge, test, oldIndex, 0);

                    if (next)
                    {
                        if (edge->vert1 == next->vert1 || edge->vert1 == next->vert2)
                        {
                            oldIndex = edge->vert1;
                        }
                        else
                        {
                            oldIndex = edge->vert2;
                        }

                        edge = next;
                        rwLinkListRemoveLLLink(&test->inEndLink);
                        rwLLLinkInitialize(&test->inEndLink);
                        test = test == edge->poly1 ? edge->poly2 : edge->poly1;
                    }
                    else
                    {
                        test = NULL;
                    }
                }
            }

            {
                RpTriStripPolygon *prev, *curr, *next;

                curr = polygon;
                prev = NULL;
                next = RpTriStripPolygonFollowStrip(curr, prev);
                while (next)
                {
                    prev = curr;
                    curr = next;
                    next = RpTriStripPolygonFollowStrip(curr, prev);
                }

                while (curr)
                {
                    for (j = 0; j < 3; j++)
                    {
                        RpTriStripPolygon *temp;

                        temp = curr == curr->edges[j]->poly1 ? curr->edges[j]->poly2 : curr->edges[j]->poly1;
                        if (temp != NULL && rwLLLinkAttached(&temp->inFreeLink))
                        {
                            rwLinkListRemoveLLLink(&temp->inFreeLink);
                            rwLLLinkInitialize(&temp->inFreeLink);
                            rwLinkListAddLLLink(&adjList[_rpTriStripPolygonAdjCount(temp)], &temp->inFreeLink);
                        }
                    }

                    next = curr;
                    curr = prev;
                    prev = curr ? RpTriStripPolygonFollowStrip(curr, next) : NULL;
                }
            }

            i = 0;
        }
        else
        {
            i++;
        }
    }

    return mesh;
}

RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev)
{
    RwUInt32 i;
    RpTriStripPolygon *next = NULL;

    for (i = 0; i < curr->numEdges; i++)
    {
        if (curr->edges[i]->strip && prev != curr->edges[i]->poly1 && prev != curr->edges[i]->poly2)
        {
            next = curr == curr->edges[i]->poly1 ? curr->edges[i]->poly2 : curr->edges[i]->poly1;
            break;
        }
    }

    return next;
}

RpMeshHeader *RpBuildMeshGenerateTriStrip(RpBuildMesh *buildMesh, void *data)
{
    RpBuildMeshTriangle **triangles;
    RpTriStripMesh **meshes;
    RwUInt32 i;
    RwUInt32 numTriangles;
    RwUInt32 numMaterials;
    RwUInt32 materialNum;
    RwUInt32 materialStart;
    RpTriStripData *triStripData;
    RpMeshHeader *header;
    RpMesh *mesh;
    RxVertexIndex *indices;

    triStripData = (RpTriStripData *)data;

    /* PC's (not Android's): degenerate triangles are left out here */
    numTriangles = 0;
    triangles = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                 rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    for (i = 0; i < buildMesh->numTriangles; i++)
    {
        RpBuildMeshTriangle *triangle = &buildMesh->meshTriangles[i];

        if (triangle->vertIndex[0] != triangle->vertIndex[1] && triangle->vertIndex[1] != triangle->vertIndex[2] &&
            triangle->vertIndex[2] != triangle->vertIndex[0])
        {
            triangles[numTriangles++] = triangle;
        }
    }

    qsort(triangles, numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

    numMaterials = 1;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            numMaterials++;
        }
    }

    meshes = (RpTriStripMesh **)RwMalloc(sizeof(RpTriStripMesh *) * numMaterials,
                                         rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);

    materialNum = 0;
    materialStart = 0;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
            triStripData->stripCB(meshes[materialNum], triStripData->data);
            materialNum++;
            materialStart = i;
        }
    }
    meshes[materialNum] = _rpTriStripMeshCreate(&triangles[materialStart], i - materialStart);
    triStripData->stripCB(meshes[materialNum], triStripData->data);

    header = (RpMeshHeader *)RwMalloc(
        sizeof(RpMeshHeader) + numMaterials * sizeof(RpMesh) + numTriangles * 6 * sizeof(RxVertexIndex),
        rwMEMHINTDUR_EVENT | rwID_MESHMODULE);
    header->flags = rpMESHHEADERTRISTRIP;
    header->numMeshes = (RwUInt16)numMaterials;
    header->serialNum = 0;
    header->totalIndicesInMesh = 0;
    header->firstMeshOffset = 0;

    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    materialNum = 0;
    for (i = 1; i < numTriangles; i++)
    {
        if (triangles[i - 1]->material != triangles[i]->material)
        {
            mesh->indices = indices;
            mesh->material = triangles[i - 1]->material;
            _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
            indices += mesh->numIndices;
            header->totalIndicesInMesh += mesh->numIndices;
            mesh++;
            materialNum++;
        }
    }
    mesh->indices = indices;
    mesh->material = triangles[i - 1]->material;
    _rpTriStripMeshCreateOutput(meshes[materialNum], mesh, triStripData);
    indices += mesh->numIndices;
    header->totalIndicesInMesh += mesh->numIndices;

    header = (RpMeshHeader *)RwRealloc(header, (RwUInt8 *)indices - (RwUInt8 *)header,
                                       rwMEMHINTDUR_EVENT | rwID_MESHMODULE);

    mesh = (RpMesh *)(header + 1);
    indices = (RxVertexIndex *)(mesh + numMaterials);
    for (i = 0; i < numMaterials; i++)
    {
        mesh->indices = indices;
        indices += mesh->numIndices;
        mesh++;
    }

    for (i = 0; i < numMaterials; i++)
    {
        RwFree(meshes[i]);
    }
    RwFree(meshes);
    RwFree(triangles);

    return header;
}

RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data)
{
    if (callback)
    {
        MeshopStatic.meshTristripMethod = callback;
        MeshopStatic.data = data;
    }
    else
    {
        MeshopStatic.meshTristripMethod = RpBuildMeshGenerateDefaultTriStrip;
        MeshopStatic.data = NULL;
    }

    return TRUE;
}

RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data)
{
    if (callback)
    {
        *callback = MeshopStatic.meshTristripMethod;
    }
    if (data)
    {
        *data = MeshopStatic.data;
    }

    return TRUE;
}

/* The material count's test is `>= 2`, where Android has `> 1`: VC6 then keeps the original's two tests of
 * numTriangles (cmp 2 and the loop's first i < numTriangles), where `> 1` folds them into one */
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data)
{
    RpBuildMeshTriangle **triPointers;

    triPointers = (RpBuildMeshTriangle **)RwMalloc(sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles,
                                                   rwMEMHINTDUR_FUNCTION | rwID_MESHMODULE);
    if (triPointers)
    {
        RpMeshHeader *result;
        RwUInt32 i;
        RwUInt32 numMats;
        RwUInt32 meshSize;
        RpMesh *meshEl;
        RxVertexIndex *meshTriInds;

        for (i = 0; i < buildMesh->numTriangles; i++)
        {
            triPointers[i] = &buildMesh->meshTriangles[i];
        }

        qsort(triPointers, buildMesh->numTriangles, sizeof(RpBuildMeshTriangle *), SortPolygons);

        numMats = 1;
        if (buildMesh->numTriangles >= 2)
        {
            RpMaterial *lastMat = triPointers[0]->material;

            for (i = 1; i < buildMesh->numTriangles; i++)
            {
                if (triPointers[i]->material != lastMat)
                {
                    lastMat = triPointers[i]->material;
                    numMats++;
                }
            }
        }

        meshSize =
            sizeof(RpMeshHeader) + sizeof(RpMesh) * numMats + sizeof(RxVertexIndex) * buildMesh->numTriangles * 3;
        result = _rpMeshHeaderCreate(meshSize);
        if (!result)
        {
            RwFree(triPointers);
            RWERROR((E_RW_NOMEM, meshSize));
            return NULL;
        }

        result->flags = 0;
        result->numMeshes = 1;
        result->serialNum = RPMESHGLOBAL(nextSerialNum);
        result->firstMeshOffset = 0;

        result->totalIndicesInMesh = buildMesh->numTriangles * 3;
        RPMESHGLOBAL(nextSerialNum)++;

        meshEl = (RpMesh *)(result + 1);
        meshTriInds = (RxVertexIndex *)(meshEl + numMats);

        meshEl->numIndices = 0;
        meshEl->material = triPointers[0]->material;
        meshEl->indices = meshTriInds;

        i = 0;
        do
        {
            if (triPointers[i]->material != meshEl->material)
            {
                meshEl++;
                meshEl->numIndices = 0;
                meshEl->material = triPointers[i]->material;
                meshEl->indices = meshTriInds;

                result->numMeshes++;
            }

            *meshTriInds++ = triPointers[i]->vertIndex[0];
            *meshTriInds++ = triPointers[i]->vertIndex[1];
            *meshTriInds++ = triPointers[i]->vertIndex[2];

            meshEl->numIndices += 3;

            i++;
        } while (i < buildMesh->numTriangles);

        _rpMeshHeaderForAllMeshes(result, SortPolygonsInTriListMesh, NULL);

        RwFree(triPointers);

        return result;
    }

    RWERROR((E_RW_NOMEM, sizeof(RpBuildMeshTriangle *) * buildMesh->numTriangles));
    return NULL;
}

RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags)
{
    RpTriStripMeshCallBack func;
    void *data;

    if (mesh)
    {
        RpMeshHeader *newMesh;

        if (!mesh->numTriangles)
        {
            _rpBuildMeshDestroy(mesh);
            return &MeshopStatic.nullMeshHeader;
        }

        if (flags & rpMESHHEADERTRISTRIP)
        {
            func = MeshopStatic.meshTristripMethod;
            data = MeshopStatic.data;
        }
        else
        {
            func = _rpTriListMeshGenerate;
            data = NULL;
        }

        newMesh = func(mesh, data);
        if (newMesh)
        {
            _rpBuildMeshDestroy(mesh);
            return newMesh;
        }
    }

    return NULL;
}
