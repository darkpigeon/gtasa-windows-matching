#include <string.h>

#include <rwcore.h>
#include <rpworld.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/bageomet.c#1 $";

/* Reversed from this binary, with the RW36 SDK's headers for the types; names from the SDK's bageomet.obj */

/* a geometry's format: its texture coordinate sets' count, where rpGEOMETRYTEXCOORDSETS (rpworld.h) puts it */
#define rpGEOMETRYTEXCOORDSETSMASK 0xff0000  /* real name unknown */
#define rpGEOMETRYTEXCOORDSETSSHIFT 16  /* real name unknown */

/* triangles index their vertices with 16 bits, so a geometry has fewer vertices than this */
#define rpGEOMETRYMAXVERTICES 65536  /* real name unknown */

/* a triangle's matIndex when it has no material */
#define rpTRIANGLENOMATERIAL 0xFFFF  /* real name unknown */

/* the bounding sphere's radius is the farthest vertex's distance with this much to spare */
#define rpGEOMETRYBOUNDINGSPHERESCALE 1.001f  /* real name unknown */

/* Static in the SDK's object (sizeof(RpGeometry) is the original's 0x60): the file's .data (8d6284) */
static RwPluginRegistry geometryTKList = {sizeof(RpGeometry), sizeof(RpGeometry), 0, 0, NULL, NULL};

static RwModuleInfo geometryModule;

void *_rpGeometryOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.globalsOffset = offset;
    geometryModule.numInstances++;

    return instance;
}

void *_rpGeometryClose(void *instance, RwInt32 offset, RwInt32 size)
{
    geometryModule.numInstances--;

    return instance;
}

RwPluginRegEntry *_rpGeometryGetTKListFirstRegEntry(void)
{
    return geometryTKList.firstRegEntry;
}

RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix)
{
    RwInt32 i;

    geometry->lockedSinceLastInst |= rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS;

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *morphTarget = &geometry->morphTarget[i];
        RwV3d *verts = morphTarget->verts;
        RwV3d *normals = morphTarget->normals;

        RwV3dTransformPoints(verts, verts, geometry->numVertices, matrix);

        if (normals)
        {
            RwInt32 n;

            RwV3dTransformVectors(normals, normals, geometry->numVertices, matrix);

            for (n = geometry->numVertices; n; n--)
            {
                _rwV3dNormalize(normals, normals);
                normals++;
            }
        }

        RpMorphTargetCalcBoundingSphere(morphTarget, &morphTarget->boundingSphere);
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);

        return NULL;
    }

    return geometry;
}

RwUInt32 GeometryStreamGetSizeActual(const RpGeometry *geometry);

RpGeometry *RpGeometryCreateSpace(RwReal radius)
{
    RpGeometry *geometry;

    geometry = RpGeometryCreate(0, 0, 0);

    if (geometry)
    {
        RpMorphTarget *morphTarget = geometry->morphTarget;

        morphTarget->boundingSphere.center.x = 0.0f;
        morphTarget->boundingSphere.center.y = 0.0f;
        morphTarget->boundingSphere.center.z = 0.0f;
        morphTarget->boundingSphere.radius = radius;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);

        return NULL;
    }

    return geometry;
}

const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere)
{
    RwBBox bbox;
    RwSphere sphere;
    const RwV3d *verts;
    RwInt32 numVerts;
    RwReal maxRadSq = 0.0f;

    numVerts = morphTarget->parentGeom->numVertices;
    RwBBoxCalculate(&bbox, morphTarget->verts, numVerts);
    verts = morphTarget->verts;

    RwV3dAdd(&sphere.center, &bbox.inf, &bbox.sup);
    RwV3dScale(&sphere.center, &sphere.center, 0.5f);

    for (; numVerts; numVerts--)
    {
        RwV3d delta;
        RwReal radSq;

        RwV3dSub(&delta, verts, &sphere.center);
        radSq = RwV3dDotProduct(&delta, &delta);

        if (radSq > maxRadSq)
        {
            maxRadSq = radSq;
        }

        verts++;
    }

    if (maxRadSq > 0.0f)
    {
        rwSqrt(&maxRadSq, maxRadSq);
    }

    sphere.radius = maxRadSq * rpGEOMETRYBOUNDINGSPHERESCALE;
    *boundingSphere = sphere;

    return morphTarget;
}

RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount)
{
    RwInt32 i;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;

    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
    {
        mtsize = sizeof(RpMorphTarget);
    }
    else
    {
        mtsize = sizeof(RpMorphTarget) + sizeof(RwV3d) * geometry->numVertices;
        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
        {
            mtsize += sizeof(RwV3d) * geometry->numVertices;
        }
    }

    bytes = mtsize * (geometry->numMorphTargets + mtcount);

    if (geometry->morphTarget)
    {
        RwUInt8 *src, *dst;
        RwInt32 len;

        morphTarget = (RpMorphTarget *)RwRealloc(geometry->morphTarget, bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }

        src = (RwUInt8 *)morphTarget + (mtsize * geometry->numMorphTargets) - 1;
        dst = src + (sizeof(RpMorphTarget) * mtcount);
        len = (mtsize - sizeof(RpMorphTarget)) * geometry->numMorphTargets;

        while (len--)
        {
            *dst-- = *src--;
        }
    }
    else
    {
        morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!morphTarget)
        {
            RWERROR((E_RW_NOMEM, bytes));
            return -1;
        }
    }

    geometry->numMorphTargets += mtcount;
    geometry->morphTarget = morphTarget;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE) && geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    for (i = geometry->numMorphTargets - mtcount; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->boundingSphere.center.x = (RwReal)(0);
        aMorph->boundingSphere.center.y = (RwReal)(0);
        aMorph->boundingSphere.center.z = (RwReal)(0);
        aMorph->boundingSphere.radius = (RwReal)(0);
        aMorph->parentGeom = geometry;
    }

    return geometry->numMorphTargets - mtcount;
}

RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry)
{
    return RpGeometryAddMorphTargets(geometry, 1);
}

RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex)
{
    RwInt32 i, numMorphs;
    RwUInt32 mtsize, bytes;
    RpMorphTarget *morphTarget;
    RwV3d *vertexData;
    RwUInt8 *srcData, *dstData;

    mtsize = sizeof(RpMorphTarget) + (sizeof(RwV3d) * geometry->numVertices);
    if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
    {
        mtsize += sizeof(RwV3d) * geometry->numVertices;
    }

    bytes = mtsize * (geometry->numMorphTargets - 1);

    morphTarget = (RpMorphTarget *)RwMalloc(bytes, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
    if (!morphTarget)
    {
        RWERROR((E_RW_NOMEM, bytes));
        return NULL;
    }

    numMorphs = 0;
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            morphTarget[numMorphs] = geometry->morphTarget[i];
            numMorphs++;
        }
    }

    srcData = (RwUInt8 *)geometry->morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets);
    dstData = (RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * numMorphs);
    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        if (i != morphTargetIndex)
        {
            memcpy(dstData, srcData, mtsize - sizeof(RpMorphTarget));
            dstData += mtsize - sizeof(RpMorphTarget);
        }
        srcData += mtsize - sizeof(RpMorphTarget);
    }

    RwFree(geometry->morphTarget);
    geometry->morphTarget = morphTarget;
    geometry->numMorphTargets--;

    vertexData = (RwV3d *)((RwUInt8 *)morphTarget + (sizeof(RpMorphTarget) * geometry->numMorphTargets));

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        RpMorphTarget *aMorph = &geometry->morphTarget[i];

        aMorph->verts = NULL;
        aMorph->normals = NULL;

        if (geometry->numVertices)
        {
            aMorph->verts = vertexData;
            vertexData += geometry->numVertices;

            if (RpGeometryGetFlags(geometry) & rpGEOMETRYNORMALS)
            {
                aMorph->normals = vertexData;
                vertexData += geometry->numVertices;
            }
        }
    }

    return geometry;
}

const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 vert1,
                                                     RwUInt16 vert2, RwUInt16 vert3)
{
    triangle->vertIndex[0] = vert1;
    triangle->vertIndex[1] = vert2;
    triangle->vertIndex[2] = vert3;

    return geometry;
}

RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material)
{
    if (material)
    {
        RwInt32 index;

        index = _rpMaterialListFindMaterialIndex(&geometry->matList, material);
        if (index < 0)
        {
            index = _rpMaterialListAppendMaterial(&geometry->matList, material);
            if (index < 0)
            {
                return NULL;
            }
        }

        triangle->matIndex = (RwUInt16)index;
    }
    else
    {
        triangle->matIndex = rpTRIANGLENOMATERIAL;
    }

    return geometry;
}

const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle, RwUInt16 *vert1,
                                                     RwUInt16 *vert2, RwUInt16 *vert3)
{
    if (vert1)
    {
        *vert1 = triangle->vertIndex[0];
    }

    if (vert2)
    {
        *vert2 = triangle->vertIndex[1];
    }

    if (vert3)
    {
        *vert3 = triangle->vertIndex[2];
    }

    return geometry;
}

RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle)
{
    if (triangle->matIndex == rpTRIANGLENOMATERIAL)
    {
        return NULL;
    }

    return geometry->matList.materials[triangle->matIndex];
}

RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials;
    RwInt32 i;

    numMaterials = geometry->matList.numMaterials;

    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = geometry->matList.materials[i];

        if (!fpCallBack(material, pData))
        {
            break;
        }
    }

    return geometry;
}

RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode)
{
    geometry->lockedSinceLastInst |= lockMode;

#ifdef PLATFORM_PSP
    /* a packed geometry (no triangles: its meshes are all it has) keeps them; RpGeometryUnlock would build none */
    if ((lockMode & rpGEOMETRYLOCKPOLYGONS) && geometry->numTriangles)
#else
    if (lockMode & rpGEOMETRYLOCKPOLYGONS)
#endif
    {
        if (geometry->mesh)
        {
            _rpMeshDestroy(geometry->mesh);
            geometry->mesh = NULL;
        }
    }

    return geometry;
}

/* Not Android's: PC's _rpBuildMeshAddTriangle also takes each triangle's index among the geometry's distinct textures,
 * rasters and pipelines, which this counts in three lists as big as its material list, as RpWorldUnlock does.
 * The nested `if (buildMesh)` and `if (newMesh)` with one `return NULL` at the end give the original's layout. Under
 * VC6 two forms decide the registers and the frame: each new entry is stored at the search's index
 * (`textures[textureIndex] = texture; numTextures++;`, where `textures[numTextures++]` keeps the count in a register
 * and grows the frame), and the raster's NULL is the loop body's first declaration (the original's `xor ebp, ebp`
 * ahead of the material lookup; declared after the texture, VC6 keeps it in eax). */
