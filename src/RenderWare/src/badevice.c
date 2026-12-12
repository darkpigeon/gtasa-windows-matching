#include "plcore/badevice.h"

#include <string.h>

#include "bacamera.h"
#include "baframe.h"
#include "baimage.h"
#include "baraster.h"
#include "batextur.h"
#ifdef PLATFORM_LINUX /* the Linux port's device (port/linux/stubs), for _rwDeviceGetHandle */
RwDevice *_rwDeviceGetHandle(void);
#else
#include "../driver/d3d9/d3d9device.h"
#endif
#include "plcore/baerr.h"
#include "plcore/bafsys.h"
#include "plcore/bamatrix.h"
#include "plcore/bamemory.h"
#include "plcore/bastream.h"
#include "plcore/batkreg.h"
#include "plcore/bavector.h"
#include "pipe/p2/baim3d.h"
#include "pipe/p2/bapipe.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/badevice.c#2 $";

/* The core's build stamp, after rcsid in the SDK object's .rdata (884674) with these bytes: the SDK built it from
   __DATE__ and __TIME__, whose values the exe has here */
static const RwChar _rwBuildDateTime[] = "\nCore built at Sep  4 2003 06:48:34\n";

/* The modules' open and close functions, not in the SDK's headers (Android's declarations) */
#include "plcore/bacolor.h"
#include "plcore/rwgrp.h"
#include "plcore/baresour.h"

/* Set to 0, as RwEngineInstance is: the original's .bss has the two after staticGlobals, in this order (c97b20,
   c97b24), which VC6 gives only to definitions with an initialiser (symptom 2026-11-19-2241) */
static RwUInt32 engineInstancesOpened = 0;

static RwPluginRegistry engineTKList = {sizeof(RwGlobals), sizeof(RwGlobals), 0, 0, NULL, NULL};

void *RwEngineInstance = NULL;

static RwGlobals staticGlobals;

/* Each byte's highest set bit, plus one (RWBYTEFINDMSB): the SDK object's .data after engineTKList, as the game's */
RwInt8 _rwMsbBit[256] = {
    0, 1, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4,
    5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8,
    8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8};

static RwBool CorePluginAttach(void)
{
    RwInt32 state = 0;

    /* the size of the chunk group module's globals (4) is the one not declared here yet */
    state |= RwEngineRegisterPlugin(sizeof(rwErrorGlobals), rwID_ERRORMODULE, _rwErrorOpen, _rwErrorClose);
    state |= RwEngineRegisterPlugin(sizeof(rwVectorGlobals), rwID_VECTORMODULE, _rwVectorOpen, _rwVectorClose);
    state |= RwEngineRegisterPlugin(0, rwID_COLORMODULE, _rwColorOpen, _rwColorClose);
    state |= RwEngineRegisterPlugin(sizeof(rwMatrixGlobals), rwID_MATRIXMODULE, _rwMatrixOpen, _rwMatrixClose);
    state |= RwEngineRegisterPlugin(sizeof(rwFrameGlobals), rwID_FRAMEMODULE, _rwFrameOpen, _rwFrameClose);
    state |=
        RwEngineRegisterPlugin(sizeof(rwStreamGlobals), rwID_STREAMMODULE, _rwStreamModuleOpen, _rwStreamModuleClose);
    state |= RwEngineRegisterPlugin(sizeof(rwCameraGlobals), rwID_CAMERAMODULE, _rwCameraOpen, _rwCameraClose);
    state |= RwEngineRegisterPlugin(sizeof(rwImageGlobals), rwID_IMAGEMODULE, _rwImageOpen, _rwImageClose);
    state |= RwEngineRegisterPlugin(sizeof(rwRasterGlobals), rwID_RASTERMODULE, _rwRasterOpen, _rwRasterClose);
    state |= RwEngineRegisterPlugin(sizeof(rwTextureGlobals), rwID_TEXTUREMODULE, _rwTextureOpen, _rwTextureClose);
    state |=
        RwEngineRegisterPlugin(sizeof(rwPipeGlobals), rwID_PIPEMODULE, _rwRenderPipelineOpen, _rwRenderPipelineClose);
    state |= RwEngineRegisterPlugin(sizeof(RwFreeList *), rwID_CHUNKGROUPMODULE, _rwChunkGroupOpen, _rwChunkGroupClose);
    state |= _rwPipeAttach();
    state |= RwEngineRegisterPlugin(sizeof(rwImmediGlobals), rwID_IMMEDIATEMODULE, _rwIm3DOpen, _rwIm3DClose);
    state |=
        RwEngineRegisterPlugin(sizeof(rwResourcesGlobals), rwID_RESOURCESMODULE, _rwResourcesOpen, _rwResourcesClose);

    /* each registration returns its offset, or -1 on failure: OR-ing them leaves the sign bit set if any failed */
    return state >= 0;
}

