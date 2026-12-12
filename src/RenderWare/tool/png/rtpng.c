#include <setjmp.h>
#include <stddef.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtpng.h>
/* RWERROR: rpdbgerr.h's release one, with the PNG toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The numbers left in this file are bit depths: an image's 4, 8 (palettised) or 32 bits a pixel and the PNG's bits
   a channel (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/png/rtpng.c#1 $";

/* The PNG toolkit (the SDK's tool/png/rtpng.obj in rtpng.lib, which has the game's bytes). Its functions were filed
   under rtbmp's chunk (#355). */

/* The toolkit is built on libpng 1.0.12 (the version string rtpng.obj passes). Its source is under thirdparty/ (built by
   tools/libsource.py), but its png.h can't be included here: it includes "zlib.h", which isn't on a RenderWare unit's
   include path, and the game's copy is patched in memory (thirdparty/patches/libpng-1.0.12/png.h.patch). So these are
   the declarations this file uses, with libpng's names, as Android's rtpng.cpp has them for its libpng. png_struct
   starts with the jmp_buf that png_jmpbuf reads in 1.0.12, and io_ptr is at 0x54 (PNGRead and PNGWrite read it
   there). */
typedef unsigned char png_byte;
typedef unsigned short png_uint_16;
typedef unsigned long png_uint_32;
typedef size_t png_size_t;
typedef void *png_voidp;
typedef png_byte *png_bytep;
typedef png_byte **png_bytepp;
typedef const char *png_const_charp;

typedef struct png_struct_def png_struct;
typedef png_struct *png_structp;
typedef png_struct **png_structpp;

typedef void (*png_error_ptr)(png_structp, png_const_charp);
typedef void (*png_rw_ptr)(png_structp, png_bytep, png_size_t);
typedef void (*png_flush_ptr)(png_structp);
typedef png_voidp (*png_malloc_ptr)(png_structp, png_size_t);
typedef void (*png_free_ptr)(png_structp, png_voidp);

struct png_struct_def
{
    jmp_buf jmpbuf;
    png_error_ptr error_fn;
    png_error_ptr warning_fn;
    png_voidp error_ptr;
    png_rw_ptr write_data_fn;
    png_rw_ptr read_data_fn;
    png_voidp io_ptr;
};

typedef struct png_info_struct png_info;
typedef png_info *png_infop;
typedef png_info **png_infopp;

typedef struct png_color_struct png_color;
struct png_color_struct
{
    png_byte red;
    png_byte green;
    png_byte blue;
};
typedef png_color *png_colorp;

typedef struct png_color_16_struct png_color_16;
struct png_color_16_struct
{
    png_byte index;
    png_uint_16 red;
    png_uint_16 green;
    png_uint_16 blue;
    png_uint_16 gray;
};
typedef png_color_16 *png_color_16p;

extern png_structp png_create_read_struct_2(png_const_charp user_png_ver, png_voidp error_ptr, png_error_ptr error_fn,
                                            png_error_ptr warn_fn, png_voidp mem_ptr, png_malloc_ptr malloc_fn,
                                            png_free_ptr free_fn);
extern png_structp png_create_write_struct_2(png_const_charp user_png_ver, png_voidp error_ptr, png_error_ptr error_fn,
                                             png_error_ptr warn_fn, png_voidp mem_ptr, png_malloc_ptr malloc_fn,
                                             png_free_ptr free_fn);
extern png_infop png_create_info_struct(png_structp png_ptr);
extern void png_destroy_read_struct(png_structpp png_ptr_ptr, png_infopp info_ptr_ptr, png_infopp end_info_ptr_ptr);
extern void png_destroy_write_struct(png_structpp png_ptr_ptr, png_infopp info_ptr_ptr);
extern void png_error(png_structp png_ptr, png_const_charp error_message);
extern void png_set_read_fn(png_structp png_ptr, png_voidp io_ptr, png_rw_ptr read_data_fn);
extern void png_set_write_fn(png_structp png_ptr, png_voidp io_ptr, png_rw_ptr write_data_fn,
                             png_flush_ptr output_flush_fn);
extern void png_set_IHDR(png_structp png_ptr, png_infop info_ptr, png_uint_32 width, png_uint_32 height, int bit_depth,
                         int color_type, int interlace_method, int compression_method, int filter_method);
extern png_uint_32 png_get_IHDR(png_structp png_ptr, png_infop info_ptr, png_uint_32 *width, png_uint_32 *height,
                                int *bit_depth, int *color_type, int *interlace_method, int *compression_method,
                                int *filter_method);