RpGeometry *RpGeometryUnlock(RpGeometry *geometry)
{
    RwUInt16 numTextures = 0;
    RwUInt16 numRasters = 0;
    RwUInt16 numPipelines = 0;

    if (!geometry->mesh)
    {
        RpBuildMesh *buildMesh;
        RpMeshHeader *newMesh;

        buildMesh = _rpBuildMeshCreate(geometry->numTriangles);
        if (buildMesh)
        {
        if (geometry->matList.numMaterials > 0)
        {
            RwInt32 size = geometry->matList.numMaterials * sizeof(void *);
            RwTexture **textures = (RwTexture **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_TEXTURE);
            RwRaster **rasters = (RwRaster **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_GEOMETRYMODULE);
            RxPipeline **pipelines = (RxPipeline **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_GEOMETRYMODULE);
            RwInt32 i;

            for (i = 0; i < geometry->numTriangles; i++)
            {
                RwRaster *raster = NULL;
                RpTriangle *triangle = &geometry->triangles[i];
                RpMaterial *material = _rpMaterialListGetMaterial(&geometry->matList, triangle->matIndex);
                RwTexture *texture = material->texture;
                RxPipeline *pipeline;
                RwUInt16 textureIndex, rasterIndex, pipelineIndex;

                for (textureIndex = 0; textureIndex < numTextures; textureIndex++)
                {
                    if (textures[textureIndex] == texture)
                    {
                        break;
                    }
                }
                if (textureIndex == numTextures)
                {
                    textures[textureIndex] = texture;
                    numTextures++;
                }

                if (texture)
                {
                    raster = texture->raster;
                }

                for (rasterIndex = 0; rasterIndex < numRasters; rasterIndex++)
                {
                    if (rasters[rasterIndex] == raster)
                    {
                        break;
                    }
                }
                if (rasterIndex == numRasters)
                {
                    rasters[rasterIndex] = raster;
                    numRasters++;
                }

                pipeline = material->pipeline;

                for (pipelineIndex = 0; pipelineIndex < numPipelines; pipelineIndex++)
                {
                    if (pipelines[pipelineIndex] == pipeline)
                    {
                        break;
                    }
                }
                if (pipelineIndex == numPipelines)
                {
                    pipelines[pipelineIndex] = pipeline;
                    numPipelines++;
                }

                _rpBuildMeshAddTriangle(buildMesh, material, triangle->vertIndex[0], triangle->vertIndex[1],
                                        triangle->vertIndex[2], triangle->matIndex, textureIndex, rasterIndex,
                                        pipelineIndex);
            }

            RwFree(textures);
            RwFree(rasters);
            RwFree(pipelines);
        }

        /* a call in each arm: the original branches to one of two pushes of the flag (push 1 / jmp / push edi), which a
           ?: makes branchless (2026-11-11-1720) */
        if (RpGeometryGetFlags(geometry) & rpGEOMETRYTRISTRIP)
        {
            newMesh = _rpMeshOptimise(buildMesh, rpMESHHEADERTRISTRIP);
        }
        else
        {
            newMesh = _rpMeshOptimise(buildMesh, 0);
        }
        if (newMesh)
        {
            geometry->mesh = newMesh;

            return geometry;
        }

        _rpBuildMeshDestroy(buildMesh);
        }

        return NULL;
    }

    return geometry;
}

const RpGeometry *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack fpCallBack, void *pData)
{
    if (geometry->mesh)
    {
        if (_rpMeshHeaderForAllMeshes(geometry->mesh, fpCallBack, pData))
        {
            return geometry;
        }
    }

    return NULL;
}

/* (rwtag, 2026-11-15) MATCHES (0 against rpworld.lib's bageomet.obj) with the two volatile reads tagged FAKEMATCH #2666:
   the tests read numVerts through a volatile copy, which ends its register range there (the SDK object's split). */
/* (rwworld, 2026-11-15) VC6 colour log (#2535's kit): numVerts' range over the tests and the sizes (pass 2, prio -14:
   +4 and +2 for the two tests, -26 live through b2-b12, +4 and +6 for the two size uses) is coloured in edx, the only
   register free across it. The SDK object instead splits it (eax for the tests, memory for the sizes), which happens
   when no register is free, so in the original a range live in the texture-set blocks took edx first: its
   `mov edx, 1; cmp edx, ebp` is the constant 1. Here that constant's piece over those blocks (b4-b10) is dropped at
   weight <= 0, as each of its uses there is against numTexCoordSets in ebp (cost 0); it would need a use of 1 against
   a memory operand in those blocks to get a positive weight and take edx ahead of numVerts. No statement found. */
/* (rwline2, 2026-11-14) libGTASA's RpGeometryCreate is another revision: its flags keep format's bits 8-11 (it masks
   with 0x0f000f7b where PC's rpGEOMETRYFLAGSMASK is 0xff). Its one early test (`if ((numVerts < 0) || ...)`, '||' at
   column 24) with the vertex-count RWERROR nested in it, in five spellings of the bounds, gives 38 to 45 here; the
   flags' texture bits in six spellings give 36 to 55. */
/* (rwline, 2026-11-14) libGTASA's line table, columns reproduced with Android's clang (r15c): the native test is
   `!(rpGEOMETRYNATIVE & format)` (column 28), the texture coordinate size `sizeof(RwTexCoords) * numVerts *
   numTexCoordSets` (column 53), numTexCoordSets comes from one macro (every row at column 23) and Android returns early
   from one `(numVerts < 0) || ... || (numTriangles < 0)` test. Under VC6 the two operand orders change nothing (36) and
   the early return is worse (43). */
/* (sdkreg, 2026-11-13) Against rpworld.lib's bageomet.obj: 2 instructions with registers masked, and its FPO record
   gives 543 bytes against our 539 (the original's extra reload of numVerts), with the same frame and registers. What
   holds edx in the original is the texture-set test's constant 1 (`mov edx, 1; cmp edx, ebp`, ours ecx), so in the
   original that constant's range seems to take edx ahead of numVerts' later one. */
