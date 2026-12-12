#include "d3d9convrt.h"

#include <string.h>

/* RWERRORCORE: RenderWare's release RWERROR with the core's plugin ID, as PC's core sets it */
#include "../../src/plcore/baerr.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/d3d9/d3d9convrt.c#1 $";

/* The D3D9 driver's pixel, image and raster conversions (the SDK's driver/d3d9/d3d9convrt.obj in rwcore.lib, stamped 48
   build 9044, which has the game's bytes). Android's driver is OpenGL, so only RenderWare's names carry over: the names
   here are the SDK object's symbols, and the bodies come from the asm.

   The drafts aren't in #ifdef NONMATCHING: the matching build only keeps a static that something compiled refers to,
   so they stay compiled for the static D3D9SelectConvertFn and D3D9Image32GetFromD3D9Raster, which only they call, and
   the draft converters, which those refer to. What's compiled but not accepted isn't linked: the asm's copy is still the
   one that's used.

   The conversions' bare numbers are the pixel formats' own layouts, which each function's or case's name spells out
   (A1R5G5B5: alpha in bit 15, then 5 bits each of red, green and blue): a mask keeps a channel's top bits (0xf8 five,
   0xfc six, 0xf0 four, 0xe0 three, 0x1c green's three in 332, 0x80 alpha's one) and the shift moves them between the
   pixel's field and a byte; 0x8000 is 1555's alpha bit, a 2-bit alpha times 0x55 widens to 0, 0x55, 0xaa or 0xff, and
   0xff is full alpha, 24, 16 and 8 the bytes of a 32-bit pixel. `/ 255` scales by a colour's alpha; L16's converter
   uses D3D9LUMINANCE's weights with one division by 25500 (its 100 times 255), then scales to 16 bits. Image
   and raster depths (4, 8, 16, 24, 32, and 64 and 128 bits a pixel) and the adapter's colour depth are counts, not
   codes (#4452) */

/* A palettised image's or raster's palette entries: 16 at a depth of 4, 256 at a depth of 8 */
#define D3D9PAL4ENTRIES 16 /* real name unknown */
#define D3D9PAL8ENTRIES 256 /* real name unknown */

/* The luminance of a colour, as the driver weighs it */
#define D3D9LUMINANCE(rgba) (((rgba)->red * 30 + (rgba)->green * 59 + (rgba)->blue * 11) / 100)

typedef void (*D3D9ConvToRGBAFn)(RwRGBA *rgbOut, RwUInt32 pixIn);
typedef RwUInt32 (*D3D9ConvFromRGBAFn)(const RwRGBA *rgbIn);

