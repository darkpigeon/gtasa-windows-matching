#include "skidmarks.h"

#include <rwcore.h>

#include "color.h"
#include "Sprite.h"
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (855190-855230, #383)
#include "../Vehicles/handlingMgr.h"
#include "../Control/replay.h"

// LittleTest
#include "../Core/Pad.h"

CActiveSkidmark CSkidmarks::aSkidmarks[NUM_SKIDMARKS];

RwRGBA SKID_COLOR_DEFAULT = {0, 0, 0, 255};
RwRGBA SKID_COLOR_SAND = {69, 69, 61, 255};
RwRGBA SKID_COLOR_MUD = {45, 31, 4, 255};
RwRGBA SKID_COLOR_BLOOD = {32, 0, 0, 255};

// The numbers left bare in this file (#4452) are Android's literals too: the two vertices a point (Point * 2, the
// index list's C * 2 + k), the colours' 255 and 128, the day and night lighting's 0.6 and 0.4, and the 1000 ms
// back that makes a new skidmark store its next point at once

static RwTexture *gpSkidTex;
static RwImVertexIndex SkidmarkIndexList[NUM_SKIDMARK_POINTS * SKIDMARK_INDICES_PER_POINT];

void CSkidmarks::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpSkidTex = RwTextureRead("particleskid", NULL);

    CTxdStore::PopCurrentTxd();

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }

    for (int32 C = 0; C < NUM_SKIDMARK_POINTS; C++)
    {
        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 0] = C * 2;
        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 1] = C * 2 + 2;
        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 2] = C * 2 + 1;

        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 3] = C * 2 + 1;
        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 4] = C * 2 + 2;
        SkidmarkIndexList[C * SKIDMARK_INDICES_PER_POINT + 5] = C * 2 + 3;
    }
}

void CSkidmarks::Shutdown()
{
    RwTextureDestroy(gpSkidTex);
    gpSkidTex = NULL;
}

void CSkidmarks::Clear()
{
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

void CSkidmarks::Update()
{
    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        // pSkidmark is Android's (unused there). The original reads NumPoints through both names: its first test is
        // scheduled above the Status store, as only a read through aSkidmarks[C] (the store's own name) can be, and the
        // second is a separate memory compare, where a second read through the same name would share the first's load
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        switch (aSkidmarks[C].Status)
        {
        case CActiveSkidmark::ACTIVE:
            if (!aSkidmarks[C].bUpdatedThisFrame)
            {
                aSkidmarks[C].Status = CActiveSkidmark::INACTIVE;

                if (aSkidmarks[C].NumPoints < SKIDMARK_SHORT_POINTS)
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_FADE_TIME;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_SHORT_REMOVE_TIME;
                }
                else if (pSkidmark->NumPoints < SKIDMARK_MEDIUM_POINTS)
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_FADE_TIME;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_MEDIUM_REMOVE_TIME;
                }
                else
                {
                    aSkidmarks[C].FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                    aSkidmarks[C].RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                }
            }
            break;
        case CActiveSkidmark::INACTIVE:
            // A fix of PC's own (#4427, wrapA): PC tests `GetTimeInMilliseconds() > RemoveTime`, so a skid mark fading
            // when the clock wrapped at 2^32 ms (49.7 days) kept its slot (drawn at full strength, Render's test) until
            // it came back round. Now the signed differences
            if (CTimer::HasPassed(aSkidmarks[C].RemoveTime))
            {
                aSkidmarks[C].Status = CActiveSkidmark::EMPTY;
            }
            break;
        }

        aSkidmarks[C].bUpdatedThisFrame = false;
    }
}

