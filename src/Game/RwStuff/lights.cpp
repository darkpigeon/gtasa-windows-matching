// FAKEMATCH (#4979): TaskCollisionResponse.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Task/TaskCollisionResponse.h"
#include "lights.h"

#include "../Core/Game.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/weather.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8557a0-855840, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// the other way round from the original's .bss (c886e4-c8870c): the precompiled header lays out the last defined first
int32 NumExtraDirLightsInWorld;
RpLight *pExtraDirectionals[NUM_EXTRA_DIRECTIONALS];
RpLight *pDirect;
RpLight *pAmbient;
RwBool Lighting;
RwRGBAReal AmbientLightColourForFrame;
RwRGBAReal AmbientLightColourForFrame_PedsCarsAndObjects;
RwRGBAReal DirectionalLightColourForFrame;
RwRGBAReal FullLight = {1.0f, 1.0f, 1.0f, 1.0f};

static RwRGBAReal AmbientLightColour;
static RwRGBAReal DirectionalLightColour;

void SetLightsWithTimeOfDayColour(RpWorld *world)
{
    RwMatrix Matrix;
    CVector OtherVec1, OtherVec2;

    if (pAmbient)
    {
        AmbientLightColourForFrame.red = CMaths::MultNorm(CTimeCycle::GetAmbientRed(), CCoronas::LightsMult);
        AmbientLightColourForFrame.green = CMaths::MultNorm(CTimeCycle::GetAmbientGreen(), CCoronas::LightsMult);
        AmbientLightColourForFrame.blue = CMaths::MultNorm(CTimeCycle::GetAmbientBlue(), CCoronas::LightsMult);

        AmbientLightColourForFrame_PedsCarsAndObjects.red =
            CMaths::MultNorm(CTimeCycle::GetAmbientRed_Obj(), CCoronas::LightsMult);
        AmbientLightColourForFrame_PedsCarsAndObjects.green =
            CMaths::MultNorm(CTimeCycle::GetAmbientGreen_Obj(), CCoronas::LightsMult);
        AmbientLightColourForFrame_PedsCarsAndObjects.blue =
            CMaths::MultNorm(CTimeCycle::GetAmbientBlue_Obj(), CCoronas::LightsMult);

        if (CWeather::LightningFlash)
        {
            AmbientLightColourForFrame.red = AmbientLightColourForFrame.green = AmbientLightColourForFrame.blue = 1.0f;
            AmbientLightColourForFrame_PedsCarsAndObjects.red = AmbientLightColourForFrame_PedsCarsAndObjects.green =
                AmbientLightColourForFrame_PedsCarsAndObjects.blue = 1.0f;
        }

        RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    }

    if (pDirect)
    {
        DirectionalLightColourForFrame.red =
            CMaths::MultNorm(CTimeCycle::GetDirectionalRed(), CCoronas::LightsMult);
        DirectionalLightColourForFrame.green =
            CMaths::MultNorm(CTimeCycle::GetDirectionalGreen(), CCoronas::LightsMult);
        DirectionalLightColourForFrame.blue =
            CMaths::MultNorm(CTimeCycle::GetDirectionalBlue(), CCoronas::LightsMult);

        RpLightSetColor(pDirect, &DirectionalLightColourForFrame);

        CVector vecToSun = CTimeCycle::m_vecDirnLightToSun;

        OtherVec1 = CVector(0.0f, 0.0f, 1.0f);
        OtherVec2 = CrossProduct(OtherVec1, vecToSun);
        OtherVec2.Normalise();
        OtherVec1 = CrossProduct(OtherVec2, vecToSun);

        Matrix.at.x = -vecToSun.x;
        Matrix.at.y = -vecToSun.y;
        Matrix.at.z = -vecToSun.z;
        Matrix.right.x = OtherVec1.x;
        Matrix.right.y = OtherVec1.y;
        Matrix.right.z = OtherVec1.z;
        Matrix.up.x = OtherVec2.x;
        Matrix.up.y = OtherVec2.y;
        Matrix.up.z = OtherVec2.z;
        RwFrameTransform(RpLightGetFrame(pDirect), &Matrix, rwCOMBINEREPLACE);
    }
}

