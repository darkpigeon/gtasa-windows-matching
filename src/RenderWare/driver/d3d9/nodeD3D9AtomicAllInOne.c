#include "D3D9pipe.h"
#include "d3d9vertexshader.h"
#include <rpcriter.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/d3d9/nodeD3D9AtomicAllInOne.c#2 $";

/* The D3D9 driver's atomic all-in-one pipeline node (the SDK's world/pipe/p2/d3d9/nodeD3D9AtomicAllInOne.c,
   rpworld.lib's nodeD3D9AtomicAllInOne.obj, which has the game's bytes). Android's driver is OpenGL, and its
   nodeOpenGLAtomicAllInOne.cpp has the same shape for the node and the lighting callback, so the names of functions and
   globals here are the SDK object's symbols, and the bodies come from the asm */

/* A float's bits as an integer, which compare like the float for positive values */
#define FLOATASINT(f) (*((const RwInt32 *)&(f)))

/* the most elements of a vertex declaration built here; the shader constants kept back when lights and fog are dropped
   to fit _rwD3D9VertexShaderMaxConstants; and the dispatch's "no offset set yet" */
#define ALLINONEMAXDECLARATIONELEMENTS 20  /* real name unknown */
#define ALLINONERESERVEDCONSTANTS 10  /* real name unknown */
#define ALLINONENOOFFSET 0xff  /* real name unknown */

/* Static in the SDK's object. A draft, compiled in the matching build too, though not linked, so that VC6 emits the
   static D3D9VertexElementSortCB it calls; the matched code reaches the asm's copy through an alias */
static RwBool D3D9AtomicDefaultInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance);

static RwBool D3D9AtomicDefaultReinstanceCallback(void *object, RwResEntry *resEntry,
                                                  RxD3D9AllInOneInstanceCallBack instanceCallback);

void
_rwD3D9AtomicDefaultLightingCallback(void *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    const RwUInt32 flags = RpGeometryGetFlags(RpAtomicGetGeometry(atomic));

    if ((flags & rxGEOMETRY_LIGHT) && (NULL != RWSRCGLOBAL(curWorld)))
    {
        RpWorld *world;
        RwLLLink *cur, *end;
        RwBool lighting;

        AmbientSaturated.red = 0.0f;
        AmbientSaturated.green = 0.0f;
        AmbientSaturated.blue = 0.0f;
        AmbientSaturated.alpha = 1.0f;

        world = (RpWorld *)RWSRCGLOBAL(curWorld);

        lighting = FALSE;

        /* Global lights */
        cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
        end = rwLinkListGetTerminator(&world->directionalLightList);
        while (cur != end)
        {
            RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

            /* NB light may actually be a dummyTie from a enclosing ForAll */
            if (light && (rwObjectTestFlags(light, rpLIGHTLIGHTATOMICS)))
            {
                if (RpLightGetType(light) == rpLIGHTDIRECTIONAL)
                {
                    if (flags & rxGEOMETRY_NORMALS)
                    {
                        _rwD3D9LightDirectionalEnable(light);

                        lighting = TRUE;
                    }
                }
                else
                {
                    AmbientSaturated.red += light->color.red;
                    AmbientSaturated.green += light->color.green;
                    AmbientSaturated.blue += light->color.blue;

                    lighting = TRUE;
                }
            }

            cur = rwLLLinkGetNext(cur);
        }

        if (lighting)
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT, 0xffffffff);
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT, 0);
        }

        /* Local lights */
        if (flags & rxGEOMETRY_NORMALS)
        {
            RwLLLink *curSector, *endSector;

            /* For all sectors that this atomic lies in, apply all lights within */
            RWSRCGLOBAL(lightFrame)++;

            curSector = rwLinkListGetFirstLLLink(&atomic->llWorldSectorsInAtomic);
            endSector = rwLinkListGetTerminator(&atomic->llWorldSectorsInAtomic);
            while (curSector != endSector)
            {
                RpTie *tie = rwLLLinkGetData(curSector, RpTie, lWorldSectorInAtomic);
                RwLLLink *curLight, *endLight;

                /* Lights in the sector */
                curLight = rwLinkListGetFirstLLLink(&tie->worldSector->lightsInWorldSector);
                endLight = rwLinkListGetTerminator(&tie->worldSector->lightsInWorldSector);
                while (curLight != endLight)
                {
                    RpLightTie *lightTie = rwLLLinkGetData(curLight, RpLightTie, lightInWorldSector);

                    /* NB lightTie may actually be a dummyTie from a enclosing ForAll */

                    /* Check to see if the light has already been applied and is set to light atomics */
                    if (lightTie->light && (lightTie->light->lightFrame != RWSRCGLOBAL(lightFrame)) &&
                        (rwObjectTestFlags(lightTie->light, rpLIGHTLIGHTATOMICS)))
                    {
                        const RwV3d *pos;
                        const RwSphere *sphere;
                        RwV3d distanceVector;
                        RwReal distanceSquare;
                        RwReal distance;

                        lightTie->light->lightFrame = RWSRCGLOBAL(lightFrame);

                        /* Does the light intersect the atomic's bounding sphere */
                        pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(lightTie->light)));
                        sphere = RpAtomicGetWorldBoundingSphere(atomic);

                        RwV3dSub(&distanceVector, &(sphere->center), pos);

                        distanceSquare = RwV3dDotProduct(&distanceVector, &distanceVector);

                        distance = lightTie->light->radius + sphere->radius;

                        if (distanceSquare < distance * distance)
                        {
                            lighting |= _rwD3D9LightLocalEnable(lightTie->light);
                        }
                    }

                    /* Next */
                    curLight = rwLLLinkGetNext(curLight);
                }

                /* Next one */
                curSector = rwLLLinkGetNext(curSector);
            }
        }

        _rwD3D9LightsEnable(lighting, rpATOMIC);
    }
    else
    {
        _rwD3D9LightsEnable(FALSE, rpATOMIC);
    }
}

