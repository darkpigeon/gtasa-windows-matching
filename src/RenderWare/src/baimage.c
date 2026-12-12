#include "baimage.h"
#include "plcore/baerr.h"

#include <math.h>
#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baimage.c#1 $";

/* defined in the OS layer */
#include "os/win/osintf.h"

#define RWIMAGEGLOBAL(var) (RWPLUGINOFFSET(rwImageGlobals, RwEngineInstance, imageModule.globalsOffset)->var)

/* The file's own types (libGTASA's DWARF declares them in baimage.cpp; Android's baimage.h has them) */
typedef RwChar *rwPathCallBack(RwChar *, void *);

typedef struct _imageReadData imageReadData;

struct _imageReadData
{
    RwImageCallBackRead readImage;
    RwImage *image;
};

typedef struct __rwImage _rwImage;

struct __rwImage
{
    RwInt32 width;
    RwInt32 height;
    RwInt32 depth;
    RwInt32 stride;
};

/* sizeof(RwImage) is 0x1c here */
static RwPluginRegistry imageTKList = {sizeof(RwImage), sizeof(RwImage), 0, 0, NULL, NULL};

static RwInt32 _rwImageFreeListBlockSize = 128;
static RwInt32 _rwImageFreeListPreallocBlocks = 1;
static RwFreeList _rwImageFreeList;

/* _rwImageFormatFreeListBlockSize isn't in Android, which drops the block size: its name and value are the SDK's
   baimage.obj's (and the asm's) */
static RwInt32 _rwImageFormatFreeListBlockSize = 3;
static RwInt32 _rwImageFormatFreeListPreallocBlocks = 1;
static RwFreeList _rwImageFormatFreeList;

static RwModuleInfo imageModule;

/* the image path's and scratch memory's first sizes (both grow as needed) */
#define rwIMAGEPATHINITIALSIZE 256  /* real name unknown */
#define rwIMAGESCRATCHINITIALSIZE 256  /* real name unknown */

/* the room RwImageRead's path search leaves past a file's name (RwImageFindFileType's leaves room for an extension) */
#define rwIMAGEREADPATHEXTRABYTES 5  /* real name unknown */

/* Depths here are bits a pixel (4 and 8 palettised, 32 RGBA): a row is ((depth + 7) >> 3) bytes a pixel, padded to 4
   bytes (`+ 3) & ~3`), and the gamma tables map 0-255. The free lists' 128 and 3 are their block sizes, as their
   variables say (#4452) */

/* ImageCopy's switch: the source's depth in the high byte, the destination's in the low one */
#define IMAGECOPYDEPTHS(_srcDepth, _dstDepth) (((_srcDepth) << 8) | (_dstDepth))  /* real name unknown */

static const RwChar *ImagePathForAllFullNames(const RwChar *filename, RwInt32 extraBytes, rwPathCallBack *callBack,
                                              void *data);
static RwChar *ImageAttempRead(RwChar *pathname, void *data);

static RwUInt8 *ImageGetScratchMem(RwInt32 size);

static RwChar *ImageDetermineExtender(RwChar *pathname, void *data);

static RwBool ImageStraightCopy(RwImage *ipDestin, const RwImage *ipSource);

static RwBool ImageConvertDepth(RwImage *ipDestin, const RwImage *ipSource);

void RwImageSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwImageFreeListBlockSize = blockSize;
    _rwImageFreeListPreallocBlocks = numBlocksToPrealloc;
}

void RwImageFormatSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwImageFormatFreeListBlockSize = blockSize;
    _rwImageFormatFreeListPreallocBlocks = numBlocksToPrealloc;
}