/* (free2, 2026-11-13) VC6 allocator log: numVerts' later range (id 28) has prio -14 and still takes edx, the only
   register free across it; the original leaves it in memory, so something held edx there. Android's
   `if (numVerts < 0 || numVerts >= 65536 || numTriangles < 0) { if (numVerts >= 65536) RWERROR; return NULL; }`
   gives the same registers and keeps the second test (VC6 doesn't thread it): 18 instructions. */
/* (rw8) numTexCoordSets or the flags' texture bits set with if/else statements (28, 36), gsize's first assignment
   sunk to just before the sizes (19), flags taken from format where used (38), the texture coordinate product's
   order or brackets (18, same) */
/* Draft, 18 instructions off under VC6 (rw3a): with the three tests nested and the RWERROR in the vertex count's else,
 * the body and its failure returns lay out as the original's (the shared return NULL after the RWERROR at the end,
 * which the malloc failures reach too). Left: the original reads numVerts into eax for the tests and from its slot
 * afterwards, where VC6 keeps it in edx into the size computation, which moves that computation's registers and the
 * flags' `mov edx, 1` (VC6: ecx). Android's flags expression (from format), gsize initialised where declared and
 * `<= 65535` are worse. (cl 13 needed format copied to a local, as RpGeometryStreamRead's stream is; VC6 gives the
 * same code without the copy.) */
/* (rwsweep, 2026-11-15) COLOURING, not rotation or scheduling: 36 lines off rpworld.lib's bageomet.obj, 2 with
   registers masked. The first difference is the entry load of numVerts, eax in the SDK object and edx here, and
   every later swap follows it; the differing registers are callee-saved or coloured ranges (rwworld's log). The masked 2 are
   the SDK object's `mov reg, [esp+1ch]; imul reg, reg` where ours has `imul reg, [esp+1ch]`. Requirement: the
   constant 1's range must be coloured (weight > 0, taking edx as the SDK's `mov edx, 1` shows), so numVerts' later
   range is left eax; here the 1's piece is dropped to memory at weight <= 0. No backed form found for the extra use
   of 1 */
/* (rwcol2, 2026-11-15) The model's numbers. The 1's piece over the flags' tests is range 24 (prio 0, weight -3, free
   ecx edx; changing the tests' 1 to 3 removes it). A use of 1 against memory there adds 1 to its weight (a probe
   store of 1 to a global after the flags gave prio 5, weight -2), so it needs four such uses (+4) to be coloured, and
   ecx must be gone as well: with ecx free it would still pick ecx, as numVerts' range (28, prio -14, weight 6) has
   edx as its only free register and adds 100 x 6 to edx's score. The SDK object's `mov edx, 1` can then also be a
   round-robin scratch pick (its later scratch loads run edx, eax, ecx, edx, eax), which only needs numVerts' range
   28 left without a register: weight <= 0 (6 now: 2 for each of its four uses less 2), or edx taken by a range
   coloured ahead of it that overlaps b0-b15. The function's code is the SDK object's everywhere else, so no statement
   with code of its own fits; none found */
/* (rwnat, 2026-11-15) What the two volatile reads (#2666) did, from the spill hook (#2677's rule). Plain, the
   piece of numVerts over the tests and the sizes (4 uses less the entry load: weight 6, prio -14, free: edx) and
   numTriangles' piece over its test and size (weight 2, prio -26, free: edx) are both coloured edx, so the constant
   1 of `numTexCoordSets > 1` (`mov edx, 1; cmp edx, ebp` in the SDK object; weight 2, prio -25) is dropped. With the
   volatile copy the tests use a range of their own (eax), numVerts' remaining piece has weight 0 and is deferred, and
   the 1 takes edx; the volatile size read leaves numTriangles' test a memory operand. So both reads stand for ONE
   requirement: the 1's range coloured edx ahead of those two pieces (prio above -14), after which Rule 4 drops both.
   Unchanged (36 lines, or 12 with only numTriangles plain): a non-volatile copy of numVerts for the tests or the sizes
   (any type, any place: VC6 folds it), Android's flags expression (58), `if (numTexCoordSets)`, `format &
   rpGEOMETRYPRELIT` (41), the textured tests in the other order (55), gsize set after the flags, the triangles' size
   with its operands swapped. No SDK macro adds a register-only use of 1 there */
/* (lev, 2026-11-21) Re-measured on main 2abe17a76: the plain reads give the SDK object's bytes, so both volatile reads
   are gone (whole-file try-func, each alone and both). What moved the colouring since rwnat isn't traced; the later
   changes to this file and its headers (#3394's TKList globals, #3325's enums) are where to look */
RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format)
{
    RpGeometry *geometry;
    RwUInt8 *goffset;
    RwUInt32 gsize;
    RwUInt32 numTexCoordSets;
    RwInt32 flags;

    if (numVerts >= 0)
    {
        if (numVerts < rpGEOMETRYMAXVERTICES)
        {
            if (numTriangles >= 0)
            {
                gsize = geometryTKList.sizeOfStruct;
                flags = format & rpGEOMETRYFLAGSMASK;

                /* the number of sets from the format's bits 16 to 23, or from the flags of older streams */
                numTexCoordSets =
                    (format & rpGEOMETRYTEXCOORDSETSMASK)
                        ? ((format & rpGEOMETRYTEXCOORDSETSMASK) >> rpGEOMETRYTEXCOORDSETSSHIFT)
                        : ((format & rpGEOMETRYTEXTURED2) ? 2 : ((format & rpGEOMETRYTEXTURED) ? 1 : 0));

                flags = (flags & ~(rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) |
                        ((numTexCoordSets == 1) ? rpGEOMETRYTEXTURED : ((numTexCoordSets > 1) ? rpGEOMETRYTEXTURED2 : 0));

                if (!(format & rpGEOMETRYNATIVE))
                {
                    if (flags & rpGEOMETRYPRELIT)
                    {
                        gsize += numVerts * sizeof(RwRGBA);
                    }

                    if (numTexCoordSets > 0)
                    {
                        gsize += numVerts * numTexCoordSets * sizeof(RwTexCoords);
                    }

                    gsize += numTriangles * sizeof(RpTriangle);
                }

                geometry = (RpGeometry *)RwMalloc(gsize, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
                if (!geometry)
                {
                    return NULL;
                }

                if (!_rpMaterialListInitialize(&geometry->matList))
                {
                    return NULL;
                }

                geometry->morphTarget = NULL;
                geometry->numMorphTargets = 0;

                rwObjectInitialize(geometry, rpGEOMETRY, 0);
                geometry->repEntry = NULL;
                geometry->lockedSinceLastInst = 0;
                geometry->refCount = 1;

                geometry->mesh = NULL;
                geometry->numTexCoordSets = numTexCoordSets;
                memset(geometry->texCoords, 0, sizeof(geometry->texCoords));
                geometry->preLitLum = NULL;
                geometry->triangles = NULL;
                geometry->numTriangles = numTriangles;
                RpGeometrySetFlags(geometry, flags | (format & rpGEOMETRYNATIVEFLAGSMASK));
                geometry->numVertices = numVerts;

                if (!(format & rpGEOMETRYNATIVE))
                {
                    goffset = (RwUInt8 *)geometry + geometryTKList.sizeOfStruct;

                    if ((flags & rpGEOMETRYPRELIT) && numVerts)
                    {
                        geometry->preLitLum = (RwRGBA *)goffset;
                        goffset += numVerts * sizeof(RwRGBA);
                    }

                    if ((numTexCoordSets > 0) && numVerts)
                    {
                        RwUInt32 i;

                        for (i = 0; i < numTexCoordSets; i++)
                        {
                            geometry->texCoords[i] = (RwTexCoords *)goffset;
                            goffset += numVerts * sizeof(RwTexCoords);
                        }
                    }

                    if (numTriangles)
                    {
                        RwInt32 i;

                        geometry->triangles = (RpTriangle *)goffset;

                        for (i = 0; i < numTriangles; i++)
                        {
                            geometry->triangles[i].matIndex = rpTRIANGLENOMATERIAL;
                        }
                    }
                }

                if (RpGeometryAddMorphTarget(geometry) < 0)
                {
                    _rpMaterialListDeinitialize(&geometry->matList);
                    RwFree(geometry);
                    return NULL;
                }

                _rwPluginRegistryInitObject(&geometryTKList, geometry);

                return geometry;
            }
        }
        else
        {
            RWERROR((E_RP_WORLD_TOOMANYVERTICES));
        }
    }

    return NULL;
}

RpGeometry *_rpGeometryAddRef(RpGeometry *geometry)
{
    geometry->refCount++;

    return geometry;
}

/* Static, as in the SDK's object, which inlines it into RpGeometryDestroy and calls it from RpGeometryStreamRead's
   last three failures, which is why it has a copy (#756) */
static RwBool GeometryAnnihilate(RpGeometry *geometry)
{
    geometry->refCount++;
    RpGeometryLock(geometry, rpGEOMETRYLOCKALL);

    _rwPluginRegistryDeInitObject(&geometryTKList, geometry);

    if (geometry->morphTarget)
    {
        RwFree(geometry->morphTarget);
        geometry->morphTarget = NULL;
    }

    _rpMaterialListDeinitialize(&geometry->matList);
    geometry->refCount--;

    RwFree(geometry);

    return TRUE;
}

RwBool RpGeometryDestroy(RpGeometry *geometry)
{
    if (geometry->refCount - 1 <= 0)
    {
        if (geometry->repEntry)
        {
            RwResourcesFreeResEntry(geometry->repEntry);
        }

        geometry->refCount--;
        GeometryAnnihilate(geometry);
    }
    else
    {
        geometry->refCount--;
    }

    return TRUE;
}

RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                                 RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&geometryTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                       RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&geometryTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&geometryTKList, pluginID, alwaysCB);
}

RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&geometryTKList, pluginID);
}

RwBool RpGeometryValidatePlugins(const RpGeometry *geometry)
{
    return TRUE;
}

RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry)
{
    RwUInt32 size;

    size = GeometryStreamGetSizeActual(geometry) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&geometry->matList) + rwCHUNKHEADERSIZE;
    size += _rwPluginRegistryGetSize(&geometryTKList, geometry) + rwCHUNKHEADERSIZE;

    return size;
}

/* Static in the SDK's object, but on the stack, so it's left external. Android's text with the flags in a local: VC6
   inlines the old draft's smaller body, and Android's own text, into RpGeometryStreamGetSize, where the original calls it */
RwUInt32 GeometryStreamGetSizeActual(const RpGeometry *geometry)
{
    RwInt32 size;
    RwUInt32 flags;
    RwInt32 i;

    size = sizeof(_rpGeometry);
    flags = RpGeometryGetFlags(geometry);

    if (!(flags & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (flags & rpGEOMETRYPRELIT)
            {
                size += geometry->numVertices * sizeof(RwRGBA);
            }

            size += sizeof(RwTexCoords) * geometry->numVertices * geometry->numTexCoordSets;
            size += geometry->numTriangles * sizeof(RpTriangle);
        }

        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];

            size += sizeof(RwSphere) + sizeof(RwBool) * 2;

            if (morphTarget->verts)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }

            if (morphTarget->normals)
            {
                size += geometry->numVertices * sizeof(RwV3d);
            }
        }
    }
    else
    {
        size += sizeof(RwSphere) + sizeof(RwBool) * 2;
    }

    return size;
}

