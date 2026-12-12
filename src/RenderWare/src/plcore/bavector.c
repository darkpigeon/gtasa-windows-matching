#include "bavector.h"
#include "baerr.h"

#include <math.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/plcore/bavector.c#1 $";

#define RWVECTORGLOBAL(var) (RWPLUGINOFFSET(rwVectorGlobals, RwEngineInstance, vectorModule.globalsOffset)->var)

/* The square root tables' layout (all real names unknown): entries in a table and in each of its halves; the step
   between two entries' inputs (the input's bits from its 12th up index the table: its exponent's low bit and its top
   11 mantissa bits), and half a step, to round to the nearest entry */
#define rwSQRTTABLESIZE 4096  /* real name unknown */
#define rwSQRTTABLEHALFSIZE 2048  /* real name unknown */
#define rwSQRTTABLESTEP 0x1000  /* real name unknown */
#define rwSQRTTABLEINDEXMASK 0xFFF000UL  /* real name unknown */
#define rwSQRTTABLEINDEXSHIFT 12  /* real name unknown */
#define rwSQRTTABLEROUND (1 << 11)  /* real name unknown */

/* An entry keeps its result's bits less half of 1.0f's or of 2.0f's (the [1, 2) or [2, 4) half), and the caller adds
   back the input's bits halved, kept to its exponent's: a square root halves the exponent */
#define rwSQRTHALFONEBITS 0x1FC00000  /* real name unknown */
#define rwSQRTHALFTWOBITS 0x20000000  /* real name unknown */
#define rwSQRTHALFEXPONENTMASK 0x3FC00000  /* real name unknown */

static RwModuleInfo vectorModule;

static void SqrtTableDestroy(void)
{
    if (RWVECTORGLOBAL(SqrtTab))
    {
        RwFree(RWVECTORGLOBAL(SqrtTab));
        RWVECTORGLOBAL(SqrtTab) = NULL;
    }
}

/* The square root tables (_rwSqrt, _rwInvSqrt): 4096 entries indexed by the input's low exponent bit and its top 11
 * mantissa bits, [2, 4) first (an even exponent) and [1, 2) after it. Each holds the result's bits with the exponent's
 * bias taken off, for the caller to add half the input's exponent back. */
static RwBool SqrtTableCreate(void)
{
    RwUInt32 i;
    RwSplitBits *SqrtTab2to4;
    RwSplitBits *SqrtTab1to2;
    RwSplitBits spIn, spOut;

    SqrtTab2to4 =
        (RwSplitBits *)RwMalloc(rwSQRTTABLESIZE * sizeof(RwSplitBits), rwMEMHINTDUR_GLOBAL | rwID_VECTORMODULE);

    if (!SqrtTab2to4)
    {
        RWERRORCORE((E_RW_NOMEM, rwSQRTTABLESIZE * sizeof(RwSplitBits)));
        return FALSE;
    }

    SqrtTab1to2 = &SqrtTab2to4[rwSQRTTABLEHALFSIZE];

    spIn.nReal = 1.0f;

    for (i = 0; i < rwSQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)sqrt(spIn.nReal);
        spOut.nInt -= rwSQRTHALFONEBITS;
        SqrtTab1to2[i].nInt = spOut.nInt;
        spIn.nInt += rwSQRTTABLESTEP;
    }

    for (i = 0; i < rwSQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)sqrt(spIn.nReal);
        spOut.nInt -= rwSQRTHALFTWOBITS;
        SqrtTab2to4[i].nInt = spOut.nInt;
        spIn.nInt += rwSQRTTABLESTEP;
    }

    RWVECTORGLOBAL(SqrtTab) = SqrtTab2to4;

    return TRUE;
}

static void InvSqrtTableDestroy(void)
{
    if (RWVECTORGLOBAL(InvSqrtTab))
    {
        RwFree(RWVECTORGLOBAL(InvSqrtTab));
        RWVECTORGLOBAL(InvSqrtTab) = NULL;
    }
}

static RwBool InvSqrtTableCreate(void)
{
    RwUInt32 i;
    RwSplitBits *InvSqrtTab1to2;
    RwSplitBits *InvSqrtTab2to4;
    RwSplitBits spIn, spOut;

    InvSqrtTab2to4 =
        (RwSplitBits *)RwMalloc(rwSQRTTABLESIZE * sizeof(RwSplitBits), rwMEMHINTDUR_GLOBAL | rwID_VECTORMODULE);

    if (!InvSqrtTab2to4)
    {
        RWERRORCORE((E_RW_NOMEM, rwSQRTTABLESIZE * sizeof(RwSplitBits)));
        return FALSE;
    }

    InvSqrtTab1to2 = &InvSqrtTab2to4[rwSQRTTABLEHALFSIZE];

    spIn.nReal = 1.0f;

    for (i = 0; i < rwSQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)(1.0f / sqrt(spIn.nReal));
        spOut.nInt -= rwSQRTHALFTWOBITS;
        InvSqrtTab1to2[i].nInt = spOut.nInt;
        spIn.nInt += rwSQRTTABLESTEP;
    }

    for (i = 0; i < rwSQRTTABLEHALFSIZE; i++)
    {
        spOut.nReal = (RwReal)(1.0f / sqrt(spIn.nReal));
        spOut.nInt -= rwSQRTHALFONEBITS;
        InvSqrtTab2to4[i].nInt = spOut.nInt;
        spIn.nInt += rwSQRTTABLESTEP;
    }

    RWVECTORGLOBAL(InvSqrtTab) = InvSqrtTab2to4;

    return TRUE;
}