/* Original bug, as in Android: the image formats' free list takes the images' block size */
void *_rwImageOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    imageModule.globalsOffset = offset;

    RWIMAGEGLOBAL(imageFreeList) = RwFreeListCreateAndPreallocateSpace(
        imageTKList.sizeOfStruct, _rwImageFreeListBlockSize, sizeof(RwUInt32), _rwImageFreeListPreallocBlocks,
        &_rwImageFreeList, rwID_IMAGE | rwMEMHINTDUR_GLOBAL);
    if (!RWIMAGEGLOBAL(imageFreeList))
    {
        return NULL;
    }

    RWIMAGEGLOBAL(imageFormatFreeList) = RwFreeListCreateAndPreallocateSpace(
        sizeof(rwImageFormat), _rwImageFreeListBlockSize, sizeof(RwUInt32), _rwImageFormatFreeListPreallocBlocks,
        &_rwImageFormatFreeList, rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL);
    if (!RWIMAGEGLOBAL(imageFormatFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    RWIMAGEGLOBAL(imagePathSize) = rwIMAGEPATHINITIALSIZE;
    RWIMAGEGLOBAL(imagePath) = (RwChar *)RwMalloc(RWIMAGEGLOBAL(imagePathSize),
                                                  rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
    if (!RWIMAGEGLOBAL(imagePath))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    RWIMAGEGLOBAL(imagePath)[0] = '\0';

    imageModule.numInstances++;

    RwImageSetGamma((RwReal)1);

    RWIMAGEGLOBAL(imageFormats) = NULL;

    RWIMAGEGLOBAL(scratchMemSize) = rwIMAGESCRATCHINITIALSIZE;
    RWIMAGEGLOBAL(scratchMem) = (RwUInt8 *)RwMalloc(RWIMAGEGLOBAL(scratchMemSize),
                                                    rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
    if (!RWIMAGEGLOBAL(scratchMem))
    {
        RwFree(RWIMAGEGLOBAL(imagePath));
        RWIMAGEGLOBAL(imagePath) = NULL;
        RWIMAGEGLOBAL(imagePathSize) = 0;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
        return NULL;
    }

    return instance;
}
void *_rwImageClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWIMAGEGLOBAL(scratchMem))
    {
        RwFree(RWIMAGEGLOBAL(scratchMem));
        RWIMAGEGLOBAL(scratchMem) = NULL;
        RWIMAGEGLOBAL(scratchMemSize) = 0;
    }

    if (RWIMAGEGLOBAL(imagePath))
    {
        RwFree(RWIMAGEGLOBAL(imagePath));
        RWIMAGEGLOBAL(imagePath) = NULL;
        RWIMAGEGLOBAL(imagePathSize) = 0;
    }

    while (RWIMAGEGLOBAL(imageFormats))
    {
        rwImageFormat *formatToDestroy = RWIMAGEGLOBAL(imageFormats);

        RWIMAGEGLOBAL(imageFormats) = formatToDestroy->nextFormat;
        RwFreeListFree(RWIMAGEGLOBAL(imageFormatFreeList), formatToDestroy);
    }

    if (RWIMAGEGLOBAL(imageFormatFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFormatFreeList));
        RWIMAGEGLOBAL(imageFormatFreeList) = NULL;
    }

    if (RWIMAGEGLOBAL(imageFreeList))
    {
        RwFreeListDestroy(RWIMAGEGLOBAL(imageFreeList));
        RWIMAGEGLOBAL(imageFreeList) = NULL;
    }

    imageModule.numInstances--;

    return instance;
}

void _rwImageGammaUnCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls)
{
    RwUInt8 *gammaTab = RWIMAGEGLOBAL(invGammaTable);

    while (numEls--)
    {
        rgbaOut->red = gammaTab[rgbaIn->red];
        rgbaOut->green = gammaTab[rgbaIn->green];
        rgbaOut->blue = gammaTab[rgbaIn->blue];
        rgbaOut->alpha = rgbaIn->alpha;

        /* rgbaOut first: the original adds 4 to it before rgbaIn */
        rgbaOut++;
        rgbaIn++;
    }
}

void _rwImageGammaCorrectArrayOfRGBA(RwRGBA *rgbaOut, RwRGBA *rgbaIn, RwInt32 numEls)
{
    RwUInt8 *gammaTab = RWIMAGEGLOBAL(gammaTable);

    while (numEls--)
    {
        rgbaOut->red = gammaTab[rgbaIn->red];
        rgbaOut->green = gammaTab[rgbaIn->green];
        rgbaOut->blue = gammaTab[rgbaIn->blue];
        rgbaOut->alpha = rgbaIn->alpha;

        /* rgbaOut first: the original adds 4 to it before rgbaIn */
        rgbaOut++;
        rgbaIn++;
    }
}

RwImage *RwImageCreate(RwInt32 width, RwInt32 height, RwInt32 depth)
{
    RwImage *image;

    image = (RwImage *)RwFreeListAlloc(RWIMAGEGLOBAL(imageFreeList), rwMEMHINTDUR_EVENT | rwID_IMAGE);
    if (!image)
    {
        return NULL;
    }

    image->width = width;
    image->height = height;
    image->depth = depth;
    image->cpPixels = NULL;
    image->palette = NULL;
    image->flags = 0;

    _rwPluginRegistryInitObject(&imageTKList, image);

    return image;
}

RwBool RwImageDestroy(RwImage *image)
{
    if (image->flags & rwIMAGEALLOCATED)
    {
        RwImageFreePixels(image);
    }

    _rwPluginRegistryDeInitObject(&imageTKList, image);
    RwFreeListFree(RWIMAGEGLOBAL(imageFreeList), image);

    return TRUE;
}

