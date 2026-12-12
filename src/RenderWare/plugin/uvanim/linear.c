#include <rwcore.h>
#include <rpworld.h>
#include <rtanim.h>
#include <rpuvanim.h>

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

/* A linear key frame's uv[6] is a 2D affine transform: uv[0] and uv[1] the right vector's x and y, uv[2] and uv[3]
   the up vector's, uv[4] and uv[5] the position's. The subscripts stay bare (#4452): rpuvanim.h's own comment on uv
   gives the layout by them (`| uv[0] uv[1] - | (right)`), so a name would be invented over the SDK's, and the 2x2
   products in MulRecip and Add read as the matrix entries they are; uvInv[4] and uvOrig[4] are that 2x2 part */
void RpUVAnimLinearKeyFrameApply(void *pMatrix, void *pVoidIFrame)
{
    RwMatrix *matrix = (RwMatrix *)pMatrix;

    {
        RpUVAnimInterpFrame *iFrame = (RpUVAnimInterpFrame *)pVoidIFrame;
        RpUVAnimLinearKeyFrameData *lkf = &iFrame->data.linear;

        matrix->right.x = lkf->uv[0];
        matrix->right.y = lkf->uv[1];
        matrix->right.z = 0.0f;
        matrix->up.x = lkf->uv[2];
        matrix->up.y = lkf->uv[3];
        matrix->up.z = 0.0f;
        matrix->at.x = 0.0f;
        matrix->at.y = 0.0f;
        matrix->at.z = 0.0f;
        matrix->pos.x = lkf->uv[4];
        matrix->pos.y = lkf->uv[5];
        matrix->pos.z = 0.0f;
    }

    RwMatrixUpdate(matrix);
}

void RpUVAnimLinearKeyFrameInterpolate(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal time, void *customData)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimKeyFrame *pIn1 = (RpUVAnimKeyFrame *)pVoidIn1;
    RpUVAnimKeyFrame *pIn2 = (RpUVAnimKeyFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    RwReal fAlpha = (time - pIn1->time) / (pIn2->time - pIn1->time);

    kOut->uv[0] = kIn1->uv[0] + fAlpha * (kIn2->uv[0] - kIn1->uv[0]);
    kOut->uv[1] = kIn1->uv[1] + fAlpha * (kIn2->uv[1] - kIn1->uv[1]);
    kOut->uv[2] = kIn1->uv[2] + fAlpha * (kIn2->uv[2] - kIn1->uv[2]);
    kOut->uv[3] = kIn1->uv[3] + fAlpha * (kIn2->uv[3] - kIn1->uv[3]);
    kOut->uv[4] = kIn1->uv[4] + fAlpha * (kIn2->uv[4] - kIn1->uv[4]);
    kOut->uv[5] = kIn1->uv[5] + fAlpha * (kIn2->uv[5] - kIn1->uv[5]);
}

void RpUVAnimLinearKeyFrameBlend(void *pVoidOut, void *pVoidIn1, void *pVoidIn2, RwReal fAlpha)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    kOut->uv[0] = kIn1->uv[0] + (kIn2->uv[0] - kIn1->uv[0]) * fAlpha;
    kOut->uv[1] = kIn1->uv[1] + (kIn2->uv[1] - kIn1->uv[1]) * fAlpha;
    kOut->uv[2] = kIn1->uv[2] + (kIn2->uv[2] - kIn1->uv[2]) * fAlpha;
    kOut->uv[3] = kIn1->uv[3] + (kIn2->uv[3] - kIn1->uv[3]) * fAlpha;
    kOut->uv[4] = kIn1->uv[4] + (kIn2->uv[4] - kIn1->uv[4]) * fAlpha;
    kOut->uv[5] = kIn1->uv[5] + (kIn2->uv[5] - kIn1->uv[5]) * fAlpha;
}

