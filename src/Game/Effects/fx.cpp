#include "fx.h"
#include "fxManager.h"
#include "fxSystem.h"
#include "fxUtils.h"
#include "../Core/Camera.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Core/SurfaceTable.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Shadows.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/weather.h"
#include <stdlib.h>
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
#include "../../../port/psp/platform/psptune.h"
#endif

// how far back along this frame's move the i-th of n particles goes, as AddSparks, AddWheelSand and AddWheelDust write
// it. Its own parentheses are what AddSparks needs (#1766)
// real name unknown: named from its use in Fx_c::AddSparks, AddWheelSand and AddWheelDust (was UNK_MACRO_49F040)
#define FxStepBackFraction(i, n) (1.0f - (float)(i) / (float)(n))

// a random value from lo to hi in steps of 1/10000 (placeholder name). Android has it expanded at each use, which suggests
// a macro; the random fraction in its own brackets keeps cl from folding 0.0001f into hi - lo, as the original doesn't
#define FxRandomRange(lo, hi) ((lo) + ((rand() % 10000) * 0.0001f) * ((hi) - (lo)))

Fx_c g_fx;

// Android's (fx.cpp:20-21), the file's .data (8a6220); nothing on PC reads them
RwV3d g_windDir = {1.0f, 0.0f, 0.0f};
float g_windStrength = 1.0f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's fx.cpp has 160 of their 160 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

Fx_c::Fx_c()
{
}

Fx_c::~Fx_c()
{
}

bool8 Fx_c::Init()
{
    g_fxMan.Init();
    g_fxMan.LoadFxProject("models\\effects.fxp");

    g_fxMan.SetWindData(&CWeather::WindDir, &CWeather::Wind);

    InitStaticSystems();
    InitEntitySystems();

    m_randomizer = 0;

    return true;
}

void Fx_c::Exit()
{
    ExitEntitySystems();
    ExitStaticSystems();

    g_fxMan.Exit();
}

void Fx_c::Update(RwCamera *camPtr, float deltaTime)
{
    g_fxMan.Update(camPtr, deltaTime);
}

void Fx_c::Render(RwCamera *camPtr, bool8 doHeatHaze)
{
    g_fxMan.Render(camPtr, doHeatHaze);
}

void Fx_c::Reset()
{
    g_fxMan.DestroyAllFxSystems();
    InitStaticSystems();
}

void Fx_c::InitStaticSystems()
{
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (!pspTune.particles)
    {
        static FxSystem_c sDummyFxSys;
        m_fxSysBlood = &sDummyFxSys;
        m_fxSysBoatSplash = &sDummyFxSys;
        m_fxSysBubble = &sDummyFxSys;
        m_fxSysDebris = &sDummyFxSys;
        m_fxSysSmoke = &sDummyFxSys;
        m_fxSysGunshell = &sDummyFxSys;
        m_fxSysSand = &sDummyFxSys;
        m_fxSysSand2 = &sDummyFxSys;
        m_fxSysSmokeHuge = &sDummyFxSys;
        m_fxSysSmoke2 = &sDummyFxSys;
        m_fxSysSpark = &sDummyFxSys;
        m_fxSysSpark2 = &sDummyFxSys;
        m_fxSysSplash = &sDummyFxSys;
        m_fxSysWake = &sDummyFxSys;
        m_fxSysWaterSplash = &sDummyFxSys;
        m_fxSysWheelDirt = &sDummyFxSys;
        m_fxSysGlass = &sDummyFxSys;
        return;
    }
#endif
    RwV3d posOrigin = {0.0f, 0.0f, 0.0f};

    m_fxSysBlood = g_fxMan.CreateFxSystem("prt_blood", &posOrigin, NULL, true);
    m_fxSysBoatSplash = g_fxMan.CreateFxSystem("prt_boatsplash", &posOrigin, NULL, true);
    m_fxSysBubble = g_fxMan.CreateFxSystem("prt_bubble", &posOrigin, NULL, true);
    m_fxSysDebris = g_fxMan.CreateFxSystem("prt_cardebris", &posOrigin, NULL, true);
    m_fxSysSmoke = g_fxMan.CreateFxSystem("prt_collisionsmoke", &posOrigin, NULL, true);
    m_fxSysGunshell = g_fxMan.CreateFxSystem("prt_gunshell", &posOrigin, NULL, true);
    m_fxSysSand = g_fxMan.CreateFxSystem("prt_sand", &posOrigin, NULL, true);
    m_fxSysSand2 = g_fxMan.CreateFxSystem("prt_sand2", &posOrigin, NULL, true);
    m_fxSysSmokeHuge = g_fxMan.CreateFxSystem("prt_smoke_huge", &posOrigin, NULL, true);
    m_fxSysSmoke2 = g_fxMan.CreateFxSystem("prt_smokeII_3_expand", &posOrigin, NULL, true);
    m_fxSysSpark = g_fxMan.CreateFxSystem("prt_spark", &posOrigin, NULL, true);
    m_fxSysSpark2 = g_fxMan.CreateFxSystem("prt_spark_2", &posOrigin, NULL, true);
    m_fxSysSplash = g_fxMan.CreateFxSystem("prt_splash", &posOrigin, NULL, true);
    m_fxSysWake = g_fxMan.CreateFxSystem("prt_wake", &posOrigin, NULL, true);
    m_fxSysWaterSplash = g_fxMan.CreateFxSystem("prt_watersplash", &posOrigin, NULL, true);

    m_fxSysWheelDirt = g_fxMan.CreateFxSystem("prt_wheeldirt", &posOrigin, NULL, true);
    m_fxSysGlass = g_fxMan.CreateFxSystem("prt_glass", &posOrigin, NULL, true);
}

