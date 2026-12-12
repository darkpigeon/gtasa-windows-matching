/* Android's bamatrix.cpp's includes, in its order, those of them this tree has (balibtyp.h and batype.h it doesn't
   yet) */
#include "bamatrix.h"
#include "baerr.h"
#include "bavector.h"

#include <math.h>

/* The numbers left in this file: a matrix's four rows (right, up, at, pos; row 3 the position), the degrees in a
   half turn (180), and the free list's 256 is its block size (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/bamatrix.c#1 $";

/* The SDK's own bamatrix.obj (rwcore.lib, stamped 48 build 9044) has the game's bytes for every function here, so where a
 * draft below differs, it's that compiler's code generation against cl 13's, as noted at each one. */

#define RWMATRIXGLOBAL(var) (RWPLUGINOFFSET(rwMatrixGlobals, RwEngineInstance, matrixModule.globalsOffset)->var)

/* the engine's starting RwMatrixTolerance: normal, orthogonal and identity alike */
#define rwMATRIXDEFAULTTOLERANCE 0.01f  /* real name unknown */

/* RwMatrixQueryRotate: at or below this sine (and a cosine not above 0) the rotation is a half turn, whose axis comes
   from the matrix's diagonal */
#define rwMATRIXQUERYROTATEMINSINE ((RwReal)0.01)  /* real name unknown */

/* Set to 0: the original's .bss has it after _rwMatrixOpen's matrixFreeList (c979bc), which VC6 gives only to a static
   with an initialiser (symptom 2026-11-19-2241) */
static RwModuleInfo matrixModule = {0, 0};

static RwInt32 _rwMatrixFreeListBlockSize = 256; /* a free list's default block size */
static RwInt32 _rwMatrixFreeListPreallocBlocks = 1;

/* _rwMatrixSetMultFn to RwMatrixOptimize (7f12c0-7f189f) are this file's in Android, though config/functions.csv lists them
 * under baframe.cpp (#361). */

/* The ports' (#4927): dstMat = matA * matB worked out a row at a time, each row of matA read whole before that row of
 * dstMat is written, as PC's own multiply, the x87 _rwIntelx86AsmMatrixMultiply that d3d9device.c hands
 * _rwMatrixSetMultFn (x86matml.asm), does. So dstMat may be matA, as the game asks for: Interior_c::CalcMatrix
 * multiplies m_mat by its entity's matrix into m_mat itself. The C form below, which the ports used (their drivers
 * set no multiply, or NULL), writes right.x before it reads matA->right.x again for right.y: every procedural
 * interior's matrix was garbage there, and the 24/7s, burglary houses and offices were furnished and peopled
 * somewhere else, so they looked empty. matB still mustn't be dstMat, as for the asm. */
static void MatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    const RwV3d *rowsA[4];
    RwV3d *rowsDst[4]; /* right, up, at and pos */
    RwInt32 i;

    rowsA[0] = &matA->right;
    rowsA[1] = &matA->up;
    rowsA[2] = &matA->at;
    rowsA[3] = &matA->pos;
    rowsDst[0] = &dstMat->right;
    rowsDst[1] = &dstMat->up;
    rowsDst[2] = &dstMat->at;
    rowsDst[3] = &dstMat->pos;

    for (i = 0; i < 4; i++)
    {
        const RwReal x = rowsA[i]->x;
        const RwReal y = rowsA[i]->y;
        const RwReal z = rowsA[i]->z;
        RwV3d row;

        row.x = x * matB->right.x + y * matB->up.x + z * matB->at.x;
        row.y = x * matB->right.y + y * matB->up.y + z * matB->at.y;
        row.z = x * matB->right.z + y * matB->up.z + z * matB->at.z;
        if (i == 3)
        {
            row.x += matB->pos.x;
            row.y += matB->pos.y;
            row.z += matB->pos.z;
        }
        *rowsDst[i] = row;
    }
}

