#include "fxEmitter.h"
#include "fx.h"
#include "fxManager.h"
#include "fxSystem.h"
#include "fxUtils.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Renderer/Sprite.h"
#include "../Renderer/weather.h"
#include "../Vehicles/WaterLevel.h"
#include <math.h>
#include <stdlib.h>

// a LOD distance stored as fixed point. libGTASA's rows put all of each `x / 64.0f` (the load, the conversion and the
// multiply) at one column: a macro (#2777). real name unknown: named from what it does
#define FX_DIV64(x) ((x) / FX_LOD_SCALE)

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
RwIm3DVertex *g_pVertex3d;
RwMatrix *g_pMatrix;
RwRaster *g_pRaster;
uint32 g_rwFlags;
int g_numTris;
int g_numVertices;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's fxEmitter.cpp has 48 of their 48 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

void RenderBegin(RwRaster *pRaster, RwMatrix *pMatrix, UInt32 rwFlags)
{
    void *currRaster;

    g_pRaster = pRaster;
    g_pMatrix = pMatrix;
    g_rwFlags = rwFlags;

    g_numTris = 0;
    g_numVertices = 0;

    g_pVertex3d = TempVertexBuffer.m_3d;

    RwRenderStateGet(rwRENDERSTATETEXTURERASTER, &currRaster);

    if (currRaster != pRaster)
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, pRaster);
}

void RenderAddTri(float x1, float y1, float z1, float x2, float y2, float z2, float x3, float y3, float z3, float u1,
                  float v1, float u2, float v2, float u3, float v3, Int32 r1, Int32 g1, Int32 b1, Int32 a1, Int32 r2,
                  Int32 g2, Int32 b2, Int32 a2, Int32 r3, Int32 g3, Int32 b3, Int32 a3)
{
    RwIm3DVertexSetPos(g_pVertex3d, x1, y1, z1);
    RwIm3DVertexSetRGBA(g_pVertex3d, r1, g1, b1, a1);
    g_pVertex3d++;
    g_numVertices++;

    RwIm3DVertexSetPos(g_pVertex3d, x2, y2, z2);
    RwIm3DVertexSetRGBA(g_pVertex3d, r2, g2, b2, a2);
    g_pVertex3d++;
    g_numVertices++;

    RwIm3DVertexSetPos(g_pVertex3d, x3, y3, z3);
    RwIm3DVertexSetRGBA(g_pVertex3d, r3, g3, b3, a3);
    g_pVertex3d++;
    g_numVertices++;

    if (g_pRaster)
    {
        RwIm3DVertexSetU(&g_pVertex3d[-3], u1);
        RwIm3DVertexSetV(&g_pVertex3d[-3], v1);
        RwIm3DVertexSetU(&g_pVertex3d[-2], u2);
        RwIm3DVertexSetV(&g_pVertex3d[-2], v2);
        RwIm3DVertexSetU(&g_pVertex3d[-1], u3);
        RwIm3DVertexSetV(&g_pVertex3d[-1], v3);
    }

    g_numTris++;

    if (g_numVertices >= TEMPBUFFERVERTSIZE - 3 || g_numTris >= 4095)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, g_numTris * 3, g_pMatrix, g_rwFlags))
        {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }

        g_numTris = 0;
        g_numVertices = 0;

        g_pVertex3d = TempVertexBuffer.m_3d;
    }
}

void RenderEnd()
{
    if (g_numTris)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, g_numTris * 3, g_pMatrix, g_rwFlags))
        {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }

        g_numTris = 0;
        g_numVertices = 0;

        g_pVertex3d = TempVertexBuffer.m_3d;
    }
}

void RotateVecIntoVec(RwV3d *vecRes, RwV3d *vec, RwV3d *vecAlign)
{
    RwV3d vecTest;
    RwV3d vecOrth1, vecOrth2;

    vecTest.x = 0.4243f;
    vecTest.y = 0.5657f;
    vecTest.z = 0.7071f;

    RwV3dCrossProduct(&vecOrth1, vecAlign, &vecTest);
    RwV3dNormalize(&vecOrth1, &vecOrth1);
    RwV3dCrossProduct(&vecOrth2, vecAlign, &vecOrth1);

    RwMatrix *pMat = g_fxMan.FxRwMatrixCreate();

    pMat->right.x = vecOrth1.x;
    pMat->right.y = vecOrth1.y;
    pMat->right.z = vecOrth1.z;

    pMat->up.x = vecAlign->x;
    pMat->up.y = vecAlign->y;
    pMat->up.z = vecAlign->z;

    pMat->at.x = vecOrth2.x;
    pMat->at.y = vecOrth2.y;
    pMat->at.z = vecOrth2.z;

    pMat->pos.x = 0.0f;
    pMat->pos.y = 0.0f;
    pMat->pos.z = 0.0f;

    RwMatrixUpdate(pMat);

    RwV3dTransformVectors(vecRes, vec, 1, pMat);

    g_fxMan.FxRwMatrixDestroy(pMat);
}

void RotateVecAboutVec(RwV3d *vecRes, RwV3d *vec, RwV3d *axis, float angle)
{
    float c = CMaths::CosTabel(angle);
    float s = CMaths::SinTabel(angle);
    float t = 1.0f - c;

    float txx = t * axis->x * axis->x;
    float tyy = t * axis->y * axis->y;
    float tzz = t * axis->z * axis->z;

    float txy = t * axis->x * axis->y;
    float txz = t * axis->x * axis->z;
    float tyz = t * axis->y * axis->z;

    float sx = s * axis->x;
    float sy = s * axis->y;
    float sz = s * axis->z;

    float Ax = txx + c;
    float Ay = txy - sz;
    float Az = txz + sy;

    float Bx = txy + sz;
    float By = tyy + c;
    float Bz = tyz - sx;

    float Cx = txz - sy;
    float Cy = tyz + sx;
    float Cz = tzz + c;

    vecRes->x = vec->x * Ax + vec->y * Ay + vec->z * Az;
    vecRes->y = vec->x * Bx + vec->y * By + vec->z * Bz;
    vecRes->z = vec->x * Cx + vec->y * Cy + vec->z * Cz;
}