void Fx_c::ExitStaticSystems()
{
    g_fxMan.DestroyFxSystem(m_fxSysBlood);
    g_fxMan.DestroyFxSystem(m_fxSysBoatSplash);
    g_fxMan.DestroyFxSystem(m_fxSysBubble);
    g_fxMan.DestroyFxSystem(m_fxSysDebris);
    g_fxMan.DestroyFxSystem(m_fxSysSmoke);
    g_fxMan.DestroyFxSystem(m_fxSysGunshell);
    g_fxMan.DestroyFxSystem(m_fxSysSand);
    g_fxMan.DestroyFxSystem(m_fxSysSand2);
    g_fxMan.DestroyFxSystem(m_fxSysSmokeHuge);
    g_fxMan.DestroyFxSystem(m_fxSysSmoke2);
    g_fxMan.DestroyFxSystem(m_fxSysSpark);
    g_fxMan.DestroyFxSystem(m_fxSysSpark2);
    g_fxMan.DestroyFxSystem(m_fxSysSplash);
    g_fxMan.DestroyFxSystem(m_fxSysWake);
    g_fxMan.DestroyFxSystem(m_fxSysWaterSplash);

    g_fxMan.DestroyFxSystem(m_fxSysWheelDirt);
    g_fxMan.DestroyFxSystem(m_fxSysGlass);
}

void Fx_c::AddBlood(CVector &pos, CVector &dir, int32 num, float lightMult)
{
    if (!CLocalisation::Blood())
    {
        return;
    }

    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(0.5f, 0.0f, 0.0f, 1.0f, 0.8f, 0.0f, 0.8f);

    for (int32 j = 0; j < num; j++)
    {
        fxMults.m_size = FxRandomRange(0.7f, 1.0f);

        CVector vel = 1.5f * dir;
        vel.x += FxRandomRange(-1.0f, 1.0f);
        vel.y += FxRandomRange(-1.0f, 1.0f);
        vel.z += FxRandomRange(-1.0f, 1.0f);

        g_fx.m_fxSysBlood->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
    }

    CVector vecTemp = pos + 0.5f * dir;
    vecTemp.x += FxRandomRange(-0.1f, 0.1f);
    vecTemp.y += FxRandomRange(-0.1f, 0.1f);
    vecTemp.z += 1.0f;

    m_randomizer++;

    if ((m_randomizer & 7) == 5)
    {
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, 0.1f, 0.0f, 0.0f, -0.1f, 255, 200, 0, 0, 4.0f,
                                     FX_BLOOD_POOL_SMALL_TIME + (CGeneral::GetRandomNumber() & 4095), 1.0f);
    }
    else if ((m_randomizer & 7) == 2)
    {
        CShadows::AddPermanentShadow(SHAD_TYPE_DARK, gpBloodPoolTex, &vecTemp, 0.2f, 0.0f, 0.0f, -0.2f, 255, 200, 0, 0, 4.0f,
                                     FX_BLOOD_POOL_BIG_TIME + (CGeneral::GetRandomNumber() & 4095), 1.0f);
    }
}