void LightsEnable(RwBool enable)
{
}

RpWorld *LightsDestroy(RpWorld *world)
{
    Int16 ExtraDirNum;

    if (world)
    {
        if (pAmbient)
        {
            RpWorldRemoveLight(world, pAmbient);
            RpLightDestroy(pAmbient);
            pAmbient = NULL;
        }

        if (pDirect)
        {
            RpWorldRemoveLight(world, pDirect);
            RwFrameDestroy(RpLightGetFrame(pDirect));
            RpLightDestroy(pDirect);
            pDirect = NULL;
        }

        for (ExtraDirNum = 0; ExtraDirNum < NUM_EXTRA_DIRECTIONALS; ExtraDirNum++)
        {
            if (pExtraDirectionals[ExtraDirNum])
            {
                RpWorldRemoveLight(world, pExtraDirectionals[ExtraDirNum]);
                RwFrameDestroy(RpLightGetFrame(pExtraDirectionals[ExtraDirNum]));
                RpLightDestroy(pExtraDirectionals[ExtraDirNum]);
                pExtraDirectionals[ExtraDirNum] = NULL;
            }
        }
    }

    return world;
}

void WorldReplaceNormalLightsWithScorched(RpWorld *world, float Darkness)
{
    RwRGBAReal color;

    color.red = Darkness;
    color.green = Darkness;
    color.blue = Darkness;
    RpLightSetColor(pAmbient, &color);
    RpLightSetFlags(pDirect, 0);
}

void WorldReplaceScorchedLightsWithNormal(RpWorld *world)
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
}

// The numbers left bare in this file (#4452), Android's literals too: the flashing colours' 256 ms bit of the clock,
// their and the bright markers' light levels (0.75f, 0.9f, 0.65f, 0.6f), and the road group colours' channels over 255
float LightStrengths[NUM_EXTRA_DIRECTIONALS];

void AddAnExtraDirectionalLight(RpWorld *world, float DirX, float DirY, float DirZ, float R, float G, float B)
{
    RwRGBAReal color;
    CVector OtherVec1, OtherVec2;
    RwFrame *pFrame;
    RwMatrix *pMatrix;
    float OurStrength, LowestStrength;
    Int32 SlotToBeAdded;
    Int32 C;
    Int32 NumExtraDirectionalsWeCanHave;

    OurStrength = CMaths::Max(CMaths::Max(R, G), B);

    SlotToBeAdded = -1;

    NumExtraDirectionalsWeCanHave = NUM_EXTRA_DIRECTIONALS_MAIN_MAP;
    if (CGame::currArea != AREA_MAIN_MAP)
        NumExtraDirectionalsWeCanHave = NUM_EXTRA_DIRECTIONALS;

    if (NumExtraDirLightsInWorld < NumExtraDirectionalsWeCanHave)
    {
        SlotToBeAdded = NumExtraDirLightsInWorld;
    }
    else
    {
        LowestStrength = OurStrength;

        for (C = 0; C < NumExtraDirectionalsWeCanHave; C++)
        {
            if (LightStrengths[C] < LowestStrength)
            {
                LowestStrength = LightStrengths[C];
                SlotToBeAdded = C;
            }
        }
    }

    if (SlotToBeAdded >= 0)
    {
        color.red = R;
        color.green = G;
        color.blue = B;
        RpLightSetColor(pExtraDirectionals[SlotToBeAdded], &color);

        pFrame = RpLightGetFrame(pExtraDirectionals[SlotToBeAdded]);
        pMatrix = RwFrameGetMatrix(pFrame);

        pMatrix->at.x = -DirX;
        pMatrix->at.y = -DirY;
        pMatrix->at.z = -DirZ;

        RwMatrixUpdate(pMatrix);
        RwFrameUpdateObjects(pFrame);

        RpLightSetFlags(pExtraDirectionals[SlotToBeAdded], rpLIGHTLIGHTATOMICS);

        LightStrengths[SlotToBeAdded] = OurStrength;

        NumExtraDirLightsInWorld = MIN(NumExtraDirLightsInWorld + 1, NumExtraDirectionalsWeCanHave);
    }
}