static void *MallocWrapper(RwFreeList *fl, RwUInt32 hint)
{
    return RwMalloc(fl->entrySize, hint);
}

static RwFreeList *FreeWrapper(RwFreeList *fl, void *pData)
{
    RwFree(pData);

    return fl;
}

/* inlined into RwEngineOpen, with no address of its own */
static RwBool EngineOpen(RwDevice *device, RwEngineOpenParams *initParams)
{
    RwEngineInstance = RwMalloc(engineTKList.sizeOfStruct, rwMEMHINTDUR_GLOBAL);
    if (RwEngineInstance)
    {
        void *instance = RwEngineInstance;

        /* the new globals are reached through RwEngineInstance, not instance: the original reloads it after the copy for
           the register request's &RWSRCGLOBAL(...) arguments, and fills edi (the copy's destination) from the register
           the global was stored from before it copies that into instance's. Android's copy to instance, and its
           arguments through instance, are 8 and over 100 bytes off under VC6 (#1852) */
        memcpy(RwEngineInstance, &staticGlobals, sizeof(RwGlobals));

        _rwDeviceSystemRequest(device, rwDEVICESYSTEMREGISTER, &RWSRCGLOBAL(dOpenDevice), &RWSRCGLOBAL(memoryFuncs), 0);

        if (_rwDeviceSystemRequest(device, rwDEVICESYSTEMOPEN, NULL, initParams, 0))
        {
            _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTANDARDS, RWSRCGLOBAL(stdFunc), NULL,
                                   sizeof(RWSRCGLOBAL(stdFunc)) / sizeof(RwStandardFunc));

            engineInstancesOpened++;

            return TRUE;
        }

        RwEngineInstance = &staticGlobals;

        memcpy(&staticGlobals, instance, sizeof(RwGlobals));

        RwFree(instance);

        return FALSE;
    }

    /* PC's puts the static globals back, which Android's doesn't */
    RwEngineInstance = &staticGlobals;

    RWERRORCORE((E_RW_NOMEM, engineTKList.sizeOfStruct));

    return FALSE;
}

RwBool _rwDeviceSystemRequest(RwDevice *device, RwInt32 requestID, void *pOut, void *pInOut, RwInt32 numIn)
{
    RwBool result;

    result = device->fpSystem(requestID, pOut, pInOut, numIn);
    if (!result)
    {
        /* requests the device doesn't handle: the defaults for a device with a single sub system */
        switch (requestID)
        {
        case rwDEVICESYSTEMGETNUMSUBSYSTEMS:
            *(RwInt32 *)pOut = 1;
            result = TRUE;
            break;

        case rwDEVICESYSTEMGETSUBSYSTEMINFO:
            result = (numIn == 0);
            if (result)
            {
                RwSubSystemInfo *subSystemInfo = (RwSubSystemInfo *)pOut;

                rwstrcpy(subSystemInfo->name, RWSTRING("Only rendering sub system"));
            }
            break;

        case rwDEVICESYSTEMGETCURRENTSUBSYSTEM:
            *(RwInt32 *)pOut = 0;
            result = TRUE;
            break;

        case rwDEVICESYSTEMSETSUBSYSTEM:
            result = (numIn == 0);
            break;

        case rwDEVICESYSTEMFINALIZESTART:
        case rwDEVICESYSTEMINITIATESTOP:
            result = TRUE;
            break;

        default:
            break;
        }

        if (!result)
        {
            RWERRORCORE((E_RW_SYSTEMREQUEST, requestID));
        }
    }

    return result;
}

