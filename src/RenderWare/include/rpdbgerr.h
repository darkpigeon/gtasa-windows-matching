/* rpdbgerr.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPDBGERR_H
#define RPDBGERR_H

#include "rwcore.h"

/* the plugin the including file is part of (rwPLUGIN_ID), from the rpplugin.h of its own folder */
#include "rpplugin.h"

/* sets the last error, as the plugin's: RWERROR((code, args...)) */
#define RWERROR(ecode) \
    MACRO_START \
    { \
        RwError _rwErrorCode; \
        _rwErrorCode.pluginID = rwPLUGIN_ID; \
        _rwErrorCode.errorCode = _rwerror ecode; \
        RwErrorSet(&_rwErrorCode); \
    } \
    MACRO_STOP



#ifdef __cplusplus
extern "C" {
#endif


#ifdef __cplusplus
}
#endif

#endif /* RPDBGERR_H */
