/* rtquat.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTQUAT_H
#define RTQUAT_H

#include "rwcore.h"

/* a quaternion as a rotation matrix, scaled by its squared length */
#define RtQuatConvertToMatrixMacro(qpQuat, mpMatrix) \
    { \
        RwReal rS; \
        RwV3d rV; \
        RwV3d square; \
        RwV3d cross; \
        RwV3d rW; \
\
        rS = ((RwReal)2) / RtQuatModulusSquaredMacro((qpQuat)); \
\
        RwV3dScale(&rV, &(qpQuat)->imag, rS); \
        RwV3dScale(&rW, &rV, (qpQuat)->real); \
\
        square.x = (qpQuat)->imag.x * rV.x; \
        square.y = (qpQuat)->imag.y * rV.y; \
        square.z = (qpQuat)->imag.z * rV.z; \
\
        cross.x = (qpQuat)->imag.y * rV.z; \
        cross.y = (qpQuat)->imag.z * rV.x; \
        cross.z = (qpQuat)->imag.x * rV.y; \
\
        (mpMatrix)->right.x = ((RwReal)1) - (square.y + square.z); \
        (mpMatrix)->right.y = cross.z + rW.z; \
        (mpMatrix)->right.z = cross.y - rW.y; \
\
        (mpMatrix)->up.x = cross.z - rW.z; \
        (mpMatrix)->up.y = ((RwReal)1) - (square.z + square.x); \
        (mpMatrix)->up.z = cross.x + rW.x; \
\
        (mpMatrix)->at.x = cross.y + rW.y; \
        (mpMatrix)->at.y = cross.x - rW.x; \
        (mpMatrix)->at.z = ((RwReal)1) - (square.x + square.y); \
\
        (mpMatrix)->pos.x = ((RwReal)0); \
        (mpMatrix)->pos.y = ((RwReal)0); \
        (mpMatrix)->pos.z = ((RwReal)0); \
\
        rwMatrixSetFlags((mpMatrix), (rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY)); \
    }

#define RtQuatInitMacro(result, _x, _y, _z, _w) \
    MACRO_START \
    { \
        (result)->real = (_w); \
        (result)->imag.x = (_x); \
        (result)->imag.y = (_y); \
        (result)->imag.z = (_z); \
    } \
    MACRO_STOP
#define RtQuatInit(result, _x, _y, _z, _w) RtQuatInitMacro(result, _x, _y, _z, _w)

#define RtQuatConvertToMatrix(qpQuat, mpMatrix) RtQuatConvertToMatrixMacro(qpQuat, mpMatrix)
#define RtQuatModulusMacro(_result, _q) \
    { \
        (_result) = RtQuatModulusSquaredMacro(_q); \
        (_result) = _rwSqrt(_result); \
    }
#define RtQuatModulusSquaredMacro(q) ((q)->real * (q)->real + RwV3dDotProduct(&(q)->imag, &(q)->imag))
#define RtQuatMultiply(result, q1, q2) RtQuatMultiplyMacro(result, q1, q2)
#define RtQuatMultiplyMacro(qpResult, qpQ1, qpQ2) \
    { \
        (qpResult)->real = (qpQ1)->real * (qpQ2)->real - RwV3dDotProduct(&(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dCrossProduct(&(qpResult)->imag, &(qpQ1)->imag, &(qpQ2)->imag); \
        RwV3dIncrementScaledMacro(&(qpResult)->imag, &(qpQ2)->imag, (qpQ1)->real); \
        RwV3dIncrementScaledMacro(&(qpResult)->imag, &(qpQ1)->imag, (qpQ2)->real); \
    }
#define RtQuatNegateMacro(o, i) \
    { \
        (o)->real = -(i)->real; \
        (o)->imag.x = -(i)->imag.x; \
        (o)->imag.y = -(i)->imag.y; \
        (o)->imag.z = -(i)->imag.z; \
    }
#define RtQuatReciprocal(result, src) RtQuatReciprocalMacro(result, src)
#define RtQuatReciprocalMacro(result, src) \
    { \
        RwReal val = RtQuatModulusSquaredMacro(src); \
\
        if (val > (RwReal)0) \
        { \
            val = ((RwReal)1) / val; \
            (result)->real = (src)->real * val; \
            val = -val; \
            RwV3dScale(&(result)->imag, &(src)->imag, val); \
        } \
    }
#define RtQuatScaleMacro(o, i, s) \
    { \
        (o)->real = (i)->real * (s); \
        RwV3dScale(&(o)->imag, &(i)->imag, s); \
    }
#define RtQuatSubMacro(o, a, b) \
    { \
        (o)->real = (a)->real - (b)->real; \
        RwV3dSub(&(o)->imag, &(a)->imag, &(b)->imag); \
    }
#define RtQuatUnitConvertToMatrix(qpQuat, mpMatrix) RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix)
#define RtQuatUnitConvertToMatrixMacro(qpQuat, mpMatrix) \
    { \
        const RwReal x = (qpQuat)->imag.x; \
        const RwReal y = (qpQuat)->imag.y; \
        const RwReal z = (qpQuat)->imag.z; \
        const RwReal w = (qpQuat)->real; \
        RwV3d square; \
        RwV3d cross; \
        RwV3d wimag; \
\
        square.x = x * x; \
        square.y = y * y; \
        square.z = z * z; \
\
        cross.x = y * z; \
        cross.y = z * x; \
        cross.z = x * y; \
\
        wimag.x = w * x; \
        wimag.y = w * y; \
        wimag.z = w * z; \
\
        (mpMatrix)->right.x = 1 - 2 * (square.y + square.z); \
        (mpMatrix)->right.y = 2 * (cross.z + wimag.z); \
        (mpMatrix)->right.z = 2 * (cross.y - wimag.y); \
\
        (mpMatrix)->up.x = 2 * (cross.z - wimag.z); \
        (mpMatrix)->up.y = 1 - 2 * (square.x + square.z); \
        (mpMatrix)->up.z = 2 * (cross.x + wimag.x); \
\
        (mpMatrix)->at.x = 2 * (cross.y + wimag.y); \
        (mpMatrix)->at.y = 2 * (cross.x - wimag.x); \
        (mpMatrix)->at.z = 1 - 2 * (square.x + square.y); \
\
        (mpMatrix)->pos.x = 0; \
        (mpMatrix)->pos.y = 0; \
        (mpMatrix)->pos.z = 0; \
\
        rwMatrixSetFlags((mpMatrix), rwMATRIXTYPEORTHONORMAL & ~rwMATRIXINTERNALIDENTITY); \
    }
#define RtQuatUnitLogMacro(qpLog, qpUnit) \
    { \
        RwReal sin_b, radians, factor; \
        sin_b = _rwSqrt(RwV3dDotProduct(&(qpUnit)->imag, &(qpUnit)->imag)); \
        radians = atan2(sin_b, (qpUnit)->real); \
        factor = (sin_b > ((RwReal)0)) ? (radians / sin_b) : ((RwReal)0); \
        RwV3dScale(&(qpLog)->imag, &(qpUnit)->imag, factor); \
        (qpLog)->real = ((RwReal)0); \
    }

typedef struct RtQuat RtQuat;

struct RtQuat
{
    RwV3d imag;
    RwReal real;
};

#ifdef __cplusplus
extern "C" {
#endif

RwBool RtQuatConvertFromMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix);
RwReal RtQuatModulus(RtQuat *q);
const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d *unitAxis, RwReal *angle);
RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints, const RtQuat *quat);

#ifdef __cplusplus
}
#endif

#endif /* RTQUAT_H */
