/* Direct3D 9 first, so that rwcore.h gives the driver's state-caching macros */
#include <d3d9.h>
#include <stdint.h>
#include "d3d9raster.h"

#include <string.h>

#include "../../src/plcore/baerr.h"

/* A DDS file's pixel format (DDPIXELFORMAT's layout, 0x20 bytes). The SDK object has the ten below ahead of rcsid in
   its .rdata (887bd0), with these names and values, and nothing reads them; the type's and the fields' names are ours
   (real names unknown) */
typedef struct DDSPixelFormat DDSPixelFormat;
struct DDSPixelFormat
{
    RwUInt32 size;
    RwUInt32 flags; /* 0x4 a FourCC, 0x40 RGB, 0x1 alpha */
    RwUInt32 fourCC;
    RwUInt32 rgbBitCount;
    RwUInt32 rBitMask;
    RwUInt32 gBitMask;
    RwUInt32 bBitMask;
    RwUInt32 aBitMask;
};

const DDSPixelFormat DDSPF_DXT1 = {sizeof(DDSPixelFormat), 0x4, MAKEFOURCC('D', 'X', 'T', '1'), 0, 0, 0, 0, 0};
const DDSPixelFormat DDSPF_DXT2 = {sizeof(DDSPixelFormat), 0x4, MAKEFOURCC('D', 'X', 'T', '2'), 0, 0, 0, 0, 0};
const DDSPixelFormat DDSPF_DXT3 = {sizeof(DDSPixelFormat), 0x4, MAKEFOURCC('D', 'X', 'T', '3'), 0, 0, 0, 0, 0};
const DDSPixelFormat DDSPF_DXT4 = {sizeof(DDSPixelFormat), 0x4, MAKEFOURCC('D', 'X', 'T', '4'), 0, 0, 0, 0, 0};
const DDSPixelFormat DDSPF_DXT5 = {sizeof(DDSPixelFormat), 0x4, MAKEFOURCC('D', 'X', 'T', '5'), 0, 0, 0, 0, 0};
const DDSPixelFormat DDSPF_A8R8G8B8 = {sizeof(DDSPixelFormat), 0x41, 0, 32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000};
const DDSPixelFormat DDSPF_A1R5G5B5 = {sizeof(DDSPixelFormat), 0x41, 0, 16, 0x00007c00, 0x000003e0, 0x0000001f, 0x00008000};
const DDSPixelFormat DDSPF_A4R4G4B4 = {sizeof(DDSPixelFormat), 0x41, 0, 16, 0x0000f000, 0x000000f0, 0x0000000f, 0x0000f000};
const DDSPixelFormat DDSPF_R8G8B8 = {sizeof(DDSPixelFormat), 0x40, 0, 24, 0x00ff0000, 0x0000ff00, 0x000000ff, 0x00000000};
const DDSPixelFormat DDSPF_R5G6B5 = {sizeof(DDSPixelFormat), 0x40, 0, 16, 0x0000f800, 0x000007e0, 0x0000001f, 0x00000000};

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/d3d9/d3d9dxttex.c#5 $";

/* The D3D9 driver's DXT textures (the SDK's driver/d3d9/d3d9dxttex.obj in rwcore.lib, stamped 48 build 9044, which has
   the game's bytes but for RwD3D9RasterStreamReadDDS, which Rockstar changed). RwD3D9RasterStreamReadDDS matches with
   invented parts, all plain (#3039). Names are the SDK object's symbols. The decompressors are the usual DXT
   decoding: per 4x4 block, two 565 end colours and 2-bit indices, with DXT3's explicit and DXT5's interpolated alpha
   blocks before them */

/* osintf.c's (baimage.c's RwImageGetPath is the SDK's rwcore.h's) */
#include "../../src/os/win/osintf.h"

/* A DXT block is 4x4 texels; its colours' 2-bit indices are a byte a row (DXTColBlock), DXT5's interpolated alphas
   take 3 bits a texel and DXT3's explicit ones 4. A block is DXT1's 8-byte colour block, or for DXT2-DXT5 an 8-byte
   alpha block and then a colour block: 16 bytes (the shifts are their log2).
   The decoding's bare numbers are DXT's own arithmetic: the 565 end colours widen to bytes by shifting red and blue up
   3 and green up 2; a four-colour block's two others sit at a third and two thirds between the ends (the `* 2 ... / 3`),
   a three-colour block's at the midpoint, with index 3 transparent black; DXT5's alphas step by sevenths, or by fifths
   with 0 and 255 last. A decoded texel is 4 bytes (the `* 4` in the destination addresses) (#4452) */
#define DXTBLOCKWIDTH 4 /* real name unknown */
#define DXTBLOCKHEIGHT 4 /* real name unknown */
#define DXTBLOCKWIDTHSHIFT 2 /* real name unknown */
#define DXTBLOCKHEIGHTSHIFT 2 /* real name unknown */
#define DXT1BLOCKBYTES 8 /* real name unknown */
#define DXT1BLOCKBYTESSHIFT 3 /* real name unknown */
#define DXTALPHABLOCKBYTES 16 /* real name unknown */
#define DXTALPHABLOCKBYTESSHIFT 4 /* real name unknown */
#define DXTCOLINDEXBITS 2 /* real name unknown */
#define DXTCOLINDEXMASK 0x3 /* real name unknown */
#define DXTALPHAINDEXBITS 3 /* real name unknown */
#define DXTALPHAINDEXMASK 0x7 /* real name unknown */
#define DXTEXPLICITALPHABITS 4 /* real name unknown */
#define DXTEXPLICITALPHAMASK 0x000f /* real name unknown */

/* A DXT colour block: two 565 end colours and 2-bit indices, four to a row */
typedef struct DXTColBlock DXTColBlock;
struct DXTColBlock
{
    RwUInt16 col0;
    RwUInt16 col1;
    RwUInt8 row[DXTBLOCKHEIGHT];
};

/* DXT3's explicit alpha: a 4-bit alpha for each texel */
typedef struct DXTAlphaBlockExplicit DXTAlphaBlockExplicit;
struct DXTAlphaBlockExplicit
{
    RwUInt16 row[DXTBLOCKHEIGHT];
};

/* DXT5's interpolated alpha: two end alphas and 3-bit indices */
typedef struct DXTAlphaBlock3BitLinear DXTAlphaBlock3BitLinear;
struct DXTAlphaBlock3BitLinear
{
    RwUInt8 alpha0;
    RwUInt8 alpha1;
    RwUInt8 stuff[6];
};

typedef struct Color8888 Color8888;
struct Color8888
{
    RwUInt8 r;
    RwUInt8 g;
    RwUInt8 b;
    RwUInt8 a;
};

typedef struct Color565 Color565;
struct Color565
{
    unsigned nBlue : 5;
    unsigned nGreen : 6;
    unsigned nRed : 5;
};

/* Helpers the decompressors inline, as the SDK's object has no copy of them. __inline, as the SDK writes its inline
   helpers: with these three __inline, VC6 inlines them everywhere and calls the static DecodeAlpha3BitLinear from
   _rwD3D9DecompressDXT5, as the original does; with __forceinline (cl 13's need) it inlined DecodeAlpha3BitLinear too,
   and as plain statics it calls GetColorBlockColors from DXT3 and DXT5 */
static __inline void
GetColorBlockColors(const DXTColBlock *pBlock, Color8888 *col_0, Color8888 *col_1, Color8888 *col_2, Color8888 *col_3,
                    RwUInt16 *wrd)
{
    const Color565 *pCol;

    pCol = (const Color565 *)&pBlock->col0;
    col_0->a = 0xff;
    col_0->r = (RwUInt8)pCol->nRed;
    col_0->r <<= 3;
    col_0->g = (RwUInt8)pCol->nGreen;
    col_0->g <<= 2;
    col_0->b = (RwUInt8)pCol->nBlue;
    col_0->b <<= 3;

    pCol = (const Color565 *)&pBlock->col1;
    col_1->a = 0xff;
    col_1->r = (RwUInt8)pCol->nRed;
    col_1->r <<= 3;
    col_1->g = (RwUInt8)pCol->nGreen;
    col_1->g <<= 2;
    col_1->b = (RwUInt8)pCol->nBlue;
    col_1->b <<= 3;

    if (pBlock->col0 > pBlock->col1)
    {
        /* Four colours: two interpolated */
        *wrd = (RwUInt16)(((RwUInt16)col_0->r * 2 + (RwUInt16)col_1->r) / 3);
        col_2->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g * 2 + (RwUInt16)col_1->g) / 3);
        col_2->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b * 2 + (RwUInt16)col_1->b) / 3);
        col_2->b = (RwUInt8)*wrd;
        col_2->a = 0xff;

        *wrd = (RwUInt16)(((RwUInt16)col_0->r + (RwUInt16)col_1->r * 2) / 3);
        col_3->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g + (RwUInt16)col_1->g * 2) / 3);
        col_3->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b + (RwUInt16)col_1->b * 2) / 3);
        col_3->b = (RwUInt8)*wrd;
        col_3->a = 0xff;
    }
    else
    {
        /* Three colours and transparent */
        *wrd = (RwUInt16)(((RwUInt16)col_0->r + (RwUInt16)col_1->r) / 2);
        col_2->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g + (RwUInt16)col_1->g) / 2);
        col_2->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b + (RwUInt16)col_1->b) / 2);
        col_2->b = (RwUInt8)*wrd;
        col_2->a = 0xff;

        col_3->r = 0x00;
        col_3->g = 0xff;
        col_3->b = 0xff;
        col_3->a = 0x00;
    }
}

