#include "occlusion.h"

#include "Draw.h"
#include "../Collision/ColModel.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Game.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../skeleton/skeleton.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855010-8550b0, #383)
#include "../Vehicles/handlingMgr.h"

// The numbers left bare in this file (#4452) are a box occluder's geometry: its 8 corners and 6 faces, the corners and
// faces each edge joins as ProcessLineSegment's and bFaceFacingCamera's subscripts, a flat occluder's 4 corners, and
// the angles' degrees (360, 180), as Android has them.

typedef CVector COccVector;

// real name unknown: nothing in the original refers to c785f0-c785f3, between aOccluders and the header constants, so
// it's defined first, as the precompiled header lays out the last defined first (was the end of unk_c73fb1)
int32 occlusionUnreferencedWord;
COccluder COcclusion::aOccluders[NUM_OCCLUDERS];
Int32 COcclusion::NumOccludersOnMap;
COccluder COcclusion::aInteriorOccluders[NUM_INTERIOR_OCCLUDERS];
Int32 COcclusion::NumInteriorOccludersOnMap;
CActiveOccluder COcclusion::aActiveOccluders[NUM_ACTIVE_OCCLUDERS];
Int32 COcclusion::NumActiveOccluders;
Int16 COcclusion::FarAwayList = -1;
Int16 COcclusion::NearbyList = -1;
Int16 COcclusion::ListWalkThroughFA = -1;
Int16 COcclusion::PreviousListWalkThroughFA = -1;

// Android's; nothing in the original refers to it (c73cb8)
bool gFaceFacingCamera[8];
COccVector gOccluderCoors[8];
COccVector gCenterOnScreen;
COccVector gOccluderCoorsOnScreen[8];
bool gOccluderCoorsValid[8];
float gMinXInOccluder;
float gMaxXInOccluder;
float gMinYInOccluder;
float gMaxYInOccluder;
#if defined(PLATFORM_PSP)
static float pspOccScaleX = 480.0f;
static float pspOccScaleY = 272.0f;
#endif

bool CalcScreenCoors(const COccVector &In, COccVector *pResult, float *pScaleX, float *pScaleY)
{
    *pResult = TheCamera.GetViewMatrix() * In;

    if (pResult->z > 1.0f)
    {
        float recipZ = 1.0f / pResult->z;
        pResult->x = pResult->x * (recipZ * RsGlobal.screenWidth);
        pResult->y = pResult->y * (recipZ * RsGlobal.screenHeight);

#if defined(PLATFORM_PSP)
        *pScaleX = recipZ * pspOccScaleX;
        *pScaleY = recipZ * pspOccScaleY;
#else
        *pScaleX = recipZ * RsGlobal.screenWidth;
        *pScaleY = recipZ * RsGlobal.screenHeight;

        *pScaleX *= DEFAULT_FOV / CDraw::GetFOV();
        // a pixel across is as wide as one down with the Hor+ view (#5554): PC's stretched 4:3
        *pScaleX /= CDraw::GetWideScreenScale();
        *pScaleY *= DEFAULT_FOV / CDraw::GetFOV();
#endif

        return true;
    }

    return false;
}

bool CalcScreenCoors(const COccVector &In, COccVector *pResult)
{
    *pResult = TheCamera.GetViewMatrix() * In;

    if (pResult->z > 1.0f)
    {
        float recipZ = 1.0f / pResult->z;
        pResult->x = pResult->x * (recipZ * RsGlobal.screenWidth);
        pResult->y = pResult->y * (recipZ * RsGlobal.screenHeight);

        return true;
    }

    return false;
}

bool DoesInfiniteLineCrossFiniteLine(float Finite1X, float Finite1Y, float Finite2X, float Finite2Y, float BaseX,
                                     float BaseY, float DeltaX, float DeltaY)
{
    return ((Finite1X - BaseX) * DeltaY - (Finite1Y - BaseY) * DeltaX) *
               ((Finite2X - BaseX) * DeltaY - (Finite2Y - BaseY) * DeltaX) <
           0.0f;
}