static void D3D9Image32GetFromRaster(RwImage *image, RwRaster *raster);
static void D3D9Image32GetFromD3D9Raster(RwImage *image, RwRaster *raster);
static RwUInt32 D3D9ConvR8G8B8A8ToR5G5B5(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToR5G6B5(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA1R5G5B5(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA4R4G4B4(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA8R3G3B2(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToR4G4B4(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToL6V5U5(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToX8R8G8B8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToX8B8G8R8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA8R8G8B8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA8B8G8R8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToV8U8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToL8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToA8L8(const RwRGBA *rgbIn);
static RwUInt32 D3D9ConvR8G8B8A8ToL16(const RwRGBA *rgbIn);
static void D3D9RasterPalletizedSetFromImage(RwRaster *raster, RwImage *image);
static void D3D9Raster16LinearSetFromImage(RwRaster *raster, RwImage *image);
static void D3D9Raster24_32LinearSetFromImage(RwRaster *raster, RwImage *image);
static D3D9ConvFromRGBAFn D3D9SelectConvertFn(D3DFORMAT format);

RwInt32
_rwD3D9FindMSB(RwInt32 num)
{
    RwInt32 pos = -1;

    while (num)
    {
        pos++;
        num >>= 1;
    }

    return pos;
}

void
_rwD3D9CheckRasterSize(RwInt32 *width, RwInt32 *height, RwUInt32 rasterFlags)
{
    if (*width > (RwInt32)_RwD3D9DeviceCaps.MaxTextureWidth)
    {
        *width = _RwD3D9DeviceCaps.MaxTextureWidth;
    }

    if (*height > (RwInt32)_RwD3D9DeviceCaps.MaxTextureHeight)
    {
        *height = _RwD3D9DeviceCaps.MaxTextureHeight;
    }

    if ((rasterFlags & rwRASTERTYPEMASK) && (rasterFlags & rwRASTERFORMATMIPMAP))
    {
        if (_RwD3D9DeviceCaps.TextureCaps & D3DPTEXTURECAPS_POW2)
        {
            *width = 1 << _rwD3D9FindMSB(*width);
            *height = 1 << _rwD3D9FindMSB(*height);
        }
    }
    else if ((_RwD3D9DeviceCaps.TextureCaps & D3DPTEXTURECAPS_POW2) &&
             !(_RwD3D9DeviceCaps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL))
    {
        *width = 1 << _rwD3D9FindMSB(*width);
        *height = 1 << _rwD3D9FindMSB(*height);
    }

    if (_RwD3D9DeviceCaps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
    {
        if (*width < *height)
        {
            *height = *width;
        }
        else
        {
            *width = *height;
        }
    }
}

/* The pixel is worked out in a signed local and stored once after the switch, which VC6 copies into each case: that
   keeps every case's value in edx (LUM8's product ends there), groups 4444's signed ORs as alpha with red and green
   with blue (the fourth register is why esi is saved on entry), and takes the default format's result straight into
   the local. 555 comes ahead of 1555: of the two tails VC6 merges, it keeps the second's and the first jumps into it */
RwBool
_rwD3D9RGBToPixel(void *pixelOut, void *colIn, RwInt32 format)
{
    RwRGBA *col = (RwRGBA *)colIn;
    RwInt32 pixel;

    switch (format & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMATDEFAULT:
        if (!_rwD3D9RGBToPixel(&pixel, colIn, rwRASTERFORMAT8888))
        {
            return FALSE;
        }

        break;

    case rwRASTERFORMAT555:
        pixel = (((col->red & 0xf8) << 7) | ((col->green & 0xf8) << 2) | (col->blue >> 3));
        break;

    case rwRASTERFORMAT1555:
        pixel = (((col->alpha & 0x80) << 8) | ((col->red & 0xf8) << 7) | ((col->green & 0xf8) << 2) |
                 (col->blue >> 3));
        break;

    case rwRASTERFORMAT565:
        pixel = (((col->red & 0xf8) << 8) | ((col->green & 0xfc) << 3) | (col->blue >> 3));
        break;

    case rwRASTERFORMAT4444:
        pixel = (((col->alpha & 0xf0) << 8) | ((col->red & 0xf0) << 4) | (col->green & 0xf0) | (col->blue >> 4));
        break;

    case rwRASTERFORMATLUM8:
        pixel = (RwUInt32)D3D9LUMINANCE(col) * col->alpha / 255;
        break;

    /* These two are RWRGBALONG's shifts written out: the macro's (RwUInt32) casts are two more front-end numbers ahead
       of _rwD3D9RasterSetFromImage (8001e0), whose VC6 room is -31..+1 (one cast keeps, two break it; crU's cwprobe on
       main 85dc4753c after #3777) */
    case rwRASTERFORMAT8888:
        pixel = ((col->alpha << 24) | (col->red << 16) | (col->green << 8) | col->blue);
        break;

    case rwRASTERFORMAT888:
        pixel = ((0xff << 24) | (col->red << 16) | (col->green << 8) | col->blue);
        break;

    default:
        RWERRORCORE((E_RW_INVRASTERFORMAT));
        return FALSE;
    }

    *((RwInt32 *)pixelOut) = pixel;

    return TRUE;
}

/* 555's alpha is set last, as 888's: with it first, VC6 merges 1555's tail into 555's, which the original keeps apart */
RwBool
_rwD3D9PixelToRGB(void *rgbOut, void *pixelIn, RwInt32 format)
{
    RwRGBA *rgb = (RwRGBA *)rgbOut;
    RwUInt32 pixel;

    if (format & rwRASTERFORMATPAL8)
    {
        *(RwUInt32 *)rgbOut = *(RwUInt32 *)pixelIn;

        return TRUE;
    }

    switch (format & rwRASTERFORMATPIXELFORMATMASK)
    {
    case rwRASTERFORMAT1555:
        pixel = *(RwUInt32 *)pixelIn;
        if (pixel & 0x8000)
        {
            rgb->alpha = 0xff;
        }
        else
        {
            rgb->alpha = 0;
        }
        rgb->red = (RwUInt8)((pixel >> 7) & 0xf8);
        rgb->green = (RwUInt8)((pixel >> 2) & 0xf8);
        rgb->blue = (RwUInt8)(pixel << 3);
        break;

    case rwRASTERFORMAT555:
        pixel = *(RwUInt32 *)pixelIn;
        rgb->red = (RwUInt8)((pixel >> 7) & 0xf8);
        rgb->green = (RwUInt8)((pixel >> 2) & 0xf8);
        rgb->blue = (RwUInt8)(pixel << 3);
        rgb->alpha = 0xff;
        break;

    case rwRASTERFORMAT565:
        pixel = *(RwUInt32 *)pixelIn;
        rgb->alpha = 0xff;
        rgb->red = (RwUInt8)((pixel >> 8) & 0xf8);
        rgb->green = (RwUInt8)((pixel >> 3) & 0xfc);
        rgb->blue = (RwUInt8)(pixel << 3);
        break;

    case rwRASTERFORMAT4444:
        pixel = *(RwUInt32 *)pixelIn;
        if ((pixel & 0xf000) == 0xf000)
        {
            rgb->alpha = 0xff;
        }
        else
        {
            rgb->alpha = (RwUInt8)((pixel >> 8) & 0xf0);
        }
        rgb->red = (RwUInt8)((pixel >> 4) & 0xf0);
        rgb->green = (RwUInt8)(pixel & 0xf0);
        rgb->blue = (RwUInt8)(pixel << 4);
        break;

    case rwRASTERFORMATLUM8:
        pixel = *(RwUInt32 *)pixelIn;
        rgb->alpha = 0xff;
        rgb->red = (RwUInt8)pixel;
        rgb->green = (RwUInt8)pixel;
        rgb->blue = (RwUInt8)pixel;
        break;

    case rwRASTERFORMAT8888:
        pixel = *(RwUInt32 *)pixelIn;
        rgb->red = (RwUInt8)(pixel >> 16);
        rgb->green = (RwUInt8)(pixel >> 8);
        rgb->blue = (RwUInt8)pixel;
        rgb->alpha = (RwUInt8)(pixel >> 24);
        break;

    case rwRASTERFORMAT888:
        pixel = *(RwUInt32 *)pixelIn;
        rgb->red = (RwUInt8)(pixel >> 16);
        rgb->green = (RwUInt8)(pixel >> 8);
        rgb->blue = (RwUInt8)pixel;
        rgb->alpha = 0xff;
        break;

    default:
        RWERRORCORE((E_RW_INVRASTERFORMAT));
        return FALSE;
    }

    return TRUE;
}

/* The original tests the lock flags against TRUE (VC6 keeps it in edi, with the result), and the image depths in an
   if chain, 32 first */
RwBool
_rwD3D9ImageGetFromRaster(void *imageIn, void *rasterIn, RwInt32 flags)
{
    RwImage *image = (RwImage *)imageIn;
    RwRaster *raster = (RwRaster *)rasterIn;
    RwBool unlockPixels = FALSE;
    RwBool unlockPalette = FALSE;

    if (RASTEREXTFROMRASTER(raster)->compressed)
    {
        RWERRORCORE((E_RW_DEVICEERROR, "Conversion from compressed rasters is not supported."));
        return FALSE;
    }

    if (!(raster->privateFlags & rwRASTERPIXELLOCKEDREAD))
    {
        RwRasterLock(raster, 0, rwRASTERLOCKREAD);
        unlockPixels = TRUE;
    }

    if ((raster->cFormat & ((rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8) >> 8)) &&
        !(raster->privateFlags & rwRASTERPALETTELOCKEDREAD))
    {
        RwRasterLockPalette(raster, rwRASTERLOCKREAD);
        unlockPalette = TRUE;
    }

    if (image->depth == 32)
    {
        D3D9Image32GetFromRaster(image, raster);
    }
    else if (image->depth == 8)
    {
        if (raster->depth == 8 && (raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8)))
        {
            if (image->stride == raster->stride && raster->width == raster->stride)
            {
                memcpy(image->cpPixels, raster->cpPixels, raster->height * raster->width);
            }
            else
            {
                RwInt32 y;

                for (y = 0; y < raster->height; y++)
                {
                    memcpy(image->cpPixels + image->stride * y, raster->cpPixels + raster->stride * y, raster->width);
                }
            }

            if (raster->palette)
            {
                memcpy(image->palette, raster->palette, D3D9PAL8ENTRIES * sizeof(RwRGBA));
            }
            else
            {
                RwInt32 i;

                for (i = 0; i < D3D9PAL8ENTRIES; i++)
                {
                    image->palette[i].red = (RwUInt8)i;
                    image->palette[i].green = (RwUInt8)i;
                    image->palette[i].blue = (RwUInt8)i;
                    image->palette[i].alpha = 0xff;
                }
            }
        }
        else
        {
            RWERRORCORE((E_RW_DEVICEERROR, "Conversion from non palettised rasters to 8bit images is not supported"));
        }
    }
    else
    {
        RWERRORCORE((E_RW_DEVICEERROR, "Conversion from rasters to 4bit images is not supported"));
    }

    if (unlockPalette == TRUE)
    {
        RwRasterUnlockPalette(raster);
    }

    if (unlockPixels == TRUE)
    {
        RwRasterUnlock(raster);
    }

    return TRUE;
}

/* The original has one call of D3D9Image32GetFromD3D9Raster, which the default format and the 32-bit formats' default
   both go to: VC6 merges the two when their arguments come out in the same registers. (rw24, VC6) the 24- and 32-bit
   formats are an if chain (the original compares 16h, 15h, 23h in turn), 1555's alpha an if/else (test ch, ch; jns),
   the 16-bit loops step srcPixel after the stores and the luminance loop both pointers at the end. (rw4, 2026-11-13)
   The chain reads the format through a raster extension local at each test: the original adds the extension's offset
   first (add eax, edx; mov eax, [eax+18h]), which VC6 only does for a pointer used more than once, and the three
   reads become one; the scratch registers are then one turn on, the last arm's image is in eax and the two calls
   merge. The palette loop steps its source after the store (a step inside the subscript swaps the two pointers). */
static void
D3D9Image32GetFromRaster(RwImage *image, RwRaster *raster)
{
    RwInt32 x, y;

    if ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMATDEFAULT)
    {
        D3D9Image32GetFromD3D9Raster(image, raster);
        return;
    }

    switch (raster->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *palette = (RwRGBA *)raster->palette;

        if (palette)
        {
            for (y = 0; y < raster->height; y++)
            {
                RwUInt8 *srcPixel = raster->cpPixels + raster->stride * y;
                RwUInt32 *dstPixel = (RwUInt32 *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    *dstPixel = ((RwUInt32 *)palette)[*srcPixel];
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
        }
        else
        {
            for (y = 0; y < raster->height; y++)
            {
                RwUInt8 *srcPixel = raster->cpPixels + raster->stride * y;
                RwUInt32 *dstPixel = (RwUInt32 *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    RwUInt32 lum = *srcPixel;

                    *dstPixel = (0xff << 24) | (lum << 16) | (lum << 8) | lum;
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
        }
        break;
    }

    case 16:
        switch (RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK)
        {
        case rwRASTERFORMAT1555:
            for (y = 0; y < raster->height; y++)
            {
                RwUInt16 *srcPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);
                RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    RwUInt16 pixel = *srcPixel;

                    dstPixel->red = (RwUInt8)((pixel >> 7) & 0xf8);
                    dstPixel->green = (RwUInt8)((pixel >> 2) & 0xf8);
                    dstPixel->blue = (RwUInt8)(pixel << 3);
                    if (pixel & 0x8000)
                    {
                        dstPixel->alpha = 0xff;
                    }
                    else
                    {
                        dstPixel->alpha = 0;
                    }
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
            break;

        case rwRASTERFORMAT565:
            for (y = 0; y < raster->height; y++)
            {
                RwUInt16 *srcPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);
                RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    RwUInt16 pixel = *srcPixel;

                    dstPixel->red = (RwUInt8)((pixel >> 8) & 0xf8);
                    dstPixel->green = (RwUInt8)((pixel >> 3) & 0xfc);
                    dstPixel->blue = (RwUInt8)(pixel << 3);
                    dstPixel->alpha = 0xff;
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
            break;

        case rwRASTERFORMAT4444:
            for (y = 0; y < raster->height; y++)
            {
                RwUInt16 *srcPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);
                RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    RwUInt16 pixel = *srcPixel;

                    dstPixel->red = (RwUInt8)((pixel >> 4) & 0xf0);
                    dstPixel->green = (RwUInt8)(pixel & 0xf0);
                    dstPixel->blue = (RwUInt8)(pixel << 4);
                    if ((pixel & 0xf000) == 0xf000)
                    {
                        dstPixel->alpha = 0xff;
                    }
                    else
                    {
                        dstPixel->alpha = (RwUInt8)((pixel >> 8) & 0xf0);
                    }
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
            break;

        case rwRASTERFORMAT555:
            for (y = 0; y < raster->height; y++)
            {
                RwUInt16 *srcPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);
                RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                x = raster->width;
                do
                {
                    RwUInt16 pixel = *srcPixel;

                    dstPixel->red = (RwUInt8)((pixel >> 7) & 0xf8);
                    dstPixel->green = (RwUInt8)((pixel >> 2) & 0xf8);
                    dstPixel->blue = (RwUInt8)(pixel << 3);
                    dstPixel->alpha = 0xff;
                    srcPixel++;
                    dstPixel++;
                } while (--x);
            }
            break;
        }
        break;

    case 24:
    case 32:
    {
        const _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster->parent);

        if (rasExt->d3dFormat == D3DFMT_X8R8G8B8)
        {
                for (y = 0; y < raster->height; y++)
                {
                    RwUInt32 *srcPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);
                    RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                    x = raster->width;
                    do
                    {
                        RwUInt32 pixel = *srcPixel++;

                        dstPixel->red = (RwUInt8)(pixel >> 16);
                        dstPixel->green = (RwUInt8)(pixel >> 8);
                        dstPixel->blue = (RwUInt8)pixel;
                        dstPixel->alpha = 0xff;
                        dstPixel++;
                    } while (--x);
                }
        }
        else if (rasExt->d3dFormat == D3DFMT_A8R8G8B8)
        {
                for (y = 0; y < raster->height; y++)
                {
                    RwUInt32 *srcPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);
                    RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                    x = raster->width;
                    do
                    {
                        RwUInt32 pixel = *srcPixel++;

                        dstPixel->red = (RwUInt8)(pixel >> 16);
                        dstPixel->green = (RwUInt8)(pixel >> 8);
                        dstPixel->blue = (RwUInt8)pixel;
                        dstPixel->alpha = (RwUInt8)(pixel >> 24);
                        dstPixel++;
                    } while (--x);
                }
        }
        else if (rasExt->d3dFormat == D3DFMT_A2R10G10B10)
        {
                for (y = 0; y < raster->height; y++)
                {
                    RwUInt32 *srcPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);
                    RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

                    x = raster->width;
                    do
                    {
                        RwUInt32 pixel = *srcPixel++;

                        dstPixel->red = (RwUInt8)(pixel >> 22);
                        dstPixel->green = (RwUInt8)(pixel >> 12);
                        dstPixel->blue = (RwUInt8)(pixel >> 2);
                        dstPixel->alpha = (RwUInt8)((pixel >> 30) * 0x55);
                        dstPixel++;
                    } while (--x);
                }
        }
        else
        {
            D3D9Image32GetFromD3D9Raster(image, raster);
        }
    }
        break;

    default:
        RWERRORCORE((E_RW_INVRASTERDEPTH));
        break;
    }
}

/* From a pixel of each format to RwRGBA */

static void
D3D9ConvR5G5B5ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)((pixIn >> 7) & 0xf8);
    rgbOut->green = (RwUInt8)((pixIn >> 2) & 0xf8);
    rgbOut->blue = (RwUInt8)(pixIn << 3);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvR5G6B5ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)((pixIn >> 8) & 0xf8);
    rgbOut->green = (RwUInt8)((pixIn >> 3) & 0xfc);
    rgbOut->blue = (RwUInt8)(pixIn << 3);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvL6V5U5ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn << 3);
    rgbOut->green = (RwUInt8)((pixIn >> 2) & 0xf8);
    rgbOut->blue = (RwUInt8)((pixIn >> 8) & 0xfc);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvA1R5G5B5ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    if (pixIn & 0x8000)
    {
        rgbOut->alpha = 0xff;
    }
    else
    {
        rgbOut->alpha = 0;
    }
    rgbOut->red = (RwUInt8)((pixIn >> 7) & 0xf8);
    rgbOut->green = (RwUInt8)((pixIn >> 2) & 0xf8);
    rgbOut->blue = (RwUInt8)(pixIn << 3);
}