/* DXT1's copy of GetColorBlockColors, whose transparent colour is black and which says whether the block is a
   three-colour one with transparency: the original stores col_3 as four zero bytes where DXT3's is 00 ff ff 00, and
   tests the colours once, which VC6 gives from the returned constant on each path. The bytes show a call: VC6 refers
   to an inlined call's arguments right to left, so col_3 is referred to before col_2 and wins their tie for ebx
   (docs/symptoms/2026-11-24-1430); written out in the caller with a flag set in each arm, the two swap registers and
   10 lines are off (solo97, fmc, fmd). Real name unknown: named after GetColorBlockColors, as DXT1's own copy (was
   sub_81e720_inline, then `static __inline`, FAKEMATCH #2547). A plain static is enough: a static referred to once is
   always offered to VC6's inliner, whatever its size, and DXT1's budget expands it (vch, 2026-11-25) */
static RwBool
GetColorBlockColorsDXT1(const DXTColBlock *pBlock, Color8888 *col_0, Color8888 *col_1, Color8888 *col_2,
                        Color8888 *col_3, RwUInt16 *wrd)
{
    const Color565 *pCol;

    pCol = (const Color565 *)&pBlock->col0;
    col_0->a = 0xff;
    col_0->r = (RwUInt8)pCol->nRed;
    col_0->r <<= 3;
    col_0->g = (RwUInt8)pCol->nGreen;
    col_0->g <<= 2;
    col_0->b = (RwUInt8)pCol->nBlue;
    col_0->b <<= 3;

    pCol = (const Color565 *)&pBlock->col1;
    col_1->a = 0xff;
    col_1->r = (RwUInt8)pCol->nRed;
    col_1->r <<= 3;
    col_1->g = (RwUInt8)pCol->nGreen;
    col_1->g <<= 2;
    col_1->b = (RwUInt8)pCol->nBlue;
    col_1->b <<= 3;

    if (pBlock->col0 > pBlock->col1)
    {
        /* Four colours: two interpolated */
        *wrd = (RwUInt16)(((RwUInt16)col_0->r * 2 + (RwUInt16)col_1->r) / 3);
        col_2->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g * 2 + (RwUInt16)col_1->g) / 3);
        col_2->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b * 2 + (RwUInt16)col_1->b) / 3);
        col_2->b = (RwUInt8)*wrd;
        col_2->a = 0xff;

        *wrd = (RwUInt16)(((RwUInt16)col_0->r + (RwUInt16)col_1->r * 2) / 3);
        col_3->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g + (RwUInt16)col_1->g * 2) / 3);
        col_3->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b + (RwUInt16)col_1->b * 2) / 3);
        col_3->b = (RwUInt8)*wrd;
        col_3->a = 0xff;

        return FALSE;
    }
    else
    {
        /* Three colours and transparent */
        *wrd = (RwUInt16)(((RwUInt16)col_0->r + (RwUInt16)col_1->r) / 2);
        col_2->r = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->g + (RwUInt16)col_1->g) / 2);
        col_2->g = (RwUInt8)*wrd;
        *wrd = (RwUInt16)(((RwUInt16)col_0->b + (RwUInt16)col_1->b) / 2);
        col_2->b = (RwUInt8)*wrd;
        col_2->a = 0xff;

        col_3->r = 0x00;
        col_3->g = 0x00;
        col_3->b = 0x00;
        col_3->a = 0x00;
    }

    return TRUE;
}

/* DXT1's three-colour blocks: DecodeColorBlock's loop, saying whether a texel took col_3, the transparent colour. The
   SDK object's switch labels (rwcore.lib's d3d9dxttex.obj, the original's bytes) say this loop was an inlined
   function's and not DXT1's own text: VC6 numbers a function's own case labels as it reads it (two apart, ~1000 below
   the function's later labels), and an inlined copy's as it compiles the caller (one apart). The object's three-colour
   cases are $L53048-53051, one apart, twenty below DecodeColorBlock's copy (53068-53071), and with this helper defined
   ahead of DecodeColorBlock every $L of the file is the object's, offset by one constant (cases 0-3, +20, +46 the
   tables, DXT3's +69 and +104, DXT5's +126 and +143); defined after it, cases 2 and 3 are one further on, and written
   in DXT1, 974 below. Walking its own parameter, it also gives the registers that a copy of the texel pointer in
   DXT1 had to (rwsdk, 2026-11-18). Real name unknown: an inlined helper leaves no symbol, and libGTASA has no CU for
   this file, so it's named after DecodeColorBlock, as DXT1's three-colour copy (was sub_81e720_inline2, then
   `static __inline`, FAKEMATCH #2547). Referred to once, it's expanded as a plain static too (vch, 2026-11-25) */
static RwBool
DecodeColorBlockDXT1(RwUInt32 *pImPos, const DXTColBlock *pColorBlock, RwInt32 width, const RwUInt32 *col_0,
                     const RwUInt32 *col_1, const RwUInt32 *col_2, const RwUInt32 *col_3)
{
    RwBool usedAlpha = FALSE;
    RwUInt32 bits;
    RwInt32 r, n;

    for (r = 0; r < DXTBLOCKHEIGHT; r++, pImPos += width - DXTBLOCKWIDTH)
    {
        bits = pColorBlock->row[r];

        for (n = 0; n < DXTBLOCKWIDTH; n++)
        {
            switch (bits & DXTCOLINDEXMASK)
            {
                case 0:
                    *pImPos++ = *col_0;
                    break;
                case 1:
                    *pImPos++ = *col_1;
                    break;
                case 2:
                    *pImPos++ = *col_2;
                    break;
                case 3:
                    *pImPos++ = *col_3;
                    usedAlpha = TRUE;
                    break;
                default:
                    pImPos++;
                    break;
            }

            bits >>= DXTCOLINDEXBITS;
        }
    }

    return usedAlpha;
}

/* Each case steps the texel pointer itself, and a default steps it too (the original's out-of-range jump goes to the
   step): VC6 merges the five steps into one, but colours the registers before it does, with the pointer referred to
   in each case block and not in the inner loop's last one. In DXT1 the logging VC6 then has the row counters r at
   prio -88 and the texel down-counters at -144 and -176 (with one step after the switch: r -24 and -48, the counters
   16 and -16), so r is coloured first and takes esi, as in the original. With one step after the switch, r went after
   the counter in DXT1, DXT3 and DXT5 (solo97, 2026-11-15) */
/* (rwcol, 2026-11-14) The texel pointer steps in each case, as part of its store, where it stepped once after the
   switch: VC6 allocates registers before it cross-jumps the cases' identical `add eax, 4` tails back into one, so
   before the merge the pointer is referenced in each case block. The inner loop's texel count (a C2 down-counter),
   live through those blocks unreferenced, falls from prio 16 to -144 and the row counter r only from -24 to -88, so r
   is coloured first and takes esi, the count edi, as in the original (DXT3; DXT5 the same with edi and ebx). In DXT5
   the block pointer no longer takes ebp ahead of col_3 (-248), which keeps it there, and the pointer is split into
   its slot and edi around the DecodeAlpha3BitLinear call as in the original. The default (bits & 3 never reaches
   it) steps the pointer too: the original's `ja` lands on the shared step, which only a default with that step gives
   once the cases have it (`default: break;` lands after it, on the shift; `case 3: default:` becomes a compare
   chain). */
static __inline void
DecodeColorBlock(RwUInt32 *pImPos, const DXTColBlock *pColorBlock, RwInt32 width,
                 const RwUInt32 *col_0, const RwUInt32 *col_1, const RwUInt32 *col_2, const RwUInt32 *col_3)
{
    RwUInt32 bits;
    RwInt32 r, n;

    for (r = 0; r < DXTBLOCKHEIGHT; r++, pImPos += width - DXTBLOCKWIDTH)
    {
        bits = pColorBlock->row[r];

        for (n = 0; n < DXTBLOCKWIDTH; n++)
        {
            switch (bits & DXTCOLINDEXMASK)
            {
                case 0:
                    *pImPos++ = *col_0;
                    break;
                case 1:
                    *pImPos++ = *col_1;
                    break;
                case 2:
                    *pImPos++ = *col_2;
                    break;
                case 3:
                    *pImPos++ = *col_3;
                    break;
                default:
                    pImPos++;
                    break;
            }

            bits >>= DXTCOLINDEXBITS;
        }
    }
}

static __inline void
DecodeAlphaExplicit(RwUInt32 *pImPos, const DXTAlphaBlockExplicit *pAlphaBlock, RwInt32 width, RwUInt32 alphazero)
{
    RwInt32 row, pix;
    RwUInt16 wrd;
    Color8888 col;

    col.r = col.g = col.b = 0;

    for (row = 0; row < DXTBLOCKHEIGHT; row++, pImPos += width - DXTBLOCKWIDTH)
    {
        wrd = pAlphaBlock->row[row];

        /* a count down, which cl 13 doesn't unroll, as the original isn't */
        pix = DXTBLOCKWIDTH;
        while (pix--)
        {
            *pImPos &= alphazero;

            col.a = (RwUInt8)(wrd & DXTEXPLICITALPHAMASK);
            col.a = (RwUInt8)(col.a | (col.a << DXTEXPLICITALPHABITS));

            *pImPos |= *((RwUInt32 *)&col);

            wrd >>= DXTEXPLICITALPHABITS;
            pImPos++;
        }
    }
}

/* (sdk) The SDK object's d3d9dxttex.c is a later revision than the game's (rcsid #7 against #5, both in the
   binaries), but this function and DXT3/DXT5 are the same in both; RwD3D9RasterStreamReadDDS isn't (825 of ~1800
   instructions differ), so for it the SDK object is only a hint. rwcore.lib's d3d9dxttex.obj has the original's 248
   instructions exactly (free5) */