void *FxEmitterPrt_c::operator new[](size_t nSize)
{
    return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
}

FxEmitterBP_c::FxEmitterBP_c()
{
    m_type = FX_PRIM_EMITTER;
}

FxEmitterBP_c::~FxEmitterBP_c()
{
}

void *FxEmitterBP_c::operator new(size_t nSize)
{
    return g_fxMan.m_fxMemPool.GetMem(nSize, FX_MEM_ALIGN);
}

// From here on in libGTASA's definition order (its fxEmitter.cpp:404-2179): the held functions then come out after
// RenderHeatHaze's run, and the scalar deleting destructors' copies among them, as the original's do (#3751)
FxPrim_c *FxEmitterBP_c::CreateInstance()
{
    FxEmitter_c *fxPrimPtr = new FxEmitter_c;
    return fxPrimPtr;
}

int32 FxEmitterBP_c::Update(float deltaTime)
{
    int32 numParticles;

    if ((numParticles = m_particleList.GetNumItems()) == 0)
    {
        return numParticles;
    }

    FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)m_particleList.GetHead();
    while (prtPtr)
    {
        if (prtPtr->m_fxSysPtr->m_killStatus == FX_KILLED)
            prtPtr->m_fxSysPtr->m_killStatus = FX_KILL;

        if (prtPtr->m_fxSysPtr->m_playStatus != FX_PAUSED)
        {
            if (UpdateParticle(deltaTime, prtPtr))
            {
                FxEmitterPrt_c *nextPrtPtr = (FxEmitterPrt_c *)m_particleList.GetNext(prtPtr);

                m_particleList.RemoveItem(prtPtr);

                g_fxMan.ReturnParticle(prtPtr);

                prtPtr = nextPrtPtr;
            }
            else
            {
                prtPtr = (FxEmitterPrt_c *)m_particleList.GetNext(prtPtr);
            }
        }
        else
        {
            prtPtr = (FxEmitterPrt_c *)m_particleList.GetNext(prtPtr);
        }
    }

    return numParticles;
}

// a particle's smoke trail, a 25 fps frame (#4956): PC's one smoke particle each frame it's drawn
#define FX_TRAIL_SMOKE_PER_FRAME 1

