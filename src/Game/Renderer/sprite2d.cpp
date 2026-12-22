#include "sprite2d.h"

#include <rwcore.h>
#include <stdio.h>
#include <string.h>

#include "font.h"
#include "Sprite.h"
#include "../Maths/Maths.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
// the original's file works out Camera.h's constants at startup (855340, #383)
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452) are the immediate-mode quads' and triangles' geometry: 4 vertices (6
// indices) a quad, the corners as subscripts, 0.0009765625f and 1.0009765625f texture coordinates (1/1024 past the
// edges, Android's too), full alpha, and the bar chart's text buffers.

RwIm2DVertex CSprite2d::maVertices[8];
float CSprite2d::RecipNearClip;
float CSprite2d::NearScreenZ;
int32 CSprite2d::nextBufferVertex;
int32 CSprite2d::nextBufferIndex;

CSprite2d::CSprite2d()
{
    mpTexture = NULL;
}

CSprite2d::~CSprite2d()
{
    Delete();
}

float CSprite2d::ms_fScreenXScale = 1.0f;
float CSprite2d::ms_fScreenXOffset = 0.0f;
#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
float CSprite2d::ms_fScreenXShift = 0.0f;

void CSprite2d::AnchorHud(int side)
{
    // the side's spare width: the offset over the scale is (s - 1) / 2 of the stretched screen
    if (side && pspTune.hudEdges && ms_fScreenXScale != 1.0f)
        ms_fScreenXShift = side * ms_fScreenXOffset / ms_fScreenXScale;
    else
        ms_fScreenXShift = 0.0f;
}
#endif

void CSprite2d::BeginCentred43()
{
    const float scale = CDraw::GetWideScreenScale();
    if (scale > 1.0f)
    {
        ms_fScreenXScale = 1.0f / scale;
        ms_fScreenXOffset = RsGlobal.screenWidth * (1.0f - 1.0f / scale) * 0.5f;
    }
}

void CSprite2d::EndCentred43()
{
    ms_fScreenXScale = 1.0f;
    ms_fScreenXOffset = 0.0f;
#if defined(PLATFORM_PSP)
    ms_fScreenXShift = 0.0f;
#endif
}

void CSprite2d::Delete()
{
    if (mpTexture)
    {
        RwTextureDestroy(mpTexture);
        mpTexture = NULL;
    }
}

void CSprite2d::SetRecipNearClip()
{
}

void CSprite2d::SetTexture(char *pFilename)
{
    Delete();

    if (pFilename)
    {
        mpTexture = RwTextureRead(pFilename, NULL);
    }
}

void CSprite2d::SetTexture(char *pFilename, char *pMaskFilename)
{
    if (pFilename && pMaskFilename)
        mpTexture = RwTextureRead(pFilename, pMaskFilename);
}

RwTexture *CSprite2d::SetAddressingUV(RwTextureAddressMode addressU, RwTextureAddressMode addressV)
{
    if (mpTexture)
    {
        RwTexture *tex1 = RwTextureSetAddressingU(mpTexture, addressU);
        RwTexture *tex2 = RwTextureSetAddressingV(mpTexture, addressV);

        return tex1;
    }

    return NULL;
}

RwTexture *CSprite2d::SetAddressing(RwTextureAddressMode address)
{
    if (mpTexture)
    {
        RwTextureSetAddressing(mpTexture, address);

        return mpTexture;
    }

    return NULL;
}

void CSprite2d::InitPerFrame()
{
    nextBufferVertex = 0;
    nextBufferIndex = 0;

    RecipNearClip = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    NearScreenZ = RwIm2DGetNearScreenZ();
}

void CSprite2d::AddToBuffer(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2,
                            float tu3, float tv3, float tu4, float tv4)
{
    SetVertices(&TempVertexBuffer.m_2d[nextBufferVertex], Rectangle, rgba, rgba, rgba, rgba, tu1, tv1, tu2, tv2, tu3,
                tv3, tu4, tv4);
    AddTrilistIndices(&TempBufferRenderIndexList[nextBufferIndex], nextBufferVertex);

    nextBufferIndex += 6;
    nextBufferVertex += 4;

    if (IsVertexBufferFull())
        RenderVertexBuffer();
}

bool CSprite2d::IsVertexBufferEmpty()
{
    return nextBufferVertex == 0;
}

// full when it hasn't room for one more quad (4 vertices, 6 indices)
bool CSprite2d::IsVertexBufferFull()
{
    return nextBufferVertex > TEMPBUFFER2DVERTSIZE - 4 || nextBufferIndex > TEMPBUFFERINDEXSIZE - 6;
}

void CSprite2d::RenderVertexBuffer()
{
    if (nextBufferVertex > 0)
    {
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
        RwIm2DRenderIndexedPrimitive_BUGFIX(rwPRIMTYPETRILIST, TempVertexBuffer.m_2d, nextBufferVertex,
                                            TempBufferRenderIndexList, nextBufferIndex);
        nextBufferVertex = 0;
        nextBufferIndex = 0;
    }
}

void CSprite2d::Draw(float x, float y, float Width, float Height, const CRGBA &rgba)
{
    SetVertices(CRect(x, y, x + Width, y + Height), rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &rgba)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

void CSprite2d::DrawWithBilinearOffset(const CRect &Rectangle, const CRGBA &rgba)
{
    RwRaster *pRaster = RwTextureGetRaster(mpTexture);

    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    OffsetTexCoordForBilinearFiltering(RwRasterGetWidth(pRaster), RwRasterGetHeight(pRaster));
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2, float tu3,
                     float tv3, float tu4, float tv4)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba, tu1, tv1, tu2, tv2, tu3, tv3, tu4, tv4);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

void CSprite2d::Draw(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    SetVertices(Rectangle, TopLeftrgba, TopRightrgba, BottomLeftrgba, BottomRightrgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

void CSprite2d::Draw(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA &rgba)
{
    SetVertices(x1, y1, x2, y2, x3, y3, x4, y4, rgba, rgba, rgba, rgba);
    SetRenderState();
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
}

void CSprite2d::Draw2DPolygon(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                              const CRGBA &rgba)
{
    SetVertices(x1, y1, x2, y2, x3, y3, x4, y4, rgba, rgba, rgba, rgba);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    if (rgba.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

// The bar's end and x + w are written out at each use, not kept in locals: cl keeps the common subexpressions in their own
// slots and copies the bar's end into CMaths::Min's argument each time, as the original does
#define BAR_END (x + (value * 0.01f) * w)
#define BORDER_HEIGHT (2.0f * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)))
#define BORDER_WIDTH (2.0f * HUD_MULT_X)

void CSprite2d::DrawBarChart(float x, float y, uint16 w, uint8 h, float value, int8 increase, bool legend,
                             bool border, CRGBA c, CRGBA c2)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);

    if (value < 0.0f)
        value = 0.0f;

    DrawRect(CRect(x, y, CMaths::Min(BAR_END, x + w), y + h), c);
    DrawRect(CRect(CMaths::Min(BAR_END, x + w), y, x + w, y + h),
             CRGBA(c.red * 0.5f, c.green * 0.5f, c.blue * 0.5f, c.alpha));

    if (increase)
        DrawRect(CRect(CMaths::Max(CMaths::Min(BAR_END, x + w) - increase, x - 1.0f), y, CMaths::Min(BAR_END, x + w),
                       y + h),
                 CRGBA(c2.red, c2.green, c2.blue, c.alpha));

    if (border)
    {
        // ME (#3296): libGTASA's fBorderWidth is mobile's screen-scaled border, one width for all four edges
        // (max(height / 448, 1), Android's text); PC's are 2 * height / 448 and 2 * width / 640 (rvn2, 2026-11-21)
        DrawRect(CRect(x, y, x + w, y + BORDER_HEIGHT), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x, y + h, x + w, y + h - BORDER_HEIGHT), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x, y, x + BORDER_WIDTH, y + h), CRGBA(0, 0, 0, c.alpha));
        DrawRect(CRect(x + w, y, x + w - BORDER_WIDTH, y + h), CRGBA(0, 0, 0, c.alpha));
    }

    if (legend)
    {
        char bufGxt[10];
        char ttext[10];

        sprintf(ttext, "%d%%", (int)value);
        AsciiToGxtChar(ttext, bufGxt);

        CFont::SetWrapx(x);
        CFont::SetRightJustifyWrap(x + w);
        CFont::SetColor(CRGBA(0, 0, 0, c.alpha));
        CFont::SetEdge(0);
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        CFont::SetScale(h * BAR_LEGEND_SCALE_X, h * BAR_LEGEND_SCALE_Y);

        uint16 text_pos = BAR_END;
        if (text_pos < x + BAR_LEGEND_MIN_WIDTH)
        {
            CFont::SetOrientation(FO_LEFT);
            text_pos += BAR_LEGEND_OFFSET_X;
        }
        else
        {
            CFont::SetOrientation(FO_RIGHT);
        }

        CFont::PrintString(text_pos, y + BAR_LEGEND_OFFSET_Y, bufGxt);
    }
}

void CSprite2d::SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    float fScreenZ = NearScreenZ;
    float fRecipCameraZ = RecipNearClip;

    RwIm2DVertexSetScreenX(&maVertices[0], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[0], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[0], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[1], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[1], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[2], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[2], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[3], 0.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[3], 1.0009765625f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::SetVertices(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                            const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
                            const CRGBA &BottomRightrgba)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&maVertices[0], ScreenX(x3));
    RwIm2DVertexSetScreenY(&maVertices[0], y3);
    RwIm2DVertexSetScreenZ(&maVertices[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], 0.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], 0.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], ScreenX(x4));
    RwIm2DVertexSetScreenY(&maVertices[1], y4);
    RwIm2DVertexSetScreenZ(&maVertices[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[1], 1.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[1], 0.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], ScreenX(x2));
    RwIm2DVertexSetScreenY(&maVertices[2], y2);
    RwIm2DVertexSetScreenZ(&maVertices[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[2], 1.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[2], 1.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], ScreenX(x1));
    RwIm2DVertexSetScreenY(&maVertices[3], y1);
    RwIm2DVertexSetScreenZ(&maVertices[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[3], 0.0f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[3], 1.0f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba, float tu1, float tv1, float tu2,
                            float tv2, float tu3, float tv3, float tu4, float tv4)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&maVertices[0], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], tu1, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], tv1, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[1], tu2, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[1], tv2, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[2], tu4, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[2], tv4, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[3], tu3, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[3], tv3, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba)
{
    float fNearScreenZ = NearScreenZ;

    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], ScreenX(pVert[i * 2]));
        RwIm2DVertexSetScreenY(&maVertices[i], pVert[i * 2 + 1]);
        RwIm2DVertexSetScreenZ(&maVertices[i], fNearScreenZ + 0.0001f);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetU(&maVertices[i], pTc[i * 2], RecipNearClip);
        RwIm2DVertexSetV(&maVertices[i], pTc[i * 2 + 1], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], rgba.red, rgba.green, rgba.blue, rgba.alpha);
    }
}

