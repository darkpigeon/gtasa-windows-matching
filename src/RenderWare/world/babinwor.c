#include <rwcore.h>
#include <rpworld.h>

#include <string.h>
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/babinwor.c#2 $";

/* Reversed from this binary, with the RW36 SDK's headers for the types; names from the SDK's babinwor.obj */

/* a world's format: its texture coordinate sets' count, where rpWORLDTEXCOORDSETS (rpworld.h) puts it */
#define rpWORLDTEXCOORDSETSMASK 0x00ff0000  /* real name unknown */
#define rpWORLDTEXCOORDSETSSHIFT 16  /* real name unknown */

/* worlds streamed before this version have no bounding box, which RpWorldStreamRead works out; named in the pattern of
   rwplcore.h's rwLIBRARYVERSION34001 and the like */
#define rwLIBRARYVERSION34003 0x34003  /* real name unknown */

static RwUInt32 lastSeenSectExtraData;
static RwUInt32 lastSeenWorldExtraData;
static RwUInt32 lastSeenWorldRightsPluginId;
static RwUInt32 lastSeenSectRightsPluginId;
static RwModuleInfo binWorldModule;

RwStream *_rpReadWorldRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenWorldRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenWorldExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteWorldRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (!RwStreamWriteInt32(s, (RwInt32 *)&world->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (RwInt32 *)&world->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeWorldRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorld *world = (const RpWorld *)obj;

    if (world->pipeline && world->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

RwStream *_rpReadSectRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenSectRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenSectExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteSectRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (!RwStreamWriteInt32(s, (RwInt32 *)&sector->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (RwInt32 *)&sector->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeSectRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpWorldSector *sector = (const RpWorldSector *)obj;

    if (sector->pipeline && sector->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

static RwUInt32 WorldSectorStreamGetSizeActual(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpWorldSector);

    if (!(RpWorldGetFlags(world) & rpWORLDNATIVE))
    {
        size += sizeof(RwV3d) * worldSector->numVertices;

        if (flags & rpWORLDNORMALS)
        {
            size += sizeof(RpVertexNormal) * worldSector->numVertices;
        }

        if (flags & rpWORLDPRELIT)
        {
            size += sizeof(RwRGBA) * worldSector->numVertices;
        }

        size += sizeof(RwTexCoords) * world->numTexCoordSets * worldSector->numVertices;
        size += sizeof(RpTriangle) * worldSector->numTriangles;
    }

    return size;
}

static RwUInt32 WorldSectorStreamGetSize(const RpWorldSector *worldSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = WorldSectorStreamGetSizeActual(worldSector, world, flags) + rwCHUNKHEADERSIZE;
    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&sectorTKList, worldSector);

    return size;
}

static RwUInt32 PlaneSectorStreamGetSize(const RpPlaneSector *planeSector, const RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;

    size = sizeof(_rpPlaneSector) + rwCHUNKHEADERSIZE;

    if (planeSector->leftSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->leftSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->leftSubTree, world, flags);
    }

    if (planeSector->rightSubTree->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)planeSector->rightSubTree, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)planeSector->rightSubTree, world, flags);
    }

    return size;
}

RwUInt32 RpWorldStreamGetSize(const RpWorld *world)
{
    RwUInt32 size;
    RwUInt32 flags = RpWorldGetFlags(world);

    size = sizeof(_rpWorld) + rwCHUNKHEADERSIZE;
    size += _rpMaterialListStreamGetSize(&world->matList) + rwCHUNKHEADERSIZE;

    if (world->rootSector->type < 0)
    {
        size += rwCHUNKHEADERSIZE + WorldSectorStreamGetSize((RpWorldSector *)world->rootSector, world, flags);
    }
    else
    {
        size += rwCHUNKHEADERSIZE + PlaneSectorStreamGetSize((RpPlaneSector *)world->rootSector, world, flags);
    }

    size += rwCHUNKHEADERSIZE + _rwPluginRegistryGetSize(&worldTKList, world);

    return size;
}

static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *worldSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags);
static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags);