// pos and the vecPos local are what gives this frame. The new raster is stored ahead of RenderBegin's call, as the
// original has it (Android stores it after).
void FxEmitterBP_c::Render(RwCamera *camPtr, uint32 txdHashKey, float brightness, bool8 doHeatHaze)
{
    bool8 hasHeatHazeInfo = IsFxInfoPresent(FX_INFO_HEATHAZE_DATA);

    if (doHeatHaze)
    {
        if (m_hasHeatHazeFxInfo)
        {
            RenderHeatHaze(camPtr, txdHashKey, brightness);
        }

        return;
    }

    if (hasHeatHazeInfo)
    {
        if (m_particleList.GetNumItems() > 0)
        {
            g_fxMan.m_foundHeatHazeInfo = true;
        }

        return;
    }

    if (m_particleList.GetNumItems() == 0)
    {
        return;
    }

    static RwImVertexIndex axisVertexIndices[4];
    RwV3d prtUp, prtRight, prtAt;
    RwRaster *pRaster = RwTextureGetRaster(m_texturePtr);
    RwRaster *pNewRaster;

    if (m_particleList.GetNumItems() == 0)
    {
        return;
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)(RwInt32)m_alphaOn);
    if (m_alphaOn)
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)g_blendFunctions[m_srcBlendId]);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)g_blendFunctions[m_dstBlendId]);
    }
    else
    {
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)g_blendFunctions[1]);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)g_blendFunctions[0]);
    }

    RenderBegin(pRaster, NULL, rwIM3D_VERTEXUV);

    RwMatrix *camMat = RwFrameGetMatrix(RwCameraGetFrame(camPtr));

    FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)m_particleList.GetHead();
    while (prtPtr)
    {
        RwV3d prtPos;

        if (prtPtr->m_localToSystem)
        {
            RwMatrix *pSysMat = g_fxMan.FxRwMatrixCreate();

            prtPtr->m_fxSysPtr->GetCompositeMatrix(pSysMat);

            RwV3dTransformPoints(&prtPos, &prtPtr->m_pos, 1, pSysMat);

            g_fxMan.FxRwMatrixDestroy(pSysMat);
        }
        else
        {
            prtPos = prtPtr->m_pos;
        }

        RenderInfo_t renderInfo;
        m_fxInfoMan.ProcessRenderInfo(prtPtr->m_fxSysPtr->m_currTime, prtPtr->m_currLife / prtPtr->m_life, 0.0f,
                                      prtPtr->m_fxSysPtr->m_bpPtr->m_length, false, &renderInfo);

        // A fix of PC's own frame-rate dependence (#4956): a particle with a smoke trail (an explosion's debris)
        // leaves one smoke particle each frame it's drawn in PC, as often as at 25 fps here (fx.h); the particle's slot
        // spreads the frames
        if (renderInfo.smokeType > -1 &&
            FxParticlesThisFrame(FX_TRAIL_SMOKE_PER_FRAME, (uint32)(prtPtr - g_fxMan.m_emitterParticles)) > 0)
        {
            float bright = CGeneral::GetRandomNumberInRange(-renderInfo.smokeBright, renderInfo.smokeBright) / 255.0f;

            FxPrtMult_c fxMults;
            // Each limit is MIN then MAX on two lines: libGTASA puts each colour's divide, add and vmin at the right-hand
            // side's first column (fxEmitter.cpp:701:20, 703:22, 705:21) and its vmax on the next line, a macro each.
            // With the constant first, as the original tests 1.0 < x, it stores 1.0 and skips the test against 0, or
            // pops the sum into the member and compares that with 0 from memory; Android's `MIN(x, 1.0f)` order doesn't
            fxMults.m_red = MIN(1.0f, renderInfo.smokeRed / 255.0f + bright);
            fxMults.m_red = MAX(0.0f, fxMults.m_red);
            fxMults.m_green = MIN(1.0f, renderInfo.smokeGreen / 255.0f + bright);
            fxMults.m_green = MAX(0.0f, fxMults.m_green);
            fxMults.m_blue = MIN(1.0f, renderInfo.smokeBlue / 255.0f + bright);
            fxMults.m_blue = MAX(0.0f, fxMults.m_blue);
            fxMults.m_alpha = renderInfo.smokeAlpha / 255.0f;
            fxMults.m_size = renderInfo.smokeSize;
            fxMults.m_rot = 1.0f;
            fxMults.m_life = renderInfo.smokeTime;

            CVector pos = prtPtr->m_pos;
            CVector vel(0.0f, 0.0f, 0.0f);
            g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                                 FX_LIGHT_MULT_LIMIT, false);
        }

        RwMatrix *pPrtMat = g_fxMan.FxRwMatrixCreate();
        RwMatrixSetIdentityMacro(pPrtMat);

        RwV3d prevToCurrVec;

        if (renderInfo.trailId > FX_TRAIL_NONE)
        {
            if (renderInfo.trailId == FX_TRAIL_CAMERA_RELATIVE)
            {
                CVector vecCurrOffset = CVector(prtPtr->m_pos) - *(CVector *)&camMat->pos;
                // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2387).
                // vecPos isn't in the DWARF; CVector(prtPtr->m_pos) in place differs (81 bytes: the
                // velocity's address isn't shared). The product is Android's `CVector(m_vel) * step`: libGTASA inlines
                // operator*(const CVector &, float) on this declaration's line (732), and it's exact either way
                CVector vecPos = prtPtr->m_pos;
                CVector vecPrevOffset = vecPos - CVector(prtPtr->m_vel) * CTimer::GetTimeStepInSeconds();
                vecPrevOffset -= TheCamera.GetOldMatrix().GetTranslate();

                prevToCurrVec = (vecCurrOffset - vecPrevOffset) * renderInfo.trailTime;
            }
            else
            {
                RwV3d prevPos = prtPtr->m_pos;
                prevPos.x -= prtPtr->m_vel.x * renderInfo.trailTime;
                prevPos.y -= prtPtr->m_vel.y * renderInfo.trailTime;
                prevPos.z -= prtPtr->m_vel.z * renderInfo.trailTime;

                RwV3dSub(&prevToCurrVec, &prtPtr->m_pos, &prevPos);
            }

            prtUp = prevToCurrVec;

            if (prtUp.x == 0.0f && prtUp.y == 0.0f && prtUp.z == 0.0f)
            {
                prtUp.z = 1.0f;
            }
            else
            {
                RwV3dNormalize(&prtUp, &prtUp);
            }

            RwV3d camToPrt;
            RwV3dSub(&camToPrt, &prtPtr->m_pos, &camMat->pos);
            RwV3dNormalize(&camToPrt, &camToPrt);
            RwV3dCrossProduct(&prtRight, &prtUp, &camToPrt);
            RwV3dCrossProduct(&prtAt, &prtUp, &prtRight);

            pPrtMat->right = prtRight;
            pPrtMat->up = prtUp;
            pPrtMat->at = prtAt;
        }
        else if (renderInfo.hasDir)
        {
            if (renderInfo.useVel)
            {
                prtUp = prtPtr->m_vel;

                if (prtUp.x == 0.0f && prtUp.y == 0.0f && prtUp.z == 0.0f)
                {
                    prtUp.z = 1.0f;
                }
            }
            else
            {
                prtUp.x = renderInfo.dirVec.x;
                prtUp.y = renderInfo.dirVec.y;
                prtUp.z = renderInfo.dirVec.z;
            }

            RwV3dNormalize(&prtUp, &prtUp);

            RwV3d camToPrt;
            RwV3dSub(&camToPrt, &prtPos, &camMat->pos);
            RwV3dNormalize(&camToPrt, &camToPrt);
            RwV3dCrossProduct(&prtRight, &prtUp, &camToPrt);
            RwV3dCrossProduct(&prtAt, &prtUp, &prtRight);

            pPrtMat->right = prtRight;
            pPrtMat->up = prtUp;
            pPrtMat->at = prtAt;
        }
        else if (renderInfo.isFlat)
        {
            *pPrtMat = renderInfo.flatMat;
            prtAt = renderInfo.flatMat.at;
        }
        else
        {
            *pPrtMat = *camMat;
            prtAt = camMat->at;
        }

        if (prtPtr->m_zRot != FX_PRT_NO_ZROT)
        {
            prtPtr->m_currRot = prtPtr->m_zRot * 2.0f;
        }

        while (prtPtr->m_currRot < 0.0f)
        {
            prtPtr->m_currRot += 360.0f;
        }

        while (prtPtr->m_currRot >= 360.0f)
        {
            prtPtr->m_currRot -= 360.0f;
        }

        if (prtPtr->m_currRot > 0.0f)
        {
            RotateVecAboutVec(&prtRight, &pPrtMat->right, &prtAt, prtPtr->m_currRot * (3.14159f / 180.0f));
            RwV3dCrossProduct(&prtUp, &prtAt, &prtRight);
        }
        else
        {
            prtRight = pPrtMat->right;
            prtUp = pPrtMat->up;
        }

        g_fxMan.FxRwMatrixDestroy(pPrtMat);

        renderInfo.size.x = renderInfo.size.x + (prtPtr->m_randR / FX_PRT_MULT_SCALE - 0.5f) * renderInfo.sizeBias.x;
        renderInfo.size.y = renderInfo.size.y + (prtPtr->m_randG / FX_PRT_MULT_SCALE - 0.5f) * renderInfo.sizeBias.y;

        // statics in libGTASA's DWARF (849/850, plain floats, before the parameters), which mobile's fade folds
        // in. PC has no fade and doesn't read them (unused, they cost nothing under cl, nor as plain consts now)
        static float fadeAreaStart = 2.0f;
        static float fadeAreaEnd = 4.0f;

        if (prtPtr->m_multSize < FX_PRT_MULT_ONE)
        {
            renderInfo.size.x = renderInfo.size.x * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
            renderInfo.size.y = renderInfo.size.y * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
        }

        float red = renderInfo.colour.red;
        float green = renderInfo.colour.green;
        float blue = renderInfo.colour.blue;
        float alpha = renderInfo.colour.alpha;

        if (renderInfo.colId == FX_COLOUR_RANGE)
        {
            red = (renderInfo.colour2.red - red) * (prtPtr->m_randR / FX_PRT_MULT_SCALE) + red;
            green = (renderInfo.colour2.green - green) * (prtPtr->m_randG / FX_PRT_MULT_SCALE) + green;
            blue = (renderInfo.colour2.blue - blue) * (prtPtr->m_randB / FX_PRT_MULT_SCALE) + blue;
        }
        else if (renderInfo.colId == FX_COLOUR_BRIGHT)
        {
            float rand = prtPtr->m_randR / 128.0f - 1.0f;
            float offset = rand * renderInfo.colour2.alpha;
            red += offset;
            green += offset;
            blue += offset;

            if (0.0f > red)
            {
                red = 0.0f;
            }
            if (0.0f > green)
            {
                green = 0.0f;
            }
            if (0.0f > blue)
            {
                blue = 0.0f;
            }
            if (255.0f < red)
            {
                red = 255.0f;
            }
            if (255.0f < green)
            {
                green = 255.0f;
            }
            if (255.0f < blue)
            {
                blue = 255.0f;
            }
        }

        if (prtPtr->m_multR < FX_PRT_MULT_ONE)
        {
            red = (prtPtr->m_multR / FX_PRT_MULT_SCALE) * red;
        }

        if (prtPtr->m_multG < FX_PRT_MULT_ONE)
        {
            green = (prtPtr->m_multG / FX_PRT_MULT_SCALE) * green;
        }

        if (prtPtr->m_multB < FX_PRT_MULT_ONE)
        {
            blue = (prtPtr->m_multB / FX_PRT_MULT_SCALE) * blue;
        }

        if (prtPtr->m_multA < FX_PRT_MULT_ONE)
        {
            alpha = (prtPtr->m_multA / FX_PRT_MULT_SCALE) * alpha;
        }

        if (renderInfo.isSelfLit)
        {
            renderInfo.colour.red = red;
            renderInfo.colour.green = green;
            renderInfo.colour.blue = blue;
        }
        else
        {
            if (prtPtr->m_brightness <= FX_PRT_FULL_BRIGHTNESS)
            {
                brightness = prtPtr->m_brightness * 0.01f;
            }

            renderInfo.colour.red = red * brightness;
            renderInfo.colour.green = green * brightness;
            renderInfo.colour.blue = blue * brightness;
        }

        renderInfo.colour.alpha = alpha;

        if (renderInfo.hasAnimTextures)
        {
            if (renderInfo.currTexId == 1)
            {
                pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 2)
            {
                if (m_texturePtr2)
                    pNewRaster = RwTextureGetRaster(m_texturePtr2);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 3)
            {
                if (m_texturePtr3)
                    pNewRaster = RwTextureGetRaster(m_texturePtr3);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 4)
            {
                if (m_texturePtr4)
                    pNewRaster = RwTextureGetRaster(m_texturePtr4);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
        }
        else
        {
            pNewRaster = RwTextureGetRaster(m_texturePtr);
        }

        if (pRaster != pNewRaster)
        {
            RenderEnd();
            pRaster = pNewRaster;
            RenderBegin(pNewRaster, NULL, rwIM3D_VERTEXUV);
        }

        if (renderInfo.trailId > FX_TRAIL_NONE)
        {
            float distToPrev = RwV3dLength(&prevToCurrVec);
            renderInfo.spriteRect.x = distToPrev;
            renderInfo.spriteRect.y = 0.0f;
        }

        RwV3d left, right, top, bottom;
        RwV3dScale(&top, &prtUp, renderInfo.size.y * renderInfo.spriteRect.x);
        RwV3dScale(&bottom, &prtUp, renderInfo.size.y * renderInfo.spriteRect.y);
        RwV3dScale(&left, &prtRight, renderInfo.size.x * renderInfo.spriteRect.z);
        RwV3dScale(&right, &prtRight, renderInfo.size.x * renderInfo.spriteRect.w);

        RenderAddTri(prtPos.x + top.x + left.x, prtPos.y + top.y + left.y, prtPos.z + top.z + left.z,
                     prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y, prtPos.z + bottom.z + right.z,
                     prtPos.x + top.x + right.x, prtPos.y + top.y + right.y, prtPos.z + top.z + right.z, 0.0f, 0.0f,
                     1.0f, 1.0f, 1.0f, 0.0f, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha);

        RenderAddTri(prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y, prtPos.z + bottom.z + right.z,
                     prtPos.x + top.x + left.x, prtPos.y + top.y + left.y, prtPos.z + top.z + left.z,
                     prtPos.x + bottom.x + left.x, prtPos.y + bottom.y + left.y, prtPos.z + bottom.z + left.z, 1.0f,
                     1.0f, 0.0f, 0.0f, 0.0f, 1.0f, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha);

        prtPtr = (FxEmitterPrt_c *)m_particleList.GetNext(prtPtr);
    }

    RenderEnd();
}