RwUInt32 _rwGetNumEngineInstances(void)
{
    return engineInstancesOpened;
}

RwUInt32 RwEngineGetVersion(void)
{
    return rwLIBRARYCURRENTVERSION;
}

RwInt32 RwEngineRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor initCB,
                               RwPluginObjectDestructor termCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&engineTKList, size, pluginID, initCB, termCB, NULL);

    return plug;
}

RwInt32 RwEngineGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&engineTKList, pluginID);

    return offset;
}

RwInt32 RwEngineGetNumSubSystems(void)
{
    RwInt32 numSubSystems = 1;

    /* PC's doesn't test the result, as Android's does */
    _rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETNUMSUBSYSTEMS, &numSubSystems, NULL, 0);

    return numSubSystems;
}

/* Clearing the argument and returning it once is the SDK's own idiom, as HAnimOpen and UVAnimOpen write it; Android's
   returns NULL from the test, which cl 13 makes branchless (neg, sbb, and) */
RwSubSystemInfo *RwEngineGetSubSystemInfo(RwSubSystemInfo *subSystemInfo, RwInt32 subSystemIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETSUBSYSTEMINFO, subSystemInfo, NULL,
                                subSystemIndex))
    {
        subSystemInfo = NULL;
    }

    return subSystemInfo;
}

RwInt32 RwEngineGetCurrentSubSystem(void)
{
    RwInt32 subSystemNumber;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETCURRENTSUBSYSTEM, &subSystemNumber, NULL,
                                0))
    {
        return subSystemNumber;
    }

    return -1;
}

RwBool RwEngineSetSubSystem(RwInt32 subSystemIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMSETSUBSYSTEM, NULL, NULL, subSystemIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwInt32 RwEngineGetNumVideoModes(void)
{
    RwInt32 numModes;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETNUMMODES, &numModes, NULL, 0))
    {
        return numModes;
    }

    return -1;
}

/* The SDK's idiom, as RwEngineGetSubSystemInfo */
RwVideoMode *RwEngineGetVideoModeInfo(RwVideoMode *modeinfo, RwInt32 modeIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMODEINFO, modeinfo, NULL, modeIndex))
    {
        modeinfo = NULL;
    }

    return modeinfo;
}

RwInt32 RwEngineGetCurrentVideoMode(void)
{
    RwInt32 curMode;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMODE, &curMode, NULL, 0))
    {
        return curMode;
    }

    return -1;
}

RwBool RwEngineSetVideoMode(RwInt32 modeIndex)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMUSEMODE, NULL, NULL, modeIndex))
    {
        return FALSE;
    }

    return TRUE;
}

RwInt32 RwEngineGetTextureMemorySize(void)
{
    RwInt32 texMem;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETTEXMEMSIZE, &texMem, NULL, 0))
    {
        return texMem;
    }

    return -1;
}

RwInt32 RwEngineGetMaxTextureSize(void)
{
    RwInt32 maxTexSize;

    if (_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMGETMAXTEXTURESIZE, &maxTexSize, NULL, 0))
    {
        return maxTexSize;
    }

    return -1;
}

RwBool RwEngineSetFocus(RwBool enable)
{
    if (!_rwDeviceSystemRequest(&RWSRCGLOBAL(dOpenDevice), rwDEVICESYSTEMFOCUS, NULL, NULL, enable))
    {
        return FALSE;
    }

    return TRUE;
}

RwMetrics *RwEngineGetMetrics(void)
{
    return RWSRCGLOBAL(metrics);
}

RwBool RwEngineStop(void)
{
    RwBool result;
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    _rwDeviceSystemRequest(device, rwDEVICESYSTEMINITIATESTOP, NULL, NULL, 0);

    _rwPluginRegistryDeInitObject(&engineTKList, RwEngineInstance);

    result = _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    if (result)
    {
        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSOPENED;
    }

    return result;
}

