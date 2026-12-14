#include "Sprite.h"
#include "Draw.h"
// Camera.h (TheCamera) ahead of sprite2d.h, both headers the file uses, where Android's Sprite.cpp has sprite2d.h
// first: an order chosen for its IL. Under the empty .pch it puts GetViewMatrix's copy (70cdd0) ahead of
// AddTrilistIndices' (70cde0), as the original has them. The original's unit had ~37,156 bytes more IL of its own
// there, and which bodies they were isn't known (docs/journal/2026-11-29-0353-spr-*)
#include "../Core/Camera.h"
#include "sprite2d.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"

// The numbers left bare in this file (#4452) are Android's literals too: the quad's corner subscripts (explained above
// RenderBufferedOneXLUSprite), u and v's 0 and 1 at the texture's edges, the 0.5f by which a corner clipped to the
// screen moves u (the part cut off over the sprite's whole width, SizeX being half of it), the near fade's 255 (a
// colour's full scale, its >> 8 the divide back), and RenderOneXLUSprite_Triangle's 3 vertices

// Android's definitions, in the order the precompiled header lays out reversed as the original has them (c4b8d0-c6a160)
bool32 CSprite::m_bFlushSpriteBufferSwitchZTest;
static int32 nSpriteBufferIndex;
VertexBuffer TempVertexBuffer;
RwImVertexIndex TempBufferRenderIndexList[TEMPBUFFERINDEXSIZE];
Int32 TempBufferIndicesStored;
Int32 TempBufferVerticesStored;
static RwIm2DVertex verts[SPRITE_NUM_VERTICES];
float CSprite::m_f2DNearScreenZ;
float CSprite::m_f2DFarScreenZ;
float CSprite::m_fRecipNearClipPlane;

#if defined(PLATFORM_PSP)
static RwIm2DVertex *pspSpriteCapture;
static bool pspSpriteCaptured;

void CSprite::PspCaptureNext(RwIm2DVertex *dst)
{
    pspSpriteCapture = dst;
    pspSpriteCaptured = false;
}

bool CSprite::PspCaptured()
{
    bool c = pspSpriteCaptured;
    pspSpriteCapture = NULL;
    pspSpriteCaptured = false;
    return c;
}

static void PspDrawOrCaptureSpriteFan()
{
    if (pspSpriteCapture)
    {
        pspSpriteCapture[0] = verts[0];
        pspSpriteCapture[1] = verts[1];
        pspSpriteCapture[2] = verts[2];
        pspSpriteCapture[3] = verts[0];
        pspSpriteCapture[4] = verts[2];
        pspSpriteCapture[5] = verts[3];
        pspSpriteCapture = NULL;
        pspSpriteCaptured = true;
        return;
    }
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
}
#endif

void CSprite::Initialise()
{
}

void CSprite::Draw3DSprite(float x, float y, float z, float sizeX, float sizeY, float r, float g, float b, float a)
{
}

bool CSprite::CalcScreenCoors(const RwV3d &In, RwV3d *pResult, float *pScaleX, float *pScaleY, bool ClipFarPlane,
                              bool ClipNearPlane)
{
    RwReal nearClip, farClip;

    nearClip = CDraw::GetNearClipZ();
    farClip = CDraw::GetFarClipZ();

    *pResult = TheCamera.GetViewMatrix() * *(CVector *)&In;

    if ((!(pResult->z > nearClip + 1.0f) && ClipNearPlane) || (!(pResult->z < farClip) && ClipFarPlane))
        return false;

    RwReal recipZ = 1.0f / pResult->z;

    pResult->x = pResult->x * (recipZ * RsGlobal.screenWidth);
    pResult->y = pResult->y * (recipZ * RsGlobal.screenHeight);

    // PC writes both scales unconditionally, and has no aspect correction
    *pScaleX = recipZ * RsGlobal.screenWidth;
    *pScaleY = recipZ * RsGlobal.screenHeight;

    *pScaleX *= DEFAULT_FOV / CDraw::GetFOV();
    // a pixel across is as wide as one down with the Hor+ view (#5554): PC's stretched 4:3
    *pScaleX /= CDraw::GetWideScreenScale();
    *pScaleY *= DEFAULT_FOV / CDraw::GetFOV();

    return true;
}