// The size update is Android's with brackets round the product. Each bracket is a node C2 gives a temporary, so it
// moves the numbers of the C2 temporaries made after it: the two triangles' shared bottom.x + right.x is tv1036 without
// them and tv1040 with them, and as a temporary's rank is its number times 64 (16 bits), that's 0x300 against 0x400,
// beside prtPos.x's 0x3a0 ($29): only the higher one is loaded first (opx, 2026-11-13, the logging compiler's commute lines).
void FxEmitterBP_c::RenderHeatHaze(RwCamera *camPtr, uint32 txdHashKey, float brightness)
{
    if (m_particleList.GetNumItems() == 0)
    {
        return;
    }

    static RwImVertexIndex axisVertexIndices[4];
    RwV3d prtUp, prtRight, prtAt;
    RwRaster *pRaster = RwTextureGetRaster(m_texturePtr);
    RwRaster *pNewRaster;

    if (m_particleList.GetNumItems() == 0)
    {
        return;
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);

    RenderBegin(pRaster, NULL, rwIM3D_VERTEXUV);

    RwMatrix *camMat = RwFrameGetMatrix(RwCameraGetFrame(camPtr));

    FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)m_particleList.GetHead();
    while (prtPtr)
    {
        RwV3d prtPos;

        if (prtPtr->m_localToSystem)
        {
            RwMatrix *pSysMat = g_fxMan.FxRwMatrixCreate();

            prtPtr->m_fxSysPtr->GetCompositeMatrix(pSysMat);

            RwV3dTransformPoints(&prtPos, &prtPtr->m_pos, 1, pSysMat);

            g_fxMan.FxRwMatrixDestroy(pSysMat);
        }
        else
        {
            prtPos = prtPtr->m_pos;
        }

        RenderInfo_t renderInfo;
        m_fxInfoMan.ProcessRenderInfo(prtPtr->m_fxSysPtr->m_currTime, prtPtr->m_currLife / prtPtr->m_life, 0.0f,
                                      prtPtr->m_fxSysPtr->m_bpPtr->m_length, false, &renderInfo);

        RwMatrix *pPrtMat = g_fxMan.FxRwMatrixCreate();
        RwMatrixSetIdentityMacro(pPrtMat);

        if (renderInfo.hasDir)
        {
            if (renderInfo.useVel)
            {
                prtUp = prtPtr->m_vel;
            }
            else
            {
                prtUp.x = renderInfo.dirVec.x;
                prtUp.y = renderInfo.dirVec.y;
                prtUp.z = renderInfo.dirVec.z;
            }

            RwV3dNormalize(&prtUp, &prtUp);

            RwV3d camToPrt;
            RwV3dSub(&camToPrt, &prtPos, &camMat->pos);
            RwV3dNormalize(&camToPrt, &camToPrt);
            RwV3dCrossProduct(&prtRight, &prtUp, &camToPrt);
            RwV3dCrossProduct(&prtAt, &prtUp, &prtRight);

            pPrtMat->right = prtRight;
            pPrtMat->up = prtUp;
            pPrtMat->at = prtAt;
        }
        else if (renderInfo.isFlat)
        {
            *pPrtMat = renderInfo.flatMat;
            prtAt = renderInfo.flatMat.at;
        }
        else
        {
            *pPrtMat = *camMat;
            prtAt = camMat->at;
        }

        if (prtPtr->m_zRot != FX_PRT_NO_ZROT)
        {
            prtPtr->m_currRot = prtPtr->m_zRot * 2.0f;
        }

        while (prtPtr->m_currRot < 0.0f)
        {
            prtPtr->m_currRot += 360.0f;
        }

        while (prtPtr->m_currRot >= 360.0f)
        {
            prtPtr->m_currRot -= 360.0f;
        }

        if (prtPtr->m_currRot > 0.0f)
        {
            RotateVecAboutVec(&prtRight, &pPrtMat->right, &prtAt, prtPtr->m_currRot * (3.14159f / 180.0f));
            RwV3dCrossProduct(&prtUp, &prtAt, &prtRight);
        }
        else
        {
            prtRight = pPrtMat->right;
            prtUp = pPrtMat->up;
        }

        g_fxMan.FxRwMatrixDestroy(pPrtMat);

        renderInfo.size.x =
            renderInfo.size.x + (((prtPtr->m_randR / FX_PRT_MULT_SCALE) - 0.5f) * renderInfo.sizeBias.x);
        renderInfo.size.y =
            renderInfo.size.y + (((prtPtr->m_randG / FX_PRT_MULT_SCALE) - 0.5f) * renderInfo.sizeBias.y);

        if (prtPtr->m_multSize < FX_PRT_MULT_ONE)
        {
            renderInfo.size.x = renderInfo.size.x * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
            renderInfo.size.y = renderInfo.size.y * (prtPtr->m_multSize / FX_PRT_MULT_SCALE);
        }

        renderInfo.colour.red = 0;
        renderInfo.colour.green = 0;
        renderInfo.colour.blue = 0;

        if (renderInfo.hasAnimTextures)
        {
            if (renderInfo.currTexId == 1)
            {
                pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 2)
            {
                if (m_texturePtr2)
                    pNewRaster = RwTextureGetRaster(m_texturePtr2);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 3)
            {
                if (m_texturePtr3)
                    pNewRaster = RwTextureGetRaster(m_texturePtr3);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
            else if (renderInfo.currTexId == 4)
            {
                if (m_texturePtr4)
                    pNewRaster = RwTextureGetRaster(m_texturePtr4);
                else
                    pNewRaster = RwTextureGetRaster(m_texturePtr);
            }
        }
        else
        {
            pNewRaster = RwTextureGetRaster(m_texturePtr);
        }

        if (pRaster != pNewRaster)
        {
            RenderEnd();
            pRaster = pNewRaster;
            RenderBegin(pRaster, NULL, rwIM3D_VERTEXUV);
        }

        RwV3d left, right, top, bottom;
        RwV3dScale(&top, &prtUp, renderInfo.size.y * renderInfo.spriteRect.x);
        RwV3dScale(&bottom, &prtUp, renderInfo.size.y * renderInfo.spriteRect.y);
        RwV3dScale(&left, &prtRight, renderInfo.size.x * renderInfo.spriteRect.z);
        RwV3dScale(&right, &prtRight, renderInfo.size.x * renderInfo.spriteRect.w);

        RenderAddTri(prtPos.x + top.x + left.x, prtPos.y + top.y + left.y, prtPos.z + top.z + left.z,
                     prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y, prtPos.z + bottom.z + right.z,
                     prtPos.x + top.x + right.x, prtPos.y + top.y + right.y, prtPos.z + top.z + right.z, 0.0f, 0.0f,
                     1.0f, 1.0f, 1.0f, 0.0f, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green, renderInfo.colour.blue,
                     renderInfo.colour.alpha);

        RenderAddTri(prtPos.x + bottom.x + right.x, prtPos.y + bottom.y + right.y, prtPos.z + bottom.z + right.z,
                     prtPos.x + top.x + left.x, prtPos.y + top.y + left.y, prtPos.z + top.z + left.z,
                     prtPos.x + bottom.x + left.x, prtPos.y + bottom.y + left.y, prtPos.z + bottom.z + left.z, 1.0f,
                     1.0f, 0.0f, 0.0f, 0.0f, 1.0f, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha, renderInfo.colour.red, renderInfo.colour.green,
                     renderInfo.colour.blue, renderInfo.colour.alpha);

        prtPtr = (FxEmitterPrt_c *)m_particleList.GetNext(prtPtr);
    }

    RenderEnd();
}