/* Matches under VC6 (solo97, 2026-11-15): the colours through DXT1's copy of GetColorBlockColors
   (GetColorBlockColorsDXT1, solo93), the four-colour blocks through the inlined DecodeColorBlock, as DXT3 and DXT5 do,
   and the three-colour ones through DecodeColorBlockDXT1, with each case stepping the pointer (as DecodeColorBlock's
   do), which gives r esi in both loops. The three-colour arm written first is what lays its case
   blocks out ahead of the four-colour loop's, as the original has them: with the four-colour arm first, VC6 pulls only
   each loop's head up behind its colours, and the four-colour cases came first */
RwBool
_rwD3D9DecompressDXT1(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels)
{
    RwInt32 xblocks, yblocks;
    RwInt32 i, j;
    const DXTColBlock *pBlock;
    RwUInt32 *pImPos;
    Color8888 col_0, col_1, col_2, col_3;
    RwUInt16 wrd;
    RwBool hasAlpha;

    xblocks = width / DXTBLOCKWIDTH;
    yblocks = height / DXTBLOCKHEIGHT;
    hasAlpha = FALSE;

    for (j = 0; j < yblocks; j++)
    {
        /* the ports' (#4421): the address in a pointer-sized integer */
        pBlock = (const DXTColBlock *)((uintptr_t)srcPixels + j * xblocks * DXT1BLOCKBYTES);

        for (i = 0; i < xblocks; i++, pBlock++)
        {
            /* the ports' (#4421): the address in a pointer-sized integer */
            pImPos = (RwUInt32 *)((uintptr_t)destPixels + i * (DXTBLOCKWIDTH * 4) + (j * DXTBLOCKHEIGHT) * width * 4);

            if (GetColorBlockColorsDXT1(pBlock, &col_0, &col_1, &col_2, &col_3, &wrd))
            {
                hasAlpha |= DecodeColorBlockDXT1(pImPos, pBlock, width, (RwUInt32 *)&col_0, (RwUInt32 *)&col_1,
                                                 (RwUInt32 *)&col_2, (RwUInt32 *)&col_3);
            }
            else
            {
                DecodeColorBlock(pImPos, pBlock, width, (RwUInt32 *)&col_0, (RwUInt32 *)&col_1, (RwUInt32 *)&col_2,
                                 (RwUInt32 *)&col_3);
            }
        }
    }

    return hasAlpha;
}

/* Matches with DecodeColorBlock's per-case pointer steps (see there): the row counter and the texel count were the
   only difference, in each other's registers */
void
_rwD3D9DecompressDXT3(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels)
{
    RwInt32 xblocks, yblocks;
    RwInt32 i, j;
    const DXTColBlock *pBlock;
    const DXTAlphaBlockExplicit *pAlphaBlock;
    RwUInt32 *pImPos;
    Color8888 col_0, col_1, col_2, col_3;
    RwUInt16 wrd;
    RwUInt32 alphazero;

    xblocks = width / DXTBLOCKWIDTH;
    yblocks = height / DXTBLOCKHEIGHT;

    /* ANDed with a texel to clear its alpha */
    col_0.a = 0;
    col_0.r = col_0.g = col_0.b = 0xff;
    alphazero = *((RwUInt32 *)&col_0);

    for (j = 0; j < yblocks; j++)
    {
        /* 16 bytes a block: the explicit alpha, then the colours */
        /* the ports' (#4421): the address in a pointer-sized integer */
        pBlock = (const DXTColBlock *)((uintptr_t)srcPixels + j * xblocks * DXTALPHABLOCKBYTES);

        for (i = 0; i < xblocks; i++, pBlock++)
        {
            pAlphaBlock = (const DXTAlphaBlockExplicit *)pBlock;
            pBlock++;

            GetColorBlockColors(pBlock, &col_0, &col_1, &col_2, &col_3, &wrd);

            /* the ports' (#4421): the address in a pointer-sized integer */
            pImPos = (RwUInt32 *)((uintptr_t)destPixels + i * (DXTBLOCKWIDTH * 4) + (j * DXTBLOCKHEIGHT) * width * 4);

            DecodeColorBlock(pImPos, pBlock, width, (RwUInt32 *)&col_0, (RwUInt32 *)&col_1, (RwUInt32 *)&col_2,
                             (RwUInt32 *)&col_3);

            DecodeAlphaExplicit(pImPos, pAlphaBlock, width, alphazero);
        }
    }
}

static void DecodeAlpha3BitLinear(RwUInt32 *pImPos, const DXTAlphaBlock3BitLinear *pAlphaBlock, RwInt32 width,
                                  RwUInt32 alphazero);

/* Matches with DecodeColorBlock's per-case pointer steps (see there), and pBlock's second step in the for statement
   as in _rwD3D9DecompressDXT3, which puts the block pointer's `add edi, 10h` ahead of pBlock's (it was after it) */
void
_rwD3D9DecompressDXT5(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels)
{
    RwInt32 xblocks, yblocks;
    RwInt32 i, j;
    const DXTColBlock *pBlock;
    const DXTAlphaBlock3BitLinear *pAlphaBlock;
    RwUInt32 *pImPos;
    Color8888 col_0, col_1, col_2, col_3;
    RwUInt16 wrd;
    RwUInt32 alphazero;

    xblocks = width / DXTBLOCKWIDTH;
    yblocks = height / DXTBLOCKHEIGHT;

    /* ANDed with a texel to clear its alpha */
    col_0.a = 0;
    col_0.r = col_0.g = col_0.b = 0xff;
    alphazero = *((RwUInt32 *)&col_0);

    for (j = 0; j < yblocks; j++)
    {
        /* 16 bytes a block: the interpolated alpha, then the colours */
        /* the ports' (#4421): the address in a pointer-sized integer */
        pBlock = (const DXTColBlock *)((uintptr_t)srcPixels + j * xblocks * DXTALPHABLOCKBYTES);

        for (i = 0; i < xblocks; i++, pBlock++)
        {
            pAlphaBlock = (const DXTAlphaBlock3BitLinear *)pBlock;
            pBlock++;

            GetColorBlockColors(pBlock, &col_0, &col_1, &col_2, &col_3, &wrd);

            /* the ports' (#4421): the address in a pointer-sized integer */
            pImPos = (RwUInt32 *)((uintptr_t)destPixels + i * (DXTBLOCKWIDTH * 4) + (j * DXTBLOCKHEIGHT) * width * 4);

            DecodeColorBlock(pImPos, pBlock, width, (RwUInt32 *)&col_0, (RwUInt32 *)&col_1, (RwUInt32 *)&col_2,
                             (RwUInt32 *)&col_3);

            DecodeAlpha3BitLinear(pImPos, pAlphaBlock, width, alphazero);
        }
    }
}

/* Static, as in the SDK object (storage class 3), which has it after _rwD3D9DecompressDXT5, its one caller. The row
   step is in the last loop's for statement: as a statement after the inner loop, VC6 reloads the stride into ebx where
   the original has edx. */
void
DecodeAlpha3BitLinear(RwUInt32 *pImPos, const DXTAlphaBlock3BitLinear *pAlphaBlock, RwInt32 width, RwUInt32 alphazero)
{
    RwUInt16 gAlphas[1 << DXTALPHAINDEXBITS];
    RwUInt8 gBits[DXTBLOCKHEIGHT][DXTBLOCKWIDTH];
    RwUInt8 gACol[DXTBLOCKHEIGHT][DXTBLOCKWIDTH];
    RwUInt32 bits;
    RwInt32 i, j;

    gAlphas[0] = pAlphaBlock->alpha0;
    gAlphas[1] = pAlphaBlock->alpha1;

    if (gAlphas[0] > gAlphas[1])
    {
        /* 8-alpha block: six interpolated */
        gAlphas[2] = (RwUInt16)((6 * gAlphas[0] + 1 * gAlphas[1]) / 7);
        gAlphas[3] = (RwUInt16)((5 * gAlphas[0] + 2 * gAlphas[1]) / 7);
        gAlphas[4] = (RwUInt16)((4 * gAlphas[0] + 3 * gAlphas[1]) / 7);
        gAlphas[5] = (RwUInt16)((3 * gAlphas[0] + 4 * gAlphas[1]) / 7);
        gAlphas[6] = (RwUInt16)((2 * gAlphas[0] + 5 * gAlphas[1]) / 7);
        gAlphas[7] = (RwUInt16)((1 * gAlphas[0] + 6 * gAlphas[1]) / 7);
    }
    else
    {
        /* 6-alpha block: four interpolated, then 0 and 255 */
        gAlphas[2] = (RwUInt16)((4 * gAlphas[0] + 1 * gAlphas[1]) / 5);
        gAlphas[3] = (RwUInt16)((3 * gAlphas[0] + 2 * gAlphas[1]) / 5);
        gAlphas[4] = (RwUInt16)((2 * gAlphas[0] + 3 * gAlphas[1]) / 5);
        gAlphas[5] = (RwUInt16)((1 * gAlphas[0] + 4 * gAlphas[1]) / 5);
        gAlphas[6] = 0;
        gAlphas[7] = 255;
    }

    /* The first 24 bits: rows 0 and 1 */
    bits = *((const RwUInt32 *)&pAlphaBlock->stuff[0]);
    gBits[0][0] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[0][1] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[0][2] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[0][3] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[1][0] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[1][1] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[1][2] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[1][3] = (RwUInt8)(bits & DXTALPHAINDEXMASK);

    /* The second 24 bits: rows 2 and 3 */
    bits = *((const RwUInt32 *)&pAlphaBlock->stuff[3]);
    gBits[2][0] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[2][1] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[2][2] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[2][3] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[3][0] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[3][1] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[3][2] = (RwUInt8)(bits & DXTALPHAINDEXMASK);
    bits >>= DXTALPHAINDEXBITS;
    gBits[3][3] = (RwUInt8)(bits & DXTALPHAINDEXMASK);

    for (j = 0; j < DXTBLOCKHEIGHT; j++)
    {
        i = 0;
        do
        {
            gACol[j][i] = (RwUInt8)gAlphas[gBits[j][i]];
        }
        while (++i < DXTBLOCKWIDTH);
    }

    for (j = 0; j < DXTBLOCKHEIGHT; j++, pImPos += width - DXTBLOCKWIDTH)
    {
        i = 0;
        do
        {
            *pImPos = (*pImPos & alphazero) | ((RwUInt32)gACol[j][i] << 24);
            pImPos++;
        }
        while (++i < DXTBLOCKWIDTH);
    }
}

