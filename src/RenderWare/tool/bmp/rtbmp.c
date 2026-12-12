#include <string.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtbmp.h>
/* RWERROR: rpdbgerr.h's release one, with the BMP toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/bmp/rtbmp.c#1 $";

/* The BMP toolkit (the SDK's tool/bmp/rtbmp.obj in rtbmp.lib, which has the game's bytes). PC's toolkit isn't Android's:
   it writes 4- and 8-bit images with their palette, and reads 32-bit images and compressed 24-bit ones uncompressed,
   so the bodies come from the asm, and the names from Android and from rtbmp.obj's symbols. */

typedef struct RwBmpHeader RwBmpHeader;

struct RwBmpHeader
{
    RwUInt8 caDummy[2];
    RwInt32 nFileSize;
    RwInt16 nResv1;
    RwInt16 nResv2;
    RwInt32 nOffset;
    RwInt32 nHeadSize;
    RwInt32 width;
    RwInt32 height;
    RwInt16 nPlanes;
    RwInt16 nBitsPixel;
    RwInt32 nCompress;
    RwInt32 nSize;
    RwInt32 nPixMeterX;
    RwInt32 nPixMeterY;
    RwInt32 nColsUsed;
    RwInt32 nImportantCols;
};

#define BMPFILEHEADERSIZE 14
#define BMPINFOHEADERSIZE 40 /* a Windows BITMAPINFOHEADER: 4-byte palette entries */

/* names ours, not the original's (unconfirmed) */
#define BMPCOREHEADERSIZE 12 /* an OS/2 BITMAPCOREHEADER: 16-bit fields, 3-byte palette entries */
#define BMPMAGIC 0x4d42      /* "BM", read as a little-endian word */

/* the read's buffer for the info header and the palette: the largest palette, 256 entries of 4 bytes */
#define BMPCLUTBUFFERSIZE 1024 /* real name unknown */
/* what RtBMPImageRead reads after the marker's 4 bytes: the rest of the file header and the info header's size */
#define BMPHEADERREADSIZE 14 /* real name unknown */

/* the info header's compression (Windows' BI_RGB, BI_RLE8 and BI_RLE4) */
#define BMPCOMPRESSNONE 0 /* real name unknown */
#define BMPCOMPRESSRLE8 1 /* real name unknown */
#define BMPCOMPRESSRLE4 2 /* real name unknown */

/* an RLE8 escape's second byte: the end of a line, the end of the image, a move (above that, a literal run) */
#define BMPRLEENDOFLINE 0 /* real name unknown */
#define BMPRLEENDOFBITMAP 1 /* real name unknown */
#define BMPRLEDELTA 2 /* real name unknown */

/* the headers' fields, as offsets in caClutBuffer: first the file header, read into it from its byte 2 (bfOffBits and
   the info header's biSize), then the info header from after its 4-byte size (a BITMAPINFOHEADER's biWidth, biHeight,
   biBitCount, biCompression and biClrUsed, or an OS/2 BITMAPCOREHEADER's 16-bit bcWidth, bcHeight and bcBitCount) */
#define BMPFILEOFFBITSOFFSET 8 /* real name unknown */
#define BMPFILEHEADSIZEOFFSET 12 /* real name unknown */
#define BMPHEADSIZEFIELDSIZE 4 /* real name unknown */
#define BMPINFOWIDTHOFFSET 0 /* real name unknown */
#define BMPINFOHEIGHTOFFSET 4 /* real name unknown */
#define BMPINFOBITSPIXELOFFSET 10 /* real name unknown */
#define BMPINFOCOMPRESSOFFSET 12 /* real name unknown */
#define BMPINFOCOLSUSEDOFFSET 28 /* real name unknown */
#define BMPCOREWIDTHOFFSET 0 /* real name unknown */
#define BMPCOREHEIGHTOFFSET 2 /* real name unknown */
#define BMPCOREBITSPIXELOFFSET 6 /* real name unknown */

/* The bare numbers below (#4452) are the format's own: palette entries of 3 or 4 bytes stored blue, green, red, rows
   padded to 4 bytes (`+ 3) & ~3`, `+ 31) & ~31`), bits and image depths (1, 4, 8, 15, 16, 24, 32) and the shifts that
   take pixels out of a byte (7 for 1-bit, 4 and the 15 mask for 4-bit). BMPImageSetSpan's cases key on the file's
   depth times 256 plus the image's */
