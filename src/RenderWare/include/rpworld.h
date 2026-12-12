/* rpworld.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPWORLD_H
#define RPWORLD_H

#include "rwcore.h"
#include "rpcriter.h"

/* RwObject types */
#define rpWORLD 7
#define rpGEOMETRY 8

#define RPMESHGLOBAL(var) (RWPLUGINOFFSET(rpMeshGlobals, RwEngineInstance, meshModule.globalsOffset)->var)
/* a mesh header's primitive type */
#define RpMeshHeaderGetPrimType(_mshHdr) \
    ((RwPrimitiveType)RPMESHGLOBAL(meshFlagsToPrimType)[(_mshHdr)->flags & rpMESHHEADERPRIMMASK])


/* a compressed normal (RpVertexNormal: signed bytes over 127) as a vector */
#define RPV3DFROMVERTEXNORMAL(v, n) \
    (v).x = ((RwReal)((n).x)) * (((RwReal)1) / ((RwReal)127)); \
    (v).y = ((RwReal)((n).y)) * (((RwReal)1) / ((RwReal)127)); \
    (v).z = ((RwReal)((n).z)) * (((RwReal)1) / ((RwReal)127))

/* a spot light's cone: its angle, and the -cos(angle) of streams older than 3.03, which keep its tangent */
#define rpLIGHTMINCONEANGLE ((RwReal)0.0f)
#define rpLIGHTMAXCONEANGLE (rwPIOVER2)
#define RWMINUSCOSFROMTAN(_minusCosAngle, _tanAngle) \
    MACRO_START \
    { \
        const RwReal _cos2 = ((RwReal)1) / (((RwReal)1) + (_tanAngle) * (_tanAngle)); \
        rwSqrtMacro(&(_minusCosAngle), _cos2); \
        (_minusCosAngle) = -(_minusCosAngle); \
    } \
    MACRO_STOP

/* the D3D9 vertex shaders' constant registers: the transform's four, the ambient light, then the lights */
#define RWD3D9VSCONST_TRANSFORM_OFFSET 0
#define RWD3D9VSCONST_AMBIENT_OFFSET 4
#define RWD3D9VSCONST_LIGHTS_OFFSET 5

/* what a D3D9 resource entry's owner is */
#define RWD9DOBJECTGETTYPE(object) (((const RwObject *)(object))->type)
#define RWD9DOBJECTISGEOMETRY(object) (RWD9DOBJECTGETTYPE(object) == rpGEOMETRY)
#define RWD9DOBJECTISATOMIC(object) (RWD9DOBJECTGETTYPE(object) == rpATOMIC)
#define RWD9DOBJECTISWORLDSECTOR(object) (RWD9DOBJECTGETTYPE(object) == (RwUInt8)rwSECTORATOMIC)

/* accessors */
#define RpAtomicGetPipelineMacro(_atomic, _pipeline) ((*(_pipeline) = (_atomic)->pipeline), (_atomic))
#define RpAtomicGetPipeline(_atomic, _pipeline) RpAtomicGetPipelineMacro(_atomic, _pipeline)
#define RpGeometryGetNumMaterialsMacro(_geometry) ((_geometry)->matList.numMaterials)
#define RpGeometryGetNumMaterials(_geometry) RpGeometryGetNumMaterialsMacro(_geometry)
#define RpLightGetColorMacro(_light) (&((_light)->color))
#define RpLightGetColor(_light) RpLightGetColorMacro(_light)
#define RpLightGetRadiusMacro(_light) ((_light)->radius)
#define RpLightGetRadius(_light) RpLightGetRadiusMacro(_light)
#define RpWorldSectorGetTightBBoxMacro(_sector) (&((_sector)->tightBoundingBox))
#define RpWorldSectorGetTightBBox(_sector) RpWorldSectorGetTightBBoxMacro(_sector)
#define RpWorldSectorSetPipelineMacro(_sector, _pipeline) (((_sector)->pipeline = (_pipeline)), (_sector))
#define RpWorldSectorSetPipeline(_sector, _pipeline) RpWorldSectorSetPipelineMacro(_sector, _pipeline)

#define RpAtomicGetBoundingSphere(_atomic) \
    ((((_atomic)->interpolator.flags & rpINTERPOLATORDIRTYSPHERE) ? _rpAtomicResyncInterpolatedSphere(_atomic), \
      0                                                           : 0), \
     &((_atomic)->boundingSphere))
#define RpAtomicGetClump(_atomic) RpAtomicGetClumpMacro(_atomic)
#define RpAtomicGetClumpMacro(_atomic) ((_atomic)->clump)
#define RpAtomicGetFlags(_atomic) (((const RwObject *)(_atomic))->flags)
#define RpAtomicGetFrame(_atomic) RpAtomicGetFrameMacro(_atomic)
#define RpAtomicGetFrameMacro(_atomic) ((RwFrame *)rwObjectGetParent(_atomic))
#define RpAtomicGetGeometry(_atomic) ((_atomic)->geometry)
#define RpAtomicGetRenderCallBack(_atomic) ((_atomic)->renderCallBack)
#define RpAtomicRender(_atomic) ((_atomic)->renderCallBack(_atomic))
#define RpAtomicSetFlags(_atomic, _flags) (((RwObject *)(_atomic))->flags = (RwUInt8)(_flags))
#define RpAtomicSetPipeline(_atomic, _pipeline) ((_atomic)->pipeline = (_pipeline), (_atomic))
#define RpAtomicSetRenderCallBack(_atomic, _callback) \
    do \
    { \
        (_atomic)->renderCallBack = (_callback); \
        if (!(_atomic)->renderCallBack) \
            (_atomic)->renderCallBack = AtomicDefaultRenderCallBack; \
    } while (0)
