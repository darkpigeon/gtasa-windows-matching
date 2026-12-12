#pragma once

#include "../Core/dma.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"

class CActiveOccluder;
class CMatrix;

// COccluder's packing: the centre and sizes are kept in quarter metres, the rotations in 256ths of a turn. Real names
// unknown: Android has the literals
#define OCCLUDER_UNITS_PER_METRE 4.0f  // real name unknown
#define OCCLUDER_ROTATION_STEPS 256.0f  // real name unknown

// 0x12 bytes (AddOne's index * 18). The number left bare here (#4452): NextInList's 15-bit field width
class COccluder
{
    Int16 iCenterX;  // 0x0
    Int16 iCenterY;  // 0x2
    Int16 iCenterZ;  // 0x4
    Int16 iLength;  // 0x6
    Int16 iWidth;  // 0x8
    Int16 iHeight;  // 0xa
    UInt8 iRotZ;  // 0xc
    UInt8 iRotY;  // 0xd
    UInt8 iRotX;  // 0xe

public:
    Int16 NextInList : 15;  // 0x10
    Int16 bDontStream : 1;

    bool ProcessOneOccluder(CActiveOccluder *pActive);
    bool ProcessLineSegment(Int32 Pnt1, Int32 Pnt2, CActiveOccluder *pActive);
    bool NearCamera();

    float GetCenterX() { return iCenterX / OCCLUDER_UNITS_PER_METRE; }
    float GetCenterY() { return iCenterY / OCCLUDER_UNITS_PER_METRE; }
    float GetCenterZ() { return iCenterZ / OCCLUDER_UNITS_PER_METRE; }
    void SetCenterX(float Val) { iCenterX = Val * OCCLUDER_UNITS_PER_METRE; }
    void SetCenterY(float Val) { iCenterY = Val * OCCLUDER_UNITS_PER_METRE; }
    void SetCenterZ(float Val) { iCenterZ = Val * OCCLUDER_UNITS_PER_METRE; }

    float GetLength() { return iLength / OCCLUDER_UNITS_PER_METRE; }
    float GetWidth() { return iWidth / OCCLUDER_UNITS_PER_METRE; }
    float GetHeight() { return iHeight / OCCLUDER_UNITS_PER_METRE; }
    void SetLength(float Val) { iLength = Val * OCCLUDER_UNITS_PER_METRE; }
    void SetWidth(float Val) { iWidth = Val * OCCLUDER_UNITS_PER_METRE; }
    void SetHeight(float Val) { iHeight = Val * OCCLUDER_UNITS_PER_METRE; }

    float GetRotX() { return iRotX * (TWOPI / OCCLUDER_ROTATION_STEPS); }
    float GetRotY() { return iRotY * (TWOPI / OCCLUDER_ROTATION_STEPS); }
    float GetRotZ() { return iRotZ * (TWOPI / OCCLUDER_ROTATION_STEPS); }
    void SetRotX(float Val) { iRotX = Val * (OCCLUDER_ROTATION_STEPS / TWOPI); }
    void SetRotY(float Val) { iRotY = Val * (OCCLUDER_ROTATION_STEPS / TWOPI); }
    void SetRotZ(float Val) { iRotZ = Val * (OCCLUDER_ROTATION_STEPS / TWOPI); }
};

struct COcclusionLine
{
    float BaseX;
    float BaseY;
    float DeltaX;
    float DeltaY;
    float Length;
};

// A CActiveOccluder's outline on screen (a box's silhouette has up to six edges) and the faces it hides behind (a box
// shows the camera up to three). Real names unknown: Android has the literals
#define MAX_ACTIVE_OCCLUDER_LINES 6  // real name unknown
#define MAX_ACTIVE_OCCLUDER_FACES 3  // real name unknown

// 0xac bytes (ProcessBeforeRendering's stride)
class CActiveOccluder
{
public:
    COcclusionLine Lines[MAX_ACTIVE_OCCLUDER_LINES];  // 0x0
    Int16 DistToCam;  // 0x78
    Int8 LinesUsed;  // 0x7a
    Int8 FacesUsed;  // 0x7b
    CVector FaceNormals[MAX_ACTIVE_OCCLUDER_FACES];  // 0x7c
    float FaceOffset[MAX_ACTIVE_OCCLUDER_FACES];  // 0xa0

