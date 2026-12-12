#include "bapipe.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/pipe/p2/bapipe.c#1 $";

/* config/functions.csv files these four (807c40-807c8f) under babinfrm.cpp (#374), but the SDK's bapipe.obj
 * (rwcore.lib) has them, as Android's bapipe.cpp does */

/* no initialiser: a common, as the original has it among RenderWare's commons at the end of .bss (c9bc60, between
 * _resourcesModule and _RwD3D9D3D9ViewTransform), where LINK 7.0 puts its commons (#3736) */
RwInt32 _rxPipelineGlobalsOffset;

void *_rwRenderPipelineOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineGlobalsOffset = offset;

    if (!_rxPipelineOpen())
    {
        return NULL;
    }

    return instance;
}

void *_rwRenderPipelineClose(void *instance, RwInt32 offset, RwInt32 size)
{
    _rxPipelineClose();

    return instance;
}

RwBool _rwPipeAttach(void)
{
    return TRUE;
}

void _rwPipeInitForCamera(const RwCamera *camera)
{
}
