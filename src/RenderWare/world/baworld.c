#include <rwcore.h>
#include <rpworld.h>

#include <string.h>

#include "balight.h"
#include "baworobj.h"
#include "pipe/p2/mbr/wrldpipe.h"
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/baworld.c#2 $";

#include "baclump.h"

typedef struct RpListedWorld RpListedWorld;

struct RpListedWorld
{
    RpWorld *world;
    RwUInt32 memorySize;
    RwLLLink nextEl;
};

typedef struct rpWorldGlobals rpWorldGlobals;

struct rpWorldGlobals
{
    RwFreeList *worldListFreeList;
    RwLinkList worldListHead;
};

/* Android's module functions (bamateri.h, bageomet.h, baclump.h, basector.h, babinwor.h, baworobj.h, bapipew.h): not in
 * the SDK's headers */
#include "bamateri.h"
#include "bageomet.h"
#include "basector.h"
#include "babinwor.h"
#include "pipe/p2/bapipew.h"

/* RenderWare's (not in the DWARF) */
#define RWWORLDGLOBAL(var) (RWPLUGINOFFSET(rpWorldGlobals, RwEngineInstance, worldModule.globalsOffset)->var)

static RwModuleInfo worldModule;
static RwFreeList _rpWorldListFreeList;

/* the listed worlds' free list (the engine's worlds): entries per block, alignment and blocks made up front */
#define rpWORLDLISTFREELISTBLOCKSIZE 8  /* real name unknown */
#define rpWORLDLISTFREELISTALIGNMENT 4  /* real name unknown */
#define rpWORLDLISTFREELISTPREALLOCBLOCKS 1  /* real name unknown */

/* Android's (sizeof(RpWorld) is the original's 0x70), declared in rpworld.h: the file's .data (8d62d0) */
RwPluginRegistry worldTKList = {sizeof(RpWorld), sizeof(RpWorld), 0, 0, NULL, NULL};

void _rpWorldSectorDeinstanceAll(RpSector *sector)
{
    switch (sector->type)
    {
    case rwSECTORATOMIC:
    {
        RpWorldSector *worldSector = (RpWorldSector *)sector;
        RwLLLink *cur, *end;

        if (worldSector->repEntry)
        {
            RwResourcesFreeResEntry(worldSector->repEntry);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->lightsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->lightsInWorldSector);
        while (cur != end)
        {
            RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpLightTieDestroy(lightTie);
        }

        _rwPluginRegistryDeInitObject(&sectorTKList, worldSector);

        if (worldSector->mesh)
        {
            _rpMeshDestroy(worldSector->mesh);
            worldSector->mesh = NULL;
        }
        break;
    }
    case rwSECTORBUILD:
        break;
    default:
    {
        RpPlaneSector *planeSector = (RpPlaneSector *)sector;

        if (planeSector->leftSubTree)
        {
            _rpWorldSectorDeinstanceAll(planeSector->leftSubTree);
        }
        if (planeSector->rightSubTree)
        {
            _rpWorldSectorDeinstanceAll(planeSector->rightSubTree);
        }
        break;
    }
    }
}

void _rpWorldSectorDestroyRecurse(RpSector *sector)
{
    switch (sector->type)
    {
    case rwSECTORATOMIC:
    {
        RpWorldSector *worldSector = (RpWorldSector *)sector;
        RwLLLink *cur, *end;
        RwInt32 i;

        if (worldSector->repEntry)
        {
            RwResourcesFreeResEntry(worldSector->repEntry);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->collAtomicsInWorldSector);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpTieDestroy(tie);
        }

        cur = rwLinkListGetFirstLLLink(&worldSector->lightsInWorldSector);
        end = rwLinkListGetTerminator(&worldSector->lightsInWorldSector);
        while (cur != end)
        {
            RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

            cur = rwLLLinkGetNext(cur);
            _rpLightTieDestroy(lightTie);
        }

        _rwPluginRegistryDeInitObject(&sectorTKList, worldSector);

        if (worldSector->vertices)
        {
            RwFree(worldSector->vertices);
            worldSector->vertices = NULL;
        }
        if (worldSector->normals)
        {
            RwFree(worldSector->normals);
            worldSector->normals = NULL;
        }
        if (worldSector->preLitLum)
        {
            RwFree(worldSector->preLitLum);
            worldSector->preLitLum = NULL;
        }
        if (worldSector->triangles)
        {
            RwFree(worldSector->triangles);
            worldSector->triangles = NULL;
        }
        for (i = 0; i < rwMAXTEXTURECOORDS; i++)
        {
            if (worldSector->texCoords[i])
            {
                RwFree(worldSector->texCoords[i]);
                worldSector->texCoords[i] = NULL;
            }
        }
        if (worldSector->mesh)
        {
            _rpMeshDestroy(worldSector->mesh);
            worldSector->mesh = NULL;
        }

        RwFree(sector);
        break;
    }
    case rwSECTORBUILD:
        RwFree(sector);
        break;
    default:
    {
        RpPlaneSector *planeSector = (RpPlaneSector *)sector;

        if (planeSector->leftSubTree)
        {
            _rpWorldSectorDestroyRecurse(planeSector->leftSubTree);
        }
        planeSector->leftSubTree = NULL;
        if (planeSector->rightSubTree)
        {
            _rpWorldSectorDestroyRecurse(planeSector->rightSubTree);
        }
        planeSector->rightSubTree = NULL;

        RwFree(sector);
        break;
    }
    }
}

RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector)
{
    RxPipeline *pipeline;

    if (sector->numTriangles <= 0)
    {
        return sector;
    }

    pipeline = sector->pipeline;
    if (!pipeline)
    {
        pipeline = ((RpWorld *)RWSRCGLOBAL(curWorld))->pipeline;
        if (!pipeline)
        {
            pipeline = RXPIPELINEGLOBAL(currentWorldSectorPipeline);
        }
    }

    if (!RxPipelineExecute(pipeline, sector, TRUE))
    {
        return NULL;
    }

    return sector;
}

RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *pData)
{
    RpWorld *world;
    RwLLLink *cur, *end, *next;

    world = (RpWorld *)RWSRCGLOBAL(curWorld);

    cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
    end = rwLinkListGetTerminator(&world->directionalLightList);
    while (cur != end)
    {
        RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

        next = rwLLLinkGetNext(cur);
        if (light)
        {
            if (!callBack(light, pData))
            {
                break;
            }
        }
        cur = next;
    }

    return TRUE;
}

RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callBack, void *pData)
{
    RwLLLink *cur, *end, *next;

    cur = rwLinkListGetFirstLLLink(&sector->lightsInWorldSector);
    end = rwLinkListGetTerminator(&sector->lightsInWorldSector);
    while (cur != end)
    {
        RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);

        next = rwLLLinkGetNext(cur);
        if (lightTie->light)
        {
            if (!callBack(lightTie->light, pData))
            {
                return sector;
            }
        }
        cur = next;
    }

    return sector;
}

RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;
    RwBool doneFirst;

    sector = world->rootSector;
    stack = 0;
    doneFirst = FALSE;

    do
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (!doneFirst)
            {
                RwBBoxInitialize(boundingBox, &worldSector->tightBoundingBox.inf);
                doneFirst = TRUE;
            }
            else
            {
                RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.inf);
            }
            RwBBoxAddPoint(boundingBox, &worldSector->tightBoundingBox.sup);

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    } while (stack >= 0);

    return TRUE;
}

RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world)
{
    RwInt32 nStack;
    RpSector *sector, *sectorStack[rpWORLDMAXBSPDEPTH];
    RwBBox bbox, bboxStack[rpWORLDMAXBSPDEPTH];

    sector = world->rootSector;
    nStack = 0;
    bbox = world->boundingBox;

    while (nStack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            worldSector->boundingBox = bbox;

            sector = sectorStack[nStack];
            bbox = bboxStack[nStack];
            nStack--;
        }
        else
        {
            RpPlaneSector *plane = (RpPlaneSector *)sector;

            nStack++;
            sectorStack[nStack] = plane->rightSubTree;
            bboxStack[nStack] = bbox;
            SETCOORD(bboxStack[nStack].inf, plane->type, plane->rightValue);

            SETCOORD(bbox.sup, plane->type, plane->leftValue);
            sector = plane->leftSubTree;
        }
    }

    return world;
}

void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize)
{
    RpListedWorld *listedWorld;

    listedWorld = (RpListedWorld *)RwFreeListAlloc(RWWORLDGLOBAL(worldListFreeList),
                                                   rwMEMHINTDUR_GLOBAL | rwID_WORLDMODULE);
    if (listedWorld)
    {
        listedWorld->world = world;
        listedWorld->memorySize = memorySize;
        rwLinkListAddLLLink(&RWWORLDGLOBAL(worldListHead), &listedWorld->nextEl);
    }
}