/* sub_81f360, a draft below */
RwRaster *RwD3D9RasterStreamReadDDS(RwStream *stream);


#include "d3d9convrt.h"

/* The file's header, as the DirectX SDK samples' dds.h has it (the SDK object's DDSPF_DXT1 and the rest are its
   pixel formats) */
typedef struct DDS_PIXELFORMAT DDS_PIXELFORMAT;
struct DDS_PIXELFORMAT
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwFourCC;
    DWORD dwRGBBitCount;
    DWORD dwRBitMask;
    DWORD dwGBitMask;
    DWORD dwBBitMask;
    DWORD dwABitMask;
};

typedef struct DDS_HEADER DDS_HEADER;
struct DDS_HEADER
{
    DWORD dwSize;
    DWORD dwHeaderFlags;
    DWORD dwHeight;
    DWORD dwWidth;
    DWORD dwPitchOrLinearSize;
    DWORD dwDepth;
    DWORD dwMipMapCount;
    DWORD dwReserved1[11];
    DDS_PIXELFORMAT ddspf;
    DWORD dwSurfaceFlags;
    DWORD dwCubemapFlags;
    DWORD dwReserved2[3];
};

#define DDS_MAGIC 0x20534444 /* "DDS " */

#define DDS_FOURCC 0x00000004
#define DDS_RGB 0x00000040
#define DDS_RGBA 0x00000041

/* A DDS file's uncompressed formats, told apart by a channel's bit mask (the DDSPF_* above share the 8888, 1555 and
   565 ones). Real names unknown: named from the formats each test picks */
#define DDS_RMASK_8888 0x00ff0000 /* X8R8G8B8, A8R8G8B8 */
#define DDS_RMASK_565 0x0000f800 /* R5G6B5 */
#define DDS_RMASK_1555 0x00007c00 /* X1R5G5B5, A1R5G5B5 */
#define DDS_RMASK_4444 0x00000f00 /* X4R4G4B4, A4R4G4B4 */
#define DDS_RMASK_332 0x000000e0 /* R3G3B2, A8R3G3B2 */
#define DDS_MASK_10 0x000003ff /* A2B10G10R10's red, A2R10G10B10's blue */
#define DDS_RMASK_L16 0x0000ffff /* L16 */
#define DDS_RMASK_L8 0x000000ff /* L8, A8L8 */
#define DDS_AMASK_A8L8 0x0000ff00 /* A8L8 */
#define DDS_ALPHAPIXELS 0x00000001 /* DDPF_ALPHAPIXELS */

#define DDS_HEADER_FLAGS_TEXTURE 0x00001007 /* DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT */
#define DDS_HEADER_FLAGS_MIPMAP 0x00020000 /* DDSD_MIPMAPCOUNT */
#define DDS_HEADER_FLAGS_LINEARSIZE 0x00080000 /* DDSD_LINEARSIZE */

#define DDS_SURFACE_FLAGS_CUBEMAP 0x00000008 /* DDSCAPS_COMPLEX */

#define DDS_CUBEMAP_POSITIVEX 0x00000600 /* DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_POSITIVEX */
#define DDS_CUBEMAP_NEGATIVEX 0x00000a00
#define DDS_CUBEMAP_POSITIVEY 0x00001200
#define DDS_CUBEMAP_NEGATIVEY 0x00002200
#define DDS_CUBEMAP_POSITIVEZ 0x00004200
#define DDS_CUBEMAP_NEGATIVEZ 0x00008200
#define DDS_CUBEMAP_ALLFACES                                                                                          \
    (DDS_CUBEMAP_POSITIVEX | DDS_CUBEMAP_NEGATIVEX | DDS_CUBEMAP_POSITIVEY | DDS_CUBEMAP_NEGATIVEY |                   \
     DDS_CUBEMAP_POSITIVEZ | DDS_CUBEMAP_NEGATIVEZ)

/* A cube map's format, if the device takes it as one: the reader fails otherwise. Real name unknown: named from its
   use in RwD3D9RasterStreamReadDDS's RGB and RGBA cube map arms (was written out in each arm, the R8G8B8 one ending
   in a `goto join888`). Wrapped in MACRO_START/MACRO_STOP, the SDK's own idiom for a statement macro (rwplcore.h);
   VC6 then cross-jumps the R8G8B8 arm into the X8R8G8B8 arm's copy of the check, as the exe has it. As plain
   statements, or this macro with bare braces, VC6 keeps the R8G8B8 arm's copy instead (34 bytes; d3d, 2026-11-26).
   Accepted as readable, untagged (maintainer, 2026-11-26, #3296 round 4 question 2, comment 7189181318) */
#define D3D9CUBEFORMATSET(_format, _pixelFormat)                                                                       \
    MACRO_START                                                                                                        \
    {                                                                                                                  \
        format = (_format);                                                                                            \
        if (!_rwD3D9CheckValidCubeTextureFormat(format))                                                               \
        {                                                                                                              \
            return NULL;                                                                                               \
        }                                                                                                              \
        pixelFormat = (_pixelFormat);                                                                                  \
    }                                                                                                                  \
    MACRO_STOP

/* The DDS reader's bare numbers (#4452) are the formats' own, as the DXT decoding's above: a pixel's bits
   (dwRGBBitCount's 8, 16, 24, 32 and 64) and bytes (a row's stride is the width times 1, 2, 3, 4 or 8), the 32-bit RGBA
   image the formats that can't be used are converted through (4 bytes a texel, alpha 0xff where the file has none), a
   compressed raster's 16 bits a texel, and the conversions' masks and shifts, which d3d9convrt.c's comment spells out
   (A16B16G16R16 keeps each channel's high byte, src[1], [3], [5] and [7]). The DXT1 scan's index 3 is a three-colour
   block's transparent texel */

/* The decompressors above */
RwBool _rwD3D9DecompressDXT1(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels);
void _rwD3D9DecompressDXT3(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels);
void _rwD3D9DecompressDXT5(RwInt32 width, RwInt32 height, RwUInt32 *destPixels, const RwUInt16 *srcPixels);

/* Rockstar's version of the SDK's function: the SDK object's (a later revision) has palettised (P8) textures, more
   luminance formats and _rwD3D9ImageFindFormat for the converted raster's format, where this one has A2R10G10B10,
   A2B10G10R10 and A16B16G16R16 and picks the converted raster's format itself. What it shares with the SDK's is the
   same code, hunk by hunk (#2897).

   Matches (r81b, 2026-11-17) with seven invented parts. The maintainer accepted the plain ones (the Unlock in both
   loops, ext, the w copy, src before dst) as class O on #3296 (2026-11-20); the goto to the join, w's dead initialiser,
   the skip path's copied test and the DXT1 scan's copied test are gone. The DXT1 scan is the plain width and height
   tests: VC6 colours raster into esi only if its priority beats the read path's two size webs (160 each), and the plain
   scan gives it 128. Each final alpha and format arm returns the raster (dx2, 2026-11-27): VC6 copies the epilogue into
   each arm either way (rets at 81ff05-81ffcf), so a return per arm is what it runs; the returns only add uses, raising
   raster's priority to 174. Until then the scan's `raster->height < 4` test was copied into the width arm, with its
   bodies reached through labels (tagged #3039; #3023's rlab, #3012's label form; raster 202). From #3023 (rlab):
   RwRasterUnlock written at the end of both block loops, which VC6 cross-jumps back into one; an `ext` pointer for the
   skip path; and the 24-bit loop's src declared before dst. Added here: the cube map arms' format checks as one
   MACRO_START/MACRO_STOP statement macro, D3D9CUBEFORMATSET, so cross-jumping keeps the X8R8G8B8 arm's copy (the R8G8B8
   arm pushes, then jumps into the other arm's call; until d3d, 2026-11-26, a goto to a join label did that); in the
   skip path, a copy `w` of levelWidth for the block sizes, referenced first (VC6 orders a commutative product's
   operands by symbol number, so both products multiply by levelHeight first): a dead initialiser did that, and since
   fmc (2026-11-24) w holds the level's width before levelWidth is set from it, with the same bytes; and a copy `h` of
   levelHeight beside w, so the block count halves h, not levelHeight (until v6d, 2026-11-26, the `levelHeight == 0`
   test was copied into the `levelWidth == 0` arm through labels instead: both leave rasExt edi as in the exe). One
   `RwStreamSkip(stream, size)` after both size computations is natural: VC6 copies it into both arms, and the shared
   size web gives the compressed path's `mov ecx, edx` before the push.

   Where it differs from the SDK's text: the SDK object is a later revision with a different body, so only shared
   hunks could guide the forms (#2897: no byte cast in the three-colour tests, size before stride on the pitch path).
   The seven parts above and the six returns have no backing in it.

   Its bare numbers are the formats' own: dwRGBBitCount's 8, 16, 24, 32 and 64 bits a pixel (a row is that many bytes a
   texel: 1, 2, 3, 4 or 8, the `* 3`, `* 4`, `* 8`), the DDS_*MASK_* channel masks above, and the conversions to the
   32-bit image: each channel's top bits widened to a byte as in d3d9convrt.c (0xf8 keeps 5 bits, 0xfc 6, 0xf0 4, 0xe0 3;
   0x8000 is 1555's alpha bit), a 64-bit pixel's channels by the high byte of each 16-bit one (src[1], [3], [5], [7]),
   a 10-bit channel's top byte (>> 22, >> 12, >> 2) and a 2-bit alpha times 0x55 (0, 0x55, 0xaa, 0xff); index 3 of a
   texel is its alpha */
