#include "bacamera.h"

#include "pipe/p2/bapipe.h"
#include "plcore/baerr.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/src/bacamera.c#2 $";

#define RWCAMERAGLOBAL(var) (RWPLUGINOFFSET(rwCameraGlobals, RwEngineInstance, cameraModule.globalsOffset)->var)

/* a new camera's clip and fog planes (RwCameraCreate) */
#define rwCAMERADEFAULTNEARPLANE 0.05f  /* real name unknown */
#define rwCAMERADEFAULTFARPLANE 10.0f  /* real name unknown */
#define rwCAMERADEFAULTFOGPLANE 5.0f  /* real name unknown */

/* the share of the device's screen Z range the camera keeps clear at each end */
#define rwCAMERAZRANGEINSET 0.0001f  /* real name unknown */

/* Android's (sizeof(RwCamera) is the original's 0x184): the first of the file's .data (8e222c) */
RwPluginRegistry cameraTKList = {sizeof(RwCamera), sizeof(RwCamera), 0, 0, NULL, NULL};

static RwInt32 _rwCameraFreeListBlockSize = 4;
static RwInt32 _rwCameraFreeListPreallocBlocks = 1;
static RwFreeList _rwCameraFreeList;

static RwModuleInfo cameraModule;

/* RenderWare's (macros, not in the SDK headers) */
#define RwFrameGetLTMMacro(_f) (&(_f)->ltm)
/* Android tests normal < 0.0f; PC takes the sign bit (sar 31, inc), so -0.0f is 0 here. Read as an RwInt32, VC6 uses
 * the value just stored to the normal where an RwSplitBits read loads it again */
#define rwFrustumPlaneSetClosest(p) \
    { \
        (p)->closestX = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.x >> 31)); \
        (p)->closestY = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.y >> 31)); \
        (p)->closestZ = (RwUInt8)(1 + (*(const RwInt32 *)&(p)->plane.normal.z >> 31)); \
    }

static RwCamera *CameraUpdateZShiftScale(RwCamera *camera);
/* Static, as in Android and the SDK's object. They're all compiled in the matching build, so VC6 emits
 * CameraBuildParallelClipPlanes, which only CameraSync calls, and RwCameraCreate reaches the asm's CameraSync through an
 * alias (#458) */
static void CameraBuildPerspClipPlanes(RwCamera *camera);
static void CameraBuildParallelClipPlanes(RwCamera *camera);
static RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera);
static RwObjectHasFrame *CameraSync(RwObjectHasFrame *type);

static RwCamera *CameraUpdateZShiftScale(RwCamera *camera)
{
    RwReal zOutInf, zOutSup;
    RwReal zInInf, zInSup;

    zOutInf = RwIm2DGetNearScreenZ();
    zOutSup = RwIm2DGetFarScreenZ();

    /* libGTASA's rows have both planes loaded in each arm and the divisors bracketed (#459) */
    switch (camera->projectionType)
    {
        case rwPARALLEL:
            {
                zInSup = camera->farPlane;
                zInInf = camera->nearPlane;
                break;
            }
        default:
            {
                zInSup = ((RwReal)1) / (camera->farPlane);
                zInInf = ((RwReal)1) / (camera->nearPlane);
                break;
            }
    }

    {
        RwReal zScale, zShift;
        RwSplitBits zInWid;
        RwReal zOutWid;
        /* keep the depth range a little inside the device's near and far screen Z */
        const RwReal zDelta = (zOutSup - zOutInf) * rwCAMERAZRANGEINSET;

        zOutSup -= zDelta;
        zOutInf += zDelta;

        zOutWid = zOutSup - zOutInf;

        zInWid.nReal = zInSup - zInInf;

        zScale = zOutWid / zInWid.nReal;
        zShift = 0.5f * ((zOutSup + zOutInf) - (zScale * (zInSup + zInInf)));

        camera->zScale = zScale;
        camera->zShift = zShift;
    }

    return camera;
}