static void
D3D9ConvA4R4G4B4ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    if ((pixIn & 0xf000) == 0xf000)
    {
        rgbOut->alpha = 0xff;
    }
    else
    {
        rgbOut->alpha = (RwUInt8)((pixIn >> 8) & 0xf0);
    }
    rgbOut->red = (RwUInt8)((pixIn >> 4) & 0xf0);
    rgbOut->green = (RwUInt8)(pixIn & 0xf0);
    rgbOut->blue = (RwUInt8)(pixIn << 4);
}

static void
D3D9ConvA8R3G3B2ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn & 0xe0);
    rgbOut->green = (RwUInt8)((pixIn & 0x1c) << 3);
    rgbOut->blue = (RwUInt8)(pixIn << 6);
    rgbOut->alpha = (RwUInt8)(pixIn >> 8);
}

static void
D3D9ConvR3G3B2ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn & 0xe0);
    rgbOut->green = (RwUInt8)((pixIn & 0x1c) << 3);
    rgbOut->blue = (RwUInt8)(pixIn << 6);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvX4R4G4B4ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)((pixIn >> 4) & 0xf0);
    rgbOut->green = (RwUInt8)(pixIn & 0xf0);
    rgbOut->blue = (RwUInt8)(pixIn << 4);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvX8R8G8B8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn >> 16);
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = (RwUInt8)pixIn;
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvX8B8G8R8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)pixIn;
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = (RwUInt8)(pixIn >> 16);
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvV8U8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)pixIn;
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = 0;
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvA8R8G8B8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn >> 16);
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = (RwUInt8)pixIn;
    rgbOut->alpha = (RwUInt8)(pixIn >> 24);
}

static void
D3D9ConvA8B8G8R8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)pixIn;
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = (RwUInt8)(pixIn >> 16);
    rgbOut->alpha = (RwUInt8)(pixIn >> 24);
}

