#include "d3d9device.h"
#include <rpworld.h>

#include <string.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/d3d9/d3d9vertexdeclaration.c#1 $";

/* Instancing into the vertex formats of D3D9 vertex declarations (the SDK's world/pipe/p2/d3d9/d3d9vertexdeclaration.c,
   rpworld.lib's d3d9vertexdeclaration.obj, which has the game's bytes). Android's driver is OpenGL, so only RenderWare's
   names carry over: function and global names are the SDK object's symbols, and the bodies come from the asm */

/* _rpD3D9VertexDeclarationInstTangent leaves a tangent's component alone for a triangle whose texture mapping's
   determinant (cp.x) is no bigger than this: a degenerate mapping */
#define D3D9TANGENTEPSILON 1e-12f /* real name unknown */

/* The instancers' bare numbers are the D3DDECLTYPEs' own ranges, which each case names: a normalised type's largest
   value is 255 for UBYTE4N and D3DCOLOR, 32767 for SHORT*N, 65535 for USHORT*N and 511 for DEC3N's signed 10-bit
   fields (masked with 0x3ff, packed at bits 0, 10 and 20). A weights instancer writes the last weight as the largest
   value minus the others, so the weights still sum to one after rounding (`0xff - ...`, `32767 - ...`). Subscripts 0-3
   are the components (x, y, z, w; D3DCOLOR's bytes are b, g, r, a); an RwRGBA source is 4 bytes and a triangle list
   takes 3 indices a triangle. The readers undo the same packing (10-bit fields: 0x3ff, >> 10, >> 20) (#4452) */

/* The size of each D3DDECLTYPE, in bytes */
static const RwUInt32 D3D9VertexTypeSize[D3DDECLTYPE_UNUSED] = {
    4,  /* D3DDECLTYPE_FLOAT1 */
    8,  /* D3DDECLTYPE_FLOAT2 */
    12, /* D3DDECLTYPE_FLOAT3 */
    16, /* D3DDECLTYPE_FLOAT4 */
    4,  /* D3DDECLTYPE_D3DCOLOR */
    4,  /* D3DDECLTYPE_UBYTE4 */
    4,  /* D3DDECLTYPE_SHORT2 */
    8,  /* D3DDECLTYPE_SHORT4 */
    4,  /* D3DDECLTYPE_UBYTE4N */
    4,  /* D3DDECLTYPE_SHORT2N */
    8,  /* D3DDECLTYPE_SHORT4N */
    4,  /* D3DDECLTYPE_USHORT2N */
    8,  /* D3DDECLTYPE_USHORT4N */
    4,  /* D3DDECLTYPE_UDEC3 */
    4,  /* D3DDECLTYPE_DEC3N */
    4,  /* D3DDECLTYPE_FLOAT16_2 */
    8   /* D3DDECLTYPE_FLOAT16_4 */
};

/* The three 10-bit fields of D3DDECLTYPE_UDEC3 and D3DDECLTYPE_DEC3N */
#define D3D9PACKDEC3(x, y, z) ((((((z) & 0x3ff) << 10) | ((y) & 0x3ff)) << 10) | ((x) & 0x3ff))

RwUInt32
_rpD3D9VertexDeclarationGetSize(RwUInt32 type)
{
    return D3D9VertexTypeSize[type];
}

RwUInt32
_rpD3D9VertexDeclarationGetStride(const void *vertexDeclaration)
{
    const D3DVERTEXELEMENT9 *element = (const D3DVERTEXELEMENT9 *)vertexDeclaration;
    RwUInt32 stride = 0;

    while (element->Type < D3DDECLTYPE_UNUSED)
    {
        stride += D3D9VertexTypeSize[element->Type];

        element++;
    }

    return stride;
}

/* (rwcom, 2026-11-13) Why the last 4 lines can't come from the bracket classes found so far: read the four temporaries'
   numbers mod 4 off the last `commute` lines of the D3DCOLOR (line of dst[2]) and UBYTE4N (dst[0]) remainders, one
   compile per class. Each class adds a fixed vector to (D3DCOLOR dst+1, D3DCOLOR dst[0], UBYTE4N dst[2],
   UBYTE4N dst[1]) per bracket pair: D3DCOLOR y or w (1,3,1,1), D3DCOLOR z or UBYTE4N z (1,3,3,3), UBYTE4N y or w
   (0,0,0,2), and any later case's product, FLOAT4's `(src->w)` copy or DEC3N's `(src->z)` compare (1,1,1,1) (UBYTE4N's
   dst[1] temporary jumps by 32 between pools, 1604 against 1572, keeping its number mod 4). Now (0,1,2,0); the SDK
   object needs D3DCOLOR's two at 0 or 1 with dst+1's the higher (tv numbers' ranks 0x0022/0x4022 below _res's 0x451b)
   and UBYTE4N's at >= 1 and 0. With t and g the counts of the first two classes and of the last, D3DCOLOR's pair differs by
   -1 - 2t (always odd, so never a tie), dst+1 > dst[0] needs dst+1 at 1, i.e. t + g odd, and UBYTE4N's dst[1] is then
   t + g + 2(...), odd too: no count of these brackets can do it. It needs a node that moves UBYTE4N's dst[1] temporary by an odd amount against the others. No node: brackets
   round the `src->x >= 1.0f` compares, FLOAT1's copy, `(RwReal)(255)` for 255.0f, and the remainders' terms in any
   of the six orders (the same temporaries, the same 4 lines) */
/* (rwsdk3, 2026-11-13) rpworld.lib's object equals the exe (sdk-vs-exe 26 was the jump table after the code). 40 lines
   off it -> 4 with ONE bracket, round D3DCOLOR's `src->y * 255.0f`: the 0xff - ... remainders are sorted by rank, the
   inlined RwFastRealToUInt32's _res (2.451b in UBYTE4N's case 2.3f7b) against two [tv<n>+0] reads ranked by n mod 4
   (0x0022, 0x4022, 0x8022, 0xc022); one paren node renumbers the temporaries (967/1026 -> 968/1029, 1445/1535 ->
   1450/1604), which puts _res first in D3DCOLOR and gives UBYTE4N the SDK object's dst[2], _res, dst[1] exactly. Left:
   D3DCOLOR subtracts dst[0] (tv1029, 0x4022) before dst[1] (tv968, 0x0022), the SDK object dst[1] first: it wants
   dst+1's temporary at 1 mod 4 and dst[0]'s at 0. A bracket at D3DCOLOR's y or w moves them +1/+3, at D3DCOLOR's z or
   UBYTE4N's z another way, at UBYTE4N's y or w another (the renumbering isn't in source order); 64 combinations of
   0-3 brackets in those three classes and the remainder line bracketed every way (integer brackets are no node)
   reach 4 at best (y bracketed; or D3DCOLOR y 3 + z 2). The bracket is a probe, not the original's text */
