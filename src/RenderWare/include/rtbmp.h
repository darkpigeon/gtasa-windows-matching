/* rtbmp.h: RenderWare 3.6's public API, as much of it as the game, its RenderWare (src/RenderWare) and the ports
   use. sa_modern's own, written from src/RenderWare's code and the Android decompilation's RWMBR headers, not
   from the SDK's (docs/renderware-headers.md) */
#ifndef RTBMP_H
#define RTBMP_H

#include "rwcore.h"



#ifdef __cplusplus
extern "C" {
#endif

RwImage *RtBMPImageRead(const RwChar *imageName);
RwImage *RtBMPImageWrite(RwImage *image, const RwChar *imageName);

#ifdef __cplusplus
}
#endif

#endif /* RTBMP_H */