static RwBool BMPImageSetSpan(RwImage *image, RwInt32 y, RwUInt8 *cpSpan, RwInt32 depth, RwBool bRGB);
static RwInt32 BMPWriteRow(RwStream *stream, RwImage *image, RwInt32 y, RwInt32 depth, RwUInt8 *buffer);

/* The SDK's rtbmp.obj (48 build 9044) has the game's bytes. The header is read field by field, not with Android's
 * memcpy: the original copies only the fields it uses. Two more places differ from Android's, as the code shows
 * (rw4, 2026-11-13): each palette arm adds its size to the position for itself, right after its read (two
 * `add ecx, edi` with their stores, and no `size` kept across the arms, which was the frame's extra slot); and the
 * escape's second byte is tested with an if chain (`test al, al`, `cmp al, 1`), where a switch widens it and
 * subtracts. With the chain VC6 also lays the last free and close out behind the run length arm, as the original has
 * them. */
RwImage *RtBMPImageRead(const RwChar *imageName)
{
    RwStream *stream;

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, imageName);
    if (stream)
    {
        RwUInt32 marker;
        RwImage *image;
        RwBmpHeader bhHeader;
        RwUInt8 caClutBuffer[BMPCLUTBUFFERSIZE];
        RwInt32 position;
        RwInt32 stride;
        RwUInt8 *scanLineBuf;
        RwInt32 nX, y;
        RwUInt32 size;
        RwUInt32 targetDepth;

        if (RwStreamRead(stream, &marker, sizeof(marker)) != sizeof(marker))
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        (void)RwMemNative32(&marker, sizeof(marker));

        if ((marker & 0xffff) != BMPMAGIC)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (RwStreamRead(stream, &caClutBuffer[2], BMPHEADERREADSIZE) != BMPHEADERREADSIZE)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        bhHeader.nOffset = *(RwInt32 *)&caClutBuffer[BMPFILEOFFBITSOFFSET];
        bhHeader.nHeadSize = *(RwInt32 *)&caClutBuffer[BMPFILEHEADSIZEOFFSET];
        position = sizeof(marker) + BMPHEADERREADSIZE;

        size = bhHeader.nHeadSize - BMPHEADSIZEFIELDSIZE;
        if (RwStreamRead(stream, caClutBuffer, size) != size)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        position += size;

        if (bhHeader.nHeadSize == BMPCOREHEADERSIZE)
        {
            bhHeader.width = *(RwInt16 *)&caClutBuffer[BMPCOREWIDTHOFFSET];
            bhHeader.height = *(RwInt16 *)&caClutBuffer[BMPCOREHEIGHTOFFSET];
            bhHeader.nBitsPixel = *(RwInt16 *)&caClutBuffer[BMPCOREBITSPIXELOFFSET];
            bhHeader.nCompress = 0;
            bhHeader.nColsUsed = 0;
        }
        else
        {
            bhHeader.width = *(RwInt32 *)&caClutBuffer[BMPINFOWIDTHOFFSET];
            bhHeader.height = *(RwInt32 *)&caClutBuffer[BMPINFOHEIGHTOFFSET];
            bhHeader.nBitsPixel = *(RwInt16 *)&caClutBuffer[BMPINFOBITSPIXELOFFSET];
            bhHeader.nCompress = *(RwInt32 *)&caClutBuffer[BMPINFOCOMPRESSOFFSET];
            bhHeader.nColsUsed = *(RwInt32 *)&caClutBuffer[BMPINFOCOLSUSEDOFFSET];

            if (bhHeader.nCompress == BMPCOMPRESSRLE4)
            {
                RWERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }
        }

        if (bhHeader.nColsUsed <= 0 || bhHeader.nColsUsed > (1 << bhHeader.nBitsPixel))
        {
            bhHeader.nColsUsed = 1 << bhHeader.nBitsPixel;
        }

        switch (bhHeader.nBitsPixel)
        {
        case 1:
        case 4:
            targetDepth = 4;
            break;
        case 8:
            targetDepth = 8;
            break;
        default:
            targetDepth = 32;
            break;
        }

        image = RwImageCreate(bhHeader.width, bhHeader.height, targetDepth);
        if (!image)
        {
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (!RwImageAllocatePixels(image))
        {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (bhHeader.nBitsPixel <= 8)
        {
            RwRGBA *rpPal = image->palette;

            if (bhHeader.nHeadSize == BMPCOREHEADERSIZE)
            {
                size = 3 * bhHeader.nColsUsed;
                if (RwStreamRead(stream, caClutBuffer, size) != size)
                {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                position += size;

                for (nX = 0; nX < bhHeader.nColsUsed; nX++)
                {
                    rpPal[nX].red = caClutBuffer[nX * 3 + 2];
                    rpPal[nX].green = caClutBuffer[nX * 3 + 1];
                    rpPal[nX].blue = caClutBuffer[nX * 3 + 0];
                    rpPal[nX].alpha = 0xff;
                }
            }
            else if (bhHeader.nHeadSize == BMPINFOHEADERSIZE)
            {
                size = 4 * bhHeader.nColsUsed;
                if (RwStreamRead(stream, caClutBuffer, size) != size)
                {
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                position += size;

                for (nX = 0; nX < bhHeader.nColsUsed; nX++)
                {
                    rpPal[nX].red = caClutBuffer[nX * 4 + 2];
                    rpPal[nX].green = caClutBuffer[nX * 4 + 1];
                    rpPal[nX].blue = caClutBuffer[nX * 4 + 0];
                    rpPal[nX].alpha = 0xff;
                }
            }
            else
            {
                RWERROR((E_RW_INVIMAGEFORMAT));
                RwStreamClose(stream, NULL);
                return NULL;
            }
        }

        if (!RwStreamSkip(stream, bhHeader.nOffset - position))
        {
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        stride = (bhHeader.nBitsPixel * bhHeader.width + 7) / 8;
        stride = (stride + 3) & ~3;

        scanLineBuf = (RwUInt8 *)RwMalloc(((bhHeader.width + 7) & ~7) * ((bhHeader.nBitsPixel + 7) / 8),
                                          rwMEMHINTDUR_FUNCTION);
        if (!scanLineBuf)
        {
            RWERROR((E_RW_NOMEM, ((bhHeader.width + 7) & ~7) * ((bhHeader.nBitsPixel + 7) / 8)));
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        if (bhHeader.nCompress == BMPCOMPRESSNONE || bhHeader.nBitsPixel == 24 || bhHeader.nBitsPixel == 32)
        {
            for (y = 0; y < bhHeader.height; y++)
            {
                if (RwStreamRead(stream, scanLineBuf, stride) != (RwUInt32)stride)
                {
                    RwFree(scanLineBuf);
                    RwImageDestroy(image);
                    RwStreamClose(stream, NULL);
                    return NULL;
                }

                BMPImageSetSpan(image, bhHeader.height - 1 - y, scanLineBuf, bhHeader.nBitsPixel, FALSE);
            }
        }
        else if (bhHeader.nCompress == BMPCOMPRESSRLE8)
        {
            for (y = 0; y < bhHeader.height; y++)
            {
                RwBool bEofLine = FALSE;

                nX = 0;

                while (!bEofLine)
                {
                    RwUInt8 caValues[2];

                    if (RwStreamRead(stream, caValues, 2) != 2)
                    {
                        RwFree(scanLineBuf);
                        RwImageDestroy(image);
                        RwStreamClose(stream, NULL);
                        return NULL;
                    }

                    if (caValues[0])
                    {
                        memset(&scanLineBuf[nX], caValues[1], caValues[0]);
                        nX += caValues[0];
                    }
                    else if (caValues[1] > BMPRLEDELTA)
                    {
                        size = caValues[1];
                        if (RwStreamRead(stream, &scanLineBuf[nX], size) != size)
                        {
                            RwFree(scanLineBuf);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }

                        nX += caValues[1];

                        if (caValues[1] & 1)
                        {
                            if (RwStreamRead(stream, caValues, 1) != 1)
                            {
                                RwFree(scanLineBuf);
                                RwImageDestroy(image);
                                RwStreamClose(stream, NULL);
                                return NULL;
                            }
                        }
                    }
                    else
                    {
                        if (caValues[1] == BMPRLEENDOFLINE)
                        {
                            bEofLine = TRUE;
                        }
                        else if (caValues[1] == BMPRLEENDOFBITMAP)
                        {
                            bEofLine = TRUE;
                            y = bhHeader.height - 1;
                        }
                        else
                        {
                            RwFree(scanLineBuf);
                            RwImageDestroy(image);
                            RwStreamClose(stream, NULL);
                            return NULL;
                        }
                    }
                }

                BMPImageSetSpan(image, bhHeader.height - 1 - y, scanLineBuf, bhHeader.nBitsPixel, TRUE);
            }
        }
        else
        {
            RWERROR((E_RW_INVIMAGEFORMAT));
            RwFree(scanLineBuf);
            RwImageDestroy(image);
            RwStreamClose(stream, NULL);
            return NULL;
        }

        RwFree(scanLineBuf);

        RwStreamClose(stream, NULL);

        return image;
    }

    return NULL;
}

static RwBool BMPImageSetSpan(RwImage *image, RwInt32 y, RwUInt8 *cpSpan, RwInt32 depth, RwBool bRGB)
{
    RwUInt8 cCur;
    RwInt32 shift;
    RwRGBA *rpPal;
    RwInt32 i;
    RwInt32 j;
    RwUInt32 switchKey;
    RwUInt8 *cpDestin;
    RwRGBA *rpDestin;

    rpPal = image->palette;
    i = image->width;
    cpDestin = image->cpPixels + y * image->stride;
    rpDestin = (RwRGBA *)cpDestin;

    switchKey = (depth << 8) | image->depth;
    switch (switchKey)
    {
    case (1 << 8) | 4:
    case (1 << 8) | 8:
        shift = 7;
        cCur = *cpSpan++;
        while (i--)
        {
            *cpDestin++ = (cCur >> shift) & 1;
            if (--shift < 0)
            {
                shift = 7;
                cCur = *cpSpan++;
            }
        }
        break;
    case (4 << 8) | 4:
    case (4 << 8) | 8:
        shift = 4;
        cCur = *cpSpan++;
        while (i--)
        {
            *cpDestin++ = (cCur >> shift) & 15;
            if ((shift -= 4) < 0)
            {
                shift = 4;
                cCur = *cpSpan++;
            }
        }
        break;
    case (8 << 8) | 8:
        memcpy(cpDestin, cpSpan, i);
        break;
    case (1 << 8) | 32:
        shift = 7;
        cCur = *cpSpan++;
        while (i--)
        {
            *rpDestin++ = rpPal[(cCur >> shift) & 1];
            if (--shift < 0)
            {
                shift = 7;
                cCur = *cpSpan++;
            }
        }
        break;
    case (4 << 8) | 32:
        shift = 4;
        cCur = *cpSpan++;
        while (i--)
        {
            *rpDestin++ = rpPal[(cCur >> shift) & 15];
            if ((shift -= 4) < 0)
            {
                shift = 4;
                cCur = *cpSpan++;
            }
        }
        break;
    case (8 << 8) | 32:
        while (i--)
        {
            *rpDestin++ = rpPal[*cpSpan++];
        }
        break;
    case (15 << 8) | 32:
        /* 5:5:5 pixels, each channel's 5 bits as the top of a byte */
        while (i--)
        {
            j = *(RwUInt16 *)cpSpan;
            cpSpan += 2;

            rpDestin->red = (RwUInt8)((j >> 7) & 0xf8);
            rpDestin->green = (RwUInt8)((j >> 2) & 0xf8);
            rpDestin->blue = (RwUInt8)(j << 3);
            rpDestin->alpha = 0xff;
            rpDestin++;
        }
        break;
    case (16 << 8) | 32:
        /* 5:6:5 pixels */
        while (i--)
        {
            j = *(RwUInt16 *)cpSpan;
            cpSpan += 2;

            rpDestin->red = (RwUInt8)((j >> 8) & 0xf8);
            rpDestin->green = (RwUInt8)((j >> 3) & 0xfc);
            rpDestin->blue = (RwUInt8)(j << 3);
            rpDestin->alpha = 0xff;
            rpDestin++;
        }
        break;
    case (24 << 8) | 32:
        if (bRGB)
        {
            while (i--)
            {
                rpDestin->red = *cpSpan++;
                rpDestin->green = *cpSpan++;
                rpDestin->blue = *cpSpan++;
                rpDestin->alpha = 0xff;
                rpDestin++;
            }
        }
        else
        {
            while (i--)
            {
                rpDestin->blue = *cpSpan++;
                rpDestin->green = *cpSpan++;
                rpDestin->red = *cpSpan++;
                rpDestin->alpha = 0xff;
                rpDestin++;
            }
        }
        break;
    case (32 << 8) | 32:
        while (i--)
        {
            rpDestin->red = *cpSpan++;
            rpDestin->green = *cpSpan++;
            rpDestin->blue = *cpSpan++;
            rpDestin->alpha = 0xff;
            rpDestin++;
            cpSpan++;
        }
        break;
    default:
        RWERROR((E_RW_INVIMAGEDEPTH));
        return FALSE;
    }

    return TRUE;
}

/* the palette's size in the file: 4-byte entries for a 4- or 8-bit image, none for a 24-bit one */
#define BMPLENPALETTE(_depth) (((_depth) <= 8) ? (1 << (_depth)) * 4 : 0)

/* Android's BMPWriteFileHeader and BMPWriteInfoHeader with PC's arguments (PC writes a 4- or 8-bit image with its
 * palette, which Android's toolkit doesn't), a local for each field. VC6 inlines both into RtBMPImageWrite, gives the
 * second one's first locals the first one's slots, and keeps 'B', 'M', the palette pointer and one palette entry in the
 * arguments' slots, as the original does. */
static RwInt32 BMPWriteFileHeader(RwStream *stream, RwImage *image, RwUInt32 depth)
{
    RwUInt8 typeB;
    RwUInt8 typeM;
    RwUInt32 fileSize;
    RwInt16 reserved1;
    RwInt16 reserved2;
    RwUInt32 offBits;

    typeB = 'B';
    RwStreamWrite(stream, &typeB, sizeof(typeB));
    typeM = 'M';
    RwStreamWrite(stream, &typeM, sizeof(typeM));
    fileSize = BMPFILEHEADERSIZE + BMPINFOHEADERSIZE + BMPLENPALETTE(depth) +
               (((image->width * depth + 31) & ~31) / 8) * image->height;
    RwStreamWriteInt32(stream, (RwInt32 *)&fileSize, sizeof(fileSize));
    reserved1 = 0;
    RwStreamWriteInt16(stream, &reserved1, sizeof(reserved1));
    reserved2 = 0;
    RwStreamWriteInt16(stream, &reserved2, sizeof(reserved2));
    offBits = BMPFILEHEADERSIZE + BMPINFOHEADERSIZE + BMPLENPALETTE(depth);
    RwStreamWriteInt32(stream, (RwInt32 *)&offBits, sizeof(offBits));

    return 0;
}

static RwInt32 BMPWriteInfoHeader(RwStream *stream, RwImage *image, RwUInt32 depth)
{
    RwUInt8 quad[4];
    RwUInt32 headerSize;
    RwUInt32 width;
    RwUInt32 height;
    RwInt16 planes;
    RwInt16 bitCount;
    RwUInt32 compression;
    RwUInt32 sizeImage;
    RwUInt32 xPelsPerMeter;
    RwUInt32 yPelsPerMeter;
    RwUInt32 clrUsed;
    RwUInt32 clrImportant;

    headerSize = BMPINFOHEADERSIZE;
    RwStreamWriteInt32(stream, (RwInt32 *)&headerSize, sizeof(headerSize));
    width = image->width;
    RwStreamWriteInt32(stream, (RwInt32 *)&width, sizeof(width));
    height = image->height;
    RwStreamWriteInt32(stream, (RwInt32 *)&height, sizeof(height));
    planes = 1;
    RwStreamWriteInt16(stream, &planes, sizeof(planes));
    bitCount = depth;
    RwStreamWriteInt16(stream, &bitCount, sizeof(bitCount));
    compression = BMPCOMPRESSNONE;
    RwStreamWriteInt32(stream, (RwInt32 *)&compression, sizeof(compression));
    sizeImage = 0;
    RwStreamWriteInt32(stream, (RwInt32 *)&sizeImage, sizeof(sizeImage));
    xPelsPerMeter = 0;
    RwStreamWriteInt32(stream, (RwInt32 *)&xPelsPerMeter, sizeof(xPelsPerMeter));
    yPelsPerMeter = 0;
    RwStreamWriteInt32(stream, (RwInt32 *)&yPelsPerMeter, sizeof(yPelsPerMeter));

    if (depth <= 8)
    {
        RwInt32 numColors = 1 << depth;
        RwRGBA *rpPal = image->palette;
        RwInt32 i;

        clrUsed = numColors;
        RwStreamWriteInt32(stream, (RwInt32 *)&clrUsed, sizeof(clrUsed));
        clrImportant = numColors;
        RwStreamWriteInt32(stream, (RwInt32 *)&clrImportant, sizeof(clrImportant));

        for (i = 0; i < numColors; i++)
        {
            quad[0] = rpPal[i].blue;
            quad[1] = rpPal[i].green;
            quad[2] = rpPal[i].red;
            quad[3] = 0xff;
            RwStreamWrite(stream, quad, sizeof(quad));
        }
    }
    else
    {
        RwUInt32 noClrUsed;
        RwUInt32 noClrImportant;

        noClrUsed = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&noClrUsed, sizeof(noClrUsed));
        noClrImportant = 0;
        RwStreamWriteInt32(stream, (RwInt32 *)&noClrImportant, sizeof(noClrImportant));
    }

    return 0;
}

/* Android's call tree, RtBMPImageWrite -> BMPEncode -> header writers and BMPWriteBits -> BMPWriteRow, all static as in
 * Android and the SDK's rtbmp.obj (whose only copies are RtBMPImageWrite and BMPWriteRow). VC6 expands BMPEncode, the
 * header writers and BMPWriteBits into RtBMPImageWrite, and BMPWriteRow (342 nodes) is left to a budget of
 * (1000 - BMPEncode - the header writers - BMPWriteBits) / 1, so it stays a call as in the original only with all of
 * Android's statements in those four (their `return 0;`s and the nbyte locals: 337 left, where BMPWriteRow needs 342) */
static RwInt32 BMPWriteBits(RwStream *stream, RwImage *image, RwUInt32 depth)
{
    RwInt32 y;
    RwInt32 nbyte;
    RwUInt8 *buffer;

    nbyte = 0;
    /* the rows, bottom-up */
    buffer = (RwUInt8 *)RwMalloc(image->width * 3, rwMEMHINTDUR_FUNCTION);

    for (y = image->height - 1; y >= 0; y--)
    {
        RwInt32 rc; /* unused, as in Android (the DWARF gives it no value) */

        BMPWriteRow(stream, image, y, depth, buffer);
    }

    RwFree(buffer);

    return 0;
}

static void BMPEncode(RwStream *stream, RwImage *image, RwUInt32 depth)
{
    RwUInt32 nbyte = 0;

    BMPWriteFileHeader(stream, image, depth);
    BMPWriteInfoHeader(stream, image, depth);
    /* the bytes written so far, which nothing reads (Android's, after libGTASA's DWARF: nbyte 0, then 54) */
    nbyte += BMPFILEHEADERSIZE + BMPINFOHEADERSIZE;

    BMPWriteBits(stream, image, depth);
}

RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName)
{
    RwStream *stream;

    stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, imageName);
    if (stream)
    {
        RwUInt32 depth = 24;

        if (image->palette)
        {
            depth = image->depth;
        }

        BMPEncode(stream, image, depth);

        RwStreamClose(stream, NULL);

        return image;
    }

    return NULL;
}

static RwInt32 BMPWriteRow(RwStream *stream, RwImage *image, RwInt32 y, RwInt32 depth, RwUInt8 *buffer)
{
    RwInt32 nbyte;
    RwInt32 x;

    if (depth == 4)
    {
        RwUInt8 *cpSource = image->cpPixels + y * image->stride;

        for (x = 0; x < image->width; x += 2)
        {
            buffer[x >> 1] = (cpSource[x] << 4) | cpSource[x + 1];
        }
        nbyte = image->width >> 1;
    }
    else if (depth == 8)
    {
        RwUInt8 *cpSource = image->cpPixels + y * image->stride;

        memcpy(buffer, cpSource, image->width);
        nbyte = image->width;
    }
    else
    {
        RwUInt8 *cpSource = image->cpPixels + y * image->stride;

        for (x = 0; x < image->width; x++)
        {
            buffer[x * 3 + 2] = cpSource[x * 4 + 0];
            buffer[x * 3 + 1] = cpSource[x * 4 + 1];
            buffer[x * 3 + 0] = cpSource[x * 4 + 2];
        }
        nbyte = image->width * 3;
    }

    RwStreamWrite(stream, buffer, nbyte);

    while (nbyte & 3)
    {
        RwUInt8 zero = 0;

        RwStreamWrite(stream, &zero, sizeof(zero));
        nbyte++;
    }

    return nbyte;
}