static void
D3D9ConvL8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)pixIn;
    rgbOut->green = (RwUInt8)pixIn;
    rgbOut->blue = (RwUInt8)pixIn;
    rgbOut->alpha = 0xff;
}

static void
D3D9ConvA8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = 0xff;
    rgbOut->green = 0xff;
    rgbOut->blue = 0xff;
    rgbOut->alpha = (RwUInt8)pixIn;
}

static void
D3D9ConvA4L4ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn << 4);
    rgbOut->green = (RwUInt8)(pixIn << 4);
    rgbOut->blue = (RwUInt8)(pixIn << 4);
    if (pixIn >= 0xf0)
    {
        rgbOut->alpha = 0xff;
    }
    else
    {
        rgbOut->alpha = (RwUInt8)(pixIn & 0xf0);
    }
}

static void
D3D9ConvA8L8ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)pixIn;
    rgbOut->green = (RwUInt8)pixIn;
    rgbOut->blue = (RwUInt8)pixIn;
    rgbOut->alpha = (RwUInt8)(pixIn >> 8);
}

static void
D3D9ConvL16ToR8G8B8A8(RwRGBA *rgbOut, RwUInt32 pixIn)
{
    rgbOut->red = (RwUInt8)(pixIn >> 8);
    rgbOut->green = (RwUInt8)(pixIn >> 8);
    rgbOut->blue = (RwUInt8)(pixIn >> 8);
    rgbOut->alpha = 0xff;
}

static void
D3D9Image32GetFromD3D9Raster(RwImage *image, RwRaster *raster)
{
    D3D9ConvToRGBAFn convFn = NULL;
    RwInt32 x, y;

    switch (RASTEREXTFROMRASTER(raster->parent)->d3dFormat)
    {
    case D3DFMT_X1R5G5B5:
        convFn = D3D9ConvR5G5B5ToR8G8B8A8;
        break;
    case D3DFMT_R5G6B5:
        convFn = D3D9ConvR5G6B5ToR8G8B8A8;
        break;
    case D3DFMT_A1R5G5B5:
        convFn = D3D9ConvA1R5G5B5ToR8G8B8A8;
        break;
    case D3DFMT_A4R4G4B4:
        convFn = D3D9ConvA4R4G4B4ToR8G8B8A8;
        break;
    case D3DFMT_L8:
        convFn = D3D9ConvL8ToR8G8B8A8;
        break;
    case D3DFMT_A8:
        convFn = D3D9ConvA8ToR8G8B8A8;
        break;
    case D3DFMT_X8R8G8B8:
        convFn = D3D9ConvX8R8G8B8ToR8G8B8A8;
        break;

    case D3DFMT_A8R8G8B8:
        convFn = D3D9ConvA8R8G8B8ToR8G8B8A8;
        break;
    case D3DFMT_A8R3G3B2:
        convFn = D3D9ConvA8R3G3B2ToR8G8B8A8;
        break;
    case D3DFMT_R3G3B2:
        convFn = D3D9ConvR3G3B2ToR8G8B8A8;
        break;
    case D3DFMT_X4R4G4B4:
        convFn = D3D9ConvX4R4G4B4ToR8G8B8A8;
        break;
    case D3DFMT_A4L4:
        convFn = D3D9ConvA4L4ToR8G8B8A8;
        break;
    case D3DFMT_A8L8:
        convFn = D3D9ConvA8L8ToR8G8B8A8;
        break;
    case D3DFMT_L16:
        convFn = D3D9ConvL16ToR8G8B8A8;
        break;    case D3DFMT_V8U8:
    case D3DFMT_CxV8U8:
        convFn = D3D9ConvV8U8ToR8G8B8A8;
        break;
    case D3DFMT_L6V5U5:
        convFn = D3D9ConvL6V5U5ToR8G8B8A8;
        break;
    case D3DFMT_A8B8G8R8:
    case D3DFMT_Q8W8V8U8:
        convFn = D3D9ConvA8B8G8R8ToR8G8B8A8;
        break;
    case D3DFMT_X8B8G8R8:
    case D3DFMT_X8L8V8U8:
        convFn = D3D9ConvX8B8G8R8ToR8G8B8A8;
        break;

    }

    switch (raster->depth)
    {
    case 4:
    case 8:
        for (y = 0; y < raster->height; y++)
        {
            RwUInt8 *srcPixel = raster->cpPixels + raster->stride * y;
            RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

            x = raster->width;
            do
            {
                convFn(dstPixel, *srcPixel);
                srcPixel++;
                dstPixel++;
            } while (--x);
        }
        break;

    case 16:
        for (y = 0; y < raster->height; y++)
        {
            RwUInt16 *srcPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);
            RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

            x = raster->width;
            do
            {
                convFn(dstPixel, *srcPixel);
                srcPixel++;
                dstPixel++;
            } while (--x);
        }
        break;

    case 32:
        for (y = 0; y < raster->height; y++)
        {
            RwUInt32 *srcPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);
            RwRGBA *dstPixel = (RwRGBA *)(image->cpPixels + image->stride * y);

            x = raster->width;
            do
            {
                convFn(dstPixel, *srcPixel);
                srcPixel++;
                dstPixel++;
            } while (--x);
        }
        break;

    default:
        RWERRORCORE((E_RW_INVRASTERDEPTH));
        break;
    }
}

/* (rwsdk3, 2026-11-13) Against rwcore.lib's object (= the exe): 109 lines off, 50 with registers masked, 176 against
   198 instructions. The true-colour arm is the SDK object's but for registers (image in ebx and the depth in ebp
   there, y in the image argument's slot). The palette arm is where the length goes: the SDK object reads width,
   palette and height into a 12-byte frame (they stay variables) and pixels into edi, walks the row with its own
   pointer in eax, reloads the image from its argument slot for the stride, returns 0x4600 straight from the 16-entry
   search and keeps two returns at the end (cmp ebp, 4; jne). Here VC6 propagates image->height into the loop test and
   keeps no frame. Unchanged: every block local hoisted to the function's top, height also set in the true-colour arm
   (as a loop bound or not); width/height initialised at their declarations is worse (119) */
/* (rw27, VC6) alphaBits is unsigned: the original tests it with `cmp ebp, 8; jae`. The registers are unchanged (image
   in ebp here, ebx in the original, the depth in ebp there); the last return as `if (depth == 4)` changes nothing */
/* Draft, 84 instructions off under VC6 (from 135; rw3b): the true-colour images' arm written first (`depth != 4 &&
   depth != 8`) gives the original's layout, with the palette arm at the end, and the true-colour arm's code; the
   palette arm's last return as an if gives its two returns. Left: the original keeps the image in ebx and the depth in
   ebp (alphaBits in the true-colour arm), and in the palette arm width, palette and height in a 12-byte frame and the
   pixel pointer in eax, where VC6 keeps the image in ebp, the depth in its argument's slot and indexes the row; the
   original also returns 0x4600 straight from the 16-entry search. A switch on depth (either order), a local for the
   pixel's index and the pointer's step in the for statement don't change it. Older notes (cl 13): with the palette
   search setting a flag (i isn't used after the loops), cl no longer unrolls the 16-entry loop by 8 */
/* (solo93, 2026-11-15) The palette images' arm as an inlined helper (a placeholder name: the SDK object has no symbol
   for it), with the true-colour arm assigning width before pixels and the last return as `depth == 4`: 77 lines off to 1,
   198 instructions as the original, its frame and both arms' registers. The helper's width, palette and height stay
   variables in the 12-byte frame, as the original's do, where written in the function VC6 propagated image->height
   into the loop test and kept no frame. Left: at the pixel row loop's exit the original reloads height (edx) before
   the image (ebx), VC6 the image first; the assignments' order (all 24), the parameters' order, the true-colour arm
   as a helper too, while loops, the found return as an if and the declarations initialised don't change it */