/* (solo73, 2026-11-14) Matches. libGTASA's DWARF for its inlined copy (in CameraSync) has a `scale` local (line 242,
   no location), and its line table loads viewOffset.x at 252:33, the column of `x` in `scale = -camera->viewOffset.x;`,
   so that's the original's first statement. Under VC6 the named local's value is the one paren node that rwsched's
   probe bracket round -viewOffset.x stood in for (9 -> 5), and with it plane 3's dot product is rwcore.lib's object's
   too. The declarations are the DWARF's (the five vectors on one line, cameraLTM's initialiser on a continuation line
   at 240:9, then recip, scale, i, frustumVerts and frustumPlanes, and target in the loop's block); its names too.
   The corners and planes through locals and the far corner through a pointer give the original's size and loop.
   The rank measurements behind the earlier probes (rwcom, rwsdk3, rwsched, rwnum, rwop, rw6a, rw3b) are in git
   history. Compiled in the matching build too (see the declarations above).
   The corners' and planes' indices (#4452): frustumCorners 0-3 are the near plane's corners and 4-7 the far plane's,
   in the same order (0 +right +up, 1 -right +up, 2 -right -up, 3 +right -up, by the view window's signs), so far
   corner i + rwCAMERANUMFRUSTUMPLANECORNERS is behind near corner i; the corners stay bare subscripts, as the order
   here names them. frustumPlanes are bacamera.h's rwCAMERAFRUSTUM* (far, near, then the sides through the corners:
   -right, +up, +right, -up), the same in CameraBuildParallelClipPlanes */
static void CameraBuildPerspClipPlanes(RwCamera *camera)
{
    RwV3d vRight, vUp, vTmp, vCOP, vTmp2;
    RwMatrix *cameraLTM =
        RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwReal recip;
    RwReal scale;
    RwInt32 i;
    RwV3d *frustumVerts;
    RwFrustumPlane *frustumPlanes;

    frustumVerts = camera->frustumCorners;
    frustumPlanes = camera->frustumPlanes;

    scale = -camera->viewOffset.x;
    RwV3dScale(&vCOP, &cameraLTM->right, scale);
    RwV3dIncrementScaled(&vCOP, &cameraLTM->up, camera->viewOffset.y);

    RwV3dScale(&vRight, &cameraLTM->right, camera->viewWindow.x);
    RwV3dAdd(&vTmp, &cameraLTM->at, &vRight);
    RwV3dScale(&vUp, &cameraLTM->up, camera->viewWindow.y);
    RwV3dAdd(&vTmp, &vTmp, &vUp);

    RwV3dScale(&vRight, &vRight, 2.0f);
    RwV3dScale(&vUp, &vUp, 2.0f);

    frustumVerts[0] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vRight);
    frustumVerts[1] = vTmp;
    RwV3dSub(&vTmp, &vTmp, &vUp);
    frustumVerts[2] = vTmp;
    RwV3dAdd(&vTmp, &vTmp, &vRight);
    frustumVerts[3] = vTmp;

    for (i = 0; i < rwCAMERANUMFRUSTUMPLANECORNERS; i++)
    {
        RwV3d *target = &frustumVerts[i + rwCAMERANUMFRUSTUMPLANECORNERS];

        RwV3dSub(&vTmp, &frustumVerts[i], &vCOP);
        RwV3dAdd(&frustumVerts[i], &vCOP, &cameraLTM->pos);
        /* Accepted as the original's: RW, libGTASA's RenderWare build isn't PC's SDK objects
           (maintainer, 2026-11-20, #3296; was FAKEMATCH #2486).
           The near plane through the SDK's getter and the far one read directly. The getter's
           bracket is one more VC6 float temporary, which the corners' operand order needs (camera->nearPlane: 9
           instructions off); nothing in the bytes or libGTASA's rows says which the original wrote. (batch3) The mirror,
           the near plane direct and the far one through RwCameraGetFarClipPlane, matches too; both direct is 19 bytes
           off, both getters 32; libGTASA's const-0 i initialised at its declaration changes nothing */
        RwV3dIncrementScaled(&frustumVerts[i], &vTmp, RwCameraGetNearClipPlane(camera));
        RwV3dAdd(target, &vCOP, &cameraLTM->pos);
        RwV3dIncrementScaled(target, &vTmp, camera->farPlane);
    }

    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal = cameraLTM->at;
    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.distance = RwV3dDotProduct(&frustumVerts[4], &cameraLTM->at);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMFAR]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[0], &frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEAR]);

    RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSUP]);

    RwV3dSub(&vTmp, &frustumVerts[3], &frustumVerts[7]);
    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[7]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGUP]);
}