/* (rw5a) SHORT4N/USHORT4N match with the remainder (dst[0]) stored after the three others. D3DCOLOR matches written
   `dst[2] = 0xff - dst[3]; dst[2] -= dst[1]; dst[2] -= dst[0];` (not kept: UBYTE4N, the one byte case left, matched no
   such split, order of terms, casts or store order in a batch of ~1000 forms: the original subtracts dst[2] from
   memory, then dst[3] from al, then loads dst[1]; VC6 picks dst[1] first whatever the source says). */
/* (rw4) 300 -> 55 instructions under VC6 with each loop walking a copy of mem, as the matched InstV3d does (the
   original's form, below). Left: D3DCOLOR's and UBYTE4N's 0xff - ... remainder, where the original loads each byte into al and
   subtracts it and VC6 subtracts them from memory, and the SHORT4N/USHORT4N remainders' register order. Unchanged:
   a cast, the three summed in brackets, other orders, each bracketed, and the fields as function-level locals */
/* The 9044 compiler, as _rpD3D9VertexDeclarationInstV2d: the original keeps the temporaries of the inlined
   RwFastRealToUInt32 in the dead argument slots and a 16-byte frame, where cl gives them a 32-byte frame of their own;
   the loops and the D3DCOLOR and UBYTE4N cases' constants also take other registers. Each case returning on its own
   had cl fold the size to a constant */
/* (v6m, 2026-11-26) MATCHES with plain reads in both remainders, each case declaring its own dst in a block. VC6
   numbers its address temporaries through the whole function, and a block-scoped dst per case moves D3DCOLOR's and
   UBYTE4N's remainder reads to the classes (number mod 4) that rank them where the SDK object has them; it moves the
   forwarded dst[3] terms' ranks too (commute log, classes of D3DCOLOR's dst+1, dst+0 and UBYTE4N's dst+2, dst+1:
   (1, 0) under _res 2.42db, (3, 1) either side of _res 2.413b). With one function-level dst the plain function is 13 lines off: (3, 2) above _res 2.451b and (1, 3)
   above _res 2.3f7b. Earlier notes follow. */
/* (rwtag, 2026-11-15) MATCHED (0 against rpworld.lib's d3d9vertexdeclaration.obj) with volatile byte reads in the
   D3DCOLOR and UBYTE4N remainders (#2668, now gone), which kept the subtraction order; rwsdk3's probe bracket round
   `src->y * 255.0f` isn't needed with them. (rwnat, 2026-11-15) UBYTE4N's volatile read is not needed and is gone;
   D3DCOLOR's two remain. There the SDK object loads dst[1] and dst[0] into al and subtracts the register, where VC6
   folds each plain load into `sub bl, [mem]` (FoldLoadIntoUse: a temp with a def and one use that can take memory).
   Unchanged (36 lines): casts of the sum or each byte to RwUInt8/RwUInt32/RwInt32, 255, 0xff - (a + b + c), the
   remainder as `-=` statements (c4: 37) */
/* As _rpD3D9VertexDeclarationInstV3d, each loop walks a copy of mem, dst, the original's own pointer (see
   _rpD3D9VertexDeclarationInstIndices) */
/* (rwsweep, 2026-11-15) OPERAND RANK (commute), not scheduling or allocation: still 4 lines off
   d3d9vertexdeclaration.obj, all in D3DCOLOR's `0xff - ...` remainder, where the SDK object subtracts dst[0] ([ecx])
   before dst[-1] and every register is already the SDK's. The requirement is rwcom's below: dst+1's temporary at 1
   mod 4 and dst[0]'s at 0, with UBYTE4N's kept, which no count of the known bracket classes reaches. #2618's stepped
   pointer doesn't apply: the remainder's operands are loads, and the stores are already in the SDK's order */
