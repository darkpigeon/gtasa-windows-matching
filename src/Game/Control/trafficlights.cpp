#include "trafficlights.h"
#include "cheat.h"
#include "gamelogic.h"
#include "pathfind.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before Vehicle.h's handlingMgr.h constants (84b450)
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/General.h"
#include "../Core/ModelIndices.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Vehicles/Vehicle.h"
#include "../Core/TimeCycle.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/weather.h"

#define LIGHT_GREEN 0
#define LIGHT_YELLOW 1
#define LIGHT_RED 2
#define LIGHT_OFF 3

#define DIR_NORTH_SOUTH 1
#define DIR_WEST_EAST 2

// real names unknown: named as Android's trafficlights.h:11-18, which marks them its own, from their use in
// CTrafficLights::LightForCars1/LightForCars2/LightForPeds and the _Visual riot blink (were 2, 16384, 5000, 6000,
// 11000, 12000, 1000 and 1024). The phase ends are in the divided timer, not milliseconds
#define CYCLE_TIMER_DIVISOR 2
#define CYCLE_LENGTH 16384
#define CARS1_GREEN_END 5000
#define CARS1_YELLOW_END 6000
#define CARS2_GREEN_END 11000
#define CARS2_YELLOW_END 12000
#define PED_YELLOW_DURATION 1000
#define RIOT_BLINK_INTERVAL_MS 1024

UInt8 aTrafficLightColoursR[3] = {0, 255, 255};
UInt8 aTrafficLightColoursG[3] = {255, 128, 0};
UInt8 aTrafficLightColoursB[3] = {0, 0, 0};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's trafficlights.cpp has 21 of their 21 values as literals too, and no
// name is known for them, so they stay numbers (#4452).

bool DoesLineSegmentIntersect(float A1X, float A1Y, float A2X, float A2Y, float B1X, float B1Y, float B2X, float B2Y)
{
    if (((A2X - A1X) * (B1Y - A1Y) - (A2Y - A1Y) * (B1X - A1X)) *
            ((A2X - A1X) * (B2Y - A1Y) - (A2Y - A1Y) * (B2X - A1X)) >
        0.0f)
        return false;
    if (((B2X - B1X) * (A1Y - B1Y) - (B2Y - B1Y) * (A1X - B1X)) *
            ((B2X - B1X) * (A2Y - B1Y) - (B2Y - B1Y) * (A2X - B1X)) >
        0.0f)
        return false;
    return true;
}

