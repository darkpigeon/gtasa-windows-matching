// The skeletons' maths on the PSP's vector unit (pspvfpu.h). The routines follow pspsdk's own VFPU code (libpspgum_vfpu's
// gumMultMatrix: the same loads, product and register use), and each is checked against the plain C one on this PSP
// at startup before it's used.
#include "pspvfpu.h"
#include "psptune.h"

#include <rwcore.h>
#include <math.h>
#include <string.h>

extern "C" RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat);

bool pspVfpuMatrices;
bool pspVfpuSines;

namespace {

// ---- the plain C routines (the reference, and what runs with the VFPU off) ----

void MulRwScalar(float *dst, const void *pa, const void *pb)
{
    const float *a = (const float *)pa, *b = (const float *)pb;
    for (int i = 0; i < 4; i++) {
        const float x = a[i * 4], y = a[i * 4 + 1], z = a[i * 4 + 2];
        float *o = dst + i * 4;
        o[0] = x * b[0] + y * b[4] + z * b[8];
        o[1] = x * b[1] + y * b[5] + z * b[9];
        o[2] = x * b[2] + y * b[6] + z * b[10];
        o[3] = 0.0f;
        if (i == 3) {
            o[0] += b[12];
            o[1] += b[13];
            o[2] += b[14];
            o[3] = 1.0f;
        }
    }
}

// ---- the VFPU's ----

// b's rows into M000's columns and a's into M100's (lvl.q/lvr.q: any 4-byte alignment, as gum's ulv.q), their w words
// set to 0, 0, 0, 1 (a matrix's are its flags and pads), the product into M200, whose columns are dst's rows
void MulRwVfpu(float *dst, const void *a, const void *b)
{
    __asm__ volatile(
        "lvl.q C000, 12(%2)\n"
        "lvr.q C000, 0(%2)\n"
        "lvl.q C010, 28(%2)\n"
        "lvr.q C010, 16(%2)\n"
        "lvl.q C020, 44(%2)\n"
        "lvr.q C020, 32(%2)\n"
        "lvl.q C030, 60(%2)\n"
        "lvr.q C030, 48(%2)\n"
        "lvl.q C100, 12(%1)\n"
        "lvr.q C100, 0(%1)\n"
        "lvl.q C110, 28(%1)\n"
        "lvr.q C110, 16(%1)\n"
        "lvl.q C120, 44(%1)\n"
        "lvr.q C120, 32(%1)\n"
        "lvl.q C130, 60(%1)\n"
        "lvr.q C130, 48(%1)\n"
        "vzero.s S003\n"
        "vzero.s S013\n"
        "vzero.s S023\n"
        "vone.s S033\n"
        "vzero.s S103\n"
        "vzero.s S113\n"
        "vzero.s S123\n"
        "vone.s S133\n"
        "vmmul.q M200, M000, M100\n"
        "sv.q C200, 0(%0)\n"
        "sv.q C210, 16(%0)\n"
        "sv.q C220, 32(%0)\n"
        "sv.q C230, 48(%0)\n"
        :
        : "r"(dst), "r"(a), "r"(b)
        : "memory");
}

// the VFPU's sine takes quarter turns: both angles times 2/pi, then vsin on the pair
void Sin2Vfpu(float a, float b, float *sa, float *sb)
{
    float in[2] __attribute__((aligned(16))) = {a, b};
    float out[2] __attribute__((aligned(16)));
    __asm__ volatile(
        "lv.s S000, 0(%0)\n"
        "lv.s S001, 4(%0)\n"
        "vcst.s S002, VFPU_2_PI\n"
        "vscl.p C000, C000, S002\n"
        "vsin.p C000, C000\n"
        "sv.s S000, 0(%1)\n"
        "sv.s S001, 4(%1)\n"
        :
        : "r"(in), "r"(out)
        : "memory");
    *sa = out[0];
    *sb = out[1];
}

// RenderWare's matrix product (RwMatrixMultiply's, the frames' and the hierarchies'): dst's x, y and z of each row, its
// w words (flags, pads) left as they are; RwMatrixMultiply sets the flags after
void RwMultVfpu(RwMatrix *dst, const RwMatrix *a, const RwMatrix *b)
{
    float t[16] __attribute__((aligned(16)));
    MulRwVfpu(t, a, b);
    dst->right.x = t[0];  dst->right.y = t[1];  dst->right.z = t[2];
    dst->up.x = t[4];     dst->up.y = t[5];     dst->up.z = t[6];
    dst->at.x = t[8];     dst->at.y = t[9];     dst->at.z = t[10];
    dst->pos.x = t[12];   dst->pos.y = t[13];   dst->pos.z = t[14];
}

// a repeatable spread of test values
unsigned int seed = 12345;
float Random(float lo, float hi)
{
    seed = seed * 1103515245u + 12345u;
    return lo + (hi - lo) * ((seed >> 8) & 0xffff) / 65535.0f;
}

void RandomMatrix(float *m, bool withJunk)
{
    for (int i = 0; i < 16; i++)
        m[i] = Random(-2.0f, 2.0f);
    for (int i = 0; i < 3; i++)
        m[12 + i] = Random(-3000.0f, 3000.0f);  // a position in SA's world
    if (withJunk) {
        // the w words as a matrix has them: flags, then whatever the pads hold (a NaN's bits too)
        unsigned int flags = 0x00020003u, nan = 0x7fc00000u;
        memcpy(&m[3], &flags, 4);
        memcpy(&m[7], &nan, 4);
    }
}

}  // namespace