void Fx_c::AddWood(CVector &pos, CVector &dir, int32 num, float lightMult)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(0.5f, 0.25f, 0.0f, 1.0f, 0.3f, 0.0f, 1.0f);

    for (int32 j = 0; j < num; j++)
    {
        fxMults.m_red = FxRandomRange(0.13f, 0.25f);
        fxMults.m_green = FxRandomRange(0.12f, 0.15f);
        fxMults.m_blue = FxRandomRange(0.04f, 0.07f);

        fxMults.m_size = FxRandomRange(0.7f, 1.0f);

        CVector vel = 4.0f * dir;
        vel.x += FxRandomRange(-2.0f, 2.0f);
        vel.y += FxRandomRange(-2.0f, 2.0f);
        vel.z += FxRandomRange(-2.0f, 2.0f);

        g_fx.m_fxSysBlood->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
    }
}

// The parentheses round d's initialiser give the original's registers
void Fx_c::AddSparks(CVector &pos, CVector &dir, float speed, int32 num, CVector vecMoveSpeed, bool8 useGravity,
                     float sparkSpread, float lifeMult)
{
    CVector vec = TheCamera.GetPosition() - pos;
    float magSqr = vec.MagnitudeSqr();
    if (magSqr > FX_FAR_CULL_DIST * FX_FAR_CULL_DIST)
    {
        return;
    }

    if (magSqr > FX_SPARKS_HALF_RATE_DIST * FX_SPARKS_HALF_RATE_DIST && (CTimer::m_FrameCounter & 1))
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, lifeMult * 0.8f);

    CVector moveVec = vecMoveSpeed * CTimer::GetTimeStep();
    float vehSpeed;

    for (int32 j = 0; j < num; j++)
    {
        float d = FxStepBackFraction(j, num);

        CVector sparkDir = dir;
        sparkDir.x += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);
        sparkDir.y += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);
        sparkDir.z += CGeneral::GetRandomNumberInRange(-sparkSpread, sparkSpread);

        CVector vel = sparkDir * speed;

        CVector pos2 = pos - moveVec * d;

        if (useGravity)
        {
            g_fx.m_fxSysSpark->AddParticle(&pos2, &vel, d * 0.05f, &fxMults,
                                           FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
        else
        {
            g_fx.m_fxSysSpark2->AddParticle(&pos2, &vel, d * 0.05f, &fxMults,
                                            FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void Fx_c::AddTyreBurst(CVector &pos, CVector &dir)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 0.12f, 0.0f, 0.1f);

    for (int32 j = 0; j < 4; j++)
    {
        g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, j * 0.05f, &fxMults,
                                        FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
    }
}

void Fx_c::AddBulletImpact(CVector &pos, CVector &dir, int32 surfaceId, int32 num, float lightMult)
{
    int32 bulletFx = g_surfaceInfos.GetBulletFx(surfaceId);

    CVector vec = TheCamera.GetPosition() - pos;
    float magSqr = vec.MagnitudeSqr();

    if (bulletFx == BULLETFX_NONE || magSqr > FX_FAR_CULL_DIST * FX_FAR_CULL_DIST)
    {
        return;
    }

    if (bulletFx == BULLETFX_SPARKS)
    {
        CVector vecMoveSpeed(0.0f, 0.0f, 0.0f);
        float sparkSpeed = 3.0f;
        g_fx.AddSparks(pos, dir, sparkSpeed, num, vecMoveSpeed, true, 0.4f, 1.0f);

        FxPrtMult_c fxMultsSmoke(1.0f, 1.0f, 1.0f, 0.15f, 0.4f, 0.0f, 0.075f);

        int32 numLoops = 2;
        if (num >= 8)
        {
            fxMultsSmoke.m_alpha *= 2.0f;
            numLoops = 1;
        }

        for (int32 i = 0; i < numLoops; i++)
        {
            g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.0f + i * 0.05f, &fxMultsSmoke,
                                            FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
        }
    }
    else if (bulletFx == BULLETFX_SAND || bulletFx == BULLETFX_DUST)
    {
        FxPrtMult_c fxMultsDust(0.81f, 0.67f, 0.57f, 0.15f, 0.4f, 0.0f, 0.3f);

        if (bulletFx == BULLETFX_DUST)
        {
            fxMultsDust.m_red = fxMultsDust.m_green = fxMultsDust.m_blue = 0.6f;
        }

        int32 numLoops = 4;
        if (num >= 8)
        {
            fxMultsDust.m_alpha *= 2.0f;
            numLoops = 2;
        }

        for (int32 i = 0; i < numLoops; i++)
        {
            CVector speed = dir * 0.3f;
            g_fx.m_fxSysSand->AddParticle(&pos, &speed, 0.0f + i * 0.05f, &fxMultsDust,
                                          FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
        }
    }
    else if (bulletFx == BULLETFX_WOOD)
    {
        g_fx.AddWood(pos, dir, num * 0.5f, 1.0f);
    }
}

void Fx_c::AddPunchImpact(CVector &pos, CVector &dir, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.4f, 0.1f, 0.0f, 0.1f);

    g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.0f, &fxMults,
                                    FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
    g_fx.m_fxSysSmoke2->AddParticle(&pos, &dir, 0.05f, &fxMults,
                                    FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
}

void Fx_c::AddDebris(CVector &pos, RwRGBA &col, float sizeScale, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    static int32 debrisId = 0;

    FxPrtMult_c fxMults;
    fxMults.m_red = col.red / 255.0f;
    fxMults.m_green = col.green / 255.0f;
    fxMults.m_blue = col.blue / 255.0f;
    fxMults.m_alpha = col.alpha / 255.0f;
    fxMults.m_size = sizeScale;
    fxMults.m_rot = FxRandomRange(0.5f, 1.0f);
    fxMults.m_life = 0.2f;

    for (int32 i = 0; i < num; i++)
    {
        CVector vel;
        vel.x = 20.0f * CGeneral::GetRandomNumberInRange(-0.25f, 0.25f);
        vel.y = 20.0f * CGeneral::GetRandomNumberInRange(-0.25f, 0.25f);
        vel.z = 20.0f * CGeneral::GetRandomNumberInRange(0.1f, 0.25f);

        g_fx.m_fxSysDebris->EnablePrim(0, false);
        g_fx.m_fxSysDebris->EnablePrim(1, false);
        g_fx.m_fxSysDebris->EnablePrim(2, false);
        g_fx.m_fxSysDebris->EnablePrim(3, false);
        g_fx.m_fxSysDebris->EnablePrim(debrisId, true);

        g_fx.m_fxSysDebris->AddParticle(&pos, &vel, 0.0f, &fxMults,
                                        FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);

        debrisId = (debrisId + 1) & 3;
    }
}

void Fx_c::AddGlass(CVector &pos, RwRGBA &col, float sizeScale, int32 num)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxPrtMult_c fxMults;
    fxMults.m_red = col.red / 255.0f;
    fxMults.m_green = col.green / 255.0f;
    fxMults.m_blue = col.blue / 255.0f;
    fxMults.m_alpha = col.alpha / 255.0f;
    fxMults.m_size = sizeScale;
    fxMults.m_rot = FxRandomRange(0.5f, 1.0f);
    fxMults.m_life = 0.2f;

    for (int32 i = 0; i < num; i++)
    {
        CVector vel;
        vel.x = 20.0f * CGeneral::GetRandomNumberInRange(-0.25f, 0.25f);
        vel.y = 20.0f * CGeneral::GetRandomNumberInRange(-0.25f, 0.25f);
        vel.z = 20.0f * CGeneral::GetRandomNumberInRange(0.1f, 0.25f);

        g_fx.m_fxSysGlass->AddParticle(&pos, &vel, 0.0f, &fxMults,
                                       FX_NO_ZROT, FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, false);
    }
}

// The alpha is written as the size below it (0.2f + ratio * 0.2f): with (ratio + 1.0f) * 0.2f cl reads bInWater after the fld
// of ratio, and Android's ternary and += give other code
void Fx_c::AddWheelSpray(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, bool8 bInWater, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (distSqr > FX_WHEEL_FAR_DIST * FX_WHEEL_FAR_DIST)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        float fSpeed = CMaths::Abs(pVeh->m_vecMoveSpeed.Magnitude());

        if (fSpeed > 0.01f || bWheelsSpinning)
        {
            FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.05f, 0.0f, 1.0f, 0.0f);

            float absGasPedal;
            float ratio;

            if (bWheelsSpinning)
            {
                ratio = 1.0f;
            }
            else
            {
                ratio = MIN(1.0f, pVeh->m_vecMoveSpeed.Magnitude() * 2.0f);
            }

            if (bInWater)
                fxMults.m_alpha = 0.2f + ratio * 0.2f;
            else
                fxMults.m_alpha = 0.15f + ratio * 0.15f;

            fxMults.m_life = 0.08f;
            fxMults.m_size = 0.2f + ratio * 0.2f;

            float variance = 10.0f + ratio * 10.0f;
            RwV3d vel = pVeh->m_vecMoveSpeed * CGeneral::GetRandomNumberInRange(30.0f - variance, 30.0f + variance);

            float particlesPerMeter = 1.0f;
            // A fix of PC's own frame-rate dependence (#4956): PC adds particlesPerMeter of this frame's travel, at
            // least one a frame, so below 25 m/s at 25 fps it's one a frame, as many a second as there are frames.
            // Here it's PC's count for a 25 fps frame, shared out by the game clock
            int32 numParticles = FxParticlesThisFrameAlong(particlesPerMeter, pVeh->m_vecMoveSpeed, pVeh->RandomSeed);

            for (int32 i = 0; i < numParticles; i++)
            {
                RwV3d pos2 = pos - pVeh->m_vecMoveSpeed / (float)numParticles * (float)i * CTimer::GetTimeStep() +
                             CVector(0.0f, 0.0f, 0.25f);
                RwV3d vel2 = vel;

                vel2.z += ratio * CGeneral::GetRandomNumberInRange(1.0f, 2.0f);

                g_fx.m_fxSysBoatSplash->AddParticle(&pos2, &vel2, 0.0f, &fxMults,
                                                    FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
            }
        }
    }
}

// grass, gravel and mud thrown up by a wheel, a 25 fps frame (#4956): PC's 3 a frame
#define WHEEL_DIRT_PARTICLES_PER_FRAME 3

void Fx_c::AddWheelGrass(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (distSqr > FX_WHEEL_FAR_DIST * FX_WHEEL_FAR_DIST)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.03f, 0.09f, 0.03f, 1.0f, 0.0f, 0.0f, 0.05f);

        // A fix of PC's own frame-rate dependence (#4956): three a frame, as many a second as there are frames
        int32 numParticles = FxParticlesThisFrame(WHEEL_DIRT_PARTICLES_PER_FRAME, pVeh->RandomSeed);
        for (int32 i = 0; i < numParticles; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults,
                                               FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void Fx_c::AddWheelGravel(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (distSqr > FX_WHEEL_FAR_DIST * FX_WHEEL_FAR_DIST)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.25f, 0.25f, 0.25f, 1.0f, 0.0f, 0.0f, 0.05f);

        // A fix of PC's own frame-rate dependence (#4956): three a frame, as many a second as there are frames
        int32 numParticles = FxParticlesThisFrame(WHEEL_DIRT_PARTICLES_PER_FRAME, pVeh->RandomSeed);
        for (int32 i = 0; i < numParticles; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults,
                                               FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void Fx_c::AddWheelMud(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    if (pVeh->pDriver != FindPlayerPed(0) && pVeh->pDriver != FindPlayerPed(1))
    {
        return;
    }

    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (distSqr > FX_WHEEL_FAR_DIST * FX_WHEEL_FAR_DIST)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }
        }
        else if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }
        }

        FxPrtMult_c fxMults(0.25f, 0.12f, 0.06f, 1.0f, 0.0f, 0.0f, 0.05f);

        // A fix of PC's own frame-rate dependence (#4956): three a frame, as many a second as there are frames
        int32 numParticles = FxParticlesThisFrame(WHEEL_DIRT_PARTICLES_PER_FRAME, pVeh->RandomSeed);
        for (int32 i = 0; i < numParticles; i++)
        {
            fxMults.m_size = CGeneral::GetRandomNumberInRange(0.03f, 0.06f);

            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * -1.5f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * -1.5f);
            vel.z = CGeneral::GetRandomNumberInRange(2.0f, 3.5f);

            RwV3d pos2 = pos;
            pos2.x += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);
            pos2.y += CGeneral::GetRandomNumberInRange(-0.2f, 0.2f);

            g_fx.m_fxSysWheelDirt->AddParticle(&pos2, &vel, 0.0f, &fxMults,
                                               FX_NO_ZROT, lightMult, FX_LIGHT_MULT_LIMIT, false);
        }
    }
}