static RwBool
D3D9AtomicAllInOneNode(RxPipelineNode *self, const RxPipelineNodeParam *params)
{
    _rxD3D9InstanceNodeData *privateData;
    RpAtomic *atomic;
    RwResEntry *resEntry;
    RpGeometry *geometry;
    RpMeshHeader *meshHeader;
    RwUInt32 geomFlags;

    atomic = (RpAtomic *)RxPipelineNodeParamGetData(params);
    privateData = (_rxD3D9InstanceNodeData *)self->privateData;
    geometry = RpAtomicGetGeometry(atomic);

    /* If there aren't any vertices or meshes there's nothing to render */
    if (geometry->numVertices > 0)
    {
        meshHeader = geometry->mesh;
        if (meshHeader->numMeshes > 0)
        {
            geomFlags = RpGeometryGetFlags(geometry);

            if (!(geomFlags & rpGEOMETRYNATIVE))
            {
                /* Morphing atomics keep their own instance data */
                if (RpGeometryGetNumMorphTargets(geometry) != 1)
                {
                    resEntry = atomic->repEntry;
                }
                else
                {
                    resEntry = geometry->repEntry;
                }

                /* If the meshes have changed we should re-instance */
                if (resEntry)
                {
                    RxD3D9ResEntryHeader *resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

                    if (resEntryHeader->serialNumber != meshHeader->serialNum)
                    {
                        /* Destroy resources to force reinstance */
                        RwResourcesFreeResEntry(resEntry);
                        resEntry = NULL;
                    }
                }

                if (resEntry)
                {
                    /* We have a resEntry so use it */
                    if (geometry->lockedSinceLastInst || RpGeometryGetNumMorphTargets(geometry) != 1)
                    {
                        if (privateData->reinstanceCallback)
                        {
                            if (!privateData->reinstanceCallback(atomic, resEntry, privateData->instanceCallback))
                            {
                                RwResourcesFreeResEntry(resEntry);

                                return FALSE;
                            }
                        }

                        /* The geometry is up to date */
                        atomic->interpolator.flags &= ~rpINTERPOLATORDIRTYINSTANCE;
                        geometry->lockedSinceLastInst = 0;
                    }

                    RwResourcesUseResEntry(resEntry);
                }
                else
                {
                    void *owner;
                    RwResEntry **resEntryPointer;

                    /* The mesh header is read from the geometry again: the original loads geometry->mesh here,
                       after RwResourcesFreeResEntry (mov edx, [edi+54h]), and a compiler can't turn a reuse of
                       the local into that load, as the call may have changed the field (#1926) */
                    meshHeader = geometry->mesh;
                    if (RpGeometryGetNumMorphTargets(geometry) != 1)
                    {
                        owner = (void *)atomic;
                        resEntryPointer = &atomic->repEntry;
                    }
                    else
                    {
                        owner = (void *)geometry;
                        resEntryPointer = &geometry->repEntry;
                    }

                    /* Create vertex buffers and instance */
                    resEntry = _rxD3D9Instance(atomic, owner, rpATOMIC, resEntryPointer, meshHeader,
                                               privateData->instanceCallback,
                                               (geomFlags & rpGEOMETRYNATIVEINSTANCE) != 0);
                    if (!resEntry)
                    {
                        return FALSE;
                    }

                    /* The geometry is up to date */
                    geometry->lockedSinceLastInst = 0;
                }
            }
            else
            {
                resEntry = geometry->repEntry;
            }

            /* Native instancing only instances: there's nothing to render */
            if (!(geomFlags & rpGEOMETRYNATIVEINSTANCE))
            {
                RwMatrix *matrix;
                RwUInt32 lighting;

                /* Do we need lighting? */
                if (privateData->lightingCallback)
                {
                    privateData->lightingCallback(atomic);
                }

                /* Set up world matrix */
                matrix = RwFrameGetLTM(RpAtomicGetFrame(atomic));

                RwD3D9SetTransformWorld(matrix);

                RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);

                /* A scaled matrix needs its normals normalized */
                if (lighting && !rwMatrixTestFlags(matrix, (rwMATRIXTYPENORMAL | rwMATRIXINTERNALIDENTITY)))
                {
                    const RwReal minScale = 0.9f;
                    const RwReal maxScale = 1.1f;
                    RwReal length;

                    length = RwV3dDotProduct(&matrix->right, &matrix->right);
                    if ((FLOATASINT(length) > FLOATASINT(maxScale)) || (FLOATASINT(length) < FLOATASINT(minScale)))
                    {
                        RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
                    }
                    else
                    {
                        length = RwV3dDotProduct(&matrix->up, &matrix->up);
                        if ((FLOATASINT(length) > FLOATASINT(maxScale)) ||
                            (FLOATASINT(length) < FLOATASINT(minScale)))
                        {
                            RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
                        }
                        else
                        {
                            length = RwV3dDotProduct(&matrix->at, &matrix->at);
                            if ((FLOATASINT(length) > FLOATASINT(maxScale)) ||
                                (FLOATASINT(length) < FLOATASINT(minScale)))
                            {
                                RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, TRUE);
                            }
                            else
                            {
                                RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
                            }
                        }
                    }
                }
                else
                {
                    RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);
                }

                /* Render */
                if (privateData->renderCallback)
                {
                    privateData->renderCallback(resEntry, (void *)atomic, rpATOMIC, geomFlags);
                }
            }
        }
    }

    return TRUE;
}

static RwBool
D3D9AtomicAllInOnePipelineInit(RxPipelineNode *node)
{
    _rxD3D9InstanceNodeData *instanceData = (_rxD3D9InstanceNodeData *)node->privateData;

    /* Default instance callback */
    instanceData->instanceCallback = D3D9AtomicDefaultInstanceCallback;

    /* Default reinstance callback */
    instanceData->reinstanceCallback = D3D9AtomicDefaultReinstanceCallback;

    /* Default lighting callback */
    instanceData->lightingCallback = _rwD3D9AtomicDefaultLightingCallback;

    /* Default render callback */
    instanceData->renderCallback = _rxD3D9DefaultRenderCallback;

    return TRUE;
}

/* (asm22, 2026-11-16) MATCHES, with three FAKEMATCH forms (#2805). A greedy search over volatile reads, compiled
   against the exe, found the geometry reload for _rpD3D9AddDynamicGeometry (rwcol2's requirement: numStreams then
   takes ebx) and then the lock loop's lockedSinceLastInst, whose store the SDK object makes to lockedSinceLastInst's
   own slot: written as `lockedSinceLastInst |= ...` (no tag) that leaves two hunks, the clamp's zero order and the
   stream count's lea after the first test. The notes below are the history. */