bool8 FxEmitterBP_c::UpdateParticle(float deltaTime, FxEmitterPrt_c *prtPtr)
{
    deltaTime = (prtPtr->m_fxSysPtr->m_timeMult_ui16 / FX_MULT_SCALE) * deltaTime;

    prtPtr->m_currLife += deltaTime;

    if (prtPtr->m_currLife >= prtPtr->m_life)
    {
        return true;
    }

    prtPtr->m_pos.x += prtPtr->m_vel.x * deltaTime;
    prtPtr->m_pos.y += prtPtr->m_vel.y * deltaTime;
    prtPtr->m_pos.z += prtPtr->m_vel.z * deltaTime;

    MovementInfo_t movementInfo;
    movementInfo.pos = prtPtr->m_pos;
    movementInfo.vel = prtPtr->m_vel;

    m_fxInfoMan.ProcessMovementInfo(prtPtr->m_fxSysPtr->m_currTime, prtPtr->m_currLife / prtPtr->m_life, deltaTime,
                                    prtPtr->m_fxSysPtr->m_bpPtr->m_length, false, &movementInfo);
    prtPtr->m_pos = movementInfo.pos;
    prtPtr->m_vel = movementInfo.vel;

    if (movementInfo.hasFloatInfo || movementInfo.hasUnderwaterInfo)
    {
        float waterLevel;
        bool8 waterFound =
            CWaterLevel::GetWaterLevel(prtPtr->m_pos.x, prtPtr->m_pos.y, prtPtr->m_pos.z, &waterLevel, true, NULL);

        if (movementInfo.hasFloatInfo && waterFound)
        {
            if (prtPtr->m_pos.z < waterLevel)
            {
                prtPtr->m_pos.z = waterLevel;
            }
        }

        if (movementInfo.hasUnderwaterInfo)
        {
            if (!waterFound || prtPtr->m_pos.z > waterLevel)
            {
                return true;
            }
        }
    }

    if ((movementInfo.rot[0] > 0.0f || movementInfo.rot[1] > 0.0f) &&
        (movementInfo.rot[2] > 0.0f || movementInfo.rot[3] > 0.0f))
    {
        if (prtPtr->m_randR < 128)
        {
            float d = prtPtr->m_randR / 128.0f;
            float rotSpeed = movementInfo.rot[0] + d * (movementInfo.rot[1] - movementInfo.rot[0]);
            float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
            prtPtr->m_currRot += rotFrame;
        }
        else
        {
            float d = (prtPtr->m_randR - 128.0f) / 128.0f;
            float rotSpeed = movementInfo.rot[2] + d * (movementInfo.rot[3] - movementInfo.rot[2]);
            float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
            prtPtr->m_currRot -= rotFrame;
        }
    }
    else if (movementInfo.rot[0] > 0.0f || movementInfo.rot[1] > 0.0f)
    {
        float d = prtPtr->m_randR / FX_PRT_MULT_SCALE;
        float rotSpeed = movementInfo.rot[0] + d * (movementInfo.rot[1] - movementInfo.rot[0]);
        float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
        prtPtr->m_currRot += rotFrame;
    }
    else if (movementInfo.rot[2] > 0.0f || movementInfo.rot[3] > 0.0f)
    {
        float d = prtPtr->m_randR / FX_PRT_MULT_SCALE;
        float rotSpeed = movementInfo.rot[2] + d * (movementInfo.rot[3] - movementInfo.rot[2]);
        float rotFrame = deltaTime * rotSpeed * prtPtr->m_multRot / FX_PRT_MULT_SCALE;
        prtPtr->m_currRot -= rotFrame;
    }

    return false;
}

