// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "color.h"

// The shared immediate-mode buffers' sizes. Names ours, not the original's (unconfirmed)
#if defined(GTASA_PSP_LITE)
// the PSP-1000's: half the 3D vertices (36 KB less). Every 3D user flushes on these names or draws a few dozen
// vertices; the water, clouds and effects flush twice as often and the glass's three parts are halved (glass.h)
#define TEMPBUFFERVERTSIZE 1024
#else
#define TEMPBUFFERVERTSIZE 2048
#endif
#define TEMPBUFFERINDEXSIZE 4096
// the 2D half is 1536 vertices in the exe (TempVertexBuffer c4d958-c6a158, its m_2d at c5f958), where Android's has
// TEMPBUFFERVERTSIZE; CSprite2d's buffer is full at 1532. Name ours (real name unknown)
#define TEMPBUFFER2DVERTSIZE 1536
// CSprite's buffered quads: CheckSpriteBufferLoad flushes at this many (a quad is 4 vertices and 6 indices). Real name
// unknown
#define MAX_SPRITES_IN_BUFFER 384  // real name unknown
// a sprite's quad: its corners (TempVertexBuffer's vertices per buffered sprite, and the x, y, u and v arrays) and the
// indices of its two triangles (TempBufferRenderIndexList's per buffered sprite). Real names unknown: Android has the
// literals
#define SPRITE_NUM_VERTICES 4  // real name unknown
#define SPRITE_NUM_INDICES 6  // real name unknown
// RenderOneXLUSprite_Triangle's and RenderOneXLUSprite_Rotate_Aspect's fade near the camera: at a screen z under the
// first the sprite darkens, to nothing at the second (its colour scales by 255 per unit of z past it), and under the
// second it isn't drawn. Real names unknown: Android has the literals
#define SPRITE_NEAR_FADE_START 2.3f  // real name unknown
#define SPRITE_NEAR_FADE_END 1.3f  // real name unknown
// CalcHorizonCoors: the point on the horizon is this far ahead of the camera, at sea level. Real name unknown
#define SPRITE_HORIZON_DIST 3000.0f  // real name unknown

typedef struct
{
    RwIm3DVertex m_3d[TEMPBUFFERVERTSIZE];
    RwIm2DVertex m_2d[TEMPBUFFER2DVERTSIZE];
} VertexBuffer;

extern VertexBuffer TempVertexBuffer;
extern RwImVertexIndex TempBufferRenderIndexList[TEMPBUFFERINDEXSIZE];
extern Int32 TempBufferIndicesStored;
extern Int32 TempBufferVerticesStored;

class CSprite
{
public:
    // libGTASA's DWARF declares this (Sprite.h:99); no libGTASA unit defines it
    CSprite();
    static float m_f2DNearScreenZ;
    static float m_f2DFarScreenZ;
private:
    static float m_fRecipNearClipPlane;
    static bool32 m_bFlushSpriteBufferSwitchZTest;
public:
    static void Initialise();
    static void Draw3DSprite(float x, float y, float z, float sizeX, float sizeY, float r, float g, float b, float a);
    static bool CalcScreenCoors(const RwV3d &In, RwV3d *pResult, float *pScaleX, float *pScaleY, bool ClipFarPlane,
                                bool ClipNearPlane);
    static float CalcHorizonCoors();
    static void RenderOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                   UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha, bool8 FlipU,
                                   bool8 FlipV);  // no uvPad1 and uvPad2 here: CClouds::Render pushes two arguments fewer
    static void RenderOneXLUSprite_Triangle(float ScreenX1, float ScreenY1, float ScreenX2, float ScreenY2,
                                            float ScreenX3, float ScreenY3, float ScreenZ, UInt8 R, UInt8 G, UInt8 B,
                                            Int16 Intensity16, float RecipZ, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                 UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                                 float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                    float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                    float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                   float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2,
                                                   UInt8 B2, float ToColour1X, float ToColour1Y, float RecipZ,
                                                   float Rotation, UInt8 Alpha);
    static void RenderOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY, const RwRGBA &rgbaColor,
                                     int16 Intensity16, uint8 Alpha);
    static void RenderOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                      const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                      uint8 Alpha);
    static void Set4Vertices2D(RwIm2DVertex *maVertices, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                               const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    // declared as libGTASA's DWARF and Android's header have it (Sprite.h, after this Set4Vertices2D), without a body:
    // no unit of libGTASA defines it, and this build has no code for it
    static void Set6Vertices2D(RwIm2DVertex *, const CRect &, const CRGBA &, const CRGBA &, const CRGBA &,
                               const CRGBA &);
    static void Set4Vertices2D(RwIm2DVertex *maVertices, float x1, float y1, float x2, float y2, float x3, float y3,
                               float x4, float y4, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                               const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    // the same for the float overload (libGTASA's DWARF Sprite.h:158, Android's Sprite.h:69): no unit of libGTASA defines
    // it, and this build has no code for it
    static void Set6Vertices2D(RwIm2DVertex *, float, float, float, float, float, float, float, float, const CRGBA &,
                               const CRGBA &, const CRGBA &, const CRGBA &);
    static void RenderBufferedOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                           UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                         float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                         float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                            float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                            float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                           float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2,
                                                           UInt8 G2, UInt8 B2, float ToColour1X, float ToColour1Y,
                                                           float RecipZ, float Rotation, UInt8 Alpha);
    static void RenderBufferedOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                             const RwRGBA &rgbaColor, int16 Intensity16, uint8 Alpha);
    static void RenderBufferedOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                              const RwRGBA &rgbaColor, int16 Intensity16,
                                                              float Rotation, uint8 Alpha);
    static void InitSpriteBuffer2D();
    static void InitSpriteBuffer();
    static void FlushSpriteBuffer();
#if defined(PLATFORM_PSP)
    static void PspCaptureNext(RwIm2DVertex *dst);
    static bool PspCaptured();
#endif
private:
    static void CheckSpriteBufferLoad();
};