/* (fm-b5, 2026-11-18) Two of the three forms are gone: the stream count written as skind3d9instance.c's matched copy
   of the same "Count the streams" loop (`i = 0; while (declaration[i].Type != D3DDECLTYPE_UNUSED) ... i++;`) gives
   the SDK object's lea after the first test (VC6's strength-reduced pointer starts in the rotated loop's preheader),
   and with it geometry's plain argument to _rpD3D9AddDynamicGeometry matches too (no volatile reload). Left: the
   clamp's zero order (`startMorphTarget = 0; endMorphTarget = 0;` still differs). (fm6, 2026-11-19) The clamp's
   end-first order is the bytes', written as RW's chained zero, with no tag left. */
/* (rwsdk3, 2026-11-13) rpworld.lib's object equals the exe (sdk-vs-exe 1 is a relocation operand). The managed
   buffer's creation now comes first, as in the SDK object, with the stream's kind worked out into a managed flag first
   and the flag tested again to pick the call (#2294's tested-twice form; a chain of else-ifs setting it is the same):
   264 -> 253 lines off the SDK object, 103 -> 90 with registers masked, and its call list is the SDK object's. Every
   form that tests the condition once (either arm first, the condition inverted, a return FALSE in each arm, the
   member set first and tested) keeps the dynamic arm first. What's left is the allocator note below (numStreams'
   pieces and the frame order) */
/* VC6 log (rwl2): allocator (the function inlines nothing). VC6 splits numStreams into pieces of low priority
   (31, 20, 10, 9, 1 and -8): the first two take edx and esi (ebx costs them 400), one of weight 18 gets ebx late,
   and the rest stay in memory, where the original holds numStreams in ebx from where it's set; the frame's order
   follows from which variables stay in memory. */
/* Instances an atomic's geometry into one vertex stream, or two when some of it is dynamic (morphing, or the usage
   flags say so): the dynamic data goes in stream 0, in a dynamic vertex buffer, and the rest in the last stream.
   Written from the asm (the SDK's nodeD3D9AtomicAllInOne.obj has the game's bytes). Draft, 0x994 bytes against the
   original's 0x980, with the same frame and the same code but for these: the original keeps numStreams in ebx from where
   it's set (as well as in its slot), and lays its locals out as i, dynamic/scale/numMeshes, geometry, numStreams,
   lockedSinceLastInst, usageFlags, flags, where VC6 gives i, numStreams, dynamic, usageFlags, geometry,
   lockedSinceLastInst, flags. The destroy loop reads managed through resEntryHeader and the rest through
   vertexStream, and the declarations go through vertexStreams, as those are the forms that give the original's
   addressing there */
static int D3D9VertexElementSortCB(const void *pA, const void *pB);

/* (rwsweep, 2026-11-15) FRAME LAYOUT, then BLOCK LAYOUT: 253 lines off nodeD3D9AtomicAllInOne.obj (90 masked). The
   first difference is the frame: the SDK object stores geometry 8 bytes lower ([esp+18h] against our [esp+20h]) and
   the usage flags 8 bytes higher ([esp+24h] against [esp+1ch]); from there most masked lines are slot offsets
   (0x14->0x10 x9, 0x20->0x1c x7, 0x1c->0x14 x7). The first branch target differs by 4 instructions (jne @332 here,
   @328 there), the block layout of the managed-buffer path. Registers are not the gap. Requirement: the SDK's slot
   order for geometry and usageFlags (our frame: geometry -196, usageFlags -200), which no VC6 kit covers yet */
/* (vc6frame2, 2026-11-15, VC6 frame log hook ida/vc6frame2/kit/hk6.py) The slots' members are the SDK object's
   already ({scale, dynamic, numMeshes, tv}, {flags, tv}, {startVerts, color}, {endVerts, tv}); only their ORDER differs,
   and the frame (212 bytes) is sorted by references per byte. The SDK's order (i, the scale slot, geometry, numStreams,
   lockedSinceLastInst, usageFlags, flags, ...) is exactly what numStreams 19 -> 9 references, usageFlags 11 -> 8 and
   numTexCoords 5 -> 6 give (fsim.py; nothing with fewer changes does). The frame counts MEMORY references, after
   register allocation, so numStreams' ten are the ones the original reads from ebx (the colouring note above): the
   frame follows the colouring, and there's no source lever for it on its own */
/* (rwcol2, 2026-11-15) Where numStreams' ebx goes: in the SDK object geometry's ebx piece ends at the
   numMorphTargets tests (`mov ecx, [ebx+18h]`), and the dynamic arm reloads geometry from its slot for the
   _rpD3D9AddDynamicGeometry argument (`mov ecx, [esp+14h]; push ecx`). That leaves ebx free for numStreams from its
   two defs (`mov ebx, 2` / `mov ebx, 1`, each also stored to its slot). Here geometry keeps ebx up to that call
   (`push ebx`), which is the 400 cost rwl2's note gives numStreams' pieces on ebx. Requirement: geometry's first
   piece ends before the dynamic/static if. Calling _rpD3D9AddDynamicGeometry first in the arm, ahead of
   `dynamic = TRUE; numStreams = 2;`, gives numStreams ebx (`mov ebx, 2` / `mov ebx, 1`; 253 -> 224 lines off). But
   the call then still pushes geometry from ebx, and the two stores come after the call where the SDK object has
   them before it, so it isn't kept */
/* (rwcol3, 2026-11-15) The requirement above checked with a probe: passing RpAtomicGetGeometry(atomic) to
   _rpD3D9AddDynamicGeometry ends geometry's first piece at the numMorphTargets tests, and numStreams then takes ebx
   from its two defs as in the SDK object (`mov ebx, 2` / `mov ebx, 1`; 90 -> 75 masked), but the argument is then
   atomic->geometry, not the SDK's reload of geometry from its slot (253 -> 263 unmasked), so it isn't kept.
   RpGeometryGetNumMorphTargets for the two tests and the empty-stream loop through vertexStreams change nothing */