static void WorldFindSize(const RpWorld *world, RwInt32 *numTriangles, RwInt32 *numVertices, RwInt32 *numPlaneSectors,
                          RwInt32 *numWorldSectors)
{
    RwInt32 nStack = 0;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RpSector *spSect = world->rootSector;

    *numTriangles = 0;
    *numVertices = 0;
    *numPlaneSectors = 0;
    *numWorldSectors = 0;

    do
    {
        if (spSect->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)spSect;

            (*numWorldSectors)++;
            (*numTriangles) += worldSector->numTriangles;
            (*numVertices) += worldSector->numVertices;

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            (*numPlaneSectors)++;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    } while (nStack >= 0);
}

const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream)
{
    _rpWorld w;
    RwInt32 numTriangles, numVertices;
    RwInt32 numPlaneSectors, numWorldSectors;
    RwUInt32 flags;

    flags = RpWorldGetFlags(world);

    if (!RwStreamWriteChunkHeader(stream, rwID_WORLD, RpWorldStreamGetSize(world)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(w)))
    {
        return NULL;
    }

    WorldFindSize(world, &numTriangles, &numVertices, &numPlaneSectors, &numWorldSectors);

    w.format = flags | rpWORLDSECTORSOVERLAP | rpWORLDTEXCOORDSETS(world->numTexCoordSets);
    w.rootIsWorldSector = (world->rootSector->type < 0);
    RwV3dScale(&w.invWorldOrigin, &world->worldOrigin, -1.0f);
    w.numVertices = numVertices;
    w.numTriangles = numTriangles;
    w.numPlaneSectors = numPlaneSectors;
    w.numWorldSectors = numWorldSectors;
    w.colSectorSize = 0;
    w.boundingBox = world->boundingBox;

    if (!RwStreamWrite(stream, &w, sizeof(w)))
    {
        return NULL;
    }

    if (!_rpMaterialListStreamWrite(&world->matList, stream))
    {
        return NULL;
    }

    if (world->rootSector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)world->rootSector, stream, world, flags))
        {
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&worldTKList, stream, world))
    {
        return NULL;
    }

    return world;
}

static const RpWorldSector *WorldSectorStreamWrite(const RpWorldSector *worldSector, RwStream *stream,
                                                   const RpWorld *world, RwUInt32 flags)
{
    _rpWorldSector ws;

    if (!RwStreamWriteChunkHeader(stream, rwID_ATOMICSECT, WorldSectorStreamGetSize(worldSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, WorldSectorStreamGetSizeActual(worldSector, world, flags)))
    {
        return NULL;
    }

    ws.matListWindowBase = worldSector->matListWindowBase;
    ws.numTriangles = worldSector->numTriangles;
    ws.numVertices = worldSector->numVertices;
    ws.inf = worldSector->tightBoundingBox.inf;
    ws.sup = worldSector->tightBoundingBox.sup;
    ws.unused = 0;

    if (!RwStreamWrite(stream, &ws, sizeof(ws)))
    {
        return NULL;
    }

    if (!(world->flags & rpWORLDNATIVE))
    {
        if (worldSector->numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * worldSector->numVertices;

            if (!RwStreamWriteReal(stream, (const RwReal *)worldSector->vertices, vertexSize))
            {
                return NULL;
            }

            if (flags & rpWORLDNORMALS)
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->normals, normalSize))
                {
                    return NULL;
                }
            }

            if (flags & rpWORLDPRELIT)
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * worldSector->numVertices;

                if (!RwStreamWrite(stream, worldSector->preLitLum, preLitLumSize))
                {
                    return NULL;
                }
            }

            if (world->numTexCoordSets > 0)
            {
                RwInt32 i;
                RwInt32 texCoordsSize = worldSector->numVertices * sizeof(RwTexCoords);

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    if (!RwStreamWriteReal(stream, (RwReal *)worldSector->texCoords[i], texCoordsSize))
                    {
                        return NULL;
                    }
                }
            }
        }

        if (worldSector->numTriangles)
        {
            RwInt32 triangleSize = sizeof(RpTriangle) * worldSector->numTriangles;

            if (!RwStreamWriteInt16(stream, (const RwInt16 *)worldSector->triangles, triangleSize))
            {
                return NULL;
            }
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&sectorTKList, stream, worldSector))
    {
        return NULL;
    }

    return worldSector;
}