RwImage *RwImageAllocatePixels(RwImage *image)
{
    RwBool hasPalette;
    RwInt32 paletteSize;
    RwInt32 pixelsSize;
    RwInt32 total;

    hasPalette = (image->depth == 4 || image->depth == 8);
    paletteSize = hasPalette ? (1 << image->depth) * sizeof(RwRGBA) : 0;

    image->stride = (((image->depth + 7) >> 3) * image->width + 3) & ~3;
    pixelsSize = image->height * image->stride;
    total = pixelsSize + paletteSize;

    image->cpPixels = (RwUInt8 *)RwMalloc(total, rwMEMHINTDUR_EVENT | rwID_IMAGE);
    if (!image->cpPixels)
    {
        RWERRORCORE((E_RW_NOMEM, total));
        return NULL;
    }

    image->palette = hasPalette ? (RwRGBA *)(image->cpPixels + pixelsSize) : NULL;

    image->flags |= rwIMAGEALLOCATED;

    return image;
}

RwImage *RwImageFreePixels(RwImage *image)
{
    RwFree(image->cpPixels);
    image->cpPixels = NULL;
    image->palette = NULL;
    image->flags &= ~rwIMAGEALLOCATED;

    return image;
}

RwImage *RwImageResize(RwImage *image, RwInt32 width, RwInt32 height)
{
    if ((image->flags & rwIMAGEALLOCATED) && image->cpPixels)
    {
        RwInt32 i;
        RwInt32 minWidth;
        RwInt32 minHeight;
        RwInt32 spanLength;
        RwUInt8 *cpNewPixels;
        RwRGBA *newPalette;
        RwInt32 stride;
        const RwUInt8 *cpSrc;
        RwUInt8 *cpDst;
        RwUInt32 pixelsSize;
        RwUInt32 totalSize;
        const RwBool imagePalette = (image->depth == 4) || (image->depth == 8);

        {
            const RwUInt32 paletteSize = imagePalette ? ((1 << image->depth) * sizeof(RwRGBA)) : 0;

            stride = ((width * ((image->depth + 7) >> 3)) + 3) & ~3;
            pixelsSize = stride * height;

            totalSize = pixelsSize + paletteSize;

            cpNewPixels = (RwUInt8 *)RwMalloc(totalSize, rwID_IMAGE | rwMEMHINTDUR_EVENT);
            if (!cpNewPixels)
            {
                RWERRORCORE((E_RW_NOMEM, totalSize));
                return NULL;
            }

            newPalette = imagePalette ? (RwRGBA *)(cpNewPixels + pixelsSize) : NULL;

            if (imagePalette)
            {
                memcpy(newPalette, image->palette, paletteSize);
            }
        }

        minWidth = (width < image->width) ? width : image->width;
        minHeight = (height < image->height) ? height : image->height;

        spanLength = minWidth * ((image->depth + 7) >> 3);
        cpSrc = image->cpPixels;
        cpDst = cpNewPixels;
        for (i = 0; i < minHeight; i++)
        {
            memcpy(cpDst, cpSrc, spanLength);
            cpDst += stride;
            cpSrc += image->stride;
        }

        RwFree(image->cpPixels);

        image->cpPixels = cpNewPixels;
        image->palette = newPalette;
        image->stride = stride;
    }

    image->width = width;
    image->height = height;

    return image;
}

RwImage *RwImageMakeMask(RwImage *image)
{
    RwInt32 i;

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwInt32 palSize = 1 << image->depth;
        RwRGBA *rpPal = image->palette;

        for (i = 0; i < palSize; i++)
        {
            RwInt32 nOpacity;

            nOpacity = rpPal[i].red;
            if (rpPal[i].green > nOpacity)
            {
                nOpacity = rpPal[i].green;
            }
            if (rpPal[i].blue > nOpacity)
            {
                nOpacity = rpPal[i].blue;
            }

            rpPal[i].alpha = (RwUInt8)nOpacity;
        }

        break;
    }
    case 32:
    {
        RwUInt8 *cpSpan = image->cpPixels;
        RwInt32 j;

        for (i = 0; i < image->height; i++)
        {
            for (j = 0; j < image->width; j++)
            {
                RwRGBA *rpCur = &((RwRGBA *)cpSpan)[j];

                {
                    RwInt32 nOpacity;

                    nOpacity = rpCur->red;
                    if (rpCur->green > nOpacity)
                    {
                        nOpacity = rpCur->green;
                    }
                    if (rpCur->blue > nOpacity)
                    {
                        nOpacity = rpCur->blue;
                    }

                    rpCur->alpha = (RwUInt8)nOpacity;
                }
            }

            cpSpan += image->stride;
        }

        break;
    }
    }

    return image;
}