RwBool _rwMatrixSetMultFn(rwMatrixMultFn multMat)
{
    if (!multMat)
    {
        multMat = MatrixMultiply;
    }

    RWMATRIXGLOBAL(multMatrix) = multMat;

    return TRUE;
}

RwBool _rwMatrixSetOptimizations(RwInt32 optimizeFlags)
{
    RWMATRIXGLOBAL(matrixOptimizations) = optimizeFlags;

    return TRUE;
}

RwReal _rwMatrixDeterminant(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d cross;

    RwV3dCrossProduct(&cross, my, mz);
    result = RwV3dDotProduct(&cross, mx);

    return result;
}

RwReal _rwMatrixOrthogonalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(my, mz);
    dot.y = RwV3dDotProduct(mz, mx);
    dot.z = RwV3dDotProduct(my, mx);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

RwReal _rwMatrixNormalError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *x = &matrix->right;
    const RwV3d *y = &matrix->up;
    const RwV3d *z = &matrix->at;
    RwV3d dot;

    dot.x = RwV3dDotProduct(x, x) - ((RwReal)1);
    dot.y = RwV3dDotProduct(y, y) - ((RwReal)1);
    dot.z = RwV3dDotProduct(z, z) - ((RwReal)1);
    result = RwV3dDotProduct(&dot, &dot);

    return result;
}

/* The four sums are written out and flat, the position's too, where Android has z's member products grouped and
 * RwV3dDotProduct for the position: VC6 ranks a bracketed sum above a flat one, and the original adds x, the position,
 * z and y in that order, which is the flat sums' (grouped, they come position, z, x, y). */
RwReal _rwMatrixIdentityError(const RwMatrix *matrix)
{
    RwReal result;
    const RwV3d *mx = &matrix->right;
    const RwV3d *my = &matrix->up;
    const RwV3d *mz = &matrix->at;
    const RwV3d *mw = &matrix->pos;
    RwReal error_x;
    RwReal error_y;
    RwReal error_z;
    RwReal error_w;

    /* The three differences from 1 bracketed alike: their bracket nodes put VC6's scheduler region edge where the
     * original's at.x and up.x copies show it (docs/symptoms/2026-11-13-1532-*); bare, those copies come one multiply
     * early. Only the first one moves anything; the y and z ones compile the same either way (#2274) */
    error_x = (mx->x - ((RwReal)1));
    error_x = error_x * error_x + mx->y * mx->y + mx->z * mx->z;

    error_y = (my->y - ((RwReal)1));
    error_y = my->x * my->x + error_y * error_y + my->z * my->z;

    error_z = (mz->z - ((RwReal)1));
    error_z = mz->x * mz->x + mz->y * mz->y + error_z * error_z;

    /* Written out: RwV3dDotProduct(mw, mw) brackets each product, and VC6 schedules those differently from the
       original */
    error_w = mw->x * mw->x + mw->y * mw->y + mw->z * mw->z;

    result = error_x + error_y + error_z + error_w;

    return result;
}

void *_rwMatrixClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWMATRIXGLOBAL(matrixFreeList))
    {
        RwFreeListDestroy(RWMATRIXGLOBAL(matrixFreeList));
        RWMATRIXGLOBAL(matrixFreeList) = NULL;
    }

    matrixModule.numInstances--;

    return instance;
}

void RwMatrixSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwMatrixFreeListBlockSize = blockSize;
    _rwMatrixFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwMatrixOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    static RwFreeList matrixFreeList;
    RwMatrixTolerance tolerance;

    matrixModule.globalsOffset = offset;

    RWMATRIXGLOBAL(matrixFreeList) =
        RwFreeListCreateAndPreallocateSpace(sizeof(RwMatrix), _rwMatrixFreeListBlockSize, rwMATRIXALIGNMENT,
                                            _rwMatrixFreeListPreallocBlocks, &matrixFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_MATRIX);
    if (!RWMATRIXGLOBAL(matrixFreeList))
    {
        return NULL;
    }

    RWMATRIXGLOBAL(matrixOptimizations) = rwMATRIXOPTIMIZE_IDENTITY;

    tolerance.Normal = rwMATRIXDEFAULTTOLERANCE;
    tolerance.Orthogonal = rwMATRIXDEFAULTTOLERANCE;
    tolerance.Identity = rwMATRIXDEFAULTTOLERANCE;

    RWMATRIXGLOBAL(multMatrix) = MatrixMultiply;
    RWMATRIXGLOBAL(tolerance) = tolerance;

    matrixModule.numInstances++;

    return instance;
}