static const RpPlaneSector *PlaneSectorStreamWrite(const RpPlaneSector *planeSector, RwStream *stream, const RpWorld *world,
                                                   RwUInt32 flags)
{
    _rpPlaneSector ps;
    const RpSector *sector;

    if (!RwStreamWriteChunkHeader(stream, rwID_PLANESECT, PlaneSectorStreamGetSize(planeSector, world, flags)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(ps)))
    {
        return NULL;
    }

    ps.type = planeSector->type;
    ps.value = planeSector->value;
    ps.leftIsWorldSector = (planeSector->leftSubTree->type < 0);
    ps.rightIsWorldSector = (planeSector->rightSubTree->type < 0);
    ps.leftValue = planeSector->leftValue;
    ps.rightValue = planeSector->rightValue;

    if (!RwStreamWrite(stream, &ps, sizeof(ps)))
    {
        return NULL;
    }

    sector = planeSector->leftSubTree;
    if (sector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }

    sector = planeSector->rightSubTree;
    if (sector->type < 0)
    {
        if (!WorldSectorStreamWrite((const RpWorldSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }
    else
    {
        if (!PlaneSectorStreamWrite((const RpPlaneSector *)sector, stream, world, flags))
        {
            return NULL;
        }
    }

    return planeSector;
}

/* WorldSectorStreamRead matches with Android's BinaryWorldMalloc and a size local per array: VC6 then pushes each size
   once, ahead of the null test, for both the RWERROR and the read. */
/* Android's: the world's single allocation handed out in order */
static void *BinaryWorldMalloc(RwUInt8 **binaryWorldMallocAddr, RwInt32 size)
{
    void *pMemory;

    pMemory = *binaryWorldMallocAddr;
    *binaryWorldMallocAddr += size;

    return pMemory;
}

static RpWorldSector *WorldSectorStreamRead(RwStream *stream, RwUInt8 **memory, RpWorld *world, RwUInt32 flags)
{
    RwUInt32 version;
    _rpWorldSector ws;
    RpWorldSector *worldSector;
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

    if (RwStreamRead(stream, &ws, sizeof(ws)) != sizeof(ws))
    {
        return NULL;
    }

    worldSector = (RpWorldSector *)BinaryWorldMalloc(memory, sectorTKList.sizeOfStruct);
    if (!worldSector)
    {
        RWERROR((E_RW_NOMEM, sectorTKList.sizeOfStruct));
        return NULL;
    }

    worldSector->type = rwSECTORATOMIC;
    worldSector->tightBoundingBox.inf = ws.inf;
    worldSector->tightBoundingBox.sup = ws.sup;
    worldSector->matListWindowBase = (RwUInt16)ws.matListWindowBase;
    worldSector->numTriangles = (RwUInt16)ws.numTriangles;
    worldSector->numVertices = (RwUInt16)ws.numVertices;
    worldSector->triangles = NULL;
    worldSector->vertices = NULL;
    worldSector->preLitLum = NULL;
    worldSector->normals = NULL;
    memset(worldSector->texCoords, 0, sizeof(worldSector->texCoords));
    worldSector->pipeline = NULL;
    rwLinkListInitialize(&worldSector->collAtomicsInWorldSector);
    worldSector->repEntry = NULL;
    worldSector->mesh = NULL;
    rwLinkListInitialize(&worldSector->lightsInWorldSector);

    if (!(world->flags & rpWORLDNATIVE))
    {
        if (ws.numVertices)
        {
            RwInt32 vertexSize = sizeof(RwV3d) * ws.numVertices;

            worldSector->vertices = (RwV3d *)BinaryWorldMalloc(memory, vertexSize);
            if (!worldSector->vertices)
            {
                RWERROR((E_RW_NOMEM, vertexSize));
                goto fail;
            }

            if (!RwStreamReadReal(stream, (RwReal *)worldSector->vertices, vertexSize))
            {
                goto fail;
            }

            if (flags & rpWORLDNORMALS)
            {
                RwInt32 normalSize = sizeof(RpVertexNormal) * ws.numVertices;

                worldSector->normals = (RpVertexNormal *)BinaryWorldMalloc(memory, normalSize);
                if (!worldSector->normals)
                {
                    RWERROR((E_RW_NOMEM, normalSize));
                    goto fail;
                }

                if (RwStreamRead(stream, worldSector->normals, normalSize) != (RwUInt32)normalSize)
                {
                    goto fail;
                }
            }

            if (flags & rpWORLDPRELIT)
            {
                RwInt32 preLitLumSize = sizeof(RwRGBA) * ws.numVertices;

                worldSector->preLitLum = (RwRGBA *)BinaryWorldMalloc(memory, preLitLumSize);
                if (!worldSector->preLitLum)
                {
                    RWERROR((E_RW_NOMEM, preLitLumSize));
                    goto fail;
                }

                if (!RwStreamRead(stream, worldSector->preLitLum, preLitLumSize))
                {
                    goto fail;
                }
            }

            if (world->numTexCoordSets > 0)
            {
                RwInt32 texCoordSize = sizeof(RwTexCoords) * worldSector->numVertices;

                for (i = 0; i < world->numTexCoordSets; i++)
                {
                    worldSector->texCoords[i] = (RwTexCoords *)BinaryWorldMalloc(memory, texCoordSize);
                    if (!worldSector->texCoords[i])
                    {
                        RWERROR((E_RW_NOMEM, texCoordSize));
                        goto fail;
                    }

                    if (!RwStreamReadReal(stream, (RwReal *)worldSector->texCoords[i], texCoordSize))
                    {
                        goto fail;
                    }
                }
            }
        }

        if (ws.numTriangles)
        {
            RwInt32 triangleSize = sizeof(RpTriangle) * ws.numTriangles;

            worldSector->triangles = (RpTriangle *)BinaryWorldMalloc(memory, triangleSize);
            if (!worldSector->triangles)
            {
                RWERROR((E_RW_NOMEM, triangleSize));
                goto fail;
            }

            if (!RwStreamReadInt16(stream, (RwInt16 *)worldSector->triangles, triangleSize))
            {
                goto fail;
            }

            /* Before 3.6.0.2 the material came first */
            if (version < rwLIBRARYVERSION36002)
            {
                for (i = 0; i < ws.numTriangles; i++)
                {
                    RpTriangle tri = worldSector->triangles[i];

                    worldSector->triangles[i].vertIndex[0] = tri.vertIndex[1];
                    worldSector->triangles[i].vertIndex[1] = tri.vertIndex[2];
                    worldSector->triangles[i].vertIndex[2] = tri.matIndex;
                    worldSector->triangles[i].matIndex = tri.vertIndex[0];
                }
            }
        }
    }

    _rwPluginRegistryInitObject(&sectorTKList, worldSector);
    lastSeenSectRightsPluginId = 0;
    lastSeenSectExtraData = 0;

    if (_rwPluginRegistryReadDataChunks(&sectorTKList, stream, worldSector))
    {
        if (lastSeenSectRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&sectorTKList, lastSeenSectRightsPluginId, worldSector, lastSeenSectExtraData);
        }

        return worldSector;
    }

fail:
    if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
    {
        _rpWorldSectorDeinstanceAll((RpSector *)worldSector);
    }
    else
    {
        _rpWorldSectorDestroyRecurse((RpSector *)worldSector);
    }

    return NULL;
}

/* (rw7b, 2026-11-16) PlaneSectorStreamRead matches rpworld.lib's babinwor.obj. The SDK object's scratch registers
   (vc6rot's rothook) take three round-robin turns per subtree arm: `lea eax, &version`, the bad-version error block's
   `lea ecx`, then the flags push in edx. So every arm has its own RWERROR, which VC6 walks between the version test
   and the read, and the cross-jumper then keeps only the last copy (in the right plane arm, where the SDK has it).
   VC6 walks a `||` test's then-block after the code that follows it; a test of one value keeps it inline. The left
   world arm's store and test stay apart from the left plane arm's (`jne right; jmp fail`) only with an empty
   then-arm (asm22's find). The arms' FindChunk failures are as before: the left plane arm returns NULL, the others
   go to the cleanup. */
static RpPlaneSector *PlaneSectorStreamRead(RwStream *stream, RwUInt8 **memory, RpWorld *world, RwUInt32 flags)
{
    RwUInt32 size;
    RwUInt32 version;
    _rpPlaneSector ps;
    RpPlaneSector *planeSector;
    /* Accepted as the original's: classes RW and T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2864's flag). The
       subtree arms' version tests compare their `||` with FALSE. The SDK object (rpworld.lib, VC6's own output) needs
       each arm's bad-version block walked ahead of the read, which VC6 does when the `||` is a value (this comparison,
       or a flag local, or an inlined helper, all the same bytes) but not for a `||` tested in the arm (or `&&`, nested
       ifs, an else arm, an else-if after the FindChunk test or a ?:). libGTASA's RW is another build, so its rows don't
       speak to it. The function's first version check keeps the plain `||` (compared there too it's 536 bytes off). */

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&ps, 0, sizeof(ps));

    if (RwStreamRead(stream, &ps, size) != size)
    {
        return NULL;
    }

    planeSector = (RpPlaneSector *)BinaryWorldMalloc(memory, sizeof(RpPlaneSector));
    if (!planeSector)
    {
        RWERROR((E_RW_NOMEM, sizeof(RpPlaneSector)));
        return NULL;
    }

    planeSector->type = ps.type;
    planeSector->value = ps.value;

    if (flags & rpWORLDSECTORSOVERLAP)
    {
        planeSector->leftValue = ps.leftValue;
        planeSector->rightValue = ps.rightValue;
    }
    else
    {
        planeSector->leftValue = ps.value;
        planeSector->rightValue = ps.value;
    }

    if (ps.leftIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            goto fail;
        }

        if (((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)) != FALSE)
        {
            RWERROR((E_RW_BADVERSION));
            goto fail;
        }

        planeSector->leftSubTree = (RpSector *)WorldSectorStreamRead(stream, memory, world, flags);

        /* FAKEMATCH (#2864): the empty then-arm stops VC6 cross-jumping this with the left plane arm (plain 28 lines) */
        if (planeSector->leftSubTree)
        {
        }
        else
        {
            goto fail;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            return NULL;
        }

        if (((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)) != FALSE)
        {
            RWERROR((E_RW_BADVERSION));
            goto fail;
        }

        planeSector->leftSubTree = (RpSector *)PlaneSectorStreamRead(stream, memory, world, flags);

        if (!planeSector->leftSubTree)
        {
            goto fail;
        }
    }

    if (ps.rightIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &version))
        {
            goto fail;
        }

        if (((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)) != FALSE)
        {
            RWERROR((E_RW_BADVERSION));
            goto fail;
        }

        planeSector->rightSubTree = (RpSector *)WorldSectorStreamRead(stream, memory, world, flags);
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &version))
        {
            goto fail;
        }

        if (((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION)) != FALSE)
        {
            RWERROR((E_RW_BADVERSION));
            goto fail;
        }

        planeSector->rightSubTree = (RpSector *)PlaneSectorStreamRead(stream, memory, world, flags);
    }

    if (!planeSector->rightSubTree)
    {
        goto fail;
    }

    return planeSector;