inline void CSprite::CheckSpriteBufferLoad()
{
    // a sprite is a quad (4 vertices, 6 indices): PC flushes at 384 of them
    if (nSpriteBufferIndex >= MAX_SPRITES_IN_BUFFER)
        FlushSpriteBuffer();
}

void CSprite::FlushSpriteBuffer()
{
    if (nSpriteBufferIndex > 0)
    {
        if (m_bFlushSpriteBufferSwitchZTest)
        {
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
            RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d,
                                                nSpriteBufferIndex * SPRITE_NUM_VERTICES, TempBufferRenderIndexList,
                                                nSpriteBufferIndex * SPRITE_NUM_INDICES);
            RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        }
        else
        {
            RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d,
                                                nSpriteBufferIndex * SPRITE_NUM_VERTICES, TempBufferRenderIndexList,
                                                nSpriteBufferIndex * SPRITE_NUM_INDICES);
        }

        nSpriteBufferIndex = 0;
    }
}

void CSprite::InitSpriteBuffer()
{
    m_f2DNearScreenZ = RwIm2DGetNearScreenZ();
    m_f2DFarScreenZ = RwIm2DGetFarScreenZ();
}

void CSprite::InitSpriteBuffer2D()
{
    m_fRecipNearClipPlane = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    InitSpriteBuffer();
}

