#include <math.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtquat.h>
/* RWERROR: rpdbgerr.h's release one, with the quaternion toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/quat/rtquat.c#1 $";

/* The quaternion toolkit (the SDK's tool/quat/rtquat.obj in rtquat.lib, which has the game's bytes). Its functions
   were filed under rtbmp's chunk (#355). */

typedef RtQuat *(*RwQuatFromDiagDomMatrixFunc)(RtQuat *const, const RwMatrix *const);

static RtQuat *QuatFromPositiveDiagMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix, RwReal rTR)
{
    RwReal rS;

    rS = _rwSqrt(rTR + ((RwReal)1));

    qpQuat->real = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->imag.x = rS * (mpMatrix->up.z - mpMatrix->at.y);
    qpQuat->imag.y = rS * (mpMatrix->at.x - mpMatrix->right.z);
    qpQuat->imag.z = rS * (mpMatrix->right.y - mpMatrix->up.x);

    return qpQuat;
}

static RtQuat *QuatFromXDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->right.x - (mpMatrix->up.y + mpMatrix->at.z) + ((RwReal)1);

    rS = _rwSqrt(rS);

    qpQuat->imag.x = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = rS * (mpMatrix->up.z - mpMatrix->at.y);
    qpQuat->imag.y = rS * (mpMatrix->right.y + mpMatrix->up.x);
    qpQuat->imag.z = rS * (mpMatrix->right.z + mpMatrix->at.x);

    return qpQuat;
}

static RtQuat *QuatFromYDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->up.y - (mpMatrix->at.z + mpMatrix->right.x) + ((RwReal)1);

    rS = _rwSqrt(rS);

    qpQuat->imag.y = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = rS * (mpMatrix->at.x - mpMatrix->right.z);
    qpQuat->imag.z = rS * (mpMatrix->up.z + mpMatrix->at.y);
    qpQuat->imag.x = rS * (mpMatrix->up.x + mpMatrix->right.y);

    return qpQuat;
}

static RtQuat *QuatFromZDiagDomMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwReal rS;

    rS = mpMatrix->at.z - (mpMatrix->right.x + mpMatrix->up.y) + ((RwReal)1);

    rS = _rwSqrt(rS);

    qpQuat->imag.z = rS * ((RwReal)0.5);
    rS = ((RwReal)0.5) / rS;
    qpQuat->real = rS * (mpMatrix->right.y - mpMatrix->up.x);
    qpQuat->imag.x = rS * (mpMatrix->at.x + mpMatrix->right.z);
    qpQuat->imag.y = rS * (mpMatrix->at.y + mpMatrix->up.z);

    return qpQuat;
}

RwBool RtQuatConvertFromMatrix(RtQuat *const qpQuat, const RwMatrix *const mpMatrix)
{
    RwBool result;

    result = ((NULL != qpQuat) && (NULL != mpMatrix));

    if (result)
    {
        const RwReal rTR = mpMatrix->right.x + mpMatrix->up.y + mpMatrix->at.z;

        if (rTR > ((RwReal)0))
        {
            QuatFromPositiveDiagMatrix(qpQuat, mpMatrix, rTR);
        }
        else
        {
            const RwQuatFromDiagDomMatrixFunc QuatFromDiagDomMatrixFunc =
                (mpMatrix->right.x > mpMatrix->up.y)
                    ? ((mpMatrix->right.x > mpMatrix->at.z) ? QuatFromXDiagDomMatrix : QuatFromZDiagDomMatrix)
                    : ((mpMatrix->up.y > mpMatrix->at.z) ? QuatFromYDiagDomMatrix : QuatFromZDiagDomMatrix);

            QuatFromDiagDomMatrixFunc(qpQuat, mpMatrix);
        }
    }

    return result;
}

static RtQuat *QuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle)
{
    /* angle is in degrees; the quaternion holds half of it */
    const RwReal radians = angle * (rwPI / ((RwReal)360));

    const RwReal sin_radians = sin(radians);

    quat->real = cos(radians);

    RwV3dNormalize(&quat->imag, axis);
    RwV3dScale(&quat->imag, &quat->imag, sin_radians);

    return quat;
}

RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp)
{
    if ((NULL != quat) && (NULL != axis))
    {
        switch (combineOp)
        {
        case rwCOMBINEREPLACE:
            QuatRotate(quat, axis, angle);
            break;
        case rwCOMBINEPRECONCAT:
        {
            RtQuat compose;
            RtQuat source;

            source = *quat;
            QuatRotate(&compose, axis, angle);
            RtQuatMultiplyMacro(quat, &source, &compose);
            break;
        }
        case rwCOMBINEPOSTCONCAT:
        {
            RtQuat compose;
            RtQuat source;

            source = *quat;
            QuatRotate(&compose, axis, angle);
            RtQuatMultiplyMacro(quat, &compose, &source);
            break;
        }
        default:
            RWERROR((E_RW_BADPARAM, "Invalid combination type"));
            quat = (RtQuat *)NULL;
            break;
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
        quat = (RtQuat *)NULL;
    }

    return quat;
}

const RtQuat *RtQuatQueryRotate(const RtQuat *quat, RwV3d *unitAxis, RwReal *angle)
{
    if ((NULL != quat) && (NULL != unitAxis) && (NULL != angle))
    {
        RwReal R_sin_half_theta;
        RwReal factor;
        RwReal radians;

        R_sin_half_theta = RwV3dDotProduct(&quat->imag, &quat->imag);

        R_sin_half_theta = _rwSqrt(R_sin_half_theta);

        factor = (R_sin_half_theta > ((RwReal)0)) ? (((RwReal)1) / R_sin_half_theta) : ((RwReal)0);

        radians = atan2(R_sin_half_theta, quat->real);

        if (radians > (rwPI / ((RwReal)2)))
        {
            const RwReal invert = -factor;

            RwV3dScale(unitAxis, &quat->imag, invert);
            *angle = (rwPI - radians) * (((RwReal)360) / rwPI);
        }
        else
        {
            RwV3dScale(unitAxis, &quat->imag, factor);
            *angle = radians * (((RwReal)360) / rwPI);
        }
    }
    else
    {
        RWERROR((E_RW_NULLP));
        quat = (const RtQuat *)NULL;
    }

    return quat;
}

RwV3d *RtQuatTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, const RwInt32 numPoints, const RtQuat *quat)
{
    RwV3d *target = vectorsOut;
    const RwV3d *source = vectorsIn;

    {
        const RwReal CosTwoTheta = (quat->real * quat->real) - RwV3dDotProduct(&quat->imag, &quat->imag);
        RwV3d TwoSinThetaAxis;
        RwV3d SinTwoThetaAxis;
        RwInt32 i;

        RwV3dAdd(&TwoSinThetaAxis, &quat->imag, &quat->imag);
        RwV3dScale(&SinTwoThetaAxis, &TwoSinThetaAxis, quat->real);

        for (i = 0; i < numPoints; i++)
        {
            RwV3d temp;
            const RwReal dot = RwV3dDotProduct(&TwoSinThetaAxis, source);

            RwV3dCrossProduct(&temp, &SinTwoThetaAxis, source);

            *target = temp;
            RwV3dIncrementScaled(target, &quat->imag, dot);
            RwV3dIncrementScaled(target, source, CosTwoTheta);

            target++;
            source++;
        }
    }

    return vectorsOut;
}

RwReal RtQuatModulus(RtQuat *q)
{
    RwReal result;

    RtQuatModulusMacro(result, q);

    return result;
}