UInt8 CTrafficLights::ShouldCarStopForLight(CVehicle *pCar, bool bDontCheckLights)
{
    float Offset;

    if (pCar->GetVehicleAppearance() == APR_HELI || pCar->GetVehicleAppearance() == APR_PLANE)
        return false;

    if (!pCar->AutoPilot.OldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.OldLink))
    {
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.OldLink);
        if (pLink->TrafficLightsCycle)
        {
            if ((!pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 == pCar->AutoPilot.OldNode) &&
                (pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 != pCar->AutoPilot.OldNode))
            {
                if (!bDontCheckLights &&
                    (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                    (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                    return false;

                Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                         (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                if (pCar->AutoPilot.InvertDirOldLink == -1)
                {
                    if (Offset > 0.0f && Offset < TRAFFIC_LIGHT_STOP_DIST)
                        return true;
                }
                else
                {
                    if (Offset < 0.0f && Offset > -TRAFFIC_LIGHT_STOP_DIST)
                        return true;
                }
            }
        }
    }

    if (!pCar->AutoPilot.NewLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.NewLink))
    {
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.NewLink);
        if (pLink->TrafficLightsCycle)
        {
            if ((!pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 == pCar->AutoPilot.NewNode) &&
                (pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 != pCar->AutoPilot.NewNode))
            {
                if (!bDontCheckLights &&
                    (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                    (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                    return false;

                Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                         (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                if (pCar->AutoPilot.InvertDirNewLink == -1)
                {
                    if (Offset > 0.0f && Offset < TRAFFIC_LIGHT_STOP_DIST)
                        return true;
                }
                else
                {
                    if (Offset < 0.0f && Offset > -TRAFFIC_LIGHT_STOP_DIST)
                        return true;
                }
            }
        }
    }

    if (!pCar->AutoPilot.VeryOldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.VeryOldLink))
    {
        CCarPathLink *pLink = ThePaths.FindLinkPointer(pCar->AutoPilot.VeryOldLink);
        if (pCar->GetStatus() == STATUS_PHYSICS && pLink->TrafficLightsCycle)
        {
            if ((!pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 == pCar->AutoPilot.VeryOldNode) &&
                (pLink->TrafficLightsNode1HasMoreNeighbours || pLink->Node1 != pCar->AutoPilot.VeryOldNode))
            {
                if (!bDontCheckLights &&
                    (pLink->TrafficLightsCycle != DIR_NORTH_SOUTH || LightForCars1() == LIGHT_GREEN) &&
                    (pLink->TrafficLightsCycle != DIR_WEST_EAST || LightForCars2() == LIGHT_GREEN))
                    return false;

                Offset = (pCar->GetPosition().x - pLink->GetCoorsX()) * DIRB_TO_FLT(pLink->DirXb) +
                         (pCar->GetPosition().y - pLink->GetCoorsY()) * DIRB_TO_FLT(pLink->DirYb);
                if (pCar->AutoPilot.InvertDirVeryOldLink == -1)
                {
                    if (Offset > 0.0f && Offset < TRAFFIC_LIGHT_STOP_DIST_LEFT_LINK)
                        return true;
                }
                else
                {
                    if (Offset < 0.0f && Offset > -TRAFFIC_LIGHT_STOP_DIST_LEFT_LINK)
                        return true;
                }
            }
        }
    }

    return false;
}

UInt8 CTrafficLights::LightForCars1()
{
    UInt32 Time;

    if (CGameLogic::LaRiotsActiveHere())
        return LIGHT_GREEN;
    if (CCheat::IsCheatActive(CCheat::TRAFFICLIGHTS_CHEAT))
        return LIGHT_GREEN;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS1_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

UInt8 CTrafficLights::LightForCars2()
{
    UInt32 Time;

    if (CGameLogic::LaRiotsActiveHere())
        return LIGHT_GREEN;
    if (CCheat::IsCheatActive(CCheat::TRAFFICLIGHTS_CHEAT))
        return LIGHT_GREEN;

    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);
    if (Time < CARS1_YELLOW_END)
        return LIGHT_RED;
    if (Time < CARS2_GREEN_END)
        return LIGHT_GREEN;
    if (Time < CARS2_YELLOW_END)
        return LIGHT_YELLOW;
    return LIGHT_RED;
}

UInt8 CTrafficLights::LightForCars1_Visual()
{
    if (CGameLogic::LaRiotsActiveHere())
    {
        if ((CTimer::GetTimeInMilliseconds() / RIOT_BLINK_INTERVAL_MS) & 1)
            return LIGHT_OFF;
        return LIGHT_YELLOW;
    }
    return LightForCars1();
}

UInt8 CTrafficLights::LightForCars2_Visual()
{
    if (CGameLogic::LaRiotsActiveHere())
    {
        if ((CTimer::GetTimeInMilliseconds() / RIOT_BLINK_INTERVAL_MS) & 1)
            return LIGHT_OFF;
        return LIGHT_YELLOW;
    }
    return LightForCars2();
}

UInt8 CTrafficLights::LightForPeds()
{
    UInt32 Time;
    Time = (CTimer::GetTimeInMilliseconds() / CYCLE_TIMER_DIVISOR) & (CYCLE_LENGTH - 1);

    if (Time < CARS2_YELLOW_END)
        return LIGHT_RED;
    if (Time < CYCLE_LENGTH - PED_YELLOW_DURATION)
        return LIGHT_GREEN;
    return LIGHT_YELLOW;
}

// Android's without its MobileSettings test. What the asm shows besides: the facing test is a bool xor, all three point
// light colours are MAX(50, c), lightMult is a static (8a621c, in this file's data), and the
// walk sign is an if chain on an int: a switch gives each case's temporaries slots of their own (0x60 more frame)
void CTrafficLights::DisplayActualLight(CEntity *pEntity)
{
    UInt32 LightState;
    Int32 BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN;

    if (pEntity->GetMatrix().GetUp().z < TRAFFIC_LIGHT_MIN_UP_Z)
        return;
    if (pEntity->m_nFlags.bRenderDamaged)
        return;

    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_3 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 ||
        pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_GAY ||
        pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_MIAMI)
        BrightLightBase = CBrightLight::TRAFFICLIGHT_GREEN_SMALL;

    if (FindTrafficLightType(pEntity) == DIR_NORTH_SOUTH)
        LightState = LightForCars1_Visual();
    else
        LightState = LightForCars2_Visual();

    CBaseModelInfo *pBaseModel;
    pBaseModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    UInt32 ThisLight;
    bool bObjectOrientationToCam =
        DotProduct(TheCamera.GetMatrix().GetForward(), pEntity->GetMatrix().GetForward()) > 0.0f;
    Int32 NumEffects = pBaseModel->GetNum2dEffects();
    CVector CentralCoors(0.0f, 0.0f, 0.0f);

    for (Int32 C = 0; C < NumEffects; C++)
    {
        C2dEffect *pEffect = pBaseModel->Get2dEffect(C);

        if (pEffect->m_type == ET_LIGHT)
        {
            CVector LightCoors = pEntity->GetMatrix() * pEffect->m_posn;
            CentralCoors += LightCoors;

            if (pEffect->attr.l.m_colour.red > TRAFFIC_LIGHT_RED_MIN_RED)
            {
                if (pEffect->attr.l.m_colour.green > TRAFFIC_LIGHT_YELLOW_MIN_GREEN)
                    ThisLight = LIGHT_YELLOW;
                else
                    ThisLight = LIGHT_RED;
            }
            else
                ThisLight = LIGHT_GREEN;

            bool bFacingCam = pEffect->m_posn.y > 0.0f;
            if (bFacingCam ^ bObjectOrientationToCam)
            {
                if (ThisLight == LightState)
                {
                    CCoronas::RegisterCorona(
                        (u_native)pEntity + C, NULL,
                        aTrafficLightColoursR[ThisLight] *
                            (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS),
                        aTrafficLightColoursG[ThisLight] *
                            (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS),
                        aTrafficLightColoursB[ThisLight] *
                            (CTimeCycle::GetSpriteBrightness() * TRAFFIC_LIGHT_CORONA_BRIGHTNESS),
                        255, LightCoors, CTimeCycle::GetSpriteSize() * TRAFFIC_LIGHT_CORONA_SIZE_MULT,
                        TRAFFIC_LIGHT_CORONA_RANGE, CCoronas::CORONATYPE_SHINYSTAR,
                        CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF, false, 0.0f, false,
                        CORONA_DEFAULT_PULL_TOWARDS_CAM, false, CORONA_DEFAULT_FADE_SPEED, false, false);
                    CBrightLights::RegisterOne(LightCoors, pEntity->GetMatrix().GetUp(),
                                               pEntity->GetMatrix().GetRight(), CVector(0.0f, 0.0f, 0.0f),
                                               LightState + BrightLightBase, 0, 0, 0);
                }
            }
        }
    }

    if (NumEffects)
    {
        CentralCoors /= NumEffects;

        if (LightState < LIGHT_OFF)
        {
            if (CWeather::TrafficLightsBrightness > TRAFFIC_LIGHT_POINTLIGHT_MIN_BRIGHTNESS)
            {
                static float lightMult = 0.4f / 255.0f;
                CPointLights::AddLight(
                    CPointLights::PLTYPE_POINTLIGHT, CentralCoors, CVector(0.0f, 0.0f, 0.0f),
                    TRAFFIC_LIGHT_POINTLIGHT_RANGE,
                    lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursR[LightState]),
                    lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursG[LightState]),
                    lightMult * MAX(TRAFFIC_LIGHT_POINTLIGHT_MIN_COLOUR, aTrafficLightColoursB[LightState]),
                    CPointLights::FOGEFF_ON, true, NULL);
            }

            if (CWeather::TrafficLightsBrightness > TRAFFIC_LIGHT_SHADOW_MIN_BRIGHTNESS)
            {
                CShadows::StoreStaticShadow(
                    (u_native)pEntity, SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &CentralCoors,
                    TRAFFIC_LIGHT_SHADOW_SIZE, 0.0f, 0.0f, -TRAFFIC_LIGHT_SHADOW_SIZE, TRAFFIC_LIGHT_SHADOW_INTENSITY,
                    aTrafficLightColoursR[LightState] * CWeather::TrafficLightsBrightness *
                        CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    aTrafficLightColoursG[LightState] * CWeather::TrafficLightsBrightness *
                        CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    aTrafficLightColoursB[LightState] * CWeather::TrafficLightsBrightness *
                        CTimeCycle::GetLightsOnGroundBrightness() / TRAFFIC_LIGHT_SHADOW_COLOUR_DIV,
                    TRAFFIC_LIGHT_SHADOW_DEPTH, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
            }
        }
    }

    CVector V1, V2;
    bool bPedLights = false;

    if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_4 || pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_GAY)
    {
        V1 = CVector(-0.141f, -0.157f, 1.607f);
        V2 = CVector(0.189f, -0.157f, 1.848f);
        bPedLights = true;
    }
    else if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS_5)
    {
        static CVector tV1(-0.044f, -0.261f, 1.561f);
        static CVector tV2(0.222f, -0.261f, 1.867f);
        V1 = tV1;
        V2 = tV2;
        bPedLights = true;
    }
    else if (pEntity->GetModelIndex() == MI_TRAFFICLIGHTS)
    {
        static CVector ttV1(2.673f, 1.262f, -0.539f);
        static CVector ttV2(2.673f, 0.713f, -0.127f);
        V1 = ttV1;
        V2 = ttV2;
        bPedLights = true;
    }

    if (bPedLights)
    {
        // libGTASA's rows put the inlined LightForPeds on 719 and the test on 720:7 (an `if (` at this depth), where a
        // switch puts both on its one line (r15c, Android's text); its DWARF has no new local, so the result goes to a
        // function-scope one (T: ThisLight gives the same bytes and the same DWARF; Android's switch is 880 bytes off).
        // bPedLights starts false (its DIE is const 0, Android's true gives const 1), and the flash test is an early
        // return at the else block's depth (733:8), followed by green's draw (734:4)
        LightState = LightForPeds();
        if (LightState == LIGHT_RED)
        {
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector(V1.x, V1.y, V2.z),
                                     pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V2.z),
                                     pEntity->GetMatrix() * CVector(V1.x, V1.y, V1.z),
                                     pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V1.z),
                                     0.5f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.0f, 1.0f, CShinyText::HANDMAN, 255, 0, 0,
                                     TRAFFIC_LIGHT_PED_SIGN_RANGE);
        }
        else
        {
            // yellow: the walk sign flashes, drawn as green's every other 256 ms
            if (LightState != LIGHT_GREEN && !(CTimer::GetTimeInMilliseconds() & TRAFFIC_LIGHT_PED_FLASH_BIT))
                return;
            CShinyTexts::RegisterOne(pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V2.z),
                                     pEntity->GetMatrix() * CVector(V2.x, V2.y, V2.z),
                                     pEntity->GetMatrix() * CVector((V1.x + V2.x) * 0.5f, (V1.y + V2.y) * 0.5f, V1.z),
                                     pEntity->GetMatrix() * CVector(V2.x, V2.y, V1.z), 1.0f, 0.0f, 0.5f, 0.0f, 1.0f,
                                     1.0f, 0.5f, 1.0f, CShinyText::HANDMAN, 255, 255, 255,
                                     TRAFFIC_LIGHT_PED_SIGN_RANGE);
        }
    }
}

