/* rwcore.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RWCORE_H
#define RWCORE_H

#include "rwplcore.h"

/* the D3D9 driver's limits */
#define RWD3D9_MAX_TEXTURE_STAGES 8
#define RWD3D9_MAX_VERTEX_STREAMS 2

#define RWPALQUANT_MAXDEPTH 8
#define rwRASTERCONTEXTSTACKSIZE 10
/* a raster's private flags: both palette locks */
#define rwRASTERPALETTELOCKED (rwRASTERPALETTELOCKEDREAD | rwRASTERPALETTELOCKEDWRITE)

/* the 2D immediate mode's vertex (RwD3D9Vertex): its colour a D3DCOLOR, A, R, G, B from the top byte down; it has
   no camera z */
#define RwIm2DVertexSetIntRGBA(vert, red, green, blue, alpha) \
    ((vert)->emissiveColor = \
         ((((RwUInt32)(alpha)) << 24) | (((RwUInt32)(red)) << 16) | (((RwUInt32)(green)) << 8) | ((RwUInt32)(blue))))
#define RwIm2DVertexSetU(vert, texU, recipz) ((vert)->u = (texU))
#define RwIm2DVertexSetV(vert, texV, recipz) ((vert)->v = (texV))
#define RwIm2DVertexSetCameraZ(vert, camz)

/* the 3D immediate mode's vertex (RxObjSpace3DVertex) */
#define RwIm3DVertexSetPos(vert, imx, imy, imz) \
    MACRO_START \
    { \
        (vert)->objVertex.x = (imx); \
        (vert)->objVertex.y = (imy); \
        (vert)->objVertex.z = (imz); \
    } \
    MACRO_STOP
#define RwIm3DVertexSetNormal(vert, imx, imy, imz) \
    MACRO_START \
    { \
        (vert)->objNormal.x = (imx); \
        (vert)->objNormal.y = (imy); \
        (vert)->objNormal.z = (imz); \
    } \
    MACRO_STOP
#define RwIm3DVertexSetRGBA(vert, r, g, b, a) \
    ((vert)->color = ((((RwUInt32)(a)) << 24) | (((RwUInt32)(r)) << 16) | (((RwUInt32)(g)) << 8) | ((RwUInt32)(b))))
#define RwIm3DVertexSetU(vert, imu) ((vert)->u = (imu))
#define RwIm3DVertexSetV(vert, imv) ((vert)->v = (imv))
#define RwIm3DVertexGetPos(vert) (&((vert)->objVertex))
#define RxObjSpace3DVertexSetPreLitColor(vert, col) \
    ((vert)->color = ((((RwUInt32)(col)->alpha) << 24) | (((RwUInt32)(col)->red) << 16) | \
                      (((RwUInt32)(col)->green) << 8) | ((RwUInt32)(col)->blue)))
#define RxObjSpace3DLitVertexSetU(vert, imu) ((vert)->u = (imu))
#define RxObjSpace3DLitVertexSetV(vert, imv) ((vert)->v = (imv))

/* cameras */
#define RwCameraGetFrameMacro(_camera) ((RwFrame *)rwObjectGetParent((_camera)))
#define RwCameraSetFrameMacro(_camera, _frame) (_rwObjectHasFrameSetFrame((_camera), (_frame)), (_camera))
#define RwCameraGetRasterMacro(_camera) ((_camera)->frameBuffer)
#define RwCameraSetRasterMacro(_camera, _raster) (((_camera)->frameBuffer = (_raster)), (_camera))
#define RwCameraGetZRasterMacro(_camera) ((_camera)->zBuffer)
#define RwCameraSetZRasterMacro(_camera, _raster) (((_camera)->zBuffer = (_raster)), (_camera))
#define RwCameraGetNearClipPlaneMacro(_camera) ((_camera)->nearPlane)
#define RwCameraGetFarClipPlaneMacro(_camera) ((_camera)->farPlane)
#define RwCameraGetFogDistanceMacro(_camera) ((_camera)->fogPlane)
#define RwCameraGetFogDistance(_camera) RwCameraGetFogDistanceMacro(_camera)
#define RwCameraGetViewWindowMacro(_camera) (&((_camera)->viewWindow))
#define RwCameraGetCurrentCameraMacro() ((RwCamera *)RWSRCGLOBAL(curCamera))

/* frames */
#define RwFrameGetMatrixMacro(_frame) (&(_frame)->modelling)
#define RwFrameGetParentMacro(_f) ((RwFrame *)rwObjectGetParent(_f))
#define rwObjectHasFrameSetFrame(object, frame) _rwObjectHasFrameSetFrame(object, frame)

/* images */
#define RwImageGetWidthMacro(_image) ((_image)->width)
#define RwImageGetHeightMacro(_image) ((_image)->height)
#define RwImageGetDepthMacro(_image) ((_image)->depth)
#define RwImageSetStrideMacro(_image, _stride) (((_image)->stride = (_stride)), (_image))
#define RwImageSetPixelsMacro(_image, _pixels) (((_image)->cpPixels = (_pixels)), (_image))

/* rasters */
#define RwRasterGetWidthMacro(_raster) ((_raster)->width)
#define RwRasterGetHeightMacro(_raster) ((_raster)->height)
#define RwRasterGetDepthMacro(_raster) ((_raster)->depth)
#define RwRasterGetStrideMacro(_raster) ((_raster)->stride)
#define RwRasterGetTypeMacro(_raster) (((_raster)->cType) & rwRASTERTYPEMASK)
#define RwRasterGetType(_raster) RwRasterGetTypeMacro(_raster)
#define RwRasterGetParentMacro(_raster) ((_raster)->parent)
#define RwRasterGetParent(_raster) RwRasterGetParentMacro(_raster)

/* textures: the filter mode in the low byte, the U and V addressing in the next two nibbles */
#define RwTextureGetRasterMacro(_tex) ((_tex)->raster)
#define RwTextureAddRefMacro(_tex) (((_tex)->refCount++), (_tex))
#define RwTextureGetNameMacro(_tex) ((_tex)->name)
#define RwTextureGetFilterModeMacro(_tex) ((RwTextureFilterMode)((_tex)->filterAddressing & rwTEXTUREFILTERMODEMASK))
#define RwTextureSetFilterModeMacro(_tex, _filtering) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREFILTERMODEMASK) | \
                                 (((RwUInt32)(_filtering)) & rwTEXTUREFILTERMODEMASK)), \
     (_tex))
#define RwTextureGetAddressingUMacro(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8))
#define RwTextureGetAddressingVMacro(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12))
#define RwTextureGetAddressingMacro(_tex) \
    (((((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8) == \
      (((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         ? RwTextureGetAddressingUMacro(_tex) \
         : rwTEXTUREADDRESSNATEXTUREADDRESS)
#define RwTextureSetAddressingMacro(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGMASK) | \
                                 (((((RwUInt32)(_addressing)) << 8) & rwTEXTUREADDRESSINGUMASK) | \
                                  ((((RwUInt32)(_addressing)) << 12) & rwTEXTUREADDRESSINGVMASK))), \
     (_tex))
#define RwTextureSetAddressingUMacro(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGUMASK) | \
                                 (((RwUInt32)(_addressing) << 8) & rwTEXTUREADDRESSINGUMASK)), \
     (_tex))
#define RwTextureSetAddressingVMacro(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGVMASK) | \
                                 (((RwUInt32)(_addressing) << 12) & rwTEXTUREADDRESSINGVMASK)), \
     (_tex))

/* the D3D9 driver's device calls. Where d3d9.h came first they're inline, on the driver's caches of what the device
   has (d3d9device.c's _rwD3D9Last*Used); without it, its functions of the same names with a leading _ */
#if defined(_D3D9_H_)
#define RwD3D9SetFVF(_fvf) \
    MACRO_START \
    { \
        if (_rwD3D9LastFVFUsed != (_fvf)) \
        { \
            _rwD3D9LastFVFUsed = (_fvf); \
            _rwD3D9LastVertexDeclarationUsed = (void *)0xffffffff; \
            IDirect3DDevice9_SetFVF(_RwD3DDevice, (_fvf)); \
        } \
    } \
    MACRO_STOP
#define RwD3D9SetVertexDeclaration(_vertexDeclaration) \
    MACRO_START \
    { \
        if (_rwD3D9LastVertexDeclarationUsed != (void *)(_vertexDeclaration)) \
        { \
            _rwD3D9LastVertexDeclarationUsed = (void *)(_vertexDeclaration); \
            _rwD3D9LastFVFUsed = 0xffffffff; \
            IDirect3DDevice9_SetVertexDeclaration(_RwD3DDevice, \
                                                  (LPDIRECT3DVERTEXDECLARATION9)(_vertexDeclaration)); \
        } \
    } \
    MACRO_STOP