RwImage *RwImageApplyMask(RwImage *image, const RwImage *mask)
{
    if ((image->width != mask->width) || (image->height != mask->height))
    {
        RWERRORCORE((E_RW_INVIMAGEMASK));
        return NULL;
    }

    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwImage *tempImage;

        tempImage = RwImageCreate(image->width, image->height, image->depth);
        if (!tempImage)
        {
            return NULL;
        }

        if (!RwImageAllocatePixels(tempImage))
        {
            RwImageDestroy(tempImage);
            return NULL;
        }

        RwImageCopy(tempImage, image);

        if (image->flags & rwIMAGEALLOCATED)
        {
            RwImageFreePixels(image);
        }

        image->depth = 32;
        RwImageAllocatePixels(image);

        RwImageCopy(image, tempImage);

        RwImageFreePixels(tempImage);
        RwImageDestroy(tempImage);
    }
    case 32:
    {
        RwInt32 i, j;
        const RwUInt8 *cpSrc = mask->cpPixels;
        const RwRGBA *rpPal = mask->palette;
        RwUInt8 *cpDst = image->cpPixels;

        for (i = 0; i < image->height; i++)
        {
            RwRGBA *dstRGB = (RwRGBA *)cpDst;

            switch (mask->depth)
            {
            case 4:
            case 8:
            {
                const RwUInt8 *srcInd = cpSrc;

                for (j = 0; j < image->width; j++)
                {
                    dstRGB->alpha = rpPal[*srcInd].alpha;
                    srcInd++;
                    dstRGB++;
                }

                break;
            }
            case 32:
            {
                const RwRGBA *srcRGB = (const RwRGBA *)cpSrc;

                for (j = 0; j < image->width; j++)
                {
                    dstRGB->alpha = srcRGB->alpha;
                    srcRGB++;
                    dstRGB++;
                }

                break;
            }
            }

            cpDst += image->stride;
            cpSrc += mask->stride;
        }

        return image;
    }
    default:
    {
        RWERRORCORE((E_RW_INVIMAGEFORMAT));
        return NULL;
    }
    }
}

