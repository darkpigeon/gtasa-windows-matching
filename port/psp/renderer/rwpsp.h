// RenderWare 3.6's device on the PSP's GE (renderer/rwpsp_*.cpp): what the device, the rasters and the pipelines share.
// The design follows reVC-psp's librw backend (vendor/librw/src/psp): rasters and models are kept in the layout the GE
// reads (swizzled 4- and 8-bit palettes, 16-bit colour, vertices with the GE's own attribute order), so that nothing is
// converted while the game runs, and the display list is written through the cache.
#pragma once

#include <malloc.h>

#include <rwcore.h>
#include <rpworld.h>

#include <pspgu.h>
#include <stdint.h>

#define RWPSP_SCREEN_WIDTH 480
#define RWPSP_SCREEN_HEIGHT 272
#define RWPSP_BUFFER_WIDTH 512

// The native texture chunk's platform id ("PSP\0"), as port/psp/tools/pspconv_sa.py writes it: see
// rwpsp_raster.cpp's NativeTextureRead for the layout
#define RWPSP_PLATFORM_ID 0x00505350u
// PC's (D3D9's) native textures, read and converted at run time where a file hasn't been converted
#define RWPSP_PLATFORM_D3D9 9u

// the GE's pixel formats (GU_PSM_*)
enum
{
    RWPSP_PSM_5650 = 0,
    RWPSP_PSM_5551 = 1,
    RWPSP_PSM_4444 = 2,
    RWPSP_PSM_8888 = 3,
    RWPSP_PSM_T4 = 4,
    RWPSP_PSM_T8 = 5,
};

enum { RWPSP_MAXLEVELS = 8 };

// a raster's GE side (the raster plugin RwRasterRegisterPlugin gives the device)
struct RwPspRaster
{
    uint8_t *data;        // the levels, one 16-byte aligned block (RAM, or VRAM for a camera texture)
    uint32_t *palette;    // the CLUT, 8888, 16-byte aligned: 16 or 256 entries
    uint32_t levelOffset[RWPSP_MAXLEVELS];
    uint16_t levelWidth[RWPSP_MAXLEVELS];     // powers of two, as the GE is given them
    uint16_t levelHeight[RWPSP_MAXLEVELS];
    uint16_t levelBufWidth[RWPSP_MAXLEVELS];  // the texture buffer's width in pixels
    uint32_t dataSize;
    uint8_t psm;
    uint8_t numLevels;
    uint8_t swizzled;
    uint8_t hasAlpha;
    uint8_t ownsData;
    uint8_t vram;        // in VRAM: a camera texture, or the frame buffer (a camera raster's)
    uint8_t lockedLevel;
    uint8_t lockedWrite;
    uint8_t cutout;      // its alpha only 0 or 255 (trees, fences, bushes): drawn with the alpha test, no blending
    uint8_t *lockBuffer;  // a lock's pixels in D3D9's layout (B, G, R, A), which the game's code writes
    struct RwPspSharedTexture *share;  // its levels and palette shared with identical textures of other TXDs
    RwPspRaster *shareNext;            // the next raster sharing them (rwpsp_raster.cpp's list)
};

extern RwInt32 rwPspRasterOffset;
#define RWPSPRASTER(raster) ((RwPspRaster *)(((RwUInt8 *)(raster)) + rwPspRasterOffset))

// ---- the device (rwpsp_device.cpp) ----

extern "C" RwDevice *_rwDeviceGetHandle(void);
bool rwPspDeviceOpen();
void rwPspDeviceClose();

// the GE's state as RenderWare's render states set it, and the device's caches
struct RwPspState
{
    RwRaster *textureRaster;
    RwTextureAddressMode addressU, addressV;
    RwTextureFilterMode filter;
    bool zTest, zWrite;
    bool vertexAlpha;
    RwBlendFunction srcBlend, destBlend;
    bool fog;
    RwUInt32 fogColour;
    RwCullMode cull;
    RwAlphaTestFunction alphaFunc;
    RwUInt32 alphaRef;
    RwShadeMode shade;
    RwUInt32 borderColour;
};
extern RwPspState rwPspState;

