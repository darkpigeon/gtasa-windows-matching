#pragma once

#include "d3d9device.h"

/* What the D3D9 driver's rasters (the SDK's driver/d3d9/d3d9raster.c) share with the rest of the driver. Only what's
   been used so far is here, at the offsets the asm uses */

/* The numbers left in this file: the palette's 256 entries of 4 bytes (0x400) and the flags' 4-bit fields (#4452) */

/* The driver's plugin data in each RwRaster, at _RwD3D9RasterExtOffset */
typedef struct _rwD3D9RasterExt _rwD3D9RasterExt;

struct _rwD3D9RasterExt
{
    void *texture; /* the IDirect3DTexture9 */
    struct
    {
        RwUInt8 entries[0x400]; /* 256 palette entries of 4 bytes */
        RwUInt32 globalindex; /* as IDirect3DDevice9_SetCurrentTexturePalette takes it */
    } *palette;
    RwUInt8 alpha; /* the pixels aren't all opaque */
    RwUInt8 cube : 4; /* a cube texture, whose surface is the face below */
    RwUInt8 face : 4; /* D3DCUBEMAP_FACES */
    RwUInt8 autoMipmap : 4; /* D3D makes its mip levels (D3DUSAGE_AUTOGENMIPMAP), so they aren't made after a lock */
    RwUInt8 compressed : 4; /* a DXT format, which d3d9convrt can't convert to or from */
    RwUInt8 lockedMipLevel; /* the mip level _rwD3D9RasterLock locked (the palette is only copied for level 0) */
    LPDIRECT3DSURFACE9 lockedSurface; /* the surface _rwD3D9RasterLock locked */
    D3DLOCKED_RECT lockedRect; /* and where its pixels are */
    D3DFORMAT d3dFormat;
    LPDIRECT3DSWAPCHAIN9 swapChain; /* a camera raster attached to a window (RwD3D9CameraAttachWindow) */
    HWND window; /* that window */
};

#define RASTEREXTFROMRASTER(raster) ((_rwD3D9RasterExt *)(((RwUInt8 *)(raster)) + _RwD3D9RasterExtOffset))

/* Per D3DFORMAT, what the driver knows of it (_rwD3D9PixelFormatInfo, filled in at run time) */
typedef struct _rwD3D9FormatInfo _rwD3D9FormatInfo;

struct _rwD3D9FormatInfo
{
    RwUInt8 alpha;
    RwUInt8 depth; /* bits per pixel */
    union
    {
        RwUInt16 rasterFormat; /* its RwRasterFormat, which _rwD3D9RasterPluginAttach writes whole */
        struct
        {
            RwUInt8 pad02;
            RwUInt8 rwFormat; /* its RwRasterFormat >> 8, as RwRaster's cFormat keeps it */
        };
    };
};

/* Per RenderWare pixel format (rwRASTERFORMAT1555 >> 8 and the rest), its D3D format */
typedef struct _rwRasterConvData _rwRasterConvData;

struct _rwRasterConvData
{
    D3DFORMAT format;
    RwUInt8 depth;
    RwUInt8 alpha;
};

extern RwInt32 _RwD3D9RasterExtOffset;

extern _rwD3D9FormatInfo _rwD3D9PixelFormatInfo[];

extern const _rwRasterConvData _rwRasterConvTable[];

RwBool _rwD3D9CheckRasterFormat(void *rasterIn, RwInt32 flags);

RwBool _rwD3D9CheckValidTextureFormat(D3DFORMAT format);

/* Only RwD3D9RasterStreamReadDDS's draft calls it so far */
RwBool _rwD3D9CheckValidCubeTextureFormat(D3DFORMAT format);

/* functions (defined in d3d9raster.c, the game's copy in Game/RwStuff) that other files use, not in the SDK's headers */
void _rwD3D9ResourceEntryInstanceDataDestroy(RwResEntry *repEntry);
RwBool _rwD3D9TextureHasAlpha(const RwTexture *texture);
void _rwD3D9RasterClose(void);
RwBool _rwD3D9RasterDestroy(void *unused1, void *rasterIn, RwInt32 unused3);
RwBool _rwD3D9RasterCreate(void *unused1, void *rasterIn, RwInt32 flags);
RwBool _rwD3D9TextureSetRaster(void *textureIn, void *rasterIn, RwInt32 unused3);
RwBool _rwD3D9RasterLock(void *pixelsIn, void *rasterIn, RwInt32 accessMode);
RwBool _rwD3D9RasterUnlock(void *unused1, void *rasterIn, RwInt32 unused3);
RwBool _rwD3D9RasterLockPalette(void *paletteInOut, void *rasterIn, RwInt32 accessMode);
RwBool _rwD3D9RasterUnlockPalette(void *unused1, void *rasterIn, RwInt32 unused3);
RwBool _rwD3D9RasterClear(void *unused1, void *unused2, RwInt32 packedColor);
RwBool _rwD3D9RasterClearRect(void *unused1, void *rectIn, RwInt32 packedColor);
RwBool _rwD3D9RasterRender(void *rasterIn, void *rectIn, RwInt32 flags);
RwBool _rwD3D9RasterRenderScaled(void *rasterIn, void *rectIn, RwInt32 flags);
RwBool _rwD3D9RasterRenderFast(void *rasterIn, void *rectIn, RwInt32 flags);
RwBool _rwD3D9SetRasterContext(void *out, void *rasterIn, RwInt32 flags);
RwBool _rwD3D9RasterSubRaster(void *rasterIn, void *parentRasterIn, RwInt32 unused3);
RwBool _rwD3D9RasterGetMipLevels(void *out, void *rasterIn, RwInt32 unused3);
void _rwD3D9RasterOpen(void);
void _rxD3D9VideoMemoryRasterListRelease(void);
RwBool _rxD3D9VideoMemoryRasterListRestore(void);
RwBool _rwD3D9RasterPluginAttach(void);
RwBool _rwD3D9RasterIsCubeRaster(const RwRaster *raster);
RwBool _rwD3D9CheckAutoMipmapGenTextureFormat(D3DFORMAT format);
RwBool _rwD3D9CheckAutoMipmapGenCubeTextureFormat(D3DFORMAT format);