/* Not in the SDK's object, which has it inlined into CameraSync, as cl now does (early=101 at /d2inlS100).
 * The text fits libGTASA's line table for its copy (inlined into CameraSync too, bacamera.cpp 368-451; r4f, 2026-11-25,
 * #2291): each RwV3dScale/RwV3dIncrementScaled call is one row at column 5, so a macro (the SDK's: its DWARF has no
 * temporaries for one), and pos.z is `-` at 447:9 with the macro at 447:10, -RwV3dDotProduct on a continuation line.
 * The y half's columns place characters: `scale = -(camera->recipViewWindow.y) * 0.5f` has y at 429:39 and `*` at
 * 429:42; the next scale line has `+` at 432:33, `*` at 432:45 and viewOffset's y at 432:67, so four characters
 * before `scale` and one before `camera`; pos.y has `-` at 439:29, then `+` at 440:20 and the macro at 440:23, on a
 * continuation line whose indent the rows don't show. This replaces two local copies of the macros.
 * Not as libGTASA has it, with the same bytes: single bracket pairs, none nested, as in the parallel builder; each
 * half's second scale line in two statements (the product, then 0.5f minus or plus it, one statement at 432 in
 * libGTASA) and its pos line through a `dot` local (one statement over two lines there); and 0.5f, which is 19
 * characters there (432:33, 439:29), some spelling VC6 folds the same (casts and brackets round a constant fold).
 * `scale * (camera->viewOffset.y)` is libGTASA's operand order (the other order gives the same bytes). VC6's scheduler
 * (docs/decompiling.md#vc6s-scheduler) cuts CameraSync's big block every 82 nodes, and each pair round arithmetic or a
 * member read is one paren node: the x half needs 81 nodes ahead of the first cut and the y half 79 ahead of the
 * second, as in the SDK object. The split also sets pos.z's product order: VC6 ranks address temporaries by their
 * number mod 4, and each statement or pair ahead of the at vector's first read (the x half's IncrementScaled) moves the
 * at and pos numbers by one. With the split, at.x's temporary is tv392, a multiple of 4 as tv360 was under the old
 * nested brackets; with the x half's second scale line in one statement it is tv391 and pos.z's first two products
 * swap (pfv's 4 bytes). Each of the 14 pairs taken out alone, the split undone in either half, or either dot product
 * written in place puts the function 26 to 273 bytes off (cs2, 2026-11-27). */
static RwCamera *CameraBuildPerspViewMatrix(RwCamera *camera)
{
    RwReal scale;
    RwV3d vVector;
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;
    RwReal dot;

    scale = (-(camera->recipViewWindow.x) * 0.5f);
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = (scale * (camera->viewOffset.x));
    scale = (0.5f - scale);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    dot = (RwV3dDotProduct(&vVector, &cameraLTM->pos));
    viewMatrix->pos.x = (0.5f - (scale + dot));

    scale = (-(camera->recipViewWindow.y) * 0.5f);
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = (scale * (camera->viewOffset.y));
    scale = (0.5f + scale);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    dot = (RwV3dDotProduct(&vVector, &cameraLTM->pos));
    viewMatrix->pos.y = (0.5f - (scale + dot));

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}


/* The corners after the transform and the planes are reached through locals, where Android writes camera->...: VC6
 * gives the original's code only with both (0x4eb and 0x47c bytes with one or the other) */