RwUInt32
_rpD3D9VertexDeclarationInstWeights(RwUInt32 type, RwUInt8 *mem, const RwV4d *src, RwInt32 numVerts, RwUInt32 stride)
{
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                *((RwReal *)dst) = src->x;

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_FLOAT2:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                ((RwReal *)dst)[0] = src->x;
                ((RwReal *)dst)[1] = src->y;

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_FLOAT3:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                *((RwV4d *)dst) = *src;

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_FLOAT4:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                ((RwReal *)dst)[0] = src->x;
                ((RwReal *)dst)[1] = src->y;
                ((RwReal *)dst)[2] = src->z;
                ((RwReal *)dst)[3] = src->w;

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_D3DCOLOR:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                if (src->x >= 1.0f)
                {
                    dst[2] = 0xff;
                    dst[1] = 0;
                    dst[0] = 0;
                    dst[3] = 0;
                }
                else
                {
                    dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
                    dst[0] = (RwUInt8)RwFastRealToUInt32(src->z * 255.0f);
                    dst[3] = (RwUInt8)RwFastRealToUInt32(src->w * 255.0f);
                    /* VC6 sorts this remainder as one sum by rank, highest first: the forwarded dst[3] (stored after
                       the last inlined asm; _res, 2.42db) and the re-read bytes, ranked by their address temporaries'
                       numbers mod 4 (2.4022 for 1, 2.0022 for 0). With dst declared in each case's own block, dst+1's
                       temporary is 1 mod 4 and dst+0's 0, so both come after dst[3] in the SDK object's order and are
                       loaded into al (v6m, 2026-11-26) */
                    dst[2] = 0xff - dst[3] - dst[1] - dst[0];
                }

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_UBYTE4:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                dst[0] = (RwUInt8)RwFastRealToUInt32(src->x);
                dst[1] = (RwUInt8)RwFastRealToUInt32(src->y);
                dst[2] = (RwUInt8)RwFastRealToUInt32(src->z);
                dst[3] = (RwUInt8)RwFastRealToUInt32(src->w);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_SHORT2:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
                ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_SHORT4:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
                ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);
                ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(src->z);
                ((RwInt16 *)dst)[3] = (RwInt16)RwFastRealToUInt32(src->w);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_UBYTE4N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                if (src->x >= 1.0f)
                {
                    dst[0] = 0xff;
                    dst[1] = 0;
                    dst[2] = 0;
                    dst[3] = 0;
                }
                else
                {
                    dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
                    dst[2] = (RwUInt8)RwFastRealToUInt32(src->z * 255.0f);
                    dst[3] = (RwUInt8)RwFastRealToUInt32(src->w * 255.0f);
                    /* As D3DCOLOR's: dst+2's temporary is 3 mod 4 (2.c022) and ranks above the forwarded dst[3]
                       (_res, 2.413b), dst+1's is 1 mod 4 (2.4022) and ranks below it, the SDK object's order (v6m,
                       2026-11-26; aud73 corrected dst+1's class, which v6m's model expected at 0) */
                    dst[0] = 0xff - dst[2] - dst[3] - dst[1];
                }

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_SHORT2N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                const RwUInt32 x = RwFastRealToUInt32(src->x * 32767.0f);

                ((RwInt16 *)dst)[0] = (RwInt16)x;
                ((RwInt16 *)dst)[1] = (RwInt16)(32767 - x);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_SHORT4N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                const RwUInt32 y = RwFastRealToUInt32(src->y * 32767.0f);
                const RwUInt32 z = RwFastRealToUInt32(src->z * 32767.0f);
                const RwUInt32 w = RwFastRealToUInt32(src->w * 32767.0f);

                ((RwInt16 *)dst)[1] = (RwInt16)y;
                ((RwInt16 *)dst)[2] = (RwInt16)z;
                ((RwInt16 *)dst)[3] = (RwInt16)w;
                ((RwInt16 *)dst)[0] = (RwInt16)(32767 - w - z - y);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_USHORT2N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                const RwUInt32 x = RwFastRealToUInt32(src->x * 65535.0f);

                ((RwUInt16 *)dst)[0] = (RwUInt16)x;
                ((RwUInt16 *)dst)[1] = (RwUInt16)(65535 - x);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_USHORT4N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                const RwUInt32 y = RwFastRealToUInt32(src->y * 65535.0f);
                const RwUInt32 z = RwFastRealToUInt32(src->z * 65535.0f);
                const RwUInt32 w = RwFastRealToUInt32(src->w * 65535.0f);

                ((RwUInt16 *)dst)[1] = (RwUInt16)y;
                ((RwUInt16 *)dst)[2] = (RwUInt16)z;
                ((RwUInt16 *)dst)[3] = (RwUInt16)w;
                ((RwUInt16 *)dst)[0] = (RwUInt16)(65535 - w - z - y);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_UDEC3:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                const RwUInt32 x = RwFastRealToUInt32(src->x);
                const RwUInt32 y = RwFastRealToUInt32(src->y);
                const RwUInt32 z = RwFastRealToUInt32(src->z);

                *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);

                src++;
                dst += stride;
            }
            break;
        }

    case D3DDECLTYPE_DEC3N:
        {
            RwUInt8 *dst = mem;

            for (i = 0; i < numVerts; i++)
            {
                if (src->z < (1.0f / 511.0f))
                {
                    const RwUInt32 x = RwFastRealToUInt32(src->x * 511.0f) & 0x3ff;

                    *((RwUInt32 *)dst) = ((511 - x) << 10) | x;
                }
                else
                {
                    const RwUInt32 y = RwFastRealToUInt32(src->y * 511.0f) & 0x3ff;
                    const RwUInt32 z = RwFastRealToUInt32(src->z * 511.0f) & 0x3ff;

                    *((RwUInt32 *)dst) = (((z << 10) | y) << 10) | (511 - z - y);
                }

                src++;
                dst += stride;
            }
            break;
        }
    }

    return D3D9VertexTypeSize[type];
}

/* As _rpD3D9VertexDeclarationInstIndices, each loop walks a copy of mem, dst, the original's own pointer: stepping mem
   itself, VC6 9044 (the SDK object's compiler) loads it after testing numVerts where the original loads it before
   (300 instructions off) */