static RwV3d *VectorMultPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix);
static RwV3d *VectorMultPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);
static RwV3d *VectorMultVectors(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix);
static RwV3d *VectorMultVector(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix);

/* The rows are libGTASA's (#1937): scale first in each product, and each increment written out as
 * ((image) + ( (scale) * (member))), which gives the scheduler the original's region edge (rwsched: 12 #611 nodes more
 * than the earlier `+=` forms). The pos sums need two more float brackets each than VectorMultPoint's
 * ((image) + (pos)) (130 bytes off; with 1, 3 or 5 brackets in all it doesn't match either), and libGTASA's columns for
 * them ([22 34 49]: the `=`, the `+` and pos.x) leave room for brackets only in the two places that would otherwise
 * be spaces, after the `=` and after the `+` (#2325): any other place moves a column, as the earlier
 * `((((image) + (pos))))` did (the `+` at 36). */
static RwV3d *VectorMultPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *cachedOut = pointsOut;

    while (--numPoints >= 0)
    {
        RwReal scale;
        RwReal imageX, imageY, imageZ;

        scale = pointsIn->x;
        imageX = ((scale) * (matrix->right.x));
        imageY = ((scale) * (matrix->right.y));
        imageZ = ((scale) * (matrix->right.z));

        scale = pointsIn->y;
        imageX = ((imageX) + ( (scale) * (matrix->up.x)));
        imageY = ((imageY) + ( (scale) * (matrix->up.y)));
        imageZ = ((imageZ) + ( (scale) * (matrix->up.z)));

        scale = pointsIn->z;
        imageX = ((imageX) + ( (scale) * (matrix->at.x)));
        imageY = ((imageY) + ( (scale) * (matrix->at.y)));
        imageZ = ((imageZ) + ( (scale) * (matrix->at.z)));

        pointsOut->x =(((imageX) +((matrix->pos.x))));
        pointsOut->y =(((imageY) +((matrix->pos.y))));
        pointsOut->z =(((imageZ) +((matrix->pos.z))));

        pointsIn++;
        pointsOut++;
    }

    return cachedOut;
}

/* VectorMultPoint, VectorMultVectors and VectorMultVector are written as libGTASA's rows have them (#1937; every row of
 * VectorMultPoint reproduced with Android's r15c): scale first in each bracketed product, each increment written out as
 * ((image) + ( (scale) * (member))), VectorMultPoint's pos sums ((image) + (pos)) and the others' last rows
 * ( ((scale) * (member) ) + (image)). */
static RwV3d *VectorMultPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = ((scale) * (matrix->right.x));
    imageY = ((scale) * (matrix->right.y));
    imageZ = ((scale) * (matrix->right.z));

    scale = pointIn->y;
    imageX = ((imageX) + ( (scale) * (matrix->up.x)));
    imageY = ((imageY) + ( (scale) * (matrix->up.y)));
    imageZ = ((imageZ) + ( (scale) * (matrix->up.z)));

    scale = pointIn->z;
    imageX = ((imageX) + ( (scale) * (matrix->at.x)));
    imageY = ((imageY) + ( (scale) * (matrix->at.y)));
    imageZ = ((imageZ) + ( (scale) * (matrix->at.z)));

    pointOut->x = ((imageX) + (matrix->pos.x));
    pointOut->y = ((imageY) + (matrix->pos.y));
    pointOut->z = ((imageZ) + (matrix->pos.z));

    return pointOut;
}

static RwV3d *VectorMultVectors(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RwV3d *cachedOut = pointsOut;

    while (--numPoints >= 0)
    {
        RwReal scale;
        RwReal imageX, imageY, imageZ;

        scale = pointsIn->x;
        imageX = ((scale) * (matrix->right.x));
        imageY = ((scale) * (matrix->right.y));
        imageZ = ((scale) * (matrix->right.z));

        scale = pointsIn->y;
        imageX = ((imageX) + ( (scale) * (matrix->up.x)));
        imageY = ((imageY) + ( (scale) * (matrix->up.y)));
        imageZ = ((imageZ) + ( (scale) * (matrix->up.z)));

        scale = pointsIn->z;

        pointsOut->x = imageX + ((scale) * (matrix->at.x));
        pointsOut->y = imageY + ((scale) * (matrix->at.y));
        pointsOut->z = imageZ + ((scale) * (matrix->at.z));

        pointsIn++;
        pointsOut++;
    }

    return cachedOut;
}