/* (solo98, 2026-11-15) The two reloads are a scheduler region of their own at equal priority, issued as inserted
   (image first). Unchanged: 1 to 67 unused declarations in the function, in the helper (bare or initialised) or at
   file scope (the count that moves the same swap in _rwD3D9RasterSetFromImage), the helper's image const or passed as a
   void *, depth read inside the helper, the outer function's unused height dropped */
/* (rwtag, 2026-11-15) MATCHES (0 against rwcore.lib's d3d9convrt.obj) with `(void)height;` at the top and height
   passed into the helper (then FAKEMATCH #2667): height's first reference now comes before the true-colour arm's
   locals,
   so its range number is below the image's and its reload comes first. (rwnat, 2026-11-15) Tag removed: the
   true-colour arm reading height first into the outer variable (its loop bound) gives the same numbering with code
   only, 0 against the SDK object. (tagaudit, 2026-11-16) Tagged again: that order is chosen for the numbering too,
   and nothing but the bytes backs it (docs/decompiling.md#workarounds). */
/* (vc6sched, 2026-11-15) The same mechanism as RpClumpClone's: the two reloads' order is the split pass's, ascending by
   range number (image's range is created before height's: image is the first tracked symbol and takes the top of the
   freed-constant list, height the 11th, a fresh number), so image always loads first here. Height first needs height's
   range number below image's, which only a different set of freed constants or tracked symbols ahead of height gives. */
/* (rwext, 2026-11-15) No declaration order reaches this pair. Every constant the function frees is an integer literal
   (9728, 17920, 17664, -8192, 1024, 512, 1280, 21, 22 and 26; their bucket is the value mod 64), none is a symbol, so
   file-scope declarations can't reorder them. The range log has image (C2 symbol 1) take the last one freed, range 10,
   and height (symbol 14, the eleventh tracked) the fresh 19 after the ten freed numbers. Height loads first only with
   a range below 10, i.e. as the third or fourth tracked symbol (8 or 9). The helper's locals reordered (height first,
   the pointers first, i and the flag first, x and y first) leave the same 2. */
/* _rwD3D9ImageFindFormat's palettised images. The bytes show a function: its width, palette and height stay
   variables in the 12-byte frame, as an inlined function's locals and parameters do (solo93, above), where written in
   the caller VC6 propagates image->height into the loop test and keeps no frame. Real name unknown: an inlined
   function leaves no symbol in the SDK object, and libGTASA's driver is OpenGL, with no CU for this file (was
   sub_7ffff0_inline, then `static __inline`, FAKEMATCH #2547). A plain static is enough: referred to once, it's always
   offered to VC6's inliner, whatever its size, and its caller's budget expands it (vch, 2026-11-25) */
static RwInt32
D3D9ImageFindPaletteFormat(RwImage *image, RwInt32 depth, RwInt32 height)
{
    RwInt32 width, x, y;
    RwRGBA *palette;
    RwUInt8 *pixels;
    RwBool paletteHasAlpha = FALSE;
    RwInt32 i;

    width = image->width;
    palette = image->palette;
    pixels = image->cpPixels;

    if (depth == 4)
    {
        for (i = 0; i < D3D9PAL4ENTRIES; i++)
        {
            if (palette[i].alpha != 0xff)
            {
                paletteHasAlpha = TRUE;
                break;
            }
        }
    }
    else
    {
        for (i = 0; i < D3D9PAL8ENTRIES; i++)
        {
            if (palette[i].alpha != 0xff)
            {
                paletteHasAlpha = TRUE;
                break;
            }
        }
    }

    if (paletteHasAlpha)
    {
        for (y = 0; y < height; y++)
        {
            RwUInt8 *pixel = pixels;

            for (x = 0; x < width; x++)
            {
                if (palette[*pixel].alpha != 0xff)
                {
                    return (depth == 4) ? (rwRASTERFORMATPAL4 | rwRASTERFORMAT8888)
                                        : (rwRASTERFORMATPAL8 | rwRASTERFORMAT8888);
                }
                pixel++;
            }
            pixels += image->stride;
        }
    }

    if (depth == 4)
    {
        return rwRASTERFORMATPAL4 | rwRASTERFORMAT888;
    }

    return rwRASTERFORMATPAL8 | rwRASTERFORMAT888;
}

RwBool
_rwD3D9ImageFindRasterFormat(void *rasterIn, void *imageIn, RwInt32 flags)
{
    RwRaster *raster = (RwRaster *)rasterIn;
    RwImage *image = (RwImage *)imageIn;
    RwInt32 type;

    raster->width = image->width;
    raster->height = image->height;
    type = flags & rwRASTERTYPEMASK;
    raster->depth = 0;

    switch (type)
    {
    case rwRASTERTYPENORMAL:
        _rwD3D9CheckRasterSize(&raster->width, &raster->height, flags);
        return _rwD3D9CheckRasterFormat(raster, (flags & ~(rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP)) |
                                                    _rwD3D9ImageFindFormat(image));

    case rwRASTERTYPETEXTURE:
    case rwRASTERTYPECAMERATEXTURE:
        _rwD3D9CheckRasterSize(&raster->width, &raster->height, flags);
        type |= _rwD3D9ImageFindFormat(image) | (flags & (rwRASTERFORMATMIPMAP | rwRASTERFORMATAUTOMIPMAP));
        return _rwD3D9CheckRasterFormat(raster, type);

    case rwRASTERTYPEZBUFFER:
    case rwRASTERTYPECAMERA:
        return _rwD3D9CheckRasterFormat(raster, flags);

    default:
        RWERRORCORE((E_RW_INVRASTERFORMAT));
        return FALSE;
    }
}

/* Placeholder name: the SDK's object has no symbol for it, as it's inlined into its one caller, _rwD3D9RasterSetFromImage,
   where the 24- and 32-bit one isn't */
static void
D3D9Raster16LinearSetFromImage(RwRaster *raster, RwImage *image)
{
    _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster);
    RwUInt16 palette[D3D9PAL8ENTRIES];
    RwInt32 x, y;

    if (image->depth == 4 || image->depth == 8)
    {
        D3D9ConvFromRGBAFn convFn = D3D9SelectConvertFn(rasExt->d3dFormat);
        RwInt32 i;

        if (image->depth == 4)
        {
            for (i = 0; i < D3D9PAL4ENTRIES; i++)
            {
                palette[i] = (RwUInt16)convFn(&image->palette[i]);
            }
        }
        else
        {
            for (i = 0; i < D3D9PAL8ENTRIES; i++)
            {
                palette[i] = (RwUInt16)convFn(&image->palette[i]);
            }
        }

        for (y = 0; y < raster->height; y++)
        {
            RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
            RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

            for (x = 0; x < raster->width; x++)
            {
                *dstPixel = palette[*srcPixel];
                srcPixel++;
                dstPixel++;
            }
        }
    }
    else if (image->depth == 32)
    {
        switch (rasExt->d3dFormat)
        {
        case D3DFMT_X1R5G5B5:
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

                for (x = 0; x < raster->width; x++)
                {
                    *dstPixel = (RwUInt16)(((srcPixel->red & 0xf8) << 7) | ((srcPixel->green & 0xf8) << 2) |
                                           (srcPixel->blue >> 3));
                    srcPixel++;
                    dstPixel++;
                }
            }
            break;

        case D3DFMT_R5G6B5:
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

                for (x = 0; x < raster->width; x++)
                {
                    *dstPixel = (RwUInt16)(((srcPixel->red & 0xf8) << 8) | ((srcPixel->green & 0xfc) << 3) |
                                           (srcPixel->blue >> 3));
                    srcPixel++;
                    dstPixel++;
                }
            }
            break;

        case D3DFMT_A1R5G5B5:
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

                for (x = 0; x < raster->width; x++)
                {
                    *dstPixel = (RwUInt16)(((srcPixel->alpha & 0x80) << 8) | ((srcPixel->red & 0xf8) << 7) |
                                           ((srcPixel->green & 0xf8) << 2) | (srcPixel->blue >> 3));
                    srcPixel++;
                    dstPixel++;
                }
            }
            break;

        case D3DFMT_A4R4G4B4:
            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

                for (x = 0; x < raster->width; x++)
                {
                    *dstPixel = (RwUInt16)((((RwUInt32)srcPixel->alpha & 0xf0) << 8) |
                                           (((RwUInt32)srcPixel->red & 0xf0) << 4) |
                                           ((RwUInt32)srcPixel->green & 0xf0) | ((RwUInt32)srcPixel->blue >> 4));
                    srcPixel++;
                    dstPixel++;
                }
            }
            break;

        default:
        {
            D3D9ConvFromRGBAFn convFn = D3D9SelectConvertFn(rasExt->d3dFormat);

            for (y = 0; y < raster->height; y++)
            {
                RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                RwUInt16 *dstPixel = (RwUInt16 *)(raster->cpPixels + raster->stride * y);

                for (x = 0; x < raster->width; x++)
                {
                    *dstPixel = (RwUInt16)convFn(srcPixel);
                    srcPixel++;
                    dstPixel++;
                }
            }
            break;
        }
        }
    }
}