RwUInt32
_rpD3D9VertexDeclarationInstV3d(RwUInt32 type, RwUInt8 *mem, const RwV3d *src, RwInt32 numVerts, RwUInt32 stride)
{
    RwUInt8 *dst;
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            *((RwReal *)dst) = src->x;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = src->x;
            ((RwReal *)dst)[1] = src->y;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT3:
        if (stride == sizeof(RwV3d))
        {
            memcpy(mem, src, numVerts * sizeof(RwV3d));
        }
        else
        {
            dst = mem;
            for (i = 0; i < numVerts; i++)
            {
                *((RwV3d *)dst) = *src;

                src++;
                dst += stride;
            }
        }
        break;

    case D3DDECLTYPE_FLOAT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = src->x;
            ((RwReal *)dst)[1] = src->y;
            ((RwReal *)dst)[2] = src->z;
            ((RwReal *)dst)[3] = 1.0f;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_D3DCOLOR:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[2] = (RwUInt8)RwFastRealToUInt32(src->x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
            dst[0] = (RwUInt8)RwFastRealToUInt32(src->z * 255.0f);
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32(src->x);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y);
            dst[2] = (RwUInt8)RwFastRealToUInt32(src->z);
            dst[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(src->z);
            ((RwInt16 *)dst)[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32(src->x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
            dst[2] = (RwUInt8)RwFastRealToUInt32(src->z * 255.0f);
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y * 32767.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y * 32767.0f);
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(src->z * 32767.0f);
            ((RwInt16 *)dst)[3] = 32767;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(src->x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(src->y * 65535.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(src->x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(src->y * 65535.0f);
            ((RwUInt16 *)dst)[2] = (RwUInt16)RwFastRealToUInt32(src->z * 65535.0f);
            ((RwUInt16 *)dst)[3] = 65535;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UDEC3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            const RwUInt32 x = RwFastRealToUInt32(src->x);
            const RwUInt32 y = RwFastRealToUInt32(src->y);
            const RwUInt32 z = RwFastRealToUInt32(src->z);

            *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_DEC3N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            const RwUInt32 x = RwFastRealToUInt32(src->x * 511.0f);
            const RwUInt32 y = RwFastRealToUInt32(src->y * 511.0f);
            const RwUInt32 z = RwFastRealToUInt32(src->z * 511.0f);

            *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);

            src++;
            dst += stride;
        }
        break;
    }

    return D3D9VertexTypeSize[type];
}

/* Each normal is unpacked with the SDK's RPV3DFROMVERTEXNORMAL, into a local (the original's 12-byte frame) or, for
   FLOAT3 and FLOAT4, straight into the vertex. As _rpD3D9VertexDeclarationInstIndices, each loop walks a copy of mem,
   the original's own pointer */
RwUInt32
_rpD3D9VertexDeclarationInstV3dComp(RwUInt32 type, RwUInt8 *mem, const RpVertexNormal *src, RwInt32 numVerts,
                                    RwUInt32 stride)
{
    RwUInt8 *dst;
    RwInt32 i;
    RwV3d normal;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            *((RwReal *)dst) = normal.x;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwReal *)dst)[0] = normal.x;
            ((RwReal *)dst)[1] = normal.y;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(*((RwV3d *)dst), *src);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(*((RwV3d *)dst), *src);
            ((RwReal *)dst)[3] = 1.0f;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_D3DCOLOR:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            dst[2] = (RwUInt8)RwFastRealToUInt32(normal.x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(normal.y * 255.0f);
            dst[0] = (RwUInt8)RwFastRealToUInt32(normal.z * 255.0f);
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            dst[0] = (RwUInt8)RwFastRealToUInt32(normal.x);
            dst[1] = (RwUInt8)RwFastRealToUInt32(normal.y);
            dst[2] = (RwUInt8)RwFastRealToUInt32(normal.z);
            dst[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(normal.x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(normal.y);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(normal.x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(normal.y);
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(normal.z);
            ((RwInt16 *)dst)[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            dst[0] = (RwUInt8)RwFastRealToUInt32(normal.x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(normal.y * 255.0f);
            dst[2] = (RwUInt8)RwFastRealToUInt32(normal.z * 255.0f);
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(normal.x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(normal.y * 32767.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(normal.x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(normal.y * 32767.0f);
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(normal.z * 32767.0f);
            ((RwInt16 *)dst)[3] = 32767;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(normal.x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(normal.y * 65535.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(normal.x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(normal.y * 65535.0f);
            ((RwUInt16 *)dst)[2] = (RwUInt16)RwFastRealToUInt32(normal.z * 65535.0f);
            ((RwUInt16 *)dst)[3] = 65535;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UDEC3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            {
                const RwUInt32 x = RwFastRealToUInt32(normal.x);
                const RwUInt32 y = RwFastRealToUInt32(normal.y);
                const RwUInt32 z = RwFastRealToUInt32(normal.z);
            
                *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);
            }

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_DEC3N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            RPV3DFROMVERTEXNORMAL(normal, *src);

            {
                const RwUInt32 x = RwFastRealToUInt32(normal.x * 511.0f);
                const RwUInt32 y = RwFastRealToUInt32(normal.y * 511.0f);
                const RwUInt32 z = RwFastRealToUInt32(normal.z * 511.0f);
            
                *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);
            }

            src++;
            dst += stride;
        }
        break;
    }

    return D3D9VertexTypeSize[type];
}

/* (rwop) VC6's commute log: in the normalized formats' blends VC6 sums the two products by rank, and with a scaleK
   local (numbered $11, first used after invScaleK's $10) the y and z blends' scaleK product ranked 104.0398 against
   invScaleK's 104.0378, so VC6 loaded scaleK first where the original loads invScaleK. Scaling the scale argument in
   place (`scale *= 255.0f`, as the original keeps that weight in scale's own slot) makes it $3, which ranks below
   invScaleK in every blend (60 -> 12 bytes). What was left is the x blend of USHORT2N, USHORT4N and DEC3N only, where
   the original loads the scale product first and VC6 the invScaleK one in every case ([_src1+0] a007 against [_src2+0]
   8007, the same numbers in every case, so no uniform source form can tell the cases apart): bracketing the scale
   product in those three lines makes it a deeper tree (104.810c against 103.a2b0), which matches. Bracketing it in
   every blend, every x blend or all three lines of those cases doesn't (64, 16 and 20 bytes). Accepted as
   readable (maintainer, 2026-11-24; was FAKEMATCH #2265) */
/* (rw4) 373 -> 90 instructions under VC6 with each loop walking a copy of mem (the original's form, as in
   _rpD3D9VertexDeclarationInstIndices). */
/* The 9044 compiler: cl unrolls the plain copy loops, and keeps the temporaries of the inlined
   RwFastRealToUInt32 in locals of its own, where the 9044 compiler reuses dead argument slots; the registers differ
   throughout.
   The original works the normalized formats' two weights out ahead of each loop, keeping one in the scale argument's
   slot */
RwUInt32
_rpD3D9VertexDeclarationInstV3dMorph(RwUInt32 type, RwUInt8 *mem, const RwV3d *src1, const RwV3d *src2, RwReal scale,
                                     RwInt32 numVerts, RwUInt32 stride)
{
    /* the normalized formats blend with both weights scaled to the format's range first */
    RwReal invScaleK;
    RwUInt8 *dst;
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            *((RwReal *)dst) = (src1->x + (src2->x - src1->x) * scale);

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = (src1->x + (src2->x - src1->x) * scale);
            ((RwReal *)dst)[1] = (src1->y + (src2->y - src1->y) * scale);

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = (src1->x + (src2->x - src1->x) * scale);
            ((RwReal *)dst)[1] = (src1->y + (src2->y - src1->y) * scale);
            ((RwReal *)dst)[2] = (src1->z + (src2->z - src1->z) * scale);

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = (src1->x + (src2->x - src1->x) * scale);
            ((RwReal *)dst)[1] = (src1->y + (src2->y - src1->y) * scale);
            ((RwReal *)dst)[2] = (src1->z + (src2->z - src1->z) * scale);
            ((RwReal *)dst)[3] = 1.0f;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_D3DCOLOR:
        invScaleK = (1.0f - scale) * 255.0f;
        scale *= 255.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[2] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->x + scale * src2->x);
            dst[1] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);
            dst[0] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->z + scale * src2->z);
            dst[3] = 0xff;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32((src1->x + (src2->x - src1->x) * scale));
            dst[1] = (RwUInt8)RwFastRealToUInt32((src1->y + (src2->y - src1->y) * scale));
            dst[2] = (RwUInt8)RwFastRealToUInt32((src1->z + (src2->z - src1->z) * scale));
            dst[3] = 1;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32((src1->x + (src2->x - src1->x) * scale));
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32((src1->y + (src2->y - src1->y) * scale));

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32((src1->x + (src2->x - src1->x) * scale));
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32((src1->y + (src2->y - src1->y) * scale));
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32((src1->z + (src2->z - src1->z) * scale));
            ((RwInt16 *)dst)[3] = 1;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4N:
        invScaleK = (1.0f - scale) * 255.0f;
        scale *= 255.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->x + scale * src2->x);
            dst[1] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);
            dst[2] = (RwUInt8)RwFastRealToUInt32(invScaleK * src1->z + scale * src2->z);
            dst[3] = 0xff;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2N:
        invScaleK = (1.0f - scale) * 32767.0f;
        scale *= 32767.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(invScaleK * src1->x + scale * src2->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4N:
        invScaleK = (1.0f - scale) * 32767.0f;
        scale *= 32767.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(invScaleK * src1->x + scale * src2->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);
            ((RwInt16 *)dst)[2] = (RwInt16)RwFastRealToUInt32(invScaleK * src1->z + scale * src2->z);
            ((RwInt16 *)dst)[3] = 32767;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT2N:
        invScaleK = (1.0f - scale) * 65535.0f;
        scale *= 65535.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            /* the bracket loads the scale product first (see the note above the function) */
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(invScaleK * src1->x + (scale * src2->x));
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT4N:
        invScaleK = (1.0f - scale) * 65535.0f;
        scale *= 65535.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            /* the bracket loads the scale product first (see the note above the function) */
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(invScaleK * src1->x + (scale * src2->x));
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);
            ((RwUInt16 *)dst)[2] = (RwUInt16)RwFastRealToUInt32(invScaleK * src1->z + scale * src2->z);
            ((RwUInt16 *)dst)[3] = 65535;

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UDEC3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            {
                const RwUInt32 x = RwFastRealToUInt32((src1->x + (src2->x - src1->x) * scale));
                const RwUInt32 y = RwFastRealToUInt32((src1->y + (src2->y - src1->y) * scale));
                const RwUInt32 z = RwFastRealToUInt32((src1->z + (src2->z - src1->z) * scale));
            
                *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);
            }

            src1++;
            src2++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_DEC3N:
        invScaleK = (1.0f - scale) * 511.0f;
        scale *= 511.0f;

        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            {
                /* the bracket loads the scale product first (see the note above the function) */
                const RwUInt32 x = RwFastRealToUInt32(invScaleK * src1->x + (scale * src2->x));
                const RwUInt32 y = RwFastRealToUInt32(invScaleK * src1->y + scale * src2->y);
                const RwUInt32 z = RwFastRealToUInt32(invScaleK * src1->z + scale * src2->z);
            
                *((RwUInt32 *)dst) = D3D9PACKDEC3(x, y, z);
            }

            src1++;
            src2++;
            dst += stride;
        }
        break;
    }

    return D3D9VertexTypeSize[type];
}

