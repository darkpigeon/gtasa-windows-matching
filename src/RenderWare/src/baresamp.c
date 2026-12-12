#include <rwcore.h>

/* The number left in this file is the 32 bits a pixel of the images it resamples in (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/baresamp.c#1 $";

/* The SDK's baresamp.obj (rwcore.lib, stamped 48 build 9044) has the same bytes as the game. Android's (baresamp.cpp) */

/* The fixed point conversions are rwplcore.h's RwFixedToInt, RwIntToFixed and RwFixedToReal (Android's own
   rwFIXEDTOREAL, without the bracket round the cast, moves one fmul under VC6; its rwFIXEDONE is the SDK's
   RwIntToFixed(1), as rpworld.h writes it) */

/* Both match against rwcore.lib's baresamp.obj (the game's bytes) once each one-row arm makes its own scale from the
   fixed point span again (`nScale = RwFixedToReal(end - start);`, where the drafts reused nArea), GetAvgPixel's nPos
   is initialised where it's declared (as GetSpan's is) and the conversions are rwplcore.h's macros. libGTASA's
   DWARF gives nScale nArea's value at the start of the one-row arms (rwline2). Before that, VC6 kept nArea on the x87
   stack through GetSpan's else arm and RwImageResample copied it once per pixel instead of the original's two copies
   (rwsched, rw6a, rwp2a, free3, rwline). */
static void ImageResampleGetSpan(const RwImage *_image, RwFixed _nStartX, RwFixed _nEndX, RwFixed _nY,
                                 RwRGBAReal *_rrpCol)
{
    RwReal nArea;
    RwReal nScale;
    RwRGBA *rpSpan;

    nArea = RwFixedToReal(_nEndX - _nStartX);
    rpSpan = ((RwRGBA *)(_image->cpPixels + (RwFixedToInt(_nY) * _image->stride))) + RwFixedToInt(_nStartX);

    if (RwFixedToInt(_nStartX) == RwFixedToInt(_nEndX))
    {
        RwRGBARealFromRwRGBA(_rrpCol, rpSpan);
        nScale = RwFixedToReal(_nEndX - _nStartX);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);
    }
    else
    {
        RwRGBAReal rrAdd;
        RwFixed nPos = RwIntToFixed(RwFixedToInt(_nStartX)) + RwIntToFixed(1);

        RwRGBARealFromRwRGBA(_rrpCol, rpSpan);
        nScale = RwFixedToReal(nPos - _nStartX);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);

        rpSpan++;
        while (RwFixedToInt(nPos) != RwFixedToInt(_nEndX))
        {
            RwRGBARealFromRwRGBA(&rrAdd, rpSpan);
            RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
            rpSpan++;
            nPos += RwIntToFixed(1);
        }

        RwRGBARealFromRwRGBA(&rrAdd, rpSpan);
        nScale = RwFixedToReal(_nEndX - nPos);
        RwRGBARealScale(&rrAdd, &rrAdd, nScale);
        RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
    }

    nScale = ((RwReal)1) / nArea;
    RwRGBARealScale(_rrpCol, _rrpCol, nScale);
}

/* the original inlines this into RwImageResample, and it has no address of its own (VC6 does so by itself) */
static void ImageResampleGetAvgPixel(const RwImage *_image, RwFixed _nXStart, RwFixed _nXEnd, RwFixed _nYStart,
                                     RwFixed __nYEnd, RwRGBAReal *_rrpCol)
{
    RwReal nArea;
    RwReal nScale;

    nArea = RwFixedToReal(__nYEnd - _nYStart);

    if (RwFixedToInt(_nYStart) == RwFixedToInt(__nYEnd))
    {
        ImageResampleGetSpan(_image, _nXStart, _nXEnd, _nYStart, _rrpCol);
        nScale = RwFixedToReal(__nYEnd - _nYStart);
        RwRGBARealScale(_rrpCol, _rrpCol, nScale);
    }
    else
    {
        RwRGBAReal rrAdd;
        RwFixed nPos = RwIntToFixed(RwFixedToInt(_nYStart)) + RwIntToFixed(1);

        ImageResampleGetSpan(_image, _nXStart, _nXEnd, _nYStart, _rrpCol);
        RwRGBARealScale(_rrpCol, _rrpCol, RwFixedToReal(nPos - _nYStart));

        while (RwFixedToInt(nPos) != RwFixedToInt(__nYEnd))
        {
            ImageResampleGetSpan(_image, _nXStart, _nXEnd, nPos, &rrAdd);
            RwRGBARealAdd(_rrpCol, &rrAdd, _rrpCol);

            nPos += RwIntToFixed(1);
        }

        ImageResampleGetSpan(_image, _nXStart, _nXEnd, nPos, &rrAdd);
        nScale = RwFixedToReal(__nYEnd - nPos);
        RwRGBARealScale(&rrAdd, &rrAdd, nScale);
        RwRGBARealAdd(_rrpCol, _rrpCol, &rrAdd);
    }

    nScale = ((RwReal)1) / nArea;
    RwRGBARealScale(_rrpCol, _rrpCol, nScale);
}

