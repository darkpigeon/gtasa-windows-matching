#include <rwcore.h>
#include <rpworld.h>

#include <stddef.h>
#include <string.h>

/* Android's baclump.cpp's includes, in its order, those of them this tree has (babincam.h, babinfrm.h, batypehf.h,
   balibtyp.h and batype.h it doesn't yet). What they declare ahead of the TKLists is what lets DestroyClumpLight and
   DestroyClumpCamera sit at Android's place with RpClumpClone matching (fmc2, #3856, swept it at 21 to 44 mod 64).
   With bageomet.h and p2core.h here and the module's open and close functions in baclump.h and bamatrix.h,
   RpClumpClone's room is -10..+13; baresour.h, which this file doesn't use, is left out, as with it RpClumpClone
   differs (rwm) */
#include "baclump.h"
#include "bageomet.h"
#include "balight.h"
#include "baworobj.h"
#include "../src/bacamera.h"
#include "../src/baframe.h"
#include "../src/pipe/p2/bapipe.h"
#include "../src/pipe/p2/p2core.h"
#include "../src/plcore/babinary.h"
#include "../src/plcore/baerr.h"
#include "../src/plcore/bamatrix.h"
#include "../src/plcore/bamemory.h"
#include "../src/plcore/bastream.h"
#include "../src/plcore/batkreg.h"
#include "../src/plcore/bavector.h"
/* RWERROR: rpdbgerr.h's release one, with the world plugin's ID from this folder's rpplugin.h, in place of baerr.h's
   (the core's) */
#undef RWERROR
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/baclump.c#1 $";

/* The clump extensions of cameras and lights: libGTASA's DWARF declares the two types here, ahead of the file's
   statics (decl_lines 96-107), and the functions' locals as cameraExt and lightExt (const in the getters and the
   destroy callbacks); the macros are Android's baclump.cpp's */
typedef struct RpClumpCameraExt RpClumpCameraExt;

struct RpClumpCameraExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

typedef struct RpClumpLightExt RpClumpLightExt;

struct RpClumpLightExt
{
    RpClump *clump;
    RwLLLink inClumpLink;
};

#define RPCLUMPLIGHTEXTFROMLIGHT(light) ((RpClumpLightExt *)((RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPLIGHTFROMCLUMPLIGHTEXT(ext) ((RpLight *)((RwUInt8 *)(ext) - _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCAMERA(camera) ((RpClumpCameraExt *)((RwUInt8 *)(camera) + _rpClumpCameraExtOffset))
#define RPCAMERAFROMCLUMPCAMERAEXT(ext) ((RwCamera *)((RwUInt8 *)(ext) - _rpClumpCameraExtOffset))
#define RPCLUMPLIGHTEXTFROMCONSTLIGHT(light) \
    ((const RpClumpLightExt *)((const RwUInt8 *)(light) + _rpClumpLightExtOffset))
#define RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera) \
    ((const RpClumpCameraExt *)((const RwUInt8 *)(camera) + _rpClumpCameraExtOffset))

/* Declared in baclump.cpp in libGTASA's DWARF (decl_lines 110-140), as the extension types above; Android's header has
   them */
typedef struct rpGeometryList rpGeometryList;

struct rpGeometryList
{
    RpGeometry **geometries;
    RwInt32 numGeoms;
};

typedef struct RpClumpCloneStatus RpClumpCloneStatus;

struct RpClumpCloneStatus
{
    RpClump *oldClump;
    RpClump *newClump;
    RwBool success;
};

typedef struct RpClumpStreamWriteStatus RpClumpStreamWriteStatus;

struct RpClumpStreamWriteStatus
{
    RwStream *stream;
    rwFrameList fl;
    rpGeometryList gl;
    RwBool success;
};

typedef struct rpAtomicBinary _rpAtomicBinary;

struct rpAtomicBinary
{
    RwInt32 frameIndex;
    RwInt32 geomIndex;
    RwInt32 flags;
    RwInt32 unused;
};

/* what an atomic streams besides its geometry's chunk and its plugins' data: its struct chunk (the header and
   _rpAtomicBinary) and one more chunk's header (0x28) */
#define rpATOMICSTREAMSTRUCTSIZE \
    (rwCHUNKHEADERSIZE + sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE)  /* real name unknown */

/* The file's .data (8d624c-8d628c: these two and the free lists' parameters below), the SDK's values (sizeof(RpAtomic)
 * and sizeof(RpClump) are the original's 0x70 and 0x2c). Declared in libGTASA's DWARF order: the plugin registries,
 * the extension offsets and the module (decl_lines 183-202) come ahead of the rights' statics (254-255) */
RwPluginRegistry atomicTKList = {sizeof(RpAtomic), sizeof(RpAtomic), 0, 0, NULL, NULL};
RwPluginRegistry clumpTKList = {sizeof(RpClump), sizeof(RpClump), 0, 0, NULL, NULL};

/* Set to 0: the original's .bss has the two after the file's other statics, in this order (c924d8, c924dc), which VC6
   gives only to statics with an initialiser (see docs/decompiling.md's RenderWare .bss) */
static RwInt32 _rpClumpCameraExtOffset = 0;
static RwInt32 _rpClumpLightExtOffset = 0;

/* The clump module (its globals' type, rpClumpGlobals, is baclump.h's) */
static RwModuleInfo clumpModule;

#define RWCLUMPGLOBAL(var) (RWPLUGINOFFSET(rpClumpGlobals, RwEngineInstance, clumpModule.globalsOffset)->var)

/* The atomic's rights to render, as the SDK's world/baclump.c (rpworld.lib's baclump.obj has the game's bytes) and
   Android's baclump.cpp write them */

static RwUInt32 lastSeenRightsPluginId;

static RwUInt32 lastSeenExtraData;

/* The functions are defined in Android's baclump.cpp's order, which libGTASA's DWARF lines confirm: the statics first,
   then the rest. VC6 emits a static only after the first function that needs it out of line, so this gives the RW 3.6
   SDK's baclump.obj its function order (AtomicDefaultRenderCallBack 4th), which the original has from 749120, and the
   order its undefined names are asked for in, which sets the order LINK 7.0 pulls rwcore's members in (bapipe,
   baresour, batkreg, baerr, batkbin, babincam; #3752). The types are declared ahead of the TKLists, at libGTASA's
   decl_lines (110-140). */
static void ClumpTidyDestroyClump(void *object, void *data)
{
    RpClumpDestroy((RpClump *)object);
}

static void ClumpTidyDestroyAtomic(void *object, void *data)
{
    RpAtomicDestroy((RpAtomic *)object);
}

RwStream *_rpReadAtomicRights(RwStream *s, RwInt32 len, void *obj, RwInt32 off, RwInt32 size)
{
    if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenRightsPluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (len == sizeof(RwInt32) * 2)
    {
        if (!RwStreamReadInt32(s, (RwInt32 *)&lastSeenExtraData, sizeof(RwInt32)))
        {
            return NULL;
        }
    }

    return s;
}

RwStream *_rpWriteAtomicRights(RwStream *s, RwInt32 len, const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (!RwStreamWriteInt32(s, (RwInt32 *)&at->pipeline->pluginId, sizeof(RwInt32)))
    {
        return NULL;
    }

    if (!RwStreamWriteInt32(s, (RwInt32 *)&at->pipeline->pluginData, sizeof(RwInt32)))
    {
        return NULL;
    }

    return s;
}