static RwBool
D3D9AtomicDefaultInstanceCallback(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    const RwUInt32 flags = RpGeometryGetFlags(geometry);
    RwUInt32 usageFlags = RpD3D9GeometryGetUsageFlags(geometry);
    const RwUInt32 numTexCoords = RpGeometryGetNumTexCoordSets(geometry);
    RxD3D9VertexStream *vertexStream, *vertexStreams;
    D3DVERTEXELEMENT9 declaration[ALLINONEMAXDECLARATIONELEMENTS];
    RwUInt32 i, declarationIndex, numStreams, stream, lockedSinceLastInst;
    RwUInt8 *lockedVertexBuffer[RWD3D9_MAX_VERTEX_STREAMS];
    RwBool dynamic;
    RwInt32 startMorphTarget, endMorphTarget;
    RwReal scale;
    const RwV3d *startVerts, *endVerts;

    if (!reinstance)
    {
        resEntryHeader->totalNumVertex = geometry->numVertices;

        /* Destroy any vertex buffers there were */
        for (i = 0; i < RWD3D9_MAX_VERTEX_STREAMS; i++)
        {
            vertexStream = &(resEntryHeader->vertexStream[i]);

            if (vertexStream->vertexBuffer != NULL)
            {
                if (resEntryHeader->vertexStream[i].managed)
                {
                    RwD3D9DestroyVertexBuffer(vertexStream->stride,
                                              vertexStream->stride * resEntryHeader->totalNumVertex,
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

        /* Dynamic data goes in a stream of its own */
        if ((geometry->numMorphTargets > 1 || (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICMASK)) &&
            (_RwD3D9DeviceCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) &&
            (atomic->pipeline == NULL || atomic->pipeline->pluginId != rwID_TOONPLUGIN))
        {
            if (geometry->numMorphTargets > 1)
            {
                usageFlags |= (rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS | rpD3D9GEOMETRYUSAGE_DYNAMICNORMALS);
            }

            dynamic = TRUE;
            numStreams = 2;

            _rpD3D9AddDynamicGeometry(geometry);
        }
        else
        {
            dynamic = FALSE;
            numStreams = 1;
        }

        vertexStreams = resEntryHeader->vertexStream;

        /* Positions */
        stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS) ? 0 : (numStreams - 1);
        declaration[0].Stream = (RwUInt16)stream;
        declaration[0].Offset = (RwUInt16)vertexStreams[stream].stride;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;
        declarationIndex = 1;
        vertexStreams[stream].stride = sizeof(RwV3d);
        vertexStreams[stream].geometryFlags = rpGEOMETRYLOCKVERTICES;

        /* Normals */
        if (flags & rxGEOMETRY_NORMALS)
        {
            stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICNORMALS) ? 0 : (numStreams - 1);
            declaration[declarationIndex].Stream = (RwUInt16)stream;
            declaration[declarationIndex].Offset = (RwUInt16)vertexStreams[stream].stride;
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N)
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                vertexStreams[stream].stride += sizeof(RwUInt32);
            }
            else
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
                vertexStreams[stream].stride += sizeof(RwV3d);
            }
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_NORMAL;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            vertexStreams[stream].geometryFlags |= rpGEOMETRYLOCKNORMALS;
        }

        /* Pre-lighting */
        if (flags & rxGEOMETRY_PRELIT)
        {
            stream = (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT) ? 0 : (numStreams - 1);
            declaration[declarationIndex].Stream = (RwUInt16)stream;
            declaration[declarationIndex].Offset = (RwUInt16)vertexStreams[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_COLOR;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            vertexStreams[stream].stride += sizeof(RwRGBA);
            vertexStreams[stream].geometryFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        /* Texture coordinates */
        for (i = 0; i < numTexCoords; i++)
        {
            stream = (usageFlags & (rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS1 << i)) ? 0 : (numStreams - 1);
            declaration[declarationIndex].Stream = (RwUInt16)stream;
            declaration[declarationIndex].Offset = (RwUInt16)vertexStreams[stream].stride;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT2;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = (RwUInt8)i;
            declarationIndex++;
            vertexStreams[stream].stride += sizeof(RwTexCoords);
            vertexStreams[stream].geometryFlags |= (rpGEOMETRYLOCKTEXCOORDS1 << i);
        }

        /* Tangents */
        if ((usageFlags & rpD3D9GEOMETRYUSAGE_CREATETANGENTS) && numTexCoords > 0)
        {
            stream = (usageFlags & (rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS | rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDSALL)) ?
                     0 : (numStreams - 1);
            declaration[declarationIndex].Stream = (RwUInt16)stream;
            declaration[declarationIndex].Offset = (RwUInt16)vertexStreams[stream].stride;
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N)
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_DEC3N;
                vertexStreams[stream].stride += sizeof(RwUInt32);
            }
            else
            {
                declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
                vertexStreams[stream].stride += sizeof(RwV3d);
            }
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TANGENT;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
        }

        /* Drop the streams nothing went in */
        while (numStreams > 1 && resEntryHeader->vertexStream[numStreams - 1].stride == 0)
        {
            numStreams--;
        }

        qsort(declaration, declarationIndex, sizeof(D3DVERTEXELEMENT9), D3D9VertexElementSortCB);

        declaration[declarationIndex].Stream = 0xff;
        declaration[declarationIndex].Offset = 0;
        declaration[declarationIndex].Type = D3DDECLTYPE_UNUSED;
        declaration[declarationIndex].Method = 0;
        declaration[declarationIndex].Usage = 0;
        declaration[declarationIndex].UsageIndex = 0;

        RwD3D9CreateVertexDeclaration(declaration, &(resEntryHeader->vertexDeclaration));

        /* Create the vertex buffers */
        for (i = 0; i < numStreams; i++)
        {
            RwUInt32 vbSize;
            RwBool created;
            RwBool managed;

            vertexStream = &(resEntryHeader->vertexStream[i]);

            vbSize = vertexStream->stride * resEntryHeader->totalNumVertex;

            if (dynamic && (i == 0 || !(_RwD3D9DeviceCaps.DevCaps2 & D3DDEVCAPS2_STREAMOFFSET)))
            {
                managed = FALSE;
            }
            else
            {
                managed = TRUE;
            }

            if (managed)
            {
                vertexStream->managed = TRUE;

                created = RwD3D9CreateVertexBuffer(vertexStream->stride, vbSize, &vertexStream->vertexBuffer,
                                                   &vertexStream->offset);
            }
            else
            {
                vertexStream->managed = FALSE;

                created = RwD3D9DynamicVertexBufferCreate(vbSize, &vertexStream->vertexBuffer);
            }

            if (!created)
            {
                return FALSE;
            }
        }

        /* Fix the base index */
        if (numStreams > 1)
        {
            RwUInt32 numMeshes;
            RxD3D9InstanceData *instancedData;

            if (_RwD3D9DeviceCaps.DevCaps2 & D3DDEVCAPS2_STREAMOFFSET)
            {
                resEntryHeader->useOffsets = TRUE;
            }

            numMeshes = resEntryHeader->numMeshes;
            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            do
            {
                instancedData->baseIndex = instancedData->minVert;

                instancedData++;
            }
            while (--numMeshes);
        }
        else
        {
            RwUInt32 numMeshes;
            RxD3D9InstanceData *instancedData;

            resEntryHeader->useOffsets = FALSE;

            numMeshes = resEntryHeader->numMeshes;
            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            do
            {
                instancedData->baseIndex = instancedData->minVert +
                                           (resEntryHeader->vertexStream[0].offset /
                                            resEntryHeader->vertexStream[0].stride);

                instancedData++;
            }
            while (--numMeshes);
        }
    }
    else
    {
        IDirect3DVertexDeclaration9_GetDeclaration((LPDIRECT3DVERTEXDECLARATION9)resEntryHeader->vertexDeclaration,
                                                   declaration, &i);

        /* Count the streams */
        numStreams = 0;
        i = 0;
        while (declaration[i].Type != D3DDECLTYPE_UNUSED)
        {
            if (declaration[i].Stream >= numStreams)
            {
                numStreams = declaration[i].Stream + 1;
            }

            i++;
        }
    }

    /* Lock the vertex buffers */
    for (i = 0; i < RWD3D9_MAX_VERTEX_STREAMS; i++)
    {
        lockedVertexBuffer[i] = NULL;
    }

    if (!reinstance)
    {
        lockedSinceLastInst = rpGEOMETRYLOCKALL;

        for (i = 0; i < numStreams; i++)
        {
            vertexStream = &(resEntryHeader->vertexStream[i]);

            IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer, vertexStream->offset,
                                        vertexStream->stride * resEntryHeader->totalNumVertex,
                                        (void **)&lockedVertexBuffer[i], D3DLOCK_NOSYSLOCK);
        }
    }
    else
    {
        lockedSinceLastInst = geometry->lockedSinceLastInst;

        for (i = 0; i < numStreams; i++)
        {
            vertexStream = &(resEntryHeader->vertexStream[i]);

            if (lockedSinceLastInst == rpGEOMETRYLOCKALL || (vertexStream->geometryFlags & lockedSinceLastInst))
            {
                const RwUInt32 vbSize = vertexStream->stride * resEntryHeader->totalNumVertex;

                if (vertexStream->managed)
                {
                    IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer,
                                                vertexStream->offset, vbSize, (void **)&lockedVertexBuffer[i],
                                                D3DLOCK_NOSYSLOCK);
                }
                else
                {
                    /* The SDK object stores this back to lockedSinceLastInst's own slot (as the skin's reinstance
                       does), not to usageFlags' */
                    lockedSinceLastInst |= vertexStream->geometryFlags;

                    IDirect3DVertexBuffer9_Lock((LPDIRECT3DVERTEXBUFFER9)vertexStream->vertexBuffer,
                                                vertexStream->offset, vbSize, (void **)&lockedVertexBuffer[i],
                                                D3DLOCK_NOSYSLOCK | D3DLOCK_DISCARD);
                }
            }
        }
    }

    /* Positions and normals */
    if (geometry->numMorphTargets != 1)
    {
        startMorphTarget = atomic->interpolator.startMorphTarget;
        endMorphTarget = atomic->interpolator.endMorphTarget;

        if (startMorphTarget >= geometry->numMorphTargets || endMorphTarget >= geometry->numMorphTargets)
        {
            /* The SDK object zeroes the end (ecx) before the start (edx) here, which the chained assignment gives,
               as RW writes paired zeroes (RwCameraCreate's viewOffset, in bacamera.c and Android's bacamera.cpp:631).
               Two statements, end first, match as well; start first doesn't (fm6) */
            startMorphTarget = endMorphTarget = 0;
        }

        scale = atomic->interpolator.position * atomic->interpolator.recipTime;
    }
    else
    {
        startMorphTarget = 0;
        endMorphTarget = 0;
    }

    if (startMorphTarget != endMorphTarget && scale != 0.0f)
    {
        RwUInt32 n;

        startVerts = geometry->morphTarget[startMorphTarget].verts;
        endVerts = geometry->morphTarget[endMorphTarget].verts;

        n = 0;
        while (declaration[n].Usage != D3DDECLUSAGE_POSITION || declaration[n].UsageIndex != 0)
        {
            n++;
        }

        _rpD3D9VertexDeclarationInstV3dMorph(declaration[n].Type,
                                             lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                             startVerts, endVerts, scale, resEntryHeader->totalNumVertex,
                                             resEntryHeader->vertexStream[declaration[n].Stream].stride);

        if (flags & rxGEOMETRY_NORMALS)
        {
            const RwV3d *startNormals = geometry->morphTarget[startMorphTarget].normals;
            const RwV3d *endNormals = geometry->morphTarget[endMorphTarget].normals;

            n = 0;
            while (declaration[n].Usage != D3DDECLUSAGE_NORMAL || declaration[n].UsageIndex != 0)
            {
                n++;
            }

            _rpD3D9VertexDeclarationInstV3dMorph(declaration[n].Type,
                                                 lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                                 startNormals, endNormals, scale,
                                                 resEntryHeader->totalNumVertex,
                                                 resEntryHeader->vertexStream[declaration[n].Stream].stride);
        }
    }
    else
    {
        if (lockedSinceLastInst & rpGEOMETRYLOCKVERTICES)
        {
            const RwV3d *verts = geometry->morphTarget[startMorphTarget].verts;
            RwUInt32 n;

            n = 0;
            while (declaration[n].Usage != D3DDECLUSAGE_POSITION || declaration[n].UsageIndex != 0)
            {
                n++;
            }

            _rpD3D9VertexDeclarationInstV3d(declaration[n].Type,
                                            lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                            verts, resEntryHeader->totalNumVertex,
                                            resEntryHeader->vertexStream[declaration[n].Stream].stride);
        }

        if ((flags & rxGEOMETRY_NORMALS) && (lockedSinceLastInst & rpGEOMETRYLOCKNORMALS))
        {
            const RwV3d *normals = geometry->morphTarget[startMorphTarget].normals;
            RwUInt32 n;

            n = 0;
            while (declaration[n].Usage != D3DDECLUSAGE_NORMAL || declaration[n].UsageIndex != 0)
            {
                n++;
            }

            _rpD3D9VertexDeclarationInstV3d(declaration[n].Type,
                                            lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                            normals, resEntryHeader->totalNumVertex,
                                            resEntryHeader->vertexStream[declaration[n].Stream].stride);
        }
    }

    /* Pre-lighting */
    if (flags & rxGEOMETRY_PRELIT)
    {
        if (lockedSinceLastInst & rpGEOMETRYLOCKPRELIGHT)
        {
            const RwRGBA *color;
            RwUInt32 stride, numMeshes, n;
            RxD3D9InstanceData *instancedData;

            n = 0;
            while (declaration[n].Usage != D3DDECLUSAGE_COLOR || declaration[n].UsageIndex != 0)
            {
                n++;
            }

            color = geometry->preLitLum;
            stride = resEntryHeader->vertexStream[declaration[n].Stream].stride;

            numMeshes = resEntryHeader->numMeshes;
            instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
            do
            {
                instancedData->vertexAlpha =
                    _rpD3D9VertexDeclarationInstColor(lockedVertexBuffer[declaration[n].Stream] +
                                                      declaration[n].Offset + instancedData->minVert * stride,
                                                      color + instancedData->minVert,
                                                      instancedData->numVertices, stride);

                instancedData++;
            }
            while (--numMeshes);
        }
    }
    else if (!reinstance)
    {
        RwUInt32 numMeshes;
        RxD3D9InstanceData *instancedData;

        numMeshes = resEntryHeader->numMeshes;
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        do
        {
            instancedData->vertexAlpha = FALSE;

            instancedData++;
        }
        while (--numMeshes);
    }

    /* Texture coordinates */
    if (numTexCoords && (lockedSinceLastInst & rpGEOMETRYLOCKTEXCOORDSALL))
    {
        RwUInt32 n, texCoordSet;

        for (texCoordSet = 0; texCoordSet < numTexCoords; texCoordSet++)
        {
            if (lockedSinceLastInst & (rpGEOMETRYLOCKTEXCOORDS1 << texCoordSet))
            {
                const RwTexCoords *texCoords = geometry->texCoords[texCoordSet];

                n = 0;
                while (declaration[n].Usage != D3DDECLUSAGE_TEXCOORD || declaration[n].UsageIndex != texCoordSet)
                {
                    n++;
                }

                _rpD3D9VertexDeclarationInstV2d(declaration[n].Type,
                                                lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                                (const RwV2d *)texCoords, resEntryHeader->totalNumVertex,
                                                resEntryHeader->vertexStream[declaration[n].Stream].stride);
            }
        }
    }

    /* Tangents */
    if ((usageFlags & rpD3D9GEOMETRYUSAGE_CREATETANGENTS) && numTexCoords > 0 &&
        (lockedSinceLastInst & (rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKTEXCOORDSALL)))
    {
        RwUInt32 n;

        n = 0;
        while (declaration[n].Usage != D3DDECLUSAGE_TANGENT || declaration[n].UsageIndex != 0)
        {
            n++;
        }

        _rpD3D9VertexDeclarationInstTangent(declaration[n].Type,
                                            lockedVertexBuffer[declaration[n].Stream] + declaration[n].Offset,
                                            geometry->morphTarget[startMorphTarget].verts,
                                            geometry->texCoords[numTexCoords - 1], resEntryHeader,
                                            resEntryHeader->vertexStream[declaration[n].Stream].stride);
    }

    /* Unlock the vertex buffers */
    for (i = 0; i < numStreams; i++)
    {
        if (lockedVertexBuffer[i] != NULL)
        {
            IDirect3DVertexBuffer9_Unlock((LPDIRECT3DVERTEXBUFFER9)resEntryHeader->vertexStream[i].vertexBuffer);
        }
    }

    return TRUE;
}