RwBool RwEngineGetMatrixTolerances(RwMatrixTolerance *const tolerance)
{
    *tolerance = RWMATRIXGLOBAL(tolerance);

    return TRUE;
}

RwBool RwEngineSetMatrixTolerances(const RwMatrixTolerance *const tolerance)
{
    RWMATRIXGLOBAL(tolerance) = *tolerance;

    return TRUE;
}

RwMatrix *RwMatrixOptimize(RwMatrix *matrix, const RwMatrixTolerance *tolerance)
{
    RwBool normal, orthogonal, identity;
    RwUInt32 flags;

    if (!tolerance)
    {
        tolerance = &RWMATRIXGLOBAL(tolerance);
    }

    normal = tolerance->Normal >= _rwMatrixNormalError(matrix);
    orthogonal = tolerance->Orthogonal >= _rwMatrixOrthogonalError(matrix);
    identity = normal && orthogonal && tolerance->Identity >= _rwMatrixIdentityError(matrix);

    flags = rwMatrixGetFlags(matrix);

    if (normal)
    {
        flags |= rwMATRIXTYPENORMAL;
    }
    else
    {
        flags &= ~rwMATRIXTYPENORMAL;
    }

    if (orthogonal)
    {
        flags |= rwMATRIXTYPEORTHOGONAL;
    }
    else
    {
        flags &= ~rwMATRIXTYPEORTHOGONAL;
    }

    if (identity)
    {
        flags |= rwMATRIXINTERNALIDENTITY;
    }
    else
    {
        flags &= ~rwMATRIXINTERNALIDENTITY;
    }

    rwMatrixSetFlags(matrix, flags);

    return matrix;
}

/* 7f1930, which RwMatrixOrthoNormalize jumps to. The tests are in the order the original has its branches (the three
 * degenerate axes last, each test `and eax, 4100h; jne`) and each fabs is `if (!(d >= 0)) d = -d` (`and eax, 100h;
 * je`). The three reciprocal lengths and the three dot products are the members of the two vectors Android's text
 * declares and doesn't use: the original keeps them in one 12-byte slot of the frame, with the third member never
 * stored (0x3c bytes of frame), where three floats of their own go to a dead argument's slot and a 4-byte one (0x34).
 * Which vector holds which can't be told: the other way round, or one vector for both, gives the same bytes. */