// Matched (asm9, 2026-11-16). The cases are in the original's order (bloody, muddy, sandy, default; Android's reads
// the colours crossed), the alpha is stored back into the Int16 Brightness before packing, and the members are read
// through Android's pSkidmark.
// The point loop is libGTASA's: one `vert` (DWARF line 506) for both vertices, each set colour, position, U, V. cl 13
// leaves a float loop rolled when it reads as many members through pointers as it stores, before strength reduction
// (12 and 12 here: the five position reads per vertex, Status and NumPoints, against the twelve setter stores). With
// the condition reading the numPoints local it reads 11 and copies the loop four times; that's what the dead block
// and then the by-index U store of FAKEMATCH #2732 (asm9, c2t #4092, aud49 #4096) worked round. The switch reads Type
// through pSkidmark, as libGTASA's did: its 452:23 is `Type`'s column in `switch(pSkidmark->Type)` (clang gives a
// member read its member's column, so `aSkidmarks[C].Type` would be at 26 or 27; aud62). With that form the loop's
// NumPoints read ties the outer pointer's two best candidates, RemoveTime and NumPoints, and the pointer sits at +340
// instead of +332 (35 bytes) (unr2, 2026-11-25).
void CSkidmarks::Render()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(gpSkidTex));

    for (int32 C = 0; C < NUM_SKIDMARKS; C++)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if (pSkidmark->Status != CActiveSkidmark::EMPTY && pSkidmark->NumPoints >= 1)
        {
            // Accepted as the original's: RV, PC's own code excludes mobile's form
            // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3489).
            // libGTASA's DWARF declares skidColor as a CRGBA (451, as Android's
            // CRGBA skidColor(0, 0, 0, 255)); with that form cl calls PC's out-of-line CRGBA::CRGBA and differs (475 bytes)
            RwRGBA skidColor = {0, 0, 0, 255};

            switch (pSkidmark->Type)
            {
            case SKIDMARKTYPE_BLOODY:
                skidColor = SKID_COLOR_BLOOD;
                break;
            case SKIDMARKTYPE_MUDDY:
                skidColor = SKID_COLOR_MUD;
                break;
            case SKIDMARKTYPE_SANDY:
                skidColor = SKID_COLOR_SAND;
                break;
            case SKIDMARKTYPE_DEFAULT:
                skidColor = SKID_COLOR_DEFAULT;
                break;
            }

            float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
            dayNightLightingMult = dayNightLightingMult * 0.6f + 0.4f;

            float colMult = dayNightLightingMult;

            skidColor.red = skidColor.red * colMult;
            skidColor.green = skidColor.green * colMult;
            skidColor.blue = skidColor.blue * colMult;

            int16 OverAllI;

            if (pSkidmark->Status == CActiveSkidmark::ACTIVE ||
                CTimer::IsAhead(pSkidmark->FadeOutTime))  // PC: `now < FadeOutTime`
            {
                OverAllI = 255;
            }
            else
            {
                OverAllI = 255 * (pSkidmark->RemoveTime - CTimer::GetTimeInMilliseconds()) /
                           (pSkidmark->RemoveTime - aSkidmarks[C].FadeOutTime);
            }

            const int32 numPoints = pSkidmark->NumPoints;

            for (int32 Point = 0; Point <= numPoints; Point++)
            {
                int16 Brightness = 128;

                // The member, not numPoints: libGTASA's columns put this test's `||` at 501:20 and its `&&` at
                // 501:54, so the operand after `Point == ` is 20 characters long, `pSkidmark->NumPoints`
                if (Point == 0 || (Point == pSkidmark->NumPoints && pSkidmark->Status == CActiveSkidmark::INACTIVE))
                    Brightness = 0;

                Brightness = (Brightness * OverAllI) >> 8;

                RwIm3DVertex *vert = &TempVertexBuffer.m_3d[Point * 2];

                RwIm3DVertexSetRGBA(vert, skidColor.red, skidColor.green, skidColor.blue, Brightness);
                RwIm3DVertexSetPos(vert, pSkidmark->aPoints[Point].x + pSkidmark->SidesX[Point],
                                   pSkidmark->aPoints[Point].y + pSkidmark->SidesY[Point],
                                   pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND);
                RwIm3DVertexSetU(vert, 0.0f);
                RwIm3DVertexSetV(vert, Point * SKIDMARK_V_PER_POINT);

                // The DWARF's one `vert` moves on to the second vertex: libGTASA's rows for its setters (515,
                // 516-518, 519, 520) are laid out as the first vertex's (507, 508-510, 511, 512), which Android's
                // `&TempVertexBuffer.m_3d[Point * 2 + 1]` arguments don't fit, and 513-514 leave a row-less line for
                // this assignment. It computes the second address before the second SetPos reads aPoints, which gives
                // the original's latch steps (SidesX, vertex, aPoints).
                vert = &TempVertexBuffer.m_3d[Point * 2 + 1];
                RwIm3DVertexSetRGBA(vert, skidColor.red, skidColor.green, skidColor.blue, Brightness);
                RwIm3DVertexSetPos(vert, pSkidmark->aPoints[Point].x - pSkidmark->SidesX[Point],
                                   pSkidmark->aPoints[Point].y - pSkidmark->SidesY[Point],
                                   pSkidmark->aPoints[Point].z + SKIDMARK_HEIGHT_ABOVE_GROUND);
                RwIm3DVertexSetU(vert, 1.0f);
                RwIm3DVertexSetV(vert, Point * SKIDMARK_V_PER_POINT);
            }

            LittleTest();

            if (RwIm3DTransform(TempVertexBuffer.m_3d, pSkidmark->NumPoints * 2 + 2, NULL, rwIM3D_VERTEXUV))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, SkidmarkIndexList,
                                             pSkidmark->NumPoints * SKIDMARK_INDICES_PER_POINT);
                RwIm3DEnd();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, bool *pMuddy,
                             bool *pBloody, float Width)
{
    eSkidmarkType type = SKIDMARKTYPE_DEFAULT;

    if (*pBloody)
        type = SKIDMARKTYPE_BLOODY;
    else if (*pMuddy)
        type = SKIDMARKTYPE_MUDDY;

    RegisterOne(ID, Coors, CarFrontX, CarFrontY, type, pBloody, Width);
}