static void CameraBuildParallelClipPlanes(RwCamera *camera)
{
    RwReal farPlane, nearPlane;
    RwReal width, height;
    RwMatrix *cameraLTM;
    RwReal offsetx, offsety;
    RwReal offset;
    RwV3d vTmp, vTmp2;
    RwReal recip;
    RwV3d *frustumVerts = camera->frustumCorners;
    RwFrustumPlane *frustumPlanes = camera->frustumPlanes;

    cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));

    width = camera->viewWindow.x;
    height = camera->viewWindow.y;

    nearPlane = camera->nearPlane;
    farPlane = camera->farPlane;

    offsetx = -camera->viewOffset.x;
    offsety = camera->viewOffset.y;

    frustumVerts[0].z = frustumVerts[1].z = frustumVerts[2].z = frustumVerts[3].z = nearPlane;
    frustumVerts[4].z = frustumVerts[5].z = frustumVerts[6].z = frustumVerts[7].z = farPlane;

    /* the view offset shears the box: none at the camera's plane (z = 1), more the further a plane is from it */
    offset = offsetx * (1.0f - nearPlane);
    frustumVerts[0].x = frustumVerts[3].x = width + offset;
    frustumVerts[1].x = frustumVerts[2].x = offset - width;

    offset = offsetx * (1.0f - farPlane);
    frustumVerts[4].x = frustumVerts[7].x = width + offset;
    frustumVerts[5].x = frustumVerts[6].x = offset - width;

    offset = (1.0f - nearPlane) * offsety;
    frustumVerts[0].y = frustumVerts[1].y = height + offset;
    frustumVerts[2].y = frustumVerts[3].y = offset - height;

    offset = (1.0f - farPlane) * offsety;
    frustumVerts[4].y = frustumVerts[5].y = height + offset;
    frustumVerts[6].y = frustumVerts[7].y = offset - height;

    RwV3dTransformPoints(frustumVerts, frustumVerts, rwCAMERANUMFRUSTUMCORNERS, cameraLTM);

    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal = cameraLTM->at;
    frustumPlanes[rwCAMERAFRUSTUMFAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[4], &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMFAR]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMFAR].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.distance =
        RwV3dDotProduct(&frustumVerts[0], &frustumPlanes[rwCAMERAFRUSTUMNEAR].plane.normal);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEAR]);

    RwV3dSub(&vTmp, &frustumVerts[1], &frustumVerts[5]);
    RwV3dSub(&vTmp2, &frustumVerts[6], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &vTmp, &vTmp2);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT]);

    RwV3dSub(&vTmp2, &frustumVerts[4], &frustumVerts[5]);
    RwV3dCrossProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &vTmp2, &vTmp);
    _rwV3dNormalizeMacro(recip, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal,
                         &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal, &frustumVerts[1]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSUP]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal,
                &frustumPlanes[rwCAMERAFRUSTUMNEGRIGHT].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMPOSRIGHT]);

    RwV3dNegate(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &frustumPlanes[rwCAMERAFRUSTUMPOSUP].plane.normal);
    frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.distance =
        RwV3dDotProduct(&frustumPlanes[rwCAMERAFRUSTUMNEGUP].plane.normal, &frustumVerts[3]);
    rwFrustumPlaneSetClosest(&frustumPlanes[rwCAMERAFRUSTUMNEGUP]);
}

/* Written as CameraBuildPerspViewMatrix, whose layout libGTASA shows for this one too (bacamera.cpp 608-691, inlined
 * into CameraSync; r4f, 2026-11-25, #2291): the SDK's RwV3dScale/RwV3dIncrementScaled (one row each at column 5),
 * -RwV3dDotProduct for pos.z (687:9, 687:10), y at 669:39 and `*` at 669:42, the second scale line's `*` at 672:22 with
 * viewOffset's y at 672:44, and the pos lines' `-` at 665:29 and 679:29 with `+` at 666:20 and 680:20 ahead of the
 * macro at 666:23 and 680:23 (`scale + (RwV3dDotProduct(...))`). The first half's scale lines are hoisted out of their
 * rows (its negation folds into IncrementScaled's subtractions there). This replaces two local copies of the macros.
 * Not as libGTASA has it, with the same bytes: single bracket pairs, none nested, and the y half's pos line in three
 * statements through a `dot` local. VC6's scheduler (docs/decompiling.md#vc6s-scheduler) cuts this function's block
 * every 82 nodes, and each pair round arithmetic or a member read is one paren node: the x half needs 80 nodes ahead of
 * the first cut and the y half 77 ahead of the second, as in the SDK object. These are the pairs that give both counts
 * (pfv, 2026-11-26): each one taken out alone puts the function 4 to 56 lines off. */