// The sprite functions' bare subscripts are a quad's corners: x, y, u, v and the vertices [0] to [3] go round the sprite
// from its top left (0) down the left side (1), along the bottom (2) and up the right (3), u and v 0 or 1 at the
// texture's edges; a buffered sprite takes 6 indices for its two triangles (0 1 2 and 3 0 2, AddTrilistIndices), and
// the rotated ones take the same corners turned
void CSprite::RenderBufferedOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                         UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha)
{
    CSprite::m_bFlushSpriteBufferSwitchZTest = false;

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    u[0] = 0.0f;
    v[0] = 0.0f;
    u[1] = 0.0f;
    v[1] = 1.0f;
    u[2] = 1.0f;
    v[2] = 1.0f;
    u[3] = 1.0f;
    v[3] = 0.0f;

    for (int32 count = 0; count < SPRITE_NUM_VERTICES; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > RsGlobal.screenWidth)
        {
            const float offset = x[count] - RsGlobal.screenWidth;
            u[count] = 1.0f - (offset * 0.5f) / SizeX;
            x[count] = RsGlobal.screenWidth;
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > RsGlobal.screenHeight)
        {
            const float offset = y[count] - RsGlobal.screenHeight;
            v[count] = 1.0f - (offset * 0.5f) / SizeY;
            y[count] = RsGlobal.screenHeight;
        }
    }

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             m_f2DNearScreenZ;

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < SPRITE_NUM_VERTICES; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY, UInt8 R,
                                 UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ, UInt8 Alpha, bool8 FlipU,
                                 bool8 FlipV)
{
    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    // Widescreen (#5554): the HUD draws its weapon icon and the scopes with it, so it goes through CSprite2d's 2D
    // transform as CSprite2d's own vertices do (1 and 0, nothing, outside Render2dStuff's HUD)
    ScreenX = CSprite2d::ScreenX(ScreenX);
    SizeX *= CSprite2d::ms_fScreenXScale;

    x[0] = ScreenX - SizeX;
    x[1] = ScreenX - SizeX;
    x[2] = ScreenX + SizeX;
    x[3] = ScreenX + SizeX;

    y[0] = ScreenY - SizeY;
    y[1] = ScreenY + SizeY;
    y[2] = ScreenY + SizeY;
    y[3] = ScreenY - SizeY;

    if (!FlipU)
    {
        u[0] = 0.0f;
        u[1] = 0.0f;
        u[2] = 1.0f;
        u[3] = 1.0f;
    }
    else
    {
        u[0] = 1.0f;
        u[1] = 1.0f;
        u[2] = 0.0f;
        u[3] = 0.0f;
    }

    if (!FlipV)
    {
        v[0] = 0.0f;
        v[1] = 1.0f;
        v[2] = 1.0f;
        v[3] = 0.0f;
    }
    else
    {
        v[0] = 1.0f;
        v[1] = 0.0f;
        v[2] = 0.0f;
        v[3] = 1.0f;
    }

    for (int32 count = 0; count < SPRITE_NUM_VERTICES; count++)
    {
        if (x[count] < 0.0f)
        {
            u[count] = x[count] / SizeX * -0.5f;
            x[count] = 0.0f;
        }

        if (x[count] > RsGlobal.screenWidth)
        {
            const float offset = x[count] - RsGlobal.screenWidth;
            u[count] = 1.0f - (offset * 0.5f) / SizeX;
            x[count] = RsGlobal.screenWidth;
        }

        if (y[count] < 0.0f)
        {
            v[count] = y[count] / SizeY * -0.5f;
            y[count] = 0.0f;
        }

        if (y[count] > RsGlobal.screenHeight)
        {
            const float offset = y[count] - RsGlobal.screenHeight;
            v[count] = 1.0f - (offset * 0.5f) / SizeY;
            y[count] = RsGlobal.screenHeight;
        }
    }

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (RwIm2DGetFarScreenZ() - RwIm2DGetNearScreenZ()) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             RwIm2DGetNearScreenZ();

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

#if defined(PLATFORM_PSP)
    PspDrawOrCaptureSpriteFan();
#else
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
#endif
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                       float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                       float RecipZ, float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             m_f2DNearScreenZ;

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < SPRITE_NUM_VERTICES; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Triangle(float ScreenX1, float ScreenY1, float ScreenX2, float ScreenY2,
                                          float ScreenX3, float ScreenY3, float ScreenZ, UInt8 R, UInt8 G, UInt8 B,
                                          Int16 Intensity16, float RecipZ, UInt8 Alpha)
{
    Int32 Multiplier;

    if (ScreenZ < SPRITE_NEAR_FADE_START)
    {
        if (ScreenZ < SPRITE_NEAR_FADE_END)
            return;

        Multiplier = (ScreenZ - SPRITE_NEAR_FADE_END) * 255.0f;
        R = (Multiplier * R) >> 8;
        G = (Multiplier * G) >> 8;
        B = (Multiplier * B) >> 8;
        Intensity16 = (Multiplier * Intensity16) >> 8;
    }

    RwIm2DVertexSetScreenX(&verts[0], ScreenX1);
    RwIm2DVertexSetScreenX(&verts[1], ScreenX2);
    RwIm2DVertexSetScreenX(&verts[2], ScreenX3);

    RwIm2DVertexSetScreenY(&verts[0], ScreenY1);
    RwIm2DVertexSetScreenY(&verts[1], ScreenY2);
    RwIm2DVertexSetScreenY(&verts[2], ScreenY3);

    const float ZBufferVal = (RwIm2DGetFarScreenZ() - RwIm2DGetNearScreenZ()) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             RwIm2DGetNearScreenZ();

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRILIST, verts, 3);
}

void CSprite::RenderOneXLUSprite_Rotate_Aspect(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                               UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                               float Rotation, UInt8 Alpha)
{
    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];
    float CosRot, SinRot;
    Int32 Multiplier;

    if (ScreenZ < SPRITE_NEAR_FADE_START)
    {
        if (ScreenZ < SPRITE_NEAR_FADE_END)
            return;

        Multiplier = (ScreenZ - SPRITE_NEAR_FADE_END) * 255.0f;
        R = R * Multiplier >> 8;
        G = G * Multiplier >> 8;
        B = B * Multiplier >> 8;
        Intensity16 = Intensity16 * Multiplier >> 8;
    }

    SinRot = CMaths::Sin(Rotation);
    CosRot = CMaths::Cos(Rotation);

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (RwIm2DGetFarScreenZ() - RwIm2DGetNearScreenZ()) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             RwIm2DGetNearScreenZ();

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