void Fx_c::AddWheelSand(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }

            if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
            {
                if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
                {
                    return;
                }
            }
        }
        else if (GetFxQuality() == FX_QUALITY_LOW)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }

            if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
            {
                if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 7)
                {
                    return;
                }
            }
        }

        FxPrtMult_c fxMults(0.81f, 0.67f, 0.57f, 0.5f, 1.0f, 0.0f, 0.0f);

        float absGasPedal = CMaths::Abs(pVeh->m_fGasPedal);
        float ratio;

        if (bWheelsSpinning)
        {
            ratio = 1.0f;
        }
        else
        {
            ratio = MIN(1.0f, pVeh->m_vecMoveSpeed.Magnitude() * 2.0f);
        }

        fxMults.m_life = 0.1f + ratio * 0.1f;
        fxMults.m_size = 0.1f + ratio * 0.9f;

        float particlesPerMeter = 1.5f;
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            particlesPerMeter = 2.0f;
            fxMults.m_size *= 0.25f;
        }
        else if (pVeh->GetVehicleType() == VEHICLE_TYPE_BIKE || pVeh->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            particlesPerMeter = 2.0f;
            fxMults.m_size *= 0.5f;
        }
        else
        {
            fxMults.m_size *= 0.7f;
        }

        CVector moveVec = pVeh->m_vecMoveSpeed * CTimer::GetTimeStep();
        // A fix of PC's own frame-rate dependence (#4956): as AddWheelSpray's, PC's count for a 25 fps frame's travel
        // shared out by the game clock, where PC's was at least one a frame
        int32 numParticles = FxParticlesThisFrameAlong(particlesPerMeter, pVeh->m_vecMoveSpeed, pVeh->RandomSeed);

        for (int32 i = 0; i < numParticles; i++)
        {
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * absGasPedal * -40.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * absGasPedal * -40.0f);
            vel.z = CGeneral::GetRandomNumberInRange(0.2f, ratio + 0.8f);

            CVector pos2 = pos - moveVec * FxStepBackFraction(i, numParticles);

            g_fx.m_fxSysSand->AddParticle(&pos2, &vel, 0.0f, &fxMults, FX_NO_ZROT, lightMult, 0.7f, false);
        }
    }
}

