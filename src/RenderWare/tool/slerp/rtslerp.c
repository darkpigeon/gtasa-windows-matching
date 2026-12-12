#include <math.h>

#include <rwcore.h>
#include <rpcriter.h>
#include <rtquat.h>
#include <rtslerp.h>
/* RWERROR: rpdbgerr.h's release one, with the slerp toolkit's ID from this folder's rpplugin.h */
#include <rpdbgerr.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/tool/slerp/rtslerp.c#1 $";

/* The slerp toolkit (the SDK's tool/slerp/rtslerp.obj in rtslerp.lib, which has the game's bytes). Its seven functions
   were filed under rtbmp's chunk (#355) as sub_7ebd50 to sub_7ec5e0: rtslerp.obj's functions have the same sizes in the
   same order, and Android's rtslerp.cpp has the same seven in that order, which gives them their names. */

/* from this cosine of the angle between the two rotations up, the angle counts as zero (nearlyZeroOm) */
#define rtSLERPNEARLYZEROCOS ((RwReal)0.99999) /* real name unknown */

RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask)
{
    RtSlerp *spSlerp;

    spSlerp = (RtSlerp *)RwMalloc(sizeof(RtSlerp), rwID_SLERPPLUGIN | rwMEMHINTDUR_EVENT);
    if (!spSlerp)
    {
        RWERROR((E_RW_NOMEM, sizeof(RtSlerp)));
        return (RtSlerp *)NULL;
    }

    spSlerp->matRefMask = nMatRefMask;

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->startMat = RwMatrixCreate();
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = (RwMatrix *)NULL;
    }
    else
    {
        spSlerp->endMat = RwMatrixCreate();
    }

    return spSlerp;
}

RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2)
{
    RwV3d vCentre;
    RwMatrix mScratch;

    RwMatrixSetIdentityMacro(&mScratch);

    if (spSlerp->matRefMask & rtSLERPREFSTARTMAT)
    {
        spSlerp->startMat = mpMat1;
    }
    else
    {
        RwMatrixCopy(spSlerp->startMat, mpMat1);
    }

    if (spSlerp->matRefMask & rtSLERPREFENDMAT)
    {
        spSlerp->endMat = mpMat2;
    }
    else
    {
        RwMatrixCopy(spSlerp->endMat, mpMat2);
    }

    RwMatrixInvert(&mScratch, spSlerp->startMat);
    RwMatrixTransform(&mScratch, spSlerp->endMat, rwCOMBINEPOSTCONCAT);

    RwMatrixQueryRotate(&mScratch, &spSlerp->axis, &spSlerp->angle, &vCentre);

    /* rotations under 2 degrees interpolate the matrices linearly */
    spSlerp->useLerp = (spSlerp->angle < ((RwReal)2));

    return spSlerp;
}

void RtSlerpDestroy(RtSlerp *spSlerp)
{
    if (!(spSlerp->matRefMask & rtSLERPREFSTARTMAT))
    {
        RwMatrixDestroy(spSlerp->startMat);
    }
    if (!(spSlerp->matRefMask & rtSLERPREFENDMAT))
    {
        RwMatrixDestroy(spSlerp->endMat);
    }

    RwFree(spSlerp);
}

/* Under VC6 a return in each end's branch gives the original's shared copy and register saves, and the position is
 * computed component by component, (end - start) * nDelta + start with nothing stored between, where Android's
 * RwV3dSub, RwV3dScale and RwV3dAdd store each step */
RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta)
{
    if (nDelta <= ((RwReal)0))
    {
        if (mpResultMat != spSlerp->startMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->startMat);
        }

        return mpResultMat;
    }
    else if (nDelta >= ((RwReal)1))
    {
        if (mpResultMat != spSlerp->endMat)
        {
            RwMatrixCopy(mpResultMat, spSlerp->endMat);
        }

        return mpResultMat;
    }
    else if (spSlerp->useLerp)
    {
        RwMatrix mLerpMat;

        RwV3dSub(&mLerpMat.right, &spSlerp->endMat->right, &spSlerp->startMat->right);
        RwV3dSub(&mLerpMat.up, &spSlerp->endMat->up, &spSlerp->startMat->up);
        RwV3dSub(&mLerpMat.at, &spSlerp->endMat->at, &spSlerp->startMat->at);
        RwV3dSub(&mLerpMat.pos, &spSlerp->endMat->pos, &spSlerp->startMat->pos);

        RwV3dScale(&mLerpMat.right, &mLerpMat.right, nDelta);
        RwV3dScale(&mLerpMat.up, &mLerpMat.up, nDelta);
        RwV3dScale(&mLerpMat.at, &mLerpMat.at, nDelta);
        RwV3dScale(&mLerpMat.pos, &mLerpMat.pos, nDelta);

        RwV3dAdd(&mpResultMat->right, &spSlerp->startMat->right, &mLerpMat.right);
        RwV3dAdd(&mpResultMat->up, &spSlerp->startMat->up, &mLerpMat.up);
        RwV3dAdd(&mpResultMat->at, &spSlerp->startMat->at, &mLerpMat.at);
        RwV3dAdd(&mpResultMat->pos, &spSlerp->startMat->pos, &mLerpMat.pos);

        RwV3dNormalize(&mpResultMat->right, &mpResultMat->right);
        RwV3dNormalize(&mpResultMat->up, &mpResultMat->up);
        RwV3dNormalize(&mpResultMat->at, &mpResultMat->at);
    }
    else
    {
        RwV3d vStartPos;
        RwV3d vEndPos;

        vStartPos = spSlerp->startMat->pos;
        vEndPos = spSlerp->endMat->pos;

        RwMatrixCopy(mpResultMat, spSlerp->startMat);
        mpResultMat->pos.x = ((RwReal)0);
        mpResultMat->pos.y = ((RwReal)0);
        mpResultMat->pos.z = ((RwReal)0);

        /* The angle bracketed, as libGTASA's rows have it (the call's second line, 379: the angle's load at 35 and
           the multiply at 42, one column more than the bare product gives); it makes VC6 load the angle after the
           copy, as the original does */
        RwMatrixRotate(mpResultMat, &spSlerp->axis, (spSlerp->angle) * nDelta, rwCOMBINEPOSTCONCAT);

        mpResultMat->pos.x = (vEndPos.x - vStartPos.x) * nDelta + vStartPos.x;
        mpResultMat->pos.y = (vEndPos.y - vStartPos.y) * nDelta + vStartPos.y;
        mpResultMat->pos.z = (vEndPos.z - vStartPos.z) * nDelta + vStartPos.z;
    }

    return mpResultMat;
}

RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp)
{
    spSlerp->useLerp = useLerp;

    return spSlerp;
}

/* The clamp to 1 is written `cosOm > 1`, not Android's RwRealMin2(cosOm, 1): the original compares that way round */
void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache)
{
    RwReal cosOm;
    RwBool obtuseOm;

    sCache->raFrom = *qpFrom;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        cosOm = (cosOm < ((RwReal)-1)) ? ((RwReal)1) : -cosOm;
        RtQuatNegateMacro(&sCache->raTo, qpTo);
    }
    else
    {
        cosOm = (cosOm > ((RwReal)1)) ? ((RwReal)1) : cosOm;
        sCache->raTo = *qpTo;
    }

    RwIEEEACosfMacro(sCache->omega, cosOm);

    sCache->nearlyZeroOm = (cosOm >= rtSLERPNEARLYZEROCOS);

    if (!sCache->nearlyZeroOm)
    {
        const RwReal omega = sCache->omega;
        RwReal cosecOm;

        RwSinMinusPiToPiMacro(cosecOm, omega);
        cosecOm = ((RwReal)1) / cosecOm;

        RtQuatScaleMacro(&sCache->raFrom, &sCache->raFrom, cosecOm);
        RtQuatScaleMacro(&sCache->raTo, &sCache->raTo, cosecOm);
    }
}

void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache)
{
    RwReal cosOm;
    RwBool obtuseOm;
    RtQuat raTo;

    cosOm = RwV3dDotProduct(&qpFrom->imag, &qpTo->imag) + qpFrom->real * qpTo->real;

    obtuseOm = (cosOm < ((RwReal)0));

    if (obtuseOm)
    {
        RtQuatNegateMacro(&raTo, qpTo);
    }
    else
    {
        raTo = *qpTo;
    }

    RtQuatUnitLogMacro(&sArgandCache->logTo, &raTo);
    RtQuatUnitLogMacro(&sArgandCache->logBase, qpFrom);
    RtQuatSubMacro(&sArgandCache->logBase, &sArgandCache->logTo, &sArgandCache->logBase);
}
