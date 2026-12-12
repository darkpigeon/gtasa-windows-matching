// The GL ES 2 renderer's side of PC's custom pipelines (renderer/pipes/: CCustomCarEnvMapPipeline,
// CCustomBuildingPipeline, CCustomBuildingDNPipeline, #4451), in renderer/glue/rwmbr_custompipes.cpp. The pipelines are
// PC's code, compiled with the game's headers; what they did through D3D9 they do here: RWMBR's atomic all-in-one node
// in place of the D3D9 one, its per-mesh draw (the default render callback's), and D3D9's texture stage 1 and the
// car pipeline's specular light as the emulator's shader terms (gl2toes2/ImplPCPipes.cpp).
#pragma once

#include <rwcore.h>
#include <rpworld.h>

typedef void (*PortPipeRenderCallBack)(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);

// a pipeline of RWMBR's atomic all-in-one node with this render callback, PC's pluginId and pluginData. With
// texCoords1, the instanced vertices give the shader their second texture coordinates too (the car pipeline's second
// env map reads them, D3D9's TEXCOORDINDEX 1)
RxPipeline *PortPipeCreateAtomicPipe(RwUInt32 pluginId, PortPipeRenderCallBack renderCB, RwBool texCoords1);

// the render callback's meshes, as RxD3D9InstanceData gave them on PC
RwInt32 PortPipeGetNumMeshes(RwResEntry *repEntry);
RpMaterial *PortPipeGetMeshMaterial(RwResEntry *repEntry, RwInt32 mesh);
RwBool PortPipeGetMeshVertexAlpha(RwResEntry *repEntry, RwInt32 mesh);

// is lighting on for this atomic (D3DRS_LIGHTING), set by the node's lighting callback
RwBool PortPipeLightingEnabled();

// draws one mesh as RWMBR's default render callback does (its material, alpha and texture), with whatever env map and
// specular are set
void PortPipeDrawMesh(RwResEntry *repEntry, RwInt32 mesh, RwUInt32 flags);

// D3D9's texture stage 1: the texture (wrapped) at the camera-space normal (D3DTSS_TCI_CAMERASPACENORMAL), or at the
// second texture coordinates as (u, v, 1), each through the transform's rows u, v and w (the projection's divisor,
// D3DTTFF_PROJECTED; (0, 0, 0, 1) when not projected) of the input as (x, y, z, 1); the result is stage 0's blended
// with the map by blend (D3DTOP_BLENDFACTORALPHA) plus the map times coefficient (D3DTA_TFACTOR) and the diffuse colour
// times diffuseWeight (D3DTA_DIFFUSE), D3DTOP_MULTIPLYADD's
void PortPipeSetEnvMap(RwTexture *texture, RwBool fromTexCoords1, const RwReal *u, const RwReal *v, const RwReal *w,
                       RwReal coefficient, RwReal diffuseWeight, RwReal blend);
void PortPipeResetEnvMap();

// a directional light (direction: the way it shines, as D3DLIGHT9's Direction) with D3D9's specular (the light's times
// the material's, materialSpecular, to the power), and its own ambient and diffuse, as one more light
void PortPipeSetSpecular(const RwV3d *direction, const RwRGBAReal *lightSpecular, RwReal materialSpecular, RwReal power,
                         RwReal lightAmbient, RwReal lightDiffuse);
void PortPipeResetSpecular();