#define RwD3D9SetVertexShader(_shader) \
    MACRO_START \
    { \
        if (_rwD3D9LastVertexShaderUsed != (void *)(_shader)) \
        { \
            _rwD3D9LastVertexShaderUsed = (void *)(_shader); \
            IDirect3DDevice9_SetVertexShader(_RwD3DDevice, (LPDIRECT3DVERTEXSHADER9)(_shader)); \
        } \
    } \
    MACRO_STOP
#define RwD3D9SetPixelShader(_shader) \
    MACRO_START \
    { \
        if (_rwD3D9LastPixelShaderUsed != (void *)(_shader)) \
        { \
            _rwD3D9LastPixelShaderUsed = (void *)(_shader); \
            IDirect3DDevice9_SetPixelShader(_RwD3DDevice, (LPDIRECT3DPIXELSHADER9)(_shader)); \
        } \
    } \
    MACRO_STOP
#define RwD3D9SetIndices(_indexBuffer) \
    MACRO_START \
    { \
        if (_rwD3D9LastIndexBufferUsed != (void *)(_indexBuffer)) \
        { \
            _rwD3D9LastIndexBufferUsed = (void *)(_indexBuffer); \
            IDirect3DDevice9_SetIndices(_RwD3DDevice, (LPDIRECT3DINDEXBUFFER9)(_indexBuffer)); \
        } \
    } \
    MACRO_STOP
#define RwD3D9SetVertexShaderConstant(_registerAddress, _constantData, _constantCount) \
    IDirect3DDevice9_SetVertexShaderConstantF(_RwD3DDevice, (_registerAddress), (const float *)(_constantData), \
                                              (_constantCount))
#define RwD3D9SetPixelShaderConstant(_registerAddress, _constantData, _constantCount) \
    IDirect3DDevice9_SetPixelShaderConstantF(_RwD3DDevice, (_registerAddress), (const float *)(_constantData), \
                                             (_constantCount))
#define RwD3D9DrawIndexedPrimitive(_primitiveType, _baseVertexIndex, _minIndex, _numVertices, _startIndex, \
                                   _numPrimitives) \
    MACRO_START \
    { \
        _rwD3D9RenderStateFlushCache(); \
        IDirect3DDevice9_DrawIndexedPrimitive(_RwD3DDevice, (D3DPRIMITIVETYPE)(_primitiveType), (_baseVertexIndex), \
                                              (_minIndex), (_numVertices), (_startIndex), (_numPrimitives)); \
    } \
    MACRO_STOP
#define RwD3D9DrawPrimitive(_primitiveType, _startVertex, _numPrimitives) \
    MACRO_START \
    { \
        _rwD3D9RenderStateFlushCache(); \
        IDirect3DDevice9_DrawPrimitive(_RwD3DDevice, (D3DPRIMITIVETYPE)(_primitiveType), (_startVertex), \
                                       (_numPrimitives)); \
    } \
    MACRO_STOP
#define RwD3D9DrawIndexedPrimitiveUP(_primitiveType, _minIndex, _numVertices, _numPrimitives, _indexData, \
                                     _vertexStreamZeroData, _VertexStreamZeroStride) \
    MACRO_START \
    { \
        RwD3D9SetStreamSource(0, NULL, 0, 0); \
        RwD3D9SetIndices(NULL); \
        _rwD3D9RenderStateFlushCache(); \
        IDirect3DDevice9_DrawIndexedPrimitiveUP(_RwD3DDevice, (D3DPRIMITIVETYPE)(_primitiveType), (_minIndex), \
                                                (_numVertices), (_numPrimitives), (_indexData), D3DFMT_INDEX16, \
                                                (_vertexStreamZeroData), (_VertexStreamZeroStride)); \
    } \
    MACRO_STOP
#define RwD3D9DrawPrimitiveUP(_primitiveType, _numPrimitives, _vertexStreamZeroData, _VertexStreamZeroStride) \
    MACRO_START \
    { \
        RwD3D9SetStreamSource(0, NULL, 0, 0); \
        _rwD3D9RenderStateFlushCache(); \
        IDirect3DDevice9_DrawPrimitiveUP(_RwD3DDevice, (D3DPRIMITIVETYPE)(_primitiveType), (_numPrimitives), \
                                         (_vertexStreamZeroData), (_VertexStreamZeroStride)); \
    } \
    MACRO_STOP
#else
#define RwD3D9SetFVF(_fvf) _rwD3D9SetFVF(_fvf)
#define RwD3D9SetVertexDeclaration(_vertexDeclaration) _rwD3D9SetVertexDeclaration(_vertexDeclaration)
#define RwD3D9SetVertexShader(_shader) _rwD3D9SetVertexShader(_shader)
#define RwD3D9SetPixelShader(_shader) _rwD3D9SetPixelShader(_shader)
#define RwD3D9SetIndices(_indexBuffer) _rwD3D9SetIndices(_indexBuffer)
#define RwD3D9SetVertexShaderConstant(_registerAddress, _constantData, _constantCount) \
    _rwD3D9SetVertexShaderConstant(_registerAddress, _constantData, _constantCount)
#define RwD3D9SetPixelShaderConstant(_registerAddress, _constantData, _constantCount) \
    _rwD3D9SetPixelShaderConstant(_registerAddress, _constantData, _constantCount)
#define RwD3D9DrawIndexedPrimitiveUP(_primitiveType, _minIndex, _numVertices, _numPrimitives, _indexData, \
                                     _vertexStreamZeroData, _VertexStreamZeroStride) \
    _rwD3D9DrawIndexedPrimitiveUP(_primitiveType, _minIndex, _numVertices, _numPrimitives, _indexData, \
                                  _vertexStreamZeroData, _VertexStreamZeroStride)
#define RwD3D9DrawPrimitiveUP(_primitiveType, _numPrimitives, _vertexStreamZeroData, _VertexStreamZeroStride) \
    _rwD3D9DrawPrimitiveUP(_primitiveType, _numPrimitives, _vertexStreamZeroData, _VertexStreamZeroStride)
#define RwD3D9DrawIndexedPrimitive(_primitiveType, _baseVertexIndex, _minIndex, _numVertices, _startIndex, \
                                   _numPrimitives) \
    _rwD3D9DrawIndexedPrimitive(_primitiveType, _baseVertexIndex, _minIndex, _numVertices, _startIndex, _numPrimitives)
#define RwD3D9DrawPrimitive(_primitiveType, _startVertex, _numPrimitives) \
    _rwD3D9DrawPrimitive(_primitiveType, _startVertex, _numPrimitives)
#endif

#define RXNODEMAXCLUSTERSOFINTEREST 32
#define RXNODEMAXOUTPUTS 32
#define RXPIPELINEGLOBAL(var) (RWPLUGINOFFSET(rwPipeGlobals, RwEngineInstance, _rxPipelineGlobalsOffset)->var)
#define RwCameraGetCurrentCamera() ((RwCamera *)RWSRCGLOBAL(curCamera))
#define RwCameraGetFarClipPlane(_camera) ((_camera)->farPlane)
#define RwCameraGetFrame(_camera) ((RwFrame *)rwObjectGetParent((_camera)))
#define RwCameraGetNearClipPlane(_camera) ((_camera)->nearPlane)
#define RwCameraGetRaster(_camera) ((_camera)->frameBuffer)
#define RwCameraGetViewWindow(_camera) (&((_camera)->viewWindow))
#define RwCameraGetZRaster(_camera) ((_camera)->zBuffer)
#define RwCameraSetFrame(_camera, _frame) (_rwObjectHasFrameSetFrame((_camera), (_frame)), (_camera))
#define RwCameraSetRaster(_camera, _raster) (((_camera)->frameBuffer = (_raster)), (_camera))
#define RwCameraSetZRaster(_camera, _raster) (((_camera)->zBuffer = (_raster)), (_camera))
#define RwFrameGetMatrix(_frame) (&(_frame)->modelling)
#define RwFrameGetParent(_f) ((RwFrame *)rwObjectGetParent(_f))
#define RwImageGetDepth(_image) ((_image)->depth)
#define RwImageGetHeight(_image) ((_image)->height)
#define RwImageGetWidth(_image) ((_image)->width)
#define RwImageSetPixels(_image, _pixels) ((_image)->cpPixels = (_pixels), (_image))
#define RwImageSetStride(_image, _stride) ((_image)->stride = (_stride), (_image))
#define RwRasterGetDepth(_raster) ((_raster)->depth)
#define RwRasterGetFormat(_raster) RwRasterGetFormatMacro(_raster)
#define RwRasterGetFormatMacro(_raster) ((((_raster)->cFormat) & (rwRASTERFORMATMASK >> 8)) << 8)
#define RwRasterGetHeight(_raster) ((_raster)->height)
#define RwRasterGetStride(_raster) ((_raster)->stride)
#define RwRasterGetWidth(_raster) ((_raster)->width)
#define RwTextureAddRef(_tex) ((_tex)->refCount++, (_tex))
#define RwTextureGetAddressing(_tex) \
    (((((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8) == \
      (((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         ? ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12)) \
         : rwTEXTUREADDRESSNATEXTUREADDRESS)
#define RwTextureGetAddressingU(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGUMASK) >> 8))
#define RwTextureGetAddressingV(_tex) \
    ((RwTextureAddressMode)(((_tex)->filterAddressing & rwTEXTUREADDRESSINGVMASK) >> 12))
#define RwTextureGetFilterMode(_tex) ((RwTextureFilterMode)((_tex)->filterAddressing & rwTEXTUREFILTERMODEMASK))
#define RwTextureGetName(_tex) ((_tex)->name)
#define RwTextureGetRaster(_tex) ((_tex)->raster)
#define RwTextureSetAddressing(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGMASK) | \
                                 (((((RwUInt32)(_addressing)) << 8) & rwTEXTUREADDRESSINGUMASK) | \
                                  ((((RwUInt32)(_addressing)) << 12) & rwTEXTUREADDRESSINGVMASK))), \
     (_tex))
#define RwTextureSetAddressingU(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGUMASK) | \
                                 ((((RwUInt32)(_addressing)) << 8) & rwTEXTUREADDRESSINGUMASK)), \
     (_tex))