void _rpWorldUnregisterWorld(RpWorld *world)
{
    RwLLLink *cur, *end;

    end = rwLinkListGetTerminator(&RWWORLDGLOBAL(worldListHead));
    cur = end;
    while ((cur = rwLLLinkGetNext(cur)) != end)
    {
        RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);

        if (listedWorld->world == world)
        {
            rwLinkListRemoveLLLink(&listedWorld->nextEl);
            RwFreeListFree(RWWORLDGLOBAL(worldListFreeList), listedWorld);
            return;
        }
    }
}

RpWorld *RpWorldLock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    /* not in Android: the game tests for a world without sectors */
    if (!sector)
    {
        return NULL;
    }

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;

            if (worldSector->mesh)
            {
                _rpMeshDestroy(worldSector->mesh);
                worldSector->mesh = NULL;
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

/* RpWorldUnlock, with its helper. The original inlines WorldBuildMeshAtomicSector, which VC6 does by itself with the
 * helper a plain static, as Android has it. As in RpGeometryUnlock, VC6 gives the original's registers and frame once
 * each new entry is stored at the search's index (`textures[textureIndex] = texture; numTextures++;`) and the raster's
 * NULL is the loop body's first declaration; with `textures[numTextures++]` and the raster declared after the texture
 * it kept a zero in ebx and world in a slot (0x2f8 bytes against 0x2d0).
 *
 * Not Android's: PC's _rpBuildMeshAddTriangle also takes each triangle's index among the sector's distinct textures,
 * rasters and pipelines, which this counts in three lists as big as the world's material list */
static RpWorld *WorldBuildMeshAtomicSector(RpWorld *world, RpBuildMesh *buildMesh,
                                           RpWorldSector *worldSector, RpMaterial **matBase)
{
    RpMeshHeader *mesh;
    RwUInt16 numTextures = 0;
    RwUInt16 numRasters = 0;
    RwUInt16 numPipelines = 0;

    if (world->matList.numMaterials)
    {
        RwInt32 size = world->matList.numMaterials * sizeof(void *);
        RwTexture **textures = (RwTexture **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_TEXTURE);
        RwRaster **rasters = (RwRaster **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_WORLDMODULE);
        RxPipeline **pipelines = (RxPipeline **)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_WORLDMODULE);
        RwInt32 i;

        for (i = 0; i < worldSector->numTriangles; i++)
        {
            RwRaster *raster = NULL;
            RpTriangle *triangle = &worldSector->triangles[i];
            RpMaterial *material = matBase[triangle->matIndex];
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

    /* a call in each arm: the original branches to one of two pushes of the flag (push 1 / jmp / push ecx), which a ?:
       makes branchless (2026-11-11-1720) */
    if (RpWorldGetFlags(world) & rpWORLDTRISTRIP)
    {
        mesh = _rpMeshOptimise(buildMesh, rpMESHHEADERTRISTRIP);
    }
    else
    {
        mesh = _rpMeshOptimise(buildMesh, 0);
    }
    if (!mesh)
    {
        return NULL;
    }

    worldSector->mesh = mesh;

    return world;
}

RpWorld *RpWorldUnlock(RpWorld *world)
{
    RpSector *sector;
    RpSector *sectorStack[rpWORLDMAXBSPDEPTH];
    RwInt32 stack;

    sector = world->rootSector;
    stack = 0;

    /* not in Android: the game tests for a world without sectors, as in RpWorldLock */
    if (!sector)
    {
        return NULL;
    }

    while (stack >= 0)
    {
        if (sector->type < 0)
        {
            RpWorldSector *worldSector = (RpWorldSector *)sector;
            /* PC took the sector's window into the materials even when the world had none: RpWorldCreate's empty world
               has no materials, and its sector's matListWindowBase is never set, so that was an offset from a null
               pointer (undefined in C; UBSan's report on every start). WorldBuildMeshAtomicSector reads the window only
               when the world has materials, so it's taken only then */
            RpMaterial **matBase =
                world->matList.materials ? &world->matList.materials[worldSector->matListWindowBase] : NULL;

            if (!worldSector->mesh)
            {
                RpBuildMesh *buildMesh = _rpBuildMeshCreate(worldSector->numTriangles);

                if (!buildMesh)
                {
                    return NULL;
                }

                if (!WorldBuildMeshAtomicSector(world, buildMesh, worldSector, matBase))
                {
                    _rpBuildMeshDestroy(buildMesh);
                    return NULL;
                }
            }

            sector = sectorStack[stack--];
        }
        else
        {
            RpPlaneSector *planeSector = (RpPlaneSector *)sector;

            sector = planeSector->leftSubTree;
            sectorStack[++stack] = planeSector->rightSubTree;
        }
    }

    return world;
}

RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector)
{
    RwLLLink *cur, *end;

    cur = rwLinkListGetFirstLLLink(&RWWORLDGLOBAL(worldListHead));
    end = rwLinkListGetTerminator(&RWWORLDGLOBAL(worldListHead));
    while (cur != end)
    {
        RpListedWorld *listedWorld = rwLLLinkGetData(cur, RpListedWorld, nextEl);

        if (rwObjectTestPrivateFlags(listedWorld->world, rpWORLDSINGLEMALLOC))
        {
            if ((const void *)sector >= (const void *)listedWorld->world &&
                (const void *)sector < (const void *)((RwUInt8 *)listedWorld->world + listedWorld->memorySize))
            {
                return listedWorld->world;
            }
        }
        else
        {
            RpSector *spSect;
            RpSector *spaStack[rpWORLDMAXBSPDEPTH];
            RwInt32 nStack;

            spSect = listedWorld->world->rootSector;
            nStack = 0;

            do
            {
                if (spSect->type < 0)
                {
                    if (sector == (const RpWorldSector *)spSect)
                    {
                        return listedWorld->world;
                    }

                    spSect = spaStack[nStack--];
                }
                else
                {
                    RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

                    spSect = pspPlane->leftSubTree;
                    spaStack[++nStack] = pspPlane->rightSubTree;
                }
            } while (nStack >= 0);
        }

        cur = rwLLLinkGetNext(cur);
    }

    return NULL;
}

static RpWorldSector *WorldSectorRender(RpWorldSector *sector, void *pData)
{
    if (RpWorldSectorRender(sector))
    {
        RwLLLink *cur, *end;

        cur = rwLinkListGetFirstLLLink(&sector->collAtomicsInWorldSector);
        end = rwLinkListGetTerminator(&sector->collAtomicsInWorldSector);
        while (cur != end)
        {
            RpTie *tie = rwLLLinkGetData(cur, RpTie, lAtomicInWorldSector);
            RpAtomic *atomic = tie->apAtom;

            if (rwObjectTestFlags(atomic, rpATOMICRENDER))
            {
                if (atomic->renderFrame != RWSRCGLOBAL(renderFrame))
                {
                    if (RwCameraFrustumTestSphere((RwCamera *)RWSRCGLOBAL(curCamera),
                                                  RpAtomicGetWorldBoundingSphere(atomic)) != rwSPHEREOUTSIDE)
                    {
                        RpAtomicRender(atomic);
                    }

                    atomic->renderFrame = RWSRCGLOBAL(renderFrame);
                }
            }

            cur = rwLLLinkGetNext(cur);
        }
    }

    return sector;
}

RpWorld *RpWorldRender(RpWorld *world)
{
    RwCameraForAllSectorsInFrustum((RwCamera *)RWSRCGLOBAL(curCamera), WorldSectorRender, world);

    return world;
}

RwBool RpWorldDestroy(RpWorld *world)
{
    _rpWorldUnregisterWorld(world);

    RpWorldLock(world);

    _rpMaterialListDeinitialize(&world->matList);

    if (rwObjectTestPrivateFlags(world, rpWORLDSINGLEMALLOC))
    {
        /* not in Android: the game tests for a world without sectors, here and below */
        if (world->rootSector)
        {
            _rpWorldSectorDeinstanceAll(world->rootSector);
        }
        _rwPluginRegistryDeInitObject(&worldTKList, world);
        RwFree(world);
    }
    else
    {
        if (world->rootSector)
        {
            _rpWorldSectorDestroyRecurse(world->rootSector);
        }
        _rwPluginRegistryDeInitObject(&worldTKList, world);
        RwFree(world);
    }

    return TRUE;
}

RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack)
{
    if (fpCallBack == NULL)
    {
        fpCallBack = _rpSectorDefaultRenderCallBack;
    }

    world->renderCallBack = fpCallBack;

    return world;
}

RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world)
{
    return world->renderCallBack;
}

RpWorld *RpWorldCreate(RwBBox *boundingBox)
{
    RpWorld *world;
    RpWorldSector *worldSector;

    world = (RpWorld *)RwMalloc(worldTKList.sizeOfStruct, rwMEMHINTDUR_EVENT | rwID_WORLD);
    if (!world)
    {
        RWERROR((E_RW_NOMEM, worldTKList.sizeOfStruct));
        return NULL;
    }

    rwObjectInitialize(world, rpWORLD, 0);

    _rpMaterialListInitialize(&world->matList);

    world->renderOrder = rpWORLDRENDERBACK2FRONT;
    world->flags = 0;

    worldSector = (RpWorldSector *)RwMalloc(sectorTKList.sizeOfStruct, rwMEMHINTDUR_EVENT | rwID_WORLD);
    if (!worldSector)
    {
        RWERROR((E_RW_NOMEM, sizeof(RwInt32)));
        RwFree(world);
        return NULL;
    }

    worldSector->type = -1;
    worldSector->repEntry = NULL;
    worldSector->mesh = NULL;
    rwLinkListInitialize(&worldSector->collAtomicsInWorldSector);
    rwLinkListInitialize(&worldSector->lightsInWorldSector);
    worldSector->numVertices = 0;
    worldSector->numTriangles = 0;
    worldSector->vertices = NULL;
    worldSector->triangles = NULL;
    worldSector->normals = NULL;
    memset(worldSector->texCoords, 0, sizeof(worldSector->texCoords));
    worldSector->preLitLum = NULL;
    worldSector->boundingBox.inf = boundingBox->inf;
    worldSector->boundingBox.sup = boundingBox->sup;
    worldSector->tightBoundingBox.inf = boundingBox->inf;
    worldSector->tightBoundingBox.sup = boundingBox->sup;
    worldSector->pipeline = NULL;

    world->rootSector = (RpSector *)worldSector;
    world->numTexCoordSets = 0;
    world->worldOrigin.x = world->worldOrigin.y = world->worldOrigin.z = 0.0f;
    world->boundingBox.inf = boundingBox->inf;
    world->boundingBox.sup = boundingBox->sup;
    rwLinkListInitialize(&world->clumpList);
    world->numClumpsInWorld = 0;
    world->currentClumpLink = &world->clumpList.link;
    rwLinkListInitialize(&world->lightList);
    rwLinkListInitialize(&world->directionalLightList);
    RpWorldSetSectorRenderCallBack(world, NULL);
    world->pipeline = NULL;

    _rpWorldRegisterWorld(world, worldTKList.sizeOfStruct);

    _rwPluginRegistryInitObject(&worldTKList, world);
    _rwPluginRegistryInitObject(&sectorTKList, worldSector);

    if (!RpWorldUnlock(world))
    {
        RpWorldDestroy(world);
        return NULL;
    }

    return world;
}