const RwChar *RwImageSetPath(const RwChar *path)
{
    RwInt32 size = (RwInt32)rwstrlen(path) + 1;

    if (size > RWIMAGEGLOBAL(imagePathSize))
    {
        RwChar *newPath;

        newPath = (RwChar *)RwRealloc(RWIMAGEGLOBAL(imagePath), size,
                                      rwID_IMAGEMODULE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        if (!newPath)
        {
            RWERRORCORE((E_RW_NOMEM, size));
            return NULL;
        }

        RWIMAGEGLOBAL(imagePath) = newPath;
        RWIMAGEGLOBAL(imagePathSize) = size;
    }

    memcpy(RWIMAGEGLOBAL(imagePath), path, size);

    return path;
}

RwChar *RwImageGetPath(void)
{
    return RWIMAGEGLOBAL(imagePath);
}

void _rwImageSwapPath(RwChar **path, RwInt32 *size)
{
    *path = RWIMAGEGLOBAL(imagePath);
    *size = RWIMAGEGLOBAL(imagePathSize);
    RWIMAGEGLOBAL(imagePath) = *path;
    RWIMAGEGLOBAL(imagePathSize) = *size;
}

RwImage *RwImageRead(const RwChar *imageName)
{
    const RwChar *lastSeparator;
    const RwChar *testSeparator;
    const RwChar *extender;

    lastSeparator = imageName;
    testSeparator = rwstrrchr(imageName, ':');
    if (testSeparator)
    {
        lastSeparator = testSeparator;
    }

    testSeparator = rwstrrchr(lastSeparator, '/');
    lastSeparator = testSeparator ? testSeparator : lastSeparator;

    testSeparator = rwstrrchr(lastSeparator, '\\');
    lastSeparator = testSeparator ? testSeparator : lastSeparator;

    extender = rwstrrchr(lastSeparator, '.');
    if (extender)
    {
        rwImageFormat *imageFormat = RWIMAGEGLOBAL(imageFormats);

        while (imageFormat)
        {
            if (!rwstrcmp(imageFormat->lcExtension, extender) || !rwstrcmp(imageFormat->ucExtension, extender))
            {
                if (imageFormat->readImage)
                {
                    imageReadData imageData;

                    imageData.readImage = imageFormat->readImage;
                    imageData.image = NULL;

                    ImagePathForAllFullNames(imageName, rwIMAGEREADPATHEXTRABYTES, ImageAttempRead, &imageData);

                    return imageData.image;
                }

                return NULL;
            }

            imageFormat = imageFormat->nextFormat;
        }
    }

    return NULL;
}

/* Compiled in the matching build, so that it and ImageGetScratchMem can be static. Android's order, the single-name
   case first and then the path loop: VC6 numbers a function's locals in the order of their first use (its parameters
   last to first ahead of them), and an add puts the higher-numbered operand first. With the loop first, fullname is
   used last and `fullname + pathElementLength` becomes a lea after the memcpy; with the single-name case first, fullname
   is used before pathElementLength, so the sum is `pathElementLength + fullname`, an add into pathElementLength's
   register inside the inlined memcpy, as in the original (sdkreg) */
static const RwChar *ImagePathForAllFullNames(const RwChar *filename, RwInt32 extraBytes, rwPathCallBack *callBack,
                                              void *data)
{
    RwInt32 pathsize;
    RwChar *fullname;
    RwChar *pathElement;

    pathElement = RWIMAGEGLOBAL(imagePath);

    /* PC returns filename where Android returns NULL, except when the scratch memory can't be had */
    if (_rwpathisabsolute(filename) || !pathElement || !pathElement[0])
    {
        pathsize = (RwInt32)rwstrlen(filename) + extraBytes;

        fullname = (RwChar *)ImageGetScratchMem(pathsize);
        if (!fullname)
        {
            return NULL;
        }

        rwstrcpy(fullname, filename);
        callBack(fullname, data);

        return filename;
    }

    while (pathElement && pathElement[0])
    {
        RwChar *nextPathElement;
        RwInt32 pathElementLength;

        /* searched twice (a leftover; both calls are in the original) */
        nextPathElement = rwstrchr(pathElement, ';');
        nextPathElement = rwstrchr(pathElement, ';');
        if (nextPathElement)
        {
            pathElementLength = (RwInt32)(nextPathElement - pathElement);
            nextPathElement++;
        }
        else
        {
            pathElementLength = (RwInt32)rwstrlen(pathElement);
        }

        pathsize = (RwInt32)rwstrlen(filename) + pathElementLength + extraBytes;

        fullname = (RwChar *)ImageGetScratchMem(pathsize);
        if (!fullname)
        {
            return NULL;
        }

        memcpy(fullname, pathElement, pathElementLength);
        rwstrcpy(&fullname[pathElementLength], filename);

        if (!callBack(fullname, data))
        {
            return filename;
        }

        pathElement = nextPathElement;
    }

    return filename;
}

static RwUInt8 *ImageGetScratchMem(RwInt32 size)
{
    if (size > RWIMAGEGLOBAL(scratchMemSize))
    {
        RwUInt8 *newBuf;

        if (RWIMAGEGLOBAL(scratchMem))
        {
            newBuf = (RwUInt8 *)RwRealloc(RWIMAGEGLOBAL(scratchMem), size,
                                          rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        }
        else
        {
            newBuf = (RwUInt8 *)RwMalloc(size, rwID_IMAGE | rwMEMHINTDUR_GLOBAL | rwMEMHINTFLAG_RESIZABLE);
        }

        if (!newBuf)
        {
            RWERRORCORE((E_RW_NOMEM, size));
            return NULL;
        }

        RWIMAGEGLOBAL(scratchMem) = newBuf;
        RWIMAGEGLOBAL(scratchMemSize) = size;
    }

    return RWIMAGEGLOBAL(scratchMem);
}

static RwChar *ImageAttempRead(RwChar *pathname, void *data)
{
    imageReadData *imageData = (imageReadData *)data;

    if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
    {
        imageData->image = imageData->readImage(pathname);
        if (imageData->image)
        {
            return NULL;
        }
    }

    return pathname;
}

const RwChar *RwImageFindFileType(const RwChar *imageName)
{
    RwChar *extender = NULL;

    ImagePathForAllFullNames(imageName, rwIMAGEFORMATEXTENSIONLENGTH, ImageDetermineExtender, &extender);

    return extender;
}

static RwChar *ImageDetermineExtender(RwChar *pathname, void *data)
{
    RwChar **extender = (RwChar **)data;
    rwImageFormat *imageFormat;
    RwChar *extPos;

    extPos = pathname + rwstrlen(pathname);
    imageFormat = RWIMAGEGLOBAL(imageFormats);

    while (imageFormat)
    {
        rwstrcpy(extPos, imageFormat->lcExtension);
        if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
        {
            *extender = imageFormat->lcExtension;
            return NULL;
        }

        rwstrcpy(extPos, imageFormat->ucExtension);
        if (RWSRCGLOBAL(fileFuncs).rwfexist(pathname))
        {
            *extender = imageFormat->ucExtension;
            return NULL;
        }

        imageFormat = imageFormat->nextFormat;
    }

    return pathname;
}

RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead imageRead,
                                  RwImageCallBackWrite imageWrite)
{
    RwChar lcExtension[rwIMAGEFORMATEXTENSIONLENGTH];
    rwImageFormat *imageFormat;
    rwImageFormat *newFormat;

    lcExtension[0] = '.';
    rwstrncpy(&lcExtension[1], extension, rwIMAGEFORMATEXTENSIONLENGTH - 2);
    lcExtension[rwIMAGEFORMATEXTENSIONLENGTH - 1] = '\0';
    rwstrlwr(lcExtension);

    imageFormat = RWIMAGEGLOBAL(imageFormats);
    newFormat = NULL;
    while (imageFormat && !newFormat)
    {
        if (!rwstrcmp(imageFormat->lcExtension, lcExtension))
        {
            newFormat = imageFormat;
        }
        else
        {
            imageFormat = imageFormat->nextFormat;
        }
    }

    if (!newFormat)
    {
        newFormat = (rwImageFormat *)RwFreeListAlloc(RWIMAGEGLOBAL(imageFormatFreeList),
                                                     rwID_IMAGEMODULE | rwMEMHINTDUR_EVENT);
        if (!newFormat)
        {
            return FALSE;
        }

        memcpy(newFormat->lcExtension, lcExtension, sizeof(lcExtension));

        newFormat->ucExtension[0] = '.';
        rwstrncpy(&newFormat->ucExtension[1], extension, rwIMAGEFORMATEXTENSIONLENGTH - 2);
        newFormat->ucExtension[rwIMAGEFORMATEXTENSIONLENGTH - 1] = '\0';
        rwstrupr(newFormat->ucExtension);

        newFormat->readImage = NULL;
        newFormat->writeImage = NULL;

        newFormat->nextFormat = RWIMAGEGLOBAL(imageFormats);
        RWIMAGEGLOBAL(imageFormats) = newFormat;
    }

    if (imageRead)
    {
        newFormat->readImage = imageRead;
    }

    if (imageWrite)
    {
        newFormat->writeImage = imageWrite;
    }

    return TRUE;
}

RwImage *RwImageWrite(RwImage *image, const RwChar *imageName)
{
    const RwChar *extender;

    extender = rwstrrchr(imageName, '.');
    if (extender)
    {
        rwImageFormat *format = RWIMAGEGLOBAL(imageFormats);

        while (format)
        {
            if (!rwstrcmp(format->lcExtension, extender) || !rwstrcmp(format->ucExtension, extender))
            {
                if (format->writeImage)
                {
                    return format->writeImage(image, imageName);
                }
            }

            format = format->nextFormat;
        }
    }

    return NULL;
}

RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskName)
{
    RwImage *image;

    image = RwImageRead(imageName);
    if (!image)
    {
        return NULL;
    }

    if (maskName && maskName[0])
    {
        RwImage *mask;

        mask = RwImageRead(maskName);
        if (!mask)
        {
            RwImageDestroy(image);
            return NULL;
        }

        if (!RwImageMakeMask(mask))
        {
            RwImageDestroy(image);
            RwImageDestroy(mask);
            return NULL;
        }

        if (!RwImageApplyMask(image, mask))
        {
            RwImageDestroy(image);
            RwImageDestroy(mask);
            return NULL;
        }

        RwImageDestroy(mask);
    }

    return image;
}

