#pragma once

#include <rwcore.h>

/* a camera's frustum: its planes (RwCamera's frustumPlanes) and corners (frustumCorners, the near plane's four
   first) */
#define rwCAMERANUMFRUSTUMPLANES 6  /* real name unknown */
#define rwCAMERANUMFRUSTUMCORNERS 8  /* real name unknown */

/* A clip plane's corners: frustumCorners has the near plane's four, then the far plane's in the same order (#4452) */
#define rwCAMERANUMFRUSTUMPLANECORNERS 4  /* real name unknown */

/* The frustum planes' order in frustumPlanes, as CameraBuildPerspClipPlanes and CameraBuildParallelClipPlanes build
   them (#4452): the far plane, the near one, then the sides by the camera's right and up vectors: -right, +up, +right,
   -up */
#define rwCAMERAFRUSTUMFAR 0  /* real name unknown */
#define rwCAMERAFRUSTUMNEAR 1  /* real name unknown */
#define rwCAMERAFRUSTUMNEGRIGHT 2  /* real name unknown */
#define rwCAMERAFRUSTUMPOSUP 3  /* real name unknown */
#define rwCAMERAFRUSTUMPOSRIGHT 4  /* real name unknown */
#define rwCAMERAFRUSTUMNEGUP 5  /* real name unknown */

typedef struct rwCameraGlobals rwCameraGlobals;

struct rwCameraGlobals
{
    RwFreeList *cameraFreeList;
};

/* functions (defined in bacamera.c) */
void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size);

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size);

/* defined in bacamera.c (only declared there, as the asm's copy is the one linked) */
extern RwPluginRegistry cameraTKList;