static RwCamera *CameraBuildParallelViewMatrix(RwCamera *camera)
{
    RwReal scale;
    RwV3d vVector;
    const RwMatrix *cameraLTM = RwFrameGetLTMMacro(RwCameraGetFrame(camera));
    RwMatrix *viewMatrix = &camera->viewMatrix;
    RwReal dot;

    scale = (-(camera->recipViewWindow.x) * 0.5f);
    RwV3dScale(&vVector, &cameraLTM->right, scale);
    scale = -((camera->viewOffset.x) * scale);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.x = vVector.x;
    viewMatrix->up.x = vVector.y;
    viewMatrix->at.x = vVector.z;
    viewMatrix->pos.x = (0.5f - (scale + (RwV3dDotProduct(&vVector, &cameraLTM->pos))));

    scale = (-(camera->recipViewWindow.y) * 0.5f);
    RwV3dScale(&vVector, &cameraLTM->up, scale);
    scale = ((camera->viewOffset.y) * scale);
    RwV3dIncrementScaled(&vVector, &cameraLTM->at, scale);

    viewMatrix->right.y = vVector.x;
    viewMatrix->up.y = vVector.y;
    viewMatrix->at.y = vVector.z;
    dot = (RwV3dDotProduct(&vVector, &cameraLTM->pos));
    scale = (scale + dot);
    viewMatrix->pos.y = (0.5f - scale);

    viewMatrix->right.z = cameraLTM->at.x;
    viewMatrix->up.z = cameraLTM->at.y;
    viewMatrix->at.z = cameraLTM->at.z;
    viewMatrix->pos.z = -RwV3dDotProduct(&cameraLTM->pos, &cameraLTM->at);

    RwMatrixOptimize(viewMatrix, NULL);

    return camera;
}

/* Matches with CameraBuildPerspViewMatrix as it is above (its comment has what that takes). */
static RwObjectHasFrame *CameraSync(RwObjectHasFrame *type)
{
    RwCamera *camera = (RwCamera *)type;

    if (camera->projectionType == rwPERSPECTIVE)
    {
        CameraBuildPerspViewMatrix(camera);
        CameraBuildPerspClipPlanes(camera);
    }
    else
    {
        CameraBuildParallelViewMatrix(camera);
        CameraBuildParallelClipPlanes(camera);
    }

    RwBBoxCalculate(&camera->frustumBoundBox, camera->frustumCorners, rwCAMERANUMFRUSTUMCORNERS);

    return type;
}

static RwCamera *CameraEndUpdate(RwCamera *camera)
{
    RwStandardFunc CameraEndUpdateFunc;

    CameraEndUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERAENDUPDATE]);

    if (CameraEndUpdateFunc(NULL, (void *)camera, 0))
    {
        RWSRCGLOBAL(curCamera) = NULL;

        return camera;
    }

    return NULL;
}

static RwCamera *CameraBeginUpdate(RwCamera *camera)
{
    RwStandardFunc CameraBeginUpdateFunc;

    RWSRCGLOBAL(curCamera) = camera;

    _rwFrameSyncDirty();

    CameraBeginUpdateFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERABEGINUPDATE]);

    if (CameraBeginUpdateFunc(NULL, (void *)camera, 0))
    {
        _rwPipeInitForCamera(camera);

        return camera;
    }

    return NULL;
}

