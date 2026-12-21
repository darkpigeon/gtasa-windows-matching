// The PSP's vector unit (VFPU) for the skeletons' maths: RenderWare's matrix product (each bone's matrix in
// RpHAnimHierarchyUpdateMatrices, the frames' LTMs, the skin's bone matrices) and the sines of the animations'
// quaternion interpolation (CQuaternion::Slerp). Only the main thread may call these (the one thread made with the
// VFPU attribute: main_psp.cpp's PSP_MAIN_THREAD_ATTR).
//
// pspVfpuInit, at startup, checks each routine against the plain C one on test values and times both; a routine that
// disagrees, or isn't faster, stays off, and the log says which ("vfpu:" lines). vfpu 0 in psp_settings.txt turns all
// of it off.
#pragma once

typedef struct RwMatrixTag RwMatrix;

extern bool pspVfpuMatrices;  // the matrix product on the VFPU
extern bool pspVfpuSines;     // the interpolation's sines on the VFPU
extern "C" int pspVfpuBones;  // a bone's matrix in one go (pspBoneVfpu, fast_bones)

void pspVfpuInit(void);

// RenderWare's product of two matrices (a then b: dst's rows are a's rows transformed by b, b's position added to the
// last), as 16 floats: the rows right, up, at, pos, each x, y, z, w with w 0, 0, 0, 1 (the GE's bone and model matrix
// layout, ScePspFMatrix4). a and b are RwMatrix (their w words, flags and pads, are ignored), 4-byte aligned; dst
// 16-byte aligned. On the VFPU when it's on.
void pspMulRwMatrix(float *dst, const void *a, const void *b);

// sin(a) and sin(b) for a and b in [0, pi/2] (the slerp's two weights)
void pspSin2(float a, float b, float *sa, float *sb);

// a bone's matrix in one go (fast_bones, RpHAnimHierarchyUpdateMatrices): the rotation from the interpolated frame's
// quaternion (RpHAnimInterpFrame's q, unit) with its translation t, times parent, into dst's rows (their w words, the
// flags and pads, left as they are); local, when not NULL, gets the bone's own matrix as RpHAnimKeyFrameToMatrixMacro
// makes it (rows only). Only when pspVfpuBones
extern "C" void pspBoneVfpu(RwMatrix *dst, RwMatrix *local, const void *interpFrame, const RwMatrix *parent);
