/* rtpng.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTPNG_H
#define RTPNG_H

#include "rwcore.h"



#ifdef __cplusplus
extern "C" {
#endif

RwImage *RtPNGImageRead(const RwChar *imageName);
RwImage *RtPNGImageWrite(RwImage *image, const RwChar *imageName);

#ifdef __cplusplus
}
#endif

#endif /* RTPNG_H */