void *_rwCameraClose(void *instance, RwInt32 offset, RwInt32 size)
{
    if (RWCAMERAGLOBAL(cameraFreeList))
    {
        RwFreeListDestroy(RWCAMERAGLOBAL(cameraFreeList));
        RWCAMERAGLOBAL(cameraFreeList) = NULL;
    }

    cameraModule.numInstances--;

    return instance;
}

void RwCameraSetFreeListCreateParams(RwInt32 blockSize, RwInt32 numBlocksToPrealloc)
{
    _rwCameraFreeListBlockSize = blockSize;
    _rwCameraFreeListPreallocBlocks = numBlocksToPrealloc;
}

void *_rwCameraOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    cameraModule.globalsOffset = offset;

    RWCAMERAGLOBAL(cameraFreeList) =
        RwFreeListCreateAndPreallocateSpace(cameraTKList.sizeOfStruct, _rwCameraFreeListBlockSize, sizeof(RwUInt32),
                                            _rwCameraFreeListPreallocBlocks, &_rwCameraFreeList,
                                            rwMEMHINTDUR_GLOBAL | rwID_CAMERA);
    if (!RWCAMERAGLOBAL(cameraFreeList))
    {
        return NULL;
    }

    cameraModule.numInstances++;

    return instance;
}

RwCamera *RwCameraEndUpdate(RwCamera *camera)
{
    RwCamera *result;

    result = camera->endUpdate(camera);

    return result;
}

RwCamera *RwCameraBeginUpdate(RwCamera *camera)
{
    return camera->beginUpdate(camera);
}

RwCamera *RwCameraSetViewOffset(RwCamera *camera, const RwV2d *offset)
{
    RwFrame *frame;

    camera->viewOffset = *offset;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip)
{
    RwFrame *frame;

    camera->nearPlane = nearClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip)
{
    RwFrame *frame;

    camera->farPlane = farClip;

    CameraUpdateZShiftScale(camera);

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere)
{
    const RwFrustumPlane *frustumPlane;
    RwInt32 numPlanes;
    RwFrustumTestResult result;

    result = rwSPHEREINSIDE;
    frustumPlane = camera->frustumPlanes;
    numPlanes = rwCAMERANUMFRUSTUMPLANES;

    while (numPlanes--)
    {
        RwReal nDot;

        nDot = RwV3dDotProduct(&sphere->center, &frustumPlane->plane.normal);
        nDot -= frustumPlane->plane.distance;

        if (nDot > sphere->radius)
        {
            return rwSPHEREOUTSIDE;
        }

        if (nDot > -sphere->radius)
        {
            result = rwSPHEREBOUNDARY;
        }

        frustumPlane++;
    }

    return result;
}

RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *color, RwInt32 clearMode)
{
    RwStandardFunc CameraClearFunc;

    CameraClearFunc = RWSRCGLOBAL(stdFunc[rwSTANDARDCAMERACLEAR]);

    if (CameraClearFunc((void *)camera, (void *)color, clearMode))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraShowRaster(RwCamera *camera, void *dev, RwUInt32 flags)
{
    if (RwRasterShowRaster(RwCameraGetRaster(camera), dev, flags))
    {
        return camera;
    }

    return NULL;
}

RwCamera *RwCameraSetProjection(RwCamera *camera, RwCameraProjection projection)
{
    /* the original tests the range (test, jle, cmp 2, jg), where Android has == rwPERSPECTIVE || == rwPARALLEL */
    if ((projection > rwNACAMERAPROJECTION) && (projection <= rwPARALLEL))
    {
        RwFrame *frame;

        camera->projectionType = projection;

        frame = RwCameraGetFrame(camera);
        if (frame)
        {
            RwFrameUpdateObjects(frame);
        }

        CameraUpdateZShiftScale(camera);

        return camera;
    }

    RWERRORCORE((E_RW_BADPARAM, "Invalid projection type specified"));
    return NULL;
}

RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow)
{
    RwFrame *frame;

    /* PC has no Android's check for a zero view window here */
    camera->viewWindow = *viewWindow;
    camera->recipViewWindow.x = 1.0f / camera->viewWindow.x;
    camera->recipViewWindow.y = 1.0f / camera->viewWindow.y;

    frame = RwCameraGetFrame(camera);
    if (frame)
    {
        RwFrameUpdateObjects(frame);
    }

    return camera;
}