bool DoesInfiniteLineTouchScreen(float BaseX, float BaseY, float DeltaX, float DeltaY)
{
    if (BaseX > 0.0f && BaseY > 0.0f && BaseX < RsGlobal.screenWidth && BaseY < RsGlobal.screenHeight)
        return true;

    if (DoesInfiniteLineCrossFiniteLine(0.0f, 0.0f, RsGlobal.screenWidth, 0.0f, BaseX, BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(0.0f, 0.0f, 0.0f, RsGlobal.screenHeight, BaseX, BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(RsGlobal.screenWidth, 0.0f, RsGlobal.screenWidth, RsGlobal.screenHeight, BaseX,
                                        BaseY, DeltaX, DeltaY))
        return true;
    if (DoesInfiniteLineCrossFiniteLine(0.0f, RsGlobal.screenHeight, RsGlobal.screenWidth, RsGlobal.screenHeight, BaseX,
                                        BaseY, DeltaX, DeltaY))
        return true;

    return false;
}

// Android's occlusion.cpp:99 (libGTASA's DWARF :176, external); nothing reads it, here or on Android. It's the first of
// the original's .bss here (c73c68, 56 bytes), as the precompiled header lays out the last defined first; the 4 bytes
// ahead of it (c73c64) are the alignment of this file's 8-aligned .bss after mblur.cpp's
RwIm2DVertex vertexbufferT[2];

void COcclusion::Init()
{
    NumOccludersOnMap = 0;
    NumInteriorOccludersOnMap = 0;

    FarAwayList = -1;
    NearbyList = -1;
    ListWalkThroughFA = -1;
    PreviousListWalkThroughFA = -1;
}

void COcclusion::AddOne(float X, float Y, float Z, float ArgWidth, float ArgLength, float ArgHeight, float ZRot,
                        float YRot, float XRot, UInt32 Flags, bool bInterior)
{
    Int32 Length, Width, Height;
    Int32 NumZeros;

    NumZeros = 0;

    Length = CMaths::Abs(ArgLength);
    Width = CMaths::Abs(ArgWidth);
    Height = CMaths::Abs(ArgHeight);

    if (Length == 0)
        NumZeros++;
    if (Width == 0)
        NumZeros++;
    if (Height == 0)
        NumZeros++;

    if (NumZeros > 1)
        return;

    while (ZRot < 0.0f)
        ZRot += 360.0f;
    while (ZRot > 360.0f)
        ZRot -= 360.0f;
    while (YRot < 0.0f)
        YRot += 360.0f;
    while (YRot > 360.0f)
        YRot -= 360.0f;
    while (XRot < 0.0f)
        XRot += 360.0f;
    while (XRot > 360.0f)
        XRot -= 360.0f;

    XRot *= PI / 180.0f;
    YRot *= PI / 180.0f;
    ZRot *= PI / 180.0f;

    if (!bInterior)
    {
        if (NumOccludersOnMap < NUM_OCCLUDERS)
        {
            aOccluders[NumOccludersOnMap].SetCenterX(X);
            aOccluders[NumOccludersOnMap].SetCenterY(Y);
            aOccluders[NumOccludersOnMap].SetCenterZ(Z);
            aOccluders[NumOccludersOnMap].SetLength(Length);
            aOccluders[NumOccludersOnMap].SetWidth(Width);
            aOccluders[NumOccludersOnMap].SetHeight(Height);
            aOccluders[NumOccludersOnMap].SetRotX(XRot);
            aOccluders[NumOccludersOnMap].SetRotY(YRot);
            aOccluders[NumOccludersOnMap].SetRotZ(ZRot);
            if (Flags)
                aOccluders[NumOccludersOnMap].bDontStream = true;
            else
                aOccluders[NumOccludersOnMap].bDontStream = false;
            aOccluders[NumOccludersOnMap].NextInList = FarAwayList;
            FarAwayList = NumOccludersOnMap;

            NumOccludersOnMap++;
        }
    }
    else
    {
        if (NumInteriorOccludersOnMap < NUM_INTERIOR_OCCLUDERS)
        {
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterX(X);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterY(Y);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetCenterZ(Z);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetLength(Length);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetWidth(Width);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetHeight(Height);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotX(XRot);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotY(YRot);
            aInteriorOccluders[NumInteriorOccludersOnMap].SetRotZ(ZRot);

            NumInteriorOccludersOnMap++;
        }
    }
}

bool IsPointInsideLine(float LineBaseX, float LineBaseY, float LineDeltaX, float LineDeltaY, float TestPointX,
                       float TestPointY, float Radius)
{
    if ((TestPointX - LineBaseX) * LineDeltaY - (TestPointY - LineBaseY) * LineDeltaX < Radius)
        return false;
    return true;
}

bool COcclusion::OccluderHidesBehind(CActiveOccluder *pTestOcc, CActiveOccluder *pHideOcc)
{
    Int32 TestLine, HideLine;
    COcclusionLine *pTestLine, *pHideLine;

    if (pTestOcc->LinesUsed == 0)
        return pHideOcc->LinesUsed == 0;

    for (TestLine = 0; TestLine < pTestOcc->LinesUsed; TestLine++)
    {
        pTestLine = &pTestOcc->Lines[TestLine];
        for (HideLine = 0; HideLine < pHideOcc->LinesUsed; HideLine++)
        {
            pHideLine = &pHideOcc->Lines[HideLine];

            if (!IsPointInsideLine(pHideLine->BaseX, pHideLine->BaseY, pHideLine->DeltaX, pHideLine->DeltaY,
                                   pTestLine->BaseX, pTestLine->BaseY, 0.0f))
                return false;
            if (!IsPointInsideLine(pHideLine->BaseX, pHideLine->BaseY, pHideLine->DeltaX, pHideLine->DeltaY,
                                   pTestLine->BaseX + pTestLine->DeltaX * pTestLine->Length,
                                   pTestLine->BaseY + pTestLine->DeltaY * pTestLine->Length, 0.0f))
                return false;
        }
    }

    return true;
}

bool COccluder::ProcessLineSegment(Int32 Pnt1, Int32 Pnt2, CActiveOccluder *pActive)
{
    COccVector CoorsPoint1, CoorsPoint2;
    COccVector CoorsPoint1OnScreen, CoorsPoint2OnScreen;
    float Diff1, Diff2, Interp;
    float BaseX, BaseY, DeltaX, DeltaY;
    float ScaleX, ScaleY;

    if (!gOccluderCoorsValid[Pnt1] && !gOccluderCoorsValid[Pnt2])
        return true;

    if (gOccluderCoorsValid[Pnt1])
    {
        CoorsPoint1OnScreen = gOccluderCoorsOnScreen[Pnt1];
    }
    else
    {
        Diff1 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt1]).z - OCCLUSION_NEAR_CLIP_Z);
        Diff2 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt2]).z - OCCLUSION_NEAR_CLIP_Z);
        Interp = Diff2 / (Diff1 + Diff2);
        CoorsPoint1 = gOccluderCoors[Pnt1] * Interp + gOccluderCoors[Pnt2] * (1.0f - Interp);
        if (!CalcScreenCoors(CoorsPoint1, &CoorsPoint1OnScreen, &ScaleX, &ScaleY))
            return true;
    }

    if (gOccluderCoorsValid[Pnt2])
    {
        CoorsPoint2OnScreen = gOccluderCoorsOnScreen[Pnt2];
    }
    else
    {
        Diff1 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt1]).z - OCCLUSION_NEAR_CLIP_Z);
        Diff2 = CMaths::Abs((TheCamera.GetViewMatrix() * gOccluderCoors[Pnt2]).z - OCCLUSION_NEAR_CLIP_Z);
        Interp = Diff2 / (Diff1 + Diff2);
        CoorsPoint2 = gOccluderCoors[Pnt1] * Interp + gOccluderCoors[Pnt2] * (1.0f - Interp);
        if (!CalcScreenCoors(CoorsPoint2, &CoorsPoint2OnScreen, &ScaleX, &ScaleY))
            return true;
    }

    gMinXInOccluder = CMaths::Min(gMinXInOccluder, CoorsPoint1OnScreen.x);
    gMinXInOccluder = CMaths::Min(gMinXInOccluder, CoorsPoint2OnScreen.x);
    gMaxXInOccluder = CMaths::Max(gMaxXInOccluder, CoorsPoint1OnScreen.x);
    gMaxXInOccluder = CMaths::Max(gMaxXInOccluder, CoorsPoint2OnScreen.x);
    gMinYInOccluder = CMaths::Min(gMinYInOccluder, CoorsPoint1OnScreen.y);
    gMinYInOccluder = CMaths::Min(gMinYInOccluder, CoorsPoint2OnScreen.y);
    gMaxYInOccluder = CMaths::Max(gMaxYInOccluder, CoorsPoint1OnScreen.y);
    gMaxYInOccluder = CMaths::Max(gMaxYInOccluder, CoorsPoint2OnScreen.y);

    DeltaX = CoorsPoint2OnScreen.x - CoorsPoint1OnScreen.x;
    DeltaY = CoorsPoint2OnScreen.y - CoorsPoint1OnScreen.y;

    BaseX = CoorsPoint1OnScreen.x;
    BaseY = CoorsPoint1OnScreen.y;

    if (!IsPointInsideLine(BaseX, BaseY, DeltaX, DeltaY, gCenterOnScreen.x, gCenterOnScreen.y, 0.0f))
    {
        BaseX += DeltaX;
        BaseY += DeltaY;
        DeltaX = -DeltaX;
        DeltaY = -DeltaY;
    }

    pActive->Lines[pActive->LinesUsed].Length = CMaths::Sqrt(DeltaX * DeltaX + DeltaY * DeltaY);
    DeltaX /= pActive->Lines[pActive->LinesUsed].Length;
    DeltaY /= pActive->Lines[pActive->LinesUsed].Length;

    pActive->Lines[pActive->LinesUsed].BaseX = BaseX;
    pActive->Lines[pActive->LinesUsed].BaseY = BaseY;
    pActive->Lines[pActive->LinesUsed].DeltaX = DeltaX;
    pActive->Lines[pActive->LinesUsed].DeltaY = DeltaY;

    if (!DoesInfiniteLineTouchScreen(BaseX, BaseY, DeltaX, DeltaY))
    {
        if (IsPointInsideLine(BaseX, BaseY, DeltaX, DeltaY, RsGlobal.screenWidth * 0.5f, RsGlobal.screenHeight * 0.5f,
                              0.0f))
            return false;
        return true;
    }

    pActive->LinesUsed++;
    return false;
}

