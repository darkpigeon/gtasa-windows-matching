#pragma once

/* Port-only (#4421, #4472): the processor queries RenderWare's driver and osw.cpp make with inline assembly in the
   original (cpuid, rdtsc, stmxcsr/ldmxcsr), as compiler intrinsics for the ports, which have no __asm: an x86-64
   compiler takes none, and the Linux port's gcc doesn't read MSVC's. Only GTA_PORT units include it; the matching
   builds keep the original's asm.

   MSVC has them in <intrin.h>; gcc and clang (clang in MSVC mode too: modern.py's x64 build reads VC7's headers, whose
   XMMINTRIN.H clang's <intrin.h> can't be put over) in <cpuid.h> and their builtins. Elsewhere (not x86) there's no
   cpuid, MXCSR or time-stamp counter: the queries say so, with zeros */

#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#define RWPORTCPU_MSVC
#else
#include <cpuid.h>
#define RWPORTCPU_GNU
#endif
#endif

/* The numbers left in this file: cpuid's four registers (regs[0] to [3]) and the extended leaves' top bit
   (0x80000000) (#4452) */

/* cpuid's leaf into regs (eax, ebx, ecx, edx), returning whether the processor has that leaf: a standard leaf up to
   leaf 0's eax, an extended one (0x80000000 and up) up to 0x80000000's. regs are zeros where it doesn't. Every x86-64
   processor has cpuid; the original's EFLAGS.ID test is for the 486s that didn't */
static __inline int _rwPortCPUID(unsigned int leaf, unsigned int regs[4])
{
#if defined(RWPORTCPU_MSVC)
    int info[4]; /* EAX, EBX, ECX and EDX */

    __cpuid(info, (int)(leaf & 0x80000000));
    if ((unsigned int)info[0] >= leaf)
    {
        __cpuid(info, (int)leaf);
        regs[0] = (unsigned int)info[0];
        regs[1] = (unsigned int)info[1];
        regs[2] = (unsigned int)info[2];
        regs[3] = (unsigned int)info[3];

        return 1;
    }
#elif defined(RWPORTCPU_GNU)
    if (__get_cpuid(leaf, &regs[0], &regs[1], &regs[2], &regs[3]))
    {
        return 1;
    }
#endif

    regs[0] = regs[1] = regs[2] = regs[3] = 0;

    return 0;
}

/* The SSE control and status register (MXCSR); 0, and nothing set, without one */
static __inline unsigned int _rwPortGetMXCSR(void)
{
#if defined(RWPORTCPU_MSVC)
    return _mm_getcsr();
#elif defined(RWPORTCPU_GNU)
    return __builtin_ia32_stmxcsr();
#else
    return 0;
#endif
}

static __inline void _rwPortSetMXCSR(unsigned int mxcsr)
{
#if defined(RWPORTCPU_MSVC)
    _mm_setcsr(mxcsr);
#elif defined(RWPORTCPU_GNU)
    __builtin_ia32_ldmxcsr(mxcsr);
#else
    (void)mxcsr;
#endif
}

/* The time-stamp counter (rdtsc); 0 without one */
static __inline unsigned long long _rwPortReadTimeStamp(void)
{
#if defined(RWPORTCPU_MSVC)
    return __rdtsc();
#elif defined(RWPORTCPU_GNU)
    return __builtin_ia32_rdtsc();
#else
    return 0;
#endif
}