RwInt32 _rpSizeAtomicRights(const void *obj, RwInt32 off, RwInt32 size)
{
    const RpAtomic *at = (const RpAtomic *)obj;

    if (at->pipeline && at->pipeline->pluginId)
    {
        return sizeof(RwInt32) * 2;
    }

    return 0;
}

/* CountAtomic and CountCamera have CountLight's code, which is the one copy in the game (74ae40): the linker folds them */
static RpAtomic *CountAtomic(RpAtomic *atomic, void *pData)
{
    (*(RwInt32 *)pData)++;

    return atomic;
}

static RpLight *CountLight(RpLight *light, void *pData)
{
    (*(RwInt32 *)pData)++;

    return light;
}

static RwCamera *CountCamera(RwCamera *camera, void *pData)
{
    (*(RwInt32 *)pData)++;

    return camera;
}

/* Reversed from this binary, with names of statics from the SDK's baclump.obj */

void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic);
static RpClump *ClumpCallBack(RpClump *clump, void *data);

static RwObjectHasFrame *AtomicSync(RwObjectHasFrame *object)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpInterpolator *interpolator = &atomic->interpolator;

    if (interpolator->flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return object;
}


RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic)
{
    RxPipeline *pipeline = atomic->pipeline;

    if (!pipeline)
    {
        pipeline = RXPIPELINEGLOBAL(currentAtomicPipeline);
    }

    if (RxPipelineExecute(pipeline, atomic, TRUE))
    {
        return atomic;
    }

    return NULL;
}

/* Always inlined in the original, so it has no address. A plain static, as Android has it: VC6 inlines it into its one
   caller and then runs out of budget for the second RpClumpDestroy as the original does (calling RpAtomicDestroy,
   DestroyClumpLight and RpClumpForAllCameras, and cross-jumping the first copy into it). With __forceinline (cl 13's
   need) VC6 inlined all three, 0x309 bytes against 0x250. */
static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClumpCloneStatus *cloneStatus = (RpClumpCloneStatus *)pData;
    RpAtomic *newAtomic;
    RwFrame *frame;

    newAtomic = RpAtomicClone(atomic);
    if (!newAtomic)
    {
        cloneStatus->success = FALSE;
        return NULL;
    }

    frame = RpAtomicGetFrame(atomic);
    if (!frame)
    {
        RpAtomicDestroy(newAtomic);
        RWERROR((E_RP_WORLD_ATOMICNOFRAME));
        return NULL;
    }

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(cloneStatus->newClump, newAtomic);

    return atomic;
}

static rpGeometryList *GeometryListDeinitialize(rpGeometryList *geomList)
{
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometryDestroy(geomList->geometries[i]);
    }

    if (geomList->geometries)
    {
        RwFree(geomList->geometries);
        geomList->geometries = NULL;
    }

    return geomList;
}

static RwBool GeometryListFindGeometry(const rpGeometryList *geomList, const RpGeometry *geom, RwInt32 *npIndex)
{
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        if (geomList->geometries[i] == geom)
        {
            if (npIndex)
            {
                *npIndex = i;
            }

            return TRUE;
        }
    }

    return FALSE;
}

static RwUInt32 GeometryListStreamGetSize(const rpGeometryList *geomList)
{
    RwUInt32 size = rwCHUNKHEADERSIZE + sizeof(RwInt32);
    RwInt32 i;

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        size += RpGeometryStreamGetSize(geom) + rwCHUNKHEADERSIZE;
    }

    return size;
}

static rpGeometryList *GeometryListInitialize(rpGeometryList *geomList, RpClump *clump)
{
    RwInt32 numGeoms;
    RpGeometry **fppCur;
    RwLLLink *cur;
    RwLLLink *end;

    numGeoms = RpClumpGetNumAtomics(clump);
    if (numGeoms > 0)
    {
        geomList->geometries = (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * numGeoms, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
        if (!geomList->geometries)
        {
            RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * numGeoms));
            return NULL;
        }
    }
    else
    {
        geomList->geometries = NULL;
    }

    geomList->numGeoms = 0;
    fppCur = geomList->geometries;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *apAtom = rwLLLinkGetData(cur, RpAtomic, inClumpLink);
        RpGeometry *geom = RpAtomicGetGeometry(apAtom);

        if (!GeometryListFindGeometry(geomList, geom, NULL))
        {
            _rpGeometryAddRef(geom);
            *fppCur = geom;
            fppCur++;
            geomList->numGeoms++;
        }

        cur = rwLLLinkGetNext(cur);
    }

    return geomList;
}

static const rpGeometryList *GeometryListStreamWrite(const rpGeometryList *geomList, RwStream *stream)
{
    RwInt32 gl;
    RwInt32 i;

    if (!RwStreamWriteChunkHeader(stream, rwID_GEOMETRYLIST, GeometryListStreamGetSize(geomList)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(RwInt32)))
    {
        return NULL;
    }

    gl = geomList->numGeoms;
    RwMemLittleEndian32(&gl, sizeof(gl));
    if (!RwStreamWrite(stream, &gl, sizeof(gl)))
    {
        return NULL;
    }

    for (i = 0; i < geomList->numGeoms; i++)
    {
        RpGeometry *geom = geomList->geometries[i];

        if (!RpGeometryStreamWrite(geom, stream))
        {
            return NULL;
        }
    }

    return geomList;
}


static rpGeometryList *GeometryListStreamRead(RwStream *stream, rpGeometryList *geomList)
{
    RwInt32 gl;
    RwInt32 i;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        if (RwStreamRead(stream, &gl, sizeof(gl)) != sizeof(gl))
        {
            return NULL;
        }

        RwMemNative32(&gl, sizeof(gl));

        geomList->numGeoms = 0;

        if (gl > 0)
        {
            geomList->geometries = (RpGeometry **)RwMalloc(sizeof(RpGeometry *) * gl, rwMEMHINTDUR_EVENT | rwID_GEOMETRY);
            if (!geomList->geometries)
            {
                RWERROR((E_RW_NOMEM, sizeof(RpGeometry *) * gl));
                return NULL;
            }
        }
        else
        {
            geomList->geometries = NULL;
        }

        for (i = 0; i < gl; i++)
        {
            if (!RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version))
            {
                GeometryListDeinitialize(geomList);
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                if (!(geomList->geometries[i] = RpGeometryStreamRead(stream)))
                {
                    GeometryListDeinitialize(geomList);
                    return NULL;
                }
            }
            else
            {
                GeometryListDeinitialize(geomList);
                return NULL;
            }

            geomList->numGeoms++;
        }

        return geomList;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

/* Named as this binary's label has it */
static void *ClumpInitCameraEx(void *object, RwInt32 offset, RwInt32 size)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(object);

    rwLLLinkInitialize(&cameraExt->inClumpLink);
    cameraExt->clump = NULL;

    return object;
}

static void *ClumpDeInitCameraExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static void *ClumpInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(object);

    rwLLLinkInitialize(&lightExt->inClumpLink);
    lightExt->clump = NULL;

    return object;
}

static void *ClumpDeInitLightExt(void *object, RwInt32 offset, RwInt32 size)
{
    return object;
}

static RpLight *DestroyClumpLight(RpLight *light, void *data)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    RpClumpRemoveLight(lightExt->clump, light);
    RpLightDestroy(light);

    return light;
}