void CSprite2d::SetVertices(int32 number, float *pVert, CRGBA *pRGBA)
{
    float fNearScreenZ = NearScreenZ;

    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], ScreenX(pVert[i * 2]));
        RwIm2DVertexSetScreenY(&maVertices[i], pVert[i * 2 + 1]);
        RwIm2DVertexSetScreenZ(&maVertices[i], fNearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetU(&maVertices[i], 1.0f, RecipNearClip);
        RwIm2DVertexSetV(&maVertices[i], 1.0f, RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], pRGBA[i].red, pRGBA[i].green, pRGBA[i].blue, pRGBA[i].alpha);
    }
}

void CSprite2d::SetMaskVertices(int32 number, float *pVert, float z)
{
    for (int32 i = 0; i < number; i++)
    {
        RwIm2DVertexSetScreenX(&maVertices[i], ScreenX(pVert[i * 2]));
        RwIm2DVertexSetScreenY(&maVertices[i], pVert[i * 2 + 1]);
        RwIm2DVertexSetScreenZ(&maVertices[i], z);
        RwIm2DVertexSetRecipCameraZ(&maVertices[i], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[i], 0, 0, 0, 0);
    }
}

void CSprite2d::SetVertices(RwIm2DVertex *pVerts, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                            const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba,
                            float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4)
{
    float fNearScreenZ = NearScreenZ;

    RwIm2DVertexSetScreenX(&pVerts[0], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&pVerts[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&pVerts[0], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[0], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[0], tu1, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[0], tv1, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[1], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&pVerts[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&pVerts[1], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[1], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[1], tu2, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[1], tv2, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[2], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&pVerts[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&pVerts[2], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[2], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[2], tu4, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[2], tv4, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&pVerts[3], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&pVerts[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&pVerts[3], fNearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&pVerts[3], RecipNearClip);
    RwIm2DVertexSetU(&pVerts[3], tu3, RecipNearClip);
    RwIm2DVertexSetV(&pVerts[3], tv3, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&pVerts[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::SetRenderState()
{
    if (mpTexture == NULL)
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    else
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(mpTexture));
}

void CSprite2d::DrawRect(const CRect &Rectangle, const CRGBA &rgba)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

    SetVertices(Rectangle, rgba, rgba, rgba, rgba);

    if (rgba.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
}

void CSprite2d::DrawTxRect(const CRect &Rectangle, const CRGBA &rgba)
{
    SetVertices(Rectangle, rgba, rgba, rgba, rgba);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

void CSprite2d::DrawRect(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                         const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);

    SetVertices(Rectangle, topleftrgba, toprightrgba, bottomleftrgba, bottomrightrgba);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

void CSprite2d::DrawRectXLU(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                            const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba)
{
    SetVertices(Rectangle, topleftrgba, toprightrgba, bottomleftrgba, bottomrightrgba);

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

void CSprite2d::DrawAnyRect(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4,
                            const CRGBA &RGBA1, const CRGBA &RGBA2, const CRGBA &RGBA3, const CRGBA &RGBA4)
{
    SetVertices(X1, Y1, X2, Y2, X3, Y3, X4, Y4, RGBA1, RGBA2, RGBA3, RGBA4);

    if (RGBA1.alpha == 255 && RGBA2.alpha == 255 && RGBA3.alpha == 255 && RGBA4.alpha == 255)
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    else
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    RwIm2DRenderPrimitive_BUGFIX(rwPRIMTYPETRIFAN, maVertices, 4);
}

// Maths.h's DEGTORAD: libGTASA's row 969:16 puts the multiply and the divide in one column (was the pre-folded
// `((x) * (PI / 180.0f))`, which has no divide; Android's body gives the same bytes)

// The angle is DEGTORAD's radians scaled to the table once, not a second macro round DEGTORAD: each pair of brackets
// that keeps a float product from being re-associated is a pseudo-instruction in cl's scheduler, and its regions are
// 80 instructions long, so two more of them moved the loop's region break two instructions earlier, leaving the
// colour's first `or`/`shl` to the next region, after the fld of the cosine (logging compiler, `sched region`).
void CSprite2d::DrawCircleAtNearClip(const CVector2D &CenterOfCircle, float Radius, const CRGBA &rgba,
                                     int NumOfSectionsToCircle)
{
    int counter;
    float AngleWeAreAt = 0.0f;
    float NumDegreesEachSection = 0.0f;

    RwIm2DVertexSetScreenX(&maVertices[0], ScreenX(CenterOfCircle.x));
    RwIm2DVertexSetScreenY(&maVertices[0], CenterOfCircle.y);
    RwIm2DVertexSetScreenZ(&maVertices[0], NearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], RecipNearClip);
    RwIm2DVertexSetU(&maVertices[0], 0.5f, RecipNearClip);
    RwIm2DVertexSetV(&maVertices[0], 0.5f, RecipNearClip);
    RwIm2DVertexSetIntRGBA(&maVertices[0], rgba.red, rgba.green, rgba.blue, rgba.alpha);

    NumDegreesEachSection = 360 / NumOfSectionsToCircle;

    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);

    for (counter = 0; counter < NumOfSectionsToCircle; counter++)
    {
        // the angle is in the table's units, so the table is read here: neither CMaths::SinTabel/CosTabel (radians)
        // nor an inline of the file's own (the original has no copy of one) fits
        AngleWeAreAt = DEGTORAD(counter * NumDegreesEachSection) * (SIN_TABLE_SIZE / TWOPI);

        RwIm2DVertexSetScreenX(&maVertices[1],
                               ScreenX(CenterOfCircle.x + CMaths::ms_SinTable[(Int32)(AngleWeAreAt + SIN_TABLE_SIZE / 4) & 0xff] * Radius));
        RwIm2DVertexSetScreenY(&maVertices[1],
                               CenterOfCircle.y + CMaths::ms_SinTable[(Int32)AngleWeAreAt & 0xff] * Radius);
        RwIm2DVertexSetScreenZ(&maVertices[1], NearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[1], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[1], rgba.red, rgba.green, rgba.blue, rgba.alpha);
        RwIm2DVertexSetU(&maVertices[1], (CMaths::ms_SinTable[(Int32)(AngleWeAreAt + SIN_TABLE_SIZE / 4) & 0xff] + 1.0f) * 0.5f,
                         RecipNearClip);
        RwIm2DVertexSetV(&maVertices[1], (CMaths::ms_SinTable[(Int32)AngleWeAreAt & 0xff] + 1.0f) * 0.5f,
                         RecipNearClip);

        AngleWeAreAt += DEGTORAD(NumDegreesEachSection) * (SIN_TABLE_SIZE / TWOPI);

        RwIm2DVertexSetScreenX(&maVertices[2],
                               ScreenX(CenterOfCircle.x + CMaths::ms_SinTable[(Int32)(AngleWeAreAt + SIN_TABLE_SIZE / 4) & 0xff] * Radius));
        RwIm2DVertexSetScreenY(&maVertices[2],
                               CenterOfCircle.y + CMaths::ms_SinTable[(Int32)AngleWeAreAt & 0xff] * Radius);
        RwIm2DVertexSetScreenZ(&maVertices[2], NearScreenZ);
        RwIm2DVertexSetRecipCameraZ(&maVertices[2], RecipNearClip);
        RwIm2DVertexSetIntRGBA(&maVertices[2], rgba.red, rgba.green, rgba.blue, rgba.alpha);
        RwIm2DVertexSetU(&maVertices[2], (CMaths::ms_SinTable[(Int32)(AngleWeAreAt + SIN_TABLE_SIZE / 4) & 0xff] + 1.0f) * 0.5f,
                         RecipNearClip);
        RwIm2DVertexSetV(&maVertices[2], (CMaths::ms_SinTable[(Int32)AngleWeAreAt & 0xff] + 1.0f) * 0.5f,
                         RecipNearClip);

        RwIm2DRenderTriangle(maVertices, 3, 2, 1, 0);
    }
}

void CSprite2d::SetVerticesForSniper(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba)
{
    float fRecipCameraZ, fScreenZ;

    fScreenZ = NearScreenZ + SNIPER_SCREEN_Z_BIAS;
    fRecipCameraZ = RecipNearClip;

    RwIm2DVertexSetScreenX(&maVertices[0], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[0], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[0], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[0], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[0], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[0], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[0], BottomLeftrgba.red, BottomLeftrgba.green, BottomLeftrgba.blue,
                           BottomLeftrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[1], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[1], Rectangle.bottom);
    RwIm2DVertexSetScreenZ(&maVertices[1], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[1], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[1], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[1], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[1], BottomRightrgba.red, BottomRightrgba.green, BottomRightrgba.blue,
                           BottomRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[2], ScreenX(Rectangle.right));
    RwIm2DVertexSetScreenY(&maVertices[2], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[2], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[2], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[2], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[2], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[2], TopRightrgba.red, TopRightrgba.green, TopRightrgba.blue, TopRightrgba.alpha);

    RwIm2DVertexSetScreenX(&maVertices[3], ScreenX(Rectangle.left));
    RwIm2DVertexSetScreenY(&maVertices[3], Rectangle.top);
    RwIm2DVertexSetScreenZ(&maVertices[3], fScreenZ);
    RwIm2DVertexSetRecipCameraZ(&maVertices[3], fRecipCameraZ);
    RwIm2DVertexSetU(&maVertices[3], 0.0f, fRecipCameraZ);
    RwIm2DVertexSetV(&maVertices[3], 1.0f, fRecipCameraZ);
    RwIm2DVertexSetIntRGBA(&maVertices[3], TopLeftrgba.red, TopLeftrgba.green, TopLeftrgba.blue, TopLeftrgba.alpha);
}

void CSprite2d::OffsetTexCoordForBilinearFiltering(float xsize, float ysize)
{
    for (int32 i = 0; i < 4; i++)
    {
        maVertices[i].u += 1.0f / (xsize * 2.0f);
        maVertices[i].v += 1.0f / (ysize * 2.0f);
    }
}