fail:
    if (planeSector->leftSubTree)
    {
        if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
        {
            _rpWorldSectorDeinstanceAll(planeSector->leftSubTree);
        }
        else
        {
            _rpWorldSectorDestroyRecurse(planeSector->leftSubTree);
        }

        planeSector->leftSubTree = NULL;
    }

    return NULL;
}

RpWorld *RpWorldStreamRead(RwStream *stream)
{
    RwUInt32 size;
    RwUInt32 version;
    RwUInt32 chunkVersion;
    _rpWorld w;
    RwUInt32 format;
    RwUInt32 memSize;
    RwUInt32 numTexCoordSets;
    RwUInt8 *memory;
    RpWorld *world;
    RwInt32 i;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(&w, 0, sizeof(w));

    if (version < rwLIBRARYVERSION34001)
    {
        rpWorldChunkInfo34000 old;

        memset(&old, 0, sizeof(old));

        if (RwStreamRead(stream, &old, size) != size)
        {
            return NULL;
        }

        w.rootIsWorldSector = old.rootIsWorldSector;
        w.invWorldOrigin = old.invWorldOrigin;
        w.numTriangles = old.numTriangles;
        w.numVertices = old.numVertices;
        w.numPlaneSectors = old.numPlaneSectors;
        w.numWorldSectors = old.numWorldSectors;
        w.colSectorSize = old.colSectorSize;
        w.format = old.format;
    }
    else
    {
        if (RwStreamRead(stream, &w, size) != size)
        {
            return NULL;
        }
    }

    if (w.colSectorSize > 0)
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memSize = worldTKList.sizeOfStruct + sectorTKList.sizeOfStruct * w.numWorldSectors +
              w.numPlaneSectors * sizeof(RpPlaneSector);
    format = w.format;

    if (format & rpWORLDTEXCOORDSETSMASK)
    {
        numTexCoordSets = (format >> rpWORLDTEXCOORDSETSSHIFT) & 0xff;
    }
    else if (format & rpWORLDTEXTURED2)
    {
        numTexCoordSets = 2;
    }
    else
    {
        numTexCoordSets = (format & rpWORLDTEXTURED) ? 1 : 0;
    }

    if (!(format & rpWORLDNATIVE))
    {
        memSize += w.numVertices * sizeof(RwV3d);

        if (format & rpWORLDNORMALS)
        {
            memSize += w.numVertices * sizeof(RpVertexNormal);
        }

        if (format & rpWORLDPRELIT)
        {
            memSize += w.numVertices * sizeof(RwRGBA);
        }

        if (numTexCoordSets > 0)
        {
            memSize += numTexCoordSets * w.numVertices * sizeof(RwTexCoords);
        }

        memSize += w.numTriangles * sizeof(RpTriangle);
    }

    world = (RpWorld *)RwMalloc(memSize, rwMEMHINTDUR_EVENT | rwID_WORLD);
    if (!world)
    {
        RWERROR((E_RW_NOMEM, memSize));
        return NULL;
    }

    memset(world, 0, memSize);
    memory = (RwUInt8 *)world + worldTKList.sizeOfStruct;

    rwObjectInitialize(world, rpWORLD, 0);
    rwObjectSetPrivateFlags(world, rpWORLDSINGLEMALLOC);

    _rpWorldRegisterWorld(world, memSize);

    world->renderOrder = rpWORLDRENDERBACK2FRONT;
    world->flags = format;

    RwV3dScale(&world->worldOrigin, &w.invWorldOrigin, -1.0f);

    world->numTexCoordSets = numTexCoordSets;
    world->rootSector = NULL;
    world->pipeline = NULL;
    rwLinkListInitialize(&world->clumpList);
    rwLinkListInitialize(&world->lightList);
    rwLinkListInitialize(&world->directionalLightList);

    if (!RwStreamFindChunk(stream, rwID_MATLIST, NULL, &chunkVersion))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        RpWorldDestroy(world);
        return NULL;
    }

    if (!_rpMaterialListStreamRead(stream, &world->matList))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    if (w.rootIsWorldSector)
    {
        if (!RwStreamFindChunk(stream, rwID_ATOMICSECT, NULL, &chunkVersion))
        {
            RpWorldDestroy(world);
            return NULL;
        }

        if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            RpWorldDestroy(world);
            return NULL;
        }

        world->rootSector = (RpSector *)WorldSectorStreamRead(stream, &memory, world, format);

        if (!world->rootSector)
        {
            RpWorldDestroy(world);
            return NULL;
        }
    }
    else
    {
        if (!RwStreamFindChunk(stream, rwID_PLANESECT, NULL, &chunkVersion))
        {
            RpWorldDestroy(world);
            return NULL;
        }

        if ((chunkVersion < rwLIBRARYBASEVERSION) || (chunkVersion > rwLIBRARYCURRENTVERSION))
        {
            RWERROR((E_RW_BADVERSION));
            RpWorldDestroy(world);
            return NULL;
        }

        world->rootSector = (RpSector *)PlaneSectorStreamRead(stream, &memory, world, format);

        if (!world->rootSector)
        {
            RpWorldDestroy(world);
            return NULL;
        }
    }

    world->numClumpsInWorld = 0;
    world->currentClumpLink = rwLinkListGetTerminator(&world->clumpList);

    if (version < rwLIBRARYVERSION34003)
    {
        _rpWorldFindBBox(world, &world->boundingBox);
    }
    else
    {
        world->boundingBox = w.boundingBox;
    }

    _rpWorldSetupSectorBoundingBoxes(world);
    RpWorldSetSectorRenderCallBack(world, NULL);

    for (i = 0; i < world->matList.numMaterials; i++)
    {
        RpMaterial *material = world->matList.materials[i];

        if (material->texture)
        {
            RpMaterialSetTexture(material, material->texture);
        }
    }

    _rwPluginRegistryInitObject(&worldTKList, world);
    lastSeenWorldRightsPluginId = 0;
    lastSeenWorldExtraData = 0;

    if (!_rwPluginRegistryReadDataChunks(&worldTKList, stream, world))
    {
        _rpWorldUnregisterWorld(world);
        RwFree(world);
        return NULL;
    }

    if (lastSeenWorldRightsPluginId)
    {
        _rwPluginRegistryInvokeRights(&worldTKList, lastSeenWorldRightsPluginId, world, lastSeenWorldExtraData);
    }

    if (!RpWorldUnlock(world))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    return world;
}