void Fx_c::AddWheelDust(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult)
{
    CVehicle *pPlayerVehicle = FindPlayerVehicle();

    CVector vec = TheCamera.GetPosition() - pos;
    float distSqr = vec.MagnitudeSqr();

    if (distSqr <= FX_CULL_DIST * FX_CULL_DIST)
    {
        if (GetFxQuality() >= FX_QUALITY_MEDIUM)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 1)
            {
                return;
            }

            if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
            {
                if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
                {
                    return;
                }
            }
        }
        else if (GetFxQuality() == FX_QUALITY_LOW)
        {
            if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 3)
            {
                return;
            }

            if (distSqr > FX_WHEEL_NEAR_DIST * FX_WHEEL_NEAR_DIST || pPlayerVehicle == NULL)
            {
                if ((FX_FRAME_COUNTER + pVeh->GetModelIndex()) & 7)
                {
                    return;
                }
            }
        }

        FxPrtMult_c fxMults(0.51f, 0.44f, 0.31f, 0.5f, 1.0f, 0.0f, 0.0f);

        float absGasPedal = CMaths::Abs(pVeh->m_fGasPedal);
        float ratio;

        if (bWheelsSpinning)
        {
            ratio = 1.0f;
        }
        else
        {
            ratio = MIN(1.0f, pVeh->m_vecMoveSpeed.Magnitude() * 2.0f);
        }

        fxMults.m_life = 0.1f + ratio * 0.05f;
        fxMults.m_size = 0.1f + ratio * 0.9f;

        float particlesPerMeter = 1.5f;
        if (pVeh->GetVehicleType() == VEHICLE_TYPE_BMX)
        {
            particlesPerMeter = 2.0f;
            fxMults.m_size *= 0.25f;
        }
        else if (pVeh->GetVehicleType() == VEHICLE_TYPE_BIKE || pVeh->GetVehicleType() == VEHICLE_TYPE_QUADBIKE)
        {
            particlesPerMeter = 2.0f;
            fxMults.m_size *= 0.5f;
        }
        else
        {
            fxMults.m_size *= 0.7f;
        }

        CVector moveVec = pVeh->m_vecMoveSpeed * CTimer::GetTimeStep();
        // A fix of PC's own frame-rate dependence (#4956): as AddWheelSpray's, PC's count for a 25 fps frame's travel
        // shared out by the game clock, where PC's was at least one a frame
        int32 numParticles = FxParticlesThisFrameAlong(particlesPerMeter, pVeh->m_vecMoveSpeed, pVeh->RandomSeed);

        for (int32 i = 0; i < numParticles; i++)
        {
            RwV3d vel;
            vel.x = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.x * absGasPedal * -40.0f);
            vel.y = CGeneral::GetRandomNumberInRange(0.0f, pVeh->m_vecMoveSpeed.y * absGasPedal * -40.0f);
            vel.z = CGeneral::GetRandomNumberInRange(0.2f, ratio + 0.8f);

            CVector pos2 = pos - moveVec * FxStepBackFraction(i, numParticles);

            g_fx.m_fxSysSand->AddParticle(&pos2, &vel, 0.0f, &fxMults, FX_NO_ZROT, lightMult, 0.7f, false);
        }
    }
}