/* GeometryAnnihilate's result isn't used: this function's own code is the same with it returned or kept in a local,
   but its size for VC6's inliner isn't (73 like this, 70 returned from the arm, 80 through a local), and
   RpGeometryStreamRead expands it twelve times off one budget (docs/decompiling.md#vc6s-inliner). At 73 the ninth
   copy still has room for GeometryAnnihilate and the last three don't, as in the original */
/* Static in the SDK's object: how a triangle and a morph target are streamed */
typedef struct _rpTriangle _rpTriangle;
struct _rpTriangle
{
    RwUInt32 vertex01;
    RwUInt32 vertex2Mat;
};

typedef struct _rpMorphTarget _rpMorphTarget;
struct _rpMorphTarget
{
    RwSphere boundingSphere;
    RwBool pointsPresent;
    RwBool normalsPresent;
};

/* Under VC6 each failure gets its own pops-and-ret as in the original. The native test of the morph target loop comes
   first, as the original lays it out (Android tests !rpGEOMETRYNATIVE, which puts the zeros second) */
const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream)
{
    _rpGeometry geom;
    RwInt32 i;
    RwInt32 flags;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRY, RpGeometryStreamGetSize(geometry)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, GeometryStreamGetSizeActual(geometry)))
    {
        return NULL;
    }

    flags = RpGeometryGetFlags(geometry);
    geom.format = flags | rpGEOMETRYTEXCOORDSETS(geometry->numTexCoordSets);
    geom.numTriangles = geometry->numTriangles;
    geom.numVertices = geometry->numVertices;
    geom.numMorphTargets = geometry->numMorphTargets;

    RwMemLittleEndian32(&geom, sizeof(geom));
    if (!RwStreamWrite(stream, &geom, sizeof(geom)))
    {
        return NULL;
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (RpGeometryGetFlags(geometry) & rpGEOMETRYPRELIT)
            {
                if (!RwStreamWrite(stream, geometry->preLitLum, sizeof(RwRGBA) * geometry->numVertices))
                {
                    return NULL;
                }
            }

            if (geometry->numTexCoordSets > 0)
            {
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (const RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                _rpTriangle tri;
                RwInt32 numTris = geometry->numTriangles;
                RpTriangle *srceTri = geometry->triangles;

                /* streamed as two 32-bit words, vertices 0 and 1, then vertex 2 and the material */
                while (numTris--)
                {
                    tri.vertex01 = ((RwUInt32)srceTri->vertIndex[0] << 16) | (RwUInt32)srceTri->vertIndex[1];
                    tri.vertex2Mat = ((RwUInt32)srceTri->vertIndex[2] << 16) | (RwUInt16)srceTri->matIndex;
                    srceTri++;

                    RwMemLittleEndian32(&tri, sizeof(tri));
                    if (!RwStreamWrite(stream, &tri, sizeof(tri)))
                    {
                        return NULL;
                    }
                }
            }
        }
    }

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        _rpMorphTarget kf;

        kf.boundingSphere = geometry->morphTarget[i].boundingSphere;

        if (RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE)
        {
            kf.pointsPresent = FALSE;
            kf.normalsPresent = FALSE;
        }
        else
        {
            kf.pointsPresent = geometry->morphTarget[i].verts ? TRUE : FALSE;
            kf.normalsPresent = geometry->morphTarget[i].normals ? TRUE : FALSE;
        }

        RwMemRealToFloat32(&kf.boundingSphere, sizeof(kf.boundingSphere));
        RwMemLittleEndian32(&kf, sizeof(kf));
        if (!RwStreamWrite(stream, &kf, sizeof(kf)))
        {
            return NULL;
        }

        if (kf.pointsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].verts,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }

        if (kf.normalsPresent)
        {
            if (!RwStreamWriteReal(stream, (const RwReal *)geometry->morphTarget[i].normals,
                                   sizeof(RwV3d) * geometry->numVertices))
            {
                return NULL;
            }
        }
    }

    if (!_rpMaterialListStreamWrite(&geometry->matList, stream))
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&geometryTKList, stream, geometry))
    {
        return NULL;
    }

    return geometry;
}

/* bamateri.c's */
#include "bamateri.h"

/* Accepted as the original's: RW, libGTASA's RenderWare build isn't PC's SDK objects
   (maintainer, 2026-11-20, #3296; was FAKEMATCH #3467).
   Stream is copied to a local, which libGTASA's DWARF doesn't have (it lists the parameter stream
   and no copy): the original keeps version in stream's argument slot, and without the copy the function is 0x554 bytes against 0x540. Each
   failure's RpGeometryDestroy is expanded, and GeometryAnnihilate inside it at the first nine and called at the last
   three (the _rpMaterialListStreamRead, plugin and RpGeometryUnlock failures): VC6 looks at each copy's own calls with
   the budget left divided by the calls still to come, and what's left runs out there */