RwInt32
_rwD3D9ImageFindFormat(RwImage *image)
{
    RwInt32 depth = image->depth;
    RwInt32 width, height, x, y;

    if (depth != 4 && depth != 8)
    {
        RwUInt32 alphaBits;
        RwUInt8 *pixels;

        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #2667). */
        /* This order (height read first, alphaBits zeroed after the reads) only sets VC6's
           numbering; nothing but the bytes backs it. (rwnat, 2026-11-15) height read first, so it is the third
           symbol VC6 numbers (after image and depth), its range number is below the image's and the pixel row
           loop's exit reloads height first (#2606); alphaBits initialised where declared, or width read first,
           leaves that swap */
        height = image->height;
        width = image->width;
        pixels = image->cpPixels;
        alphaBits = 0;

        for (y = 0; y < height; y++)
        {
            RwRGBA *pixel = (RwRGBA *)pixels;

            for (x = 0; x < width; x++)
            {
                if (pixel->alpha < 0xff)
                {
                    if (pixel->alpha > 0xf)
                    {
                        alphaBits = 8;
                        break;
                    }
                    alphaBits = 1;
                }
                pixel++;
            }

            if (alphaBits >= 8)
            {
                break;
            }

            pixels += image->stride;
        }

        if (alphaBits >= 8)
        {
            if (_RwD3D9AdapterInformation.colorDepth > 16 && _rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
            {
                return rwRASTERFORMAT8888;
            }

            return _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
        }
        else if (alphaBits)
        {
            if (_RwD3D9AdapterInformation.colorDepth > 16)
            {
                return _rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8) ? rwRASTERFORMAT8888 : rwRASTERFORMAT1555;
            }

            return rwRASTERFORMAT1555;
        }
        else
        {
            if (_RwD3D9AdapterInformation.colorDepth > 16)
            {
                return _rwD3D9CheckValidTextureFormat(D3DFMT_X8R8G8B8) ? rwRASTERFORMAT888 : rwRASTERFORMAT565;
            }

            return rwRASTERFORMAT565;
        }
    }
    else
    {
        /* height read here and passed in, as in the true-colour arm (the helper reading image->height itself: 105 lines
           off) */
        height = image->height;
        return D3D9ImageFindPaletteFormat(image, depth, height);
    }
}

/* (solo98, 2026-11-15) Matches. The image is set in both arms of the resample test (`image = imageIn` as the else), so
   VC6 stores it to its slot once after the join, as the original does, where assigning it ahead of the test stored it
   at its load too; the palette format is tested as `format & (PAL4 | PAL8)` in both tests, which VC6 works out in a
   copy of format and keeps in a slot; and the palette loop of D3D9Raster16LinearSetFromImage steps the source pointer
   before the destination, as the other loops do. Count-fragile: the A4R4G4B4 loop's two reloads at its exit (y, then
   image) swap when the caller has 1 to 4 (mod 64) more locals ahead of the inlined helper's (symptom 2026-11-15-0134-
   vc6-two-reloads-*), which an unused `palettised` was. Notes from the drafts before: the compressed flag is read through
   RASTEREXTFROMRASTER(raster) itself while the rest use rasExt (VC6 keeps rasExt in edi), the two lock flags are
   initialised first (zeroed ahead of the offset's load), and `raster != raster->parent` gives cmp esi, eax (rwnum,
   rwsdk2); the four 16-bit conversions written out in the loops give the SDK object's inline verdicts (rwinl, sdk) */