    bool IsPointWithinOcclusionArea(float PointX, float PointY, float Radius);
    bool IsPointBehindOccluder(CVector Pos, float Radius);
};

// Names ours, not the original's (unconfirmed)
#define NUM_OCCLUDERS 1000
#define NUM_INTERIOR_OCCLUDERS 40
#define NUM_ACTIVE_OCCLUDERS 28

// ProcessLineSegment: an edge with an end behind the camera is cut where it crosses this view depth. Real name unknown
#define OCCLUSION_NEAR_CLIP_Z 1.1f  // real name unknown
// ProcessOneOccluder: an occluder whose centre's view depth is outside these isn't used. Real names unknown
#define OCCLUSION_MIN_CENTRE_Z -150.0f  // real name unknown
#define OCCLUSION_MAX_CENTRE_Z 300.0f  // real name unknown
// ProcessOneOccluder: the screen extents' start (the minimums from it, the maximums from minus it). Real name unknown
#define OCCLUSION_SCREEN_EXTENT_INIT 999999.88f  // real name unknown
// ProcessOneOccluder: an occluder narrower or lower on screen than these fractions of it hides nothing (a flat one,
// with a zero length, width or height, and a box). Real names unknown
#define OCCLUDER_FLAT_MIN_SCREEN_WIDTH 0.1f  // real name unknown
#define OCCLUDER_FLAT_MIN_SCREEN_HEIGHT 0.07f  // real name unknown
#define OCCLUDER_BOX_MIN_SCREEN_WIDTH 0.15f  // real name unknown
#define OCCLUDER_BOX_MIN_SCREEN_HEIGHT 0.1f  // real name unknown
// COccluder::NearCamera: an occluder whose nearest side is within this of the camera goes on the nearby list. Real
// name unknown
#define OCCLUDER_NEAR_CAMERA_DIST 250.0f  // real name unknown
// ProcessBeforeRendering: the far-away occluders tested for NearCamera each frame. Real name unknown
#define OCCLUDERS_FAR_AWAY_PER_FRAME 16  // real name unknown
// CEntity::IsEntityOccluded: the bound sphere's screen size is this much of its radius, and an entity longer or wider
// than OCCLUSION_BIG_ENTITY_SIZE and taller than OCCLUSION_BIG_ENTITY_HEIGHT has two more corners tested. Real names
// unknown
#define OCCLUSION_ENTITY_RADIUS_SCALE 0.9f  // real name unknown
#define OCCLUSION_BIG_ENTITY_SIZE 60.0f  // real name unknown
#define OCCLUSION_BIG_ENTITY_HEIGHT 30.0f  // real name unknown

// The map's occluders are in two lists linked by index (NextInList, -1 ending them): the far-away one, walked a few
// at a time each frame for those that came near the camera, and the nearby one, processed every frame
class COcclusion
{
public:
    static COccluder aOccluders[NUM_OCCLUDERS];
    static Int32 NumOccludersOnMap;
    static COccluder aInteriorOccluders[NUM_INTERIOR_OCCLUDERS];
    static Int32 NumInteriorOccludersOnMap;
    static CActiveOccluder aActiveOccluders[NUM_ACTIVE_OCCLUDERS];
    static Int32 NumActiveOccluders;
    static Int16 FarAwayList;
    static Int16 NearbyList;
    static Int16 ListWalkThroughFA;
    static Int16 PreviousListWalkThroughFA;

    static void Init();
    // libGTASA's DWARF declares this (occlusion.h:127); no libGTASA unit defines it
    static void AddOne(CMatrix);
    static void AddOne(float X, float Y, float Z, float ArgWidth, float ArgLength, float ArgHeight, float ZRot,
                       float YRot, float XRot, UInt32 Flags, bool bInterior);
    static void ProcessBeforeRendering();
    static bool OccluderHidesBehind(CActiveOccluder *pTestOcc, CActiveOccluder *pHideOcc);
    static bool IsPositionOccluded(CVector Pos, float Radius);
};