static RwV3d *VectorMultVector(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RwReal scale;
    RwReal imageX;
    RwReal imageY;
    RwReal imageZ;

    scale = pointIn->x;
    imageX = ((scale) * (matrix->right.x));
    imageY = ((scale) * (matrix->right.y));
    imageZ = ((scale) * (matrix->right.z));

    scale = pointIn->y;
    imageX = ((imageX) + ( (scale) * (matrix->up.x)));
    imageY = ((imageY) + ( (scale) * (matrix->up.y)));
    imageZ = ((imageZ) + ( (scale) * (matrix->up.z)));

    scale = pointIn->z;

    pointOut->x = imageX + ((scale) * (matrix->at.x));
    pointOut->y = imageY + ((scale) * (matrix->at.y));
    pointOut->z = imageZ + ((scale) * (matrix->at.z));

    return pointOut;
}

RwBool _rwVectorSetMultFn(rwVectorMultFn multPoint, rwVectorsMultFn multPoints, rwVectorMultFn multVector,
                          rwVectorsMultFn multVectors)
{
    if (!multPoint)
    {
        multPoint = VectorMultPoint;
    }
    RWVECTORGLOBAL(multPoint) = multPoint;

    if (!multPoints)
    {
        multPoints = VectorMultPoints;
    }
    RWVECTORGLOBAL(multPoints) = multPoints;

    if (!multVector)
    {
        multVector = VectorMultVector;
    }
    RWVECTORGLOBAL(multVector) = multVector;

    if (!multVectors)
    {
        multVectors = VectorMultVectors;
    }
    RWVECTORGLOBAL(multVectors) = multVectors;

    return TRUE;
}

/* The test is length <= 0 (test ah, 41h; jp), where Android has !(length > 0) */
RwReal _rwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal recip;

    _rwV3dNormalizeMacro(recip, out, in);

    return recip;
}

RwReal RwV3dNormalize(RwV3d *out, const RwV3d *in)
{
    RwReal length;

    RwV3dNormalizeMacro(length, out, in);

    if (length <= 0)
    {
        RWERRORCORE((E_RW_ZEROLENGTH));
    }

    return length;
}

RwReal RwV3dLength(const RwV3d *in)
{
    RwReal length;

    RwV3dLengthMacro(length, in);

    return length;
}

RwReal _rwSqrt(const RwReal num)
{
    RwSplitBits result;

    result.nReal = num;

    if (result.nInt)
    {
        const RwSplitBits *const SqrtTab = RWVECTORGLOBAL(SqrtTab);

        result.nInt += rwSQRTTABLEROUND;
        result.nInt = SqrtTab[(result.nUInt & rwSQRTTABLEINDEXMASK) >> rwSQRTTABLEINDEXSHIFT].nInt +
                      ((result.nUInt >> 1) & rwSQRTHALFEXPONENTMASK);
    }

    return result.nReal;
}

RwReal _rwInvSqrt(const RwReal num)
{
    RwSplitBits result;

    result.nReal = num;

    if (result.nInt)
    {
        const RwSplitBits *const InvSqrtTab = RWVECTORGLOBAL(InvSqrtTab);

        result.nInt += rwSQRTTABLEROUND;
        result.nInt = InvSqrtTab[(result.nUInt & rwSQRTTABLEINDEXMASK) >> rwSQRTTABLEINDEXSHIFT].nInt +
                      ((~result.nUInt >> 1) & rwSQRTHALFEXPONENTMASK);
    }

    return result.nReal;
}

RwReal RwV2dLength(const RwV2d *in)
{
    RwReal length;

    RwV2dLengthMacro(length, in);

    return length;
}

/* The test is length <= 0 (test ah, 41h; jp), where Android has !(length > 0) */
RwReal RwV2dNormalize(RwV2d *out, const RwV2d *in)
{
    RwReal length;

    RwV2dNormalizeMacro(length, out, in);

    if (length <= 0)
    {
        RWERRORCORE((E_RW_ZEROLENGTH));
    }

    return length;
}

RwV3d *RwV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multPoint)(pointOut, pointIn, matrix);

    return pointOut;
}

RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multPoints)(pointsOut, pointsIn, numPoints, matrix);

    return pointsOut;
}

RwV3d *RwV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multVector)(vectorOut, vectorIn, matrix);

    return vectorOut;
}

RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    RWVECTORGLOBAL(multVectors)(vectorsOut, vectorsIn, numPoints, matrix);

    return vectorsOut;
}

void *_rwVectorClose(void *instance, RwInt32 offset, RwInt32 size)
{
    InvSqrtTableDestroy();
    SqrtTableDestroy();

    vectorModule.numInstances--;

    return instance;
}

void *_rwVectorOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    vectorModule.globalsOffset = offset;

    _rwVectorSetMultFn(NULL, NULL, NULL, NULL);

    if (!SqrtTableCreate())
    {
        return NULL;
    }

    if (!InvSqrtTableCreate())
    {
        return NULL;
    }

    vectorModule.numInstances++;

    return instance;
}
