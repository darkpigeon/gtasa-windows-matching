#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>

#include "../skin.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/skin2/win/x86matbl.c#1 $";

/* The skin plugin's x86 matrix preparation and blending (the SDK's plugin/skin2/win/x86matbl.obj in rpskin.lib, stamped
   48 build 9044, which has the game's bytes). The two _rpSkinPrepareAtomicMatrix functions are Android's
   (mbr/x86matbl.cpp); _rpSkinIntelx86MatrixBlend is x86 assembly, which Android doesn't have, so it's the asm, as inline
   assembly */

RwMatrix *
_rpSkinPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy)
{
    RwMatrix *matrixArray = NULL;

    if (hierarchy)
    {
        RwInt32 i;
        const RwMatrix *skinToBone;

        matrixArray = _rpSkinGlobals.matrixCache.aligned;
        skinToBone = RpSkinGetSkinToBoneMatrices(skin);

        if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
        {
            RwFrame *frame;
            RwMatrix *ltm;
            RwMatrix inverseAtomicLTM;
            RwMatrix temmatrix;
            RwInt32 i;

            frame = RpAtomicGetFrame(atomic);
            ltm = RwFrameGetLTM(frame);
            RwMatrixInvert(&inverseAtomicLTM, ltm);

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwFrame *node = hierarchy->pNodeInfo[i].pFrame;
                RwMatrix *ltm = RwFrameGetLTM(node);

                RwMatrixMultiply(&temmatrix, &skinToBone[i], ltm);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, &inverseAtomicLTM);
            }
        }
        else if (hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            for (i = 0; i < hierarchy->numNodes; i++)
                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], &hierarchy->pMatrixArray[i]);
        }
        else
        {
            RwMatrix inverseAtomicLTM;
            RwMatrix temmatrix;

            RwMatrixInvert(&inverseAtomicLTM, RwFrameGetLTM(RpAtomicGetFrame(atomic)));

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwMatrixMultiply(&temmatrix, &skinToBone[i], &hierarchy->pMatrixArray[i]);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, &inverseAtomicLTM);
            }
        }
    }

    return matrixArray;
}

RwMatrix *
_rpSkinPrepareAtomicMatrixWorldSpace(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy)
{
    RwMatrix *matrixArray = NULL;

    if (hierarchy)
    {
        RwInt32 i;
        const RwMatrix *skinToBone;

        matrixArray = _rpSkinGlobals.matrixCache.aligned;
        skinToBone = RpSkinGetSkinToBoneMatrices(skin);

        if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
        {
            for (i = 0; i < hierarchy->numNodes; i++)
            {
                const RwMatrix *ltm = RwFrameGetLTM(hierarchy->pNodeInfo[i].pFrame);

                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], ltm);
            }
        }
        else if (hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            const RwMatrix *localToWorld;
            RwMatrix temmatrix;

            localToWorld = RwFrameGetLTM(RpAtomicGetFrame(atomic));

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwMatrixMultiply(&temmatrix, &skinToBone[i], &hierarchy->pMatrixArray[i]);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, localToWorld);
            }
        }
        else
        {
            for (i = 0; i < hierarchy->numNodes; i++)
                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], &hierarchy->pMatrixArray[i]);
        }
    }

    return matrixArray;
}