extern void png_set_PLTE(png_structp png_ptr, png_infop info_ptr, png_colorp palette, int num_palette);
extern png_uint_32 png_get_PLTE(png_structp png_ptr, png_infop info_ptr, png_colorp *palette, int *num_palette);
extern void png_set_tRNS(png_structp png_ptr, png_infop info_ptr, png_bytep trans, int num_trans,
                         png_color_16p trans_values);
extern png_uint_32 png_get_tRNS(png_structp png_ptr, png_infop info_ptr, png_bytep *trans, int *num_trans,
                                png_color_16p *trans_values);
extern png_uint_32 png_get_valid(png_structp png_ptr, png_infop info_ptr, png_uint_32 flag);
extern void png_write_info(png_structp png_ptr, png_infop info_ptr);
extern void png_write_image(png_structp png_ptr, png_bytepp image);
extern void png_write_end(png_structp png_ptr, png_infop info_ptr);
extern void png_read_info(png_structp png_ptr, png_infop info_ptr);
extern void png_read_image(png_structp png_ptr, png_bytepp image);
extern void png_read_end(png_structp png_ptr, png_infop info_ptr);
extern void png_set_packing(png_structp png_ptr);
extern void png_set_strip_16(png_structp png_ptr);
extern void png_set_gray_1_2_4_to_8(png_structp png_ptr);
extern void png_set_gray_to_rgb(png_structp png_ptr);
extern void png_set_filler(png_structp png_ptr, png_uint_32 filler, int flags);

#define PNG_LIBPNG_VER_STRING "1.0.12"
#define png_jmpbuf(png_ptr) ((png_ptr)->jmpbuf)
#define PNG_COLOR_TYPE_GRAY 0
#define PNG_COLOR_TYPE_PALETTE 3
#define PNG_COLOR_TYPE_RGB 2
#define PNG_COLOR_TYPE_RGB_ALPHA 6
#define PNG_COLOR_TYPE_GRAY_ALPHA 4
#define PNG_INTERLACE_NONE 0
#define PNG_COMPRESSION_TYPE_DEFAULT 0
#define PNG_FILTER_TYPE_DEFAULT 0
#define PNG_FILLER_AFTER 1
#define PNG_INFO_PLTE 0x0008
#define PNG_INFO_tRNS 0x0010

static void PNGRead(png_structp png_ptr, png_bytep destAddr, png_size_t length);

typedef union RwUnionStream RwUnionStream;

/* Android's RwUnionStream has a pointer to a volatile stream; PC's setjmp handler stores NULL through this member after
   closing the stream, which only a volatile pointer keeps */
union RwUnionStream
{
    RwStream *Stream;
    RwStream *volatile VolatileStream;
};

typedef union RwUnionPNGUInt32 RwUnionPNGUInt32;

union RwUnionPNGUInt32
{
    png_uint_32 UInt32;
    volatile png_uint_32 VolatileUInt32;
};

static png_voidp PNGMalloc(png_structp png_ptr, png_size_t size)
{
    png_voidp memPtr;

    memPtr = RwMalloc(size, rwID_PNGIMAGEPLUGIN | rwMEMHINTDUR_EVENT);

    return memPtr;
}

static void PNGFree(png_structp png_ptr, png_voidp memPtr)
{
    RwFree(memPtr);
}

static void PNGWrite(png_structp png_ptr, png_bytep data, png_size_t length)
{
    RwStream *stream;

    stream = (RwStream *)png_ptr->io_ptr;

    if (stream)
    {
        RwStreamWrite(stream, data, (RwUInt32)length);
    }
    else
    {
        png_error(png_ptr, NULL);
    }
}

static void PNGFlush(png_structp png_ptr)
{
}

/* PC tests imageName before image and returns NULL straight away when the stream doesn't open.
   palette starts out NULL, as the locals after it do: without that, VC6 gives it width's stack slot (3 bytes) */
