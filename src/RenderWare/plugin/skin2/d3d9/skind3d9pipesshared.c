/* Direct3D 9 first, so that rwcore.h gives the driver's macros */
#include <d3d9.h>
#include "../../../driver/d3d9/D3D9pipe.h"
#include "../../../driver/d3d9/nodeD3D9AtomicAllInOne.h"
#include <rpskin.h>

#include "../skin.h"
#include "skind3d9.h"
#include "skind3d9pipesshared.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/skin2/d3d9/skind3d9pipesshared.c#5 $";

/* The skin plugin's D3D9 pipeline and its node (the SDK's plugin/skin2/d3d9/skind3d9pipesshared.obj in rpskin.lib, stamped
   48 build 9044, which has the game's bytes). Android's OpenGL driver has its own, so only the names and signatures
   come from the SDK, and the bodies come from the asm */

void
_rpD3D9SkinVertexShaderBeginCallBack(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc)
{
    const RpAtomic *atomic;
    const RpGeometry *geometry;
    RwUInt32 flags;
    RwBool fogEnabled;

    *(RwUInt32 *)desc = 0;

    atomic = (const RpAtomic *)object;
    geometry = atomic->geometry;
    flags = geometry->flags;

    desc->numTexCoords = geometry->numTexCoordSets;

    if (flags & rpGEOMETRYPRELIT)
    {
        desc->prelit = 1;
    }

    if (flags & rpGEOMETRYNORMALS)
    {
        desc->normals = 1;
        desc->normalizeNormals = 1;
    }

    if (flags & rpGEOMETRYMODULATEMATERIALCOLOR)
    {
        desc->modulateMaterial = 1;
    }

    RwRenderStateGet(rwRENDERSTATEFOGENABLE, (void *)&fogEnabled);

    if (fogEnabled)
    {
        RwFogType fogType;

        RwRenderStateGet(rwRENDERSTATEFOGTYPE, (void *)&fogType);

        switch (fogType)
        {
        case rwFOGTYPELINEAR:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_LINEAR;
            break;

        case rwFOGTYPEEXPONENTIAL:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_EXP;
            break;

        case rwFOGTYPEEXPONENTIAL2:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_EXP2;
            break;
        }
    }
}

static RwBool
_rxSkinD3D9AtomicAllInOnePipelineInit(RxPipelineNode *node)
{
    _rxD3D9SkinInstanceNodeData *instanceData = (_rxD3D9SkinInstanceNodeData *)node->privateData;

    instanceData->renderCallback = _rxD3D9DefaultRenderCallback;
    instanceData->lightingCallback = _rwD3D9AtomicDefaultLightingCallback;

    if (_rpSkinGlobals.platform.hardwareVS)
    {
        instanceData->vertexShaderNode.beginCallback = _rpD3D9SkinVertexShaderBeginCallBack;
        instanceData->vertexShaderNode.lightingCallback = _rxD3D9VertexShaderDefaultLightingCallBack;
        instanceData->vertexShaderNode.getMaterialShaderCallback = _rxD3D9VertexShaderDefaultGetMaterialShaderCallBack;
        instanceData->vertexShaderNode.meshRenderCallback = _rxD3D9VertexShaderDefaultMeshRenderCallBack;
        instanceData->vertexShaderNode.endCallback = _rxD3D9VertexShaderDefaultEndCallBack;
    }
    else
    {
        instanceData->vertexShaderNode.beginCallback = NULL;
        instanceData->vertexShaderNode.lightingCallback = NULL;
        instanceData->vertexShaderNode.getMaterialShaderCallback = NULL;
        instanceData->vertexShaderNode.meshRenderCallback = NULL;
        instanceData->vertexShaderNode.endCallback = NULL;
    }

    return TRUE;
}

RxNodeDefinition *
RxNodeDefinitionGetD3D9SkinAtomicAllInOne(void)
{
    static RwChar _SkinAtomicInstance_csl[] = "nodeD3D9SkinAtomicAllInOne.csl";

    static RxNodeDefinition nodeD3D9SkinAtomicAllInOneCSL = {
        _SkinAtomicInstance_csl,                 /* Name */
        {                                        /* Nodemethods */
         _rwSkinD3D9AtomicAllInOneNode,          /* +-- nodebody */
         NULL,                                   /* +-- nodeinit */
         NULL,                                   /* +-- nodeterm */
         _rxSkinD3D9AtomicAllInOnePipelineInit,  /* +-- pipelinenodeinit */
         NULL,                                   /* +-- pipelineNodeTerm */
         NULL,                                   /* +-- pipelineNodeConfig */
         NULL},                                  /* +-- configMsgHandler */
        {                                        /* Io */
         0,                                      /* +-- NumClustersOfInterest */
         NULL,                                   /* +-- ClustersOfInterest */
         NULL,                                   /* +-- InputRequirements */
         0,                                      /* +-- NumOutputs */
         NULL},                                  /* +-- Outputs */
        sizeof(_rxD3D9SkinInstanceNodeData),     /* PipelineNodePrivateDataSize */
        rxNODEDEFCONST,                          /* editable */
        0                                        /* inPipes */
    };

    return &nodeD3D9SkinAtomicAllInOneCSL;
}

RxPipeline *
_rpSkinD3D9CreatePlainPipe(void)
{
    const D3DCAPS9 *d3dCaps = (const D3DCAPS9 *)RwD3D9GetCaps();
    RxPipeline *pipe;

    _rpSkinGlobals.platform.hardwareTL = (d3dCaps->DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;

    if (_rpSkinGlobals.platform.hardwareTL &&
        (d3dCaps->VertexShaderVersion & 0xffff) >= (D3DVS_VERSION(1, 1) & 0xffff) &&
        (d3dCaps->PixelShaderVersion & 0xffff) >= (D3DPS_VERSION(1, 1) & 0xffff))
    {
        _rpSkinGlobals.platform.hardwareVS = TRUE;
        _rpSkinGlobals.platform.maxNumConstants = d3dCaps->MaxVertexShaderConst;
        _rpSkinGlobals.platform.maxNumBones = (_rpSkinGlobals.platform.maxNumConstants - rpSKIND3D9RESERVEDCONSTANTS) /
                                              rpSKIND3D9CONSTANTSPERBONE;
    }
    else
    {
        _rpSkinGlobals.platform.hardwareVS = FALSE;
        _rpSkinGlobals.platform.maxNumBones = 0;
        _rpSkinGlobals.platform.maxNumConstants = 0;
    }

    pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *lpipe;

        pipe->pluginId = rwID_SKINPLUGIN;
        pipe->pluginData = rpSKIND3D9PIPELINEGENERIC;

        lpipe = RxPipelineLock(pipe);

        if (lpipe)
        {
            lpipe = RxLockedPipeAddFragment(lpipe, NULL, RxNodeDefinitionGetD3D9SkinAtomicAllInOne(), NULL);

            RxLockedPipeUnlock(lpipe);

            return pipe;
        }

        RxPipelineDestroy(pipe);

        pipe = NULL;
    }

    return pipe;
}