RwUInt32 RwRGBAToPixel(RwRGBA *rgbIn, RwInt32 rasterFormat)
{
    RwUInt32 pixelValue;

    RWSRCGLOBAL(stdFunc[rwSTANDARDRGBTOPIXEL])(&pixelValue, rgbIn, rasterFormat);

    return pixelValue;
}

/* VC6 keeps nInPixel in pixelValue's argument slot (docs/symptoms/2026-11-06-1628-renderwares-compiler-keeps-locals-in-
   argument-slots.md) */
RwRGBA *RwRGBASetFromPixel(RwRGBA *rgbOut, RwUInt32 pixelValue, RwInt32 rasterFormat)
{
    RwUInt32 nInPixel = pixelValue;

    RWSRCGLOBAL(stdFunc[rwSTANDARDPIXELTORGB])(rgbOut, &nInPixel, rasterFormat);

    return rgbOut;
}

static RwBool ImageStraightCopy(RwImage *ipDestin, const RwImage *ipSource)
{
    RwInt32 i;
    RwInt32 nSpanLength;
    const RwUInt8 *cpSrc;
    RwUInt8 *cpDst;

    /* PC tests and sizes the palette by the source's depth, where Android takes the destination's */
    if (ipDestin->palette && ipSource->palette && (ipSource->depth <= 8))
    {
        memcpy(ipDestin->palette, ipSource->palette, (1 << ipSource->depth) * sizeof(RwRGBA));
    }

    nSpanLength = ((ipDestin->depth + 7) >> 3) * ipDestin->width;
    cpSrc = ipSource->cpPixels;
    cpDst = ipDestin->cpPixels;
    for (i = 0; i < ipDestin->height; i++)
    {
        memcpy(cpDst, cpSrc, nSpanLength);
        cpDst += ipDestin->stride;
        cpSrc += ipSource->stride;
    }

    return TRUE;
}