static RwCamera *DestroyClumpCamera(RwCamera *camera, void *data)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    RpClumpRemoveCamera(cameraExt->clump, camera);
    RwCameraDestroy(camera);

    return camera;
}

static RpLight *ClumpLightStreamWrite(RpLight *light, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, RpLightGetFrame(light), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        RwStreamWriteInt32(status->stream, &frameIndex, sizeof(RwInt32)) && RpLightStreamWrite(light, status->stream))
    {
        return light;
    }

    status->success = FALSE;
    return NULL;
}

static RwCamera *ClumpCameraStreamWrite(RwCamera *camera, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    RwInt32 frameIndex;

    if (_rwFrameListFindFrame(&status->fl, RwCameraGetFrame(camera), &frameIndex) &&
        RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(RwInt32)) &&
        RwStreamWriteInt32(status->stream, &frameIndex, sizeof(RwInt32)) && RwCameraStreamWrite(camera, status->stream))
    {
        return camera;
    }

    status->success = FALSE;
    return NULL;
}

static RpLight *ClumpLightAddSize(RpLight *light, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rwCHUNKHEADERSIZE + sizeof(RwInt32);
    *size += RpLightStreamGetSize(light) + rwCHUNKHEADERSIZE;

    return light;
}

static RwCamera *ClumpCameraAddSize(RwCamera *camera, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rwCHUNKHEADERSIZE + sizeof(RwInt32);
    *size += RwCameraStreamGetSize(camera) + rwCHUNKHEADERSIZE;

    return camera;
}

static RpClump *ClumpCallBack(RpClump *clump, void *data)
{
    return clump;
}

static RpAtomic *DestroyClumpAtomic(RpAtomic *atomic, void *pData)
{
    RpAtomicDestroy(atomic);

    return atomic;
}

static RpAtomic *ClumpAtomicAddSize(RpAtomic *atomic, void *pData)
{
    RwUInt32 *size = (RwUInt32 *)pData;

    *size += rwCHUNKHEADERSIZE + sizeof(_rpAtomicBinary) + rwCHUNKHEADERSIZE;
    *size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return atomic;
}

static RpAtomic *ClumpAtomicStreamRead(RwStream *stream, rwFrameList *fl, rpGeometryList *gl);

static RpAtomic *ClumpAtomicStreamWrite(RpAtomic *atomic, void *pData)
{
    RpClumpStreamWriteStatus *status = (RpClumpStreamWriteStatus *)pData;
    _rpAtomicBinary a;

    if (!status->gl.numGeoms)
    {
        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, RpAtomicStreamGetSize(atomic)))
        {
            status->success = FALSE;
            return NULL;
        }
    }
    else
    {
        RwUInt32 size = _rwPluginRegistryGetSize(&atomicTKList, atomic) + rpATOMICSTREAMSTRUCTSIZE;

        if (!RwStreamWriteChunkHeader(status->stream, rwID_ATOMIC, size))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!RwStreamWriteChunkHeader(status->stream, rwID_STRUCT, sizeof(a)))
    {
        return NULL;
    }

    a.flags = RpAtomicGetFlags(atomic);
    a.unused = 0;

    if (status->fl.numFrames)
    {
        if (!_rwFrameListFindFrame(&status->fl, RpAtomicGetFrame(atomic), &a.frameIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (status->gl.numGeoms)
    {
        if (!GeometryListFindGeometry(&status->gl, RpAtomicGetGeometry(atomic), &a.geomIndex))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!RwStreamWrite(status->stream, &a, sizeof(a)))
    {
        status->success = FALSE;
        return NULL;
    }

    if (!status->gl.numGeoms)
    {
        if (!RpGeometryStreamWrite(atomic->geometry, status->stream))
        {
            status->success = FALSE;
            return NULL;
        }
    }

    if (!_rwPluginRegistryWriteDataChunks(&atomicTKList, status->stream, atomic))
    {
        status->success = FALSE;
        return NULL;
    }

    return atomic;
}

static RpAtomic *ClumpAtomicStreamRead(RwStream *stream, rwFrameList *fl, rpGeometryList *gl)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpAtomic *atom;
        _rpAtomicBinary a;
        RpGeometry *geom;

        memset(&a, 0, sizeof(a));
        if (size != RwStreamRead(stream, &a, size))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        RwMemNative32(&a, sizeof(a));

        atom = RpAtomicCreate();
        if (!atom)
        {
            return NULL;
        }

        RpAtomicSetFlags(atom, a.flags);

        if (fl->numFrames)
        {
            RpAtomicSetFrame(atom, fl->frames[a.frameIndex]);
        }

        if (gl->numGeoms)
        {
            RpAtomicSetGeometry(atom, gl->geometries[a.geomIndex], 0);
        }
        else
        {
            status = RwStreamFindChunk(stream, rwID_GEOMETRY, NULL, &version);
            if (!status)
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_READ));
                return NULL;
            }

            if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
            {
                geom = RpGeometryStreamRead(stream);
                if (!geom)
                {
                    RpAtomicDestroy(atom);
                    RWERROR((E_RW_READ));
                    return NULL;
                }

                RpAtomicSetGeometry(atom, geom, 0);
                RpGeometryDestroy(geom);
            }
            else
            {
                RpAtomicDestroy(atom);
                RWERROR((E_RW_BADVERSION));
                return NULL;
            }
        }

        lastSeenRightsPluginId = 0;
        lastSeenExtraData = 0;

        if (!_rwPluginRegistryReadDataChunks(&atomicTKList, stream, atom))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        if (lastSeenRightsPluginId)
        {
            _rwPluginRegistryInvokeRights(&atomicTKList, lastSeenRightsPluginId, atom, lastSeenExtraData);
        }

        return atom;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic)
{
    RpGeometry *geom;

    geom = RpAtomicGetGeometry(atomic);
    if (geom)
    {
        RpInterpolator *interpolator = &atomic->interpolator;

        if ((interpolator->startMorphTarget == interpolator->endMorphTarget) ||
            (interpolator->startMorphTarget >= geom->numMorphTargets) ||
            (interpolator->endMorphTarget >= geom->numMorphTargets))
        {
            if ((interpolator->startMorphTarget >= geom->numMorphTargets) ||
                (interpolator->endMorphTarget >= geom->numMorphTargets))
            {
                atomic->boundingSphere = geom->morphTarget[0].boundingSphere;
            }
            else
            {
                atomic->boundingSphere = geom->morphTarget[interpolator->startMorphTarget].boundingSphere;
            }
        }
        else
        {
            RpMorphTarget *startMorphTarget;
            RpMorphTarget *endMorphTarget;
            RwReal scale;

            scale = ((interpolator->recipTime) * (interpolator->position));
            startMorphTarget = &geom->morphTarget[interpolator->startMorphTarget];
            endMorphTarget = &geom->morphTarget[interpolator->endMorphTarget];

            /* the scale and radius bracketed as libGTASA's rows have them (#1877) */
            atomic->boundingSphere.radius =
                ( ( (endMorphTarget->boundingSphere.radius)
                     -
                     (startMorphTarget->boundingSphere.radius) ) * (scale) ) +
                startMorphTarget->boundingSphere.radius;

            RwV3dSub(&atomic->boundingSphere.center, &endMorphTarget->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
            RwV3dScale(&atomic->boundingSphere.center, &atomic->boundingSphere.center, scale);
            RwV3dAdd(&atomic->boundingSphere.center, &atomic->boundingSphere.center,
                     &startMorphTarget->boundingSphere.center);
        }

        interpolator->flags &= ~rpINTERPOLATORDIRTYSPHERE;

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }
}

const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic)
{
    RwMatrix *matrix;
    RwFrame *frame;

    frame = RpAtomicGetFrame(atomic);

    if (atomic->interpolator.flags & rpINTERPOLATORDIRTYSPHERE)
    {
        _rpAtomicResyncInterpolatedSphere(atomic);
    }

    if (RwFrameDirty(frame) || (rwObjectGetPrivateFlags(atomic) & rpATOMICPRIVATEWORLDBOUNDDIRTY))
    {
        RwReal atomicXScale2;
        RwReal atomicYScale2;
        RwReal atomicZScale2;
        RwReal atomicScale;
        RwReal atomicScale2;
        RwV3d *right, *up, *at;

        matrix = RwFrameGetLTM(frame);
        RwV3dTransformPoint(&atomic->worldBoundingSphere.center, &atomic->boundingSphere.center, matrix);

        if (rwMatrixTestFlags(matrix, rwMATRIXTYPEORTHONORMAL) != rwMATRIXTYPEORTHONORMAL)
        {
            right = &matrix->right;
            up = &matrix->up;
            at = &matrix->at;

            atomicXScale2 = RwV3dDotProduct(right, right);
            atomicYScale2 = RwV3dDotProduct(up, up);
            atomicZScale2 = RwV3dDotProduct(at, at);

            atomicScale2 = RwRealMax3(atomicXScale2, atomicYScale2, atomicZScale2);
            rwSqrt(&atomicScale, atomicScale2);

            atomic->worldBoundingSphere.radius = atomicScale * atomic->boundingSphere.radius;
        }
        else
        {
            atomic->worldBoundingSphere.radius = atomic->boundingSphere.radius;
        }

        rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) & ~rpATOMICPRIVATEWORLDBOUNDDIRTY);
    }

    return &atomic->worldBoundingSphere;
}