RwRaster *
RwD3D9RasterStreamReadDDS(RwStream *stream)
{
    RwUInt32 magic;
    DDS_HEADER ddsh;
    RwUInt32 rasterFormat;
    RwBool isCubeMap;
    RwRaster *raster;
    RwBool convert;
    D3DFORMAT format;
    _rwD3D9RasterExt *rasExt;
    RwInt32 numLevels;
    RwInt32 numMips;
    RwInt32 i;
    RwUInt8 *pixels;
    RwUInt32 size;
    RwUInt32 stride;
    RwUInt32 pixelFormat;
    RwUInt32 shift;
    RwImage *image;
    RwUInt32 x, y;

    if (RwStreamRead(stream, &magic, sizeof(RwUInt32)) != sizeof(RwUInt32) || magic != DDS_MAGIC)
    {
        return NULL;
    }

    if (RwStreamRead(stream, &ddsh, sizeof(DDS_HEADER)) != sizeof(DDS_HEADER))
    {
        return NULL;
    }

    if (!(ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_TEXTURE))
    {
        return NULL;
    }

    rasterFormat = (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_MIPMAP) ? rwRASTERFORMATMIPMAP : 0;

    if ((ddsh.dwSurfaceFlags & DDS_SURFACE_FLAGS_CUBEMAP) && (ddsh.dwCubemapFlags & DDS_CUBEMAP_ALLFACES))
    {
        isCubeMap = TRUE;
    }
    else
    {
        isCubeMap = FALSE;
    }

    if (ddsh.ddspf.dwFlags == DDS_FOURCC)
    {
        if (isCubeMap)
        {
            convert = !_rwD3D9CheckValidCubeTextureFormat(ddsh.ddspf.dwFourCC);
            if (convert)
            {
                return NULL;
            }
        }
        else
        {
            convert = !_rwD3D9CheckValidTextureFormat(ddsh.ddspf.dwFourCC);
        }

        if (!convert)
        {
            RwUInt32 levels;
            HRESULT hr;

            raster = RwRasterCreate(ddsh.dwWidth, ddsh.dwHeight, 0,
                                    rasterFormat | rwRASTERTYPETEXTURE | rwRASTERDONTALLOCATE);
            if (raster == NULL)
            {
                return NULL;
            }

            raster->cFlags &= ~rwRASTERDONTALLOCATE;

            rasExt = RASTEREXTFROMRASTER(raster);

            rasExt->d3dFormat = (D3DFORMAT)ddsh.ddspf.dwFourCC;

            if ((D3DFORMAT)ddsh.ddspf.dwFourCC >= D3DFMT_DXT1 && (D3DFORMAT)ddsh.ddspf.dwFourCC <= D3DFMT_DXT5)
            {
                rasExt->compressed = 1;
            }
            else
            {
                rasExt->compressed = 0;
            }

            if (isCubeMap)
            {
                if ((_RwD3D9DeviceCaps.CubeTextureFilterCaps &
                     (D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR)) &&
                    (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_MIPMAP))
                {
                    levels = ddsh.dwMipMapCount;
                }
                else
                {
                    levels = 1;
                }

                rasExt->cube = TRUE;

                hr = IDirect3DDevice9_CreateCubeTexture(_RwD3DDevice, raster->width, levels, 0, rasExt->d3dFormat,
                                                        D3DPOOL_MANAGED, (LPDIRECT3DCUBETEXTURE9 *)&rasExt->texture,
                                                        NULL);
            }
            else
            {
                if (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_MIPMAP)
                {
                    levels = ddsh.dwMipMapCount;
                }
                else
                {
                    levels = 1;
                }

                hr = IDirect3DDevice9_CreateTexture(_RwD3DDevice, raster->width, raster->height, levels, 0,
                                                        rasExt->d3dFormat, D3DPOOL_MANAGED,
                                                        (LPDIRECT3DTEXTURE9 *)&rasExt->texture, NULL);
            }

            if (FAILED(hr))
            {
                return NULL;
            }
        }
    }
    else if (ddsh.ddspf.dwFlags == DDS_RGB)
    {
        if (isCubeMap)
        {
            RwInt32 width, height;
            RwUInt32 levels;

            if (ddsh.ddspf.dwRGBBitCount == 24)
            {
                D3D9CUBEFORMATSET(D3DFMT_R8G8B8, rwRASTERFORMAT888);
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
            {
                D3D9CUBEFORMATSET(D3DFMT_X8R8G8B8, rwRASTERFORMAT888);
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_565)
            {
                D3D9CUBEFORMATSET(D3DFMT_R5G6B5, rwRASTERFORMAT565);
            }
            else
            {
                return NULL;
            }

            width = ddsh.dwWidth;
            height = ddsh.dwHeight;
            _rwD3D9CheckRasterSize(&width, &height, pixelFormat | rasterFormat | rwRASTERTYPETEXTURE);
            if (ddsh.dwWidth != (RwUInt32)width || ddsh.dwHeight != (RwUInt32)height)
            {
                return NULL;
            }

            raster = RwRasterCreate(ddsh.dwWidth, ddsh.dwHeight, 0,
                                    pixelFormat | rasterFormat | rwRASTERTYPETEXTURE | rwRASTERDONTALLOCATE);
            if (raster == NULL)
            {
                return NULL;
            }

            raster->cFlags &= ~rwRASTERDONTALLOCATE;

            rasExt = RASTEREXTFROMRASTER(raster);

            rasExt->cube = TRUE;

            if ((_RwD3D9DeviceCaps.CubeTextureFilterCaps & (D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR)) &&
                (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_MIPMAP))
            {
                levels = ddsh.dwMipMapCount;
            }
            else
            {
                levels = 1;
            }

            if (FAILED(IDirect3DDevice9_CreateCubeTexture(_RwD3DDevice, raster->width, levels, 0, format,
                                                          D3DPOOL_MANAGED, (LPDIRECT3DCUBETEXTURE9 *)&rasExt->texture,
                                                          NULL)))
            {
                return NULL;
            }

            convert = FALSE;
        }
        else
        {
            convert = FALSE;

            if (ddsh.ddspf.dwRGBBitCount == 24)
            {
                /* the cube texture's test, as in the SDK's */
                if (_rwD3D9CheckValidCubeTextureFormat(D3DFMT_R8G8B8))
                {
                    format = D3DFMT_R8G8B8;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_X8R8G8B8))
                {
                    format = D3DFMT_X8R8G8B8;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_565)
            {
                format = D3DFMT_R5G6B5;
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_332)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_R3G3B2))
                {
                    format = D3DFMT_R3G3B2;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else
            {
                return NULL;
            }

            if (!convert)
            {
                RwInt32 width, height;

                width = ddsh.dwWidth;
                height = ddsh.dwHeight;
                _rwD3D9CheckRasterSize(&width, &height, rasterFormat | rwRASTERTYPETEXTURE);
                if (ddsh.dwWidth != (RwUInt32)width || ddsh.dwHeight != (RwUInt32)height)
                {
                    convert = TRUE;
                }
                else
                {
                    raster = RwD3D9RasterCreate(ddsh.dwWidth, ddsh.dwHeight, format, rasterFormat | rwRASTERTYPETEXTURE);
                    if (raster == NULL)
                    {
                        return NULL;
                    }
                }
            }
        }
    }
    else if (ddsh.ddspf.dwFlags == DDS_RGBA)
    {
        if (isCubeMap)
        {
            RwInt32 width, height;
            RwUInt32 levels;

            if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
            {
                D3D9CUBEFORMATSET(D3DFMT_X8R8G8B8, rwRASTERFORMAT888);
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_1555)
            {
                D3D9CUBEFORMATSET(D3DFMT_A1R5G5B5, rwRASTERFORMAT1555);
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_4444)
            {
                D3D9CUBEFORMATSET(D3DFMT_A4R4G4B4, rwRASTERFORMAT4444);
            }
            else
            {
                return NULL;
            }

            width = ddsh.dwWidth;
            height = ddsh.dwHeight;
            _rwD3D9CheckRasterSize(&width, &height, pixelFormat | rasterFormat | rwRASTERTYPETEXTURE);
            if (ddsh.dwWidth != (RwUInt32)width || ddsh.dwHeight != (RwUInt32)height)
            {
                return NULL;
            }

            raster = RwRasterCreate(ddsh.dwWidth, ddsh.dwHeight, 0,
                                    pixelFormat | rasterFormat | rwRASTERTYPETEXTURE | rwRASTERDONTALLOCATE);
            if (raster == NULL)
            {
                return NULL;
            }

            raster->cFlags &= ~rwRASTERDONTALLOCATE;

            rasExt = RASTEREXTFROMRASTER(raster);

            rasExt->cube = TRUE;

            if ((_RwD3D9DeviceCaps.CubeTextureFilterCaps & (D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR)) &&
                (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_MIPMAP))
            {
                levels = ddsh.dwMipMapCount;
            }
            else
            {
                levels = 1;
            }

            if (FAILED(IDirect3DDevice9_CreateCubeTexture(_RwD3DDevice, raster->width, levels, 0, format,
                                                          D3DPOOL_MANAGED, (LPDIRECT3DCUBETEXTURE9 *)&rasExt->texture,
                                                          NULL)))
            {
                return NULL;
            }

            convert = FALSE;
        }
        else
        {
            convert = FALSE;

            if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
                {
                    format = D3DFMT_A8R8G8B8;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_1555)
            {
                format = D3DFMT_A1R5G5B5;
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_4444)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4))
                {
                    format = D3DFMT_A4R4G4B4;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_MASK_10)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A2R10G10B10))
                {
                    format = D3DFMT_A2R10G10B10;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwBBitMask == DDS_MASK_10)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A2B10G10R10))
                {
                    format = D3DFMT_A2B10G10R10;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_332)
            {
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R3G3B2))
                {
                    format = D3DFMT_A8R3G3B2;
                }
                else
                {
                    convert = TRUE;
                }
            }
            else
            {
                return NULL;
            }

            if (!convert)
            {
                RwInt32 width, height;

                width = ddsh.dwWidth;
                height = ddsh.dwHeight;
                _rwD3D9CheckRasterSize(&width, &height, rasterFormat | rwRASTERTYPETEXTURE);
                if (ddsh.dwWidth != (RwUInt32)width || ddsh.dwHeight != (RwUInt32)height)
                {
                    convert = TRUE;
                }
                else
                {
                    raster = RwD3D9RasterCreate(ddsh.dwWidth, ddsh.dwHeight, format, rasterFormat | rwRASTERTYPETEXTURE);
                    if (raster == NULL)
                    {
                        return NULL;
                    }
                }
            }
        }
    }
    else
    {
        RwInt32 width, height;

        if (isCubeMap)
        {
            return NULL;
        }

        if (ddsh.ddspf.dwRGBBitCount == 16)
        {
            if (ddsh.ddspf.dwRBitMask == DDS_RMASK_L16)
            {
                if (!_rwD3D9CheckValidTextureFormat(D3DFMT_L16))
                {
                    return NULL;
                }
                format = D3DFMT_L16;
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_L8 && ddsh.ddspf.dwABitMask == DDS_AMASK_A8L8)
            {
                if (!_rwD3D9CheckValidTextureFormat(D3DFMT_A8L8))
                {
                    return NULL;
                }
                format = D3DFMT_A8L8;
            }
            else
            {
                return NULL;
            }
        }
        else if (ddsh.ddspf.dwRGBBitCount == 8)
        {
            if (ddsh.ddspf.dwRBitMask == DDS_RMASK_L8)
            {
                if (!_rwD3D9CheckValidTextureFormat(D3DFMT_L8))
                {
                    return NULL;
                }
                format = D3DFMT_L8;
            }
            else if (ddsh.ddspf.dwABitMask == 0x000000ff)
            {
                if (!_rwD3D9CheckValidTextureFormat(D3DFMT_A8))
                {
                    return NULL;
                }
                format = D3DFMT_A8;
            }
            else
            {
                return NULL;
            }
        }
        else
        {
            return NULL;
        }

        convert = FALSE;

        width = ddsh.dwWidth;
        height = ddsh.dwHeight;
        _rwD3D9CheckRasterSize(&width, &height, rasterFormat | rwRASTERTYPETEXTURE);
        if (ddsh.dwWidth != (RwUInt32)width || ddsh.dwHeight != (RwUInt32)height)
        {
            convert = TRUE;
        }
        else
        {
            raster = RwD3D9RasterCreate(ddsh.dwWidth, ddsh.dwHeight, format, rasterFormat | rwRASTERTYPETEXTURE);
            if (raster == NULL)
            {
                return NULL;
            }
        }
    }

    if (!convert)
    {
        rasExt = RASTEREXTFROMRASTER(raster);

        numLevels = RwRasterGetNumLevels(raster);

        if (rasterFormat)
        {
            numMips = ddsh.dwMipMapCount;
        }
        else
        {
            numMips = 1;
        }

        do
        {
            if (isCubeMap)
            {
                if (ddsh.dwCubemapFlags & DDS_CUBEMAP_POSITIVEX)
                {
                    rasExt->face = D3DCUBEMAP_FACE_POSITIVE_X;
                    ddsh.dwCubemapFlags &= ~DDS_CUBEMAP_POSITIVEX;
                }
                else if (ddsh.dwCubemapFlags & DDS_CUBEMAP_NEGATIVEX)
                {
                    rasExt->face = D3DCUBEMAP_FACE_NEGATIVE_X;
                    ddsh.dwCubemapFlags &= ~DDS_CUBEMAP_NEGATIVEX;
                }
                else if (ddsh.dwCubemapFlags & DDS_CUBEMAP_POSITIVEY)
                {
                    rasExt->face = D3DCUBEMAP_FACE_POSITIVE_Y;
                    ddsh.dwCubemapFlags &= ~DDS_CUBEMAP_POSITIVEY;
                }
                else if (ddsh.dwCubemapFlags & DDS_CUBEMAP_NEGATIVEY)
                {
                    rasExt->face = D3DCUBEMAP_FACE_NEGATIVE_Y;
                    ddsh.dwCubemapFlags &= ~DDS_CUBEMAP_NEGATIVEY;
                }
                else if (ddsh.dwCubemapFlags & DDS_CUBEMAP_POSITIVEZ)
                {
                    rasExt->face = D3DCUBEMAP_FACE_POSITIVE_Z;
                    ddsh.dwCubemapFlags &= ~DDS_CUBEMAP_POSITIVEZ;
                }
                else if (ddsh.dwCubemapFlags & DDS_CUBEMAP_NEGATIVEZ)
                {
                    rasExt->face = D3DCUBEMAP_FACE_NEGATIVE_Z;
                    ddsh.dwCubemapFlags = 0;
                }
                else
                {
                    break;
                }
            }

            for (i = 0; i < numMips; i++)
            {
                if (i >= numLevels)
                {
                    /* Levels the raster doesn't have are skipped */
                    RwUInt32 levelHeight, levelWidth;
                    /* the level's width first: w is referenced ahead of levelWidth (it was a dead `w = 0` for that,
                       tagged #3039, until fmc, 2026-11-24) */
                    RwUInt32 w = raster->width >> (RwUInt8)i;
                    RwUInt32 h;
                    _rwD3D9RasterExt *ext = RASTEREXTFROMRASTER(raster); /* a pointer of its own (class O, #3296) */

                    levelWidth = w;
                    levelHeight = raster->height >> (RwUInt8)i;

                    if (levelWidth == 0)
                    {
                        levelWidth = 1;
                    }

                    if (levelHeight == 0)
                    {
                        levelHeight = 1;
                    }

                    /* copies for the compressed path's block sizes: w (class O, #3296) and h. With levelHeight
                       halved in place instead of h, VC6 colours the skip path's registers differently unless the
                       height clamp is copied into the width arm (#3039's tagged labels until v6d, 2026-11-26) */
                    w = levelWidth;
                    h = levelHeight;

                    if (!ext->compressed)
                    {
                        size = (raster->depth >> 3) * levelHeight * levelWidth;
                    }
                    else
                    {
                        RwUInt32 blockShift =
                            (ext->d3dFormat == D3DFMT_DXT1) ? DXT1BLOCKBYTESSHIFT : DXTALPHABLOCKBYTESSHIFT;

                        w >>= DXTBLOCKWIDTHSHIFT;
                        h >>= DXTBLOCKHEIGHTSHIFT;

                        if (w == 0)
                        {
                            w = 1;
                        }

                        if (h == 0)
                        {
                            h = 1;
                        }

                        size = (h * w) << blockShift;
                    }

                    RwStreamSkip(stream, size);
                }
                else
                {
                    D3DSURFACE_DESC desc;

                    pixels = RwRasterLock(raster, (RwUInt8)i, rwRASTERLOCKWRITE);

                    IDirect3DTexture9_GetLevelDesc((LPDIRECT3DTEXTURE9)rasExt->texture, i, &desc);

                    if (ddsh.ddspf.dwFlags == DDS_FOURCC)
                    {
                        if (ddsh.ddspf.dwFourCC != D3DFMT_DXT1 && ddsh.ddspf.dwFourCC != D3DFMT_DXT2 &&
                            ddsh.ddspf.dwFourCC != D3DFMT_DXT3 && ddsh.ddspf.dwFourCC != D3DFMT_DXT4 &&
                            ddsh.ddspf.dwFourCC != D3DFMT_DXT5)
                        {
                            size = rasExt->lockedRect.Pitch * desc.Height;
                        }
                        else
                        {
                            size = (desc.Height / DXTBLOCKHEIGHT) * rasExt->lockedRect.Pitch;
                        }

                        if (RwStreamRead(stream, pixels, size) != size)
                        {
                            return NULL;
                        }
                    }
                    else
                    {
                        size = rasExt->lockedRect.Pitch * desc.Height;
                        if (RwStreamRead(stream, pixels, size) != size)
                        {
                            return NULL;
                        }
                    }

                    RwRasterUnlock(raster);
                }
            }
        }
        while (isCubeMap && ddsh.dwCubemapFlags);

        if (ddsh.ddspf.dwFlags == DDS_FOURCC)
        {
            if (rasExt->d3dFormat == D3DFMT_DXT1)
            {
                /* A DXT1 texture has alpha if any three colour block has a transparent texel */
                RwBool hasAlpha;
                RwInt32 levels = RwRasterGetNumLevels(raster);
                RwInt32 level;

                for (level = 0; level < levels; level++)
                {
                    RwBool fullBlocks = TRUE;
                    const DXTColBlock *block;
                    RwInt32 numBlocks;
                    RwInt32 blockWidth, blockHeight;

                    block = (const DXTColBlock *)RwRasterLock(raster, (RwUInt8)level, rwRASTERLOCKREAD);

                    if (raster->width < DXTBLOCKWIDTH)
                    {
                        numBlocks = 1;
                        blockWidth = raster->width;
                        fullBlocks = FALSE;
                    }
                    else
                    {
                        numBlocks = raster->width / DXTBLOCKWIDTH;
                        blockWidth = DXTBLOCKWIDTH;
                    }

                    if (raster->height < DXTBLOCKHEIGHT)
                    {
                        blockHeight = raster->height;
                        fullBlocks = FALSE;
                    }
                    else
                    {
                        numBlocks *= raster->height / DXTBLOCKHEIGHT;
                        blockHeight = DXTBLOCKHEIGHT;
                    }

                    if (fullBlocks)
                    {
                        do
                        {
                            if (block->col0 <= block->col1)
                            {
                                RwInt32 r, n;

                                for (r = 0; r < DXTBLOCKHEIGHT; r++)
                                {
                                    RwUInt32 bits = block->row[r];

                                    for (n = 0; n < DXTBLOCKWIDTH; n++)
                                    {
                                        if ((bits & DXTCOLINDEXMASK) == 0x3)
                                        {
                                            RwRasterUnlock(raster);
                                            hasAlpha = TRUE;
                                            goto foundAlpha;
                                        }

                                        bits >>= DXTCOLINDEXBITS;
                                    }
                                }
                            }

                            block++;
                        }
                        while (--numBlocks);
                        RwRasterUnlock(raster); /* in both loops, cross-jumped into one (class O, #3296) */
                    }
                    else
                    {
                        do
                        {
                            if (block->col0 <= block->col1)
                            {
                                RwInt32 r, n;

                                for (r = 0; r < blockHeight; r++)
                                {
                                    RwUInt32 bits = block->row[r];

                                    for (n = 0; n < blockWidth; n++)
                                    {
                                        if ((bits & DXTCOLINDEXMASK) == 0x3)
                                        {
                                            RwRasterUnlock(raster);
                                            hasAlpha = TRUE;
                                            goto foundAlpha;
                                        }

                                        bits >>= DXTCOLINDEXBITS;
                                    }
                                }
                            }

                            block++;
                        }
                        while (--numBlocks);
                        RwRasterUnlock(raster);
                    }
                }

                hasAlpha = FALSE;

            foundAlpha:
                rasExt->alpha = (RwUInt8)hasAlpha;

                if (!rasExt->alpha)
                {
                    raster->cFormat &= ~(rwRASTERFORMATPIXELFORMATMASK >> 8);
                    raster->cFormat |= rwRASTERFORMAT565 >> 8;
                    return raster;
                }
                else
                {
                    raster->depth = 16;
                    raster->cFormat &= ~(rwRASTERFORMATPIXELFORMATMASK >> 8);
                    raster->cFormat |= rwRASTERFORMAT1555 >> 8;
                    return raster;
                }
            }
            else if (rasExt->d3dFormat == D3DFMT_DXT2 || rasExt->d3dFormat == D3DFMT_DXT3 ||
                     rasExt->d3dFormat == D3DFMT_DXT4 || rasExt->d3dFormat == D3DFMT_DXT5)
            {
                rasExt->alpha = 1;
                raster->depth = 16;
                raster->cFormat &= ~(rwRASTERFORMATPIXELFORMATMASK >> 8);
                raster->cFormat |= rwRASTERFORMAT4444 >> 8;
                return raster;
            }
            else
            {
                rasExt->alpha = _rwD3D9PixelFormatInfo[rasExt->d3dFormat].alpha;
                raster->depth = _rwD3D9PixelFormatInfo[rasExt->d3dFormat].depth;
                raster->cFormat &= ~(rwRASTERFORMATPIXELFORMATMASK >> 8);
                raster->cFormat |= _rwD3D9PixelFormatInfo[rasExt->d3dFormat].rwFormat;
                return raster;
            }
        }
        else
        {
            if ((ddsh.ddspf.dwFlags & DDS_ALPHAPIXELS) || ddsh.ddspf.dwABitMask)
            {
                rasExt->alpha = 1;
                return raster;
            }
            else
            {
                rasExt->alpha = 0;
                return raster;
            }
        }
    }

    /* The format can't be used: decompress or convert it to an image, and make the raster from that */
    pixelFormat = 0;

    if (ddsh.ddspf.dwFlags == DDS_FOURCC)
    {
        size = ddsh.dwPitchOrLinearSize;
        if (size == 0)
        {
            if (ddsh.ddspf.dwFourCC >= D3DFMT_DXT1 && ddsh.ddspf.dwFourCC <= D3DFMT_DXT5)
            {
                RwUInt32 blocksWide, blocksHigh;

                if (ddsh.ddspf.dwFourCC == D3DFMT_DXT1)
                {
                    shift = DXT1BLOCKBYTESSHIFT;
                }
                else if (ddsh.ddspf.dwFourCC == D3DFMT_DXT2 || ddsh.ddspf.dwFourCC == D3DFMT_DXT3 ||
                         ddsh.ddspf.dwFourCC == D3DFMT_DXT4 || ddsh.ddspf.dwFourCC == D3DFMT_DXT5)
                {
                    shift = DXTALPHABLOCKBYTESSHIFT;
                }

                blocksWide = ddsh.dwWidth >> DXTBLOCKWIDTHSHIFT;
                if (blocksWide == 0)
                {
                    blocksWide = 1;
                }

                blocksHigh = ddsh.dwHeight >> DXTBLOCKHEIGHTSHIFT;
                if (blocksHigh == 0)
                {
                    blocksHigh = 1;
                }

                size = (blocksHigh * blocksWide) << shift;
            }
            else
            {
                stride = (_rwD3D9PixelFormatInfo[ddsh.ddspf.dwFourCC].depth >> 3) * ddsh.dwWidth;
                size = stride * ddsh.dwHeight;
            }
        }
    }
    else if (ddsh.dwHeaderFlags & DDS_HEADER_FLAGS_LINEARSIZE)
    {
        size = ddsh.dwPitchOrLinearSize;

        if (ddsh.ddspf.dwRGBBitCount == 8)
        {
            stride = ddsh.dwWidth;
        }
        else if (ddsh.ddspf.dwRGBBitCount == 16)
        {
            stride = ddsh.dwWidth * 2;
        }
        else if (ddsh.ddspf.dwRGBBitCount == 24)
        {
            stride = ddsh.dwWidth * 3;
        }
        else if (ddsh.ddspf.dwRGBBitCount == 32)
        {
            stride = ddsh.dwWidth * 4;
        }
        else if (ddsh.ddspf.dwRGBBitCount == 64)
        {
            stride = ddsh.dwWidth * 8;
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
        {
            stride = ddsh.dwWidth * 4;
        }
        else
        {
            stride = ddsh.dwWidth * 2;
        }
    }
    else
    {
        if (ddsh.dwPitchOrLinearSize == 0)
        {
            if (ddsh.ddspf.dwRGBBitCount == 8)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth;
            }
            else if (ddsh.ddspf.dwRGBBitCount == 16)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 2;
            }
            else if (ddsh.ddspf.dwRGBBitCount == 24)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 3;
            }
            else if (ddsh.ddspf.dwRGBBitCount == 32)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 4;
            }
            else if (ddsh.ddspf.dwRGBBitCount == 64)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 8;
            }
            else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 4;
            }
            else
            {
                ddsh.dwPitchOrLinearSize = ddsh.dwWidth * 2;
            }
        }

        /* size before stride, as the exe and the SDK object both order them (the size's copy into its register ahead
           of the stride's store): the FOURCC path then jumps into this path's imul, as in the original (m81) */
        size = ddsh.dwPitchOrLinearSize * ddsh.dwHeight;
        stride = ddsh.dwPitchOrLinearSize;
    }

    pixels = (RwUInt8 *)RwMalloc(size, rwMEMHINTDUR_FUNCTION | rwID_IMAGE);

    if (RwStreamRead(stream, pixels, size) != size)
    {
        RwFree(pixels);
        return NULL;
    }

    image = RwImageCreate(ddsh.dwWidth, ddsh.dwHeight, 32);
    if (image == NULL)
    {
        RwFree(pixels);
        return NULL;
    }

    RwImageAllocatePixels(image);

    if (ddsh.ddspf.dwFlags == DDS_FOURCC)
    {
        switch (ddsh.ddspf.dwFourCC)
        {
            case D3DFMT_DXT1:
                pixelFormat = _rwD3D9DecompressDXT1(ddsh.dwWidth, ddsh.dwHeight, (RwUInt32 *)image->cpPixels,
                                                    (const RwUInt16 *)pixels)
                                  ? rwRASTERFORMAT1555
                                  : rwRASTERFORMAT565;
                break;

            case D3DFMT_DXT2:
            case D3DFMT_DXT3:
                pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
                _rwD3D9DecompressDXT3(ddsh.dwWidth, ddsh.dwHeight, (RwUInt32 *)image->cpPixels,
                                      (const RwUInt16 *)pixels);
                break;

            case D3DFMT_DXT4:
            case D3DFMT_DXT5:
                pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
                _rwD3D9DecompressDXT5(ddsh.dwWidth, ddsh.dwHeight, (RwUInt32 *)image->cpPixels,
                                      (const RwUInt16 *)pixels);
                break;

            case D3DFMT_A16B16G16R16:
                if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
                {
                    pixelFormat = rwRASTERFORMAT8888;
                }
                else
                {
                    pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444
                                                                                  : rwRASTERFORMAT1555;
                }

                for (y = 0; y < ddsh.dwHeight; y++)
                {
                    RwUInt8 *dst = image->cpPixels + image->stride * y;
                    const RwUInt8 *src = pixels + stride * y;

                    for (x = 0; x < ddsh.dwWidth; x++)
                    {
                        dst[0] = src[1];
                        dst[1] = src[3];
                        dst[2] = src[5];
                        dst[3] = src[7];
                        dst += 4;
                        src += 8;
                    }
                }
                break;
        }
    }
    else if (ddsh.ddspf.dwFlags == DDS_RGB)
    {
        if (ddsh.ddspf.dwRGBBitCount == 24)
        {
            pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_X8R8G8B8) ? rwRASTERFORMAT888 : rwRASTERFORMAT565;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                const RwUInt8 *src = pixels + stride * y; /* src before dst (class O, #3296) */
                RwUInt8 *dst = image->cpPixels + image->stride * y;

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    dst[0] = src[2];
                    dst[1] = src[1];
                    dst[2] = src[0];
                    dst[3] = 0xff;
                    dst += 4;
                    src += 3;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
        {
            pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_X8R8G8B8) ? rwRASTERFORMAT888 : rwRASTERFORMAT565;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt32 *src = (const RwUInt32 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt32 c = *src++;

                    dst[0] = (RwUInt8)(c >> 16);
                    dst[1] = (RwUInt8)(c >> 8);
                    dst[2] = (RwUInt8)c;
                    dst[3] = 0xff;
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_565)
        {
            pixelFormat = rwRASTERFORMAT565;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt16 *src = (const RwUInt16 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt16 c = *src++;

                    dst[0] = (RwUInt8)((c >> 8) & 0xf8);
                    dst[1] = (RwUInt8)((c >> 3) & 0xfc);
                    dst[2] = (RwUInt8)(c << 3);
                    dst[3] = 0xff;
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_332)
        {
            pixelFormat = rwRASTERFORMAT565;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt8 *src = pixels + stride * y;

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt8 c = src[x];

                    dst[0] = (RwUInt8)(c & 0xe0);
                    dst[1] = (RwUInt8)((c & 0x1c) << 3);
                    dst[2] = (RwUInt8)(c << 6);
                    dst[3] = 0xff;
                    dst += 4;
                }
            }
        }
    }
    else if (ddsh.ddspf.dwFlags == DDS_RGBA)
    {
        if (ddsh.ddspf.dwRBitMask == DDS_RMASK_8888)
        {
            if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
            {
                pixelFormat = rwRASTERFORMAT8888;
            }
            else
            {
                pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
            }

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt32 *src = (const RwUInt32 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt32 c = *src++;

                    dst[0] = (RwUInt8)(c >> 16);
                    dst[1] = (RwUInt8)(c >> 8);
                    dst[2] = (RwUInt8)c;
                    dst[3] = (RwUInt8)(c >> 24);
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_1555)
        {
            pixelFormat = rwRASTERFORMAT1555;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt16 *src = (const RwUInt16 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt16 c = *src;

                    if (c & 0x8000)
                    {
                        dst[3] = 0xff;
                    }
                    else
                    {
                        dst[3] = 0;
                    }
                    src++;
                    dst[0] = (RwUInt8)((c >> 7) & 0xf8);
                    dst[1] = (RwUInt8)((c >> 2) & 0xf8);
                    dst[2] = (RwUInt8)(c << 3);
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_4444)
        {
            pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt16 *src = (const RwUInt16 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt16 c = *src++;

                    dst[3] = (RwUInt8)((c >> 8) & 0xf0);
                    dst[0] = (RwUInt8)((c >> 4) & 0xf0);
                    dst[1] = (RwUInt8)(c & 0xf0);
                    dst[2] = (RwUInt8)(c << 4);
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_MASK_10)
        {
            if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
            {
                pixelFormat = rwRASTERFORMAT8888;
            }
            else
            {
                pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
            }

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt32 *src = (const RwUInt32 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt32 c = *src++;

                    dst[0] = (RwUInt8)(c >> 22);
                    dst[1] = (RwUInt8)(c >> 12);
                    dst[2] = (RwUInt8)(c >> 2);
                    dst[3] = (RwUInt8)((c >> 30) * 0x55);
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwRBitMask == DDS_RMASK_332)
        {
            pixelFormat = rwRASTERFORMAT4444;

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt16 *src = (const RwUInt16 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt16 c = *src++;

                    dst[0] = (RwUInt8)(c & 0xe0);
                    dst[1] = (RwUInt8)((c & 0x1c) << 3);
                    dst[2] = (RwUInt8)(c << 6);
                    dst[3] = (RwUInt8)(c >> 8);
                    dst += 4;
                }
            }
        }
        else if (ddsh.ddspf.dwBBitMask == DDS_MASK_10)
        {
            if (_rwD3D9CheckValidTextureFormat(D3DFMT_A8R8G8B8))
            {
                pixelFormat = rwRASTERFORMAT8888;
            }
            else
            {
                pixelFormat = _rwD3D9CheckValidTextureFormat(D3DFMT_A4R4G4B4) ? rwRASTERFORMAT4444 : rwRASTERFORMAT1555;
            }

            for (y = 0; y < ddsh.dwHeight; y++)
            {
                RwUInt8 *dst = image->cpPixels + image->stride * y;
                const RwUInt32 *src = (const RwUInt32 *)(pixels + stride * y);

                for (x = 0; x < ddsh.dwWidth; x++)
                {
                    RwUInt32 c = *src++;

                    dst[0] = (RwUInt8)(c >> 2);
                    dst[1] = (RwUInt8)(c >> 12);
                    dst[2] = (RwUInt8)(c >> 22);
                    dst[3] = (RwUInt8)((c >> 30) * 0x55);
                    dst += 4;
                }
            }
        }
    }

    RwFree(pixels);

    if (rasterFormat)
    {
        rasterFormat |= rwRASTERFORMATAUTOMIPMAP;
    }

    raster = RwRasterCreate(ddsh.dwWidth, ddsh.dwHeight, 0, pixelFormat | rasterFormat | rwRASTERTYPETEXTURE);
    if (raster == NULL)
    {
        RwImageDestroy(image);
        return NULL;
    }

    if (image->width != raster->width || image->height != raster->height)
    {
        RwImage *resampled = RwImageCreateResample(image, raster->width, raster->height);

        RwImageDestroy(image);
        image = resampled;
    }

    RwRasterSetFromImage(raster, image);

    RwImageDestroy(image);

    return raster;
}


RwTexture *RwD3D9DDSTextureRead(const RwChar *name, const RwChar *maskname)
{
    RwChar fullPathName[256]; /* room for the image path and the file name */
    const RwChar *path = RwImageGetPath();
    RwStream *stream;
    RwRaster *raster;
    RwTexture *texture;

    if (_rwpathisabsolute(name) != TRUE && path != NULL && path[0] != '\0')
    {
        /* Each element of the image path in turn */
        while (path != NULL && path[0] != '\0')
        {
            const RwChar *nextPath;
            RwInt32 pathLength;

            /* searched twice, as in baimage.c's path loop */
            nextPath = rwstrchr(path, ';');
            nextPath = rwstrchr(path, ';');
            if (nextPath != NULL)
            {
                pathLength = (RwInt32)(nextPath - path);
                nextPath++;
            }
            else
            {
                pathLength = (RwInt32)rwstrlen(path);
            }

            memcpy(fullPathName, path, pathLength);
            rwstrcpy(&fullPathName[pathLength], name);
            rwstrcat(fullPathName, RWSTRING(".dds"));

            if (RWSRCGLOBAL(fileFuncs).rwfexist(fullPathName))
            {
                stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, fullPathName);
                if (stream == NULL)
                {
                    return NULL;
                }

                raster = RwD3D9RasterStreamReadDDS(stream);

                RwStreamClose(stream, NULL);

                if (raster == NULL)
                {
                    return NULL;
                }

                texture = RwTextureCreate(raster);
                if (texture == NULL)
                {
                    return NULL;
                }

                if (RwRasterGetFormat(raster) & rwRASTERFORMATMIPMAP)
                {
                    RwTextureSetFilterMode(texture, rwFILTERLINEARMIPLINEAR);
                }
                else
                {
                    RwTextureSetFilterMode(texture, rwFILTERLINEAR);
                }

                RwTextureSetName(texture, name);

                return texture;
            }

            path = nextPath;
        }
    }
    else
    {
        /* An absolute path: the texture's name is the file's, past the last backslash */
        const RwChar *baseName = name + rwstrlen(name);

        while (--baseName >= name && *baseName != '\\')
        {
        }

        rwstrcpy(fullPathName, name);
        rwstrcat(fullPathName, RWSTRING(".dds"));

        if (RWSRCGLOBAL(fileFuncs).rwfexist(fullPathName))
        {
            stream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, fullPathName);
            if (stream == NULL)
            {
                return NULL;
            }

            raster = RwD3D9RasterStreamReadDDS(stream);

            RwStreamClose(stream, NULL);

            if (raster == NULL)
            {
                return NULL;
            }

            texture = RwTextureCreate(raster);
            if (texture == NULL)
            {
                return NULL;
            }

            if (RwRasterGetFormat(raster) & rwRASTERFORMATMIPMAP)
            {
                RwTextureSetFilterMode(texture, rwFILTERLINEARMIPLINEAR);
            }
            else
            {
                RwTextureSetFilterMode(texture, rwFILTERLINEAR);
            }

            RwTextureSetName(texture, baseName + 1);

            return texture;
        }
    }

    RWERRORCORE((E_RW_READTEXMASK, name, RWSTRING("(null)")));

    return NULL;
}

RwBool RwD3D9RasterIsCompressed(const RwRaster *raster)
{
    const _rwD3D9RasterExt *rasExt = RASTEREXTFROMRASTER(raster);

    return (rasExt->compressed != 0);
}