bool CTrafficLights::ShouldCarStopForBridge(CVehicle *pCar)
{
    if (pCar->GetVehicleAppearance() == APR_HELI || pCar->GetVehicleAppearance() == APR_PLANE)
        return false;

    if (!pCar->AutoPilot.NewLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.NewLink) &&
        !pCar->AutoPilot.OldLink.IsEmpty() && ThePaths.IsRegionLoaded(pCar->AutoPilot.OldLink))
    {
        if (ThePaths.FindLinkPointer(pCar->AutoPilot.NewLink)->BridgeLights &&
            !ThePaths.FindLinkPointer(pCar->AutoPilot.OldLink)->BridgeLights)
            return true;
    }
    return false;
}

Int32 CTrafficLights::FindTrafficLightTypeFromOrientation(float Orientation)
{
    if ((Orientation > TRAFFIC_LIGHT_NS_MIN_ANGLE1 && Orientation < TRAFFIC_LIGHT_NS_MAX_ANGLE1) ||
        (Orientation > TRAFFIC_LIGHT_NS_MIN_ANGLE2 && Orientation < TRAFFIC_LIGHT_NS_MAX_ANGLE2))
        return DIR_NORTH_SOUTH;
    return DIR_WEST_EAST;
}

float CTrafficLights::FindOrientationForTrafficLightType(CEntity *pEntity)
{
    return ((180.0f / PI) *
            (CGeneral::GetATanOfXY(pEntity->GetMatrix().GetForward().x, pEntity->GetMatrix().GetForward().y)));
}

Int32 CTrafficLights::FindTrafficLightType(CEntity *pEntity)
{
    return FindTrafficLightTypeFromOrientation(FindOrientationForTrafficLightType(pEntity));
}

bool CTrafficLights::IsMITrafficLight(Int32 MI)
{
    if (MI == MI_TRAFFICLIGHTS || MI == MI_TRAFFICLIGHTS_VERTICAL || MI == MI_TRAFFICLIGHTS_MIAMI ||
        MI == MI_TRAFFICLIGHTS_VEGAS || MI == MI_TRAFFICLIGHTS_TWOVERTICAL || MI == MI_TRAFFICLIGHTS_3 ||
        MI == MI_TRAFFICLIGHTS_4 || MI == MI_TRAFFICLIGHTS_GAY || MI == MI_TRAFFICLIGHTS_5)
        return true;
    return false;
}