#if defined(PLATFORM_PSP)
    PspDrawOrCaptureSpriteFan();
#else
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
#endif
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                          float SizeY, UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16,
                                                          float RecipZ, float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = ScreenX - CosRot * SizeX - SinRot * SizeY;
    x[1] = ScreenX - CosRot * SizeX + SinRot * SizeY;
    x[2] = ScreenX + CosRot * SizeX + SinRot * SizeY;
    x[3] = ScreenX + CosRot * SizeX - SinRot * SizeY;

    y[0] = ScreenY - CosRot * SizeY + SinRot * SizeX;
    y[1] = ScreenY + CosRot * SizeY + SinRot * SizeX;
    y[2] = ScreenY + CosRot * SizeY - SinRot * SizeX;
    y[3] = ScreenY - CosRot * SizeY - SinRot * SizeX;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             m_f2DNearScreenZ;

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    for (int32 i = 0; i < SPRITE_NUM_VERTICES; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
        RwIm2DVertexSetIntRGBA(pv, col.red, col.green, col.blue, col.alpha);
    }

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Rotate_Dimension(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                  UInt8 R, UInt8 G, UInt8 B, Int16 Intensity16, float RecipZ,
                                                  float Rotation, UInt8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = ScreenX - CosRot * SizeX - SinRot * SizeY;
    x[1] = ScreenX - CosRot * SizeX + SinRot * SizeY;
    x[2] = ScreenX + CosRot * SizeX + SinRot * SizeY;
    x[3] = ScreenX + CosRot * SizeX - SinRot * SizeY;

    y[0] = ScreenY - CosRot * SizeY + SinRot * SizeX;
    y[1] = ScreenY + CosRot * SizeY + SinRot * SizeX;
    y[2] = ScreenY + CosRot * SizeY - SinRot * SizeX;
    y[3] = ScreenY - CosRot * SizeY - SinRot * SizeX;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (RwIm2DGetFarScreenZ() - RwIm2DGetNearScreenZ()) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             RwIm2DGetNearScreenZ();

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.red = R * Intensity16 >> 8;
    col.green = G * Intensity16 >> 8;
    col.blue = B * Intensity16 >> 8;
    col.alpha = Alpha;

    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

#if defined(PLATFORM_PSP)
    PspDrawOrCaptureSpriteFan();
#else
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
#endif
}