static RwBool ImageConvertDepth(RwImage *ipDestin, const RwImage *ipSource)
{
    RwBool result = FALSE;
    RwInt32 i, j;
    RwInt32 width;
    RwInt32 height;
    RwUInt32 switchKey;
    RwUInt8 *cpDst;
    const RwRGBA *rpSrcPalette;
    const RwUInt8 *cpSrc;

    width = ipDestin->width;
    height = ipDestin->height;

    rpSrcPalette = ipSource->palette;

    cpSrc = ipSource->cpPixels;
    cpDst = ipDestin->cpPixels;

    /* The source's depth in the high byte, the destination's in the low one: 0x408 copies 4-bit indices into an 8-bit
       image (both keep one index per byte), 0x420 and 0x820 expand palettised pixels to 32-bit colours */
    switchKey = IMAGECOPYDEPTHS(ipSource->depth, ipDestin->depth);

    switch (switchKey)
    {
    case IMAGECOPYDEPTHS(4, 4):
    case IMAGECOPYDEPTHS(8, 8):
    case IMAGECOPYDEPTHS(32, 32):
        break;
    case IMAGECOPYDEPTHS(4, 8):
        for (i = 0; i < height; i++)
        {
            memcpy(cpDst, cpSrc, width);
            cpSrc += ipSource->stride;
            cpDst += ipDestin->stride;
        }
        break;
    case IMAGECOPYDEPTHS(4, 32):
    case IMAGECOPYDEPTHS(8, 32):
        for (i = 0; i < height; i++)
        {
            RwRGBA *rpDst = (RwRGBA *)cpDst;

            for (j = 0; j < width; j++)
            {
                rpDst[j] = rpSrcPalette[cpSrc[j]];
            }

            cpSrc += ipSource->stride;
            cpDst += ipDestin->stride;
        }
        break;
    default:
        RWERRORCORE((E_RW_INVIMAGEFORMAT));
        return result;
    }

    return TRUE;
}

RwImage *RwImageCopy(RwImage *destImage, const RwImage *sourceImage)
{
    /* PC tests ImageStraightCopy's result too (RwImageApplyMask's call of it, not inlined, is tested), where Android
       ignores it */
    if (destImage->depth == sourceImage->depth)
    {
        if (!ImageStraightCopy(destImage, sourceImage))
        {
            destImage = NULL;
        }
    }
    else
    {
        if (!ImageConvertDepth(destImage, sourceImage))
        {
            destImage = NULL;
        }
    }

    destImage->flags &= ~rwIMAGEGAMMACORRECTED;
    destImage->flags |= sourceImage->flags & rwIMAGEGAMMACORRECTED;

    return destImage;
}

RwInt32 RwImageRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                              RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    return _rwPluginRegistryAddPlugin(&imageTKList, size, pluginID, constructCB, destructCB, copyCB);
}

RwInt32 RwImageGetPluginOffset(RwUInt32 pluginID)
{
    return _rwPluginRegistryGetPluginOffset(&imageTKList, pluginID);
}

RwBool RwImageValidatePlugins(const RwImage *image)
{
    return TRUE;
}

RwInt32 RwImageStreamGetSize(const RwImage *image)
{
    RwUInt32 size = image->stride * image->height + sizeof(_rwImage) + rwCHUNKHEADERSIZE;

    if (image->depth <= 8)
    {
        size += (1 << image->depth) * sizeof(RwRGBA);
    }

    return size;
}

RwImage *RwImageStreamRead(RwStream *stream)
{
    RwImage *image;
    _rwImage imageDesc;
    RwUInt32 size;
    RwUInt32 version;
    RwInt32 newStride;

    if (!RwStreamFindChunk(stream, rwID_STRUCT, &size, &version))
    {
        return NULL;
    }

    RwStreamRead(stream, &imageDesc, sizeof(imageDesc));
    RwMemNative32(&imageDesc, sizeof(imageDesc));

    /* original bug: neither the image nor its pixels are checked before use */
    image = RwImageCreate(imageDesc.width, imageDesc.height, imageDesc.depth);
    RwImageAllocatePixels(image);

    newStride = image->stride;
    if (newStride == imageDesc.stride)
    {
        RwStreamRead(stream, image->cpPixels, image->height * newStride);
    }
    else
    {
        RwInt32 y;

        for (y = 0; y < imageDesc.height; y++)
        {
            if (newStride > imageDesc.stride)
            {
                RwStreamRead(stream, image->cpPixels + (y * newStride), imageDesc.stride);
            }
            else
            {
                RwStreamRead(stream, image->cpPixels + (y * newStride), newStride);
                RwStreamSkip(stream, imageDesc.stride - newStride);
            }
        }
    }

    if (image->depth <= 8)
    {
        RwStreamRead(stream, image->palette, (1 << image->depth) * sizeof(RwRGBA));
    }

    return image;
}