bool CActiveOccluder::IsPointWithinOcclusionArea(float PointX, float PointY, float Radius)
{
    Int32 Line;

    for (Line = 0; Line < LinesUsed; Line++)
    {
        if (!IsPointInsideLine(Lines[Line].BaseX, Lines[Line].BaseY, Lines[Line].DeltaX, Lines[Line].DeltaY, PointX,
                               PointY, Radius))
            return false;
    }
    return true;
}

// Each of the twelve face tests is an if nested in an if (a ternary, `(a ^ b) ? ProcessLineSegment(...) : false`,
// compiles the same): written `(a ^ b) && ProcessLineSegment(...)`, cl kept bFaceFacingCamera[4] in al across the
// second group's last two tests, where the original loads [4] and [5] into bl (13 masked instructions). libGTASA has
// Android's `a != b && ProcessLineSegment(...)` on one line each (columns [7 30 56]), but `!=` is cl's cmp, not the
// original's xor, so the PC text differs from the mobile one there anyway. GetRotX's call without the draft's extra
// brackets round it, with the tests nested, puts the EH state store after the second product's lea, as the original.
bool COccluder::ProcessOneOccluder(CActiveOccluder *pActive)
{
    CVector VecX, VecY, VecZ, Pos;
    float ScaleX, ScaleY;
    bool bFaceFacingCamera[6];
    CVector FaceNormal[6];
    Int32 C, Face;

    pActive->LinesUsed = 0;

    Pos = CVector(GetCenterX(), GetCenterY(), GetCenterZ());

    if (!CalcScreenCoors(Pos, &gCenterOnScreen, &ScaleX, &ScaleY))
        return false;
    if (gCenterOnScreen.z < OCCLUSION_MIN_CENTRE_Z)
        return false;
    if (gCenterOnScreen.z > OCCLUSION_MAX_CENTRE_Z)
        return false;

    pActive->DistToCam = gCenterOnScreen.z - CVector(GetLength(), GetWidth(), GetHeight()).Magnitude();

    CMatrix XRot, YRot, ZRot, Full;
    XRot.SetRotateX(GetRotX());
    YRot.SetRotateY(GetRotY());
    ZRot.SetRotateZ(GetRotZ());
    Full = YRot * XRot * ZRot;

    gMinXInOccluder = gMinYInOccluder = OCCLUSION_SCREEN_EXTENT_INIT;
    gMaxXInOccluder = gMaxYInOccluder = -OCCLUSION_SCREEN_EXTENT_INIT;

    if (GetLength() == 0.0f || GetWidth() == 0.0f || GetHeight() == 0.0f)
    {
        if (GetLength() == 0.0f)
        {
            VecX = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
            VecY = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);
        }
        else if (GetWidth() == 0.0f)
        {
            VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
            VecY = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);
        }
        else if (GetHeight() == 0.0f)
        {
            VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
            VecY = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
        }

        gOccluderCoors[0] = Pos + VecX + VecY;
        gOccluderCoors[1] = Pos - VecX + VecY;
        gOccluderCoors[2] = Pos - VecX - VecY;
        gOccluderCoors[3] = Pos + VecX - VecY;

        for (C = 0; C < 4; C++)
            gOccluderCoorsValid[C] =
                CalcScreenCoors(CVector(gOccluderCoors[C]), &gOccluderCoorsOnScreen[C], &ScaleX, &ScaleY);

        if (ProcessLineSegment(0, 1, pActive))
            return false;
        if (ProcessLineSegment(1, 2, pActive))
            return false;
        if (ProcessLineSegment(2, 3, pActive))
            return false;
        if (ProcessLineSegment(3, 0, pActive))
            return false;

        if (gMaxXInOccluder - gMinXInOccluder < RsGlobal.screenWidth * OCCLUDER_FLAT_MIN_SCREEN_WIDTH ||
            gMaxYInOccluder - gMinYInOccluder < RsGlobal.screenHeight * OCCLUDER_FLAT_MIN_SCREEN_HEIGHT)
            return false;

        CVector Normal = CrossProduct(VecX, VecY);
        Normal.Normalise();
        CVector Coors = Pos;

        pActive->FaceNormals[0] = Normal;
        pActive->FaceOffset[0] = DotProduct(Coors, Normal);

        pActive->FacesUsed = 1;
    }
    else
    {
        VecX = Full * CVector(0.0f, GetLength() * 0.5f, 0.0f);
        VecY = Full * CVector(GetWidth() * 0.5f, 0.0f, 0.0f);
        VecZ = Full * CVector(0.0f, 0.0f, GetHeight() * 0.5f);

        FaceNormal[0] = VecX;
        FaceNormal[1] = -VecX;
        FaceNormal[2] = VecY;
        FaceNormal[3] = -VecY;
        FaceNormal[4] = VecZ;
        FaceNormal[5] = -VecZ;

        for (Face = 0; Face < 6; Face++)
            bFaceFacingCamera[Face] =
                DotProduct(FaceNormal[Face], Pos + FaceNormal[Face] - TheCamera.GetPosition()) < 0.0f;

        gOccluderCoors[0] = Pos + VecX + VecY + VecZ;
        gOccluderCoors[1] = Pos - VecX + VecY + VecZ;
        gOccluderCoors[2] = Pos + VecX - VecY + VecZ;
        gOccluderCoors[3] = Pos - VecX - VecY + VecZ;
        gOccluderCoors[4] = Pos + VecX + VecY - VecZ;
        gOccluderCoors[5] = Pos - VecX + VecY - VecZ;
        gOccluderCoors[6] = Pos + VecX - VecY - VecZ;
        gOccluderCoors[7] = Pos - VecX - VecY - VecZ;

        for (C = 0; C < 8; C++)
            gOccluderCoorsValid[C] =
                CalcScreenCoors(CVector(gOccluderCoors[C]), &gOccluderCoorsOnScreen[C], &ScaleX, &ScaleY);

        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(0, 4, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(2, 6, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[4])
            if (ProcessLineSegment(0, 2, pActive))
                return false;
        if (bFaceFacingCamera[0] ^ bFaceFacingCamera[5])
            if (ProcessLineSegment(4, 6, pActive))
                return false;

        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(1, 5, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(3, 7, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[4])
            if (ProcessLineSegment(1, 3, pActive))
                return false;
        if (bFaceFacingCamera[1] ^ bFaceFacingCamera[5])
            if (ProcessLineSegment(5, 7, pActive))
                return false;

        if (bFaceFacingCamera[4] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(0, 1, pActive))
                return false;
        if (bFaceFacingCamera[4] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(2, 3, pActive))
                return false;
        if (bFaceFacingCamera[5] ^ bFaceFacingCamera[3])
            if (ProcessLineSegment(6, 7, pActive))
                return false;
        if (bFaceFacingCamera[5] ^ bFaceFacingCamera[2])
            if (ProcessLineSegment(4, 5, pActive))
                return false;

        if (gMaxXInOccluder - gMinXInOccluder < RsGlobal.screenWidth * OCCLUDER_BOX_MIN_SCREEN_WIDTH ||
            gMaxYInOccluder - gMinYInOccluder < RsGlobal.screenHeight * OCCLUDER_BOX_MIN_SCREEN_HEIGHT)
            return false;

        pActive->FacesUsed = 0;
        for (Face = 0; Face < 6; Face++)
        {
            if (bFaceFacingCamera[Face])
            {
                CVector Normal = FaceNormal[Face];
                CVector Coors = Pos + Normal;
                Normal.Normalise();

                pActive->FaceNormals[pActive->FacesUsed] = Normal;
                pActive->FaceOffset[pActive->FacesUsed] = DotProduct(Coors, Normal);

                pActive->FacesUsed++;
            }
        }
    }

    return true;
}

bool COccluder::NearCamera()
{
    return (TheCamera.GetPosition() - CVector(GetCenterX(), GetCenterY(), GetCenterZ())).Magnitude() -
               MAX(GetLength(), GetWidth()) * 0.5f <
           OCCLUDER_NEAR_CAMERA_DIST;
}

bool CActiveOccluder::IsPointBehindOccluder(CVector Pos, float Radius)
{
    for (Int32 Face = 0; Face < FacesUsed; Face++)
    {
        float DotPr = DotProduct(FaceNormals[Face], Pos) - FaceOffset[Face];
        float DotPrCam = DotProduct(FaceNormals[Face], TheCamera.GetPosition()) - FaceOffset[Face];

        if (DotPr * DotPrCam >= 0.0f || CMaths::Abs(DotPr) < Radius)
            return false;
    }
    return true;
}

// Matched (ch20, 2026-11-13) from a draft 1055 bytes off, all of them registers and the frame's size: the original
// keeps the occluder in ebp and the col model in edi and spills the model info (a frame of 0xac), where the draft had
// the occluder in edi, the col model in ebx and the model info in ebp (0xa8). Two things:
// - Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2244): the first corner's test is three arms setting
//   bVisible, where Android has one `||` and one store. In the allocator's log one store puts bVisible at 48, behind
//   the occluder's address (tv998, 50), and three at 64: registers are allocated before cross-jumping merges the three
//   `mov bl, 1` into the original's one (docs/symptoms/2026-11-13-1204-a-register-priority-*). The bytes decide three
//   (1+2 and 2+1 leave the 1055 bytes) but not where: three arms in the fifth corner's test instead, or four in the
//   second's or the third's, match too.
// - The second, third, fourth and sixth corners test bVisible in the same `||` as the three calls: the original's
//   `test bl, bl / jne` goes to the `mov bl, 1` there (71fd41, 71fe03), where Android's `if (!bVisible) { if (...) }`
//   jumps past it (2 bytes). The fourth and sixth give the same bytes either way, and libGTASA's columns decide them
//   (fm4, 2026-11-19): their vTest lines are at the depth of the corner's block (1056:12/26, 1086:14/28, the `=` and
//   the `*`), not one deeper inside an `if (!bVisible) {`, and the next line's row is CalcScreenCoors at 23 (1057) and
//   25 (1087), which is `if (bVisible || !CalcScreenCoors(` at that depth, as the second and third corners' 1034:23
//   and 1046:23 are.
bool CEntity::IsEntityOccluded()
{
#if defined(PLATFORM_PSP)
    if (!COcclusion::NumActiveOccluders)
        return false;
#endif
    COccVector OnScreenCoors;
    float ScaleX, ScaleY, Size;
    Int32 ActiveOcc;

    CVector Coors;
    GetBoundCentre(Coors);

#if !defined(PLATFORM_PSP)
    if (!COcclusion::NumActiveOccluders)
        return false;
#endif

    if (CalcScreenCoors(Coors, &OnScreenCoors, &ScaleX, &ScaleY))
    {
        Size = CMaths::Max(ScaleX, ScaleY) * GetBoundRadius() * OCCLUSION_ENTITY_RADIUS_SCALE;

        for (ActiveOcc = 0; ActiveOcc < COcclusion::NumActiveOccluders; ActiveOcc++)
        {
            if (OnScreenCoors.z - GetBoundRadius() > COcclusion::aActiveOccluders[ActiveOcc].DistToCam)
            {
                if (COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y,
                                                                                       Size) &&
                    COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(Coors, GetBoundRadius()))
                    return true;

                if (COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y,
                                                                                       0.0f))
                {
                    bool bVisible = false;
                    COccVector OnScreenCoors;

                    CVector vTest = GetMatrix() * CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin();
                    if (!CalcScreenCoors(vTest, &OnScreenCoors))
                        bVisible = true;
                    else if (!COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x,
                                                                                                 OnScreenCoors.y, 0.0f))
                        bVisible = true;
                    else if (!COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax();
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x,
                                                                                            OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x,
                                                                                            OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                  CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z);
                    if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x,
                                                                                            OnScreenCoors.y, 0.0f) ||
                        !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                        bVisible = true;

                    if (!bVisible)
                    {
                        if ((CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x -
                                     CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x >
                                 OCCLUSION_BIG_ENTITY_SIZE ||
                             CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().y -
                                     CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y >
                                 OCCLUSION_BIG_ENTITY_SIZE) &&
                            CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z -
                                    CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().z >
                                OCCLUSION_BIG_ENTITY_HEIGHT)
                        {
                            vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().x,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                            if (!CalcScreenCoors(vTest, &OnScreenCoors) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(
                                    OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                                bVisible = true;

                            vTest = GetMatrix() * CVector(CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().x,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMin().y,
                                                          CModelInfo::GetColModel(GetModelIndex()).GetBoundBoxMax().z);
                            if (bVisible || !CalcScreenCoors(vTest, &OnScreenCoors) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(
                                    OnScreenCoors.x, OnScreenCoors.y, 0.0f) ||
                                !COcclusion::aActiveOccluders[ActiveOcc].IsPointBehindOccluder(vTest, 0.0f))
                                bVisible = true;

                            if (!bVisible)
                                return true;
                        }
                        else
                        {
                            return true;
                        }
                    }
                }
            }
        }
    }

    return false;
}