void Fx_c::TriggerWaterHydrant(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_hydrant", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

// Android passes CVector(offset) to Multiply3x3, sets pMatrix before zeroing offset and frees pAimMat inside the if (pMatrix);
// each of the three gives other registers or jumps
void Fx_c::TriggerGunshot(CEntity *pEntity, CVector &pos, CVector &dir, bool bDoFlash)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    RwV3d offset;
    RwMatrix *pMatrix;
    RwMatrix *pAimMat = NULL;

    if (pEntity)
    {
        offset = pos - pEntity->GetPosition();
        offset = Multiply3x3(offset, pEntity->GetMatrix());
        pMatrix = pEntity->GetRwMatrix();
    }
    else
    {
        pAimMat = g_fxMan.FxRwMatrixCreate();
        CreateMatFromVec(pAimMat, &pos, &dir);
        offset.x = offset.y = offset.z = 0.0f;
        pMatrix = pAimMat;
    }

    FxSystem_c *fxSysPtr;

    if (pMatrix)
    {
        if (bDoFlash)
        {
            fxSysPtr = g_fxMan.CreateFxSystem("gunflash", &offset, pMatrix, false);
            if (fxSysPtr)
            {
                if (pEntity == NULL)
                {
                    fxSysPtr->CopyParentMatrix();
                }

                fxSysPtr->PlayAndKill();
            }
        }

        fxSysPtr = g_fxMan.CreateFxSystem("gunsmoke", &offset, pMatrix, false);
        if (fxSysPtr)
        {
            if (pEntity == NULL)
            {
                fxSysPtr->CopyParentMatrix();
            }

            fxSysPtr->PlayAndKill();
        }
    }

    if (pAimMat)
    {
        g_fxMan.FxRwMatrixDestroy(pAimMat);
    }
}