/* As _rpD3D9VertexDeclarationInstIndices, each loop walks a copy of mem, dst, the original's own pointer: stepping mem
   itself, VC6 9044 (the SDK object's compiler) loads it after testing numVerts where the original loads it before
   (300 instructions off) */
RwUInt32
_rpD3D9VertexDeclarationInstV2d(RwUInt32 type, RwUInt8 *mem, const RwV2d *src, RwInt32 numVerts, RwUInt32 stride)
{
    RwUInt8 *dst;
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            *((RwReal *)dst) = src->x;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT2:
        if (stride == sizeof(RwV2d))
        {
            memcpy(mem, src, numVerts * sizeof(RwV2d));
        }
        else
        {
            dst = mem;
            for (i = 0; i < numVerts; i++)
            {
                *((RwV2d *)dst) = *src;

                src++;
                dst += stride;
            }
        }
        break;

    case D3DDECLTYPE_FLOAT3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = src->x;
            ((RwReal *)dst)[1] = src->y;
            ((RwReal *)dst)[2] = 0.0f;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_FLOAT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwReal *)dst)[0] = src->x;
            ((RwReal *)dst)[1] = src->y;
            ((RwReal *)dst)[2] = 0.0f;
            ((RwReal *)dst)[3] = 1.0f;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_D3DCOLOR:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[2] = (RwUInt8)RwFastRealToUInt32(src->x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
            dst[0] = 0;
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32(src->x);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y);
            dst[2] = 0;
            dst[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y);
            ((RwInt16 *)dst)[2] = 0;
            ((RwInt16 *)dst)[3] = 1;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UBYTE4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = (RwUInt8)RwFastRealToUInt32(src->x * 255.0f);
            dst[1] = (RwUInt8)RwFastRealToUInt32(src->y * 255.0f);
            dst[2] = 0;
            dst[3] = 0xff;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y * 32767.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_SHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = (RwInt16)RwFastRealToUInt32(src->x * 32767.0f);
            ((RwInt16 *)dst)[1] = (RwInt16)RwFastRealToUInt32(src->y * 32767.0f);
            ((RwInt16 *)dst)[2] = 0;
            ((RwInt16 *)dst)[3] = 32767;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT2N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(src->x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(src->y * 65535.0f);

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_USHORT4N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwUInt16 *)dst)[0] = (RwUInt16)RwFastRealToUInt32(src->x * 65535.0f);
            ((RwUInt16 *)dst)[1] = (RwUInt16)RwFastRealToUInt32(src->y * 65535.0f);
            ((RwUInt16 *)dst)[2] = 0;
            ((RwUInt16 *)dst)[3] = 65535;

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_UDEC3:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            {
                const RwUInt32 x = RwFastRealToUInt32(src->x);
                const RwUInt32 y = RwFastRealToUInt32(src->y);
            
                *((RwUInt32 *)dst) = ((y & 0x3ff) << 10) | (x & 0x3ff);
            }

            src++;
            dst += stride;
        }
        break;

    case D3DDECLTYPE_DEC3N:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            {
                const RwUInt32 x = RwFastRealToUInt32(src->x * 511.0f);
                const RwUInt32 y = RwFastRealToUInt32(src->y * 511.0f);
            
                *((RwUInt32 *)dst) = ((y & 0x3ff) << 10) | (x & 0x3ff);
            }

            src++;
            dst += stride;
        }
        break;
    }

    return D3D9VertexTypeSize[type];
}

/* Each colour is written through a dword pointer, which VC6 loads into esi on entry, as the original does (stepping mem
   itself, it loads it ahead of the loop and saves edi first). color is indexed, as the original walks it from its alpha
   byte (color + 3), where a stepped pointer is walked from its start */
RwBool
_rpD3D9VertexDeclarationInstColor(RwUInt8 *mem, const RwRGBA *color, RwInt32 numVerts, RwUInt32 stride)
{
    RwUInt32 *dst = (RwUInt32 *)mem;
    RwUInt8 alpha = 0xff;
    RwInt32 i;

    for (i = 0; i < numVerts; i++)
    {
        *dst = D3DCOLOR_ARGB(color[i].alpha, color[i].red, color[i].green, color[i].blue);

        alpha &= color[i].alpha;

        dst = (RwUInt32 *)((RwUInt8 *)dst + stride);
    }

    return (alpha != 0xff);
}