bool COcclusion::IsPositionOccluded(CVector Pos, float Radius)
{
    COccVector OnScreenCoors;
    float ScaleX, ScaleY, Size;
    Int32 ActiveOcc;

    if (!NumActiveOccluders)
        return false;

    // The original copies Pos to a temporary for the call, after the NumActiveOccluders test (it passes the
    // locals of IsEntityOccluded and ProcessLineSegment directly).
    if (!CalcScreenCoors(CVector(Pos), &OnScreenCoors, &ScaleX, &ScaleY))
        return false;

    Size = MAX(ScaleX, ScaleY) * Radius;

    for (ActiveOcc = 0; ActiveOcc < NumActiveOccluders; ActiveOcc++)
    {
        if (OnScreenCoors.z - Radius > aActiveOccluders[ActiveOcc].DistToCam &&
            aActiveOccluders[ActiveOcc].IsPointWithinOcclusionArea(OnScreenCoors.x, OnScreenCoors.y, Size) &&
            aActiveOccluders[ActiveOcc].IsPointBehindOccluder(Pos, Radius))
            return true;
    }

    return false;
}

void COcclusion::ProcessBeforeRendering()
{
    Int32 ActiveOccluder, HideBehindOccluder, C;
    Int16 ListWalkThrough, PreviousListWalkThrough;

    NumActiveOccluders = 0;
#if defined(PLATFORM_PSP)
    {
        float fovScale = DEFAULT_FOV / CDraw::GetFOV();
        pspOccScaleX = (RsGlobal.screenWidth * fovScale) / CDraw::GetWideScreenScale();
        pspOccScaleY = RsGlobal.screenHeight * fovScale;
    }
#endif

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        if (ListWalkThroughFA == -1)
        {
            PreviousListWalkThroughFA = -1;
            ListWalkThroughFA = FarAwayList;
        }

        if (ListWalkThroughFA != -1)
        {
            Int32 Tries;
            // 16 far-away occluders a frame, moved to the nearby list when they're near the camera
            for (Tries = 0; Tries < OCCLUDERS_FAR_AWAY_PER_FRAME; Tries++)
            {
                if (ListWalkThroughFA == -1)
                    break;

                if (aOccluders[ListWalkThroughFA].NearCamera())
                {
                    Int16 OurIndex = ListWalkThroughFA;

                    if (PreviousListWalkThroughFA == -1)
                        FarAwayList = aOccluders[ListWalkThroughFA].NextInList;
                    else
                        aOccluders[PreviousListWalkThroughFA].NextInList = aOccluders[ListWalkThroughFA].NextInList;

                    ListWalkThroughFA = aOccluders[ListWalkThroughFA].NextInList;

                    aOccluders[OurIndex].NextInList = NearbyList;
                    NearbyList = OurIndex;
                }
                else
                {
                    PreviousListWalkThroughFA = ListWalkThroughFA;
                    ListWalkThroughFA = aOccluders[ListWalkThroughFA].NextInList;
                }
            }
        }

        // the nearby ones: processed, and moved back to the far-away list when they're no longer near
        ListWalkThrough = NearbyList;
        PreviousListWalkThrough = -1;
        while (ListWalkThrough != -1)
        {
            if (NumActiveOccluders < NUM_ACTIVE_OCCLUDERS &&
                aOccluders[ListWalkThrough].ProcessOneOccluder(&aActiveOccluders[NumActiveOccluders]))
                NumActiveOccluders++;

            if (!aOccluders[ListWalkThrough].NearCamera())
            {
                Int16 OurIndex = ListWalkThrough;

                if (PreviousListWalkThrough == -1)
                    NearbyList = aOccluders[ListWalkThrough].NextInList;
                else
                    aOccluders[PreviousListWalkThrough].NextInList = aOccluders[ListWalkThrough].NextInList;

                ListWalkThrough = aOccluders[ListWalkThrough].NextInList;

                aOccluders[OurIndex].NextInList = FarAwayList;
                FarAwayList = OurIndex;
            }
            else
            {
                PreviousListWalkThrough = ListWalkThrough;
                ListWalkThrough = aOccluders[ListWalkThrough].NextInList;
            }
        }
    }
    else
    {
        for (Int32 IntOcc = 0; IntOcc < NumInteriorOccludersOnMap; IntOcc++)
        {
            if (NumActiveOccluders < NUM_ACTIVE_OCCLUDERS &&
                aInteriorOccluders[IntOcc].ProcessOneOccluder(&aActiveOccluders[NumActiveOccluders]))
                NumActiveOccluders++;
        }
    }

    for (ActiveOccluder = 0; ActiveOccluder < NumActiveOccluders; ActiveOccluder++)
    {
        for (HideBehindOccluder = 0; HideBehindOccluder < NumActiveOccluders; HideBehindOccluder++)
        {
            if (ActiveOccluder != HideBehindOccluder &&
                aActiveOccluders[HideBehindOccluder].DistToCam < aActiveOccluders[ActiveOccluder].DistToCam)
            {
                if (OccluderHidesBehind(&aActiveOccluders[ActiveOccluder], &aActiveOccluders[HideBehindOccluder]))
                {
                    for (C = ActiveOccluder; C < NumActiveOccluders - 1; C++)
                        aActiveOccluders[C] = aActiveOccluders[C + 1];

                    NumActiveOccluders--;
                    HideBehindOccluder = NumActiveOccluders;
                    ActiveOccluder--;
                }
            }
        }
    }
}