RwInt32 RwCameraRegisterPlugin(RwInt32 size, RwUInt32 pluginID, RwPluginObjectConstructor constructCB,
                               RwPluginObjectDestructor destructCB, RwPluginObjectCopy copyCB)
{
    RwInt32 plug;

    plug = _rwPluginRegistryAddPlugin(&cameraTKList, size, pluginID, constructCB, destructCB, copyCB);

    return plug;
}

RwInt32 RwCameraGetPluginOffset(RwUInt32 pluginID)
{
    RwInt32 offset;

    offset = _rwPluginRegistryGetPluginOffset(&cameraTKList, pluginID);

    return offset;
}

RwBool RwCameraValidatePlugins(const RwCamera *camera)
{
    return TRUE;
}

RwBool RwCameraDestroy(RwCamera *camera)
{
    _rwPluginRegistryDeInitObject(&cameraTKList, camera);

    _rwObjectHasFrameReleaseFrame(camera);

    RwFreeListFree(RWCAMERAGLOBAL(cameraFreeList), camera);

    return TRUE;
}

RwCamera *RwCameraCreate(void)
{
    RwCamera *camera;

    camera = (RwCamera *)RwFreeListAlloc(RWCAMERAGLOBAL(cameraFreeList), rwMEMHINTDUR_EVENT | rwID_CAMERA);
    if (!camera)
    {
        return NULL;
    }

    rwObjectHasFrameInitialize(camera, rwCAMERA, 0, CameraSync);

    camera->beginUpdate = CameraBeginUpdate;
    camera->endUpdate = CameraEndUpdate;

    camera->viewWindow.x = camera->viewWindow.y = 1.0f;
    camera->recipViewWindow.x = camera->recipViewWindow.y = 1.0f;

    camera->viewOffset.x = camera->viewOffset.y = 0.0f;
    camera->nearPlane = rwCAMERADEFAULTNEARPLANE;
    camera->farPlane = rwCAMERADEFAULTFARPLANE;
    camera->fogPlane = rwCAMERADEFAULTFOGPLANE;

    camera->frameBuffer = NULL;
    camera->zBuffer = NULL;

    camera->projectionType = rwPERSPECTIVE;
    CameraUpdateZShiftScale(camera);

    camera->viewMatrix.flags = 0;

    _rwPluginRegistryInitObject(&cameraTKList, camera);

    return camera;
}

RwCamera *RwCameraClone(RwCamera *camera)
{
    RwCamera *oldCamera = camera;
    RwCamera *newCamera;

    newCamera = RwCameraCreate();
    if (!newCamera)
    {
        return NULL;
    }

    RwCameraSetFrame(newCamera, RwCameraGetFrame(oldCamera));

    newCamera->beginUpdate = oldCamera->beginUpdate;
    newCamera->endUpdate = oldCamera->endUpdate;

    newCamera->viewWindow.x = oldCamera->viewWindow.x;
    newCamera->viewWindow.y = oldCamera->viewWindow.y;

    newCamera->recipViewWindow.x = oldCamera->recipViewWindow.x;
    newCamera->recipViewWindow.y = oldCamera->recipViewWindow.y;

    newCamera->viewOffset.x = oldCamera->viewOffset.x;
    newCamera->viewOffset.y = oldCamera->viewOffset.y;

    newCamera->nearPlane = oldCamera->nearPlane;
    newCamera->farPlane = oldCamera->farPlane;
    newCamera->fogPlane = oldCamera->fogPlane;

    newCamera->frameBuffer = oldCamera->frameBuffer;
    newCamera->zBuffer = oldCamera->zBuffer;

    newCamera->projectionType = oldCamera->projectionType;

    CameraUpdateZShiftScale(newCamera);

    _rwPluginRegistryCopyObject(&cameraTKList, newCamera, oldCamera);

    return newCamera;
}