_rpWorldSector *_rpWorldSectorChunkInfoRead(RwStream *stream, _rpWorldSector *worldSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(worldSectorChunkInfo, 0, sizeof(_rpWorldSector));

    if (RwStreamRead(stream, worldSectorChunkInfo, sizeof(_rpWorldSector)) != sizeof(_rpWorldSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpWorldSector));

    return worldSectorChunkInfo;
}

_rpPlaneSector *_rpPlaneSectorChunkInfoRead(RwStream *stream, _rpPlaneSector *planeSectorChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, NULL))
    {
        return NULL;
    }

    memset(planeSectorChunkInfo, 0, sizeof(_rpPlaneSector));

    if (RwStreamRead(stream, planeSectorChunkInfo, sizeof(_rpPlaneSector)) != sizeof(_rpPlaneSector))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;
    RwStreamSkip(stream, size - sizeof(_rpPlaneSector));

    return planeSectorChunkInfo;
}

_rpWorld *_rpWorldChunkInfoRead(RwStream *stream, _rpWorld *worldChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version < rwLIBRARYBASEVERSION) || (version > rwLIBRARYCURRENTVERSION))
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }

    memset(worldChunkInfo, 0, sizeof(_rpWorld));

    if (version < rwLIBRARYVERSION34001)
    {
        rpWorldChunkInfo34000 old;

        memset(&old, 0, sizeof(old));

        if (RwStreamRead(stream, &old, size) != size)
        {
            return NULL;
        }

        worldChunkInfo->rootIsWorldSector = old.rootIsWorldSector;
        worldChunkInfo->invWorldOrigin = old.invWorldOrigin;
        worldChunkInfo->numTriangles = old.numTriangles;
        worldChunkInfo->numVertices = old.numVertices;
        worldChunkInfo->numPlaneSectors = old.numPlaneSectors;
        worldChunkInfo->numWorldSectors = old.numWorldSectors;
        worldChunkInfo->colSectorSize = old.colSectorSize;
        worldChunkInfo->format = old.format;
    }
    else
    {
        if (RwStreamRead(stream, worldChunkInfo, size) != size)
        {
            return NULL;
        }
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    return worldChunkInfo;
}

void *_rpBinaryWorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances--;

    return instance;
}

/* PC's doesn't store globalsOffset, as Android's does (the SDK's babinwor.obj has the game's bytes) */
void *_rpBinaryWorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    binWorldModule.numInstances++;

    return instance;
}
