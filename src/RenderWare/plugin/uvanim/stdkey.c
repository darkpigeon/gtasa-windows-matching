#include <rwcore.h>
#include <rpworld.h>
#include <rtanim.h>
#include <rpuvanim.h>

/* The file's RCS id, which the exe holds with these bytes: hanim's stdkey.c's, which the uvanim files were made from */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/dev/rwsdk/plugin/hanim/stdkey.c#27 $";

RpUVAnimKeyFrame *RpUVAnimKeyFrameInit(const RtAnimAnimation *animation, RpUVAnimKeyFrame *keyFrame,
                                       RpUVAnimKeyFrame *prevFrame, RwReal time, const RwMatrix *matrix)
{
    keyFrame->prevFrame = prevFrame;
    keyFrame->time = time;

    if (animation->interpInfo->typeID == _rpUVAnimLinearInterpolatorInfo.typeID &&
        RpUVAnimLinearKeyFrameDataInitFromMatrix(&keyFrame->data.linear, matrix))
    {
    }
    else if (animation->interpInfo->typeID == _rpUVAnimParamInterpolatorInfo.typeID)
        RpUVAnimParamKeyFrameDataInitFromMatrix(&keyFrame->data.param, matrix);

    return NULL;
}

RtAnimAnimation *RpUVAnimKeyFrameStreamRead(RwStream *stream, RtAnimAnimation *pAnimation)
{
    RwUInt32 version;
    RwInt32 i;
    RwInt32 temp;
    RpUVAnimKeyFrame *pFrames;
    _rpUVAnimCustomData *customData;

    if (!RwStreamReadInt32(stream, (RwInt32 *)&version, sizeof(RwInt32)))
        return NULL;

    customData = _rpUVAnimCustomDataStreamRead(stream);
    if (!customData)
        return NULL;

    pAnimation->customData = customData;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        /* the key frame's time and data, read as one block of reals */
        if (!RwStreamReadReal(stream, &pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return NULL;

        if (!RwStreamReadInt32(stream, &temp, sizeof(RwInt32)))
            return NULL;

        /* the stream holds each frame's previous frame as an index */
        pFrames[i].prevFrame = &pFrames[temp];
    }

    return pAnimation;
}

RwBool RpUVAnimKeyFrameStreamWrite(const RtAnimAnimation *pAnimation, RwStream *stream)
{
    RwUInt32 version = 0;
    RwInt32 i;
    RwInt32 temp;
    RpUVAnimKeyFrame *pFrames;

    if (!RwStreamWriteInt32(stream, (RwInt32 *)&version, sizeof(RwInt32)))
        return FALSE;

    if (!_rpUVAnimCustomDataStreamWrite((const _rpUVAnimCustomData *)pAnimation->customData, stream))
        return FALSE;

    pFrames = (RpUVAnimKeyFrame *)pAnimation->pFrames;
    for (i = 0; i < pAnimation->numFrames; i++)
    {
        if (!RwStreamWriteReal(stream, &pFrames[i].time, sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData)))
            return FALSE;

        temp = (RwInt32)(pFrames[i].prevFrame - pFrames);
        if (!RwStreamWriteInt32(stream, &temp, sizeof(RwInt32)))
            return FALSE;
    }

    return TRUE;
}

RwInt32 RpUVAnimKeyFrameStreamGetSize(const RtAnimAnimation *animation)
{
    RwInt32 size;

    /* three statements, as libGTASA.so's DWARF and line table have them: a size local (stdkey.cpp:251), the call added
       on 260 (`+=` at column 10, the call at 13, customData at 86, exactly what r15c clang gives for this line) and
       the frames and the 4 on 263's `+=`. Android returns one expression, which cl folds into a single lea */
    size = sizeof(RwInt32);
    size += _rpUVAnimCustomDataStreamGetSize((const _rpUVAnimCustomData *)animation->customData);
    size += animation->numFrames * (sizeof(RwReal) + sizeof(RpUVAnimKeyFrameData) + sizeof(RwInt32));

    return size;
}