/* Static, as in the SDK's object: D3D9AtomicDefaultInstanceCallback, its only user, is compiled in the matching build */
static int
D3D9VertexElementSortCB(const void *pA, const void *pB)
{
    const D3DVERTEXELEMENT9 *a = (const D3DVERTEXELEMENT9 *)pA;
    const D3DVERTEXELEMENT9 *b = (const D3DVERTEXELEMENT9 *)pB;
    int diff;

    diff = a->Stream - b->Stream;
    if (diff == 0)
    {
        diff = a->Offset - b->Offset;
    }

    return diff;
}

static RwBool
D3D9AtomicDefaultReinstanceCallback(void *object, RwResEntry *resEntry,
                                    RxD3D9AllInOneInstanceCallBack instanceCallback)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);

    if (RpGeometryGetNumMorphTargets(geometry) != 1)
    {
        /* Morphing: the positions and normals change whenever the interpolation does */
        if ((atomic->interpolator.flags & rpINTERPOLATORDIRTYINSTANCE) || geometry->lockedSinceLastInst)
        {
            const RwUInt32 lockedSinceLastInst = geometry->lockedSinceLastInst;

            geometry->lockedSinceLastInst |= (rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS);

            D3D9AtomicDefaultInstanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE);

            geometry->lockedSinceLastInst = (RwUInt16)lockedSinceLastInst;
        }
    }
    else if (instanceCallback)
    {
        if (!instanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE))
        {
            return FALSE;
        }
    }

    return TRUE;
}