const RwImage *RwImageStreamWrite(const RwImage *image, RwStream *stream)
{
    _rwImage imageDesc;

    if (!RwStreamWriteChunkHeader(stream, rwID_IMAGE, RwImageStreamGetSize(image)))
    {
        return NULL;
    }

    if (!RwStreamWriteChunkHeader(stream, rwID_STRUCT, sizeof(imageDesc)))
    {
        return NULL;
    }

    imageDesc.width = image->width;
    imageDesc.height = image->height;
    imageDesc.depth = image->depth;
    imageDesc.stride = image->stride;
    RwMemLittleEndian32(&imageDesc, sizeof(imageDesc));
    RwStreamWrite(stream, &imageDesc, sizeof(imageDesc));

    RwStreamWrite(stream, image->cpPixels, image->height * image->stride);

    if (image->depth <= 8)
    {
        RwStreamWrite(stream, image->palette, (1 << image->depth) * sizeof(RwRGBA));
    }

    return image;
}

RwRGBA *RwRGBAGammaCorrect(RwRGBA *rgb)
{
    rgb->red = RWIMAGEGLOBAL(gammaTable)[rgb->red];
    rgb->green = RWIMAGEGLOBAL(gammaTable)[rgb->green];
    rgb->blue = RWIMAGEGLOBAL(gammaTable)[rgb->blue];

    return rgb;
}

RwImage *RwImageGammaCorrect(RwImage *image)
{
    switch (image->depth)
    {
    case 4:
    case 8:
    {
        RwRGBA *pal = image->palette;
        RwUInt32 palSize = 1 << image->depth;

        if (!pal)
        {
            RWERRORCORE((E_RW_NULLP));
            return NULL;
        }

        _rwImageGammaCorrectArrayOfRGBA(pal, pal, palSize);
        break;
    }
    case 32:
    {
        RwUInt8 *curLine = image->cpPixels;
        RwInt32 width = image->width;
        RwInt32 height = image->height;
        RwInt32 y;

        if (!curLine)
        {
            RWERRORCORE((E_RW_NULLP));
            return NULL;
        }

        for (y = 0; y < height; y++)
        {
            _rwImageGammaCorrectArrayOfRGBA((RwRGBA *)curLine, (RwRGBA *)curLine, width);
            curLine += image->stride;
        }
        break;
    }
    default:
    {
        RWERRORCORE((E_RW_INVIMAGEDEPTH));
        return NULL;
    }
    }

    image->flags |= rwIMAGEGAMMACORRECTED;

    return image;
}

RwReal RwImageGetGamma(void)
{
    return RWIMAGEGLOBAL(gammaVal);
}

/* The conversions are rwplcore.h's RwInt32FromRealMacro (int32fromreal's fnstcw, or ah, 0xc, fldcw, fistp), where
   Android casts */
RwBool RwImageSetGamma(RwReal gammaValue)
{
    RwReal nGammaExp;
    RwReal nGammaInv;
    RwInt32 i;

    RWIMAGEGLOBAL(gammaVal) = gammaValue;

    nGammaExp = gammaValue;
    nGammaInv = ((RwReal)1) / gammaValue;

    RWIMAGEGLOBAL(gammaTable)[0] = 0;
    RWIMAGEGLOBAL(invGammaTable)[0] = 0;

    for (i = 1; i < rwIMAGEGAMMATABLESIZE; i++)
    {
        RwReal nT = ((RwReal)i) / ((RwReal)255);
        RwReal scaled;
        RwInt32 quantize;

        scaled = (RwReal)pow(nT, nGammaInv) * ((RwReal)255);
        quantize = RwInt32FromRealMacro(scaled + ((RwReal)0.5));
        RWIMAGEGLOBAL(gammaTable)[i] = (RwUInt8)quantize;

        scaled = (RwReal)pow(nT, nGammaExp) * ((RwReal)255);
        quantize = RwInt32FromRealMacro(scaled + ((RwReal)0.5));
        RWIMAGEGLOBAL(invGammaTable)[i] = (RwUInt8)quantize;
    }

    return TRUE;
}