/* Each loop walks a copy of mem, dst, which gets the original's mem + 2 base (mem + 4 for SHORT4). That's the
   original's form, a pointer of its own per case as RW's instance code walks buffers: this file builds with VC6 9044,
   the SDK object's compiler, and there stepping mem itself is 44 instructions off (no +2 base), as are mem + i * stride
   forms. Each case returns, as the original gives each its own epilogue */
RwUInt32
_rpD3D9VertexDeclarationInstIndices(RwUInt32 type, RwUInt8 *mem, const RwUInt32 *indices, RwInt32 numVerts,
                                    RwUInt32 stride)
{
    const RwUInt8 *src = (const RwUInt8 *)indices;
    RwUInt8 *dst;
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_D3DCOLOR:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = src[3];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = src[0];
            dst[1] = src[1];
            dst[2] = src[2];
            dst[3] = src[3];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = src[0];
            ((RwInt16 *)dst)[1] = src[1];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = src[0];
            ((RwInt16 *)dst)[1] = src[1];
            ((RwInt16 *)dst)[2] = src[2];
            ((RwInt16 *)dst)[3] = src[3];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];
    }

    return D3D9VertexTypeSize[type];
}

/* As _rpD3D9VertexDeclarationInstIndices, each loop walks a copy of mem, the original's own pointer */
RwUInt32
_rpD3D9VertexDeclarationInstIndicesRemap(RwUInt32 type, RwUInt8 *mem, const RwUInt32 *indices, const RwUInt8 *remap,
                                         RwInt32 numVerts, RwUInt32 stride)
{
    const RwUInt8 *src = (const RwUInt8 *)indices;
    RwUInt8 *dst;
    RwInt32 i;

    switch (type)
    {
    case D3DDECLTYPE_D3DCOLOR:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = remap[src[2]];
            dst[1] = remap[src[1]];
            dst[2] = remap[src[0]];
            dst[3] = remap[src[3]];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_UBYTE4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            dst[0] = remap[src[0]];
            dst[1] = remap[src[1]];
            dst[2] = remap[src[2]];
            dst[3] = remap[src[3]];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_SHORT2:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = remap[src[0]];
            ((RwInt16 *)dst)[1] = remap[src[1]];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];

    case D3DDECLTYPE_SHORT4:
        dst = mem;
        for (i = 0; i < numVerts; i++)
        {
            ((RwInt16 *)dst)[0] = remap[src[0]];
            ((RwInt16 *)dst)[1] = remap[src[1]];
            ((RwInt16 *)dst)[2] = remap[src[2]];
            ((RwInt16 *)dst)[3] = remap[src[3]];

            src += 4;
            dst += stride;
        }
        return D3D9VertexTypeSize[type];
    }

    return D3D9VertexTypeSize[type];
}

/* Matches the SDK object (byte-identical to the exe), one part tagged (#3024). The accepted pointers to the triangle's
   three tangents are what make VC6 drop tangents' register in the triangle body (the [esp+2ch] spill, meshHeader in
   ebp, the strip arms' minVert reloads, the z block's leas). The x block reads cp.y back from its slot. The old
   draft's notes (206 instructions off, #2988, #3023) are in git history. */
RwUInt32
_rpD3D9VertexDeclarationInstTangent(RwUInt32 type, RwUInt8 *mem, const RwV3d *pos, const RwTexCoords *texCoord,
                                    RxD3D9ResEntryHeader *meshHeader, RwUInt32 stride)
{
    const RwUInt32 numVerts = meshHeader->totalNumVertex;
    RwV3d *tangents;
    RwUInt16 *indexBuffer;
    RxD3D9InstanceData *instancedData;
    RwUInt32 numMeshes;
    RwUInt32 size;
    RwInt32 i;

    tangents = (RwV3d *)RwMalloc(numVerts * sizeof(RwV3d), rwMEMHINTDUR_FUNCTION | rwID_WORLDPIPEMODULE);

    memset(tangents, 0, numVerts * sizeof(RwV3d));

    IDirect3DIndexBuffer9_Lock((LPDIRECT3DINDEXBUFFER9)meshHeader->indexBuffer, 0,
                               meshHeader->totalNumIndex * sizeof(RwUInt16), (void **)&indexBuffer, 0);

    numMeshes = meshHeader->numMeshes;
    instancedData = (RxD3D9InstanceData *)(meshHeader + 1);
    do
    {
        const RwUInt16 *indices = indexBuffer + instancedData->startIndex;
        RwInt32 numIndex = instancedData->numIndex;
        RwInt32 n;

        if (meshHeader->primType == D3DPT_TRIANGLESTRIP)
        {
            numIndex -= 2;
        }

        for (n = 0; n < numIndex;)
        {
            RwUInt32 a, b, c;
            RwV3d edge1, edge2, cp;
            /* Accepted as the original's: class O, maintainer 2026-11-20 on #3296 (was FAKEMATCH #3024): pointers to
               the three tangents, a plain part of the D3D9 driver read off the SDK object, which no text shows. Every
               other form measured is off (crH, 2026-11-20: no pointers 283 lines, set c, b, a 245, re-pointed per
               update 279, set after the x block's cross product 279); `tangents + a` gives the same bytes (T) */
            RwV3d *ta, *tb, *tc;

            if (meshHeader->primType == D3DPT_TRIANGLELIST)
            {
                a = indices[n] + instancedData->minVert;
                b = indices[n + 1] + instancedData->minVert;
                c = indices[n + 2] + instancedData->minVert;

                n += 3;
            }
            else
            {
                if (n & 1)
                {
                    a = indices[n + 2] + instancedData->minVert;
                    b = indices[n + 1] + instancedData->minVert;
                    c = indices[n] + instancedData->minVert;
                }
                else
                {
                    a = indices[n] + instancedData->minVert;
                    b = indices[n + 1] + instancedData->minVert;
                    c = indices[n + 2] + instancedData->minVert;
                }

                n++;

                if (a == b || a == c || b == c)
                {
                    continue;
                }
            }

            ta = &tangents[a];
            tb = &tangents[b];
            tc = &tangents[c];

            edge1.x = pos[b].x - pos[a].x;
            edge1.y = texCoord[b].u - texCoord[a].u;
            edge1.z = texCoord[b].v - texCoord[a].v;
            edge2.x = pos[c].x - pos[a].x;
            edge2.y = texCoord[c].u - texCoord[a].u;
            edge2.z = texCoord[c].v - texCoord[a].v;
            RwV3dCrossProduct(&cp, &edge1, &edge2);
            if ((RwReal)fabs(cp.x) > D3D9TANGENTEPSILON)
            {
                /* FAKEMATCH (#3024): the SDK stores this block's cp.y and reads it back: the object gives cp.y a
                   frame slot ([esp+40h], stored after the cross product, then fmul's memory operand) and keeps cp.x
                   on the x87 stack, where plain reads keep both on the stack (29 lines off). The x87 code generator
                   takes the home from the last-use flags of VC6's final liveness pass: plain reads cp.y only here and
                   redefines it in the y block's cross product, so it's dead after this arm and stays on the stack
                   (x87, #3024 issuecomment-7209540666). Numbers, ranks, the scheduler and colouring don't decide it
                   (v6n, pfv, v6s). Closest readable form: `const RwReal det = cp.x;` in this arm with
                   `cp.y * (1.0f / det)`, 25 lines off (v6n, #3024 issuecomment-7186966523) */
                const RwReal tangent = *(volatile RwReal *)&cp.y * (1.0f / cp.x);

                ta->x -= tangent;
                tb->x -= tangent;
                tc->x -= tangent;
            }

            edge1.x = pos[b].y - pos[a].y;
            edge2.x = pos[c].y - pos[a].y;
            RwV3dCrossProduct(&cp, &edge1, &edge2);
            if ((RwReal)fabs(cp.x) > D3D9TANGENTEPSILON)
            {
                const RwReal tangent = cp.y * (1.0f / cp.x);

                ta->y -= tangent;
                tb->y -= tangent;
                tc->y -= tangent;
            }

            edge1.x = pos[b].z - pos[a].z;
            edge2.x = pos[c].z - pos[a].z;
            RwV3dCrossProduct(&cp, &edge1, &edge2);
            if ((RwReal)fabs(cp.x) > D3D9TANGENTEPSILON)
            {
                const RwReal tangent = cp.y * (1.0f / cp.x);

                ta->z -= tangent;
                tb->z -= tangent;
                tc->z -= tangent;
            }
        }

        instancedData++;
    }
    while (--numMeshes);

    IDirect3DIndexBuffer9_Unlock((LPDIRECT3DINDEXBUFFER9)meshHeader->indexBuffer);

    for (i = 0; i < (RwInt32)numVerts; i++)
    {
        RwV3d *tangent = &tangents[i];
        RwReal length2 = RwV3dDotProduct(tangent, tangent);
        RwReal recip;

        rwInvSqrt(&recip, length2);

        RwV3dScale(tangent, tangent, recip);
    }

    size = _rpD3D9VertexDeclarationInstV3d(type, mem, tangents, numVerts, stride);

    RwFree(tangents);

    return size;
}