RwBool
_rwD3D9RasterSetFromImage(void *rasterIn, void *imageIn, RwInt32 flags)
{
    RwBool pixelsLocked = FALSE;
    RwBool paletteLocked = FALSE;
    RwRaster *raster = (RwRaster *)rasterIn;
    RwImage *image;
    _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster);
    RwInt32 format;

    if (RASTEREXTFROMRASTER(raster)->compressed)
    {
        RWERRORCORE((E_RW_DEVICEERROR, "Conversion to compressed rasters is not supported."));
        return FALSE;
    }

    format = RwRasterGetFormat(raster);

    if (raster->cType == rwRASTERTYPENORMAL)
    {
        rasExt->alpha =
            _rwRasterConvTable[(_rwD3D9ImageFindFormat((RwImage *)imageIn) >> 8) & (rwRASTERFORMATPIXELFORMATMASK >> 8)]
                .alpha;
    }
    else if (rasExt->d3dFormat == D3DFMT_P8)
    {
        if ((format & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
        {
            rasExt->alpha = TRUE;
        }
        else
        {
            rasExt->alpha = FALSE;
        }
    }
    else
    {
        rasExt->alpha = _rwD3D9PixelFormatInfo[rasExt->d3dFormat].alpha;
    }

    if (rasExt->alpha && raster != raster->parent)
    {
        RASTEREXTFROMRASTER(raster->parent)->alpha = TRUE;
    }

    if (raster->width != ((RwImage *)imageIn)->width || raster->height != ((RwImage *)imageIn)->height)
    {
        image = RwImageCreateResample((RwImage *)imageIn, raster->width, raster->height);
    }
    else
    {
        image = (RwImage *)imageIn;
    }

    if (raster->privateFlags & rwRASTERPIXELLOCKEDWRITE)
    {
        pixelsLocked = TRUE;
    }
    else if (!RwRasterLock(raster, 0, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
    {
        return FALSE;
    }

    if (format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8))
    {
        if (raster->privateFlags & rwRASTERPALETTELOCKEDWRITE)
        {
            paletteLocked = TRUE;
        }
        else if (!RwRasterLockPalette(raster, rwRASTERLOCKWRITE | rwRASTERLOCKNOFETCH))
        {
            return FALSE;
        }
    }

    switch (raster->depth)
    {
    case 4:
    case 8:
        D3D9RasterPalletizedSetFromImage(raster, image);
        break;

    case 16:
        D3D9Raster16LinearSetFromImage(raster, image);
        break;

    case 24:
    case 32:
        D3D9Raster24_32LinearSetFromImage(raster, image);
        break;

    case 64:
    case 128:
        break;

    default:
        RWERRORCORE((E_RW_INVRASTERDEPTH));
        break;
    }

    if ((format & (rwRASTERFORMATPAL4 | rwRASTERFORMATPAL8)) && !paletteLocked)
    {
        RwRasterUnlockPalette(raster);
    }

    if (!pixelsLocked)
    {
        RwRasterUnlock(raster);
    }

    if (image != (RwImage *)imageIn)
    {
        RwImageDestroy(image);
    }

    return TRUE;
}

static D3D9ConvFromRGBAFn
D3D9SelectConvertFn(D3DFORMAT format)
{
    D3D9ConvFromRGBAFn convFn = NULL;

    switch (format)
    {
    case D3DFMT_X1R5G5B5:
        convFn = D3D9ConvR8G8B8A8ToR5G5B5;
        break;
    case D3DFMT_R5G6B5:
        convFn = D3D9ConvR8G8B8A8ToR5G6B5;
        break;
    case D3DFMT_A1R5G5B5:
        convFn = D3D9ConvR8G8B8A8ToA1R5G5B5;
        break;
    case D3DFMT_A4R4G4B4:
        convFn = D3D9ConvR8G8B8A8ToA4R4G4B4;
        break;
    case D3DFMT_A8R3G3B2:
        convFn = D3D9ConvR8G8B8A8ToA8R3G3B2;
        break;
    case D3DFMT_L8:
        convFn = D3D9ConvR8G8B8A8ToL8;
        break;
    case D3DFMT_X8R8G8B8:
        convFn = D3D9ConvR8G8B8A8ToX8R8G8B8;
        break;

    case D3DFMT_A8R8G8B8:
        convFn = D3D9ConvR8G8B8A8ToA8R8G8B8;
        break;
    case D3DFMT_X4R4G4B4:
        convFn = D3D9ConvR8G8B8A8ToR4G4B4;
        break;
    case D3DFMT_A8L8:
        convFn = D3D9ConvR8G8B8A8ToA8L8;
        break;
    case D3DFMT_L16:
        convFn = D3D9ConvR8G8B8A8ToL16;
        break;    case D3DFMT_V8U8:
    case D3DFMT_CxV8U8:
        convFn = D3D9ConvR8G8B8A8ToV8U8;
        break;
    case D3DFMT_L6V5U5:
        convFn = D3D9ConvR8G8B8A8ToL6V5U5;
        break;
    case D3DFMT_A8B8G8R8:
    case D3DFMT_Q8W8V8U8:
        convFn = D3D9ConvR8G8B8A8ToA8B8G8R8;
        break;
    case D3DFMT_X8B8G8R8:
    case D3DFMT_X8L8V8U8:
        convFn = D3D9ConvR8G8B8A8ToX8B8G8R8;
        break;

    }

    return convFn;
}

/* From RwRGBA to a pixel of each format */

static RwUInt32
D3D9ConvR8G8B8A8ToR5G5B5(const RwRGBA *rgbIn)
{
    return ((rgbIn->red & 0xf8) << 7) | ((rgbIn->green & 0xf8) << 2) | (rgbIn->blue >> 3);
}

static RwUInt32
D3D9ConvR8G8B8A8ToR5G6B5(const RwRGBA *rgbIn)
{
    return ((rgbIn->red & 0xf8) << 8) | ((rgbIn->green & 0xfc) << 3) | (rgbIn->blue >> 3);
}

static RwUInt32
D3D9ConvR8G8B8A8ToA1R5G5B5(const RwRGBA *rgbIn)
{
    return ((rgbIn->alpha & 0x80) << 8) | ((rgbIn->red & 0xf8) << 7) | ((rgbIn->green & 0xf8) << 2) |
           (rgbIn->blue >> 3);
}

/* These three cast each byte to RwUInt32, as the SDK's own RxObjSpace3DVertexSetPreLitColor does: VC6 reassociates
   an unsigned chain of ORs in source order and a signed (int) one its own way */
static RwUInt32
D3D9ConvR8G8B8A8ToA4R4G4B4(const RwRGBA *rgbIn)
{
    return (((RwUInt32)rgbIn->alpha & 0xf0) << 8) | (((RwUInt32)rgbIn->red & 0xf0) << 4) |
           ((RwUInt32)rgbIn->green & 0xf0) | ((RwUInt32)rgbIn->blue >> 4);
}

static RwUInt32
D3D9ConvR8G8B8A8ToA8R3G3B2(const RwRGBA *rgbIn)
{
    return ((RwUInt32)rgbIn->alpha << 8) | ((RwUInt32)rgbIn->red & 0xe0) | (((RwUInt32)rgbIn->green & 0xe0) >> 3) |
           ((RwUInt32)rgbIn->blue >> 6);
}

static RwUInt32
D3D9ConvR8G8B8A8ToR4G4B4(const RwRGBA *rgbIn)
{
    return 0xf000 | (((RwUInt32)rgbIn->red & 0xf0) << 4) | ((RwUInt32)rgbIn->green & 0xf0) | ((RwUInt32)rgbIn->blue >> 4);
}

static RwUInt32
D3D9ConvR8G8B8A8ToL6V5U5(const RwRGBA *rgbIn)
{
    return ((rgbIn->blue & 0xfc) << 8) | ((rgbIn->green & 0xf8) << 2) | (rgbIn->red >> 3);
}

static RwUInt32
D3D9ConvR8G8B8A8ToX8R8G8B8(const RwRGBA *rgbIn)
{
    return RWRGBALONG(rgbIn->red, rgbIn->green, rgbIn->blue, 0xff);
}

static RwUInt32
D3D9ConvR8G8B8A8ToX8B8G8R8(const RwRGBA *rgbIn)
{
    return RWRGBALONG(rgbIn->blue, rgbIn->green, rgbIn->red, 0xff);
}

static RwUInt32
D3D9ConvR8G8B8A8ToA8R8G8B8(const RwRGBA *rgbIn)
{
    return RWRGBALONG(rgbIn->red, rgbIn->green, rgbIn->blue, rgbIn->alpha);
}

static RwUInt32
D3D9ConvR8G8B8A8ToA8B8G8R8(const RwRGBA *rgbIn)
{
    return RWRGBALONG(rgbIn->blue, rgbIn->green, rgbIn->red, rgbIn->alpha);
}

static RwUInt32
D3D9ConvR8G8B8A8ToV8U8(const RwRGBA *rgbIn)
{
    return (rgbIn->green << 8) | rgbIn->red;
}

static RwUInt32
D3D9ConvR8G8B8A8ToL8(const RwRGBA *rgbIn)
{
    return (RwUInt32)D3D9LUMINANCE(rgbIn) * rgbIn->alpha / 255;
}

static RwUInt32
D3D9ConvR8G8B8A8ToA8L8(const RwRGBA *rgbIn)
{
    return (rgbIn->alpha << 8) | D3D9LUMINANCE(rgbIn);
}

static RwUInt32
D3D9ConvR8G8B8A8ToL16(const RwRGBA *rgbIn)
{
    return ((rgbIn->red * 30 + rgbIn->green * 59 + rgbIn->blue * 11) * rgbIn->alpha / 25500) * 255;
}

/* The original's blocks give the order: the test is for not being a luminance raster, with the quantised image first,
   the palettised copy as its else and the luminance formats last. The raster's depth is read once for the quantiser,
   and the palette loops step the source before the destination */
static void
D3D9RasterPalletizedSetFromImage(RwRaster *raster, RwImage *image)
{
    _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster);
    RwUInt8 palette[D3D9PAL8ENTRIES];
    RwPalQuant palQuant;
    RwInt32 x, y, i;

    if ((raster->cFormat & (rwRASTERFORMATPIXELFORMATMASK >> 8)) != (rwRASTERFORMATLUM8 >> 8))
    {
        if (image->depth != 4 && image->depth != 8)
        {
            const RwInt32 depth = raster->depth;
            RwImage *palImage = RwImageCreate(image->width, image->height, depth);

            if (palImage)
            {
                RwImageAllocatePixels(palImage);

                if (RwPalQuantInit(&palQuant))
                {
                    RwPalQuantAddImage(&palQuant, image, 1.0f);
                    RwPalQuantResolvePalette(palImage->palette, 1 << depth, &palQuant);
                    RwPalQuantMatchImage(palImage->cpPixels, palImage->stride, palImage->depth, FALSE, &palQuant, image);
                    RwPalQuantTerm(&palQuant);

                    if (rasExt->alpha &&
                        (_rwD3D9ImageFindFormat(palImage) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT888)
                    {
                        raster->cFormat &= ~(rwRASTERFORMAT8888 >> 8);
                        raster->cFormat |= rwRASTERFORMAT888 >> 8;
                        rasExt->alpha = FALSE;
                    }

                    D3D9RasterPalletizedSetFromImage(raster, palImage);
                    RwImageDestroy(palImage);
                }
            }
        }
        else
        {
            if (image->stride == raster->stride && raster->width == raster->stride)
            {
                memcpy(raster->cpPixels, image->cpPixels, raster->height * raster->width);
            }
            else
            {
                for (y = 0; y < raster->height; y++)
                {
                    memcpy(raster->cpPixels + raster->stride * y, image->cpPixels + image->stride * y, raster->width);
                }
            }

            if (!rasExt->lockedMipLevel && raster->palette)
            {
                memcpy(raster->palette, image->palette, (1 << image->depth) * sizeof(RwRGBA));
            }
        }
    }
    else
    {
        RwInt32 numColors;

        if (rasExt->d3dFormat == D3DFMT_R3G3B2)
        {
            if (image->depth == 4 || image->depth == 8)
            {
                numColors = 1 << image->depth;
                for (i = 0; i < numColors; i++)
                {
                    RwRGBA *color = &image->palette[i];

                    palette[i] = (RwUInt8)((color->red & 0xe0) | ((color->green & 0xe0) >> 3) | (color->blue >> 6));
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = palette[*srcPixel];
                        srcPixel++;
                        dstPixel++;
                    }
                }
            }
            else
            {
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel++ = (RwUInt8)((srcPixel->red & 0xe0) | ((srcPixel->green & 0xe0) >> 3) |
                                                (srcPixel->blue >> 6));
                        srcPixel++;
                    }
                }
            }
        }
        else if (rasExt->d3dFormat == D3DFMT_A4L4)
        {
            if (image->depth == 4 || image->depth == 8)
            {
                numColors = 1 << image->depth;
                for (i = 0; i < numColors; i++)
                {
                    RwRGBA *color = &image->palette[i];

                    palette[i] = (RwUInt8)((D3D9LUMINANCE(color) >> 4) | (color->alpha & 0xf0));
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = palette[*srcPixel];
                        srcPixel++;
                        dstPixel++;
                    }
                }
            }
            else
            {
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel++ = (RwUInt8)((D3D9LUMINANCE(srcPixel) >> 4) | (srcPixel->alpha & 0xf0));
                        srcPixel++;
                    }
                }
            }
        }
        else if (rasExt->d3dFormat == D3DFMT_A8)
        {
            if (image->depth == 4 || image->depth == 8)
            {
                numColors = 1 << image->depth;
                for (i = 0; i < numColors; i++)
                {
                    palette[i] = image->palette[i].alpha;
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = palette[*srcPixel];
                        srcPixel++;
                        dstPixel++;
                    }
                }
            }
            else
            {
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel++ = srcPixel->alpha;
                        srcPixel++;
                    }
                }
            }
        }
        else
        {
            if (image->depth == 4 || image->depth == 8)
            {
                numColors = 1 << image->depth;
                for (i = 0; i < numColors; i++)
                {
                    RwRGBA *color = &image->palette[i];

                    palette[i] = (RwUInt8)((RwUInt32)D3D9LUMINANCE(color) * color->alpha / 255);
                }

                for (y = 0; y < raster->height; y++)
                {
                    RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = palette[*srcPixel];
                        srcPixel++;
                        dstPixel++;
                    }
                }
            }
            else
            {
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt8 *dstPixel = raster->cpPixels + raster->stride * y;

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel++ = (RwUInt8)((RwUInt32)D3D9LUMINANCE(srcPixel) * srcPixel->alpha / 255);
                        srcPixel++;
                    }
                }
            }
        }
    }
}