RwImage *RtPNGImageWrite(RwImage *image, const RwChar *imageName)
{
    if (imageName && image)
    {
        RwStream *const stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, imageName);

        if (stream)
        {
            volatile RwInt32 bit_depth = 0;
            volatile RwInt32 color_type = 0;
            RwInt32 depth;
            RwInt32 i;
            RwRGBA *volatile imagePal = NULL;
            RwUInt32 imageStride;
            RwUInt8 *imagePixels;
            png_bytep trans;
            png_colorp palette = NULL;
            volatile png_bytepp rowPointers = NULL;
            volatile png_infop info_ptr = NULL;
            volatile png_structp png_ptr = NULL;
            volatile png_uint_32 width = 0, height = 0;

            png_ptr = png_create_write_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);

            if (png_ptr == NULL)
            {
                RwStreamClose(stream, NULL);
                return NULL;
            }

            info_ptr = png_create_info_struct(png_ptr);
            if (info_ptr == NULL)
            {
                RwStreamClose(stream, NULL);
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                return NULL;
            }

            if (setjmp(png_jmpbuf(png_ptr)))
            {
                RwStreamClose(stream, NULL);
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                return NULL;
            }

            png_set_write_fn(png_ptr, stream, PNGWrite, PNGFlush);

            depth = image->depth;
            width = image->width;
            height = image->height;

            switch (depth)
            {
            case 32:
                bit_depth = 8;
                color_type = PNG_COLOR_TYPE_RGB_ALPHA;
                imagePal = NULL;
                break;
            case 8:
                bit_depth = 8;
                color_type = PNG_COLOR_TYPE_PALETTE;
                imagePal = image->palette;
                break;
            case 4:
                bit_depth = 4;
                color_type = PNG_COLOR_TYPE_PALETTE;
                imagePal = image->palette;
                break;
            }

            png_set_IHDR(png_ptr, info_ptr, width, height, bit_depth, color_type, PNG_INTERLACE_NONE,
                         PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);

            if (color_type == PNG_COLOR_TYPE_PALETTE)
            {
                palette = (png_colorp)PNGMalloc(png_ptr, (1 << depth) * sizeof(png_color));
                trans = (png_bytep)PNGMalloc(png_ptr, (1 << depth) * sizeof(png_byte));

                for (i = 0; i < (1 << depth); i++)
                {
                    palette[i].red = imagePal[i].red;
                    palette[i].green = imagePal[i].green;
                    palette[i].blue = imagePal[i].blue;
                    trans[i] = imagePal[i].alpha;
                }

                png_set_PLTE(png_ptr, info_ptr, palette, 1 << depth);

                png_set_tRNS(png_ptr, info_ptr, trans, 1 << depth, NULL);
            }
            else
            {
                palette = NULL;
                trans = NULL;
            }

            png_write_info(png_ptr, info_ptr);

            png_set_packing(png_ptr);

            imagePixels = image->cpPixels;
            imageStride = image->stride;

            i = height * sizeof(png_bytep);
            rowPointers = (png_bytepp)PNGMalloc(NULL, i);
            if (rowPointers == NULL)
            {
                png_destroy_write_struct((png_structpp)&png_ptr, NULL);
                RwStreamClose(stream, NULL);
                return NULL;
            }

            for (i = 0; i < (RwInt32)height; i++)
            {
                rowPointers[i] = imagePixels + i * imageStride;
            }

            png_write_image(png_ptr, rowPointers);

            png_write_end(png_ptr, info_ptr);

            if (palette)
            {
                PNGFree(png_ptr, palette);
                PNGFree(png_ptr, trans);
            }

            PNGFree(NULL, rowPointers);

            png_destroy_write_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr);

            RwStreamClose(stream, NULL);
        }
        else
        {
            return NULL;
        }
    }

    return image;
}