static RwMatrix *MatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    RwV3d right, up, at, pos;
    RwV3d *vpU, *vpV, *vpW;
    RwReal recip;
    RwV3d vInner, vOuter; /* The axes' dot products, and one over their lengths */

    right = src->right;
    up = src->up;
    at = src->at;
    pos = src->pos;

    {
        RwReal length2 = RwV3dDotProduct(&right, &right);
        vOuter.x = _rwInvSqrt(length2);
        RwV3dScale(&right, &right, vOuter.x);
    }
    {
        RwReal length2 = RwV3dDotProduct(&up, &up);
        vOuter.y = _rwInvSqrt(length2);
        RwV3dScale(&up, &up, vOuter.y);
    }
    {
        RwReal length2 = RwV3dDotProduct(&at, &at);
        vOuter.z = _rwInvSqrt(length2);
        RwV3dScale(&at, &at, vOuter.z);
    }

    if (vOuter.x > 0)
    {
        if (vOuter.y > 0)
        {
            if (vOuter.z > 0)
            {
                /* |up . at|, |right . at| and |right . up| */
                vInner.x = RwV3dDotProduct(&up, &at);
                if (!(vInner.x >= 0))
                    vInner.x = -vInner.x;
                vInner.y = RwV3dDotProduct(&right, &at);
                if (!(vInner.y >= 0))
                    vInner.y = -vInner.y;
                vInner.z = RwV3dDotProduct(&right, &up);
                if (!(vInner.z >= 0))
                    vInner.z = -vInner.z;

                if (vInner.x < vInner.y)
                {
                    if (vInner.x < vInner.z)
                    {
                        vpU = &up;
                        vpV = &at;
                        vpW = &right;
                    }
                    else
                    {
                        vpU = &right;
                        vpV = &up;
                        vpW = &at;
                    }
                }
                else
                {
                    if (vInner.y < vInner.z)
                    {
                        vpU = &at;
                        vpV = &right;
                        vpW = &up;
                    }
                    else
                    {
                        vpU = &right;
                        vpV = &up;
                        vpW = &at;
                    }
                }
            }
            else
            {
                vpU = &right;
                vpV = &up;
                vpW = &at;
            }
        }
        else
        {
            vpU = &at;
            vpV = &right;
            vpW = &up;
        }
    }
    else
    {
        vpU = &up;
        vpV = &at;
        vpW = &right;
    }

    RwV3dCrossProduct(vpW, vpU, vpV);
    {
        RwReal length2 = RwV3dDotProduct(vpW, vpW);
        recip = _rwInvSqrt(length2);
        RwV3dScale(vpW, vpW, recip);
    }

    RwV3dCrossProduct(vpV, vpW, vpU);
    {
        RwReal length2 = RwV3dDotProduct(vpV, vpV);
        recip = _rwInvSqrt(length2);
        RwV3dScale(vpV, vpV, recip);
    }

    dst->right = right;
    dst->up = up;
    dst->at = at;
    dst->pos = pos;
    rwMatrixSetFlags(dst, (rwMatrixGetFlags(dst) & ~(rwMATRIXTYPEMASK | rwMATRIXINTERNALIDENTITY)) |
                              rwMATRIXTYPEORTHONORMAL);

    return dst;
}

static RwMatrix *MatrixInvertOrthoNormalized(RwMatrix *dst, const RwMatrix *src)
{
    dst->right.x = src->right.x;
    dst->right.y = src->up.x;
    dst->right.z = src->at.x;
    dst->up.x = src->right.y;
    dst->up.y = src->up.y;
    dst->up.z = src->at.y;
    dst->at.x = src->right.z;
    dst->at.y = src->up.z;
    dst->at.z = src->at.z;

    dst->pos.x = -RwV3dDotProduct(&src->pos, &src->right);
    dst->pos.y = -RwV3dDotProduct(&src->pos, &src->up);
    dst->pos.z = -RwV3dDotProduct(&src->pos, &src->at);

    rwMatrixSetFlags(dst, rwMATRIXTYPEORTHONORMAL);

    return dst;
}

/* Compiled in the matching build before RwMatrixQueryRotate, which (inlining MatrixQueryRotate) only matches with it
 * defined above. The 3x3 part is rwplcore.h's rwMat03Inv. The position's brackets set VC6's operand order (its commute
 * log): a bracketed operand is a tree and outranks a bare one, while two bare reads through VC6's address temporaries
 * go by their numbers mod 4, so pos.y's middle product brackets only src->pos.y (loaded first, as in the original) and
 * pos.z's two bracketed products come ahead of the bare z one (y, x, z, as in the original). */
static RwMatrix *MatrixInvertGeneric(RwMatrix *dst, const RwMatrix *src)
{
    rwMat03Inv(dst->right.x, dst->right.y, dst->right.z,
               dst->up.x, dst->up.y, dst->up.z,
               dst->at.x, dst->at.y, dst->at.z,
               src->right.x, src->right.y, src->right.z,
               src->up.x, src->up.y, src->up.z,
               src->at.x, src->at.y, src->at.z);

    dst->pos.x = -(((src->pos.x) * (dst->right.x)) + ((src->pos.y) * (dst->up.x)) + ((src->pos.z) * (dst->at.x)));
    dst->pos.y = -(((src->pos.x) * (dst->right.y)) + ((src->pos.y) * dst->up.y) + ((src->pos.z) * (dst->at.y)));
    dst->pos.z = -(((src->pos.x) * dst->right.z) + ((src->pos.y) * (dst->up.z)) + src->pos.z * dst->at.z);

    rwMatrixSetFlags(dst, 0);

    return dst;
}