void Fx_c::TriggerTankFire(CVector &pos, CVector &dir)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    RwMatrix *pAimMat = g_fxMan.FxRwMatrixCreate();
    CreateMatFromVec(pAimMat, &pos, &dir);

    RwV3d offset = {0.0f, 0.0f, 0.0f};

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("tank_fire", &offset, pAimMat, false);
    if (fxSysPtr)
    {
        fxSysPtr->CopyParentMatrix();
        fxSysPtr->PlayAndKill();
    }

    g_fxMan.FxRwMatrixDestroy(pAimMat);
}

void Fx_c::TriggerWaterSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splash_big", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::TriggerBulletSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splash", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::TriggerFootSplash(CVector &pos)
{
    CVector vec = TheCamera.GetPosition() - pos;
    if (vec.MagnitudeSqr() > FX_CULL_DIST * FX_CULL_DIST)
    {
        return;
    }

    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem("water_splsh_sml", &pos, NULL, false);
    if (fxSysPtr)
    {
        fxSysPtr->PlayAndKill();
    }
}

void Fx_c::CreateMatFromVec(RwMatrix *resMat, CVector *pos, CVector *dir)
{
    RwV3d randVec;
    randVec.x = 0.0f;
    randVec.y = 0.0f;
    randVec.z = -1.0f;

    RwMatrixSetIdentityMacro(resMat);
    resMat->pos = *pos;
    resMat->up.x = dir->x;
    resMat->up.y = dir->y;
    resMat->up.z = dir->z;
    RwV3dNormalize(&resMat->up, &resMat->up);
    RwV3dCrossProduct(&resMat->right, &randVec, &resMat->up);
    RwV3dCrossProduct(&resMat->at, &resMat->right, &resMat->up);
    RwMatrixUpdate(resMat);
}

void Fx_c::SetFxQuality(FxQuality_e fxQuality)
{
    m_fxQuality = fxQuality;
}

FxQuality_e Fx_c::GetFxQuality()
{
    return m_fxQuality;
}