void *_rpClumpClose(void *instance, RwInt32 offset, RwInt32 size)
{
    RwFreeListForAllUsed(RWCLUMPGLOBAL(clumpFreeList), ClumpTidyDestroyClump, NULL);
    RwFreeListForAllUsed(RWCLUMPGLOBAL(atomicFreeList), ClumpTidyDestroyAtomic, NULL);

    RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
    RwFreeListDestroy(RWCLUMPGLOBAL(clumpFreeList));

    RWCLUMPGLOBAL(atomicFreeList) = NULL;
    RWCLUMPGLOBAL(clumpFreeList) = NULL;

    clumpModule.numInstances--;

    return instance;
}

/* The free lists and their parameters beside their setters, where libGTASA's DWARF declares them (decl_lines
   1662-1694). rpworld.lib's baclump.obj lists initialised statics up front whatever their place, so it doesn't
   place them */
RwInt32 _rpAtomicFreeListBlockSize = 128; /* a free list's default block size (#4452) */
RwInt32 _rpAtomicFreeListPreallocBlocks = 1;
static RwFreeList _rpAtomicFreeList;

void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpAtomicFreeListBlockSize = blockSize;
    _rpAtomicFreeListPreallocBlocks = numBlocksToPrealloc;
}

RwInt32 _rpClumpFreeListBlockSize = 128; /* a free list's default block size (#4452) */
RwInt32 _rpClumpFreeListPreallocBlocks = 1;
static RwFreeList _rpClumpFreeList;

void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rpClumpFreeListBlockSize = blockSize;
    _rpClumpFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rpClumpOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    clumpModule.globalsOffset = offset;

    RWCLUMPGLOBAL(atomicFreeList) =
        RwFreeListCreateAndPreallocateSpace(atomicTKList.sizeOfStruct, _rpAtomicFreeListBlockSize, sizeof(RwUInt32),
                                            _rpAtomicFreeListPreallocBlocks, &_rpAtomicFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_CLUMP);
    if (!RWCLUMPGLOBAL(atomicFreeList))
    {
        return NULL;
    }

    RWCLUMPGLOBAL(clumpFreeList) =
        RwFreeListCreateAndPreallocateSpace(clumpTKList.sizeOfStruct, _rpClumpFreeListBlockSize, sizeof(RwUInt32),
                                            _rpClumpFreeListPreallocBlocks, &_rpClumpFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_ATOMIC);
    if (RWCLUMPGLOBAL(clumpFreeList))
    {
        clumpModule.numInstances++;

        return instance;
    }

    RwFreeListDestroy(RWCLUMPGLOBAL(atomicFreeList));
    RWCLUMPGLOBAL(atomicFreeList) = NULL;

    return NULL;
}

RwBool _rpClumpRegisterExtensions(void)
{
    _rpClumpCameraExtOffset = RwCameraRegisterPlugin(sizeof(RpClumpCameraExt), rwID_CLUMP, ClumpInitCameraEx,
                                                     ClumpDeInitCameraExt, NULL);
    if (_rpClumpCameraExtOffset < 0)
    {
        return FALSE;
    }

    _rpClumpLightExtOffset = RpLightRegisterPlugin(sizeof(RpClumpLightExt), rwID_CLUMP, ClumpInitLightExt,
                                                   ClumpDeInitLightExt, NULL);

    return _rpClumpLightExtOffset >= 0;
}

RwInt32 RpClumpGetNumAtomics(RpClump *clump)
{
    RwInt32 nNumAtomics = 0;

    RpClumpForAllAtomics(clump, CountAtomic, &nNumAtomics);

    return nNumAtomics;
}

RwInt32 RpClumpGetNumLights(RpClump *clump)
{
    RwInt32 nNumLights = 0;

    RpClumpForAllLights(clump, CountLight, &nNumLights);

    return nNumLights;
}

RwInt32 RpClumpGetNumCameras(RpClump *clump)
{
    RwInt32 nNumCameras = 0;

    RpClumpForAllCameras(clump, CountCamera, &nNumCameras);

    return nNumCameras;
}

RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius)
{
    RpClump *clump;
    RpGeometry *geometry;
    RwFrame *frame;
    RpAtomic *atomic;
    RwV3d *pos;

    geometry = RpGeometryCreateSpace(radius);
    if (!geometry)
    {
        return NULL;
    }

    frame = RwFrameCreate();
    if (!frame)
    {
        RpGeometryDestroy(geometry);
        return NULL;
    }

    pos = &RwFrameGetMatrix(frame)->pos;
    *pos = *position;

    atomic = RpAtomicCreate();
    if (!atomic)
    {
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    clump = RpClumpCreate();
    if (!clump)
    {
        RpAtomicDestroy(atomic);
        RwFrameDestroy(frame);
        RpGeometryDestroy(geometry);
        return NULL;
    }

    RpAtomicSetFrame(atomic, frame);
    RpAtomicSetGeometry(atomic, geometry, 0);
    /* Not in Android: PC hides the space atomic from rendering */
    RpAtomicSetFlags(atomic, RpAtomicGetFlags(atomic) & ~rpATOMICRENDER);
    RpGeometryDestroy(geometry);

    RpClumpAddAtomic(clump, atomic);
    RpClumpSetFrame(clump, frame);

    return clump;
}

RpClump *RpClumpRender(RpClump *clump)
{
    RpClump *result = clump;
    RwLLLink *cur;
    RwLLLink *end;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);

    while (cur != end)
    {
        RpAtomic *atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        if (RpAtomicGetFlags(atomic) & rpATOMICRENDER)
        {
            RwFrameGetLTM(RpAtomicGetFrame(atomic));

            if (!RpAtomicRender(atomic))
            {
                result = NULL;
            }
        }

        cur = rwLLLinkGetNext(cur);
    }

    return result;
}

RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->atomicList);
    end = rwLinkListGetTerminator(&clump->atomicList);
    while (cur != end)
    {
        RpAtomic *atomic = rwLLLinkGetData(cur, RpAtomic, inClumpLink);

        next = rwLLLinkGetNext(cur);

        if (!callback(atomic, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->cameraList);
    end = rwLinkListGetTerminator(&clump->cameraList);
    while (cur != end)
    {
        RwCamera *camera = RPCAMERAFROMCLUMPCAMERAEXT(rwLLLinkGetData(cur, RpClumpCameraExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(camera, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData)
{
    RwLLLink *end, *cur, *next;

    cur = rwLinkListGetFirstLLLink(&clump->lightList);
    end = rwLinkListGetTerminator(&clump->lightList);
    while (cur != end)
    {
        RpLight *light = RPLIGHTFROMCLUMPLIGHTEXT(rwLLLinkGetData(cur, RpClumpLightExt, inClumpLink));

        next = rwLLLinkGetNext(cur);

        if (!callback(light, pData))
        {
            return clump;
        }

        cur = next;
    }

    return clump;
}

RpAtomic *RpAtomicCreate(void)
{
    RpAtomic *atomic;

    atomic = (RpAtomic *)RwFreeListAlloc(RWCLUMPGLOBAL(atomicFreeList), rwMEMHINTDUR_EVENT | rwID_ATOMIC);
    if (!atomic)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(atomic, rpATOMIC, 0, AtomicSync);
    atomic->repEntry = NULL;

    rwObjectSetFlags(atomic, rpATOMICCOLLISIONTEST | rpATOMICRENDER);
    rwObjectSetPrivateFlags(atomic, rpATOMICPRIVATEWORLDBOUNDDIRTY);

    RpAtomicSetFrame(atomic, NULL);

    atomic->geometry = NULL;

    atomic->boundingSphere.radius = 0.0f;
    atomic->boundingSphere.center.x = 0.0f;
    atomic->boundingSphere.center.y = 0.0f;
    atomic->boundingSphere.center.z = 0.0f;
    atomic->worldBoundingSphere.radius = 0.0f;
    atomic->worldBoundingSphere.center.x = 0.0f;
    atomic->worldBoundingSphere.center.y = 0.0f;
    atomic->worldBoundingSphere.center.z = 0.0f;

    RpAtomicSetRenderCallBack(atomic, AtomicDefaultRenderCallBack);

    atomic->interpolator.time = 1.0f;
    atomic->interpolator.recipTime = 1.0f;
    atomic->interpolator.startMorphTarget = 0;
    atomic->interpolator.endMorphTarget = 0;
    atomic->interpolator.position = 0.0f;
    atomic->interpolator.flags = rpINTERPOLATORDIRTYINSTANCE | rpINTERPOLATORDIRTYSPHERE;

    rwLLLinkInitialize(&atomic->inClumpLink);
    atomic->clump = NULL;

    atomic->pipeline = NULL;

    rwLinkListInitialize(&atomic->llWorldSectorsInAtomic);

    _rwPluginRegistryInitObject(&atomicTKList, atomic);

    return atomic;
}

RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags)
{
    if (geometry != atomic->geometry)
    {
        if (geometry)
        {
            _rpGeometryAddRef(geometry);
        }

        if (atomic->geometry)
        {
            RpGeometryDestroy(atomic->geometry);
        }

        atomic->geometry = geometry;

        if (!(flags & rpATOMICSAMEBOUNDINGSPHERE))
        {
            if (geometry)
            {
                atomic->boundingSphere = geometry->morphTarget[0].boundingSphere;
            }

            {
                RwFrame *frame = RpAtomicGetFrame(atomic);

                if (frame && RpAtomicGetWorld(atomic))
                {
                    RwFrameUpdateObjects(frame);
                }
            }
        }
    }

    return atomic;
}

RwBool RpAtomicDestroy(RpAtomic *atomic)
{
    _rwPluginRegistryDeInitObject(&atomicTKList, atomic);

    if (atomic->repEntry)
    {
        RwResourcesFreeResEntry(atomic->repEntry);
    }

    RpAtomicSetGeometry(atomic, NULL, 0);

    _rwObjectHasFrameReleaseFrame(atomic);

    RwFreeListFree(RWCLUMPGLOBAL(atomicFreeList), atomic);

    return TRUE;
}


RpClump *RpLightGetClump(const RpLight *light)
{
    const RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMCONSTLIGHT(light);

    return lightExt->clump;
}

RpClump *RwCameraGetClump(const RwCamera *camera)
{
    const RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCONSTCAMERA(camera);

    return cameraExt->clump;
}

RpAtomic *RpAtomicClone(RpAtomic *atomic)
{
    RpAtomic *newAtomic;

    newAtomic = RpAtomicCreate();
    if (!newAtomic)
    {
        return NULL;
    }

    rwObjectCopy(newAtomic, atomic);
    RpAtomicSetFlags(newAtomic, RpAtomicGetFlags(atomic));

    RpAtomicSetFrame(newAtomic, NULL);

    RpAtomicSetGeometry(newAtomic, atomic->geometry, 0);

    newAtomic->boundingSphere = atomic->boundingSphere;
    newAtomic->renderCallBack = atomic->renderCallBack;
    newAtomic->pipeline = atomic->pipeline;
    newAtomic->interpolator = atomic->interpolator;

    _rwPluginRegistryCopyObject(&atomicTKList, newAtomic, atomic);

    return newAtomic;
}

/* (rwtag, 2026-11-15) MATCHES with the declaration pad above (FAKEMATCH #2663), 0 against rpworld.lib's baclump.obj. */
/* (dpl, 2026-11-19) The pad is gone: with the TKLists, the extension offsets and the module declared ahead of the
   rights' statics and functions, as libGTASA's DWARF has them, it MATCHES with no unused declaration. Only the free
   lists' placement stayed tagged. */
/* (rwt, 2026-11-22) The free lists are beside their setters now, as libGTASA's DWARF declares them: what RpClumpClone
   was missing there was the DWARF's other declarations, its two extension types (RpClumpCameraExt and
   RpClumpLightExt, where we had one) and the destroy callbacks' const lightExt/cameraExt locals. With them it MATCHES
   with no pad (the types alone already do). */
/* (rwext, 2026-11-15) The evidence on the original's declarations is AGAINST swapping the TKLists: rpworld.lib's
   baclump.obj has atomicTKList at .data+0 and clumpTKList at +18h, and lists its initialised statics in exactly reverse
   source order (clump then atomic free-list parameters, the light and camera extension offsets, clumpTKList,
   atomicTKList); libGTASA's DWARF declares atomicTKList on line 183 and clumpTKList on 191; the exe's .data has
   _atomicTKList first. The SDK headers in deps/ declare neither (rpworld.h only has sectorTKList and worldTKList). The
   one SDK declaration the object has that this file lacks is `rcsid` (the exe holds baclump.c#1's), ahead of the first
   function, which moves every symbol of the file alike. The whole file put in the DWARF's order (the TKLists, extension
   offsets and clumpModule as initialised statics at the top, then every function at its DWARF line, the free-list
   statics beside their setters) keeps every other function at 0 against the object and leaves this one at 2:
   atomicTKList is then symbol 8017, clumpTKList 8022 and DestroyClumpCamera 8358, and a sweep of 0 to 63 declarations
   ahead of the TKLists gives 0 only for 26 to 41 (DestroyClumpCamera's bucket wrapped below atomicTKList's while
   clumpTKList's hasn't, 16 offsets in 64). So in the original's layout the pair depends on how many declarations the
   SDK's own headers put ahead of the file, which nothing on disk records. Not applied. */
/* (fmc2, 2026-11-23) DestroyClumpLight and DestroyClumpCamera are at Android's place now (after ClumpDeInitLightExt;
   they were 3 functions up, #3856): with Android's includes the TKLists are symbols 8173 and 8178 and
   DestroyClumpCamera 8522 (buckets 45, 50 and 10), and it MATCHES. */
/* (vc6sched, 2026-11-15) Not the scheduler: the two reloads have equal priority (81920) in a region of their own, so
   they issue in the order they were inserted. VC6's split pass (C2 10744286) inserts each edge's loads in ascending
   order of the NEW range numbers, and those keep the order of the OLD range numbers, which here come from the free list
   of the unused constant temporaries: let go in bucket order (atomicTKList 14, clumpTKList 15, DestroyClumpCamera 59,
   front-end symbol numbers mod 64), so clump (first tracked symbol) gets clumpTKList's freed range 4 and the status
   gets atomicTKList's 2, and the status loads first. Confirmed: 5 to 20 unused declarations after
   _rpClumpLightExtOffset (DestroyClumpCamera's bucket 0..15) or the two TKList externs swapped give 0 off; 1 and 3
   leave 2; DestroyClumpLight/Camera moved to Android's place (after the light extension callbacks) gives bucket 37,
   still 2. So it's a symbol-number window on the SDK file's declarations, not a source form of this function. */
/* (rwheld, 2026-11-15) Not the declaration count that turned 8001e0's pair (AA3, a window of 4 in every 64): 1 to 67
   unused `RwInt32` declarations after this function's locals, ahead of them, in the inlined callback, in
   RpClumpForAllAtomics, and 1 to 67 file-scope statics ahead of the callback, all leave the same 2 (a 64 window would
   have shown in each sweep). */
/* (rwz2, 2026-11-15) #2542's rules don't apply: libGTASA's DWARF has no result variable in RpClumpClone (only
   clumpCloneStatus and clone) and every value read once is already the inlined RpClumpForAllAtomics' or callback's
   parameter. In VC6's scheduler log the two reloads sit in a block of their own with equal priority (81920, height
   2), so their order is the order they're inserted in, here clumpCloneStatus's range (id 11, ebp) before clump's
   (id 15, esi). If insertion follows the range ids, the original numbered clump's range first; the ids aren't
   declaration order (the first RpClumpDestroy's locals sit between these two). Not tested further. */
/* (solo75, 2026-11-14) libGTASA's DWARF has the callback's cloneStatus `[abstract only]` on 488, with newAtomic and
   frame on 489-490 and the first statement on 498. The lines between leave room for `cloneStatus = (RpClumpCloneStatus
   *)pData;` as a statement of its own. The callback's cloneStatus assigned on its own, alone or with libGTASA's `if (frame) {...} else
   {...}`, and `(void)` on each call whose value isn't used (RpClumpSetFrame on 3622 sits six columns in, the width of
   `(void)`), all leave the same 4 bytes. */
/* (rwline, 2026-11-14) libGTASA's line table for the callback: the frame read at column 25 (`frame = (RwFrame
   *)RpAtomicGetFrame(atomic);` or rwObjectGetParent), RpAtomicSetFrame one level deeper (frame->root at column 44), so
   `if (frame) { RpAtomicSetFrame(...); } else { RpAtomicDestroy(...); RWERROR(...); return NULL; }`. Unchanged under VC6
   (2). */
/* (rwnull, 2026-11-14) Neither of #2411's VC6 rules applies: rpworld.lib's baclump.obj has no test of a local's address
   here (the exe's RW range has none outside the three functions #2411 matched), and the inlined callback has one
   RWERROR block, in the slot the SDK object uses. Still 2 off. */
/* (rwline2, 2026-11-14) The callback's tests written `NULL == newAtomic` / `NULL == frame` (or `NULL != frame` in the
   if/else form), the forms that kept other drafts' tests (RpClumpStreamRead, MatFXMaterialCopy, RpSkinCreate), leave
   the same 2. */
/* (sdkreg, 2026-11-13) rpworld.lib's baclump.obj is a later revision (#2 against the game's #1) but has this function
   as the original, with the same FPO record (5 dwords of locals, 4 registers): only the order of the join's two
   reloads differs, which is the scheduler's (the allocation is already the original's). */
/* (rwblk, VC6 blocks log) Not the block layout either: the join's two reloads come in three copies, one ending each
   way out of the atomic loop, and `merge sunk n=2 lines 1875-1875` (twice) keeps the copy that falls into the join, the
   one at the end of the callback's no-frame arm, and deletes the two before the jumps (the loop's end and the failed
   clone). The blocks are the original's in the same order (`order final`), so what differs is how that last block of
   the no-frame arm is scheduled, which fits na8's finding that only that arm's contents turn the pair round. */
/* (rwl, VC6 log) Not a logged stage: the allocation is already the original's (the colour log takes clump's range
   after the loop, prio 30, into esi and the status's newClump range, prio 23, into ebp, the original's registers); only
   the order of the two reloads where the loop's exits join differs, and neither the inliner (budget 329 at the second
   RpClumpDestroy, which calls DestroyClumpLight and RpClumpForAllCameras as the original does), the constants nor the
   allocator orders those. */
/* Draft, 4 bytes off under VC6 (rw24): every instruction is the original's but for the two reloads where the atomic
   loop's exits join (before _rwFramePurgeClone), which the original does as clump into esi then newClump into ebp and
   VC6 the other way round. No change from: the status's stores in either order or at the top, newClump in a local,
   oldClump read for the loop, the purge or the callback, `(void)`/`clump =` on the loop, the purge's frame in a local,
   `== FALSE`, the callback's tests nested or its status through pData, and the draft placed ahead of RpClumpDestroy
   or RpClumpCreate as the SDK's object orders them.
   (na8, 2026-11-12) A scratch model (symptom 2026-11-12-1543-vc6-...) gets either order from the contents of the
   callback's no-frame arm alone: RWERROR's shape there gives this order, a plain call or RWERROR's two stores the other
   way round give the original's. Here the swapped stores move the plugin ID's store after the _rwerror call (the
   original stores it first) and leave the reloads; `break` in RpClumpForAllAtomics and the clone local declared first
   don't move them either.
   (na12, 2026-11-12) Also unchanged in the real file: `frame == NULL` with `return (RpAtomic *)NULL`, the frame tested
   and read straight through RpAtomicGetFrame, `newAtomic == NULL`; the callback's tests inverted round the success path
   (either test) or the arm as an if/else with one return change the inlining and the whole layout. */
RpClump *RpClumpClone(RpClump *clump)
{
    RpClumpCloneStatus clumpCloneStatus;
    RwFrame *clone;

    clumpCloneStatus.newClump = RpClumpCreate();
    if (!clumpCloneStatus.newClump)
    {
        return NULL;
    }

    clone = _rwFrameCloneAndLinkClones(RpClumpGetFrame(clump));
    RpClumpSetFrame(clumpCloneStatus.newClump, clone);
    if (!clone)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.oldClump = clump;
    clumpCloneStatus.success = TRUE;
    RpClumpForAllAtomics(clump, ClumpAtomicCloneAndAttach, &clumpCloneStatus);

    _rwFramePurgeClone(RpClumpGetFrame(clump));

    if (!clumpCloneStatus.success)
    {
        RpClumpDestroy(clumpCloneStatus.newClump);
        return NULL;
    }

    clumpCloneStatus.newClump->callback = clump->callback;

    _rwPluginRegistryCopyObject(&clumpTKList, clumpCloneStatus.newClump, clump);

    return clumpCloneStatus.newClump;
}

RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback)
{
    if (callback)
    {
        clump->callback = callback;
    }
    else
    {
        clump->callback = ClumpCallBack;
    }

    return clump;
}

RpClumpCallBack RpClumpGetCallBack(const RpClump *clump)
{
    if (clump->callback != ClumpCallBack)
    {
        return clump->callback;
    }

    return NULL;
}

RpClump *RpClumpCreate(void)
{
    RpClump *clump;

    clump = (RpClump *)RwFreeListAlloc(RWCLUMPGLOBAL(clumpFreeList), rwMEMHINTDUR_EVENT | rwID_CLUMP);
    if (!clump)
    {
        return NULL;
    }

    rwObjectInitialize(clump, rpCLUMP, 0);

    rwLinkListInitialize(&clump->atomicList);
    rwLinkListInitialize(&clump->lightList);
    rwLinkListInitialize(&clump->cameraList);

    rwLLLinkInitialize(&clump->inWorldLink);

    clump->callback = ClumpCallBack;

    _rwPluginRegistryInitObject(&clumpTKList, clump);

    return clump;
}

RwBool RpClumpDestroy(RpClump *clump)
{
    RwFrame *frame;

    _rwPluginRegistryDeInitObject(&clumpTKList, clump);

    RpClumpForAllAtomics(clump, DestroyClumpAtomic, NULL);
    RpClumpForAllLights(clump, DestroyClumpLight, NULL);
    RpClumpForAllCameras(clump, DestroyClumpCamera, NULL);

    frame = RpClumpGetFrame(clump);
    if (frame)
    {
        RwFrameDestroyHierarchy(frame);
    }

    RwFreeListFree(RWCLUMPGLOBAL(clumpFreeList), clump);

    return TRUE;
}

RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListAddLLLink(&clump->atomicList, &atomic->inClumpLink);
    atomic->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic)
{
    rwLinkListRemoveLLLink(&atomic->inClumpLink);
    atomic->clump = NULL;

    return clump;
}

RpClump *RpClumpAddLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    rwLinkListAddLLLink(&clump->lightList, &lightExt->inClumpLink);
    lightExt->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light)
{
    RpClumpLightExt *lightExt = RPCLUMPLIGHTEXTFROMLIGHT(light);

    rwLinkListRemoveLLLink(&lightExt->inClumpLink);
    rwLLLinkInitialize(&lightExt->inClumpLink);
    lightExt->clump = NULL;

    return clump;
}

RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    rwLinkListAddLLLink(&clump->cameraList, &cameraExt->inClumpLink);
    cameraExt->clump = clump;

    return clump;
}

RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera)
{
    RpClumpCameraExt *cameraExt = RPCLUMPCAMERAEXTFROMCAMERA(camera);

    rwLinkListRemoveLLLink(&cameraExt->inClumpLink);
    rwLLLinkInitialize(&cameraExt->inClumpLink);
    cameraExt->clump = NULL;

    return clump;
}

RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic)
{
    RwUInt32 size;

    size = RpGeometryStreamGetSize(atomic->geometry) + rpATOMICSTREAMSTRUCTSIZE;
    size += _rwPluginRegistryGetSize(&atomicTKList, atomic) + rwCHUNKHEADERSIZE;

    return size;
}

RwUInt32 RpClumpStreamGetSize(RpClump *clump)
{
    RwUInt32 size;
    rwFrameList fl;
    rpGeometryList gl;

    size = sizeof(_rpClump) + rwCHUNKHEADERSIZE;

    if (!_rwFrameListInitialize(&fl, RpClumpGetFrame(clump)))
    {
        return 0;
    }

    size += _rwFrameListStreamGetSize(&fl) + rwCHUNKHEADERSIZE;
    _rwFrameListDeinitialize(&fl);

    gl.numGeoms = 0;
    if (!GeometryListInitialize(&gl, clump))
    {
        return 0;
    }

    size += GeometryListStreamGetSize(&gl) + rwCHUNKHEADERSIZE;
    GeometryListDeinitialize(&gl);

    RpClumpForAllAtomics(clump, ClumpAtomicAddSize, &size);
    RpClumpForAllLights(clump, ClumpLightAddSize, &size);
    RpClumpForAllCameras(clump, ClumpCameraAddSize, &size);

    size += _rwPluginRegistryGetSize(&clumpTKList, clump) + rwCHUNKHEADERSIZE;

    return size;
}

RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream)
{
    RpClumpStreamWriteStatus streamStatus;

    streamStatus.success = TRUE;
    streamStatus.stream = stream;
    streamStatus.fl.numFrames = 0;
    streamStatus.gl.numGeoms = 0;

    return ClumpAtomicStreamWrite(atomic, &streamStatus);
}

RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream)
{
    _rpClump cl;
    RpClumpStreamWriteStatus streamStatus;

    if (!RwStreamWriteChunkHeader(stream, rwID_CLUMP, RpClumpStreamGetSize(clump)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(cl)))
    {
        return NULL;
    }

    cl.numAtomics = RpClumpGetNumAtomics(clump);
    cl.numLights = RpClumpGetNumLights(clump);
    cl.numCameras = RpClumpGetNumCameras(clump);
    RwMemLittleEndian32(&cl, sizeof(cl));
    if (!RwStreamWrite(stream, &cl, sizeof(cl)))
    {
        return NULL;
    }

    if (!_rwFrameListInitialize(&streamStatus.fl, RpClumpGetFrame(clump)))
    {
        return NULL;
    }

    if (!_rwFrameListStreamWrite(&streamStatus.fl, stream))
    {
        _rwFrameListDeinitialize(&streamStatus.fl);
        return NULL;
    }

    streamStatus.gl.numGeoms = 0;
    if (!GeometryListInitialize(&streamStatus.gl, clump))
    {
        return NULL;
    }

    if (!GeometryListStreamWrite(&streamStatus.gl, stream))
    {
        GeometryListDeinitialize(&streamStatus.gl);
        return NULL;
    }

    streamStatus.success = TRUE;
    streamStatus.stream = stream;

    RpClumpForAllAtomics(clump, ClumpAtomicStreamWrite, &streamStatus);

    if (cl.numLights > 0 && streamStatus.success)
    {
        RpClumpForAllLights(clump, ClumpLightStreamWrite, &streamStatus);
    }

    if (cl.numCameras > 0 && streamStatus.success)
    {
        RpClumpForAllCameras(clump, ClumpCameraStreamWrite, &streamStatus);
    }

    GeometryListDeinitialize(&streamStatus.gl);
    _rwFrameListDeinitialize(&streamStatus.fl);

    if (!streamStatus.success)
    {
        return NULL;
    }

    if (!_rwPluginRegistryWriteDataChunks(&clumpTKList, stream, clump))
    {
        return NULL;
    }

    return clump;
}