// the camera that's being drawn, and its matrices for the pipelines
struct RwPspCamera
{
    RwCamera *camera;
    ScePspFMatrix4 view;        // world to camera
    ScePspFMatrix4 projection;
    float nearPlane, farPlane;
    RwV3d position;
    RwV3d at;
};
extern RwPspCamera rwPspCamera;

// The state the draw needs before a primitive: the texture, blending, alpha test, z, fog and culling (only what
// changed since the last is sent)
void rwPspFlushState();
// a texture for the next draws (NULL: none)
void rwPspSetTexture(RwRaster *raster, RwTextureAddressMode u, RwTextureAddressMode v, RwTextureFilterMode filter);
void rwPspSetTextureRaster(RwRaster *raster);
// blending on for vertex alpha or a texture with alpha, as D3D9's driver does
void rwPspSetVertexAlpha(bool on);
// the world matrix of the next draws
// The GE's matrices are camera relative: its view matrix has no translation, and a model matrix goes to it with the
// camera's position taken off its translation here, on the CPU in full floats. The GE keeps a matrix's numbers as
// 24-bit floats (16 bits of mantissa): a translation of 2500 (Grove Street) in steps of 4 cm, so a moving car or
// character, and the camera, jumped between them and shook against the still buildings. rwPspCamera.view keeps the
// whole matrix for the CPU's own uses (the clipper).
void rwPspSetModel(const ScePspFMatrix4 &world);
void rwPspSetWorldMatrix(const RwMatrix *matrix);
void rwPspSetIdentityWorld();  // (vertices in world space)
void rwPspSetBoneMatrix(int slot, const ScePspFMatrix4 *bone);
// RwMatrix to the GE's 4x4
void rwPspMatrix(ScePspFMatrix4 *out, const RwMatrix *in);
// Direct GE primitive submission with stall updates batched every 16 draws (after reVC-psp's drawArray/kickGE)
void rwPspDrawArray(int prim, int vtype, int count, const void *indices, const void *vertices);
void rwPspKickGe();
bool rwPspEmitBindRaster(RwRaster *top, RwPspRaster *ext);  // (false: no room left in the list)
void rwPspResetTexScaleCache();
void rwPspInvalidateTexScaleCache();
// Baked static model GE CALL subroutines (after reVC-psp's bakePool)
void rwPspBakeInvalidate();
bool rwPspBakeCanUse();
uint32_t rwPspBakeContextKey(bool lit, uint32_t ambientGe, uint32_t geomFlags);
unsigned int *rwPspBakeRecordStart(bool lit);
uint32_t *rwPspBakeRecordEnd(unsigned int *start);
bool rwPspBakeReplay(uint32_t *baked, bool lit);
extern uint32_t rwPspBakeEpoch;
extern uint32_t rwPspBakeStats[6];
// 2D HUD display-list capture and half-rate replay (after reVC-psp's overlayBegin/End/Replay)
void rwPspOverlayBegin();
void rwPspOverlayEnd();
bool rwPspOverlayReplay();
void rwPspOverlayInvalidate();
// memory in the frame's display list (sceGuGetMemory), for vertices drawn this frame
// memory in this frame's display list. kind: what it's for (the log's breakdown, and its reserve: the 3D's
// RWPSP_LIST_3D and RWPSP_LIST_CLIP stop well before the list's end, so the HUD and the 2D, drawn last, still fit)
enum { RWPSP_LIST_CLIP, RWPSP_LIST_3D, RWPSP_LIST_2D, RWPSP_LIST_KINDS };
void *rwPspFrameMemory(unsigned int bytes, int kind);
// the frame's start: the wait for the last frame's list and the vertical blank, then the new list (the first draw does
// it otherwise); Main.cpp calls it before the render, so the profiler's render doesn't count the wait
void rwPspBeginFrame();
// room in the list for a model's draw (its commands): false, and the draw counted as dropped, when the list is
// down to the 3D's reserve
bool rwPspListRoomForModel();
// how many draws a frame (the log)
extern unsigned int rwPspDrawCalls, rwPspTriangles;
// the GE's z for RenderWare's Im2D z (0 near .. 1 far)
unsigned short rwPspIm2DDepth(float z);

// ---- rasters (rwpsp_raster.cpp) ----