void RemoveExtraDirectionalLights(RpWorld *world)
{
    Int32 C;

    for (C = 0; C < NUM_EXTRA_DIRECTIONALS; C++)
        RpLightSetFlags(pExtraDirectionals[C], 0);

    NumExtraDirLightsInWorld = 0;
}

void SetAmbientAndDirectionalColours(float Mult)
{
    AmbientLightColour.red = CMaths::MultNorm(AmbientLightColourForFrame.red, Mult);
    AmbientLightColour.green = CMaths::MultNorm(AmbientLightColourForFrame.green, Mult);
    AmbientLightColour.blue = CMaths::MultNorm(AmbientLightColourForFrame.blue, Mult);
    DirectionalLightColour.red = CMaths::MultNorm(DirectionalLightColourForFrame.red, Mult);
    DirectionalLightColour.green = CMaths::MultNorm(DirectionalLightColourForFrame.green, Mult);
    DirectionalLightColour.blue = CMaths::MultNorm(DirectionalLightColourForFrame.blue, Mult);

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

void SetFlashyColours(float Mult)
{
    if (CTimer::GetTimeInMilliseconds() & 256)
    {
        AmbientLightColour.red = 1.0f;
        AmbientLightColour.green = 1.0f;
        AmbientLightColour.blue = 1.0f;
        DirectionalLightColour.red = DirectionalLightColourForFrame.red;
        DirectionalLightColour.green = DirectionalLightColourForFrame.green;
        DirectionalLightColour.blue = DirectionalLightColourForFrame.blue;

        RpLightSetColor(pAmbient, &AmbientLightColour);
        RpLightSetColor(pDirect, &DirectionalLightColour);
    }
    else
    {
        SetAmbientAndDirectionalColours(Mult * 0.75f);
    }
}

void SetFlashyColours_Mild(float Mult)
{
    if (CTimer::GetTimeInMilliseconds() & 256)
    {
        AmbientLightColour.red = 0.65f;
        AmbientLightColour.green = 0.65f;
        AmbientLightColour.blue = 0.65f;
        DirectionalLightColour.red = DirectionalLightColourForFrame.red;
        DirectionalLightColour.green = DirectionalLightColourForFrame.green;
        DirectionalLightColour.blue = DirectionalLightColourForFrame.blue;

        RpLightSetColor(pAmbient, &AmbientLightColour);
        RpLightSetColor(pDirect, &DirectionalLightColour);
    }
    else
    {
        SetAmbientAndDirectionalColours(Mult * 0.9f);
    }
}

void SetBrightMarkerColours(float Mult)
{
    AmbientLightColour.red = 0.6f;
    AmbientLightColour.green = 0.6f;
    AmbientLightColour.blue = 0.6f;

    DirectionalLightColour.red = 1.0f;
    DirectionalLightColour.green = 1.0f;
    DirectionalLightColour.blue = 1.0f;

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

void ReSetAmbientAndDirectionalColours()
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
    RpLightSetColor(pDirect, &DirectionalLightColourForFrame);
}

void DeActivateDirectional()
{
    RpLightSetFlags(pDirect, 0);
}

void ActivateDirectional()
{
    RpLightSetFlags(pDirect, rpLIGHTLIGHTATOMICS);
}

UInt8 IndicateR[NUM_ROAD_GROUP_COLOURS] = {0, 255, 0, 0, 255, 255, 0};
UInt8 IndicateG[NUM_ROAD_GROUP_COLOURS] = {0, 0, 255, 0, 255, 0, 255};
UInt8 IndicateB[NUM_ROAD_GROUP_COLOURS] = {0, 0, 0, 255, 0, 255, 255};

void SetAmbientColoursToIndicateRoadGroup(Int32 Number)
{
    AmbientLightColour.red = IndicateR[Number % NUM_ROAD_GROUP_COLOURS] / 255.0f;
    AmbientLightColour.green = IndicateG[Number % NUM_ROAD_GROUP_COLOURS] / 255.0f;
    AmbientLightColour.blue = IndicateB[Number % NUM_ROAD_GROUP_COLOURS] / 255.0f;

    RpLightSetColor(pAmbient, &AmbientLightColour);
}

void SetFullAmbient()
{
    RpLightSetColor(pAmbient, &FullLight);
}

void SetAmbientColours()
{
    RpLightSetColor(pAmbient, &AmbientLightColourForFrame);
}

void SetAmbientColours(RwRGBAReal *pRgba)
{
    RpLightSetColor(pAmbient, pRgba);
}

void SetDirectionalColours(RwRGBAReal *pRgba)
{
    RpLightSetColor(pDirect, pRgba);
}

void SetLightColoursForPedsCarsAndObjects(float Mult)
{
    AmbientLightColour.red = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.red, Mult);
    AmbientLightColour.green = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.green, Mult);
    AmbientLightColour.blue = CMaths::MultNorm(AmbientLightColourForFrame_PedsCarsAndObjects.blue, Mult);

    DirectionalLightColour.red = CMaths::MultNorm(DirectionalLightColourForFrame.red, Mult);
    DirectionalLightColour.green = CMaths::MultNorm(DirectionalLightColourForFrame.green, Mult);
    DirectionalLightColour.blue = CMaths::MultNorm(DirectionalLightColourForFrame.blue, Mult);

    AmbientLightColour.red = CTimeCycle::m_BrightnessAddedToAmbientRed + AmbientLightColour.red;
    AmbientLightColour.green = CTimeCycle::m_BrightnessAddedToAmbientGreen + AmbientLightColour.green;
    AmbientLightColour.blue = CTimeCycle::m_BrightnessAddedToAmbientBlue + AmbientLightColour.blue;

    RpLightSetColor(pAmbient, &AmbientLightColour);
    RpLightSetColor(pDirect, &DirectionalLightColour);
}