#ifdef PLATFORM_PSP
/* The PSP converter's packed geometry (port/psp/tools/pspconv/dffconv.h): the format's bit 0x40000000, no
   triangles, then u32 saved, the prelight colours, each texture coordinate set and each morph target's positions and
   normals in 16-bit fixed point (or floats, by a u32 mode before each). Read back into the floats RenderWare keeps:
   the packed values are read into the top part of their array and spread out from its start (each value's slot is
   written only after every packed value at or below it was read). The renderer packs them the same way again
   (rwpsp_pipes.cpp's compact vertices), which gives the converter's values back. */
#define rpPSPGEOMETRYPACKED 0x40000000

/* what the packing took off the models read (their struct and meshes): the streaming counts a model's memory by its
   file's size and adds this back (streaming.cpp, PspGeometrySaved) */
RwUInt32 rwPspPackedSavedBytes;

static RwBool PspReadPadding(RwStream *stream, RwUInt32 bytes)
{
    RwUInt8 pad[4];
    bytes = (4 - (bytes & 3)) & 3;
    return !bytes || RwStreamRead(stream, pad, bytes) == bytes;
}

static RwBool PspReadTexCoords(RwStream *stream, RwTexCoords *tc, RwInt32 numVerts)
{
    RwUInt32 mode;
    RwReal range[4]; /* u offset, v offset, u range, v range */
    RwUInt8 *packed;
    RwInt32 i;

    if (RwStreamRead(stream, &mode, 4) != 4)
        return FALSE;
    if (!mode)
        return RwStreamReadReal(stream, (RwReal *)tc, sizeof(RwTexCoords) * numVerts) != NULL;
    if (!RwStreamReadReal(stream, range, sizeof(range)))
        return FALSE;
    packed = (RwUInt8 *)tc + 4 * numVerts;
    if (RwStreamRead(stream, packed, 4 * numVerts) != (RwUInt32)(4 * numVerts))
        return FALSE;
    for (i = 0; i < numVerts; i++)
    {
        RwUInt16 q[2];
        memcpy(q, packed + 4 * i, 4);
        tc[i].u = range[0] + (RwReal)q[0] * (range[2] / 32767.0f);
        tc[i].v = range[1] + (RwReal)q[1] * (range[3] / 32767.0f);
    }
    return TRUE;
}

static RwBool PspReadPositions(RwStream *stream, RwV3d *v, RwInt32 numVerts)
{
    RwUInt32 mode;
    RwReal box[4]; /* centre x, y, z, step */
    RwUInt8 *packed;
    RwInt32 i;

    if (RwStreamRead(stream, &mode, 4) != 4)
        return FALSE;
    if (!mode)
        return RwStreamReadReal(stream, (RwReal *)v, sizeof(RwV3d) * numVerts) != NULL;
    if (!RwStreamReadReal(stream, box, sizeof(box)))
        return FALSE;
    packed = (RwUInt8 *)v + 6 * numVerts;
    if (RwStreamRead(stream, packed, 6 * numVerts) != (RwUInt32)(6 * numVerts) ||
        !PspReadPadding(stream, 6 * numVerts))
        return FALSE;
    for (i = 0; i < numVerts; i++)
    {
        RwInt16 q[3];
        memcpy(q, packed + 6 * i, 6);
        v[i].x = box[0] + (RwReal)q[0] * box[3];
        v[i].y = box[1] + (RwReal)q[1] * box[3];
        v[i].z = box[2] + (RwReal)q[2] * box[3];
    }
    return TRUE;
}

/* a normal's byte back half a step out from zero, so the renderer's (int)(n * 127) gives it again */
static RwReal PspNormal(RwInt8 q)
{
    return ((RwReal)q + (q > 0 ? 0.5f : q < 0 ? -0.5f : 0.0f)) * (1.0f / 127.0f);
}

static RwBool PspReadNormals(RwStream *stream, RwV3d *n, RwInt32 numVerts)
{
    RwUInt32 mode;
    RwInt8 *packed;
    RwInt32 i;

    if (RwStreamRead(stream, &mode, 4) != 4)
        return FALSE;
    if (!mode)
        return RwStreamReadReal(stream, (RwReal *)n, sizeof(RwV3d) * numVerts) != NULL;
    packed = (RwInt8 *)n + 9 * numVerts;
    if (RwStreamRead(stream, packed, 3 * numVerts) != (RwUInt32)(3 * numVerts) ||
        !PspReadPadding(stream, 3 * numVerts))
        return FALSE;
    for (i = 0; i < numVerts; i++)
    {
        RwInt8 q0 = packed[3 * i], q1 = packed[3 * i + 1], q2 = packed[3 * i + 2];
        n[i].x = PspNormal(q0);
        n[i].y = PspNormal(q1);
        n[i].z = PspNormal(q2);
    }
    return TRUE;
}
#endif

RpGeometry *RpGeometryStreamRead(RwStream *streamArg)
{
    RwStream *stream = streamArg;
    RpGeometry *geometry;
    _rpGeometry geom;
    RwSurfaceProperties surfProps;
    RwUInt32 version;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    /* streams before 3.4.0.1 keep the surface properties in the geometry, for its materials' defaults */
    if (version < rwLIBRARYVERSION34001)
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }

        if (RwStreamRead(stream, &surfProps, sizeof(surfProps)) != sizeof(surfProps))
        {
            return NULL;
        }
    }
    else
    {
        if (RwStreamRead(stream, &geom, sizeof(geom)) != sizeof(geom))
        {
            return NULL;
        }
    }