/* uvOrig is copied before uvInv is worked out, and uvInv[3] is assigned with uvInv[2]: VC6 then factors uvNew[2]
 * and uvNew[3] as (uvOrig[0] + uvOrig[2]) * uvInv[2], as the original does */
void RpUVAnimLinearKeyFrameMulRecip(void *pVoidFrame, void *pVoidStart)
{
    RpUVAnimKeyFrame *pAnimFrame = (RpUVAnimKeyFrame *)pVoidFrame;
    RpUVAnimKeyFrame *pStartFrame = (RpUVAnimKeyFrame *)pVoidStart;

    RpUVAnimLinearKeyFrameData *kStart = &pStartFrame->data.linear;
    RpUVAnimLinearKeyFrameData *kNew = &pAnimFrame->data.linear;

    RwReal det;
    RwReal *uvStart = kStart->uv;
    RwReal *uvNew = kNew->uv;

    det = uvStart[0] * uvStart[3] - uvStart[1] * uvStart[2];

    if (det != 0.0f)
    {
        RwReal invDet = 1.0f / det;
        RwReal uvInv[4];
        RwReal uvOrig[4];

        uvOrig[0] = uvNew[0];
        uvOrig[1] = uvNew[1];
        uvOrig[2] = uvNew[2];
        uvOrig[3] = uvNew[3];

        uvInv[0] = uvStart[3] * invDet;
        uvInv[1] = -uvStart[1] * invDet;
        /* the original's uvInv[3] is uvInv[2], not uvStart[0] * invDet */
        uvInv[3] = uvInv[2] = -uvStart[2] * invDet;

        uvNew[0] = uvInv[0] * uvOrig[0] + uvInv[1] * uvOrig[2];
        uvNew[1] = uvInv[0] * uvOrig[1] + uvInv[1] * uvOrig[3];
        uvNew[2] = uvInv[2] * uvOrig[0] + uvInv[3] * uvOrig[2];
        uvNew[3] = uvInv[2] * uvOrig[1] + uvInv[3] * uvOrig[3];
    }

    uvNew[4] -= uvStart[4];
    uvNew[5] -= uvStart[5];
}

void RpUVAnimLinearKeyFrameAdd(void *pVoidOut, void *pVoidIn1, void *pVoidIn2)
{
    RpUVAnimInterpFrame *pOut = (RpUVAnimInterpFrame *)pVoidOut;
    RpUVAnimInterpFrame *pIn1 = (RpUVAnimInterpFrame *)pVoidIn1;
    RpUVAnimInterpFrame *pIn2 = (RpUVAnimInterpFrame *)pVoidIn2;

    RpUVAnimLinearKeyFrameData *kOut = &pOut->data.linear;
    RpUVAnimLinearKeyFrameData *kIn1 = &pIn1->data.linear;
    RpUVAnimLinearKeyFrameData *kIn2 = &pIn2->data.linear;

    {
        RwReal *uvA = kIn1->uv, *uvB = kIn2->uv;

        kOut->uv[0] = uvA[0] * uvB[0] + uvA[1] * uvB[2];
        kOut->uv[1] = uvA[0] * uvB[1] + uvA[1] * uvB[3];
        kOut->uv[2] = uvA[2] * uvB[0] + uvA[3] * uvB[2];
        kOut->uv[3] = uvA[2] * uvB[1] + uvA[3] * uvB[3];
        kOut->uv[4] = uvA[4] + uvB[4];
        kOut->uv[5] = uvA[5] + uvB[5];
    }
}

RpUVAnimLinearKeyFrameData *RpUVAnimLinearKeyFrameDataInitFromMatrix(RpUVAnimLinearKeyFrameData *data,
                                                                     const RwMatrix *matrix)
{
    data->uv[0] = matrix->right.x;
    data->uv[1] = matrix->right.y;
    data->uv[2] = matrix->up.x;
    data->uv[3] = matrix->up.y;
    data->uv[4] = matrix->pos.x;
    data->uv[5] = matrix->pos.y;

    return data;
}