bool rwPspRasterPluginAttach();
RwBool rwPspRasterCreate(void *, void *raster, RwInt32 flags);
RwBool rwPspRasterDestroy(void *, void *raster, RwInt32);
RwBool rwPspRasterLock(void *pixels, void *raster, RwInt32 flags);
RwBool rwPspRasterUnlock(void *, void *raster, RwInt32);
RwBool rwPspRasterLockPalette(void *palette, void *raster, RwInt32 flags);
RwBool rwPspRasterUnlockPalette(void *, void *raster, RwInt32);
RwBool rwPspRasterGetMipLevels(void *count, void *raster, RwInt32);
RwBool rwPspRasterSubRaster(void *sub, void *parent, RwInt32);
RwBool rwPspRasterSetImage(void *raster, void *image, RwInt32);
RwBool rwPspImageGetRaster(void *image, void *raster, RwInt32);
RwBool rwPspImageFindRasterFormat(void *raster, void *image, RwInt32 flags);
RwBool rwPspNativeTextureRead(void *stream, void *texture, RwInt32);
RwBool rwPspNativeTextureWrite(void *stream, void *texture, RwInt32);
RwBool rwPspNativeTextureGetSize(void *size, void *texture, RwInt32);
RwBool rwPspTextureSetRaster(void *texture, void *raster, RwInt32);
// the GE's texture state for a raster (level 0 up to its levels; the CLUT)
bool rwPspBindRaster(RwRaster *raster);  // (false: nothing bound, the raster has no pixels or no room)
// a texture's width in the GE's texels, for Im2D's through mode (its first level's)
void rwPspRasterSize(RwRaster *raster, int *width, int *height);
// the largest texture side a PC texture is shrunk to when read at run time (psp_settings.txt can't change it: the
// converter makes the textures the game should have)
extern int rwPspMaxRuntimeTexture;
// 16-byte aligned memory for the GE
// (inline: a refusal's log names the caller, not this)
inline void *rwPspMalloc16(unsigned int size) { return memalign(16, size); }
void rwPspFree16(void *p);
// memory the GE may still read (a model's vertices, a texture's levels): freed once the frame that may have drawn
// with it is done (the next frame's start, after the GE's sync), never while a display list could reach it
void rwPspDeferFree(void *p);
void rwPspDeferVramFree(void *p);
void rwPspSyncAndFlushFrees();
bool rwPspFlushDeferredOnOom();
bool rwPspPurgeInstancesOnOom();
void rwPspPurgeForRestart();
bool rwPspFrameOpen();
int rwPspDeferredCount();
extern bool rwPspVramAutoStream;
// a raster going away: the device's texture cache forgets it (another may be made at its address)
void rwPspForgetRaster(RwRaster *raster);
// VRAM, after the frame buffers: camera textures (the post effects' copies of the screen, real-time shadows)
void *rwPspVramAlloc(unsigned int size);
void rwPspVramFree(void *p);
unsigned int rwPspVramFreeBytes();
// a texture's levels moved into free VRAM (the fonts, HUD and particles, loaded the whole time): false when it
// doesn't fit (keeping reserveBytes free for camera textures) or other rasters share them
bool rwPspRasterToVram(RwRaster *raster, unsigned int reserveBytes);
// texture sharing's counts, for the log: textures read, shared, bytes saved
extern unsigned int rwPspShareStats[3];
// the texture coordinates' scale and offset of the next draws, on top of the raster's own (a model with 16-bit UVs:
// rwpsp_pipes.cpp); (1, 1, 0, 0) for none
void rwPspSetUVTransform(float scaleU, float scaleV, float offsetU, float offsetV);
// the frame buffers (draw and display) and the depth buffer, in VRAM (relative pointers, as sceGuDrawBuffer takes)
extern void *rwPspDrawBuffer, *rwPspDisplayBuffer, *rwPspDepthBuffer;

// ---- pipelines (rwpsp_pipes.cpp) ----

void rwPspPipesOpen();
void rwPspPipesClose();
// the lights for an atomic or a sector (the world's ambient and directional lights, and the local ones near it): true
// when it's lit
bool rwPspSetupLights(RpAtomic *atomic, RpWorldSector *sector);
void rwPspInvalidateLightCache();
void rwPspInvalidateMaterialCache(bool resetLights);
void rwPspDisableDiffuseLights();
// the material's colour and the lights' maths on the GE (after reVC-psp's setMaterialLighting)
void rwPspSetMaterial(const RwRGBA &colour, const RwSurfaceProperties &surface, RwUInt32 geometryFlags, bool prelit,
                      bool lit);