RpAtomic *RpAtomicStreamRead(RwStream *stream)
{
    rwFrameList fl;
    rpGeometryList gl;

    fl.numFrames = 0;
    gl.numGeoms = 0;

    return ClumpAtomicStreamRead(stream, &fl, &gl);
}


/* Matches (rwline2). The shape is rwl's (below), and libGTASA's columns give the three reads tested through status:
   `status = (NULL != _rwFrameListStreamRead(stream, &fl));` (the call at column 27), the same for the inlined
   GeometryListStreamRead (its test a line below the call) and `status = (_rwPluginRegistryReadDataChunks(...) !=
   NULL);` (column 19). Written `NULL != x`, the inlined GeometryListStreamRead's success value (&gl) stays tested, as in
   the original (`lea eax, [esp + 28h]; test eax, eax; jne`), where VC6 folds `!x` and `x != NULL` away; and the extra
   comparisons make RpClumpStreamRead's inliner size 1013, so the first GeometryListDeinitialize in
   GeometryListStreamRead is inlined and the other two called, as in the original.
   (rwl, read against the asm with VC6's inliner log) The original sets the clump's frame as soon as the frame list is
   read, destroys the frame list and the clump when the geometry list's chunk is missing, and its GeometryListStreamRead
   counts numGeoms up as it reads and frees the list when a geometry fails (above). It's compiled in the matching
   build with GeometryListStreamRead above, and calls DestroyClumpLight and DestroyClumpCamera out of line as the
   original does (VC6 inlines both into everything else and would drop them). */
RpClump *RpClumpStreamRead(RwStream *stream)
{
    RwBool status;
    RwUInt32 size;
    RwUInt32 version;

    status = RwStreamFindChunk(stream, rwID_STRUCT, &size, &version);
    if (!status)
    {
        RWERROR((E_RW_READ));
        return NULL;
    }

    if ((version >= rwLIBRARYBASEVERSION) && (version <= rwLIBRARYCURRENTVERSION))
    {
        RpClump *clump;
        RpAtomic *atom;
        _rpClump cl;
        rwFrameList fl;
        rpGeometryList gl;
        RwInt32 i;
        RwUInt32 chunkversion;

        if (RwStreamRead(stream, &cl, sizeof(cl)) != sizeof(cl))
        {
            RWERROR((E_RW_READ));
            return NULL;
        }

        RwMemNative32(&cl, sizeof(cl));

        clump = RpClumpCreate();
        if (!clump)
        {
            return NULL;
        }

        status = RwStreamFindChunk(stream, rwID_FRAMELIST, NULL, &chunkversion);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != _rwFrameListStreamRead(stream, &fl));
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        RpClumpSetFrame(clump, fl.frames[0]);

        status = RwStreamFindChunk(stream, rwID_GEOMETRYLIST, NULL, &chunkversion);
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        status = (NULL != GeometryListStreamRead(stream, &gl));
        if (!status)
        {
            _rwFrameListDeinitialize(&fl);
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        for (i = 0; i < cl.numAtomics; i++)
        {
            status = RwStreamFindChunk(stream, rwID_ATOMIC, NULL, &version);
            if (status)
            {
                atom = ClumpAtomicStreamRead(stream, &fl, &gl);
                status = (atom != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpClumpAddAtomic(clump, atom);
        }

        for (i = 0; i < cl.numLights; i++)
        {
            RpLight *light;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_LIGHT, NULL, NULL);
            }

            if (status)
            {
                light = RpLightStreamRead(stream);
                status = (light != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RpLightSetFrame(light, fl.frames[frameIndex]);
            RpClumpAddLight(clump, light);
        }

        for (i = 0; i < cl.numCameras; i++)
        {
            RwCamera *camera;
            RwInt32 frameIndex;

            status = (RwStreamFindChunk(stream, rwID_STRUCT, NULL, NULL) &&
                      RwStreamReadInt32(stream, &frameIndex, sizeof(RwInt32)));

            if (status)
            {
                status = RwStreamFindChunk(stream, rwID_CAMERA, NULL, NULL);
            }

            if (status)
            {
                camera = RwCameraStreamRead(stream);
                status = (camera != NULL);
            }

            if (!status)
            {
                GeometryListDeinitialize(&gl);
                _rwFrameListDeinitialize(&fl);
                RpClumpDestroy(clump);
                RWERROR((E_RW_READ));
                return NULL;
            }

            RwCameraSetFrame(camera, fl.frames[frameIndex]);
            RpClumpAddCamera(clump, camera);
        }

        GeometryListDeinitialize(&gl);
        _rwFrameListDeinitialize(&fl);

        status = (_rwPluginRegistryReadDataChunks(&clumpTKList, stream, clump) != NULL);
        if (!status)
        {
            RpClumpDestroy(clump);
            RWERROR((E_RW_READ));
            return NULL;
        }

        return clump;
    }
    else
    {
        RWERROR((E_RW_BADVERSION));
        return NULL;
    }
}

/* Not Android's: PC reads the three counts whatever the version, with no RwMemNative32 */
RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead)
{
    RwUInt32 size, version;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    if (RwStreamRead(stream, clumpChunkInfo, sizeof(RpClumpChunkInfo)) != sizeof(RpClumpChunkInfo))
    {
        return NULL;
    }

    *bytesRead = size + rwCHUNKHEADERSIZE;

    return clumpChunkInfo;
}

RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&atomicTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&clumpTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                     RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&atomicTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&atomicTKList, pluginID, alwaysCB);
}

RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB)
{
    return _rwPluginRegistryAddPlgnStrmRightsCB(&atomicTKList, pluginID, rightsCB);
}

RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB,
                                    RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB)
{
    return _rwPluginRegistryAddPluginStream(&clumpTKList, pluginID, readCB, writeCB, getSizeCB);
}

RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB)
{
    return _rwPluginRegistryAddPlgnStrmlwysCB(&clumpTKList, pluginID, alwaysCB);
}

RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&atomicTKList, pluginID);
}

RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&clumpTKList, pluginID);
}

RwBool RpAtomicValidatePlugins(const RpAtomic *atomic)
{
    return TRUE;
}

RwBool RpClumpValidatePlugins(const RpClump *clump)
{
    return TRUE;
}

RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame)
{
    _rwObjectHasFrameSetFrame(atomic, frame);
    rwObjectSetPrivateFlags(atomic, rwObjectGetPrivateFlags(atomic) | rpATOMICPRIVATEWORLDBOUNDDIRTY);

    return atomic;
}

RwBool RpAtomicInstance(RpAtomic *atomic)
{
    RpGeometry *geometry = atomic->geometry;

    if (geometry->numMorphTargets != 1)
    {
        return FALSE;
    }

    if (!(geometry->flags & rpGEOMETRYNATIVE))
    {
        if (geometry->repEntry)
        {
            RwResourcesFreeResEntry(geometry->repEntry);
        }

        geometry->flags |= rpGEOMETRYNATIVEINSTANCE;
        RpAtomicRender(atomic);
        geometry->flags = (geometry->flags & ~rpGEOMETRYNATIVEINSTANCE) | rpGEOMETRYNATIVE;
    }

    return TRUE;
}