void pspMulRwMatrix(float *dst, const void *a, const void *b)
{
    if (pspVfpuMatrices)
        MulRwVfpu(dst, a, b);
    else
        MulRwScalar(dst, a, b);
}

void pspSin2(float a, float b, float *sa, float *sb)
{
    if (pspVfpuSines)
        Sin2Vfpu(a, b, sa, sb);
    else {
        *sa = sinf(a);
        *sb = sinf(b);
    }
}

void pspVfpuInit(void)
{
    pspVfpuMatrices = pspVfpuSines = false;
    if (!pspTune.vfpu) {
        pspLog("vfpu: off (vfpu 0 in psp_settings.txt)\n");
        return;
    }

    // the matrix product: the error against C's, relative to the size of the values
    const int TESTS = 256;
    float worst = 0.0f;
    bool bad = false;
    for (int n = 0; n < TESTS; n++) {
        float a[16] __attribute__((aligned(16))), b[20] __attribute__((aligned(16)));
        float want[16] __attribute__((aligned(16))), got[16] __attribute__((aligned(16)));
        RandomMatrix(a, true);
        // b at a 4-byte offset every other test: matrices on the stack and in structs needn't be 16-byte aligned
        float *bm = (n & 1) ? b + 1 : b;
        RandomMatrix(bm, true);
        MulRwScalar(want, a, bm);
        MulRwVfpu(got, a, bm);
        for (int i = 0; i < 16; i++) {
            float scale = fabsf(want[i]) > 1.0f ? fabsf(want[i]) : 1.0f;
            float e = fabsf(got[i] - want[i]) / scale;
            if (!(e <= 1e-4f))  // (a NaN too)
                bad = true;
            if (e > worst)
                worst = e;
        }
    }
    // the time of each: a bone's product, as the skeletons do it
    float a[16] __attribute__((aligned(16))), b[16] __attribute__((aligned(16))), o[16] __attribute__((aligned(16)));
    RandomMatrix(a, true);
    RandomMatrix(b, true);
    const int LOOPS = 2000;
    unsigned int t0 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        MulRwScalar(o, a, b);
        __asm__ volatile("" ::: "memory");
    }
    unsigned int t1 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        MulRwVfpu(o, a, b);
        __asm__ volatile("" ::: "memory");
    }
    unsigned int t2 = pspTimeUs();
    pspVfpuMatrices = !bad && t2 - t1 < t1 - t0;
    pspLog("vfpu: matrix product %s: largest error %.2g in %d tests%s; %u ns a product, C %u ns\n", pspVfpuMatrices ? "on" : "off",
           worst, TESTS, bad ? " (too large: left off)" : "", (t2 - t1) * 1000 / LOOPS, (t1 - t0) * 1000 / LOOPS);
    if (pspVfpuMatrices)
        _rwMatrixSetMultFn(RwMultVfpu);

    // the sines over the slerp's range
    float worstSin = 0.0f;
    bad = false;
    for (int n = 0; n <= 64; n++) {
        float x = n * (1.5707964f / 64.0f), y = Random(0.0f, 1.5707964f), sx, sy;
        Sin2Vfpu(x, y, &sx, &sy);
        float e = fabsf(sx - sinf(x));
        float e2 = fabsf(sy - sinf(y));
        if (e2 > e)
            e = e2;
        if (!(e <= 1e-4f))
            bad = true;
        if (e > worstSin)
            worstSin = e;
    }
    volatile float sink = 0.0f;
    t0 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        float x = n * (1.0f / LOOPS);
        sink += sinf(x) + sinf(1.5f - x);
    }
    t1 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        float x = n * (1.0f / LOOPS), sx, sy;
        Sin2Vfpu(x, 1.5f - x, &sx, &sy);
        sink += sx + sy;
    }
    t2 = pspTimeUs();
    pspVfpuSines = !bad && t2 - t1 < t1 - t0;
    pspLog("vfpu: interpolation sines %s: largest error %.2g; %u ns a pair, C %u ns\n", pspVfpuSines ? "on" : "off", worstSin,
           (t2 - t1) * 1000 / LOOPS, (t1 - t0) * 1000 / LOOPS);
    if (bad)
        pspLog("vfpu: the sines' error is too large: left off\n");
}