RxNodeDefinition *
RxNodeDefinitionGetD3D9AtomicAllInOne(void)
{
    static RwChar _AtomicInstance_csl[] = "nodeD3D9AtomicAllInOne.csl";

    static RxNodeDefinition nodeD3D9AtomicAllInOneCSL = {
        _AtomicInstance_csl,             /* Name */
        {                                /* Nodemethods */
         D3D9AtomicAllInOneNode,         /* +-- nodebody */
         NULL,                           /* +-- nodeinit */
         NULL,                           /* +-- nodeterm */
         D3D9AtomicAllInOnePipelineInit, /* +-- pipelinenodeinit */
         NULL,                           /* +-- pipelineNodeTerm */
         NULL,                           /* +-- pipelineNodeConfig */
         NULL},                          /* +-- configMsgHandler */
        {                                /* Io */
         0,                              /* +-- NumClustersOfInterest */
         NULL,                           /* +-- ClustersOfInterest */
         NULL,                           /* +-- InputRequirements */
         0,                              /* +-- NumOutputs */
         NULL},                          /* +-- Outputs */
        sizeof(_rxD3D9InstanceNodeData), /* PipelineNodePrivateDataSize */
        rxNODEDEFCONST,                  /* editable */
        0                                /* inPipes */
    };

    return &nodeD3D9AtomicAllInOneCSL;
}

