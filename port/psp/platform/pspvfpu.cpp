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
int pspVfpuBones;
extern "C" {
unsigned int gPspFastBones, gPspBones;  // (rphanim.c's, for the log)
}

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

// A bone's matrix in one go (reVC-psp's a2ab794, after reVC-psp-DX): the rotation's rows from the unit quaternion
// x y z w (RtQuatUnitConvertToMatrixMacro's sums), times the parent's rows, with the translation, all in the vector
// unit's registers, where RpHAnimHierarchyUpdateMatrices built the rotation into a matrix in memory and multiplied it
// out after. The parent's rows are C100-C130, the quaternion S000-S003 and the translation S010-S012, the products
// S020-S023, S030-S033 and S013, the rotation's rows S310-S312, S320-S322, S330-S332 (1.0 in S303), the result
// C200-C230 (C300 scratch)
void BoneVfpu(float *dst, float *local, const void *interpFrame, const void *parent)
{
    const float *f = (const float *)((const char *)interpFrame + 8);  // (after keyFrame1, keyFrame2: q then t)
    __asm__ volatile(
        "lv.s S100,  0(%2)\n" "lv.s S101,  4(%2)\n" "lv.s S102,  8(%2)\n"
        "lv.s S110, 16(%2)\n" "lv.s S111, 20(%2)\n" "lv.s S112, 24(%2)\n"
        "lv.s S120, 32(%2)\n" "lv.s S121, 36(%2)\n" "lv.s S122, 40(%2)\n"
        "lv.s S130, 48(%2)\n" "lv.s S131, 52(%2)\n" "lv.s S132, 56(%2)\n"
        "lv.s S000, 0(%1)\n" "lv.s S001, 4(%1)\n" "lv.s S002, 8(%1)\n" "lv.s S003, 12(%1)\n"
        "lv.s S010, 16(%1)\n" "lv.s S011, 20(%1)\n" "lv.s S012, 24(%1)\n"
        // xx yy zz xy, yz zx wx wy, wz
        "vmul.s S020, S000, S000\n" "vmul.s S021, S001, S001\n" "vmul.s S022, S002, S002\n"
        "vmul.s S023, S000, S001\n" "vmul.s S030, S001, S002\n" "vmul.s S031, S002, S000\n"
        "vmul.s S032, S003, S000\n" "vmul.s S033, S003, S001\n" "vmul.s S013, S003, S002\n"
        "vone.s S303\n"
        "vadd.s S310, S021, S022\n" "vadd.s S310, S310, S310\n" "vsub.s S310, S303, S310\n"  // 1-2(yy+zz)
        "vadd.s S311, S023, S013\n" "vadd.s S311, S311, S311\n"                            // 2(xy+wz)
        "vsub.s S312, S031, S033\n" "vadd.s S312, S312, S312\n"                            // 2(zx-wy)
        "vsub.s S320, S023, S013\n" "vadd.s S320, S320, S320\n"                            // 2(xy-wz)
        "vadd.s S321, S020, S022\n" "vadd.s S321, S321, S321\n" "vsub.s S321, S303, S321\n"  // 1-2(xx+zz)
        "vadd.s S322, S030, S032\n" "vadd.s S322, S322, S322\n"                            // 2(yz+wx)
        "vadd.s S330, S031, S033\n" "vadd.s S330, S330, S330\n"                            // 2(zx+wy)
        "vsub.s S331, S030, S032\n" "vadd.s S331, S331, S331\n"                            // 2(yz-wx)
        "vadd.s S332, S020, S021\n" "vadd.s S332, S332, S332\n" "vsub.s S332, S303, S332\n"  // 1-2(xx+yy)
        "vscl.t C200, C100, S310\n" "vscl.t C300, C110, S311\n" "vadd.t C200, C200, C300\n"
        "vscl.t C300, C120, S312\n" "vadd.t C200, C200, C300\n"
        "vscl.t C210, C100, S320\n" "vscl.t C300, C110, S321\n" "vadd.t C210, C210, C300\n"
        "vscl.t C300, C120, S322\n" "vadd.t C210, C210, C300\n"
        "vscl.t C220, C100, S330\n" "vscl.t C300, C110, S331\n" "vadd.t C220, C220, C300\n"
        "vscl.t C300, C120, S332\n" "vadd.t C220, C220, C300\n"
        "vscl.t C230, C100, S010\n" "vscl.t C300, C110, S011\n" "vadd.t C230, C230, C300\n"
        "vscl.t C300, C120, S012\n" "vadd.t C230, C230, C300\n" "vadd.t C230, C230, C130\n"
        "sv.s S200,  0(%0)\n" "sv.s S201,  4(%0)\n" "sv.s S202,  8(%0)\n"
        "sv.s S210, 16(%0)\n" "sv.s S211, 20(%0)\n" "sv.s S212, 24(%0)\n"
        "sv.s S220, 32(%0)\n" "sv.s S221, 36(%0)\n" "sv.s S222, 40(%0)\n"
        "sv.s S230, 48(%0)\n" "sv.s S231, 52(%0)\n" "sv.s S232, 56(%0)\n"
        :
        : "r"(dst), "r"(f), "r"(parent)
        : "memory");
    if (local) {
        __asm__ volatile(
            "sv.s S310,  0(%0)\n" "sv.s S311,  4(%0)\n" "sv.s S312,  8(%0)\n"
            "sv.s S320, 16(%0)\n" "sv.s S321, 20(%0)\n" "sv.s S322, 24(%0)\n"
            "sv.s S330, 32(%0)\n" "sv.s S331, 36(%0)\n" "sv.s S332, 40(%0)\n"
            "sv.s S010, 48(%0)\n" "sv.s S011, 52(%0)\n" "sv.s S012, 56(%0)\n"
            :
            : "r"(local)
            : "memory");
    }
}