/* A 10-bit field of D3DDECLTYPE_DEC3N, sign extended */
#define D3D9UNPACKDEC3N(value, field)                                                                                  \
    field = (value) & 0x3ff;                                                                                           \
    if (field & 0x200)                                                                                                 \
    {                                                                                                                  \
        field |= 0xfffffc00;                                                                                           \
    }

/* The UDEC3 case matches under VC6 with the fields in function-level locals, each read from src: VC6 then masks
   every field into a register ahead of the first fild, as the original does, and keeps the conversions' zero high
   word in esi (pushed ahead of the switch) */
void
_rpD3D9VertexDeclarationUnInstV3d(RwUInt32 type, RwV3d *dst, const RwUInt8 *src)
{
    RwUInt32 x, y, z;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst->x = ((const RwReal *)src)[0];
        dst->y = 0.0f;
        dst->z = 0.0f;
        break;

    case D3DDECLTYPE_FLOAT2:
        dst->x = ((const RwReal *)src)[0];
        dst->y = ((const RwReal *)src)[1];
        dst->z = 0.0f;
        break;

    case D3DDECLTYPE_FLOAT3:
    case D3DDECLTYPE_FLOAT4:
        dst->x = ((const RwReal *)src)[0];
        dst->y = ((const RwReal *)src)[1];
        dst->z = ((const RwReal *)src)[2];
        break;

    case D3DDECLTYPE_D3DCOLOR:
        dst->x = src[2] * (1.0f / 255.0f);
        dst->y = src[1] * (1.0f / 255.0f);
        dst->z = src[0] * (1.0f / 255.0f);
        break;

    case D3DDECLTYPE_UBYTE4:
        dst->x = src[0];
        dst->y = src[1];
        dst->z = src[2];
        break;

    case D3DDECLTYPE_SHORT2:
        dst->x = ((const RwInt16 *)src)[0];
        dst->y = ((const RwInt16 *)src)[1];
        dst->z = 0.0f;
        break;

    case D3DDECLTYPE_SHORT4:
        dst->x = ((const RwInt16 *)src)[0];
        dst->y = ((const RwInt16 *)src)[1];
        dst->z = ((const RwInt16 *)src)[2];
        break;

    case D3DDECLTYPE_UBYTE4N:
        dst->x = src[0] * (1.0f / 255.0f);
        dst->y = src[1] * (1.0f / 255.0f);
        dst->z = src[2] * (1.0f / 255.0f);
        break;

    case D3DDECLTYPE_SHORT2N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 32767.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 32767.0f);
        dst->z = 0.0f;
        break;

    case D3DDECLTYPE_SHORT4N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 32767.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 32767.0f);
        dst->z = ((const RwInt16 *)src)[2] * (1.0f / 32767.0f);
        break;

    /* read as signed, as the original does */
    case D3DDECLTYPE_USHORT2N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 65535.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 65535.0f);
        dst->z = 0.0f;
        break;

    case D3DDECLTYPE_USHORT4N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 65535.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 65535.0f);
        dst->z = ((const RwInt16 *)src)[2] * (1.0f / 65535.0f);
        break;

    case D3DDECLTYPE_UDEC3:
        x = *((const RwUInt32 *)src) & 0x3ff;
        y = (*((const RwUInt32 *)src) >> 10) & 0x3ff;
        z = (*((const RwUInt32 *)src) >> 20) & 0x3ff;
        dst->x = (RwReal)x;
        dst->y = (RwReal)y;
        dst->z = (RwReal)z;
        break;

    case D3DDECLTYPE_DEC3N:
        {
            const RwInt32 value = *((const RwInt32 *)src);
            RwInt32 x, y, z;

            D3D9UNPACKDEC3N(value, x);
            D3D9UNPACKDEC3N(value >> 10, y);
            D3D9UNPACKDEC3N(value >> 20, z);

            dst->x = x * (1.0f / 511.0f);
            dst->y = y * (1.0f / 511.0f);
            dst->z = z * (1.0f / 511.0f);
        }
        break;

    default:
        dst->x = 0.0f;
        dst->y = 0.0f;
        dst->z = 0.0f;
        break;
    }
}