static RpWorldSector *WorldSectorInstance(RpWorldSector *sector, void *data)
{
    if (sector->repEntry)
    {
        RwResourcesFreeResEntry(sector->repEntry);
    }

    RpWorldSectorRender(sector);

    return sector;
}

/* sub_74FB00 in the asm: Android has RpWorldInstance here, between RpWorldCreate and RpWorldForAllClumps, and the SDK's
 * baworld.obj has the game's bytes under that name */
RwBool RpWorldInstance(RpWorld *world)
{
    if (!(world->flags & rpWORLDNATIVE))
    {
        world->flags |= rpWORLDNATIVEINSTANCE;
        RpWorldForAllWorldSectors(world, WorldSectorInstance, NULL);
        world->flags = (world->flags & ~rpWORLDNATIVEINSTANCE) | rpWORLDNATIVE;
    }

    return TRUE;
}

RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack fpCallBack, void *pData)
{
    if (rwLinkListGetFirstLLLink(&world->clumpList) != rwLinkListGetTerminator(&world->clumpList))
    {
        RwLLLink *cur, *next, *term;

        cur = rwLinkListGetFirstLLLink(&world->clumpList);
        term = rwLinkListGetTerminator(&world->clumpList);
        while (term != cur)
        {
            RpClump *clump = rwLLLinkGetData(cur, RpClump, inWorldLink);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(clump, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    return world;
}

RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData)
{
    RwInt32 numMaterials = world->matList.numMaterials;
    RwInt32 i;

    for (i = 0; i < numMaterials; i++)
    {
        RpMaterial *material = world->matList.materials[i];

        if (!fpCallBack(material, pData))
        {
            break;
        }
    }

    return world;
}

RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack fpCallBack, void *pData)
{
    RwLLLink *cur, *next, *term;

    if (rwLinkListGetFirstLLLink(&world->directionalLightList) != rwLinkListGetTerminator(&world->directionalLightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        term = rwLinkListGetTerminator(&world->directionalLightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    if (rwLinkListGetFirstLLLink(&world->lightList) != rwLinkListGetTerminator(&world->lightList))
    {
        cur = rwLinkListGetFirstLLLink(&world->lightList);
        term = rwLinkListGetTerminator(&world->lightList);
        while (term != cur)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            next = rwLLLinkGetNext(cur);
            if (!fpCallBack(light, pData))
            {
                return world;
            }
            cur = next;
        }
    }

    return world;
}

RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData)
{
    RpSector *spSect;
    RpSector *spaStack[rpWORLDMAXBSPDEPTH];
    RwInt32 nStack;

    spSect = world->rootSector;
    nStack = 0;

    while (nStack >= 0)
    {
        if (spSect->type < 0)
        {
            if (!fpCallBack((RpWorldSector *)spSect, pData))
            {
                return world;
            }

            spSect = spaStack[nStack--];
        }
        else
        {
            RpPlaneSector *pspPlane = (RpPlaneSector *)spSect;

            spSect = pspPlane->leftSubTree;
            spaStack[++nStack] = pspPlane->rightSubTree;
        }
    }

    return world;
}

RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&worldTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RpWorldRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPluginStream(&worldTKList, pluginID, readCB, writeCB, getSizeCB);

    return plug;
}

RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmlwysCB(&worldTKList, pluginID, alwaysCB);

    return plug;
}