void SetLightsForInfraredVisionHeatObjects()
{
    RpLightSetColor(pAmbient, &CPostEffects::m_fInfraredVisionHeatObjectCol);
    RpLightSetColor(pDirect, &CPostEffects::m_fInfraredVisionHeatObjectCol);
}

static RwRGBAReal originalAmbientColour;
static RwRGBAReal originalDirectionalColour;

void StoreAndSetLightsForInfraredVisionHeatObjects()
{
    originalAmbientColour = AmbientLightColour;
    originalDirectionalColour = DirectionalLightColour;

    SetLightsForInfraredVisionHeatObjects();
}

void RestoreLightsForInfraredVisionHeatObjects()
{
    RpLightSetColor(pAmbient, &originalAmbientColour);
    RpLightSetColor(pDirect, &originalDirectionalColour);
}

void SetLightsForInfraredVisionDefaultObjects()
{
    RwRGBAReal InfraredVisionFXColorDefault = {0.0f, 0.0f, 1.0f, 1.0f};

    RpLightSetColor(pAmbient, &InfraredVisionFXColorDefault);
    RpLightSetColor(pDirect, &InfraredVisionFXColorDefault);
}

void SetLightsForNightVision()
{
    RwRGBAReal NightVisionFXColor = {0.0f, 1.0f, 0.0f, 1.0f};

    RpLightSetColor(pAmbient, &NightVisionFXColor);
    RpLightSetColor(pDirect, &NightVisionFXColor);
}