RwImage *RtPNGImageRead(const RwChar *imageName)
{
    if (imageName)
    {
        RwStream *stream;

        stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, imageName);

        if (stream)
        {
            RwUnionStream UnionStream;
            RwImage *image;
            int bit_depth, color_type, interlace_type;
            volatile png_bytepp rowPointers = NULL;
            volatile png_infop info_ptr = NULL;
            volatile png_structp png_ptr = NULL;
            volatile png_uint_32 depth = 0;
            RwUnionPNGUInt32 width;
            RwUnionPNGUInt32 height;

            UnionStream.Stream = stream;
            width.VolatileUInt32 = 0;
            height.VolatileUInt32 = 0;

            png_ptr = png_create_read_struct_2(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL, NULL, PNGMalloc, PNGFree);

            if (png_ptr == NULL)
            {
                RwStreamClose(UnionStream.Stream, NULL);
                return NULL;
            }

            info_ptr = png_create_info_struct(png_ptr);
            if (info_ptr == NULL)
            {
                RwStreamClose(UnionStream.Stream, NULL);
                png_destroy_read_struct((png_structpp)&png_ptr, NULL, NULL);
                return NULL;
            }

            if (setjmp(png_jmpbuf(png_ptr)))
            {
                if (rowPointers)
                {
                    PNGFree(NULL, rowPointers);
                    rowPointers = NULL;
                }

                RwStreamClose(UnionStream.Stream, NULL);
                UnionStream.VolatileStream = NULL;

                png_destroy_read_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr, NULL);

                png_ptr = NULL;
                info_ptr = NULL;

                return NULL;
            }

            png_set_read_fn(png_ptr, UnionStream.Stream, PNGRead);

            png_read_info(png_ptr, info_ptr);

            png_get_IHDR(png_ptr, info_ptr, (png_uint_32 *)&width.VolatileUInt32, (png_uint_32 *)&height.VolatileUInt32,
                         &bit_depth, &color_type, &interlace_type, NULL, NULL);

            png_set_strip_16(png_ptr);

            switch (color_type)
            {
            case PNG_COLOR_TYPE_PALETTE:
                depth = 8;
                if (bit_depth < 8)
                {
                    png_set_packing(png_ptr);
                    depth = 4;
                }
                break;
            case PNG_COLOR_TYPE_GRAY:
                depth = 8;
                if (bit_depth < 8)
                {
                    png_set_gray_1_2_4_to_8(png_ptr);
                }
                break;
            case PNG_COLOR_TYPE_GRAY_ALPHA:
                depth = 32;
                png_set_gray_to_rgb(png_ptr);
                break;
            case PNG_COLOR_TYPE_RGB:
                depth = 32;
                png_set_filler(png_ptr, 0xff, PNG_FILLER_AFTER);
                break;
            case PNG_COLOR_TYPE_RGB_ALPHA:
                depth = 32;
                break;
            }

            image = RwImageCreate(width.VolatileUInt32, height.VolatileUInt32, depth);
            if (image)
            {
                RwInt32 i;
                RwUInt8 *imagePixels;
                RwRGBA *imagePallette;
                RwUInt32 imageStride;

                if (!RwImageAllocatePixels(image))
                {
                    RwImageDestroy(image);
                    RwStreamClose(UnionStream.Stream, NULL);
                    return NULL;
                }

                imagePallette = image->palette;
                imagePixels = image->cpPixels;
                imageStride = image->stride;

                i = height.VolatileUInt32 * sizeof(png_bytep);
                rowPointers = (png_bytepp)PNGMalloc(NULL, i);
                if (!rowPointers)
                {
                    RwImageFreePixels(image);
                    RwImageDestroy(image);
                    RwStreamClose(UnionStream.Stream, NULL);
                    return NULL;
                }

                for (i = 0; i < (RwInt32)height.VolatileUInt32; i++)
                {
                    rowPointers[i] = imagePixels + i * imageStride;
                }

                if ((depth == 4 || depth == 8) && imagePallette)
                {
                    /* depth is volatile: the original reads it once for the palette's size */
                    RwInt32 numColors = 1 << depth;

                    for (i = 0; i < numColors; i++)
                    {
                        imagePallette[i].red = imagePallette[i].green = imagePallette[i].blue = (RwUInt8)i;
                        imagePallette[i].alpha = 0xff;
                    }

                    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_PLTE))
                    {
                        png_colorp palette;
                        int num_palette;

                        png_get_PLTE(png_ptr, info_ptr, &palette, &num_palette);

                        /* PC keeps to the image's palette, which Android doesn't */
                        if (numColors < num_palette)
                        {
                            num_palette = numColors;
                        }

                        for (i = 0; i < num_palette; i++)
                        {
                            imagePallette[i].red = palette[i].red;
                            imagePallette[i].green = palette[i].green;
                            imagePallette[i].blue = palette[i].blue;
                        }
                    }

                    if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
                    {
                        png_bytep trans;
                        int num_trans;
                        png_color_16p trans_values;

                        png_get_tRNS(png_ptr, info_ptr, &trans, &num_trans, &trans_values);

                        for (i = 0; i < num_trans; i++)
                        {
                            imagePallette[i].alpha = trans[i];
                        }
                    }
                }

                png_read_image(png_ptr, rowPointers);

                png_read_end(png_ptr, info_ptr);

                png_destroy_read_struct((png_structpp)&png_ptr, (png_infopp)&info_ptr, NULL);

                png_ptr = NULL;
                info_ptr = NULL;

                PNGFree(NULL, rowPointers);
                rowPointers = NULL;
            }

            RwStreamClose(UnionStream.Stream, NULL);

            return image;
        }

        return NULL;
    }

    RWERROR((E_RW_NULLP));
    return NULL;
}

static void PNGRead(png_structp png_ptr, png_bytep destAddr, png_size_t length)
{
    RwStream *stream;

    stream = (RwStream *)png_ptr->io_ptr;

    if (stream)
    {
        RwStreamRead(stream, destAddr, (RwUInt32)length);
    }
    else
    {
        png_error(png_ptr, NULL);
    }
}