/* The vertex shader all-in-one node: D3D9AtomicAllInOneNode's instancing with
   _rxD3D9VertexShaderWorldSectorAllInOneNode's rendering, written from the asm. What its code shows (rw4, 2026-11-13):
   the morphing arm keeps the geometry's lock flags in a 32-bit local (mov edi, eax; and edi, 0FFFFh, over the atomic's
   register, which is loaded again after the callback); with a 16-bit one VC6 reads the flags into di from the start,
   keeps the atomic elsewhere and lays the plain callback's path out in line. The descriptors are declared with the
   function's locals, as the sector node's are (declared in the rendering block they share self's dead argument slot
   with geomFlags, which the original keeps in the last material colour's slot), and the morphing coefficient's byte
   ahead of the fog range's (their slots) */
RwBool
_rxD3D9VertexShaderAtomicAllInOneNode(RxPipelineNode *self, const RxPipelineNodeParam *params)
{
    _rxD3D9VertexShaderInstanceNodeData *privateData;
    RpAtomic *atomic;
    RpGeometry *geometry;
    RpMeshHeader *meshHeader;
    RwResEntry *resEntry;
    RwUInt32 geomFlags;
    _rpD3D9VertexShaderDescriptor desc;
    _rpD3D9VertexShaderDispatchDescriptor dispatch;
    RwReal lastAmbient = 1.0f;
    RwReal lastDiffuse = 1.0f;
    RwUInt8 lastOffsetMaterialColor = ALLINONENOOFFSET;
    RwUInt8 lastOffsetMorphingCoef = ALLINONENOOFFSET;
    RwUInt8 lastOffsetFogRange = ALLINONENOOFFSET;

    privateData = (_rxD3D9VertexShaderInstanceNodeData *)self->privateData;
    atomic = (RpAtomic *)RxPipelineNodeParamGetData(params);
    geometry = RpAtomicGetGeometry(atomic);

    /* If there aren't any vertices or meshes there's nothing to render */
    if (geometry->numVertices > 0)
    {
        meshHeader = geometry->mesh;
        if (meshHeader->numMeshes > 0)
        {
            /* If the meshes have changed we should re-instance */
            if (RpGeometryGetNumMorphTargets(geometry) != 1)
            {
                resEntry = atomic->repEntry;
            }
            else
            {
                resEntry = geometry->repEntry;
            }

            if (resEntry)
            {
                RxD3D9ResEntryHeader *resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

                if (resEntryHeader->serialNumber != meshHeader->serialNum)
                {
                    /* Destroy resources to force reinstance */
                    RwResourcesFreeResEntry(resEntry);
                }
            }

            geomFlags = RpGeometryGetFlags(geometry);

            if (!(geomFlags & rpGEOMETRYNATIVE))
            {
                if (RpGeometryGetNumMorphTargets(geometry) != 1)
                {
                    resEntry = atomic->repEntry;
                }
                else
                {
                    resEntry = geometry->repEntry;
                }

                if (resEntry)
                {
                    RxD3D9ResEntryHeader *resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

                    if (resEntryHeader->serialNumber != meshHeader->serialNum)
                    {
                        /* Destroy resources to force reinstance */
                        RwResourcesFreeResEntry(resEntry);
                        resEntry = NULL;
                    }
                }

                if (resEntry)
                {
                    RxD3D9ResEntryHeader *resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

                    /* We have a resEntry so use it */
                    if (geometry->lockedSinceLastInst || RpGeometryGetNumMorphTargets(geometry) != 1)
                    {
                        if (RpGeometryGetNumMorphTargets(geometry) != 1)
                        {
                            /* A morphing atomic reinstances its positions and normals when it's moved on */
                            if ((atomic->interpolator.flags & rpINTERPOLATORDIRTYINSTANCE) ||
                                geometry->lockedSinceLastInst)
                            {
                                const RwUInt32 lockedSinceLastInst = geometry->lockedSinceLastInst;

                                geometry->lockedSinceLastInst |= (rpGEOMETRYLOCKVERTICES | rpGEOMETRYLOCKNORMALS);

                                privateData->instanceCallback(atomic, resEntryHeader, TRUE);

                                geometry->lockedSinceLastInst = (RwUInt16)lockedSinceLastInst;
                            }
                        }
                        else if (privateData->instanceCallback)
                        {
                            if (!privateData->instanceCallback(atomic, resEntryHeader, TRUE))
                            {
                                RwResourcesFreeResEntry(resEntry);

                                return FALSE;
                            }
                        }

                        /* The geometry is up to date */
                        atomic->interpolator.flags &= ~rpINTERPOLATORDIRTYINSTANCE;
                        geometry->lockedSinceLastInst = 0;
                    }

                    RwResourcesUseResEntry(resEntry);
                }
                else
                {
                    void *owner;
                    RwResEntry **resEntryPointer;

                    /* The mesh header is read from the geometry again: the original loads geometry->mesh into edx
                       here although ebx still holds it from the top (#1926) */
                    meshHeader = geometry->mesh;
                    if (RpGeometryGetNumMorphTargets(geometry) != 1)
                    {
                        owner = (void *)atomic;
                        resEntryPointer = &atomic->repEntry;
                    }
                    else
                    {
                        owner = (void *)geometry;
                        resEntryPointer = &geometry->repEntry;
                    }

                    /* Create vertex buffers and instance */
                    resEntry = _rxD3D9Instance(atomic, owner, rpATOMIC, resEntryPointer, meshHeader,
                                               privateData->instanceCallback,
                                               (geomFlags & rpGEOMETRYNATIVEINSTANCE) != 0);
                    if (!resEntry)
                    {
                        return FALSE;
                    }

                    /* The geometry is up to date */
                    geometry->lockedSinceLastInst = 0;
                }
            }
            else
            {
                resEntry = geometry->repEntry;
            }

            /* Native instancing only instances: there's nothing to render */
            if (!(geomFlags & rpGEOMETRYNATIVEINSTANCE))
            {
                RxD3D9ResEntryHeader *resEntryHeader;
                RxD3D9InstanceData *instancedData;
                RwV4d *shaderConstantPtr;
                RwUInt32 numMeshes;
                RwUInt32 lastMaterialColor;

                privateData->beginCallback(atomic, rpATOMIC, &desc);

                RwD3D9SetRenderState(D3DRS_CLIPPING, TRUE);

                _rwD3D9VSSetActiveWorldMatrix(RwFrameGetLTM(RpAtomicGetFrame(atomic)));

                _rwD3D9VSGetComposedTransformMatrix(_rxD3D9VertexShaderConstants);

                shaderConstantPtr =
                    privateData->lightingCallback(atomic, rpATOMIC,
                                                  _rxD3D9VertexShaderConstants + RWD3D9VSCONST_AMBIENT_OFFSET, &desc);

                /* Too many constants: drop lights, then the fog, until they fit */
                while (_rpD3D9GetNumConstantsUsed(&desc) > _rwD3D9VertexShaderMaxConstants - ALLINONERESERVEDCONSTANTS)
                {
                    if (desc.numSpotLights)
                    {
                        desc.numSpotLights--;
                    }
                    else if (desc.numPointLights)
                    {
                        desc.numPointLights--;
                    }
                    else if (desc.numDirectionalLights)
                    {
                        desc.numDirectionalLights--;
                    }
                    else if (desc.fogMode)
                    {
                        desc.fogMode = rwD3D9VERTEXSHADERFOG_NONE;
                    }
                    else
                    {
                        break;
                    }
                }

                RwD3D9SetVertexShaderConstant(0, _rxD3D9VertexShaderConstants,
                                              (RwUInt32)(shaderConstantPtr - _rxD3D9VertexShaderConstants));

                resEntryHeader = (RxD3D9ResEntryHeader *)(resEntry + 1);

                /* Set the index buffer */
                if (resEntryHeader->indexBuffer != NULL)
                {
                    RwD3D9SetIndices(resEntryHeader->indexBuffer);
                }

                /* Set the streams */
                _rwD3D9SetStreams(resEntryHeader->vertexStream, resEntryHeader->useOffsets);

                /* Vertex Declaration */
                RwD3D9SetVertexDeclaration(resEntryHeader->vertexDeclaration);

                /* Get the instanced data */
                instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

                lastMaterialColor = *((const RwUInt32 *)&instancedData->material->color);

                numMeshes = resEntryHeader->numMeshes;
                while (numMeshes--)
                {
                    const RpMaterial *material = instancedData->material;
                    const RwRGBA *color = &material->color;

                    if (color->alpha != 0xff || instancedData->vertexAlpha)
                    {
                        _rwD3D9RenderStateVertexAlphaEnable(TRUE);
                    }
                    else
                    {
                        _rwD3D9RenderStateVertexAlphaEnable(FALSE);
                    }

                    instancedData->vertexShader = privateData->getMaterialShaderCallback(material, &desc, &dispatch);

                    if (*(const RwUInt32 *)&lastAmbient != *(const RwUInt32 *)&material->surfaceProps.ambient ||
                        *(const RwUInt32 *)&lastDiffuse != *(const RwUInt32 *)&material->surfaceProps.diffuse)
                    {
                        _rpD3D9VertexShaderUpdateLightsColors(_rxD3D9VertexShaderConstants + RWD3D9VSCONST_AMBIENT_OFFSET,
                                                              &desc, material->surfaceProps.ambient / lastAmbient,
                                                              material->surfaceProps.diffuse / lastDiffuse);

                        lastAmbient = material->surfaceProps.ambient;
                        lastDiffuse = material->surfaceProps.diffuse;
                    }

                    if (lastOffsetMaterialColor != dispatch.offsetMaterialColor ||
                        lastMaterialColor != *((const RwUInt32 *)color))
                    {
                        lastOffsetMaterialColor = dispatch.offsetMaterialColor;
                        lastMaterialColor = *((const RwUInt32 *)color);

                        _rpD3D9VertexShaderUpdateMaterialColor(color, &dispatch);
                    }

                    if (lastOffsetFogRange != dispatch.offsetFogRange)
                    {
                        lastOffsetFogRange = dispatch.offsetFogRange;

                        _rpD3D9VertexShaderUpdateFogData(&desc, &dispatch);
                    }

                    if (lastOffsetMorphingCoef != dispatch.offsetMorphingCoef)
                    {
                        lastOffsetMorphingCoef = dispatch.offsetMorphingCoef;

                        _rpD3D9VertexShaderUpdateMorphingCoef(atomic->interpolator.position *
                                                                  atomic->interpolator.recipTime,
                                                              &dispatch);
                    }

                    privateData->meshRenderCallback(resEntryHeader, instancedData, &desc, &dispatch);

                    instancedData->vertexShader = NULL;

                    instancedData++;
                }

                privateData->endCallback(atomic, rpATOMIC, &desc);
            }
        }
    }

    return TRUE;
}
