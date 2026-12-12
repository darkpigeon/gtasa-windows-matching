/* rtslerp.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTSLERP_H
#define RTSLERP_H

#include "rtquat.h"

#define RtQuatSlerp(qpResult, qpFrom, qpTo, rT, sCache) RtQuatSlerpMacro(qpResult, qpFrom, qpTo, rT, sCache)
#define RtQuatSlerpMacro(qpResult, qpFrom, qpTo, rT, sCache) \
    { \
        if ((rT) <= ((RwReal)0)) \
        { \
            *(qpResult) = *(qpFrom); \
        } \
        else if (((RwReal)1) <= (rT)) \
        { \
            *(qpResult) = *(qpTo); \
        } \
        else \
        { \
            RwReal rSclFrom = ((RwReal)1) - (rT); \
            RwReal rSclTo = (rT); \
\
            if (!((sCache)->nearlyZeroOm)) \
            { \
                rSclFrom *= (sCache)->omega; \
                RwSinMinusPiToPiMacro(rSclFrom, rSclFrom); \
                rSclTo *= (sCache)->omega; \
                RwSinMinusPiToPiMacro(rSclTo, rSclTo); \
            } \
\
            RwV3dScaleMacro(&(qpResult)->imag, &(sCache)->raFrom.imag, rSclFrom); \
            RwV3dIncrementScaledMacro(&(qpResult)->imag, &(sCache)->raTo.imag, rSclTo); \
            (qpResult)->real = ((sCache)->raFrom.real * rSclFrom) + ((sCache)->raTo.real * rSclTo); \
        } \
    }
#define rtSLERPREFENDMAT 2
#define rtSLERPREFSTARTMAT 1

typedef struct RtQuatSlerpArgandCache RtQuatSlerpArgandCache;
typedef struct RtQuatSlerpCache RtQuatSlerpCache;
typedef struct RtSlerp RtSlerp;

struct RtQuatSlerpArgandCache
{
    RtQuat logTo;
    RtQuat logBase;
};

struct RtQuatSlerpCache
{
    RtQuat raFrom;
    RtQuat raTo;
    RwReal omega;
    RwBool nearlyZeroOm;
};

struct RtSlerp
{
    RwInt32 matRefMask;
    RwMatrix *startMat;
    RwMatrix *endMat;
    RwV3d axis;
    RwReal angle;
    RwBool useLerp;
};

#ifdef __cplusplus
extern "C" {
#endif

void RtQuatSetupSlerpArgandCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpArgandCache *sArgandCache);
void RtQuatSetupSlerpCache(RtQuat *qpFrom, RtQuat *qpTo, RtQuatSlerpCache *sCache);
RtSlerp *RtSlerpCreate(RwInt32 nMatRefMask);
void RtSlerpDestroy(RtSlerp *spSlerp);
RwMatrix *RtSlerpGetMatrix(RtSlerp *spSlerp, RwMatrix *mpResultMat, RwReal nDelta);
RtSlerp *RtSlerpInitialize(RtSlerp *spSlerp, RwMatrix *mpMat1, RwMatrix *mpMat2);
RtSlerp *RtSlerpSetLerp(RtSlerp *spSlerp, RwBool useLerp);

#ifdef __cplusplus
}
#endif

#endif /* RTSLERP_H */