static const RwMatrix *MatrixQueryRotateDegenerateUnitAxis(const RwMatrix *matrix, RwV3d *unitAxis)
{
    RwV3d vTwoSinThetaAxis;
    RwReal recip;

    if (matrix->right.x > matrix->up.y)
    {
        if (matrix->right.x > matrix->at.z)
        {
            vTwoSinThetaAxis.x = matrix->right.x + ((RwReal)1);
            vTwoSinThetaAxis.x = vTwoSinThetaAxis.x * ((RwReal)2);
            vTwoSinThetaAxis.y = matrix->right.y + matrix->up.x;
            vTwoSinThetaAxis.z = matrix->right.z + matrix->at.x;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z * ((RwReal)2);
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }
    else
    {
        if (matrix->up.y > matrix->at.z)
        {
            vTwoSinThetaAxis.y = matrix->up.y + ((RwReal)1);
            vTwoSinThetaAxis.y = vTwoSinThetaAxis.y * ((RwReal)2);
            vTwoSinThetaAxis.z = matrix->up.z + matrix->at.y;
            vTwoSinThetaAxis.x = matrix->up.x + matrix->right.y;
        }
        else
        {
            vTwoSinThetaAxis.z = matrix->at.z + ((RwReal)1);
            vTwoSinThetaAxis.z = vTwoSinThetaAxis.z * ((RwReal)2);
            vTwoSinThetaAxis.x = matrix->at.x + matrix->right.z;
            vTwoSinThetaAxis.y = matrix->at.y + matrix->up.z;
        }
    }

    {
        RwReal length2 = RwV3dDotProduct(&vTwoSinThetaAxis, &vTwoSinThetaAxis);
        recip = _rwInvSqrt(length2);
    }

    RwV3dScale(unitAxis, &vTwoSinThetaAxis, recip);

    return matrix;
}

/* PC subtracts the matrix from the identity with RwV3dSub, and divides the angle by rwPI / 180: the original's
 * constant is that reciprocal folded at full precision, 0x42652ee1, where 180 / rwPI gives 0x42652ee0 */
static const RwMatrix *MatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center)
{
    RwReal nTwoCosTheta, nTwoSinTheta;
    RwV3d vTwoSinThetaAxis;
    RwReal nRadians;
    RwMatrix mISubMat;
    RwMatrix mISubMatInverse;

    rwMatrixInitialize(&mISubMat, rwMATRIXTYPENORMAL);
    rwMatrixInitialize(&mISubMatInverse, rwMATRIXTYPENORMAL);

    nTwoCosTheta = matrix->right.x + matrix->up.y + matrix->at.z - ((RwReal)1);
    vTwoSinThetaAxis.x = matrix->up.z - matrix->at.y;
    vTwoSinThetaAxis.y = matrix->at.x - matrix->right.z;
    vTwoSinThetaAxis.z = matrix->right.y - matrix->up.x;
    nTwoSinTheta = RwV3dLength(&vTwoSinThetaAxis);

    if (nTwoSinTheta > ((RwReal)0))
    {
        const RwReal recipLength = ((RwReal)1) / nTwoSinTheta;

        unitAxis->x = recipLength * vTwoSinThetaAxis.x;
        unitAxis->y = recipLength * vTwoSinThetaAxis.y;
        unitAxis->z = recipLength * vTwoSinThetaAxis.z;
    }
    else
    {
        unitAxis->x = ((RwReal)0);
        unitAxis->y = ((RwReal)0);
        unitAxis->z = ((RwReal)0);
    }

    nRadians = (RwReal)atan2(nTwoSinTheta, nTwoCosTheta);
    *angle = nRadians / (rwPI / ((RwReal)180));

    /* PC tests the sine first, where Android tests the cosine first */
    if ((nTwoSinTheta <= rwMATRIXQUERYROTATEMINSINE) && (nTwoCosTheta <= ((RwReal)0)))
    {
        MatrixQueryRotateDegenerateUnitAxis(matrix, unitAxis);
    }

    RwMatrixSetIdentityMacro(&mISubMat);
    RwV3dSub(&mISubMat.right, &mISubMat.right, &matrix->right);
    RwV3dSub(&mISubMat.up, &mISubMat.up, &matrix->up);
    RwV3dSub(&mISubMat.at, &mISubMat.at, &matrix->at);
    /* PC reads mISubMatInverse's flags back and clears rwMATRIXINTERNALIDENTITY from them (and eax, 0xfffdffff), then
     * stores that in both, where Android sets both to rwMATRIXTYPENORMAL */
    rwMatrixSetFlags(&mISubMat, rwMatrixGetFlags(&mISubMatInverse) & ~rwMATRIXINTERNALIDENTITY);
    rwMatrixSetFlags(&mISubMatInverse, rwMatrixGetFlags(&mISubMat));

    MatrixInvertGeneric(&mISubMatInverse, &mISubMat);

    *center = mISubMatInverse.pos;
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.right, matrix->pos.x);
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.up, matrix->pos.y);
    RwV3dIncrementScaledMacro(center, &mISubMatInverse.at, matrix->pos.z);

    return matrix;
}