// this frame's share of PC's countPerFrame a 25 fps frame (fx.h, #4956): one particle each time the game clock passes
// a step of FX_FRAME_MS / countPerFrame, so a 40 ms frame gets countPerFrame, as PC at 25 fps, and the count a second
// stays 25 fps's at every rate (a 4 ms frame gets one on every tenth frame or so). The steps are offset by ownerKey, so
// emitters don't all add theirs on the same frame
int32 FxParticlesThisFrame(int32 countPerFrame, uint32 ownerKey)
{
    // (#4427, wrapA) Counted from the previous time's place in its FX_FRAME_MS step and the frame's signed time, the
    // same count: the two times' own products differed by about countPerFrame * 2^32 / 40 on the frame the clock
    // wrapped at 2^32 ms (49.7 days, which a save carries on), and as an int32 that could be about 100 million
    // particles, a frozen frame
    // (#4427, detA) The offset came from the owner's address (pOwner >> 4), so where the heap or .bss sat decided on
    // which frames the particles came, and with them the rand() numbers their fx systems take: two builds of the same
    // source, or two launches with ASLR, played differently. It comes from a number of the owner's own now (fx.h)
    // (#4956, tidyA) Some of those numbers are slots (an explosion's, an emitter particle's), one after another, and as
    // offsets of 0, 1, 2... ms they put the owners' steps on the same frames: at 144 or 240 fps the busiest frame had 2
    // to 4 times the particles the addresses gave. The key is spread over the step by Fibonacci hashing (times 2^32 /
    // the golden ratio, then the product's top bits scaled to FX_FRAME_MS), so keys 0 to 7 land 0, 24, 9, 34, 18, 3, 28
    // and 13 ms in. Still a number of the key's alone; the count a second is the same for any offset
    UInt32 offset = (UInt32)(((UInt64)(ownerKey * 2654435769u) * FX_FRAME_MS) >> 32);
    Int64 phase = (CTimer::GetPreviousTimeInMilliseconds() + offset) % FX_FRAME_MS;
    Int64 elapsed = CTimer::GetTimeSince(CTimer::GetPreviousTimeInMilliseconds());
    return (int32)((phase + elapsed) * countPerFrame / FX_FRAME_MS - phase * countPerFrame / FX_FRAME_MS);
}

// the frame counter as it would be at 25 fps (#4956): the 25 fps frames of the game clock. The emitters' tests of one
// frame in two, four or eight (PC's CTimer::m_FrameCounter + the model) thin them out by so many frames, more of them
// a second at a high frame rate, and at a steady rate they'd catch FxParticlesThisFrame's frames always or never
uint32 FxFrameCounter()
{
    return CTimer::GetTimeInMilliseconds() / FX_FRAME_MS;
}

// this frame's share of PC's particlesPerMeter along a frame's travel, at least one a frame (#4956): PC's count for a
// 25 fps frame's travel (FX_FRAME_TIME_STEP of moveSpeed), shared out as above
int32 FxParticlesThisFrameAlong(float particlesPerMeter, const CVector &moveSpeed, uint32 ownerKey)
{
    return FxParticlesThisFrame(MAX(1, (int32)(particlesPerMeter * moveSpeed.Magnitude() * FX_FRAME_TIME_STEP)),
                                ownerKey);
}

void Fx_c::InitEntitySystems()
{
}

void Fx_c::ExitEntitySystems()
{
    FxEntitySystem_c *fxEntityPtr = (FxEntitySystem_c *)m_entityFxList.GetHead();
    while (fxEntityPtr)
    {
        FxEntitySystem_c *fxEntityPtrNext = (FxEntitySystem_c *)m_entityFxList.GetNext(fxEntityPtr);

        m_entityFxList.RemoveItem(fxEntityPtr);

        g_fxMan.DestroyFxSystem(fxEntityPtr->pFxSys);
        delete fxEntityPtr;

        fxEntityPtr = fxEntityPtrNext;
    }
}

void Fx_c::CreateEntityFx(CEntity *pEntity, char *bpName, RwV3d *offsetPos, RwMatrix *parentMat)
{
    FxSystem_c *fxSysPtr = g_fxMan.CreateFxSystem(bpName, offsetPos, parentMat, true);

    if (fxSysPtr)
    {
        FxEntitySystem_c *fxEntitySysPtr = new FxEntitySystem_c;

        fxEntitySysPtr->pFxSys = fxSysPtr;
        fxEntitySysPtr->pEntity = pEntity;

        m_entityFxList.AddItem(fxEntitySysPtr);

        fxEntitySysPtr->pFxSys->Play();
    }
}

void Fx_c::DestroyEntityFx(CEntity *pEntity)
{
    FxEntitySystem_c *fxEntityPtr = (FxEntitySystem_c *)m_entityFxList.GetHead();
    while (fxEntityPtr)
    {
        FxEntitySystem_c *fxEntityPtrNext = (FxEntitySystem_c *)m_entityFxList.GetNext(fxEntityPtr);

        if (fxEntityPtr->pEntity == pEntity)
        {
            m_entityFxList.RemoveItem(fxEntityPtr);

            fxEntityPtr->pFxSys->Kill();
            delete fxEntityPtr;
        }

        fxEntityPtr = fxEntityPtrNext;
    }
}