#define RpClumpGetFrame(_clump) ((RwFrame *)rwObjectGetParent((_clump)))
#define RpClumpSetFrame(_clump, _frame) (rwObjectSetParent((_clump), (_frame)), (_clump))
#define RpGeometryGetFlags(_geometry) ((_geometry)->flags)
#define RpGeometryGetMaterial(_geometry, _num) (((_geometry)->matList.materials)[(_num)])
#define RpGeometryGetMorphTarget(_geometry, _index) (&((_geometry)->morphTarget[(_index)]))
#define RpGeometryGetNumMorphTargets(_geometry) ((_geometry)->numMorphTargets)
#define RpGeometryGetNumTexCoordSets(_geometry) ((_geometry)->numTexCoordSets)
#define RpGeometryGetNumVertices(_geometry) ((_geometry)->numVertices)
#define RpGeometryGetPreLightColors(_geometry) ((_geometry)->preLitLum)
#define RpGeometryGetTriangles(_geometry) ((_geometry)->triangles)
#define RpGeometryGetVertexTexCoords(_geometry, _uvIndex) ((_geometry)->texCoords[(_uvIndex) - 1])
#define RpGeometrySetFlags(_geometry, _flags) (((_geometry)->flags = (_flags)), (_geometry))
#define RpLightGetFlags(_light) ((_light)->object.object.flags)
#define RpLightGetFrame(_light) ((RwFrame *)rwObjectGetParent((_light)))
#define RpLightGetType(_light) ((RpLightType)rwObjectGetSubType((_light)))
#define RpLightSetFlags(_light, _flags) ((_light)->object.object.flags = (RwUInt8)(_flags))
#define RpLightSetFrame(_light, _frame) (_rwObjectHasFrameSetFrame((_light), (_frame)), (_light))
#define RpMaterialGetColor(_material) (&((_material)->color))
#define RpMaterialGetTexture(_material) ((_material)->texture)
#define RpMaterialSetColor(_material, _color) (((_material)->color = *(_color)), (_material))
#define RpMaterialSetSurfaceProperties(_material, _surfProps) (((_material)->surfaceProps = *(_surfProps)), (_material))
#define RpMorphTargetGetVertices(_mt) ((_mt)->verts)
#define RpMorphTargetSetBoundingSphere(_mt, _sphere) (((_mt)->boundingSphere = *(_sphere)), (_mt))
#define RpWorldGetFlags(_world) ((_world)->flags)
#define rpATOMIC 1
#define rpCLUMP 2
#define rpGEOMETRYTEXCOORDSETS(_num) (((_num) & 0xff) << 16)
#define rpLIGHT 3
#define rpWORLDMAXBSPDEPTH 64
#define rpWORLDTEXCOORDSETS(_num) (((_num) & 0xff) << 16)
#define RpAtomicGetBoundingSphereMacro(_atomic) RpAtomicGetBoundingSphere(_atomic)
#define RpAtomicGetFlagsMacro(_atomic) RpAtomicGetFlags(_atomic)
#define RpAtomicGetGeometryMacro(_atomic) RpAtomicGetGeometry(_atomic)
#define RpAtomicGetRenderCallBackMacro(_atomic) RpAtomicGetRenderCallBack(_atomic)
#define RpAtomicRenderMacro(_atomic) RpAtomicRender(_atomic)
#define RpAtomicSetFlagsMacro(_atomic, _flags) RpAtomicSetFlags(_atomic, _flags)
#define RpAtomicSetPipelineMacro(_atomic, _pipeline) RpAtomicSetPipeline(_atomic, _pipeline)
#define RpAtomicSetRenderCallBackMacro(_atomic, _callback) RpAtomicSetRenderCallBack(_atomic, _callback)
#define RpClumpGetFrameMacro(_clump) RpClumpGetFrame(_clump)
#define RpClumpSetFrameMacro(_clump, _frame) RpClumpSetFrame(_clump, _frame)
#define RpGeometryGetFlagsMacro(_geometry) RpGeometryGetFlags(_geometry)
#define RpGeometryGetMaterialMacro(_geometry, _num) RpGeometryGetMaterial(_geometry, _num)
#define RpGeometryGetMorphTargetMacro(_geometry, _index) RpGeometryGetMorphTarget(_geometry, _index)
#define RpGeometryGetNumMorphTargetsMacro(_geometry) RpGeometryGetNumMorphTargets(_geometry)
#define RpGeometryGetNumTexCoordSetsMacro(_geometry) RpGeometryGetNumTexCoordSets(_geometry)
#define RpGeometryGetNumVerticesMacro(_geometry) RpGeometryGetNumVertices(_geometry)
#define RpGeometryGetPreLightColorsMacro(_geometry) RpGeometryGetPreLightColors(_geometry)
#define RpGeometryGetTrianglesMacro(_geometry) RpGeometryGetTriangles(_geometry)
#define RpGeometryGetVertexTexCoordsMacro(_geometry, _uvIndex) RpGeometryGetVertexTexCoords(_geometry, _uvIndex)
#define RpGeometrySetFlagsMacro(_geometry, _flags) RpGeometrySetFlags(_geometry, _flags)
#define RpLightGetFlagsMacro(_light) RpLightGetFlags(_light)
#define RpLightGetFrameMacro(_light) RpLightGetFrame(_light)
#define RpLightGetTypeMacro(_light) RpLightGetType(_light)
#define RpLightSetFlagsMacro(_light, _flags) RpLightSetFlags(_light, _flags)
#define RpLightSetFrameMacro(_light, _frame) RpLightSetFrame(_light, _frame)
#define RpMaterialGetColorMacro(_material) RpMaterialGetColor(_material)
#define RpMaterialGetTextureMacro(_material) RpMaterialGetTexture(_material)
#define RpMaterialSetColorMacro(_material, _color) RpMaterialSetColor(_material, _color)
#define RpMaterialSetSurfacePropertiesMacro(_material, _surfProps) RpMaterialSetSurfaceProperties(_material, _surfProps)
#define RpMorphTargetGetVerticesMacro(_mt) RpMorphTargetGetVertices(_mt)
#define RpMorphTargetSetBoundingSphereMacro(_mt, _sphere) RpMorphTargetSetBoundingSphere(_mt, _sphere)
#define RpWorldGetFlagsMacro(_world) RpWorldGetFlags(_world)

typedef struct RpAtomic RpAtomic;
typedef struct RpBuildMesh RpBuildMesh;
typedef struct RpClumpChunkInfo RpClumpChunkInfo;
typedef struct RpGeometryChunkInfo RpGeometryChunkInfo;
typedef struct RpInterpolator RpInterpolator;
typedef struct RpLightChunkInfo RpLightChunkInfo;
typedef struct RpLightTie RpLightTie;
typedef struct RpMaterial RpMaterial;
typedef struct RpMaterialChunkInfo RpMaterialChunkInfo;
typedef struct RpMaterialList RpMaterialList;
typedef struct RpMorphTarget RpMorphTarget;
typedef struct RpPlaneSector RpPlaneSector;
typedef struct RpPlaneSectorChunkInfo RpPlaneSectorChunkInfo;
typedef struct RpSector RpSector;
typedef struct RpTie RpTie;
typedef struct RpTriStripData RpTriStripData;
typedef struct RpTriStripEdge RpTriStripEdge;
typedef struct RpTriStripMesh RpTriStripMesh;
typedef struct RpTriStripPolygon RpTriStripPolygon;
typedef struct RpTriStripTunnelData RpTriStripTunnelData;
typedef struct RpVertexNormal RpVertexNormal;
typedef struct RpWorld RpWorld;
typedef struct RpWorldChunkInfoSector RpWorldSectorChunkInfo;
typedef struct RpClumpChunkInfo _rpClump;
typedef struct RpGeometryChunkInfo _rpGeometry;
typedef struct RpLightChunkInfo _rpLight;
typedef struct RpMaterialChunkInfo _rpMaterial;
typedef struct RpPlaneSectorChunkInfo _rpPlaneSector;
typedef struct RpWorldChunkInfo _rpWorld;
typedef struct RpWorldChunkInfoSector _rpWorldSector;
typedef struct rpMeshGlobals rpMeshGlobals;
typedef struct RpTriangle RpTriangle;
typedef struct RpWorldChunkInfo RpWorldChunkInfo;
typedef struct RpWorldChunkInfoSector RpWorldChunkInfoSector;
typedef struct rpWorldChunkInfo34000 rpWorldChunkInfo34000;
typedef struct RpLight RpLight;
typedef struct RpClump RpClump;
typedef struct RpWorldSector RpWorldSector;
typedef struct RpBuildMeshTriangle RpBuildMeshTriangle;
typedef struct RpGeometry RpGeometry;
typedef struct RpMeshHeader RpMeshHeader;
typedef struct RpMesh RpMesh;
typedef struct RpPolygon RpPolygon;
typedef struct RpD3D9AttenuationParams RpD3D9AttenuationParams;
typedef struct RxD3D9InstanceData RxD3D9InstanceData;
typedef struct RxD3D9ResEntryHeader RxD3D9ResEntryHeader;
typedef struct _rpD3D9VertexShaderDescriptor _rpD3D9VertexShaderDescriptor;
typedef struct _rpD3D9VertexShaderDispatchDescriptor _rpD3D9VertexShaderDispatchDescriptor;

enum e_rwdb_CriterionWorld
{
    E_RP_WORLD_INVSPHERE,
    E_RP_WORLD_INVINTERSECTION,
    E_RP_WORLD_MATRANGE,
    E_RP_WORLD_CLUMPINWORLD,
    E_RP_WORLD_CLUMPNOTINWORLD,
    E_RP_WORLD_ATOMICNOFRAME,
    E_RP_WORLD_TOOMANYVERTICES,
    e_rwdb_CriterionWorldLAST = 2147483647,
};
typedef enum e_rwdb_CriterionWorld e_rwdb_CriterionWorld;