RwImage *RwImageResample(RwImage *dstImage, const RwImage *srcImage)
{
    RwInt32 nX, nY;
    RwFixed nXPos;
    RwFixed nXDelta;
    RwFixed nYPos;
    RwFixed nYDelta;
    RwInt32 dstWidth, dstHeight;
    RwInt32 srcWidth, srcHeight;

    dstWidth = dstImage->width;
    dstHeight = dstImage->height;
    srcWidth = srcImage->width;
    srcHeight = srcImage->height;

    dstImage->flags |= (srcImage->flags & rwIMAGEGAMMACORRECTED);

    /* rwplcore.h's RwRealToFixed (int32fromreal), where Android casts */
    nXDelta = RwRealToFixed((RwReal)srcWidth / (RwReal)dstWidth);
    nYDelta = RwRealToFixed((RwReal)srcHeight / (RwReal)dstHeight);

    nYPos = 0;
    for (nY = 0; nY < dstHeight; nY++)
    {
        RwRGBA *const rpDstSpan = (RwRGBA *)((dstImage->stride * nY) + dstImage->cpPixels);

        nXPos = 0;
        for (nX = 0; nX < dstWidth; nX++)
        {
            RwRGBAReal rrCol;

            ImageResampleGetAvgPixel(srcImage, nXPos, nXPos + nXDelta - 1, nYPos, nYPos + nYDelta - 1, &rrCol);

            /* rwplcore.h's macro, whose RwInt32FromRealMacro is int32fromreal's fistp, where Android casts */
            RwRGBAFromRwRGBAReal(&rpDstSpan[nX], &rrCol);

            nXPos += nXDelta;
        }

        nYPos += nYDelta;
    }

    return dstImage;
}

RwImage *RwImageCreateResample(const RwImage *srcImage, RwInt32 width, RwInt32 height)
{
    RwImage *dstImage;

    dstImage = RwImageCreate(width, height, 32);
    if (!dstImage)
    {
        return NULL;
    }

    if (!RwImageAllocatePixels(dstImage))
    {
        RwImageDestroy(dstImage);
        return NULL;
    }

    if (srcImage->depth != 32)
    {
        RwImage *ipUse;

        ipUse = RwImageCreate(srcImage->width, srcImage->height, 32);
        if (!ipUse)
        {
            RwImageFreePixels(dstImage);
            RwImageDestroy(dstImage);
            return NULL;
        }

        if (!RwImageAllocatePixels(ipUse))
        {
            RwImageDestroy(ipUse);
            RwImageFreePixels(dstImage);
            RwImageDestroy(dstImage);
            return NULL;
        }

        RwImageCopy(ipUse, srcImage);
        if (!RwImageResample(dstImage, ipUse))
        {
            RwImageFreePixels(ipUse);
            RwImageDestroy(ipUse);
            RwImageFreePixels(dstImage);
            RwImageDestroy(dstImage);
            return NULL;
        }

        RwImageFreePixels(ipUse);
        RwImageDestroy(ipUse);
    }
    else
    {
        if (!RwImageResample(dstImage, srcImage))
        {
            RwImageFreePixels(dstImage);
            RwImageDestroy(dstImage);
            return NULL;
        }
    }

    return dstImage;
}
