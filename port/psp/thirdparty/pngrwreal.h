/* The Linux port's pngrwreal.h, in place of thirdparty/patches/libpng-1.0.12/pngrwreal.h (whose conversion is MSVC
   inline asm): RenderWare's libpng converts a double to an integer through a float, truncating, and so does this. */
#ifndef PNGRWREAL_H
#define PNGRWREAL_H

static __inline int
int32fromfloat(float x)
{
   return (int)x;
}

#define int32fromreal(x) int32fromfloat((float)(x))

#endif