enum RpAtomicFlag
{
    rpATOMICCOLLISIONTEST = 1,
    rpATOMICRENDER = 4,
    rpATOMICFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpAtomicFlag RpAtomicFlag;

enum RpAtomicPrivateFlag
{
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    rpATOMICPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpAtomicPrivateFlag RpAtomicPrivateFlag;

enum RpAtomicSetGeomFlag
{
    rpATOMICSAMEBOUNDINGSPHERE = 1,
    rpATOMICSETGEOMFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpAtomicSetGeomFlag RpAtomicSetGeomFlag;

enum RpGeometryLockMode
{
    rpGEOMETRYLOCKPOLYGONS = 1,
    rpGEOMETRYLOCKVERTICES,
    rpGEOMETRYLOCKNORMALS = 4,
    rpGEOMETRYLOCKPRELIGHT = 8,
    rpGEOMETRYLOCKTEXCOORDS = 16,
    rpGEOMETRYLOCKTEXCOORDS1 = 16,
    rpGEOMETRYLOCKTEXCOORDS2 = 32,
    rpGEOMETRYLOCKTEXCOORDS3 = 64,
    rpGEOMETRYLOCKTEXCOORDS4 = 128,
    rpGEOMETRYLOCKTEXCOORDS5 = 256,
    rpGEOMETRYLOCKTEXCOORDS6 = 512,
    rpGEOMETRYLOCKTEXCOORDS7 = 1024,
    rpGEOMETRYLOCKTEXCOORDS8 = 2048,
    rpGEOMETRYLOCKTEXCOORDSALL = 4080,
    rpGEOMETRYLOCKALL = 4095,
    rpGEOMETRYLOCKMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpGeometryLockMode RpGeometryLockMode;

enum RpInterpolatorFlag
{
    rpINTERPOLATORDIRTYINSTANCE = 1,
    rpINTERPOLATORDIRTYSPHERE,
    rpINTERPOLATORNOFRAMEDIRTY = 4,
    rpINTERPOLATORFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpInterpolatorFlag RpInterpolatorFlag;

enum RpLightFlag
{
    rpLIGHTLIGHTATOMICS = 1,
    rpLIGHTLIGHTWORLD,
    rpLIGHTFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpLightFlag RpLightFlag;

enum RpLightType
{
    rpNALIGHTTYPE,
    rpLIGHTDIRECTIONAL,
    rpLIGHTAMBIENT,
    rpLIGHTPOINT = 128,
    rpLIGHTSPOT,
    rpLIGHTSPOTSOFT,
    rpLIGHTTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpLightType RpLightType;

enum RpMeshHeaderFlags
{
    rpMESHHEADERTRISTRIP = 1,
    rpMESHHEADERTRIFAN,
    rpMESHHEADERLINELIST = 4,
    rpMESHHEADERPOLYLINE = 8,
    rpMESHHEADERPOINTLIST = 16,
    rpMESHHEADERPRIMMASK = 255,
    rpMESHHEADERUNINDEXED,
    rpMESHHEADERFLAGSFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpMeshHeaderFlags RpMeshHeaderFlags;

enum RpWorldFlag
{
    rpWORLDTRISTRIP = 1,
    rpWORLDPOSITIONS,
    rpWORLDTEXTURED = 4,
    rpWORLDPRELIT = 8,
    rpWORLDNORMALS = 16,
    rpWORLDLIGHT = 32,
    rpWORLDMODULATEMATERIALCOLOR = 64,
    rpWORLDTEXTURED2 = 128,
    rpWORLDNATIVE = 16777216,
    rpWORLDNATIVEINSTANCE = 33554432,
    rpWORLDFLAGSMASK = 255,
    rpWORLDNATIVEFLAGSMASK = 251658240,
    rpWORLDSECTORSOVERLAP = 1073741824,
    rpWORLDFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpWorldFlag RpWorldFlag;

enum RpWorldPrivateFlag
{
    rpWORLDSINGLEMALLOC = 1,
    rpWORLDPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpWorldPrivateFlag RpWorldPrivateFlag;

enum RpWorldRenderOrder
{
    rpWORLDRENDERNARENDERORDER,
    rpWORLDRENDERFRONT2BACK,
    rpWORLDRENDERBACK2FRONT,
    rpWORLDRENDERORDERFORCEENUMSIZEINT = 2147483647,
};
typedef enum RpWorldRenderOrder RpWorldRenderOrder;

enum RwCriterionWorldID
{
    rwID_NAWORLDID = 1280,
    rwID_MATERIALMODULE,
    rwID_MESHMODULE,
    rwID_GEOMETRYMODULE,
    rwID_CLUMPMODULE,
    rwID_LIGHTMODULE,
    rwID_COLLISIONMODULE,
    rwID_WORLDMODULE,
    rwID_RANDOMMODULE,
    rwID_WORLDOBJMODULE,
    rwID_SECTORMODULE,
    rwID_BINWORLDMODULE,
    rwID_WORLDPIPEMODULE = 1293,
    rwID_BINMESHPLUGIN,
    rwID_RXWORLDDEVICEMODULE,
    rwID_NATIVEDATAPLUGIN,
    rwID_VERTEXFMTPLUGIN,
    rwCRITERIONWORLDIDFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCriterionWorldID RwCriterionWorldID;

enum rpLightPrivateFlag
{
    rpLIGHTPRIVATENOCHROMA = 1,
    rpLIGHTPRIVATEFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum rpLightPrivateFlag rpLightPrivateFlag;

enum RpGeometryFlag
{
    rpGEOMETRYTRISTRIP = 0x00000001,
    rpGEOMETRYPOSITIONS = 0x00000002,
    rpGEOMETRYTEXTURED = 0x00000004,
    rpGEOMETRYPRELIT = 0x00000008,
    rpGEOMETRYNORMALS = 0x00000010,
    rpGEOMETRYLIGHT = 0x00000020,
    rpGEOMETRYMODULATEMATERIALCOLOR = 0x00000040,
    rpGEOMETRYTEXTURED2 = 0x00000080,
    rpGEOMETRYNATIVE = 0x01000000,
    rpGEOMETRYNATIVEINSTANCE = 0x02000000,
    rpGEOMETRYFLAGSMASK = 0x000000FF,
    rpGEOMETRYNATIVEFLAGSMASK = 0x0F000000,
    rpGEOMETRYFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpGeometryFlag RpGeometryFlag;

enum RpD3D9GeometryUsageFlag
{
    rpD3D9GEOMETRYUSAGE_DYNAMICPOSITIONS = 0x02,
    rpD3D9GEOMETRYUSAGE_DYNAMICNORMALS = 0x04,
    rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT = 0x08,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS1 = 0x10,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS2 = 0x20,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS3 = 0x40,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS4 = 0x80,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS5 = 0x100,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS6 = 0x200,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS7 = 0x400,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS8 = 0x800,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS = rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDS1,
    rpD3D9GEOMETRYUSAGE_DYNAMICTEXCOORDSALL = 0xff0,
    rpD3D9GEOMETRYUSAGE_DYNAMICMASK = 0xfff,
    rpD3D9GEOMETRYUSAGE_CREATETANGENTS = 0x10000,
    rpD3D9GEOMETRYUSAGEFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpD3D9GeometryUsageFlag RpD3D9GeometryUsageFlag;

enum RpD3D9WorldSectorUsageFlag
{
    rpD3D9WORLDSECTORUSAGE_CREATETANGENTS = 0x10000,
    rpD3D9WORLDSECTORUSAGEFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RpD3D9WorldSectorUsageFlag RpD3D9WorldSectorUsageFlag;

enum rwD3D9VertexShaderFogMode
{
    rwD3D9VERTEXSHADERFOG_NONE = 0,
    rwD3D9VERTEXSHADERFOG_LINEAR = 1,
    rwD3D9VERTEXSHADERFOG_EXP = 2,
    rwD3D9VERTEXSHADERFOG_EXP2 = 3,
    rwD3D9VERTEXSHADERFOG_MAX
};
typedef enum rwD3D9VertexShaderFogMode rwD3D9VertexShaderFogMode;

enum rwD3D9VertexShaderEffectType
{
    rwD3D9VERTEXSHADEREFFECT_NONE = 0,
    rwD3D9VERTEXSHADEREFFECT_BUMPMAP = 1,
    rwD3D9VERTEXSHADEREFFECT_ENVMAP = 2,
    rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP = 3,
    rwD3D9VERTEXSHADEREFFECT_DUAL = 4,
    rwD3D9VERTEXSHADEREFFECT_DUALREPLICATE = 5,
    rwD3D9VERTEXSHADEREFFECT_UVANIM = 6,
    rwD3D9VERTEXSHADEREFFECT_DUALUVANIM = 7,
    rwD3D9VERTEXSHADEREFFECT_NORMALMAP = 8,
    rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP = 9,
    rwD3D9VERTEXSHADEREFFECT_CUBEMAP = 10,
    rwD3D9VERTEXSHADEREFFECT_BUMPCUBEMAP = 11,
    rwD3D9VERTEXSHADEREFFECT_MAX = (1 << 6)
};
typedef enum rwD3D9VertexShaderEffectType rwD3D9VertexShaderEffectType;

typedef RpAtomic *(*RpAtomicCallBackRender)(RpAtomic *);

struct RpInterpolator
{
    RwInt32 flags;
    RwInt16 startMorphTarget;
    RwInt16 endMorphTarget;
    RwReal time;
    RwReal recipTime;
    RwReal position;
};

struct RpAtomic
{
    RwObjectHasFrame object;
    RwResEntry *repEntry;
    RpGeometry *geometry;
    RwSphere boundingSphere;
    RwSphere worldBoundingSphere;
    RpClump *clump;
    RwLLLink inClumpLink;
    RpAtomicCallBackRender renderCallBack;
    RpInterpolator interpolator;
    RwUInt16 renderFrame;
    RwUInt16 pad;
    RwLinkList llWorldSectorsInAtomic;
    RxPipeline *pipeline;
};

typedef RpAtomic *(*RpAtomicCallBack)(RpAtomic *, void *);

struct RpBuildMesh
{
    RwUInt32 triangleBufferSize;
    RwUInt32 numTriangles;
    RpBuildMeshTriangle *meshTriangles;
};

typedef RpClump *(*RpClumpCallBack)(RpClump *, void *);

struct RpClumpChunkInfo
{
    RwInt32 numAtomics;
    RwInt32 numLights;
    RwInt32 numCameras;
};

struct RpGeometryChunkInfo
{
    RwInt32 format;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
};

typedef void (*RpGeometrySortByMaterialCallBack)(const RpGeometry *, RpGeometry *, RwUInt16 *, RwUInt16);

typedef RpLight *(*RpLightCallBack)(RpLight *, void *);

struct RpLightChunkInfo
{
    RwReal radius;
    RwReal red;
    RwReal green;
    RwReal blue;
    RwReal minusCosAngle;
    RwUInt32 typeAndFlags;  
};

struct RpLightTie
{
    RwLLLink lightInWorldSector;
    RpLight *light;
    RwLLLink WorldSectorInLight;
    RpWorldSector *sect;
};

struct RpMaterial
{
    RwTexture *texture;
    RwRGBA color;
    RxPipeline *pipeline;
    RwSurfaceProperties surfaceProps;
    RwInt16 refCount;
    RwInt16 pad;
};

typedef RpMaterial *(*RpMaterialCallBack)(RpMaterial *, void *);

struct RpMaterialChunkInfo
{
    RwInt32 flags;
    RwRGBA color;
    RwInt32 unused;
    RwBool textured;
    RwSurfaceProperties surfaceProps;
};

struct RpMaterialList
{
    RpMaterial **materials;
    RwInt32 numMaterials;
    RwInt32 space;
};

typedef RpMesh *(*RpMeshCallBack)(RpMesh *, RpMeshHeader *, void *);

struct RpMorphTarget
{
    RpGeometry *parentGeom;
    RwSphere boundingSphere;
    RwV3d *verts;
    RwV3d *normals;
};

struct RpPlaneSector
{
    RwInt32 type;
    RwReal value;
    RpSector *leftSubTree;
    RpSector *rightSubTree;
    RwReal leftValue;
    RwReal rightValue;
};

struct RpPlaneSectorChunkInfo
{
    RwInt32 type;
    RwReal value;
    RwBool leftIsWorldSector;
    RwBool rightIsWorldSector;
    RwReal leftValue;
    RwReal rightValue;
};

struct RpSector
{
    RwInt32 type;
};

struct RpTie
{
    RwLLLink lAtomicInWorldSector;
    RpAtomic *apAtom;
    RwLLLink lWorldSectorInAtomic;
    RpWorldSector *worldSector;
};

typedef RwUInt32 (*RpTriStripCostCallBack)(RpTriStripPolygon *, RwUInt32, void *);

typedef RpTriStripMesh *(*RpTriStripMeshStripCallBack)(RpTriStripMesh *, void *);

struct RpTriStripData
{
    RwBool ignoreWinding;
    RpTriStripMeshStripCallBack stripCB;
    void *data;
};

struct RpTriStripEdge
{
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RpTriStripPolygon *poly1;
    RpTriStripPolygon *poly2;
    RxVertexIndex vert1;
    RxVertexIndex vert2;
    RwBool strip;
};

struct RpTriStripMesh
{
    RwUInt32 numPolygons;
    RwLinkList polygonEndList;
    RwLinkList polygonUsedList;
    RwLinkList polygonFreeList;
    RwLinkList edgeUsedList;
    RwLinkList edgeFreeList;
};

typedef RpMeshHeader *(*RpTriStripMeshCallBack)(RpBuildMesh *, void *);

struct RpTriStripPolygon
{
    RwLLLink inEndLink;
    RwLLLink inUsedLink;
    RwLLLink inFreeLink;
    RwUInt32 numEdges;
    RpTriStripEdge *edges[3];
    RxVertexIndex vertIndex[3];
    RwUInt32 testFrame;
};

struct RpTriStripTunnelData
{
    RwReal quality;
    RwUInt32 lengthLimit;
    RpTriStripCostCallBack costCB;
    void *data;
};

struct RpVertexNormal
{
    RwInt8 x;
    RwInt8 y;
    RwInt8 z;
    RwUInt8 pad;
};

typedef RpWorldSector *(*RpWorldSectorCallBackRender)(RpWorldSector *);

struct RpWorld
{
    RwObject object;
    RwUInt32 flags;
    RpWorldRenderOrder renderOrder;
    RpMaterialList matList;
    RpSector *rootSector;
    RwInt32 numTexCoordSets;
    RwInt32 numClumpsInWorld;
    RwLLLink *currentClumpLink;
    RwLinkList clumpList;
    RwLinkList lightList;
    RwLinkList directionalLightList;
    RwV3d worldOrigin;
    RwBBox boundingBox;
    RpWorldSectorCallBackRender renderCallBack;
    RxPipeline *pipeline;
};

typedef RpWorldSector *(*RpWorldSectorCallBack)(RpWorldSector *, void *);

struct rpMeshGlobals
{
    RwInt16 nextSerialNum;
    RwFreeList *triStripListEntryFreeList;
    RwUInt8 meshFlagsToPrimType[31];
    RwUInt8 primTypeToMeshFlags[7];
};

struct RpTriangle
{
    RwUInt16 vertIndex[3];
    RwUInt16 matIndex;
};

struct RpWorldChunkInfo
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
    RwBBox boundingBox;
};

struct RpWorldChunkInfoSector
{
    RwInt32 matListWindowBase;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwV3d inf;
    RwV3d sup;
    RwBool collSectorPresent;
    RwBool unused;
};

struct rpWorldChunkInfo34000
{
    RwBool rootIsWorldSector;
    RwV3d invWorldOrigin;
    RwSurfaceProperties surfaceProps;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numPlaneSectors;
    RwInt32 numWorldSectors;
    RwInt32 colSectorSize;
    RwInt32 format;
};

struct RpLight
{
    RwObjectHasFrame object;
    RwReal radius;
    RwRGBAReal color;
    RwReal minusCosAngle;
    RwLinkList WorldSectorsInLight;
    RwLLLink inWorld;
    RwUInt16 lightFrame;
    RwUInt16 pad;
};

struct RpClump
{
    RwObject object;
    RwLinkList atomicList;
    RwLinkList lightList;
    RwLinkList cameraList;
    RwLLLink inWorldLink;
    RpClumpCallBack callback;
};

struct RpWorldSector
{
    RwInt32 type;
    RpTriangle *triangles;
    RwV3d *vertices;
    RpVertexNormal *normals;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    RwRGBA *preLitLum;
    RwResEntry *repEntry;
    RwLinkList collAtomicsInWorldSector;
    RwLinkList lightsInWorldSector;
    RwBBox boundingBox;
    RwBBox tightBoundingBox;
    RpMeshHeader *mesh;
    RxPipeline *pipeline;
    RwUInt16 matListWindowBase;
    RwUInt16 numVertices;
    RwUInt16 numTriangles;
    RwUInt16 pad;
};

struct RpBuildMeshTriangle
{
    RwUInt16 vertIndex[3];
    RpMaterial *material;
    RwUInt16 matIndex;
    RwUInt16 textureIndex;
    RwUInt16 rasterIndex;
    RwUInt16 pipelineIndex;
};

struct RpGeometry
{
    RwObject object;
    RwUInt32 flags;
    RwUInt16 lockedSinceLastInst;
    RwInt16 refCount;
    RwInt32 numTriangles;
    RwInt32 numVertices;
    RwInt32 numMorphTargets;
    RwInt32 numTexCoordSets;
    RpMaterialList matList;
    RpTriangle *triangles;
    RwRGBA *preLitLum;
    RwTexCoords *texCoords[rwMAXTEXTURECOORDS];
    RpMeshHeader *mesh;
    RwResEntry *repEntry;
    RpMorphTarget *morphTarget;
};

struct RpMeshHeader
{
    RwUInt32 flags;
    RwUInt16 numMeshes;
    RwUInt16 serialNum;
    RwUInt32 totalIndicesInMesh;
    RwUInt32 firstMeshOffset;
};

struct RpMesh
{
    RxVertexIndex *indices;
    RwUInt32 numIndices;
    RpMaterial *material;
};

struct RpD3D9AttenuationParams
{
    RwReal constant;
    RwReal linear;
    RwReal quadratic;
};

struct RxD3D9InstanceData
{
    RwUInt32 numIndex;
    RwUInt32 minVert;
    RpMaterial *material;
    RwBool vertexAlpha;
    void *vertexShader;
    RwUInt32 baseIndex;
    RwUInt32 numVertices;
    RwUInt32 startIndex;
    RwUInt32 numPrimitives;
};

struct RxD3D9ResEntryHeader
{
    RwUInt32 serialNumber;
    RwUInt32 numMeshes;
    void *indexBuffer;
    RwUInt32 primType;
    RxD3D9VertexStream vertexStream[RWD3D9_MAX_VERTEX_STREAMS];
    RwBool useOffsets;
    void *vertexDeclaration;
    RwUInt32 totalNumIndex;
    RwUInt32 totalNumVertex;
};

typedef RwBool (*RxD3D9AllInOneInstanceCallBack)(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance);

typedef RwBool (*RxD3D9AllInOneReinstanceCallBack)(void *object, RwResEntry *resEntry, RxD3D9AllInOneInstanceCallBack instanceCallback);

typedef void (*RxD3D9AllInOneLightingCallBack)(void *object);

typedef void (*RxD3D9AllInOneRenderCallBack)(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags);

struct _rpD3D9VertexShaderDescriptor
{
    RwUInt8 numDirectionalLights : 4;
    RwUInt8 numPointLights : 4;
    RwUInt8 numSpotLights : 4;
    RwUInt8 numTexCoords : 4;
    RwUInt8 morphing : 1;
    RwUInt8 numWeights : 3;
    RwUInt8 prelit : 1;
    RwUInt8 normals : 1;
    RwUInt8 normalizeNormals : 1;
    RwUInt8 modulateMaterial : 1;
    RwUInt8 fogMode : 2;
    RwUInt8 effect : 6;
};

struct _rpD3D9VertexShaderDispatchDescriptor
{
    RwUInt8 offsetMaterialColor;
    RwUInt8 offsetFogRange;
    RwUInt8 offsetEffect;
    RwUInt8 offsetMorphingCoef;
    RwUInt8 offsetBoneMatrices;
    RwUInt8 pad[3];
};

typedef void (*_rxD3D9VertexShaderBeginCallBack)(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc);

typedef RwV4d *(*_rxD3D9VertexShaderLightingCallBack)(void *object, RwUInt32 type, RwV4d *shaderConstantPtr, _rpD3D9VertexShaderDescriptor *desc);

typedef void *(*_rxD3D9VertexShaderGetMaterialShaderCallBack)(const RpMaterial *material, _rpD3D9VertexShaderDescriptor *desc, _rpD3D9VertexShaderDispatchDescriptor *dispatch);

typedef void (*_rxD3D9VertexShaderMeshRenderCallBack)(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedMesh, const _rpD3D9VertexShaderDescriptor *desc, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);

typedef void (*_rxD3D9VertexShaderEndCallBack)(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc);

#ifdef __cplusplus
extern "C" {
#endif

extern RwModuleInfo meshModule;
extern RwPluginRegistry sectorTKList;
extern RwPluginRegistry worldTKList;
RpAtomic *AtomicDefaultRenderCallBack(RpAtomic *atomic);
RpAtomic *RpAtomicClone(RpAtomic *atomic);
RpAtomic *RpAtomicCreate(void);
RwBool RpAtomicDestroy(RpAtomic *atomic);
RpAtomic *RpAtomicForAllWorldSectors(RpAtomic *atomic, RpWorldSectorCallBack callback, void *data);
RwInt32 RpAtomicGetPluginOffset(RwUInt32 pluginID);
RpWorld *RpAtomicGetWorld(const RpAtomic *atomic);
const RwSphere *RpAtomicGetWorldBoundingSphere(RpAtomic *atomic);
RwBool RpAtomicInstance(RpAtomic *atomic);
RwInt32 RpAtomicRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpAtomicRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RxPipeline *RpAtomicSetDefaultPipeline(RxPipeline *pipeline);
RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame);
void RpAtomicSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RpAtomic *RpAtomicSetGeometry(RpAtomic *atomic, RpGeometry *geometry, RwUInt32 flags);
RwInt32 RpAtomicSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 RpAtomicSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
RwUInt32 RpAtomicStreamGetSize(RpAtomic *atomic);
RpAtomic *RpAtomicStreamRead(RwStream *stream);
RpAtomic *RpAtomicStreamWrite(RpAtomic *atomic, RwStream *stream);
RwBool RpAtomicValidatePlugins(const RpAtomic *atomic);
RpMeshHeader *RpBuildMeshGenerateDefaultIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateDefaultTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateExhaustiveIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateExhaustiveTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGeneratePreprocessIgnoreWindingTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGeneratePreprocessTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateTriStrip(RpBuildMesh *buildMesh, void *data);
RpMeshHeader *RpBuildMeshGenerateTrivialTriStrip(RpBuildMesh *buildMesh, void *data);
RpClump *RpClumpAddAtomic(RpClump *clump, RpAtomic *atomic);
RpClump *RpClumpAddCamera(RpClump *clump, RwCamera *camera);
RpClump *RpClumpAddLight(RpClump *clump, RpLight *light);
RpClump *RpClumpClone(RpClump *clump);
RpClump *RpClumpCreate(void);
RpClump *RpClumpCreateSpace(const RwV3d *position, RwReal radius);
RwBool RpClumpDestroy(RpClump *clump);
RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData);
RpClump *RpClumpForAllCameras(RpClump *clump, RwCameraCallBack callback, void *pData);
RpClump *RpClumpForAllLights(RpClump *clump, RpLightCallBack callback, void *pData);
RpClumpCallBack RpClumpGetCallBack(const RpClump *clump);
RwInt32 RpClumpGetNumAtomics(RpClump *clump);
RwInt32 RpClumpGetNumCameras(RpClump *clump);
RwInt32 RpClumpGetNumLights(RpClump *clump);
RwInt32 RpClumpGetPluginOffset(RwUInt32 pluginID);
RpWorld *RpClumpGetWorld(const RpClump *clump);
RwInt32 RpClumpRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpClumpRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RpClump *RpClumpRemoveAtomic(RpClump *clump, RpAtomic *atomic);
RpClump *RpClumpRemoveCamera(RpClump *clump, RwCamera *camera);
RpClump *RpClumpRemoveLight(RpClump *clump, RpLight *light);
RpClump *RpClumpRender(RpClump *clump);
RpClump *RpClumpSetCallBack(RpClump *clump, RpClumpCallBack callback);
void RpClumpSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwInt32 RpClumpSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RpClumpStreamGetSize(RpClump *clump);
RpClump *RpClumpStreamRead(RwStream *stream);
RpClump *RpClumpStreamWrite(RpClump *clump, RwStream *stream);
RwBool RpClumpValidatePlugins(const RpClump *clump);
RpD3D9GeometryUsageFlag RpD3D9GeometryGetUsageFlags(const RpGeometry *geometry);
void RpD3D9GeometrySetUsageFlags(RpGeometry *geometry, RpD3D9GeometryUsageFlag flags);
void RpD3D9LightGetAttenuationParams(const RpLight *light, RpD3D9AttenuationParams *params);
void RpD3D9LightSetAttenuationParams(RpLight *light, const RpD3D9AttenuationParams *params);
RpD3D9WorldSectorUsageFlag RpD3D9WorldSectorGetUsageFlags(const RpWorldSector *sector);
void RpD3D9WorldSectorSetUsageFlags(RpWorldSector *sector, RpD3D9WorldSectorUsageFlag flags);
RwInt32 RpGeometryAddMorphTarget(RpGeometry *geometry);
RwInt32 RpGeometryAddMorphTargets(RpGeometry *geometry, RwInt32 mtcount);
RpGeometry *RpGeometryCreate(RwInt32 numVerts, RwInt32 numTriangles, RwUInt32 format);
RpGeometry *RpGeometryCreateSpace(RwReal radius);
RwBool RpGeometryDestroy(RpGeometry *geometry);
RpGeometry *RpGeometryForAllMaterials(RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData);
const RpGeometry *RpGeometryForAllMeshes(const RpGeometry *geometry, RpMeshCallBack fpCallBack, void *pData);
RwInt32 RpGeometryGetPluginOffset(RwUInt32 pluginID);
const RpGeometry *RpGeometryIsCorrectlySorted(const RpGeometry *geometry, RwBool *result);
RpGeometry *RpGeometryLock(RpGeometry *geometry, RwInt32 lockMode);
RwInt32 RpGeometryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpGeometryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RpGeometry *RpGeometryRemoveMorphTarget(RpGeometry *geometry, RwInt32 morphTargetIndex);
RwInt32 RpGeometrySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RpGeometry *RpGeometrySortByMaterial(const RpGeometry *source, RpGeometrySortByMaterialCallBack callback);
RwUInt32 RpGeometryStreamGetSize(const RpGeometry *geometry);
RpGeometry *RpGeometryStreamRead(RwStream *streamArg);
const RpGeometry *RpGeometryStreamWrite(const RpGeometry *geometry, RwStream *stream);
RpGeometry *RpGeometryTransform(RpGeometry *geometry, const RwMatrix *matrix);
RpMaterial *RpGeometryTriangleGetMaterial(const RpGeometry *geometry, const RpTriangle *triangle);
const RpGeometry *RpGeometryTriangleGetVertexIndices(const RpGeometry *geometry, const RpTriangle *triangle, RwUInt16 *vert1, RwUInt16 *vert2, RwUInt16 *vert3);
RpGeometry *RpGeometryTriangleSetMaterial(RpGeometry *geometry, RpTriangle *triangle, RpMaterial *material);
const RpGeometry *RpGeometryTriangleSetVertexIndices(const RpGeometry *geometry, RpTriangle *triangle, RwUInt16 vert1, RwUInt16 vert2, RwUInt16 vert3);
RpGeometry *RpGeometryUnlock(RpGeometry *geometry);
RwBool RpGeometryValidatePlugins(const RpGeometry *geometry);
RpLight *RpLightCreate(RwInt32 type);
RwBool RpLightDestroy(RpLight *light);
RpLight *RpLightForAllWorldSectors(RpLight *light, RpWorldSectorCallBack callback, void *data);
RpClump *RpLightGetClump(const RpLight *light);
RwReal RpLightGetConeAngle(const RpLight *light);
RwInt32 RpLightGetPluginOffset(RwUInt32 pluginID);
RpWorld *RpLightGetWorld(const RpLight *light);
RwInt32 RpLightRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpLightRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color);
RpLight *RpLightSetConeAngle(RpLight *light, RwReal angle);
void RpLightSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RpLight *RpLightSetRadius(RpLight *light, RwReal radius);
RwInt32 RpLightSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RpLightStreamGetSize(const RpLight *light);
RpLight *RpLightStreamRead(RwStream *stream);
const RpLight *RpLightStreamWrite(const RpLight *light, RwStream *stream);
void RpLightTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwBool RpLightValidatePlugins(const RpLight *light);
RpMaterial *RpMaterialClone(RpMaterial *material);
RpMaterial *RpMaterialCreate(void);
RwBool RpMaterialDestroy(RpMaterial *material);
RwInt32 RpMaterialGetPluginOffset(RwUInt32 pluginID);
RwInt32 RpMaterialRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpMaterialRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RxPipeline *RpMaterialSetDefaultPipeline(RxPipeline *pipeline);
void RpMaterialSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwInt32 RpMaterialSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 RpMaterialSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
RpMaterial *RpMaterialSetTexture(RpMaterial *material, RwTexture *texture);
RwUInt32 RpMaterialStreamGetSize(const RpMaterial *material);
RpMaterial *RpMaterialStreamRead(RwStream *stream);
const RpMaterial *RpMaterialStreamWrite(const RpMaterial *material, RwStream *stream);
RwBool RpMaterialValidatePlugins(const RpMaterial *material);
RwBool RpMeshGetTriStripMethod(RpTriStripMeshCallBack *callback, void **data);
RwBool RpMeshSetTriStripMethod(RpTriStripMeshCallBack callback, void *data);
const RpMorphTarget *RpMorphTargetCalcBoundingSphere(const RpMorphTarget *morphTarget, RwSphere *boundingSphere);
void RpTieSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwUInt32 RpTriStripDefaultCost(RpTriStripPolygon *startPolygon, RwUInt32 testFrame, void *data);
RpTriStripMesh *RpTriStripMeshQuick(RpTriStripMesh *mesh, void *data);
RpTriStripMesh *RpTriStripMeshTunnel(RpTriStripMesh *mesh, void *data);
RpTriStripPolygon *RpTriStripPolygonFollowStrip(RpTriStripPolygon *curr, RpTriStripPolygon *prev);
RpWorld *RpWorldAddAtomic(RpWorld *world, RpAtomic *atomic);
RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera);
RpWorld *RpWorldAddClump(RpWorld *world, RpClump *clump);
RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light);
RpWorld *RpWorldCreate(RwBBox *boundingBox);
RwBool RpWorldDestroy(RpWorld *world);
RpWorld *RpWorldForAllClumps(RpWorld *world, RpClumpCallBack fpCallBack, void *pData);
RpWorld *RpWorldForAllLights(RpWorld *world, RpLightCallBack fpCallBack, void *pData);
RpWorld *RpWorldForAllMaterials(RpWorld *world, RpMaterialCallBack fpCallBack, void *pData);
RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData);
RwInt32 RpWorldGetPluginOffset(RwUInt32 pluginID);
RpWorldSectorCallBackRender RpWorldGetSectorRenderCallBack(const RpWorld *world);
RwBool RpWorldInstance(RpWorld *world);
RpWorld *RpWorldLock(RpWorld *world);
RwBool RpWorldPluginAttach(void);
RwInt32 RpWorldRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpWorldRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RpWorld *RpWorldRemoveAtomic(RpWorld *world, RpAtomic *atomic);
RpWorld *RpWorldRemoveCamera(RpWorld *world, RwCamera *camera);
RpWorld *RpWorldRemoveClump(RpWorld *world, RpClump *clump);
RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light);
RpWorld *RpWorldRender(RpWorld *world);
RpWorldSector *RpWorldSectorForAllAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data);
RpWorldSector *RpWorldSectorForAllCollisionAtomics(RpWorldSector *sector, RpAtomicCallBack callback, void *data);
RpWorldSector *RpWorldSectorForAllLights(RpWorldSector *sector, RpLightCallBack callback, void *data);
const RpWorldSector *RpWorldSectorForAllMeshes(const RpWorldSector *sector, RpMeshCallBack fpCallBack, void *pData);
RwInt32 RpWorldSectorGetPluginOffset(RwUInt32 pluginID);
RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
RwInt32 RpWorldSectorRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RpWorldSectorRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RpWorldSector *RpWorldSectorRender(RpWorldSector *worldSector);
RwInt32 RpWorldSectorSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 RpWorldSectorSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
RwBool RpWorldSectorValidatePlugins(const RpWorldSector *sector);
RxPipeline *RpWorldSetDefaultSectorPipeline(RxPipeline *pipeline);
RpWorld *RpWorldSetSectorRenderCallBack(RpWorld *world, RpWorldSectorCallBackRender fpCallBack);
RwInt32 RpWorldSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwInt32 RpWorldSetStreamRightsCallBack(RwUInt32 pluginID, RwPluginDataChunkRightsCallBack rightsCB);
RwUInt32 RpWorldStreamGetSize(const RpWorld *world);
RpWorld *RpWorldStreamRead(RwStream *stream);
const RpWorld *RpWorldStreamWrite(const RpWorld *world, RwStream *stream);
RpWorld *RpWorldUnlock(RpWorld *world);
RwBool RpWorldValidatePlugins(RpWorld *world);
RwCamera *RwCameraForAllAtomicsInFrustum(RwCamera *camera, RpAtomicCallBack callback, void *data);
RwCamera *RwCameraForAllClumpsInFrustum(RwCamera *camera, void *data);
RwCamera *RwCameraForAllSectorsInFrustum(RwCamera *camera, RpWorldSectorCallBack callback, void *data);
RpClump *RwCameraGetClump(const RwCamera *camera);
RpWorld *RwCameraGetWorld(const RwCamera *camera);
RxD3D9AllInOneInstanceCallBack RxD3D9AllInOneGetInstanceCallBack(RxPipelineNode *node);
RxD3D9AllInOneLightingCallBack RxD3D9AllInOneGetLightingCallBack(RxPipelineNode *node);
RxD3D9AllInOneReinstanceCallBack RxD3D9AllInOneGetReinstanceCallBack(RxPipelineNode *node);
RxD3D9AllInOneRenderCallBack RxD3D9AllInOneGetRenderCallBack(RxPipelineNode *node);
void RxD3D9AllInOneSetInstanceCallBack(RxPipelineNode *node, RxD3D9AllInOneInstanceCallBack callback);
void RxD3D9AllInOneSetLightingCallBack(RxPipelineNode *node, RxD3D9AllInOneLightingCallBack callback);
void RxD3D9AllInOneSetReinstanceCallBack(RxPipelineNode *node, RxD3D9AllInOneReinstanceCallBack callback);
void RxD3D9AllInOneSetRenderCallBack(RxPipelineNode *node, RxD3D9AllInOneRenderCallBack callback);
RxNodeDefinition *RxNodeDefinitionGetD3D9AtomicAllInOne(void);
RxNodeDefinition *RxNodeDefinitionGetD3D9WorldSectorAllInOne(void);
void _rpAtomicResyncInterpolatedSphere(RpAtomic *atomic);
RpBuildMesh *_rpBuildMeshAddTriangle(RpBuildMesh *mesh, RpMaterial *material, RwInt32 vert1, RwInt32 vert2, RwInt32 vert3, RwUInt16 matIndex, RwUInt16 textureIndex, RwUInt16 rasterIndex, RwUInt16 pipelineIndex);
RpBuildMesh *_rpBuildMeshCreate(RwUInt32 bufferSize);
RwBool _rpBuildMeshDestroy(RpBuildMesh *mesh);
RpClumpChunkInfo *_rpClumpChunkInfoRead(RwStream *stream, RpClumpChunkInfo *clumpChunkInfo, RwInt32 *bytesRead);
void _rpD3D9AddDynamicGeometry(RpGeometry *geometry);
RwUInt32 _rpD3D9FindFormatV2d(const RwV2d *src, RwInt32 numElements);
RwUInt32 _rpD3D9FindFormatV3d(const RwV3d *src, RwInt32 numElements);
void _rpD3D9GetMinMaxValuesV2d(const RwV2d *src, RwInt32 numElements, RwV2d *min, RwV2d *max);
void _rpD3D9GetMinMaxValuesV3d(const RwV3d *src, RwInt32 numElements, RwV3d *min, RwV3d *max);
RwUInt32 _rpD3D9GetNumConstantsUsed(const _rpD3D9VertexShaderDescriptor *desc);
void *_rpD3D9GetVertexShader(const _rpD3D9VertexShaderDescriptor *desc, _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3D9RemoveDynamicGeometry(RpGeometry *geometry);
RwUInt32 _rpD3D9VertexDeclarationGetSize(RwUInt32 type);
RwUInt32 _rpD3D9VertexDeclarationGetStride(const void *vertexDeclaration);
RwBool _rpD3D9VertexDeclarationInstColor(RwUInt8 *mem, const RwRGBA *color, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstIndices(RwUInt32 type, RwUInt8 *mem, const RwUInt32 *indices, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstIndicesRemap(RwUInt32 type, RwUInt8 *mem, const RwUInt32 *indices, const RwUInt8 *remap, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstTangent(RwUInt32 type, RwUInt8 *mem, const RwV3d *pos, const RwTexCoords *texCoord, RxD3D9ResEntryHeader *meshHeader, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstV2d(RwUInt32 type, RwUInt8 *mem, const RwV2d *src, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstV3d(RwUInt32 type, RwUInt8 *mem, const RwV3d *src, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstV3dComp(RwUInt32 type, RwUInt8 *mem, const RpVertexNormal *src, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstV3dMorph(RwUInt32 type, RwUInt8 *mem, const RwV3d *src1, const RwV3d *src2, RwReal scale, RwInt32 numVerts, RwUInt32 stride);
RwUInt32 _rpD3D9VertexDeclarationInstWeights(RwUInt32 type, RwUInt8 *mem, const RwV4d *src, RwInt32 numVerts, RwUInt32 stride);
void _rpD3D9VertexDeclarationUnInstV2d(RwUInt32 type, RwV2d *dst, const RwUInt8 *src);
void _rpD3D9VertexDeclarationUnInstV3d(RwUInt32 type, RwV3d *dst, const RwUInt8 *src);
void _rpD3D9VertexShaderCachePurge(void);
void _rpD3D9VertexShaderSetBumpMatrix(RwFrame *frame, RwReal factor, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3D9VertexShaderSetEnvMatrix(RwFrame *frame, const _rpD3D9VertexShaderDescriptor *desc, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3D9VertexShaderUpdateFogData(const _rpD3D9VertexShaderDescriptor *desc, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3D9VertexShaderUpdateLightsColors(RwV4d *shaderConstantPtr, const _rpD3D9VertexShaderDescriptor *desc, RwReal ambientCoef, RwReal diffuseCoef);
void _rpD3D9VertexShaderUpdateMaterialColor(const RwRGBA *color, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3D9VertexShaderUpdateMorphingCoef(RwReal morphingCoef, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
void _rpD3DVertexShaderSetUVAnimMatrix(RwMatrix *matrix, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);
RpGeometry *_rpGeometryAddRef(RpGeometry *geometry);
RpGeometryChunkInfo *_rpGeometryChunkInfoRead(RwStream *stream, RpGeometryChunkInfo *geometryChunkInfo, RwInt32 *bytesRead);
RpLightChunkInfo *_rpLightChunkInfoRead(RwStream *stream, RpLightChunkInfo *lightChunkInfo, RwInt32 *bytesRead);
RpMaterialChunkInfo *_rpMaterialChunkInfoRead(RwStream *stream, RpMaterialChunkInfo *materialChunkInfo, RwInt32 *bytesRead);
RpMaterial **_rpMaterialListAlloc(RwUInt32 count);
RwInt32 _rpMaterialListAppendMaterial(RpMaterialList *matList, RpMaterial *material);
RpMaterialList *_rpMaterialListCopy(RpMaterialList *matListOut, const RpMaterialList *matListIn);
RpMaterialList *_rpMaterialListDeinitialize(RpMaterialList *matList);
RwInt32 _rpMaterialListFindMaterialIndex(const RpMaterialList *matList, const RpMaterial *material);
RpMaterial *_rpMaterialListGetMaterial(const RpMaterialList *matList, RwInt32 matIndex);
RpMaterialList *_rpMaterialListInitialize(RpMaterialList *matList);
RpMaterialList *_rpMaterialListSetSize(RpMaterialList *matList, RwInt32 size);
RwUInt32 _rpMaterialListStreamGetSize(const RpMaterialList *matList);
RpMaterialList *_rpMaterialListStreamRead(RwStream *stream, RpMaterialList *matList);
const RpMaterialList *_rpMaterialListStreamWrite(const RpMaterialList *matList, RwStream *stream);
void *_rpMeshClose(void *instance, RwInt32 offset, RwInt32 size);
RwBool _rpMeshDestroy(RpMeshHeader *mesh);
RwInt16 _rpMeshGetNextSerialNumber(void);
RpMeshHeader *_rpMeshHeaderCreate(RwUInt32 size);
void _rpMeshHeaderDestroy(RpMeshHeader *meshHeader);
RpMeshHeader *_rpMeshHeaderForAllMeshes(RpMeshHeader *meshHeader, RpMeshCallBack fpCallBack, void *pData);
void *_rpMeshOpen(void *instance, RwInt32 offset, RwInt32 size);
RpMeshHeader *_rpMeshOptimise(RpBuildMesh *mesh, RwUInt32 flags);
RpMeshHeader *_rpMeshRead(RwStream *stream, const void *object, const RpMaterialList *matList);
RwInt32 _rpMeshSize(const RpMeshHeader *meshHeader, const void *object);
RwStream *_rpMeshWrite(const RpMeshHeader *meshHeader, const void *object, RwStream *stream, const RpMaterialList *matList);
RpPlaneSectorChunkInfo *_rpPlaneSectorChunkInfoRead(RwStream *stream, _rpPlaneSector *planeSectorChunkInfo, RwInt32 *bytesRead);
RpWorldSector *_rpSectorDefaultRenderCallBack(RpWorldSector *sector);
RpMeshHeader *_rpTriListMeshGenerate(RpBuildMesh *buildMesh, void *data);
RpWorldChunkInfo *_rpWorldChunkInfoRead(RwStream *stream, _rpWorld *worldChunkInfo, RwInt32 *bytesRead);
RwBool _rpWorldFindBBox(RpWorld *world, RwBBox *boundingBox);
RwBool _rpWorldForAllGlobalLights(RpLightCallBack callBack, void *pData);
void _rpWorldRegisterWorld(RpWorld *world, RwUInt32 memorySize);
RpWorldSectorChunkInfo *_rpWorldSectorChunkInfoRead(RwStream *stream, _rpWorldSector *worldSectorChunkInfo, RwInt32 *bytesRead);
void _rpWorldSectorDeinstanceAll(RpSector *sector);
void _rpWorldSectorDestroyRecurse(RpSector *sector);
RpWorldSector *_rpWorldSectorForAllLocalLights(RpWorldSector *sector, RpLightCallBack callBack, void *pData);
RpWorld *_rpWorldSetupSectorBoundingBoxes(RpWorld *world);
void _rpWorldUnregisterWorld(RpWorld *world);
void _rwD3D9EnableClippingIfNeeded(void *object, RwUInt32 type);
RwBool _rwD3D9LightDirectionalEnable(RpLight *light);
RwBool _rwD3D9LightLocalEnable(RpLight *light);
void _rwD3D9LightsClose(void);
void _rwD3D9LightsEnable(RwBool enable, RwUInt32 type);
RwBool _rwD3D9LightsGlobalEnable(RpLightFlag flags);
RwBool _rwD3D9LightsOpen(void);
void _rwD3D9VSGetComposedTransformMatrix(void *transformMatrix);
void _rwD3D9VSGetInverseWorldMatrix(void *inverseWorldMatrix);
void _rwD3D9VSGetNormalInLocalSpace(const RwV3d *normalWorldSpace, RwV3d *normalLocalSpace);
void _rwD3D9VSGetPointInLocalSpace(const RwV3d *pointWorldSpace, RwV3d *pointLocalSpace);
void _rwD3D9VSGetProjectionTransposedMatrix(void *projectionMatrix);
void _rwD3D9VSGetRadiusInLocalSpace(RwReal radiusWorldSpace, RwReal *radiusLocalSpace);
void _rwD3D9VSGetWorldMultiplyMatrix(RwMatrix *worldMultiplyMatrix, const RwMatrix *matrix);
void _rwD3D9VSGetWorldMultiplyTransposeMatrix(void *worldMultiplyMatrix, const RwMatrix *matrix);
void _rwD3D9VSGetWorldNormalizedMultiplyTransposeMatrix(void *worldMultiplyMatrix, const RwMatrix *matrix);
void _rwD3D9VSGetWorldNormalizedTransposeMatrix(void *worldMatrix);
void _rwD3D9VSGetWorldNormalizedViewMultiplyTransposeMatrix(void *worldViewMultiplyMatrix, const RwMatrix *matrix);
void _rwD3D9VSGetWorldViewMatrix(void *worldViewMatrix);
void _rwD3D9VSGetWorldViewMultiplyTransposeMatrix(void *worldViewMultiplyMatrix, const RwMatrix *matrix);
void _rwD3D9VSGetWorldViewTransposedMatrix(void *worldViewMatrix);
void _rwD3D9VSSetActiveWorldMatrix(const RwMatrix *worldMatrix);
void _rxD3D9VertexShaderDefaultBeginCallBack(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc);
void _rxD3D9VertexShaderDefaultEndCallBack(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc);
void *_rxD3D9VertexShaderDefaultGetMaterialShaderCallBack(const RpMaterial *material, _rpD3D9VertexShaderDescriptor *desc, _rpD3D9VertexShaderDispatchDescriptor *dispatch);
RwV4d *_rxD3D9VertexShaderDefaultLightingCallBack(void *object, RwUInt32 type, RwV4d *shaderConstantPtr, _rpD3D9VertexShaderDescriptor *desc);
void _rxD3D9VertexShaderDefaultMeshRenderCallBack(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedMesh, const _rpD3D9VertexShaderDescriptor *desc, const _rpD3D9VertexShaderDispatchDescriptor *dispatch);

#ifdef __cplusplus
}
#endif

#endif /* RPWORLD_H */