#ifdef PLATFORM_PSP
    if (geom.format & rpPSPGEOMETRYPACKED)
    {
        RwUInt32 saved;

        geometry = RpGeometryCreate(geom.numVertices, 0, geom.format & ~rpPSPGEOMETRYPACKED);
        if (!geometry)
        {
            return NULL;
        }
        if (geom.numMorphTargets > 1 && RpGeometryAddMorphTargets(geometry, geom.numMorphTargets - 1) < 0)
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }
        if (RwStreamRead(stream, &saved, 4) != 4)
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }
        rwPspPackedSavedBytes += saved;
        if (geometry->numVertices && (geom.format & rpGEOMETRYPRELIT))
        {
            RwUInt32 sizeLum = sizeof(RwRGBA) * geometry->numVertices;

            if (RwStreamRead(stream, geometry->preLitLum, sizeLum) != sizeLum)
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
        }
        for (i = 0; i < geometry->numTexCoordSets; i++)
        {
            if (!PspReadTexCoords(stream, geometry->texCoords[i], geometry->numVertices))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
        }
        for (i = 0; i < geometry->numMorphTargets; i++)
        {
            _rpMorphTarget kf;
            RpMorphTarget *morphTarget = &geometry->morphTarget[i];

            if (RwStreamRead(stream, &kf, sizeof(kf)) != sizeof(kf))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
            RpMorphTargetSetBoundingSphere(morphTarget, &kf.boundingSphere);
            if ((kf.pointsPresent && !PspReadPositions(stream, morphTarget->verts, geometry->numVertices)) ||
                (kf.normalsPresent && !PspReadNormals(stream, morphTarget->normals, geometry->numVertices)))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
        }
        goto materials;
    }
#endif

    geometry = RpGeometryCreate(geom.numVertices, geom.numTriangles, geom.format);
    if (!geometry)
    {
        return NULL;
    }

    if (geom.numMorphTargets > 1)
    {
        if (RpGeometryAddMorphTargets(geometry, geom.numMorphTargets - 1) < 0)
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }
    }

    if (!(RpGeometryGetFlags(geometry) & rpGEOMETRYNATIVE))
    {
        if (geometry->numVertices)
        {
            if (geom.format & rpGEOMETRYPRELIT)
            {
                RwUInt32 sizeLum = sizeof(RwRGBA) * geometry->numVertices;

                if (RwStreamRead(stream, geometry->preLitLum, sizeLum) != sizeLum)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }

            if (geometry->numTexCoordSets > 0)
            {
                const RwUInt32 sizeTC = sizeof(RwTexCoords) * geometry->numVertices;

                for (i = 0; i < geometry->numTexCoordSets; i++)
                {
                    if (!RwStreamReadReal(stream, (RwReal *)geometry->texCoords[i], sizeTC))
                    {
                        RpGeometryDestroy(geometry);
                        return NULL;
                    }
                }
            }

            if (geometry->numTriangles)
            {
                RpTriangle *destTri = geometry->triangles;
                RwInt32 numTris = geometry->numTriangles;
                RwUInt32 size = sizeof(_rpTriangle) * numTris;

                if (RwStreamRead(stream, destTri, size) != size)
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }

                while (numTris--)
                {
                    RwUInt16 hi, lo;
                    _rpTriangle *srceTri = (_rpTriangle *)destTri;

                    hi = (RwUInt16)(srceTri->vertex01 >> 16);
                    lo = (RwUInt16)(srceTri->vertex01 & 0xffff);
                    destTri->vertIndex[0] = hi;
                    destTri->vertIndex[1] = lo;

                    hi = (RwUInt16)(srceTri->vertex2Mat >> 16);
                    lo = (RwUInt16)(srceTri->vertex2Mat & 0xffff);
                    destTri->vertIndex[2] = hi;
                    destTri->matIndex = lo;

                    destTri++;
                }
            }
        }
    }

    for (i = 0; i < geometry->numMorphTargets; i++)
    {
        _rpMorphTarget kf;
        RpMorphTarget *morphTarget = &geometry->morphTarget[i];

        if (RwStreamRead(stream, &kf, sizeof(kf)) != sizeof(kf))
        {
            RpGeometryDestroy(geometry);
            return NULL;
        }

        RpMorphTargetSetBoundingSphere(morphTarget, &kf.boundingSphere);

        if (kf.pointsPresent && kf.normalsPresent)
        {
            if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices * 2))
            {
                RpGeometryDestroy(geometry);
                return NULL;
            }
        }
        else
        {
            if (kf.pointsPresent)
            {
                if (!RwStreamReadReal(stream, (RwReal *)morphTarget->verts, sizeof(RwV3d) * geometry->numVertices))
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }

            if (kf.normalsPresent)
            {
                if (!RwStreamReadReal(stream, (RwReal *)morphTarget->normals, sizeof(RwV3d) * geometry->numVertices))
                {
                    RpGeometryDestroy(geometry);
                    return NULL;
                }
            }
        }
    }

#ifdef PLATFORM_PSP
materials:
#endif
    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RpGeometryDestroy(geometry);
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    if (version < rwLIBRARYVERSION34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(&surfProps);
    }

    if (!_rpMaterialListStreamRead(stream, &geometry->matList))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (version < rwLIBRARYVERSION34001)
    {
        _rpMaterialSetDefaultSurfaceProperties(NULL);
    }

    if (!_rwPluginRegistryReadDataChunks(&geometryTKList, stream, geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    if (!RpGeometryUnlock(geometry))
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    return geometry;
}

RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    memset(geometryChunkInfo, 0, sizeof(_rpGeometry));

    if (RwStreamRead(stream, geometryChunkInfo, sizeof(_rpGeometry)) != sizeof(_rpGeometry))
    {
        return NULL;
    }

    RwStreamSkip(stream, size - sizeof(_rpGeometry));
    *bytesRead = size + rwCHUNKHEADERSIZE;

    return geometryChunkInfo;
}