RwBool RwEngineStart(void)
{
    RwDevice *const device = &RWSRCGLOBAL(dOpenDevice);

    if (_rwDeviceSystemRequest(device, rwDEVICESYSTEMSTART, NULL, NULL, 0))
    {
        if (_rwPluginRegistryInitObject(&engineTKList, RwEngineInstance))
        {
            RwImageSetGamma(RWSRCGLOBAL(dOpenDevice).gammaCorrection);

            _rwDeviceSystemRequest(device, rwDEVICESYSTEMFINALIZESTART, NULL, NULL, 0);

            RWSRCGLOBAL(engineStatus) = rwENGINESTATUSSTARTED;

            return TRUE;
        }

        _rwDeviceSystemRequest(device, rwDEVICESYSTEMSTOP, NULL, NULL, 0);
    }

    return FALSE;
}

RwBool RwEngineClose(void)
{
    RwBool result = FALSE;
    RwDevice *target = &RWSRCGLOBAL(dOpenDevice);

    result = _rwDeviceSystemRequest(target, rwDEVICESYSTEMCLOSE, NULL, NULL, 0);
    if (result)
    {
        void *instance = RwEngineInstance;

        RwEngineInstance = &staticGlobals;

        memcpy(&staticGlobals, instance, sizeof(RwGlobals));

        RwFree(instance);

        engineInstancesOpened--;
        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSINITED;
    }

    return result;
}

RwBool RwEngineOpen(RwEngineOpenParams *initParams)
{
    RwBool result = FALSE;

    if (!RwEngineInstance)
    {
        RwEngineInstance = &staticGlobals;
    }

    result = (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSINITED);
    if (result)
    {
        result = (initParams != NULL);
        if (result)
        {
            RwDevice *const device = _rwDeviceGetHandle();

            result = (NULL != device);
            if (result)
            {
                result = EngineOpen(device, initParams);
                if (result)
                {
                    RWSRCGLOBAL(engineStatus) = rwENGINESTATUSOPENED;
                }
            }
        }
        else
        {
            RWERRORCORE((E_RW_NULLP));
        }
    }
    else
    {
        RWERRORCORE((E_RW_BADENGINESTATE));
    }

    return result;
}

RwBool RwEngineTerm(void)
{
    RwBool result = (engineInstancesOpened == 0);

    if (result)
    {
        _rwPluginRegistryClose();
        _rwFileSystemClose();
        _rwMemoryClose();

        RWSRCGLOBAL(engineStatus) = rwENGINESTATUSIDLE;
    }

    return result;
}

RwBool RwEngineInit(const RwMemoryFunctions *memFuncs, RwUInt32 initFlags, RwUInt32 resArenaSize)
{
    RwBool result = FALSE;

    RwEngineInstance = &staticGlobals;

    if (initFlags & rwENGINEINITNOFREELISTS)
    {
        RWSRCGLOBAL(memoryAlloc) = MallocWrapper;
        RWSRCGLOBAL(memoryFree) = FreeWrapper;
        _rwFreeListEnable(FALSE);
    }
    else
    {
        RWSRCGLOBAL(memoryAlloc) = _rwFreeListAllocReal;
        RWSRCGLOBAL(memoryFree) = _rwFreeListFreeReal;
        _rwFreeListEnable(TRUE);
    }

    RWSRCGLOBAL(resArenaInitSize) = resArenaSize;

    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSIDLE)
    {
        /* open each module in turn; on a failure, close the ones already opened, in reverse order */
        result = _rwStringOpen();
        if (result)
        {
            result = _rwMemoryOpen(memFuncs);
            if (result)
            {
                result = _rwFileSystemOpen();
                if (result)
                {
                    result = _rwPluginRegistryOpen();
                    if (result)
                    {
                        if (!CorePluginAttach())
                        {
                            result = FALSE;
                        }
                        else
                        {
                            result = _rwDeviceRegisterPlugin();
                            if (result)
                            {
                                RWSRCGLOBAL(engineStatus) = rwENGINESTATUSINITED;

                                return result;
                            }
                        }

                        _rwPluginRegistryClose();
                    }

                    _rwFileSystemClose();
                }

                _rwMemoryClose();
            }

            _rwStringClose();
        }
    }

    return result;
}
