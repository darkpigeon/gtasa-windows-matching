#include <rwcore.h>
#include "Lines.h"
#include "Sprite.h"
#include "../Maths/Maths.h"
// the original's file works out Camera.h's constants at startup (8546f0, #383)
#include "../Core/Camera.h"

// LittleTest
#include "../Core/Pad.h"

#include "../RwStuff/handy.h"

RwIm3DVertex v[2];

void CLines::RenderLineNoClipping(float StartX, float StartY, float StartZ, float EndX, float EndY, float EndZ,
                                  UInt32 Colour1, UInt32 Colour2)
{
    RwIm3DVertexSetRGBA(&v[0], Colour1 >> 24, Colour1 >> 16, Colour1 >> 8, Colour1);
    RwIm3DVertexSetRGBA(&v[1], Colour2 >> 24, Colour2 >> 16, Colour2 >> 8, Colour2);

    RwIm3DVertexSetPos(&v[0], StartX, StartY, StartZ);
    RwIm3DVertexSetPos(&v[1], EndX, EndY, EndZ);

    LittleTest();

    if (RwIm3DTransform(v, 2, NULL, 0))
    {
        RwIm3DRenderLine(0, 1);
        RwIm3DEnd();
    }
}

// The numbers left bare in this file (#4452): LIndices' line strip indices, one per vertex, and the colours' bytes taken
// out of their 0xRRGGBBAA words (shifts and & 255)
static RwImVertexIndex LIndices[21] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20};

// The start's y and z products are bracketed: the loop body is longer than one of cl's 80-instruction scheduling
// regions, and each bracketed float product is a pseudo-instruction in it, which moves where the region breaks and
// so how the last vertex's y store is scheduled against the pointer step (logging compiler, `sched region`). Brackets
// on any two of the start's coordinates (and some start/end pairs) match; one, three or six don't.
// PC differs from Android in two places that do match: Length * 0.4f rather than / 2.5f (the constant is 0.4f), and
// UInt8 interpolated colours (each is packed a byte at a time)
void CLines::RenderLineWithClipping(float StartX, float StartY, float StartZ, float EndX, float EndY, float EndZ,
                                    UInt32 Colour1, UInt32 Colour2)
{
    float Length, Interp1, Interp2;
    float SegmentStartX, SegmentStartY, SegmentStartZ;
    float SegmentEndX, SegmentEndY, SegmentEndZ;
    Int16 Segment, NumSegments;
    Int32 StartRed, StartGreen, StartBlue, StartAlpha;
    Int32 EndRed, EndGreen, EndBlue, EndAlpha;
    // Accepted as the original's: RV, PC's own code excludes mobile's form
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #3324).
    // libGTASA's DWARF declares the eight interpolated colours Int32 (lines 64/65), but mobile's
    // RwIm3DVertexSetRGBA truncates through an RwRGBA temporary (its tempRGBA blocks at 110/113). The original keeps
    // only the low byte of each ftol (`mov bh, al`, `mov bl, al`, `movzx`), and with PC's SDK macro, which shifts its
    // arguments unmasked, Int32 locals pack 32-bit values: 253 bytes off from the first ftol
    UInt8 StartRedI, StartGreenI, StartBlueI, StartAlphaI;
    UInt8 EndRedI, EndGreenI, EndBlueI, EndAlphaI;

    Length = CMaths::Sqrt((StartX - EndX) * (StartX - EndX) + (StartY - EndY) * (StartY - EndY) +
                          (StartZ - EndZ) * (StartZ - EndZ));

    NumSegments = MIN(LINES_MAX_SEGMENTS, Length / LINES_SEGMENT_LENGTH + 1.0f);

    StartRed = Colour1 >> 24;
    StartGreen = (Colour1 >> 16) & 255;
    StartBlue = (Colour1 >> 8) & 255;
    StartAlpha = Colour1 & 255;

    EndRed = Colour2 >> 24;
    EndGreen = (Colour2 >> 16) & 255;
    EndBlue = (Colour2 >> 8) & 255;
    EndAlpha = Colour2 & 255;

    for (Segment = 0; Segment < NumSegments; Segment++)
    {
        Interp1 = Segment / (float)NumSegments;
        Interp2 = (Segment + 1) / (float)NumSegments;

        SegmentStartX = StartX + (EndX - StartX) * Interp1;
        SegmentStartY = StartY + ((EndY - StartY) * Interp1);
        SegmentStartZ = StartZ + ((EndZ - StartZ) * Interp1);

        SegmentEndX = StartX + (EndX - StartX) * Interp2;
        SegmentEndY = StartY + (EndY - StartY) * Interp2;
        SegmentEndZ = StartZ + (EndZ - StartZ) * Interp2;

        StartRedI = (UInt32)(StartRed + (EndRed - StartRed) * Interp1);
        StartGreenI = (UInt32)(StartGreen + (EndGreen - StartGreen) * Interp1);
        StartBlueI = (UInt32)(StartBlue + (EndBlue - StartBlue) * Interp1);
        StartAlphaI = (UInt32)(StartAlpha + (EndAlpha - StartAlpha) * Interp1);
        EndRedI = (UInt32)(StartRed + (EndRed - StartRed) * Interp2);
        EndGreenI = (UInt32)(StartGreen + (EndGreen - StartGreen) * Interp2);
        EndBlueI = (UInt32)(StartBlue + (EndBlue - StartBlue) * Interp2);
        EndAlphaI = (UInt32)(StartAlpha + (EndAlpha - StartAlpha) * Interp2);

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[Segment * 2], StartRedI, StartGreenI, StartBlueI, StartAlphaI);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[Segment * 2], SegmentStartX, SegmentStartY, SegmentStartZ);

        RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[Segment * 2 + 1], EndRedI, EndGreenI, EndBlueI, EndAlphaI);
        RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[Segment * 2 + 1], SegmentEndX, SegmentEndY, SegmentEndZ);
    }

    LittleTest();

    if (RwIm3DTransform(TempVertexBuffer.m_3d, 2 * NumSegments, NULL, 0))
    {
        RwIm3DRenderIndexedPrimitive(rwPRIMTYPELINELIST, LIndices, 2 * NumSegments);
        RwIm3DEnd();
    }
}

RwIm2DVertex LinesVertexBuffer[2];

void CLines::ImmediateLine2D(Int32 StartX, Int32 StartY, Int32 EndX, Int32 EndY, UInt8 Red1, UInt8 Green1, UInt8 Blue1,
                             UInt8 Alpha1, UInt8 Red2, UInt8 Green2, UInt8 Blue2, UInt8 Alpha2)
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

    RwIm2DVertexSetScreenX(&LinesVertexBuffer[0], StartX);
    RwIm2DVertexSetScreenY(&LinesVertexBuffer[0], StartY);
    RwIm2DVertexSetScreenX(&LinesVertexBuffer[1], EndX);
    RwIm2DVertexSetScreenY(&LinesVertexBuffer[1], EndY);

    RwIm2DVertexSetIntRGBA(&LinesVertexBuffer[0], Red1, Green1, Blue1, Alpha1);
    RwIm2DVertexSetIntRGBA(&LinesVertexBuffer[1], Red2, Green2, Blue2, Alpha2);

    RwIm2DRenderLine_BUGFIX(LinesVertexBuffer, 2, 0, 1);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}