bool8 FxEmitterBP_c::IsFxInfoPresent(int32 type)
{
    for (int32 i = 0; i < m_fxInfoMan.m_numFxInfos; i++)
    {
        if (m_fxInfoMan.m_fxInfoPtrs[i]->m_type == type)
        {
            return true;
        }
    }

    return false;
}

bool8 FxEmitterBP_c::FreePrtFromPrim(FxSystem_c *pFxSys)
{
    FxEmitterPrt_c *pPrt = (FxEmitterPrt_c *)m_particleList.GetHead();

    while (pPrt)
    {
        FxEmitterPrt_c *pPrtNext = (FxEmitterPrt_c *)m_particleList.GetNext(pPrt);

        if (pPrt->m_fxSysPtr == pFxSys)
        {
            m_particleList.RemoveItem(pPrt);

            g_fxMan.ReturnParticle(pPrt);

            return true;
        }

        pPrt = pPrtNext;
    }

    return false;
}

bool8 FxEmitter_c::Init(FxPrimBP_c *fxPrimBPPtr, FxSystem_c *fxSysPtr)
{
    m_bpPtr = fxPrimBPPtr;
    m_fxSysPtr = fxSysPtr;

    m_particleCount = 0.0f;

    return true;
}

void FxEmitter_c::Update(float currTime, float deltaTime)
{
    if (m_enabled)
    {
#if defined(PLATFORM_PSP)
        if (!m_fxSysPtr->m_stopParticleCreation && !m_fxSysPtr->m_pspThrottled)
#else
        if (!m_fxSysPtr->m_stopParticleCreation)
#endif
        {
            CreateParticles(currTime, deltaTime);
        }
    }
}

void FxEmitter_c::Reset()
{
    m_particleCount = 0.0f;
}