RwMatrix *RwMatrixUpdate(RwMatrix *matrix)
{
    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXINTERNALIDENTITY | rwMATRIXTYPEORTHONORMAL));

    return matrix;
}

/* PC's skips the multiply when either matrix is flagged as the identity (and the engine optimises for it), copying the
 * other, where Android's always multiplies. */
RwMatrix *RwMatrixMultiply(RwMatrix *dst, const RwMatrix *src1, const RwMatrix *src2)
{
    const RwInt32 matrixIn1Flags = rwMatrixGetFlags(src1);
    const RwInt32 matrixIn2Flags = rwMatrixGetFlags(src2);
    const RwInt32 identityOptimization = RWMATRIXGLOBAL(matrixOptimizations) & rwMATRIXINTERNALIDENTITY;

    if (matrixIn1Flags & identityOptimization)
    {
        RwMatrixCopy(dst, src2);
        return dst;
    }

    if (matrixIn2Flags & identityOptimization)
    {
        RwMatrixCopy(dst, src1);
        return dst;
    }

    RWMATRIXGLOBAL(multMatrix)(dst, src1, src2);
    rwMatrixSetFlags(dst, matrixIn2Flags & matrixIn1Flags);

    return dst;
}

RwMatrix *RwMatrixOrthoNormalize(RwMatrix *dst, const RwMatrix *src)
{
    return MatrixOrthoNormalize(dst, src);
}

/* Written as libGTASA's rows have it (#2287, r15c-checked): the SDK header's RwV3dScale, vLeading's rows with the
 * product bracketed twice more, and the axes' rows as ((vCrossed.c) +/- (vScaled.c)). Each concatenation returns after
 * its copy (the original gives each its own epilogue), and vLeading's and vCrossed's products have each operand
 * bracketed, as an SDK macro expands them, which the x87 instructions' order needs (rw3a). */
