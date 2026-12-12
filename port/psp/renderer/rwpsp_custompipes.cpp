// The GE's side of PC's custom pipelines (custompipes.h, the interface sa_modern's Linux port gives its copies of
// CCustomBuildingPipeline, CCustomBuildingDNPipeline and CCustomCarEnvMapPipeline, which are in renderer/pipes/ as
// they are): a pipeline whose node instances the atomic's geometry for the GE (rwpsp_pipes.cpp), sets its matrix and
// lights, and hands the meshes to the pipeline's render callback, which draws them with PortPipeDrawMesh.
//
// The cars' and buildings' environment maps are a second pass of the mesh, the GE's environment mapping from the
// normals (psp_settings.txt's car_reflections); the cars' specular light is left out (the GE's specular lighting
// would cost a light of the four).
#include "custompipes.h"
#include "rwpsp.h"
#include "../platform/psptune.h"

#include <stdlib.h>
#include <string.h>

namespace {

struct CustomPipe
{
    RxNodeDefinition node;
    PortPipeRenderCallBack render;
    RwUInt32 pluginId;
};
CustomPipe customPipes[8];
int numCustomPipes;

// what the node set up for the render callback
RpAtomic *currentAtomic;
RwPspInstance *currentInstance;
bool currentLit;

struct EnvMap
{
    RwTexture *texture;
    float coefficient;
    bool on;
} envMap;

RwBool CustomNodeBody(RxPipelineNodeInstance *self, const RxPipelineNodeParam *params)
{
    RpAtomic *atomic = (RpAtomic *)RxPipelineNodeParamGetData(params);
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    if (!geometry || geometry->numVertices == 0)
        return TRUE;
    const CustomPipe *pipe = NULL;
    for (int i = 0; i < numCustomPipes; i++)
        if (self && self->nodeDef == &customPipes[i].node)
            pipe = &customPipes[i];
    RwPspInstance *inst = rwPspInstanceGeometry(atomic, geometry, false);
    if (!inst)
        return TRUE;
    currentAtomic = atomic;
    currentInstance = inst;
    currentLit = (geometry->flags & rpGEOMETRYLIGHT) && rwPspSetupLights(atomic, NULL);
    rwPspSetWorldMatrix(RwFrameGetLTM(RpAtomicGetFrame(atomic)));
    if (pipe && pipe->render)
        pipe->render(geometry->repEntry, atomic, rpATOMIC, geometry->flags);
    else
        rwPspDrawInstance(atomic, geometry, inst, geometry->flags, currentLit);
    currentAtomic = NULL;
    currentInstance = NULL;
    return TRUE;
}

// the instance a resource entry holds (the geometry's repEntry, as the node gave it to the callback)
RwPspInstance *InstanceOf(RwResEntry *repEntry)
{
    if (currentInstance && repEntry && (RwPspInstance *)(repEntry + 1) == currentInstance)
        return currentInstance;
    return repEntry ? (RwPspInstance *)(repEntry + 1) : NULL;
}

}  // namespace

RxPipeline *PortPipeCreateAtomicPipe(RwUInt32 pluginId, PortPipeRenderCallBack renderCB, RwBool)
{
    if (numCustomPipes >= (int)(sizeof(customPipes) / sizeof(customPipes[0])))
        return NULL;
    CustomPipe &custom = customPipes[numCustomPipes++];
    memset(&custom.node, 0, sizeof(custom.node));
    custom.node.name = (RwChar *)"nodePspCustomAtomic.csl";
    custom.node.nodeMethods.nodeBody = CustomNodeBody;
    custom.node.editable = rxNODEDEFCONST;
    custom.render = renderCB;
    custom.pluginId = pluginId;

    RxPipeline *pipe = RxPipelineCreate();
    if (!pipe)
        return NULL;
    pipe->pluginId = pluginId;
    RxLockedPipe *locked = RxPipelineLock(pipe);
    if (!locked || !RxLockedPipeAddFragment(locked, NULL, &custom.node, NULL) || !RxLockedPipeUnlock(locked)) {
        RxPipelineDestroy(pipe);
        return NULL;
    }
    return pipe;
}

RwInt32 PortPipeGetNumMeshes(RwResEntry *repEntry)
{
    RwPspInstance *inst = InstanceOf(repEntry);
    return inst ? inst->numMeshes : 0;
}

RpMaterial *PortPipeGetMeshMaterial(RwResEntry *repEntry, RwInt32 mesh)
{
    RwPspInstance *inst = InstanceOf(repEntry);
    return inst && mesh >= 0 && mesh < inst->numMeshes ? inst->meshes[mesh].material : NULL;
}

RwBool PortPipeGetMeshVertexAlpha(RwResEntry *repEntry, RwInt32 mesh)
{
    RwPspInstance *inst = InstanceOf(repEntry);
    return inst && mesh >= 0 && mesh < inst->numMeshes ? inst->meshes[mesh].vertexAlpha : FALSE;
}

RwBool PortPipeLightingEnabled() { return currentLit; }

void PortPipeDrawMesh(RwResEntry *repEntry, RwInt32 mesh, RwUInt32 flags)
{
    RwPspInstance *inst = InstanceOf(repEntry);
    if (!inst || mesh < 0 || mesh >= inst->numMeshes || !currentAtomic)
        return;
    const RwPspMesh &m = inst->meshes[mesh];
    RpMaterial *material = m.material;
    bool prelit = (flags & rpGEOMETRYPRELIT) != 0;
    rwPspSetMaterial(material->color, material->surfaceProps, flags, prelit, currentLit);
    RwTexture *texture = (flags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) ? material->texture : NULL;
    if (texture)
        rwPspSetTexture(texture->raster, RwTextureGetAddressingU(texture), RwTextureGetAddressingV(texture),
                        RwTextureGetFilterMode(texture));
    else
        rwPspSetTextureRaster(NULL);
    rwPspSetVertexAlpha(m.vertexAlpha || material->color.alpha != 255);
    rwPspFlushState();
    // the mesh alone: the instance's draw with its other meshes skipped would clip and light the same way, so a
    // one-mesh view of it is drawn
    RwPspInstance one = *inst;
    one.numMeshes = 1;
    one.meshes = &inst->meshes[mesh];
    rwPspDrawInstance(currentAtomic, RpAtomicGetGeometry(currentAtomic), &one, flags, currentLit);
    if (envMap.on && envMap.texture && pspTune.carReflections)
        rwPspDrawEnvMapPass(inst, mesh, envMap.texture, envMap.coefficient);
}

void PortPipeSetEnvMap(RwTexture *texture, RwBool, const RwReal *, const RwReal *, const RwReal *, RwReal coefficient,
                       RwReal, RwReal blend)
{
    envMap.texture = texture;
    envMap.coefficient = coefficient > 0.0f ? coefficient : blend;
    envMap.on = texture != NULL && envMap.coefficient > 0.0f;
}

void PortPipeResetEnvMap() { envMap.on = false; }

void PortPipeSetSpecular(const RwV3d *, const RwRGBAReal *, RwReal, RwReal, RwReal, RwReal) {}
void PortPipeResetSpecular() {}
