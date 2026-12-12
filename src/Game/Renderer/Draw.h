#pragma once

#include "../Core/dma.h"

// The field of view the screen scales of CSprite::CalcScreenCoors and the occlusion's are for (they're scaled by
// DEFAULT_FOV / CDraw::GetFOV()). Real name unknown: Android has the literal
#define DEFAULT_FOV 70.0f  // real name unknown
// CGame::Initialise's and Init_overlay's starting field of view and LOD distance, before the camera sets its own.
// Real names unknown: Android has the literals
#define INITIAL_FOV 120.0f  // real name unknown
#define INITIAL_LOD_DISTANCE 500.0f  // real name unknown


class CDraw
{
protected:
    static float ms_fNearClipZ;
    static float ms_fFarClipZ;
    static float ms_fLODDistance;
    static float ms_fFOV;
    static float ms_fAspectRatio;
    static int32 Drawn;
    static int32 NotDrawn;
public:
    static UInt8 FadeRed;
    static UInt8 FadeGreen;
    static UInt8 FadeBlue;
    static UInt8 FadeValue;
    static void SetNearClipZ(float NearClipZ) { ms_fNearClipZ = NearClipZ; }
    static float GetNearClipZ() { return ms_fNearClipZ; }
    static void SetFarClipZ(float FarClipZ) { ms_fFarClipZ = FarClipZ; }
    static float GetFarClipZ() { return ms_fFarClipZ; }
    static void SetLODDistance(float LODDistance) { ms_fLODDistance = LODDistance; }
    // Android's and libGTASA's GetLODDistance declaration is left out: no file defines it and PC has no copy (a count
    // payment for LinkList.h, #3750)
    static void SetFOV(float fFOV);
    static float GetFOV() { return ms_fFOV; }
    static float CalculateAspectRatio();
    static float GetAspectRatio() { return ms_fAspectRatio; }
    // Widescreen (#5554), always on: the world keeps 4:3's vertical field of view and widens the horizontal one with
    // the screen (Hor+). The cameras' FOV stays the 4:3 one they're written for (ms_fFOV, every CCam's FOV), the
    // aspect ratio stays 4:3 (ms_fAspectRatio, from which the vertical is worked out), and the horizontal extent is
    // the 4:3 one times GetWideScreenScale(). On a 4:3 screen that's 1: PC's picture. PC's Display Setup row
    // (m_PrefsUseWideScreen: a fixed 16:9, Vert-) is gone.
    // The screen's width to height over 4:3's (16:9 1.333, 21:9 1.75, 32:9 2.667, 5:4 0.9375): how much wider than
    // 4:3's the horizontal view is, in tangent
    static float GetWideScreenScale();
    // libGTASA's DWARF declares it here (Draw.h:57) and nothing has code for it; PC's copy is Main.obj's 53d480,
    // `ret`, ahead of Main.cpp's own copies as a precompiled record this early is (pch7)
    static void InitialiseFog() {}
};