RwInt32 RpWorldSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlgnStrmRightsCB(&worldTKList, pluginID, rightsCB);

    return plug;
}

RwInt32 RpWorldGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&worldTKList, pluginID);

    return offset;
}

RwBool RpWorldValidatePlugins(RpWorld *world)
{
    RwBool valid = TRUE;

    return valid;
}

static void *WorldClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWWORLDGLOBAL(worldListFreeList))
    {
        RwFreeListDestroy(RWWORLDGLOBAL(worldListFreeList));
        RWWORLDGLOBAL(worldListFreeList) = NULL;
    }

    _rpWorldPipelineClose();

    worldModule.numInstances--;

    return instance;
}

static void *WorldOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    worldModule.globalsOffset = offset;

    if (!_rpWorldPipelineOpen())
    {
        return NULL;
    }

    RWWORLDGLOBAL(worldListFreeList) = RwFreeListCreateAndPreallocateSpace(
        sizeof(RpListedWorld), rpWORLDLISTFREELISTBLOCKSIZE, rpWORLDLISTFREELISTALIGNMENT,
        rpWORLDLISTFREELISTPREALLOCBLOCKS, &_rpWorldListFreeList, rwMEMHINTDUR_GLOBAL | rwID_WORLD);
    if (!RWWORLDGLOBAL(worldListFreeList))
    {
        return NULL;
    }

    rwLinkListInitialize(&RWWORLDGLOBAL(worldListHead));

    worldModule.numInstances++;

    return instance;
}

RwBool RpWorldPluginAttach(void)
{
    RwInt32 state;

    state = RwEngineRegisterPlugin(sizeof(rpMaterialGlobals), rwID_MATERIALMODULE, _rpMaterialOpen, _rpMaterialClose);
    state |= RwEngineRegisterPlugin(sizeof(rpMeshGlobals), rwID_MESHMODULE, _rpMeshOpen, _rpMeshClose);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_GEOMETRYMODULE, _rpGeometryOpen, _rpGeometryClose);
    state |= RwEngineRegisterPlugin(sizeof(rpClumpGlobals), rwID_CLUMPMODULE, _rpClumpOpen, _rpClumpClose);
    state |= RwEngineRegisterPlugin(sizeof(rpLightGlobals), rwID_LIGHTMODULE, _rpLightOpen, _rpLightClose);
    state |= RwEngineRegisterPlugin(0, rwID_SECTORMODULE, _rpSectorOpen, _rpSectorClose);
    state |= RwEngineRegisterPlugin(sizeof(rpWorldGlobals), rwID_WORLDMODULE, WorldOpen, WorldClose);
    state |= RwEngineRegisterPlugin(0, rwID_BINWORLDMODULE, _rpBinaryWorldOpen, _rpBinaryWorldClose);

    if (state < 0)
    {
        return FALSE;
    }

    if (!_rpWorldObjRegisterExtensions())
    {
        return FALSE;
    }

    if (!_rpClumpRegisterExtensions())
    {
        return FALSE;
    }

    if (!_rxWorldDevicePluginAttach())
    {
        return FALSE;
    }

    return TRUE;
}