RwMatrix *RwMatrixRotateOneMinusCosineSine(RwMatrix *matrix, const RwV3d *unitAxis, RwReal oneMinusCosine, RwReal sine,
                                           RwOpCombineType combineOp)
{
    RwMatrix mRotate;
    RwMatrix mLocal;
    RwV3d vLeading;
    RwV3d vScaled;
    RwV3d vCrossed;

    vLeading.x = (((RwReal)1) - (((unitAxis->x) * (unitAxis->x))));
    vLeading.y = (((RwReal)1) - (((unitAxis->y) * (unitAxis->y))));
    vLeading.z = (((RwReal)1) - (((unitAxis->z) * (unitAxis->z))));
    RwV3dScale(&vLeading, &vLeading, oneMinusCosine);
    vCrossed.x = ((unitAxis->y) * (unitAxis->z));
    vCrossed.y = ((unitAxis->z) * (unitAxis->x));
    vCrossed.z = ((unitAxis->x) * (unitAxis->y));
    RwV3dScale(&vCrossed, &vCrossed, oneMinusCosine);
    RwV3dScale(&vScaled, unitAxis, sine);

    mRotate.right.x = (((RwReal)1) - vLeading.x);
    mRotate.right.y = ((vCrossed.z) + (vScaled.z));
    mRotate.right.z = ((vCrossed.y) - (vScaled.y));

    mRotate.up.x = ((vCrossed.z) - (vScaled.z));
    mRotate.up.y = (((RwReal)1) - vLeading.y);
    mRotate.up.z = ((vCrossed.x) + (vScaled.x));

    mRotate.at.x = ((vCrossed.y) + (vScaled.y));
    mRotate.at.y = ((vCrossed.x) - (vScaled.x));
    mRotate.at.z = (((RwReal)1) - vLeading.z);

    mRotate.pos.x = ((RwReal)0);
    mRotate.pos.y = ((RwReal)0);
    mRotate.pos.z = ((RwReal)0);
    rwMatrixSetFlags(&mRotate, rwMATRIXTYPEORTHONORMAL);

    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, &mRotate);
        break;
    case rwCOMBINEPRECONCAT:
        RwMatrixMultiply(&mLocal, &mRotate, matrix);
        RwMatrixCopy(matrix, &mLocal);
        return matrix;
    case rwCOMBINEPOSTCONCAT:
        RwMatrixMultiply(&mLocal, matrix, &mRotate);
        RwMatrixCopy(matrix, &mLocal);
        return matrix;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        return NULL;
    }

    return matrix;
}

RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    RwV3d unitAxis;
    RwReal sinVal, oneMinusCosVal;
    RwReal radians;
    RwReal recip;

    radians = angle * (rwPI / ((RwReal)180));

    {
        RwReal length2 = RwV3dDotProduct(axis, axis);
        recip = _rwInvSqrt(length2);
    }

    RwV3dScale(&unitAxis, axis, recip);

    sinVal = (RwReal)sin(radians);
    oneMinusCosVal = ((RwReal)1) - (RwReal)cos(radians);

    RwMatrixRotateOneMinusCosineSine(matrix, &unitAxis, oneMinusCosVal, sinVal, combineOp);

    return matrix;
}

/* Matches under VC6 with a return after each inversion; the inlined MatrixInvertOrthoNormalized takes its position
 * from RwV3dDotProduct (the SDK macro's brackets set the products' load order) */
RwMatrix *RwMatrixInvert(RwMatrix *dst, const RwMatrix *src)
{
    if (rwMatrixGetFlags(src) & RWMATRIXGLOBAL(matrixOptimizations) & rwMATRIXINTERNALIDENTITY)
    {
        RwMatrixCopy(dst, src);
        return dst;
    }

    if (rwMatrixTestFlags(src, rwMATRIXTYPEMASK) == rwMATRIXTYPEORTHONORMAL)
    {
        MatrixInvertOrthoNormalized(dst, src);
        return dst;
    }

    MatrixInvertGeneric(dst, src);
    return dst;
}


/* rwCOMBINEPRECONCAT is RwV3dScale; rwCOMBINEPOSTCONCAT's products are bracketed as a macro would give them, which steers
 * which operand VC6 loads first */
RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->right.x = scale->x;
        matrix->up.y = scale->y;
        matrix->at.z = scale->z;
        break;
    case rwCOMBINEPRECONCAT:
        RwV3dScale(&matrix->right, &matrix->right, scale->x);
        RwV3dScale(&matrix->up, &matrix->up, scale->y);
        RwV3dScale(&matrix->at, &matrix->at, scale->z);
        break;
    case rwCOMBINEPOSTCONCAT:
        matrix->right.x = ((matrix->right.x) * (scale->x));
        matrix->right.y = ((matrix->right.y) * (scale->y));
        matrix->right.z = ((matrix->right.z) * (scale->z));
        matrix->up.x = ((matrix->up.x) * (scale->x));
        matrix->up.y = ((matrix->up.y) * (scale->y));
        matrix->up.z = ((matrix->up.z) * (scale->z));
        matrix->at.x = ((matrix->at.x) * (scale->x));
        matrix->at.y = ((matrix->at.y) * (scale->y));
        matrix->at.z = ((matrix->at.z) * (scale->z));
        matrix->pos.x = ((matrix->pos.x) * (scale->x));
        matrix->pos.y = ((matrix->pos.y) * (scale->y));
        matrix->pos.z = ((matrix->pos.z) * (scale->z));
        break;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~(rwMATRIXTYPEORTHONORMAL | rwMATRIXINTERNALIDENTITY));

    return matrix;
}

/* The up and at products are summed first, and rwCOMBINEPOSTCONCAT is the SDK's RwV3dAddMacro (Android writes both
 * out flat, which VC6 schedules otherwise) */
RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixSetIdentityMacro(matrix);
        matrix->pos.x = translation->x;
        matrix->pos.y = translation->y;
        matrix->pos.z = translation->z;
        break;
    case rwCOMBINEPRECONCAT:
        matrix->pos.x +=
            translation->x * matrix->right.x + (translation->y * matrix->up.x + translation->z * matrix->at.x);
        matrix->pos.y +=
            translation->x * matrix->right.y + (translation->y * matrix->up.y + translation->z * matrix->at.y);
        matrix->pos.z +=
            translation->x * matrix->right.z + (translation->y * matrix->up.z + translation->z * matrix->at.z);
        break;
    case rwCOMBINEPOSTCONCAT:
        RwV3dAddMacro(&matrix->pos, &matrix->pos, translation);
        break;
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    rwMatrixSetFlags(matrix, rwMatrixGetFlags(matrix) & ~rwMATRIXINTERNALIDENTITY);

    return matrix;
}

RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp)
{
    switch (combineOp)
    {
    case rwCOMBINEREPLACE:
        RwMatrixCopy(matrix, transform);
        break;
    case rwCOMBINEPRECONCAT:
    {
        RwMatrix mTmp;

        RwMatrixMultiply(&mTmp, transform, matrix);
        RwMatrixCopy(matrix, &mTmp);
        break;
    }
    case rwCOMBINEPOSTCONCAT:
    {
        RwMatrix mTmp;

        RwMatrixMultiply(&mTmp, matrix, transform);
        RwMatrixCopy(matrix, &mTmp);
        break;
    }
    default:
        RWERRORCORE((E_RW_BADPARAM, "Invalid combination type"));
        matrix = NULL;
        break;
    }

    return matrix;
}

/* MatrixQueryRotate inlined; VC6 only gives the original's code with MatrixInvertGeneric defined above */
const RwMatrix *RwMatrixQueryRotate(const RwMatrix *matrix, RwV3d *unitAxis, RwReal *angle, RwV3d *center)
{
    MatrixQueryRotate(matrix, unitAxis, angle, center);

    return matrix;
}

RwBool RwMatrixDestroy(RwMatrix *matrix)
{
    RwFreeListFree(RWMATRIXGLOBAL(matrixFreeList), matrix);

    return TRUE;
}

RwMatrix *RwMatrixCreate(void)
{
    RwMatrix *matrix;

    matrix = (RwMatrix *)RwFreeListAlloc(RWMATRIXGLOBAL(matrixFreeList), rwMEMHINTDUR_EVENT | rwID_MATRIX);
    if (matrix)
    {
        rwMatrixInitialize(matrix, rwMATRIXTYPEORTHONORMAL);
        RwMatrixSetIdentityMacro(matrix);
    }

    return matrix;
}