void CSkidmarks::RegisterOne(UInt32 ID, const CVector &Coors, float CarFrontX, float CarFrontY, eSkidmarkType Type,
                             bool *pBloody, float Width)
{
    int32 C;

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    // both searches are whiles with the test in their condition, not Android's fors with a break: the original's line
    // table has each loop's exit at its keyword's column and the second's C++ on a line of its own (706:5), and its
    // bound is a 16-character name, not 32 (columns 704:11 to :30 and 714:24 to :48)
    C = 0;
    while (C < NUM_SKIDMARKS && !(aSkidmarks[C].Status == CActiveSkidmark::ACTIVE && aSkidmarks[C].ID == ID))
        C++;

    if (C < NUM_SKIDMARKS)
    {
        CActiveSkidmark *pSkidmark = &aSkidmarks[C];

        if ((pSkidmark->Type == SKIDMARKTYPE_BLOODY) != *pBloody)
        {
            pSkidmark->Status = CActiveSkidmark::INACTIVE;
            pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
            pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
        }
        else
        {
            pSkidmark->bUpdatedThisFrame = true;

            if (CTimer::GetTimeInMilliseconds() - pSkidmark->LastPointStoredTime > SKIDMARK_POINT_INTERVAL)
            {
                pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();

                if (pSkidmark->NumPoints < NUM_SKIDMARK_POINTS - 1)
                {
                    pSkidmark->NumPoints++;
                    pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;

                    float SideX = pSkidmark->aPoints[pSkidmark->NumPoints].y -
                                  pSkidmark->aPoints[pSkidmark->NumPoints - 1].y;
                    float SideY = -pSkidmark->aPoints[pSkidmark->NumPoints].x +
                                  pSkidmark->aPoints[pSkidmark->NumPoints - 1].x;

                    float Length = CMaths::Sqrt(SideX * SideX + SideY * SideY);

                    // the 1.0f arm first: the original's divides are six lines below each if (636, 642), and the PC
                    // code's test ah, 41h; jp is <= (libGTASA's ble would be !(Length > 0.0f), a je here)
                    if (Length <= 0.0f)
                    {
                        SideX = 1.0f;
                    }
                    else
                    {
                        SideX /= Length;
                        SideY /= Length;
                    }

                    Length = CMaths::Sqrt(CarFrontX * CarFrontX + CarFrontY * CarFrontY);

                    if (Length <= 0.0f)
                    {
                        CarFrontX = 1.0f;
                    }
                    else
                    {
                        CarFrontX /= Length;
                        CarFrontY /= Length;
                    }

                    float Dot = CMaths::Abs(SideX * CarFrontX + SideY * CarFrontY);
                    SideX *= (1.0f + Dot);
                    SideY *= (1.0f + Dot);

                    SideX *= Width;
                    SideY *= Width;

                    pSkidmark->SidesX[pSkidmark->NumPoints] = 0.5f * SideX;
                    pSkidmark->SidesY[pSkidmark->NumPoints] = 0.5f * SideY;

                    if (pSkidmark->NumPoints == 1)
                    {
                        pSkidmark->SidesX[0] = pSkidmark->SidesX[1];
                        pSkidmark->SidesY[0] = pSkidmark->SidesY[1];
                    }

                    if (pSkidmark->NumPoints > SKIDMARK_BLOODY_POINTS)
                        *pBloody = false;
                }
                else
                {
                    pSkidmark->Status = CActiveSkidmark::INACTIVE;
                    pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds();
                    pSkidmark->FadeOutTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_FADE_TIME;
                    pSkidmark->RemoveTime = CTimer::GetTimeInMilliseconds() + SKIDMARK_LONG_REMOVE_TIME;
                    *pBloody = false;
                }
            }
            else
            {
                pSkidmark->aPoints[pSkidmark->NumPoints] = Coors;
            }
        }
    }
    else
    {
        int32 C = 0;

        while (C < NUM_SKIDMARKS && aSkidmarks[C].Status != CActiveSkidmark::EMPTY)
        {
            C++;
        }

        if (C >= NUM_SKIDMARKS)
        {
            Int32 Test, BestTest = -1;
            UInt32 BestTime = 0xFFFFFFFF;

            for (Test = 0; Test < NUM_SKIDMARKS; Test++)
            {
                if (!aSkidmarks[Test].bUpdatedThisFrame)
                {
                    if (aSkidmarks[Test].LastPointStoredTime < BestTime)
                    {
                        CVector Center =
                            (aSkidmarks[Test].aPoints[0] + aSkidmarks[Test].aPoints[aSkidmarks[Test].NumPoints]) * 0.5f;
                        float Radius = (aSkidmarks[Test].aPoints[0] - Center).Magnitude();

                        if (!TheCamera.IsSphereVisible(Center, Radius))
                        {
                            BestTime = aSkidmarks[Test].LastPointStoredTime;
                            BestTest = Test;
                        }
                    }
                }
            }

            if (BestTest >= 0)
                C = BestTest;
        }

        if (C < NUM_SKIDMARKS)
        {
            CActiveSkidmark *pSkidmark = &aSkidmarks[C];

            pSkidmark->Status = CActiveSkidmark::ACTIVE;
            pSkidmark->ID = ID;
            pSkidmark->aPoints[0] = Coors;
            pSkidmark->SidesX[0] = 0.0f;
            pSkidmark->SidesY[0] = 0.0f;
            pSkidmark->bUpdatedThisFrame = true;
            pSkidmark->NumPoints = 0;
            pSkidmark->LastPointStoredTime = CTimer::GetTimeInMilliseconds() - 1000;

            if (*pBloody)
                pSkidmark->Type = SKIDMARKTYPE_BLOODY;
            else
                pSkidmark->Type = Type;
        }
        else
        {
            *pBloody = false;
        }
    }
}
