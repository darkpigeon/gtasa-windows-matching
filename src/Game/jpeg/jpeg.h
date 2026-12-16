#pragma once

#include <rwcore.h>

#include "../Core/dma.h"
#include "jpeglib.h"

// Names Android's, not the original's (unconfirmed): fixed buffers and the copied scanline interval in jpeg.cpp.
#if defined(PLATFORM_PSP)
// the buffer each JPEG is written and read through a piece at a time (jpeg.cpp's buffer source and destination append
// or take one full buffer at a time): 16 KB on the PSP, 184 KB of fixed memory back (PC's 200 KB)
#define JPEG_BUFFER_SIZE (16 * 1024)
#else
#define JPEG_BUFFER_SIZE 204800
#endif
#define JPEG_SCANLINE_BUFFER_SIZE 2560
#define JPEG_CAPTURE_START_X 64
#define JPEG_CAPTURE_END_X 576

// the bytes of a pixel in the screen grab JPegCompressScreen hands libjpeg and in gJPegScanline: the game's libjpeg
// is built with RGB_PIXELSIZE 4 (thirdparty/patches/jpeg-6b/jmorecfg.h.patch), which jpeglib.h here doesn't declare
#define JPEG_BYTES_PER_PIXEL 4  // real name unknown

extern char **g_tmp_buffer;
extern unsigned int g_tmp_buffer_size;
extern unsigned int g_tmp_buffer_offset;
extern uint32 *pDst;

void InitSource(j_decompress_ptr cinfo);
void TermSource(j_decompress_ptr cinfo);
void BufferInitDestination(j_compress_ptr cinfo);
boolean BufferEmptyOutputBuffer(j_compress_ptr cinfo);
void BufferTermDestination(j_compress_ptr cinfo);
boolean BufferFillInputBuffer(j_decompress_ptr cinfo);
void BufferSkipInputData(j_decompress_ptr cinfo, long int numBytes);
boolean HDFillInputBuffer(j_decompress_ptr cinfo);
void HDSkipInputData(j_decompress_ptr cinfo, long int numBytes);
void InitDestination(j_compress_ptr cinfo);
boolean HDEmptyOutputBuffer(j_compress_ptr cinfo);
void HDTermDestination(j_compress_ptr cinfo);
void JPegCompressScreen(RwCamera *pCamera, jpeg_destination_mgr &dest_mgr);
bool CopyCameraRasterScanlineToTexture(RwRaster *pRaster, int32 scanline, uint32 start_x, uint32 end_x);
bool8 JPegDecompressToRaster(RwRaster *pRaster, jpeg_source_mgr &src_mgr);
void JPegCompressScreenToBuffer(RwCamera *pCamera, char **buffer, unsigned int *size);
bool8 JPegDecompressToVramFromBuffer(RwRaster *pRaster, char **buffer);
void JPegCompressScreenToFile(RwCamera *pCamera, const char *pFilename);