// the same in C, the old way's sums and order: RtQuatUnitConvertToMatrixMacro, the translation, then MulRwScalar
void BoneScalar(float *dst, float *local, const void *interpFrame, const void *parent)
{
    const float *f = (const float *)((const char *)interpFrame + 8);
    const float x = f[0], y = f[1], z = f[2], w = f[3];
    float m[16] = {0};
    m[0] = 1 - 2 * (y * y + z * z);
    m[1] = 2 * (x * y + w * z);
    m[2] = 2 * (z * x - w * y);
    m[4] = 2 * (x * y - w * z);
    m[5] = 1 - 2 * (x * x + z * z);
    m[6] = 2 * (y * z + w * x);
    m[8] = 2 * (z * x + w * y);
    m[9] = 2 * (y * z - w * x);
    m[10] = 1 - 2 * (x * x + y * y);
    m[12] = f[4];
    m[13] = f[5];
    m[14] = f[6];
    float t[16];
    MulRwScalar(t, m, parent);
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) {
            dst[i * 4 + j] = t[i * 4 + j];
            if (local)
                local[i * 4 + j] = m[i * 4 + j];
        }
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

extern "C" void pspBoneVfpu(RwMatrix *dst, RwMatrix *local, const void *interpFrame, const RwMatrix *parent)
{
    BoneVfpu((float *)dst, (float *)local, interpFrame, parent);
}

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
    pspVfpuBones = 0;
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

    // a bone in one go (fast_bones): against the old way, with the matrix product on
    if (!pspVfpuMatrices || !pspTune.fastBones) {
        pspLog("vfpu: bones in one go off (%s)\n", pspTune.fastBones ? "the matrix product is off" : "fast_bones 0");
        return;
    }
    float worstBone = 0.0f;
    bad = false;
    for (int n = 0; n < TESTS; n++) {
        float frame[2 + 7], parent[17] __attribute__((aligned(16)));
        float want[16], wantLocal[16], got[16], gotLocal[16];
        float qx = Random(-1, 1), qy = Random(-1, 1), qz = Random(-1, 1), qw = Random(-1, 1);
        float len = sqrtf(qx * qx + qy * qy + qz * qz + qw * qw);
        if (len < 0.01f)
            continue;
        frame[2] = qx / len; frame[3] = qy / len; frame[4] = qz / len; frame[5] = qw / len;
        frame[6] = Random(-1, 1); frame[7] = Random(-1, 1); frame[8] = Random(-1, 1);
        float *pm = (n & 1) ? parent + 1 : parent;  // (4-byte aligned only, every other test)
        RandomMatrix(pm, true);
        memset(want, 0, sizeof(want)); memset(got, 0, sizeof(got));
        memset(wantLocal, 0, sizeof(wantLocal)); memset(gotLocal, 0, sizeof(gotLocal));
        BoneScalar(want, wantLocal, frame, pm);
        BoneVfpu(got, gotLocal, frame, pm);
        for (int i = 0; i < 16; i++) {
            if ((i & 3) == 3)
                continue;  // (the w words: left as they are)
            float scale = fabsf(want[i]) > 1.0f ? fabsf(want[i]) : 1.0f;
            float e = fabsf(got[i] - want[i]) / scale;
            float e2 = fabsf(gotLocal[i] - wantLocal[i]);
            if (e2 > e)
                e = e2;
            if (!(e <= 1e-4f))
                bad = true;
            if (e > worstBone)
                worstBone = e;
        }
    }
    float frame[2 + 7] = {0, 0, 0.1f, 0.2f, 0.3f, 0.927f, 0.5f, -0.25f, 0.125f};
    float local[16];
    t0 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        BoneScalar(o, local, frame, b);
        __asm__ volatile("" ::: "memory");
    }
    t1 = pspTimeUs();
    for (int n = 0; n < LOOPS; n++) {
        BoneVfpu(o, local, frame, b);
        __asm__ volatile("" ::: "memory");
    }
    t2 = pspTimeUs();
    pspVfpuBones = !bad;
    pspLog("vfpu: bones in one go %s: largest error %.2g in %d tests%s; %u ns a bone, the old way's sums in C %u ns\n",
           pspVfpuBones ? "on" : "off", worstBone, TESTS, bad ? " (too large: left off)" : "", (t2 - t1) * 1000 / LOOPS,
           (t1 - t0) * 1000 / LOOPS);
}