void FxEmitter_c::AddParticle(RwV3d *pos, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot,
                              float brightness, bool8 createLocal)
{
    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(0.0f, 0.0f, m_fxSysPtr->m_bpPtr->m_length, m_fxSysPtr->m_useConstTime,
                                             &emissionInfo);

    RwMatrix *pWldMat = g_fxMan.FxRwMatrixCreate();
    RwMatrix *pCompositeMat = g_fxMan.FxRwMatrixCreate();
    RwMatrix *pOffsetMat = g_fxMan.FxRwMatrixCreate();

    RwMatrixSetIdentityMacro(pOffsetMat);
    pOffsetMat->pos.x = pos->x;
    pOffsetMat->pos.y = pos->y;
    pOffsetMat->pos.z = pos->z;
    RwMatrixUpdate(pOffsetMat);

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = *pOffsetMat;
    }
    else
    {
        RwMatrixMultiply(pCompositeMat, pOffsetMat, m_fxSysPtr->m_parentMat);
    }

    RwMatrix *pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    RwMatrixMultiply(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    FxEmitterPrt_c *prtPtr = CreateParticle(&emissionInfo, pWldMat, vel, timeSince, fxMults, brightness, createLocal);
    if (prtPtr && zRot >= 0.0f)
    {
        prtPtr->m_zRot = zRot * 0.5f;
    }

    g_fxMan.FxRwMatrixDestroy(pOffsetMat);
    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

void FxEmitter_c::AddParticle(RwMatrix *mat, RwV3d *vel, float timeSince, FxPrtMult_c *fxMults, float zRot,
                              float brightness, bool8 createLocal)
{
    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(0.0f, 0.0f, m_fxSysPtr->m_bpPtr->m_length, m_fxSysPtr->m_useConstTime,
                                             &emissionInfo);

    RwMatrix *pWldMat = g_fxMan.FxRwMatrixCreate();
    RwMatrix *pCompositeMat = g_fxMan.FxRwMatrixCreate();
    RwMatrix *pOffsetMat = g_fxMan.FxRwMatrixCreate();

    RwMatrixSetIdentityMacro(pOffsetMat);
    *pOffsetMat = *mat;
    RwMatrixUpdate(pOffsetMat);

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = *pOffsetMat;
    }
    else
    {
        RwMatrixMultiply(pCompositeMat, pOffsetMat, m_fxSysPtr->m_parentMat);
    }


    RwMatrix *pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    RwMatrixMultiply(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    FxEmitterPrt_c *prtPtr = CreateParticle(&emissionInfo, pWldMat, vel, timeSince, fxMults, brightness, createLocal);
    if (prtPtr && zRot >= 0.0f)
    {
        prtPtr->m_zRot = zRot * 0.5f;
    }

    g_fxMan.FxRwMatrixDestroy(pOffsetMat);
    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

void FxEmitter_c::CreateParticles(float currTime, float deltaTime)
{
    EmissionInfo_t emissionInfo;
    m_bpPtr->m_fxInfoMan.ProcessEmissionInfo(currTime, deltaTime, m_fxSysPtr->m_bpPtr->m_length,
                                             m_fxSysPtr->m_useConstTime, &emissionInfo);

    float rateMult = m_fxSysPtr->m_rateMult_ui16 / FX_MULT_SCALE;

    float fadeRatio;
    float lodStart = FX_DIV64(((FxEmitterBP_c *)m_bpPtr)->m_lodStart_ui16);
    float lodEnd = FX_DIV64(((FxEmitterBP_c *)m_bpPtr)->m_lodEnd_ui16);

    if (m_fxSysPtr->m_distToCam < lodStart)
    {
        fadeRatio = 1.0f;
    }
    else if (m_fxSysPtr->m_distToCam > lodEnd)
    {
        fadeRatio = 0.0f;
    }
    else if (lodEnd > lodStart)
    {
        fadeRatio = 1.0f - (m_fxSysPtr->m_distToCam - lodStart) / (lodEnd - lodStart);
    }
    else
    {
        // A fix of PC's own (#4427, castA). PC took the arm above here too: when an emitter's LOD start and end are
        // the same (effects.fxp's heat hazes, 10 and 10 m, fire_large's 15 and 15) and its system is exactly that far
        // from the camera, that's 0 / 0, a NaN fade, and m_particleCount became NaN. A NaN count never emits again
        // (no test or conversion below brings it back) until the emitter is reset, so a burning car's or a burning
        // ped's heat haze stopped for the rest of the fire. At that distance the fade is full, as the arm above gives
        // at lodStart
        fadeRatio = 1.0f;
    }

    m_particleCount += rateMult * (fadeRatio * emissionInfo.count);

    if (CWeather::Wind < emissionInfo.weather[0] || CWeather::Wind > emissionInfo.weather[1])
    {
        return;
    }

    if (CWeather::Rain < emissionInfo.weather[2] || CWeather::Rain > emissionInfo.weather[3])
    {
        return;
    }

    if (m_particleCount < 1.0f)
    {
        return;
    }

    RwMatrix *pWldMat = g_fxMan.FxRwMatrixCreate();
    RwMatrix *pCompositeMat = g_fxMan.FxRwMatrixCreate();

    RwMatrixUpdate(&m_fxSysPtr->m_offsetMat);

    if (m_fxSysPtr->m_parentMat == NULL)
    {
        *pCompositeMat = m_fxSysPtr->m_offsetMat;
    }
    else
    {
        RwMatrixMultiply(pCompositeMat, &m_fxSysPtr->m_offsetMat, m_fxSysPtr->m_parentMat);
    }

    RwMatrix *pRwMat = g_fxMan.FxRwMatrixCreate();
    m_bpPtr->GetRWMatrix(pRwMat);
    RwMatrixMultiply(pWldMat, pRwMat, pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pRwMat);

    for (int32 i = 0; i < (int32)m_particleCount; i++)
    {
        FxPrtMult_c fxMult;
        CreateParticle(&emissionInfo, pWldMat, NULL, (i / m_particleCount) * deltaTime, &fxMult, 1.2f,
                       m_fxSysPtr->m_createLocal);
    }

    m_particleCount -= (int32)m_particleCount;

    g_fxMan.FxRwMatrixDestroy(pCompositeMat);
    g_fxMan.FxRwMatrixDestroy(pWldMat);
}

FxEmitterPrt_c *FxEmitter_c::CreateParticle(EmissionInfo_t *emissionInfo, RwMatrix *wldMat, RwV3d *velOverride,
                                            float timeSince, FxPrtMult_c *fxMults, float brightness, bool8 createLocal)
{
    FxEmitterPrt_c *prtPtr = (FxEmitterPrt_c *)g_fxMan.GetParticle(FX_PRIM_EMITTER);

    if (prtPtr == NULL && m_fxSysPtr->m_mustCreatePrts)
    {
        g_fxMan.FreeUpParticle();
        prtPtr = (FxEmitterPrt_c *)g_fxMan.GetParticle(FX_PRIM_EMITTER);
    }

    if (prtPtr)
    {
        prtPtr->m_life =
            fxMults->m_life * (emissionInfo->life.x + FX_RAND_SIGNED() * emissionInfo->life.y);
        prtPtr->m_currLife = 0.0f;
        prtPtr->m_fxSysPtr = m_fxSysPtr;
        prtPtr->m_multR = fxMults->m_red * FX_PRT_MULT_SCALE;
        prtPtr->m_multG = fxMults->m_green * FX_PRT_MULT_SCALE;
        prtPtr->m_multB = fxMults->m_blue * FX_PRT_MULT_SCALE;
        prtPtr->m_multA = fxMults->m_alpha * FX_PRT_MULT_SCALE;
        prtPtr->m_multSize = fxMults->m_size * FX_PRT_MULT_SCALE;
        prtPtr->m_multRot = fxMults->m_rot * FX_PRT_MULT_SCALE;
        prtPtr->m_localToSystem = createLocal;
        prtPtr->m_randR = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_randG = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_randB = (0.0f + (rand() % 10000) * 0.0001f) * FX_PRT_MULT_SCALE;
        prtPtr->m_brightness = brightness * FX_PRT_BRIGHTNESS_SCALE;
        prtPtr->m_currRot =
            emissionInfo->rot[0] + (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->rot[1] - emissionInfo->rot[0]);
        prtPtr->m_zRot = FX_PRT_NO_ZROT;

        if (prtPtr->m_localToSystem)
        {
            m_bpPtr->GetRWMatrix(wldMat);
        }

        float randX, randY, randZ;

        if (fabs(emissionInfo->radius) >= (double)0.001f)
        {
            float scale;

            randX = FX_RAND_SIGNED();
            randY = FX_RAND_SIGNED();
            randZ = FX_RAND_SIGNED();
            if (emissionInfo->radius < 0.0f)
            {
                scale = 1.0 / sqrt(randX * randX + randY * randY + randZ * randZ);
            }
            else
            {
                scale = 1.0 / sqrt(randX * randX + randY * randY + randZ * randZ);
                scale = (0.0f + (rand() % 10000) * 0.0001f) * scale;
            }

            randX *= scale * emissionInfo->radius;
            randY *= scale * emissionInfo->radius;
            randZ *= scale * emissionInfo->radius;
        }
        else
        {
            randX = emissionInfo->sizeMin.x +
                    (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.x - emissionInfo->sizeMin.x);
            randY = emissionInfo->sizeMin.y +
                    (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.y - emissionInfo->sizeMin.y);
            randZ = emissionInfo->sizeMin.z +
                    (0.0f + (rand() % 10000) * 0.0001f) * (emissionInfo->sizeMax.z - emissionInfo->sizeMin.z);
        }

        randX += emissionInfo->pos.x;
        randY += emissionInfo->pos.y;
        randZ += emissionInfo->pos.z;

        prtPtr->m_pos.x = wldMat->pos.x + randX * wldMat->right.x + randY * wldMat->up.x + randZ * wldMat->at.x;
        prtPtr->m_pos.y = wldMat->pos.y + randX * wldMat->right.y + randY * wldMat->up.y + randZ * wldMat->at.y;
        prtPtr->m_pos.z = wldMat->pos.z + randX * wldMat->right.z + randY * wldMat->up.z + randZ * wldMat->at.z;

        if (velOverride)
        {
            prtPtr->m_vel = *velOverride;
        }
        else
        {
            float theta = (0.0f + (rand() % 10000) * 0.0001f) * 6.28318f;
            float phi =
                (0.0f + (rand() % 10000) * 0.0001f) *
                    (emissionInfo->angle.y * (3.14159f / 180.0f) - emissionInfo->angle.x * (3.14159f / 180.0f)) +
                emissionInfo->angle.x * (3.14159f / 180.0f);

            RwV3d vecLcl;
            RwV3d vecWld;

            float fSinPhi = CMaths::SinTabel(phi);

            vecLcl.x = fSinPhi * CMaths::CosTabel(theta);
            vecLcl.y = CMaths::CosTabel(phi);
            vecLcl.z = fSinPhi * CMaths::SinTabel(theta);

            RwV3d wldEmissionDir;
            RwV3d lclEmissionDir;

            if (emissionInfo->dir.x > 10.0f)
            {
                lclEmissionDir.x = prtPtr->m_pos.x;
                lclEmissionDir.y = prtPtr->m_pos.y;
                lclEmissionDir.z = prtPtr->m_pos.z;
            }
            else
            {
                lclEmissionDir.x = emissionInfo->dir.x;
                lclEmissionDir.y = emissionInfo->dir.y;
                lclEmissionDir.z = emissionInfo->dir.z;

                RwV3dNormalize(&lclEmissionDir, &lclEmissionDir);
            }

            RwV3dTransformVectors(&wldEmissionDir, &lclEmissionDir, 1, wldMat);

            RotateVecIntoVec(&vecWld, &vecLcl, &wldEmissionDir);

            float speed = emissionInfo->speed.x + FX_RAND_SIGNED() * emissionInfo->speed.y;
            prtPtr->m_vel.x = vecWld.x * speed;
            prtPtr->m_vel.y = vecWld.y * speed;
            prtPtr->m_vel.z = vecWld.z * speed;
        }

        prtPtr->m_vel.x += m_fxSysPtr->m_velAdd.x;
        prtPtr->m_vel.y += m_fxSysPtr->m_velAdd.y;
        prtPtr->m_vel.z += m_fxSysPtr->m_velAdd.z;

        ((FxEmitterBP_c *)m_bpPtr)->UpdateParticle(timeSince, prtPtr);

        m_bpPtr->m_particleList.AddItem(prtPtr);
    }

    return prtPtr;
}