/* The UDEC3 case matches under VC6 with the fields in function-level locals, each read from src: VC6 then masks
   both fields into eax and ecx ahead of the first fild, as the original does (block-scope locals, one read of src
   into a value local, a temporary RwV2d or a bitfield struct don't) */
void
_rpD3D9VertexDeclarationUnInstV2d(RwUInt32 type, RwV2d *dst, const RwUInt8 *src)
{
    RwUInt32 x, y;

    switch (type)
    {
    case D3DDECLTYPE_FLOAT1:
        dst->x = ((const RwReal *)src)[0];
        dst->y = 0.0f;
        break;

    case D3DDECLTYPE_FLOAT2:
    case D3DDECLTYPE_FLOAT3:
    case D3DDECLTYPE_FLOAT4:
        dst->x = ((const RwReal *)src)[0];
        dst->y = ((const RwReal *)src)[1];
        break;

    case D3DDECLTYPE_D3DCOLOR:
        dst->x = src[2] * (1.0f / 255.0f);
        dst->y = src[1] * (1.0f / 255.0f);
        break;

    case D3DDECLTYPE_UBYTE4:
        dst->x = src[0];
        dst->y = src[1];
        break;

    case D3DDECLTYPE_SHORT2:
    case D3DDECLTYPE_SHORT4:
        dst->x = ((const RwInt16 *)src)[0];
        dst->y = ((const RwInt16 *)src)[1];
        break;

    case D3DDECLTYPE_UBYTE4N:
        dst->x = src[0] * (1.0f / 255.0f);
        dst->y = src[1] * (1.0f / 255.0f);
        break;

    case D3DDECLTYPE_SHORT2N:
    case D3DDECLTYPE_SHORT4N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 32767.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 32767.0f);
        break;

    /* read as signed, as the original does */
    case D3DDECLTYPE_USHORT2N:
    case D3DDECLTYPE_USHORT4N:
        dst->x = ((const RwInt16 *)src)[0] * (1.0f / 65535.0f);
        dst->y = ((const RwInt16 *)src)[1] * (1.0f / 65535.0f);
        break;

    case D3DDECLTYPE_UDEC3:
        x = *((const RwUInt32 *)src) & 0x3ff;
        y = (*((const RwUInt32 *)src) >> 10) & 0x3ff;
        dst->x = (RwReal)x;
        dst->y = (RwReal)y;
        break;

    case D3DDECLTYPE_DEC3N:
        {
            const RwInt32 value = *((const RwInt32 *)src);
            RwInt32 x, y;

            D3D9UNPACKDEC3N(value, x);
            D3D9UNPACKDEC3N(value >> 10, y);

            dst->x = x * (1.0f / 511.0f);
            dst->y = y * (1.0f / 511.0f);
        }
        break;

    default:
        dst->x = 0.0f;
        dst->y = 0.0f;
        break;
    }
}

void
_rpD3D9GetMinMaxValuesV3d(const RwV3d *src, RwInt32 numElements, RwV3d *min, RwV3d *max)
{
    min->x = src->x;
    min->y = src->y;
    min->z = src->z;

    max->x = src->x;
    max->y = src->y;
    max->z = src->z;

    while (numElements-- > 1)
    {
        if (min->x > src->x)
        {
            min->x = src->x;
        }
        else if (max->x < src->x)
        {
            max->x = src->x;
        }

        if (min->y > src->y)
        {
            min->y = src->y;
        }
        else if (max->y < src->y)
        {
            max->y = src->y;
        }

        if (min->z > src->z)
        {
            min->z = src->z;
        }
        else if (max->z < src->z)
        {
            max->z = src->z;
        }

        src++;
    }
}

void
_rpD3D9GetMinMaxValuesV2d(const RwV2d *src, RwInt32 numElements, RwV2d *min, RwV2d *max)
{
    min->x = src->x;
    min->y = src->y;

    max->x = src->x;
    max->y = src->y;

    while (numElements-- > 1)
    {
        if (min->x > src->x)
        {
            min->x = src->x;
        }
        else if (max->x < src->x)
        {
            max->x = src->x;
        }

        if (min->y > src->y)
        {
            min->y = src->y;
        }
        else if (max->y < src->y)
        {
            max->y = src->y;
        }

        src++;
    }
}

RwUInt32
_rpD3D9FindFormatV3d(const RwV3d *src, RwInt32 numElements)
{
    RwV3d min, max;
    RwUInt32 format;

    _rpD3D9GetMinMaxValuesV3d(src, numElements, &min, &max);

    format = D3DDECLTYPE_FLOAT3;

    if (max.x <= 1.0f && max.y <= 1.0f && max.z <= 1.0f)
    {
        if (min.x >= 0.0f && min.y >= 0.0f && min.z >= 0.0f)
        {
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N)
            {
                format = D3DDECLTYPE_DEC3N;
            }
            else if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_USHORT4N)
            {
                format = D3DDECLTYPE_USHORT4N;
            }
        }
        else if (min.x >= -1.0f && min.y >= -1.0f && min.z >= -1.0f)
        {
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N)
            {
                format = D3DDECLTYPE_DEC3N;
            }
            else if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_SHORT4N)
            {
                format = D3DDECLTYPE_SHORT4N;
            }
        }
    }

    return format;
}

RwUInt32
_rpD3D9FindFormatV2d(const RwV2d *src, RwInt32 numElements)
{
    RwV2d min, max;
    RwUInt32 format;

    _rpD3D9GetMinMaxValuesV2d(src, numElements, &min, &max);

    format = D3DDECLTYPE_FLOAT2;

    if (max.x <= 1.0f && max.y <= 1.0f)
    {
        if (min.x >= 0.0f && min.y >= 0.0f)
        {
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_USHORT2N)
            {
                format = D3DDECLTYPE_USHORT2N;
            }
            else
            {
                format = (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N) ? D3DDECLTYPE_DEC3N : D3DDECLTYPE_D3DCOLOR;
            }
        }
        else if (min.x >= -1.0f && min.y >= -1.0f)
        {
            if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_SHORT2N)
            {
                format = D3DDECLTYPE_SHORT2N;
            }
            else if (_RwD3D9DeviceCaps.DeclTypes & D3DDTCAPS_DEC3N)
            {
                format = D3DDECLTYPE_DEC3N;
            }
        }
    }

    return format;
}