void CSprite::RenderBufferedOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX,
                                                         float SizeY, UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2,
                                                         UInt8 B2, float ToColour1X, float ToColour1Y, float RecipZ,
                                                         float Rotation, UInt8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = false;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertex *verts = &TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES];

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (m_f2DFarScreenZ - m_f2DNearScreenZ) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             m_f2DNearScreenZ;

    for (int32 i = 0; i < SPRITE_NUM_VERTICES; i++)
    {
        RwIm2DVertex *pv = &verts[i];

        RwIm2DVertexSetScreenZ(pv, ZBufferVal);
        RwIm2DVertexSetRecipCameraZ(pv, RecipZ);
    }

    RwRGBA col;
    col.alpha = Alpha;

    float Colour1 = ((-CosRot - SinRot) * ToColour1X + (SinRot - CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(1.0f, CMaths::Max(Colour1, 0.0f));
    float Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot - CosRot) * ToColour1X + (SinRot + CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(1.0f, CMaths::Max(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot + CosRot) * ToColour1X + (CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(1.0f, CMaths::Max(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((CosRot - SinRot) * ToColour1X + (-CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = CMaths::Min(1.0f, CMaths::Max(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = (Int32)(Colour1 * R1 + Colour2 * R2);
    col.green = (Int32)(Colour1 * G1 + Colour2 * G2);
    col.blue = (Int32)(Colour1 * B1 + Colour2 * B2);
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite_Rotate_2Colours(float ScreenX, float ScreenY, float ScreenZ, float SizeX, float SizeY,
                                                 UInt8 R1, UInt8 G1, UInt8 B1, UInt8 R2, UInt8 G2, UInt8 B2,
                                                 float ToColour1X, float ToColour1Y, float RecipZ, float Rotation,
                                                 UInt8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    RwReal x[SPRITE_NUM_VERTICES], y[SPRITE_NUM_VERTICES], u[SPRITE_NUM_VERTICES], v[SPRITE_NUM_VERTICES];

    x[0] = (-CosRot - SinRot) * SizeX + ScreenX;
    x[1] = (SinRot - CosRot) * SizeX + ScreenX;
    x[2] = (SinRot + CosRot) * SizeX + ScreenX;
    x[3] = (CosRot - SinRot) * SizeX + ScreenX;

    y[0] = (SinRot - CosRot) * SizeY + ScreenY;
    y[1] = (SinRot + CosRot) * SizeY + ScreenY;
    y[2] = (CosRot - SinRot) * SizeY + ScreenY;
    y[3] = (-CosRot - SinRot) * SizeY + ScreenY;

    u[0] = 0.0f;
    u[1] = 0.0f;
    u[2] = 1.0f;
    u[3] = 1.0f;
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 1.0f;
    v[3] = 0.0f;

    if (x[0] < 0.0f && x[1] < 0.0f && x[2] < 0.0f && x[3] < 0.0f)
        return;
    if (y[0] < 0.0f && y[1] < 0.0f && y[2] < 0.0f && y[3] < 0.0f)
        return;
    if (x[0] > RsGlobal.screenWidth && x[1] > RsGlobal.screenWidth && x[2] > RsGlobal.screenWidth &&
        x[3] > RsGlobal.screenWidth)
        return;
    if (y[0] > RsGlobal.screenHeight && y[1] > RsGlobal.screenHeight && y[2] > RsGlobal.screenHeight &&
        y[3] > RsGlobal.screenHeight)
        return;

    RwIm2DVertexSetScreenX(&verts[0], x[0]);
    RwIm2DVertexSetScreenX(&verts[1], x[1]);
    RwIm2DVertexSetScreenX(&verts[2], x[2]);
    RwIm2DVertexSetScreenX(&verts[3], x[3]);

    RwIm2DVertexSetScreenY(&verts[0], y[0]);
    RwIm2DVertexSetScreenY(&verts[1], y[1]);
    RwIm2DVertexSetScreenY(&verts[2], y[2]);
    RwIm2DVertexSetScreenY(&verts[3], y[3]);

    const float ZBufferVal = (RwIm2DGetFarScreenZ() - RwIm2DGetNearScreenZ()) * (ScreenZ - CDraw::GetNearClipZ()) *
                                 CDraw::GetFarClipZ() / ((CDraw::GetFarClipZ() - CDraw::GetNearClipZ()) * ScreenZ) +
                             RwIm2DGetNearScreenZ();

    RwIm2DVertexSetScreenZ(&verts[0], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[0], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[1], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[1], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[2], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[2], RecipZ);
    RwIm2DVertexSetScreenZ(&verts[3], ZBufferVal);
    RwIm2DVertexSetRecipCameraZ(&verts[3], RecipZ);

    RwRGBA col;
    col.alpha = Alpha;

    float Colour1 = ((-CosRot - SinRot) * ToColour1X + (SinRot - CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(1.0f, MAX(Colour1, 0.0f));
    float Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[0], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot - CosRot) * ToColour1X + (SinRot + CosRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(1.0f, MAX(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[1], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((SinRot + CosRot) * ToColour1X + (CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(1.0f, MAX(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[2], col.red, col.green, col.blue, col.alpha);

    Colour1 = ((CosRot - SinRot) * ToColour1X + (-CosRot - SinRot) * ToColour1Y) * 0.5f + 0.5f;
    Colour1 = MIN(1.0f, MAX(Colour1, 0.0f));
    Colour2 = 1.0f - Colour1;
    col.red = Colour1 * R1 + Colour2 * R2;
    col.green = Colour1 * G1 + Colour2 * G2;
    col.blue = Colour1 * B1 + Colour2 * B2;
    RwIm2DVertexSetIntRGBA(&verts[3], col.red, col.green, col.blue, col.alpha);

    RwIm2DVertexSetU(&verts[0], u[0], RecipZ);
    RwIm2DVertexSetV(&verts[0], v[0], RecipZ);
    RwIm2DVertexSetU(&verts[1], u[1], RecipZ);
    RwIm2DVertexSetV(&verts[1], v[1], RecipZ);
    RwIm2DVertexSetU(&verts[2], u[2], RecipZ);
    RwIm2DVertexSetV(&verts[2], v[2], RecipZ);
    RwIm2DVertexSetU(&verts[3], u[3], RecipZ);
    RwIm2DVertexSetV(&verts[3], v[3], RecipZ);

#if defined(PLATFORM_PSP)
    PspDrawOrCaptureSpriteFan();
#else
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
#endif
}

void CSprite::RenderBufferedOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                           const RwRGBA &rgbaColor, int16 Intensity16, uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = true;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(&TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES],
                   CRect(ScreenX - SizeX, ScreenY - SizeY, ScreenX + SizeX, ScreenY + SizeY), color, color, color,
                   color);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite2D(float ScreenX, float ScreenY, float SizeX, float SizeY, const RwRGBA &rgbaColor,
                                   int16 Intensity16, uint8 Alpha)
{
    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(verts, CRect(ScreenX - SizeX, ScreenY - SizeY, ScreenX + SizeX, ScreenY + SizeY), color, color,
                   color, color);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

void CSprite::RenderBufferedOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                            const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                            uint8 Alpha)
{
    m_bFlushSpriteBufferSwitchZTest = true;

    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x1 = ScreenX + CosRot * SizeX - SinRot * SizeY;
    float y1 = ScreenY - CosRot * SizeY - SinRot * SizeX;

    float x2 = ScreenX + CosRot * SizeX + SinRot * SizeY;
    float y2 = ScreenY + CosRot * SizeY - SinRot * SizeX;

    float x3 = ScreenX - CosRot * SizeX - SinRot * SizeY;
    float y3 = ScreenY - CosRot * SizeY + SinRot * SizeX;

    float x4 = ScreenX - CosRot * SizeX + SinRot * SizeY;
    float y4 = ScreenY + CosRot * SizeY + SinRot * SizeX;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(&TempVertexBuffer.m_2d[nSpriteBufferIndex * SPRITE_NUM_VERTICES], x1, y1, x2, y2, x3, y3, x4, y4,
                   color, color, color, color);

    CSprite2d::AddTrilistIndices(&TempBufferRenderIndexList[nSpriteBufferIndex * SPRITE_NUM_INDICES],
                                 nSpriteBufferIndex * SPRITE_NUM_VERTICES);

    nSpriteBufferIndex++;

    CheckSpriteBufferLoad();
}

void CSprite::RenderOneXLUSprite2D_Rotate_Dimension(float ScreenX, float ScreenY, float SizeX, float SizeY,
                                                    const RwRGBA &rgbaColor, int16 Intensity16, float Rotation,
                                                    uint8 Alpha)
{
    const float SinRot = CMaths::Sin(Rotation);
    const float CosRot = CMaths::Cos(Rotation);

    float x1 = ScreenX + CosRot * SizeX - SinRot * SizeY;
    float y1 = ScreenY - CosRot * SizeY - SinRot * SizeX;

    float x2 = ScreenX + CosRot * SizeX + SinRot * SizeY;
    float y2 = ScreenY + CosRot * SizeY - SinRot * SizeX;

    float x3 = ScreenX - CosRot * SizeX - SinRot * SizeY;
    float y3 = ScreenY - CosRot * SizeY + SinRot * SizeX;

    float x4 = ScreenX - CosRot * SizeX + SinRot * SizeY;
    float y4 = ScreenY + CosRot * SizeY + SinRot * SizeX;

    CRGBA color;
    color.red = rgbaColor.red * Intensity16 >> 8;
    color.green = rgbaColor.green * Intensity16 >> 8;
    color.blue = rgbaColor.blue * Intensity16 >> 8;
    color.alpha = Alpha;

    Set4Vertices2D(verts, x1, y1, x2, y2, x3, y3, x4, y4, color, color, color, color);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, verts, SPRITE_NUM_VERTICES);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
}

// Accepted as the original's: class U, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2826). pv is set again for
// each vertex where Android steps it with `pv++;`, and libGTASA can't tell them apart: clang folds the step into the
// store offsets, so the step lines have no rows, and an r15c splice of this text into Android's Sprite.cpp gives
// libGTASA's code, location lists and scopes, as Android's does (fmrn). Under cl, `pv++` (and ++pv, pv += 1,
// pv = &pv[1]) gives an `add eax, 1Ch` between the vertices that the original lacks, and `&maVertices[n]` with one pv
// leaves the stores in another order; with the pointer set again, cl's scheduler keeps each vertex's stores ahead of
// the next vertex's, as the original does.
void CSprite::Set4Vertices2D(RwIm2DVertex *maVertices, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                             const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    const float fScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    RwIm2DVertex *pv = maVertices;

    RwIm2DVertexSetScreenX(pv, Rectangle.left);
    RwIm2DVertexSetScreenY(pv, Rectangle.bottom);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    RwIm2DVertexSetScreenX(pv, Rectangle.right);
    RwIm2DVertexSetScreenY(pv, Rectangle.bottom);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    RwIm2DVertexSetScreenX(pv, Rectangle.right);
    RwIm2DVertexSetScreenY(pv, Rectangle.top);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    RwIm2DVertexSetScreenX(pv, Rectangle.left);
    RwIm2DVertexSetScreenY(pv, Rectangle.top);
    RwIm2DVertexSetScreenZ(pv, fScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

// Accepted as the original's: class U, as above (was FAKEMATCH #2826): pv is set again for each vertex where Android
// has pv++, and the same splice test can't tell them apart.
void CSprite::Set4Vertices2D(RwIm2DVertex *maVertices, float x1, float y1, float x2, float y2, float x3, float y3,
                             float x4, float y4, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                             const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    const float fNearScreenZ = m_f2DNearScreenZ;
    const float fRecipCameraZ = m_fRecipNearClipPlane;

    RwIm2DVertex *pv = maVertices;

    RwIm2DVertexSetScreenX(pv, x3);
    RwIm2DVertexSetScreenY(pv, y3);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue, BottomLeftrgba.alpha);
    pv = &maVertices[1];

    RwIm2DVertexSetScreenX(pv, x4);
    RwIm2DVertexSetScreenY(pv, y4);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue, BottomRightrgba.alpha);
    pv = &maVertices[2];

    RwIm2DVertexSetScreenX(pv, x2);
    RwIm2DVertexSetScreenY(pv, y2);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);
    pv = &maVertices[3];

    RwIm2DVertexSetScreenX(pv, x1);
    RwIm2DVertexSetScreenY(pv, y1);
    RwIm2DVertexSetScreenZ(pv, fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(pv, fRecipCameraZ);
    RwIm2DVertexSetU(pv, 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(pv, 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(pv, TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

// Defined last, a definition order chosen for its IL, where libGTASA's DWARF has it at Sprite.cpp:208, right after
// CalcScreenCoors: it then comes out after the Set4Vertices2D pair (70e3e0) under the empty .pch, as the original's
// held copy of it does. The original's unit held it on IL of its own that isn't known
float CSprite::CalcHorizonCoors()
{
    CVector In, Result;
    float recipZ;

    In.x = TheCamera.GetPosition().x;
    In.y = TheCamera.GetPosition().y;

    In.x += TheCamera.CamFrontXNorm * SPRITE_HORIZON_DIST;
    In.y += TheCamera.CamFrontYNorm * SPRITE_HORIZON_DIST;
    In.z = 0.0f;

    Result = TheCamera.GetViewMatrix() * In;

    recipZ = 1.0f / Result.z;
    Result.y *= recipZ * RsGlobal.screenHeight;

    return Result.y;
}