/* The original inlines D3D9SelectConvertFn twice. Its blocks give the order: the true colour image first, under a test
   for not being palettised, and the palettised one as the else. The raster's format is worked out where it's tested,
   in each arm. The 888 arm sets alpha to 0xff and the rest leave it or set it, and one test after them clears or sets
   the raster's alpha flag, the setting arm first: VC6 threads the 888 arm into the clearing one, which is why that sits
   in the middle of the function. The loops step the source before the destination */
static void
D3D9Raster24_32LinearSetFromImage(RwRaster *raster, RwImage *image)
{
    _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster);
    RwUInt32 palette[D3D9PAL8ENTRIES];
    RwUInt8 alpha = 0;
    RwInt32 x, y, i;

    if (image->depth != 4 && image->depth != 8)
    {
        if (image->depth == 32)
        {
            if ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT888)
            {
                alpha = 0xff;

                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt32 *dstPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = (0xff << 24) | (srcPixel->red << 16) | (srcPixel->green << 8) | srcPixel->blue;
                        srcPixel++;
                    dstPixel++;
                    }
                }
            }
            else if ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
            {
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt32 *dstPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = (srcPixel->alpha << 24) | (srcPixel->red << 16) | (srcPixel->green << 8) |
                                      srcPixel->blue;
                        srcPixel++;
                    dstPixel++;
                    }
                }
            }
            else
            {
                D3D9ConvFromRGBAFn convFn = D3D9SelectConvertFn(rasExt->d3dFormat);

                alpha = _rwD3D9PixelFormatInfo[rasExt->d3dFormat].alpha;
                for (y = 0; y < raster->height; y++)
                {
                    RwRGBA *srcPixel = (RwRGBA *)(image->cpPixels + image->stride * y);
                    RwUInt32 *dstPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);

                    for (x = 0; x < raster->width; x++)
                    {
                        *dstPixel = convFn(srcPixel);
                    srcPixel++;
                    dstPixel++;
                    }
                }
            }
        }
    }
    else
    {
        if ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT888)
        {
            alpha = 0xff;
            for (i = 0; i < (1 << image->depth); i++)
            {
                const RwRGBA *color = &image->palette[i];

                palette[i] = RWRGBALONG(color->red, color->green, color->blue, 0xff);
            }
        }
        else if ((RwRasterGetFormat(raster) & rwRASTERFORMATPIXELFORMATMASK) == rwRASTERFORMAT8888)
        {
            alpha = 0;
            for (i = 0; i < (1 << image->depth); i++)
            {
                const RwRGBA *color = &image->palette[i];

                palette[i] = RWRGBALONG(color->red, color->green, color->blue, color->alpha);
            }
        }
        else
        {
            D3D9ConvFromRGBAFn convFn = D3D9SelectConvertFn(rasExt->d3dFormat);

            alpha = _rwD3D9PixelFormatInfo[rasExt->d3dFormat].alpha;
            for (i = 0; i < (1 << image->depth); i++)
            {
                const RwRGBA *color = &image->palette[i];

                palette[i] = convFn(color);
            }
        }

        for (y = 0; y < raster->height; y++)
        {
            RwUInt8 *srcPixel = image->cpPixels + image->stride * y;
            RwUInt32 *dstPixel = (RwUInt32 *)(raster->cpPixels + raster->stride * y);

            for (x = 0; x < raster->width; x++)
            {
                *dstPixel = palette[*srcPixel];
                srcPixel++;
                dstPixel++;
            }
        }
    }

    if (alpha < 0xff)
    {
        rasExt->alpha = TRUE;

        if (raster != raster->parent)
        {
            RASTEREXTFROMRASTER(raster->parent)->alpha = TRUE;
        }
    }
    else
    {
        rasExt->alpha = FALSE;
    }
}