#define RwTextureSetAddressingV(_tex, _addressing) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREADDRESSINGVMASK) | \
                                 ((((RwUInt32)(_addressing)) << 12) & rwTEXTUREADDRESSINGVMASK)), \
     (_tex))
#define RwTextureSetFilterMode(_tex, _filtering) \
    (((_tex)->filterAddressing = ((_tex)->filterAddressing & ~rwTEXTUREFILTERMODEMASK) | \
                                 (((RwUInt32)(_filtering)) & rwTEXTUREFILTERMODEMASK)), \
     (_tex))
#define RxPipelineDestroy(_pipeline) _rxPipelineDestroy(_pipeline)
#define RxPipelineNodeParamGetData(_param) ((_param)->dataParam)
#define rwCAMERA 4
#define rwFRAME 0
#define rwFRAMEPRIVATEHIERARCHYSYNCLTM 0x01
#define rwFRAMEPRIVATEHIERARCHYSYNCOBJ 0x02
#define rwFRAMEPRIVATESTATIC 0x10
#define rwFRAMEPRIVATESUBTREESYNCLTM 0x04
#define rwFRAMEPRIVATESUBTREESYNCOBJ 0x08
#define rwObjectHasFrameInitialize(o, type, subtype, syncFunc) \
    (rwObjectInitialize(o, type, subtype), ((RwObjectHasFrame *)(o))->sync = (syncFunc))
#define rwObjectHasFrameSync(o) ((o)->sync(o))
#define rwRASTERLOCKREADWRITE (rwRASTERLOCKREAD | rwRASTERLOCKWRITE)
#define rwTEXDICTIONARY 6
#define rwTEXTUREADDRESSINGMASK (rwTEXTUREADDRESSINGUMASK | rwTEXTUREADDRESSINGVMASK)
#define rwTEXTUREADDRESSINGUMASK 0x00000F00
#define rwTEXTUREADDRESSINGVMASK 0x0000F000
#define rwTEXTUREBASENAMELENGTH 32
#define rwTEXTUREFILTERMODEMASK 0x000000FF
#define rxCLFLAGS_CLUSTERVALID 0x01
#define rxCLFLAGS_EXTERNAL 0x02
#define rxCLFLAGS_EXTERNALMODIFIABLE (rxCLFLAGS_EXTERNAL | 0x04)
#define rxCLFLAGS_MODIFIED 0x08
#define rxCLFLAGS_NULL 0x00

typedef struct RwBBox RwBBox;
typedef struct rwStreamCamera RwCameraChunkInfo;
typedef struct RwFrame RwFrame;
typedef struct RwFrustumPlane RwFrustumPlane;
typedef struct RwImage RwImage;
typedef struct RwObjectHasFrame RwObjectHasFrame;
typedef struct RwTexDictionary RwTexDictionary;
typedef struct RwTexture RwTexture;
typedef struct rpTextureChunkInfo RwTextureChunkInfo;
typedef struct RxCamSpace3DVertex RxCamSpace3DVertex;
typedef struct RxCluster RxCluster;
typedef struct RxClusterDefinition RxClusterDefinition;
typedef struct RxClusterRef RxClusterRef;
typedef struct RxExecutionContext RxExecutionContext;
typedef struct RxHeap RxHeap;
typedef struct RxIoSpec RxIoSpec;
typedef struct RxMeshStateVector RxMeshStateVector;
typedef struct RxNodeDefinition RxNodeDefinition;
typedef struct RxNodeMethods RxNodeMethods;
typedef struct RxOutputSpec RxOutputSpec;
typedef struct RxPacket RxPacket;
typedef struct RxPipeline RxPipeline;
typedef struct RxPipelineCluster RxPipelineCluster;
typedef struct RxPipelineNode RxPipelineNode;
typedef struct RxPipelineNode RxPipelineNodeInstance;
typedef struct RxPipelineNodeParam RxPipelineNodeParam;
typedef struct RxPipelineNodeTopSortData RxPipelineNodeTopSortData;
typedef struct RxPipelineRequiresCluster RxPipelineRequiresCluster;
typedef struct RxRenderStateVector RxRenderStateVector;
typedef struct _rwIm3DPoolStash _rwIm3DPoolStash;
typedef struct rpTextureChunkInfo rpTextureChunkInfo;
typedef struct rwFrameList rwFrameList;
typedef struct rwIm3DPool rwIm3DPool;
typedef struct rwIm3DRenderPipelines rwIm3DRenderPipelines;
typedef struct rwImmediGlobals rwImmediGlobals;
typedef struct rwPipeGlobals rwPipeGlobals;
typedef struct rwStreamCamera rwStreamCamera;
typedef struct rxHeapBlockHeader rxHeapBlockHeader;
typedef struct rxHeapFreeBlock rxHeapFreeBlock;
typedef struct rxHeapSuperBlockDescriptor rxHeapSuperBlockDescriptor;
typedef struct rxReq rxReq;
typedef struct RwCamera RwCamera;
typedef struct RxObjSpace3DVertex RxObjSpace3DVertex;
typedef struct RxD3D9VertexStream RxD3D9VertexStream;
typedef struct RwRaster RwRaster;
typedef struct _rwPalQuantRGBABox _rwPalQuantRGBABox;
typedef struct _rwPalQuantLeafNode _rwPalQuantLeafNode;
typedef struct _rwPalQuantOctNode _rwPalQuantOctNode;
typedef struct _rwPalQuantBranchNode _rwPalQuantBranchNode;
typedef struct RwPalQuant RwPalQuant;

