#include <rwcore.h>

#include "../../plcore/baerr.h"

/* The numbers left in this file are OpaqueWhite's channels (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/p2renderstate.c#1 $";

/* The pipelines' render state vectors (the SDK's src/pipe/p2/p2renderstate.c, rwcore.lib's p2renderstate.obj, which has
   the game's bytes). Android's p2renderstate.cpp has all five functions; PC's RxRenderStateVectorLoadDriverState reads
   the two address modes on their own when rwRENDERSTATETEXTUREADDRESS fails */

RxRenderStateVector *RxRenderStateVectorSetDefaultRenderStateVector(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
        {
            *rsvp = RXPIPELINEGLOBAL(defaultRenderState);
        }
        else if (rsvp != &RXPIPELINEGLOBAL(defaultRenderState))
        {
            /* before the engine starts, only the default vector itself can be set (_rxPipelineOpen does) */
            RWERRORCORE((E_RW_PLUGINNOTINIT));
            return NULL;
        }
        else
        {
            RwRGBA OpaqueWhite;

            OpaqueWhite.red = 255; /* full: opaque white */
            OpaqueWhite.green = 255;
            OpaqueWhite.blue = 255;
            OpaqueWhite.alpha = 255;

            rsvp->Flags =
                rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE | rxRENDERSTATEFLAG_ZTESTENABLE | rxRENDERSTATEFLAG_ZWRITEENABLE;
            rsvp->ShadeMode = rwSHADEMODEGOURAUD;
            rsvp->SrcBlend = rwBLENDSRCALPHA;
            rsvp->DestBlend = rwBLENDINVSRCALPHA;
            rsvp->TextureRaster = NULL;
            rsvp->AddressModeU = rwTEXTUREADDRESSWRAP;
            rsvp->AddressModeV = rwTEXTUREADDRESSWRAP;
            rsvp->FilterMode = rwFILTERLINEAR;
            rsvp->BorderColor = OpaqueWhite;
            rsvp->FogType = rwFOGTYPENAFOGTYPE;
            rsvp->FogColor = OpaqueWhite;
        }
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}

const RxRenderStateVector *RxRenderStateVectorGetDefaultRenderStateVector(void)
{
    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        return &RXPIPELINEGLOBAL(defaultRenderState);
    }

    RWERRORCORE((E_RW_PLUGINNOTINIT));
    return NULL;
}

RxRenderStateVector *RxRenderStateVectorCreate(RwBool current)
{
    RxRenderStateVector *NewVector;

    if (RWSRCGLOBAL(engineStatus) == rwENGINESTATUSSTARTED)
    {
        NewVector = (RxRenderStateVector *)RwMalloc(sizeof(RxRenderStateVector),
                                                    rwMEMHINTDUR_EVENT | rwID_PIPEMODULE);

        if (NewVector != NULL)
        {
            if (current)
            {
                if (!RxRenderStateVectorLoadDriverState(NewVector))
                {
                    /* original bug: NewVector is still returned after this frees it */
                    RxRenderStateVectorDestroy(NewVector);
                }
            }
            else
            {
                *NewVector = RXPIPELINEGLOBAL(defaultRenderState);
            }
        }
        else
        {
            RWERRORCORE((E_RW_NOMEM, sizeof(RxRenderStateVector)));
            return NULL;
        }
    }
    else
    {
        RWERRORCORE((E_RW_PLUGINNOTINIT));
        return NULL;
    }

    return NewVector;
}

void RxRenderStateVectorDestroy(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwFree(rsvp);
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
    }
}

RxRenderStateVector *RxRenderStateVectorLoadDriverState(RxRenderStateVector *rsvp)
{
    if (rsvp != NULL)
    {
        RwBool flag;

        rsvp->Flags = 0;

        RwRenderStateGet(rwRENDERSTATETEXTUREPERSPECTIVE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE;
        RwRenderStateGet(rwRENDERSTATEZTESTENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZTESTENABLE;
        RwRenderStateGet(rwRENDERSTATEZWRITEENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_ZWRITEENABLE;
        RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)&flag);
        if (flag)
            rsvp->Flags |= rxRENDERSTATEFLAG_VERTEXALPHAENABLE;

        RwRenderStateGet(rwRENDERSTATESHADEMODE, (void *)&rsvp->ShadeMode);
        RwRenderStateGet(rwRENDERSTATESRCBLEND, (void *)&rsvp->SrcBlend);
        RwRenderStateGet(rwRENDERSTATEDESTBLEND, (void *)&rsvp->DestBlend);
        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, (void *)&rsvp->TextureRaster);
        if (RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, (void *)&rsvp->AddressModeU))
        {
            rsvp->AddressModeV = rsvp->AddressModeU;
        }
        else
        {
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSU, (void *)&rsvp->AddressModeU);
            RwRenderStateGet(rwRENDERSTATETEXTUREADDRESSV, (void *)&rsvp->AddressModeV);
        }
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, (void *)&rsvp->FilterMode);
        RwRenderStateGet(rwRENDERSTATEBORDERCOLOR, (void *)&rsvp->BorderColor);
        RwRenderStateGet(rwRENDERSTATEFOGTYPE, (void *)&rsvp->FogType);
        RwRenderStateGet(rwRENDERSTATEFOGCOLOR, (void *)&rsvp->FogColor);
    }
    else
    {
        RWERRORCORE((E_RW_NULLP));
        return NULL;
    }

    return rsvp;
}