// the GE's copy of a geometry: made at its first draw, again when the geometry was locked since
// a geometry's GE copy

struct RwPspTessCell
{
    float cx, cy, cz;
    float hx, hy, hz;
};

struct RwPspTessChunk
{
    unsigned int first, count;
    unsigned char cell;
};

struct RwPspMesh
{
    RpMaterial *material;
    unsigned int firstIndex, numIndices;
    unsigned char primitive;  // GU_TRIANGLES or GU_TRIANGLE_STRIP
    unsigned char vertexAlpha;
    // a skinned mesh's batches
    unsigned short firstBatch, numBatches;
    // 8x8 spatial clipping chunks (large rigid world meshes)
    unsigned short firstChunk, numChunks;
};

struct RwPspBatch
{
    unsigned int vertexOffset;  // bytes into the instance's vertices
    unsigned int firstIndex, numIndices;
    unsigned char numBones;
    unsigned char bones[8];
    unsigned char primitive;    // GU_TRIANGLES or GU_TRIANGLE_STRIP
    unsigned int vtype, stride;
};

struct RwPspInstance
{
    // compact formats (16-bit positions relative to the model's centre, 16-bit UVs relative to their range): the
    // GE reads them as fractions (q / 32768) and the world matrix and texture scale turn them back
    bool compactPos, compactUV;
    bool colour16;        // the prelit colours as the GE's 5650 (the converter's, PSPMODEL_FLAG_COLOUR16; opaque)
    float posStep;        // model units a step of a 16-bit position
    float posCenter[3];
    float uvOffset[2], uvRange[2];
    RwResEntry *resEntry;
    uint8_t *vertices;
    uint16_t *indices;
    unsigned int numVertices, stride, vtype;
    unsigned int offUV, offColour, offNormal, offPos;
    unsigned short serialNum;
    bool skinned;
    int numMeshes;
    RwPspMesh *meshes;
    int numBatches;
    RwPspBatch *batches;
    // 8x8 spatial clipping grid (built lazily on first near-plane/guard-band intersection)
    bool chunksTried;
    uint16_t *chunkIndices;  // non-NULL only when original meshes were strips
    RwPspTessCell *cells;
    RwPspTessChunk *chunks;
    int numCells, numChunks;
    // Baked GE CALL display-list subroutines (up to 4 contexts per instance)
    uint32_t *bake[4];
    uint32_t bakeKey[4];
    uint32_t bakeEpoch[4];
    uint32_t bakeRecEpoch;
    uint32_t bakeTris;
    uint16_t bakeDraws;
    uint8_t bakeNext, bakeRecords;
    bool nativeOwned;
    unsigned int heapBytes;
};

extern unsigned int rwPspNativeStats[3];  // native rigid loaded, native skinned loaded, bytes
void rwPspExtractNativePrelitColours(RpGeometry *geometry, RwRGBA *dayOut);
void rwPspUpdateNativePrelitColours(RpGeometry *geometry, const RwRGBA *dayTable, const RwRGBA *nightTable,
                                    float balance);

RwPspInstance *rwPspInstanceGeometry(RpAtomic *atomic, RpGeometry *geometry, bool skinned);
bool rwPspBeginAtomic(RpAtomic *atomic, RpGeometry *geometry, RwPspInstance *instance, bool lit);
void rwPspDrawMesh(RwPspInstance *instance, int mesh, RwUInt32 flags, bool lit);
void rwPspEndAtomic(RwPspInstance *instance);
void rwPspDrawInstance(RpAtomic *atomic, RpGeometry *geometry, RwPspInstance *instance, RwUInt32 flags, bool lit);
// matfx and the car pipeline's second pass: the environment map over a mesh (reflections)
void rwPspDrawEnvMapPass(RwPspInstance *instance, int mesh, RwTexture *envTexture, float coefficient);
// the default atomic pipeline's node (also the game's custom pipelines'), and the skin pipeline's
RxNodeDefinition *rwPspAtomicNode();
RxNodeDefinition *rwPspSkinNode();