enum RwCameraClearMode
{
    rwCAMERACLEARIMAGE = 1,
    rwCAMERACLEARZ,
    rwCAMERACLEARSTENCIL = 4,
    rwCAMERACLEARMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCameraClearMode RwCameraClearMode;

enum RwCameraProjection
{
    rwNACAMERAPROJECTION,
    rwPERSPECTIVE,
    rwPARALLEL,
    rwCAMERAPROJECTIONFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwCameraProjection RwCameraProjection;

enum RwFrustumTestResult
{
    rwSPHEREOUTSIDE,
    rwSPHEREBOUNDARY,
    rwSPHEREINSIDE,
    rwFRUSTUMTESTRESULTFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwFrustumTestResult RwFrustumTestResult;

enum RwIm3DTransformFlags
{
    rwIM3D_VERTEXUV = 1,
    rwIM3D_ALLOPAQUE,
    rwIM3D_NOCLIP = 4,
    rwIM3D_VERTEXXYZ = 8,
    rwIM3D_VERTEXRGBA = 16,
    rwIM3DTRANSFORMFLAGSFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwIm3DTransformFlags RwIm3DTransformFlags;

enum RwImageFlag
{
    rwNAIMAGEFLAG,
    rwIMAGEALLOCATED,
    rwIMAGEGAMMACORRECTED,
    rwIMAGEFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwImageFlag RwImageFlag;

enum RwRasterFormat
{
    rwRASTERFORMATDEFAULT,
    rwRASTERFORMAT1555 = 256,
    rwRASTERFORMAT565 = 512,
    rwRASTERFORMAT4444 = 768,
    rwRASTERFORMATLUM8 = 1024,
    rwRASTERFORMAT8888 = 1280,
    rwRASTERFORMAT888 = 1536,
    rwRASTERFORMAT16 = 1792,
    rwRASTERFORMAT24 = 2048,
    rwRASTERFORMAT32 = 2304,
    rwRASTERFORMAT555 = 2560,
    rwRASTERFORMATAUTOMIPMAP = 4096,
    rwRASTERFORMATPAL8 = 8192,
    rwRASTERFORMATPAL4 = 16384,
    rwRASTERFORMATMIPMAP = 32768,
    rwRASTERFORMATPIXELFORMATMASK = 3840,
    rwRASTERFORMATMASK = 65280,
    rwRASTERFORMATFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwRasterFormat RwRasterFormat;

enum RwRasterLockMode
{
    rwRASTERLOCKWRITE = 1,
    rwRASTERLOCKREAD,
    rwRASTERLOCKNOFETCH = 4,
    rwRASTERLOCKRAW = 8,
    rwRASTERLOCKMODEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwRasterLockMode RwRasterLockMode;

enum RwRasterType
{
    rwRASTERTYPENORMAL,
    rwRASTERTYPEZBUFFER,
    rwRASTERTYPECAMERA,
    rwRASTERTYPETEXTURE = 4,
    rwRASTERTYPECAMERATEXTURE,
    rwRASTERTYPEMASK = 7,
    rwRASTERDONTALLOCATE = 128,
    rwRASTERTYPEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwRasterType RwRasterType;

enum RwTextureStreamFlags
{
    rwNATEXTURESTREAMFLAG,
    rwTEXTURESTREAMFLAGSUSERMIPMAPS,
    rwTEXTURESTREAMFLAGSFORCEENUMSIZEINT = 2147483647,
};
typedef enum RwTextureStreamFlags RwTextureStreamFlags;

enum RxClusterForcePresent
{
    rxCLALLOWABSENT,
    rxCLFORCEPRESENT,
    rxCLUSTERFORCEPRESENTFORCEENUMSIZEINT = 2147483647,
};
typedef enum RxClusterForcePresent RxClusterForcePresent;

enum RxClusterValid
{
    rxCLVALID_NOCHANGE,
    rxCLVALID_VALID,
    rxCLVALID_INVALID,
    rxCLUSTERVALIDFORCEENUMSIZEINT = 2147483647,
};
typedef enum RxClusterValid RxClusterValid;

enum RxClusterValidityReq
{
    rxCLREQ_DONTWANT,
    rxCLREQ_REQUIRED,
    rxCLREQ_OPTIONAL,
    rxCLUSTERVALIDITYREQFORCEENUMSIZEINT = 2147483647,
};
typedef enum RxClusterValidityReq RxClusterValidityReq;

enum RxNodeDefEditable
{
    rxNODEDEFCONST,
    rxNODEDEFEDITABLE,
    rxNODEDEFEDITABLEFORCEENUMSIZEINT = 2147483647,
};
typedef enum RxNodeDefEditable RxNodeDefEditable;

enum RxRenderStateFlag
{
    rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE = 1,
    rxRENDERSTATEFLAG_ZTESTENABLE,
    rxRENDERSTATEFLAG_ZWRITEENABLE = 4,
    rxRENDERSTATEFLAG_VERTEXALPHAENABLE = 8,
    rxRENDERSTATEFLAG_FOGENABLE = 16,
    rxRENDERSTATEFLAGFORCEENUMSIZEINT = 2147483647,
};
typedef enum RxRenderStateFlag RxRenderStateFlag;

enum rxEmbeddedPacketState
{
    rxPKST_PACKETLESS,
    rxPKST_UNUSED,
    rxPKST_INUSE,
    rxPKST_PENDING,
    rxEMBEDDEDPACKETSTATEFORCEENUMSIZEINT = 2147483647,
};
typedef enum rxEmbeddedPacketState rxEmbeddedPacketState;

enum RxGeometryFlag
{
    rxGEOMETRY_TRISTRIP = 0x01,
    rxGEOMETRY_POSITIONS = 0x02,
    rxGEOMETRY_TEXTURED = 0x04,
    rxGEOMETRY_PRELIT = 0x08,
    rxGEOMETRY_NORMALS = 0x10,
    rxGEOMETRY_LIGHT = 0x20,
    rxGEOMETRY_MODULATE = 0x40,
    rxGEOMETRY_TEXTURED2 = 0x80,
    rxGEOMETRY_COLORED = 0x100,
    rxGEOMETRYFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RxGeometryFlag RxGeometryFlag;

enum RwRasterPrivateFlag
{
    rwRASTERGAMMACORRECTED = 0x01,
    rwRASTERPIXELLOCKEDREAD = 0x02,
    rwRASTERPIXELLOCKEDWRITE = 0x04,
    rwRASTERPIXELLOCKED = (rwRASTERPIXELLOCKEDREAD | rwRASTERPIXELLOCKEDWRITE),
    rwRASTERPALETTELOCKEDREAD = 0x08,
    rwRASTERPALETTELOCKEDWRITE = 0x10,
    rwRASTERPALETTEVOLATILE = 0x40,
    rwRASTERPIXELLOCKEDRAW = 0x20,
    rwRASTERPRIVATEFLAGFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwRasterPrivateFlag RwRasterPrivateFlag;

enum RwRasterFlipMode
{
    rwRASTERFLIPDONTWAIT = 0,
    rwRASTERFLIPWAITVSYNC = 1,
    rwRASTERFLIPMODEFORCEENUMSIZEINT = RWFORCEENUMSIZEINT
};
typedef enum RwRasterFlipMode RwRasterFlipMode;

struct RwBBox
{
    RwV3d sup;
    RwV3d inf;
};

typedef RwCamera *(*RwCameraBeginUpdateFunc)(RwCamera *);

typedef RwCamera *(*RwCameraCallBack)(RwCamera *, void *);

typedef RwCamera *(*RwCameraEndUpdateFunc)(RwCamera *);

struct RwFrame
{
    RwObject object;
    RwLLLink inDirtyListLink;
    RwMatrix modelling;
    RwMatrix ltm;
    RwLinkList objectList;
    RwFrame *child;
    RwFrame *next;
    RwFrame *root;
};

typedef RwFrame *(*RwFrameCallBack)(RwFrame *, void *);

struct RwFrustumPlane
{
    RwPlane plane;
    RwUInt8 closestX;
    RwUInt8 closestY;
    RwUInt8 closestZ;
    RwUInt8 pad;
};

struct RxObjSpace3DVertex
{
    RwV3d objVertex;
    RwV3d objNormal;
    RwUInt32 color;
    RwReal u;
    RwReal v;
};

typedef RxObjSpace3DVertex RxObjSpace3DLitVertex;

typedef RxObjSpace3DLitVertex RwIm3DVertex;

struct RwImage
{
    RwInt32 flags;
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
    RwUInt8 *cpPixels;
    RwRGBA *palette;
};

typedef RwImage *(*RwImageCallBackRead)(const RwChar *);

typedef RwImage *(*RwImageCallBackWrite)(RwImage *, const RwChar *);

typedef RwObjectHasFrame *(*RwObjectHasFrameSyncFunction)(RwObjectHasFrame *);

struct RwObjectHasFrame
{
    RwObject object;
    RwLLLink lFrame;
    RwObjectHasFrameSyncFunction sync;
};

struct RwTexDictionary
{
    RwObject object;
    RwLinkList texturesInDict;
    RwLLLink lInInstance;
};

typedef RwTexDictionary *(*RwTexDictionaryCallBack)(RwTexDictionary *, void *);

struct RwTexture
{
    RwRaster *raster;
    RwTexDictionary *dict;
    RwLLLink lInDictionary;
    RwChar name[32];
    RwChar mask[32];
    RwUInt32 filterAddressing;
    RwInt32 refCount;
};

typedef RwTexture *(*RwTextureCallBack)(RwTexture *, void *);

typedef RwTexture *(*RwTextureCallBackFind)(const RwChar *);

typedef RwRaster *(*RwTextureCallBackMipmapGeneration)(RwRaster *, RwImage *);

typedef RwBool (*RwTextureCallBackMipmapName)(RwChar *, RwChar *, RwUInt8, RwInt32);

typedef RwTexture *(*RwTextureCallBackRead)(const RwChar *, const RwChar *);

struct RxCluster
{
    RwUInt16 flags;
    RwUInt16 stride;
    void *data;
    void *currentData;
    RwUInt32 numAlloced;
    RwUInt32 numUsed;
    RxPipelineCluster *clusterRef;
    RwUInt32 attributes;
};

struct RxClusterDefinition
{
    RwChar *name;
    RwUInt32 defaultStride;
    RwUInt32 defaultAttributes;
    const RwChar *attributeSet;
};

struct RxClusterRef
{
    RxClusterDefinition *clusterDef;
    RxClusterForcePresent forcePresent;
    RwUInt32 reserved;
};

typedef RwUInt32 (*RxConfigMsgHandlerFn)(RxPipelineNode *, RwUInt32, RwUInt32, void *);

struct RxPipelineNodeParam
{
    void *dataParam;
    RxHeap *heap;
};

struct RxExecutionContext
{
    RxPipeline *pipeline;
    RxPipelineNode *currentNode;
    RwInt32 exitCode;
    RwUInt32 pad;
    RxPipelineNodeParam params;
};

struct RxHeap
{
    RwUInt32 superBlockSize;
    rxHeapSuperBlockDescriptor *head;
    rxHeapBlockHeader *headBlock;
    rxHeapFreeBlock *freeBlocks;
    RwUInt32 entriesAlloced;
    RwUInt32 entriesUsed;
    RwBool dirty;
};

struct RxIoSpec
{
    RwUInt32 numClustersOfInterest;
    RxClusterRef *clustersOfInterest;
    RxClusterValidityReq *inputRequirements;
    RwUInt32 numOutputs;
    RxOutputSpec *outputs;
};

struct RxPipeline
{
    RwBool locked;
    RwUInt32 numNodes;
    RxPipelineNode *nodes;
    RwUInt32 packetNumClusterSlots;
    rxEmbeddedPacketState embeddedPacketState;
    RxPacket *embeddedPacket;
    RwUInt32 numInputRequirements;
    RxPipelineRequiresCluster *inputRequirements;
    void *superBlock;
    RwUInt32 superBlockSize;
    RwUInt32 entryPoint;
    RwUInt32 pluginId;
    RwUInt32 pluginData;
};

typedef RxPipeline RxLockedPipe;

typedef RwBool (*RxNodeBodyFn)(RxPipelineNode *, const RxPipelineNodeParam *);

typedef RwBool (*RxNodeInitFn)(RxNodeDefinition *);

typedef void (*RxNodeTermFn)(RxNodeDefinition *);

typedef RwBool (*RxPipelineNodeInitFn)(RxPipelineNode *);

typedef void (*RxPipelineNodeTermFn)(RxPipelineNode *);

typedef RwBool (*RxPipelineNodeConfigFn)(RxPipelineNode *, RxPipeline *);

struct RxNodeMethods
{
    RxNodeBodyFn nodeBody;
    RxNodeInitFn nodeInit;
    RxNodeTermFn nodeTerm;
    RxPipelineNodeInitFn pipelineNodeInit;
    RxPipelineNodeTermFn pipelineNodeTerm;
    RxPipelineNodeConfigFn pipelineNodeConfig;
    RxConfigMsgHandlerFn configMsgHandler;
};

struct RxNodeDefinition
{
    RwChar *name;
    RxNodeMethods nodeMethods;
    RxIoSpec io;
    RwUInt32 pipelineNodePrivateDataSize;
    RxNodeDefEditable editable;
    RwInt32 InputPipesCnt;
};

struct RxOutputSpec
{
    RwChar *name;
    RxClusterValid *outputClusters;
    RxClusterValid allOtherClusters;
};

struct RxPacket
{
    RwUInt16 flags;
    RwUInt16 numClusters;
    RxPipeline *pipeline;
    RwUInt32 *inputToClusterSlot;
    RwUInt32 *slotsContinue;
    RxPipelineCluster **slotClusterRefs;
    RxCluster clusters[1];
};

struct RxPipelineCluster
{
    RxClusterDefinition *clusterRef;
    RwUInt32 creationAttributes;
};

struct RxPipelineNode
{
    RxNodeDefinition *nodeDef;
    RwUInt32 numOutputs;
    RwUInt32 *outputs;
    RxPipelineCluster **slotClusterRefs;
    RwUInt32 *slotsContinue;
    void *privateData;
    RwUInt32 *inputToClusterSlot;
    RxPipelineNodeTopSortData *topSortData;
    void *initializationData;
    RwUInt32 initializationDataSize;
};

typedef RxPipelineNode *(*RxPipelineNodeOutputCallBack)(RxPipelineNode *, RxPipelineNode *, void *);

struct RxPipelineNodeTopSortData
{
    RwUInt32 numIns;
    RwUInt32 numInsVisited;
    rxReq *req;
};

struct RxPipelineRequiresCluster
{
    RxClusterDefinition *clusterDef;
    RxClusterValidityReq rqdOrOpt;
    RwUInt32 slotIndex;
};

struct RxRenderStateVector
{
    RwUInt32 Flags;
    RwShadeMode ShadeMode;
    RwBlendFunction SrcBlend;
    RwBlendFunction DestBlend;
    RwRaster *TextureRaster;
    RwTextureAddressMode AddressModeU;
    RwTextureAddressMode AddressModeV;
    RwTextureFilterMode FilterMode;
    RwRGBA BorderColor;
    RwFogType FogType;
    RwRGBA FogColor;
};

typedef RwIm2DVertex RxScrSpace2DVertex;

struct _rwIm3DPoolStash
{
    RwUInt32 flags;
    RwMatrix *ltm;
    RwUInt32 numVerts;
    RxObjSpace3DVertex *objVerts;
    RxCamSpace3DVertex *camVerts;
    RxScrSpace2DVertex *devVerts;
    RxMeshStateVector *meshState;
    RxRenderStateVector *renderState;
    RxPipeline *pipeline;
    RwPrimitiveType primType;
    RxVertexIndex *indices;
    RwUInt32 numIndices;
};

struct rpTextureChunkInfo
{
    RwTextureFilterMode filtering;
    RwTextureAddressMode addressingU;
    RwTextureAddressMode addressingV;
};

struct rwFrameList
{
    RwFrame **frames;
    RwInt32 numFrames;
};

struct rwIm3DPool
{
    RwUInt16 numElements;
    RwUInt16 pad;
    void *elements;
    RwInt32 stride;
    _rwIm3DPoolStash stash;
};

struct rwIm3DRenderPipelines
{
    RxPipeline *triList;
    RxPipeline *triFan;
    RxPipeline *triStrip;
    RxPipeline *lineList;
    RxPipeline *polyLine;
    RxPipeline *pointList;
};

struct rwImmediGlobals
{
    RxPipeline *im3DTransformPipeline;
    rwIm3DRenderPipelines im3DRenderPipelines;
    RxPipeline *platformIm3DTransformPipeline;
    rwIm3DRenderPipelines platformIm3DRenderPipelines;
    rwIm3DPool curPool;
};

struct rwPipeGlobals
{
    RwFreeList *pipesFreeList;
    RxRenderStateVector defaultRenderState;
    RwLinkList allPipelines;
    RwUInt32 maxNodesPerPipe;
    RxPipeline *currentAtomicPipeline;
    RxPipeline *currentWorldSectorPipeline;
    RxPipeline *currentMaterialPipeline;
    RxPipeline *genericAtomicPipeline;
    RxPipeline *genericWorldSectorPipeline;
    RxPipeline *genericMaterialPipeline;
    RxPipeline *platformAtomicPipeline;
    RxPipeline *platformWorldSectorPipeline;
    RxPipeline *platformMaterialPipeline;
};

struct rwStreamCamera
{
    RwV2d viewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwUInt32 projection;
};

struct rxHeapBlockHeader
{
    rxHeapBlockHeader *prev;
    rxHeapBlockHeader *next;
    RwUInt32 size;
    rxHeapFreeBlock *freeEntry;
    RwUInt32 pad[4];
};

struct rxHeapFreeBlock
{
    RwUInt32 size;
    rxHeapBlockHeader *ptr;
};

struct rxHeapSuperBlockDescriptor
{
    void *start;
    RwUInt32 size;
    rxHeapSuperBlockDescriptor *next;
};

struct RwCamera
{
    RwObjectHasFrame object;
    RwCameraProjection projectionType;
    RwCameraBeginUpdateFunc beginUpdate;
    RwCameraEndUpdateFunc endUpdate;
    RwMatrix viewMatrix;
    RwRaster *frameBuffer;
    RwRaster *zBuffer;
    RwV2d viewWindow;
    RwV2d recipViewWindow;
    RwV2d viewOffset;
    RwReal nearPlane;
    RwReal farPlane;
    RwReal fogPlane;
    RwReal zScale;
    RwReal zShift;
    RwFrustumPlane frustumPlanes[6];
    RwBBox frustumBoundBox;
    RwV3d frustumCorners[8];
};

typedef RwUInt32 *RxNodeOutput;

typedef RxPipelineNode *RxNodeInput;

struct RxD3D9VertexStream
{
    void *vertexBuffer;
    RwUInt32 offset;
    RwUInt32 stride;
    RwUInt16 geometryFlags;
    RwUInt8 managed;
    RwUInt8 dynamicLock;
};

struct RwRaster
{
    RwRaster *parent;
    RwUInt8 *cpPixels;
    RwUInt8 *palette;
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
    RwInt16 nOffsetX;
    RwInt16 nOffsetY;
    RwUInt8 cType;
    RwUInt8 cFlags;
    RwUInt8 privateFlags;
    RwUInt8 cFormat;
    RwUInt8 *originalPixels;
    RwInt32 originalWidth;
    RwInt32 originalHeight;
    RwInt32 originalStride;
};

typedef void (*rwD3D9DeviceRestoreCallBack)(void);

struct _rwPalQuantRGBABox
{
    RwInt32 col0[4];
    RwInt32 col1[4];
};

struct _rwPalQuantLeafNode
{
    RwReal weight;
    RwRGBAReal ac;
    RwReal var;
    RwUInt8 palIndex;
};

struct _rwPalQuantBranchNode
{
    _rwPalQuantOctNode *dir[16];
};

struct _rwPalQuantOctNode
{
    _rwPalQuantLeafNode Leaf;
    _rwPalQuantBranchNode Branch;
};

struct RwPalQuant
{
    _rwPalQuantRGBABox Mcube[256];
    RwReal Mvv[256];
    _rwPalQuantLeafNode Mvol[256];
    _rwPalQuantOctNode *root;
    RwFreeList *cubefreelist;
};

#ifdef __cplusplus
extern "C" {
#endif

extern RxExecutionContext _rxExecCtxGlobal;
extern RwInt32 _rxHeapInitialSize;
extern RwInt32 _rxPipelineGlobalsOffset;
extern RwInt32 _rxPipelineMaxNodes;
RwBBox *RwBBoxAddPoint(RwBBox *boundBox, const RwV3d *vertex);
RwBBox *RwBBoxCalculate(RwBBox *boundBox, const RwV3d *verts, RwInt32 numVerts);
RwBool RwBBoxContainsPoint(const RwBBox *boundBox, const RwV3d *vertex);
RwBBox *RwBBoxInitialize(RwBBox *boundBox, const RwV3d *vertex);
RwCamera *RwCameraBeginUpdate(RwCamera *camera);
RwCameraChunkInfo *RwCameraChunkInfoRead(RwStream *stream, RwCameraChunkInfo *cameraChunkInfo, RwInt32 *bytesRead);
RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 clearMode);
RwCamera *RwCameraClone(RwCamera *camera);
RwCamera *RwCameraCreate(void);
RwBool RwCameraDestroy(RwCamera *camera);
RwCamera *RwCameraEndUpdate(RwCamera *camera);
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere);
RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID);
RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwCameraRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip);
void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip);
RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection);
RwInt32 RwCameraSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset);
RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow);
RwCamera *RwCameraShowRaster(RwCamera *camera, void *dev, RwUInt32 flags);
RwUInt32 RwCameraStreamGetSize(const RwCamera *camera);
RwCamera *RwCameraStreamRead(RwStream *stream);
const RwCamera *RwCameraStreamWrite(const RwCamera *camera, RwStream *stream);
RwBool RwCameraValidatePlugins(const RwCamera *camera);
RwBool RwD3D9CameraAttachWindow(void *camera, void *hwnd);
RwBool RwD3D9CameraIsBBoxFullyInsideFrustum(const void *camera, const void *boundingBox);
RwBool RwD3D9CameraIsSphereFullyInsideFrustum(const void *camera, const void *sphere);
RwBool RwD3D9ChangeMultiSamplingLevels(RwUInt32 numLevels);
RwBool RwD3D9ChangeVideoMode(RwInt32 modeIndex);
RwBool RwD3D9CreatePixelShader(const RwUInt32 *function, void **shader);
RwBool RwD3D9CreateVertexBuffer(RwUInt32 stride, RwUInt32 size, void **vertexBuffer, RwUInt32 *offset);
RwBool RwD3D9CreateVertexDeclaration(const void *elements, void **vertexdeclaration);
RwBool RwD3D9CreateVertexShader(const RwUInt32 *function, void **shader);
RwTexture *RwD3D9DDSTextureRead(const RwChar *name, const RwChar *maskname);
void RwD3D9DeletePixelShader(void *shader);
void RwD3D9DeleteVertexDeclaration(void *vertexdeclaration);
void RwD3D9DeleteVertexShader(void *shader);
void RwD3D9DestroyVertexBuffer(RwUInt32 stride, RwUInt32 size, void *vertexBuffer, RwUInt32 offset);
RwBool RwD3D9DeviceSupportsDXTTexture(void);
RwBool RwD3D9DynamicVertexBufferCreate(RwUInt32 size, void **vertexBuffer);
void RwD3D9DynamicVertexBufferDestroy(void *vertexBuffer);
RwBool RwD3D9DynamicVertexBufferLock(RwUInt32 vertexSize, RwUInt32 numVertex, void **vertexBufferOut, void **vertexDataOut, RwUInt32 *baseIndexOut);
RwBool RwD3D9DynamicVertexBufferUnlock(void *vertexBuffer);
RwBool RwD3D9EnableLight(RwInt32 index, RwBool enable);
RwUInt32 RwD3D9EngineGetMaxMultiSamplingLevels(void);
void RwD3D9EngineSetMultiSamplingLevels(RwUInt32 numLevels);
void RwD3D9EngineSetMultiThreadSafe(RwBool enable);
void RwD3D9EngineSetRefreshRate(RwUInt32 refreshRate);
void RwD3D9EngineSetSoftwareVertexProcessing(RwBool enable);
const void *RwD3D9GetCaps(void);
void *RwD3D9GetCurrentD3DDevice(void);
void *RwD3D9GetCurrentD3DRenderTarget(RwUInt32 index);
void RwD3D9GetLight(RwInt32 index, void *light);
void RwD3D9GetRenderState(RwUInt32 state, void *value);
void RwD3D9GetSamplerState(RwUInt32 stage, RwUInt32 type, void *value);
RwUInt32 RwD3D9GetStencilClear(void);
void RwD3D9GetTextureStageState(RwUInt32 stage, RwUInt32 type, void *value);
void RwD3D9GetTransform(RwUInt32 state, void *matrix);
RwBool RwD3D9IndexBufferCreate(RwUInt32 numIndices, void **indexBuffer);
RwRaster *RwD3D9RasterCreate(RwUInt32 width, RwUInt32 height, RwUInt32 d3dFormat, RwUInt32 flags);
RwBool RwD3D9RasterIsCompressed(const RwRaster *raster);
RwRaster *RwD3D9RasterStreamReadDDS(RwStream *stream);
RwBool RwD3D9SetClipPlane(RwUInt32 index, const RwV4d *plane);
RwBool RwD3D9SetLight(RwInt32 index, const void *light);
RwBool RwD3D9SetMaterial(const void *material);
void RwD3D9SetRenderState(RwUInt32 state, RwUInt32 value);
RwBool RwD3D9SetRenderTarget(RwUInt32 index, RwRaster *raster);
void RwD3D9SetSamplerState(RwUInt32 stage, RwUInt32 type, RwUInt32 value);
void RwD3D9SetStencilClear(RwUInt32 stencilClear);
void RwD3D9SetStreamSource(RwUInt32 streamNumber, void *streamData, RwUInt32 offset, RwUInt32 stride);
RwBool RwD3D9SetSurfaceProperties(const RwSurfaceProperties *surfaceProps, const RwRGBA *color, RwUInt32 flags);
RwBool RwD3D9SetTexture(RwTexture *texture, RwUInt32 stage);
void RwD3D9SetTextureStageState(RwUInt32 stage, RwUInt32 type, RwUInt32 value);
RwBool RwD3D9SetTransform(RwUInt32 state, const void *matrix);
RwBool RwD3D9SetTransformWorld(const RwMatrix *matrix);
void RwD3D9VertexBufferManagerChangeDefaultSize(RwUInt32 defaultSize);
RwFrame *RwFrameAddChild(RwFrame *parent, RwFrame *child);
RwFrame *RwFrameAddChildNoUpdate(RwFrame *parent, RwFrame *child);
RwFrame *RwFrameCloneHierarchy(RwFrame *root);
RwInt32 RwFrameCount(RwFrame *frame);
RwFrame *RwFrameCreate(void);
RwBool RwFrameDeInit(RwFrame *frame);
RwBool RwFrameDestroy(RwFrame *frame);
RwBool RwFrameDestroyHierarchy(RwFrame *frame);
RwBool RwFrameDirty(const RwFrame *frame);
RwFrame *RwFrameForAllChildren(RwFrame *frame, RwFrameCallBack callBack, void *data);
RwFrame *RwFrameForAllObjects(RwFrame *frame, RwObjectCallBack callBack, void *data);
RwMatrix *RwFrameGetLTM(RwFrame *frame);
RwInt32 RwFrameGetPluginOffset(RwUInt32 pluginID);
RwFrame *RwFrameGetRoot(const RwFrame *frame);
RwBool RwFrameInit(RwFrame *frame);
void RwFrameListSetAutoUpdate(RwBool flag);
RwFrame *RwFrameOrthoNormalize(RwFrame *frame);
RwInt32 RwFrameRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwFrameRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RwFrame *RwFrameRemoveChild(RwFrame *child);
RwFrame *RwFrameRotate(RwFrame *frame, const RwV3d *axis, RwReal angle, RwOpCombineType combine);
RwFrame *RwFrameScale(RwFrame *frame, const RwV3d *v, RwOpCombineType combine);
void RwFrameSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwFrame *RwFrameSetIdentity(RwFrame *frame);
RwInt32 RwFrameSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine);
RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine);
RwFrame *RwFrameUpdateObjects(RwFrame *frame);
RwBool RwFrameValidatePlugins(const RwFrame *frame);
RwBool RwIm3DEnd(void);
RxPipeline *RwIm3DGetRenderPipeline(RwPrimitiveType primType);
RxPipeline *RwIm3DGetTransformPipeline(void);
RwBool RwIm3DRenderIndexedPrimitive(RwPrimitiveType primType, RwImVertexIndex *indices, RwInt32 numIndices);
RwBool RwIm3DRenderLine(RwInt32 vert1, RwInt32 vert2);
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);
RwBool RwIm3DRenderTriangle(RwInt32 vert1, RwInt32 vert2, RwInt32 vert3);
RxPipeline *RwIm3DSetRenderPipeline(RxPipeline *pipeline, RwPrimitiveType primType);
RxPipeline *RwIm3DSetTransformPipeline(RxPipeline *pipeline);
void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags);
RwImage *RwImageAllocatePixels(RwImage *image);
RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask);
RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage);
RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth);
RwImage *RwImageCreateResample(const RwImage *srcImage, RwInt32 width, RwInt32 height);
RwBool RwImageDestroy(RwImage *image);
const RwChar *RwImageFindFileType(const RwChar *imageName);
RwImage *RwImageFindRasterFormat(RwImage *ipImage, RwInt32 nRasterType, RwInt32 *npWidth, RwInt32 *npHeight, RwInt32 *npDepth, RwInt32 *npFormat);
void RwImageFormatSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwImage *RwImageFreePixels(RwImage *image);
RwImage *RwImageGammaCorrect(RwImage *image);
RwReal RwImageGetGamma(void);
RwChar *RwImageGetPath(void);
RwInt32 RwImageGetPluginOffset(RwUInt32 pluginID);
RwImage *RwImageMakeMask(RwImage *image);
RwImage *RwImageRead(const RwChar *imageName);
RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskName);
RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead imageRead, RwImageCallBackWrite imageWrite);
RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwImage *RwImageResample(RwImage *dstImage, const RwImage *srcImage);
RwImage *RwImageResize(RwImage *image, RwInt32 width, RwInt32 height);
void RwImageSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwImage *RwImageSetFromRaster(RwImage *image, RwRaster *raster);
RwBool RwImageSetGamma(RwReal gammaValue);
const RwChar *RwImageSetPath(const RwChar *path);
RwInt32 RwImageStreamGetSize(const RwImage *image);
RwImage *RwImageStreamRead(RwStream *stream);
const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream);
RwBool RwImageValidatePlugins(const RwImage *image);
RwImage *RwImageWrite(RwImage *image, const RwChar *imageName);
void RwPalQuantAddImage(RwPalQuant *pq, RwImage *img, RwReal weight);
RwUInt32 RwPalQuantGetMaxDepth(void);
RwBool RwPalQuantInit(RwPalQuant *pq);
void RwPalQuantMatchImage(RwUInt8 *dstpixels, RwInt32 dststride, RwInt32 dstdepth, RwBool dstPacked, RwPalQuant *pq, RwImage *img);
RwInt32 RwPalQuantResolvePalette(RwRGBA *palette, RwInt32 maxcols, RwPalQuant *pq);
void RwPalQuantSetMaxDepth(RwUInt32 depth);
void RwPalQuantTerm(RwPalQuant *pq);
RwRGBA *RwRGBAGammaCorrect(RwRGBA *rgb);
RwRGBA *RwRGBAGetRasterPixel(RwRGBA *rgbOut, RwRaster *raster, RwInt32 x, RwInt32 y);
RwRGBA *RwRGBASetFromPixel(RwRGBA *rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat);
RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat);
RwBool RwRasterClear(RwInt32 pixelValue);
RwBool RwRasterClearRect(RwRect *rect, RwInt32 pixelValue);
RwRaster *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);
RwBool RwRasterDestroy(RwRaster *raster);
RwRaster *RwRasterGetCurrentContext(void);
RwInt32 RwRasterGetNumLevels(RwRaster *raster);
RwRaster *RwRasterGetOffset(RwRaster *raster, RwInt16 *xOffset, RwInt16 *yOffset);
RwInt32 RwRasterGetPluginOffset(RwUInt32 pluginID);
RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode);
RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode);
RwRaster *RwRasterPopContext(void);
RwRaster *RwRasterPushContext(RwRaster *raster);
RwRaster *RwRasterRead(const RwChar *filename);
RwRaster *RwRasterReadMaskedRaster(const RwChar *filename, const RwChar *maskname);
RwInt32 RwRasterRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwRaster *RwRasterRender(RwRaster *raster, RwInt32 x, RwInt32 y);
RwRaster *RwRasterRenderFast(RwRaster *raster, RwInt32 x, RwInt32 y);
RwRaster *RwRasterRenderScaled(RwRaster *raster, RwRect *rect);
void RwRasterSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image);
RwRaster *RwRasterShowRaster(RwRaster *raster, void *dev, RwUInt32 flags);
RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);
RwRaster *RwRasterUnlock(RwRaster *raster);
RwRaster *RwRasterUnlockPalette(RwRaster *raster);
RwBool RwRasterValidatePlugins(const RwRaster *raster);
RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture);
RwTexDictionary *RwTexDictionaryCreate(void);
RwBool RwTexDictionaryDestroy(RwTexDictionary *dict);
RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name);
RwBool RwTexDictionaryForAllTexDictionaries(RwTexDictionaryCallBack fpCallBack, void *pData);
const RwTexDictionary *RwTexDictionaryForAllTextures(const RwTexDictionary *dict, RwTextureCallBack fpCallBack, void *pData);
RwTexDictionary *RwTexDictionaryGetCurrent(void);
RwInt32 RwTexDictionaryGetPluginOffset(RwUInt32 pluginID);
RwInt32 RwTexDictionaryRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwTexDictionaryRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture);
RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict);
void RwTexDictionarySetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwInt32 RwTexDictionarySetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTexDictionaryStreamGetSize(const RwTexDictionary *texDict);
RwTexDictionary *RwTexDictionaryStreamRead(RwStream *stream);
const RwTexDictionary *RwTexDictionaryStreamWrite(const RwTexDictionary *texDict, RwStream *stream);
RwBool RwTexDictionaryValidatePlugins(const RwTexDictionary *dict);
RwTexture *RwTextureCreate(RwRaster *raster);
RwBool RwTextureDestroy(RwTexture *texture);
RwBool RwTextureGenerateMipmapName(RwChar *name, RwChar *maskName, RwUInt8 mipLevel, RwInt32 format);
RwBool RwTextureGetAutoMipmapping(void);
RwTextureCallBackFind RwTextureGetFindCallBack(void);
RwTextureCallBackMipmapGeneration RwTextureGetMipmapGenerationCallBack(void);
RwTextureCallBackMipmapName RwTextureGetMipmapNameCallBack(void);
RwBool RwTextureGetMipmapping(void);
RwInt32 RwTextureGetPluginOffset(RwUInt32 pluginID);
RwTextureCallBackRead RwTextureGetReadCallBack(void);
RwBool RwTextureRasterGenerateMipmaps(RwRaster *raster, RwImage *image);
RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName);
RwInt32 RwTextureRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB, RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB);
RwInt32 RwTextureRegisterPluginStream(RwUInt32 pluginID, RwPluginDataChunkReadCallBack readCB, RwPluginDataChunkWriteCallBack writeCB, RwPluginDataChunkGetSizeCallBack getSizeCB);
RwBool RwTextureSetAutoMipmapping(RwBool enable);
RwBool RwTextureSetFindCallBack(RwTextureCallBackFind fpCallBack);
void RwTextureSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName);
RwBool RwTextureSetMipmapGenerationCallBack(RwTextureCallBackMipmapGeneration callback);
RwBool RwTextureSetMipmapNameCallBack(RwTextureCallBackMipmapName callback);
RwBool RwTextureSetMipmapping(RwBool enable);
RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name);
RwTexture *RwTextureSetRaster(RwTexture *texture, RwRaster *raster);
RwBool RwTextureSetReadCallBack(RwTextureCallBackRead fpCallBack);
RwInt32 RwTextureSetStreamAlwaysCallBack(RwUInt32 pluginID, RwPluginDataChunkAlwaysCallBack alwaysCB);
RwUInt32 RwTextureStreamGetSize(const RwTexture *texture);
RwTexture *RwTextureStreamRead(RwStream *stream);
const RwTexture *RwTextureStreamWrite(const RwTexture *texture, RwStream *stream);
RwBool RwTextureValidatePlugins(const RwTexture *texture);
RxCluster *RxClusterDestroyData(RxCluster *cluster);
RwUInt32 RxClusterGetAttributes(RxCluster *cluster);
RxCluster *RxClusterInitializeData(RxCluster *cluster, RwUInt32 numElements, RwUInt16 stride);
RxCluster *RxClusterLockWrite(RxPacket *packet, RwUInt32 clusterIndex, RxPipelineNode *node);
RxCluster *RxClusterResizeData(RxCluster *cluster, RwUInt32 numElements);
RxCluster *RxClusterSetAttributes(RxCluster *cluster, RwUInt32 attributes);
RxCluster *RxClusterSetData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements);
RxCluster *RxClusterSetExternalData(RxCluster *cluster, void *data, RwInt32 stride, RwInt32 numElements);
RxCluster *RxClusterSetStride(RxCluster *cluster, RwInt32 stride);
void RxClusterUnlock(RxCluster *cluster);
void *RxHeapAlloc(RxHeap *heap, RwUInt32 size);
RxHeap *RxHeapCreate(RwUInt32 size);
void RxHeapDestroy(RxHeap *heap);
void RxHeapFree(RxHeap *heap, void *block);
RxHeap *RxHeapGetGlobalHeap(void);
void *RxHeapRealloc(RxHeap *heap, void *block, RwUInt32 newSize, RwBool allowCopy);
RxLockedPipe *RxLockedPipeAddFragment(RxPipeline *pipeline, RwUInt32 *firstIndex, RxNodeDefinition *nodeDef0, ...);
RxPipeline *RxLockedPipeAddPath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);
RxPipeline *RxLockedPipeDeleteNode(RxPipeline *pipeline, RxPipelineNode *node);
RxPipeline *RxLockedPipeDeletePath(RxPipeline *pipeline, RwUInt32 *out, RxPipelineNode *in);
RxPipelineNode *RxLockedPipeGetEntryPoint(RxPipeline *pipeline);
RxPipeline *RxLockedPipeReplaceNode(RxPipeline *pipeline, RxPipelineNode *node, RxNodeDefinition *nodeDef);
RxPipeline *RxLockedPipeSetEntryPoint(RxPipeline *pipeline, RxPipelineNode *in);
RxPipeline *RxLockedPipeUnlock(RxPipeline *pipeline);
RxPacket *RxPacketCreate(RxPipelineNode *self);
RxPipeline *RxPipelineClone(RxPipeline *pipeline);
RwUInt32 RxPipelineClusterGetCreationAttributes(RxPipelineCluster *cluster);
RxPipelineCluster *RxPipelineClusterSetCreationAttributes(RxPipelineCluster *cluster, RwUInt32 creationAttributes);
RxPipeline *RxPipelineCreate(void);
RxPipeline *RxPipelineExecute(RxPipeline *pipeline, void *data, RwBool heapReset);
RxPipelineNode *RxPipelineFindNodeByIndex(RxPipeline *pipeline, RwUInt32 nodeindex);
RxPipelineNode *RxPipelineFindNodeByName(RxPipeline *pipeline, const RwChar *name, RxPipelineNode *start, RwInt32 *nodeIndex);
RxPipeline *RxPipelineInsertDebugNode(RxPipeline *pipeline, RxPipelineNode *before, RxPipelineNode *after, RxNodeDefinition *debugNodeDef);
RxLockedPipe *RxPipelineLock(RxPipeline *pipeline);
RxNodeDefinition *RxPipelineNodeCloneDefinition(RxPipelineNode *node, RxClusterDefinition *cluster2add);
void *RxPipelineNodeCreateInitData(RxPipelineNode *node, RwUInt32 size);
RxNodeInput RxPipelineNodeFindInput(RxPipelineNode *node);
RxNodeOutput RxPipelineNodeFindOutputByIndex(RxPipelineNode *node, RwUInt32 outputindex);
RxNodeOutput RxPipelineNodeFindOutputByName(RxPipelineNode *node, const RwChar *outputname);
RxPipelineNode *RxPipelineNodeForAllConnectedOutputs(RxPipelineNode *node, RxPipeline *pipeline, RxPipelineNodeOutputCallBack callbackfn, void *callbackdata);
void *RxPipelineNodeGetInitData(RxPipelineNode *node);
RxPipelineCluster *RxPipelineNodeGetPipelineCluster(RxPipelineNode *node, RwUInt32 clustersOfInterestIndex);
RxPipeline *RxPipelineNodeReplaceCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *oldClusterDef, RxClusterDefinition *newClusterDef);
RxPipeline *RxPipelineNodeRequestCluster(RxPipeline *pipeline, RxPipelineNode *node, RxClusterDefinition *clusterDef);
RwUInt32 RxPipelineNodeSendConfigMsg(RxPipelineNode *dest, RwUInt32 msg, RwUInt32 intparam, void *ptrparam);
void RxPipelineSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc);
RxRenderStateVector *RxRenderStateVectorCreate(RwBool current);
void RxRenderStateVectorDestroy(RxRenderStateVector *rsvp);
const RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void);
RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *rsvp);
RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *rsvp);
rwD3D9DeviceRestoreCallBack _rwD3D9DeviceGetRestoreCallback(void);
void _rwD3D9DeviceSetRestoreCallback(rwD3D9DeviceRestoreCallBack callback);
void _rwD3D9DrawIndexedPrimitive(RwUInt32 primitiveType, RwInt32 baseVertexIndex, RwUInt32 minIndex, RwUInt32 numVertices, RwUInt32 startIndex, RwUInt32 primitiveCount);
void _rwD3D9DrawIndexedPrimitiveUP(RwUInt32 primitiveType, RwUInt32 minIndex, RwUInt32 numVertices, RwUInt32 primitiveCount, const void *indexData, const void *vertexStreamZeroData, RwUInt32 vertexStreamZeroStride);
void _rwD3D9DrawPrimitive(RwUInt32 primitiveType, RwUInt32 startVertex, RwUInt32 primitiveCount);
void _rwD3D9DrawPrimitiveUP(RwUInt32 primitiveType, RwUInt32 primitiveCount, const void *vertexStreamZeroData, RwUInt32 vertexStreamZeroStride);
void _rwD3D9RasterConvertToNonPalettized(RwRaster *raster);
void _rwD3D9SetFVF(RwUInt32 fvf);
void _rwD3D9SetIndices(void *indexBuffer);
void _rwD3D9SetPixelShader(void *shader);
void _rwD3D9SetPixelShaderConstant(RwUInt32 registerAddress, const void *constantData, RwUInt32 constantCount);
void _rwD3D9SetStreams(const RxD3D9VertexStream *streams, RwBool useOffsets);
void _rwD3D9SetVertexDeclaration(void *vertexDeclaration);
void _rwD3D9SetVertexShader(void *shader);
void _rwD3D9SetVertexShaderConstant(RwUInt32 registerAddress, const void *constantData, RwUInt32 constantCount);
RwBool _rwDeviceRegisterPlugin(void);
RwFrame *_rwFrameCloneAndLinkClones(RwFrame *root);
void _rwFrameInit(RwFrame *frame);
rwFrameList *_rwFrameListDeinitialize(rwFrameList *frameList);
RwBool _rwFrameListFindFrame(const rwFrameList *frameList, const RwFrame *frame, RwInt32 *npIndex);
rwFrameList *_rwFrameListInitialize(rwFrameList *frameList, RwFrame *frame);
RwUInt32 _rwFrameListStreamGetSize(const rwFrameList *frameList);
rwFrameList *_rwFrameListStreamRead(RwStream *stream, rwFrameList *frameList);
const rwFrameList *_rwFrameListStreamWrite(const rwFrameList *frameList, RwStream *stream);
RwFrame *_rwFramePurgeClone(RwFrame *root);
RwBool _rwFrameSyncDirty(void);
void _rwFrameSyncHierarchyLTM(RwFrame *frame);
rwIm3DPool *_rwIm3DGetPool(void);
void _rwImageSwapPath(RwChar **path, RwInt32 *size);
void _rwObjectHasFrameReleaseFrame(void *object);
void _rwObjectHasFrameSetFrame(void *object, RwFrame *frame);
RwTextureChunkInfo *_rwTextureChunkInfoRead(RwStream *stream, RwTextureChunkInfo *textureChunkInfo, RwInt32 *bytesRead);
RwBool _rwTextureGetAutoMipMapState(void);
RwBool _rwTextureSetAutoMipMapState(RwBool enable);
RxPipelineNode *_rxEmbeddedPacketBetweenNodes(RxPipeline *pipeline, RxPipelineNode *nodeFrom, RwUInt32 whichOutput);
void _rxEmbeddedPacketBetweenPipelines(RxPipeline *fromPipeline, RxPipeline *toPipeline);
RwBool _rxHeapReset(RxHeap *heap);
void _rxPacketDestroy(RxPacket *packet);
RwBool _rxPipelineClose(void);
void _rxPipelineDestroy(RxPipeline *Pipeline);
RwBool _rxPipelineOpen(void);

#if defined(_D3D9_H_)
/* the D3D9 driver's device and its caches (the inline device calls above) */
extern LPDIRECT3DDEVICE9 _RwD3DDevice;
extern RwUInt32 _rwD3D9LastFVFUsed;
extern void *_rwD3D9LastVertexDeclarationUsed;
extern void *_rwD3D9LastVertexShaderUsed;
extern void *_rwD3D9LastPixelShaderUsed;
extern void *_rwD3D9LastIndexBufferUsed;
#endif
void _rwD3D9RenderStateFlushCache(void);
extern RwBool _rwD3D9CPUSupportsMMX;
extern RwBool _rwD3D9CPUSupportsSSE;
extern RwBool _rwD3D9CPUSupportsSSE2;
extern RwBool _rwD3D9CPUSupports3DNow;

#ifdef __cplusplus
}
#endif

#endif /* RWCORE_H */
