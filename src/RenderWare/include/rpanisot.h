/* rpanisot.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RPANISOT_H
#define RPANISOT_H

#include "rpworld.h"



#ifdef __cplusplus
extern "C" {
#endif

RwInt8 RpAnisotGetMaxSupportedMaxAnisotropy(void);
RwBool RpAnisotPluginAttach(void);
RwInt8 RpAnisotTextureGetMaxAnisotropy(RwTexture *tex);
RwTexture *RpAnisotTextureSetMaxAnisotropy(RwTexture *tex, RwInt8 val);

#ifdef __cplusplus
}
#endif

#endif /* RPANISOT_H */
