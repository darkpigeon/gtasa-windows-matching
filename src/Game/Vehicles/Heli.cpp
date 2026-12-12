// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c1c974); the original's .rdata has its
// MAX_HORIZ_MOUSE_ACCEL ahead of handlingMgr.h's 3.6f and 50.0f (871668) too
#include "../Core/Camera.h"
#include <new>
#include "Heli.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Collision/Collision.h"
#include "../Control/carctrl.h"
#include "../Control/darkel.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/ropes.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/windmodifiers.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskEmergencyServices.h"
#include "../Task/TaskGoTo.h"
#include "../Weapons/explosion.h"
#include "WaterLevel.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/Sprite.h"
#include "../Core/ModelIds.h"

#include "../Weapons/Weapon.h"

// the plain ones the other way round from the original's .bss (c1c960-c1c974): the precompiled header lays out the
// last defined first. bHeliControlsCheat (c1c970) follows NumberOfSearchLights (c1c96c), which Heli.h's inline
// GetNumberOfHeliSearchLights touches first, with its zero initialiser. Android defines it with none: class K, a zero
// initialiser the original's .bss layout requires (maintainer, 2026-11-20 on #3296)
bool CHeli::bHeliControlsCheat = false;
UInt32 CHeli::NumberOfSearchLights;
CHeli *CHeli::pHelis[NUM_RANDOM_HELIS];
UInt32 CHeli::TestForNewRandomHelisTimer;
HeliSearchLight CHeli::HeliSearchLights[MAX_HELI_SEARCHLIGHTS];
// Android's, here (its Heli.cpp:59). cl folds its constructor into a value, and a file's folded objects come after
// its plain .data: bPoliceHelisAllowed, fRotRamp, then this (8d3394)
CVector CAutomobile::vecHunterGunPos(0.0f, 4.8f, -1.3f);
bool CHeli::bPoliceHelisAllowed = true;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Heli.cpp has 69 of their 69 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: the police chatter's 4.5 s plus a random 4 s, the speech cases, the firing
// rate and target distances, random jitters (& 255 - 128), the 3 s at a smaller removal range and the rotor blur's 82
// vertex alphas

CHeli::CHeli(int nModelIndex, UInt8 CreatedBy) : CAutomobile(nModelIndex, CreatedBy, true)
{
    m_vehicleType = VEHICLE_TYPE_HELI;

    m_fYawControl = 0.0f;
    m_fPitchControl = 0.0f;
    m_fRollControl = 0.0f;
    m_fThrottleControl = 0.0f;
    m_fEngineSpeed = 0.0f;
    m_fMainRotorAngle = 0.0f;
    m_fRearRotorAngle = 0.0f;

    m_MinHeightAboveTerrain = HELI_DEFAULT_FLIGHT_HEIGHT;
    m_LowestFlightHeight = HELI_DEFAULT_FLIGHT_HEIGHT;
    m_DesiredHeight = HELI_DEFAULT_FLIGHT_HEIGHT;
    m_FlightDirection = 0.0f;

    m_nHeliFlags.bStopFlyingForAWhile = false;
    m_nHeliFlags.bUseSearchLightOnTarget = false;
    m_LightBrightness = 0.0f;

    m_nPhysicalFlags.bFlyer = true;

    if (nModelIndex == MODEL_HUNTER)
    {
        Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_INTACT);
        Door[FRONT_LEFT_DOOR].Init(PI * 0.3f, 0.0f, DOOR_DIRN_NEG_X, DOOR_AXIS_Y, DOOR_FLAG_LATCHES);
    }

    m_nSwatOnBoard = NUM_HELI_SWAT_ROPES;

    for (Int32 C = 0; C < NUM_HELI_SWAT_ROPES; C++)
        m_SwatRopeActive[C] = false;

    m_LastSearchLightSample = CTimer::GetTimeInMilliseconds();

    // libGTASA: the loop's counter is declared on line 109 and the body's first row (111) is m_OldSearchLightX's store
    // at the line's start: a braced body, X first
    for (int32 C = 0; C < NUM_HELI_SEARCHLIGHT_SAMPLES; C++)
    {
        m_OldSearchLightX[C] = 0.0f;
        m_OldSearchLightY[C] = 0.0f;
    }

    m_LastTimeSearchLightWasTooFarAwayToShoot = 0;
    m_nNextTalkTimer = CTimer::GetTimeInMilliseconds();

    m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;

    AutoPilot.TargetReachedDist = 10;

    m_GunflashFxPtrs = NULL;
    m_FiringRateMultiplier = 16;

    m_bStopFlyingForAWhile = false;

    m_bSearchLightOn = false;

    m_crashAndBurnTurnSpeed = CGeneral::GetRandomNumberInRange(2.0f, 8.0f);
}

CHeli::~CHeli()
{
    if (m_GunflashFxPtrs)
    {
        for (int32 i = 0; i < GetPlaneNumGuns(); i++)
        {
            if (m_GunflashFxPtrs[i])
            {
                m_GunflashFxPtrs[i]->Kill();
                g_fxMan.DestroyFxSystem(m_GunflashFxPtrs[i]);
            }
        }

        delete[] m_GunflashFxPtrs;
        m_GunflashFxPtrs = NULL;
    }

    m_VehicleAudioEntity.Terminate();
}

// The original's case 0 to 2 and no default are from its jump table. TWEAK_HELI_FIRE_PAUSE is Android's static: the
// original compares with a writable 0.15f in .data (8d33a4).
// bWanted holds the wanted-level test ahead of the police-helicopter speech: with the test written in place, the
// search light's m_SearchLightY sums its two products the other way round. It replaces FAKEMATCH #2518's five
// incremented unused locals (pad2, 2026-11-24). The search light's two sums are written as libGTASA's columns have
// them (277/278: `=` 19, `*` 42, `+` 51, `*` 74, `-` 82, which is `m_OldSearchLightX[1] * Interp +
// m_OldSearchLightX[2] * (1.0f - Interp)`); cl gives the same bytes for either operand order. The DWARF's locals are
// all the text's (TargetSpeed has no location; `num` is GetRandomNumberInRange's). (tagm, 2026-11-16)
// pSearchLightTarget is declared in the search light's block, as the DWARF scopes it (210); same bytes. The flags'
// const-0 ranges start at +0x70, ahead of the block, so they keep their `= false` initialisers.
void CHeli::ProcessControl()
{
    CAutomobile::ProcessControl();

    if (!m_nVehicleFlags.bEngineOn)
    {
        if (m_fxSysHeliDust)
        {
            m_fxSysHeliDust->Kill();
            m_fxSysHeliDust = NULL;
            m_heliDustRatio = 0.0f;
        }
    }

    int32 playerId = 0;
    if (pDriver && pDriver->GetPedType() == PEDTYPE_PLAYER2)
        playerId = 1;

    CPad *pPad = CPad::GetPad(playerId);

    if (pPad->HornJustDown())
        m_bSearchLightOn = !m_bSearchLightOn;

    bool bDoSearchLight = false;
    bool bFireSearchLightGun = false;

    if (!m_nPhysicalFlags.bRenderScorched && !CCullZones::PlayerNoRain())
    {
        CPhysical *pSearchLightTarget;

        if (AutoPilot.Mission == CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR &&
            !(FindPlayerVehicle() && (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_HELI ||
                                               FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_PLANE)))
        {
            bDoSearchLight = true;
            bFireSearchLightGun = true;
            pSearchLightTarget = (CPhysical *)FindPlayerEntity();
        }
        else if (AutoPilot.Mission == CAutoPilot::MISSION_HELI_FOLLOW_ENTITY && AutoPilot.pTargetEntity && m_nHeliFlags.bUseSearchLightOnTarget)
        {
            bDoSearchLight = true;
            bFireSearchLightGun = false;
            pSearchLightTarget = (CPhysical *)AutoPilot.pTargetEntity;
        }
        else if (GetStatus() == STATUS_PLAYER && GetModelIndex() == MODEL_POLMAV && m_bSearchLightOn)
        {
            bDoSearchLight = true;
            bFireSearchLightGun = false;
            pSearchLightTarget = NULL;
        }

        if (m_nPhysicalFlags.bIsInWater)
            bFireSearchLightGun = bDoSearchLight = false;

        m_bSearchLightOn = bDoSearchLight;

        if (bDoSearchLight)
        {
            Int32 TimePassed, WaitBeforeOpeningFire;
            float Interp, LightDist, XDiff, YDiff, DistSqr;
            CVector TargetPos, TargetSpeed;

            if (pSearchLightTarget)
            {
                TargetPos = pSearchLightTarget->GetPosition();
                TargetSpeed = pSearchLightTarget->GetMoveSpeed();
            }
            else
            {
                TargetPos = GetPosition() + GetForward() * 10.0f + GetUp() * -30.0f;
                TargetSpeed = GetMoveSpeed();
            }

            TimePassed = CTimer::GetTimeInMilliseconds() - m_LastSearchLightSample;
            while (TimePassed > HELI_SEARCHLIGHT_SAMPLE_TIME)
            {
                for (int32 C = NUM_HELI_SEARCHLIGHT_SAMPLES - 2; C >= 0; C--)
                {
                    m_OldSearchLightX[C + 1] = m_OldSearchLightX[C];
                    m_OldSearchLightY[C + 1] = m_OldSearchLightY[C];
                }

                m_OldSearchLightX[0] = TargetPos.x + TargetSpeed.x * 50.0f * 2.0f;
                m_OldSearchLightY[0] = TargetPos.y + TargetSpeed.y * 50.0f * 2.0f;
                TimePassed -= HELI_SEARCHLIGHT_SAMPLE_TIME;
                m_LastSearchLightSample += HELI_SEARCHLIGHT_SAMPLE_TIME;
            }

            Interp = TimePassed / 1000.0f;
            m_SearchLightX = m_OldSearchLightX[1] * Interp + m_OldSearchLightX[2] * (1.0f - Interp);
            m_SearchLightY = m_OldSearchLightY[1] * Interp + m_OldSearchLightY[2] * (1.0f - Interp);
            m_SearchLightZ = TargetPos.z;

            LightDist = CMaths::Sqrt((m_SearchLightX - GetPosition().x) * (m_SearchLightX - GetPosition().x) +
                                     (m_SearchLightY - GetPosition().y) * (m_SearchLightY - GetPosition().y));

            if (LightDist > HELI_SEARCHLIGHT_MAX_RANGE)
                m_LightBrightness = 0.0f;
            else if (LightDist < HELI_SEARCHLIGHT_FULL_RANGE)
                m_LightBrightness = 1.0f;
            else
                m_LightBrightness = 1.0f + (LightDist - HELI_SEARCHLIGHT_FULL_RANGE) / -20.0f;

            XDiff = TargetPos.x - m_SearchLightX;
            YDiff = TargetPos.y - m_SearchLightY;
            DistSqr = XDiff * XDiff + YDiff * YDiff;

            if (m_LightBrightness < 0.9f || DistSqr > HELI_SEARCHLIGHT_SHOOT_RANGE * HELI_SEARCHLIGHT_SHOOT_RANGE)
            {
                m_LastTimeSearchLightWasTooFarAwayToShoot = CTimer::GetTimeInMilliseconds();
                m_LastTimeGunFired = m_LastTimeSearchLightWasTooFarAwayToShoot;
            }
            else
            {
                UInt32 timer = CTimer::GetTimeInMilliseconds();

                if (timer > m_nNextTalkTimer)
                    m_nNextTalkTimer = timer + 4500 + (CGeneral::GetRandomNumber() & 4095);
            }

            if (bFireSearchLightGun)
            {
                switch (FindPlayerPed()->GetWantedLevel())
                {
                case 0:
                case 1:
                case 2:
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_NEVER;
                    break;
                case 3:
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_WANTED_3;
                    break;
                case 4:
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_WANTED_4;
                    break;
                case 5:
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_WANTED_5;
                    break;
                case 6:
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_WANTED_6;
                    break;
                }

                bool bWanted = FindPlayerPed()->GetWantedLevel() != 0;
                if (bWanted)
                    AudioEngine.SayPedless(AUDIO_EVENT_SPEECH_PED, CONTEXT_GLOBAL_POLICE_HELICOPTER, this, 0, 1.0f, 0, 0, 0);

                if (CCullZones::NoPolice())
                    WaitBeforeOpeningFire /= 2;

                if (pSearchLightTarget != FindPlayerPed())
                    WaitBeforeOpeningFire = HELI_FIRE_WAIT_NOT_PLAYER;

                if (!FindPlayerWanted()->PoliceBackOff())
                {
                    CVector ShotOrigin = GetMatrix() * CVector(0.0f, 3.5f, -1.0f);

                    // A fix of PC's own (#4427, wrapA). PC compares the clock with the light's last miss plus the
                    // wait, and the gun's next shot, as plain numbers, which go wrong when the clock wraps at 2^32 ms
                    // (49.7 days, which a save carries on): a heli whose next shot was due then stopped firing until
                    // the light lost the player, and one whose wait passed 2^32 opened fire at once. The times are
                    // now the clock's signed differences from them; 0, a new heli's, keeps PC's own tests
                    const UInt32 OpenFireTime = m_LastTimeSearchLightWasTooFarAwayToShoot + WaitBeforeOpeningFire;
                    if (CTimer::HasPassed(OpenFireTime) &&
                        CTimer::GetTimeDifference(CTimer::GetPreviousTimeInMilliseconds(), OpenFireTime) <= 0)
                    {
                        if (!CWorld::GetIsLineOfSightClear(ShotOrigin, TargetPos, true, false, false, false, false,
                                                           false, false))
                        {
                            m_LastTimeSearchLightWasTooFarAwayToShoot = CTimer::GetTimeInMilliseconds();
                            m_LastTimeGunFired = m_LastTimeSearchLightWasTooFarAwayToShoot;
                        }
                    }

                    if (m_LastTimeSearchLightWasTooFarAwayToShoot == 0
                            ? CTimer::GetTimeInMilliseconds() > (UInt32)WaitBeforeOpeningFire
                            : CTimer::HasPassed(OpenFireTime))
                    {
                        if (m_LastTimeGunFired == 0 ? CTimer::GetTimeInMilliseconds() > 0
                                                    : CTimer::HasPassed(m_LastTimeGunFired))
                        {
                            CVector TargetCoors, ToExtendAWeeBit, Temp;

                            TargetCoors = TargetPos;
                            TargetCoors.x += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f;
                            TargetCoors.y += ((CGeneral::GetRandomNumber() & 255) - 128) * 0.02f;

                            ToExtendAWeeBit = TargetPos - ShotOrigin;
                            ToExtendAWeeBit.Normalise();

                            TargetCoors += ToExtendAWeeBit * 3.0f;
                            Temp = ShotOrigin;
                            Temp += ToExtendAWeeBit * 3.0f;

                            FireOneInstantHitRound(&Temp, &TargetCoors, HELI_GUN_DAMAGE);

                            AudioEngine.ReportWeaponEvent(AUDIO_EVENT_WEAPON_FIRE, WEAPONTYPE_M4, this);

                            static float TWEAK_HELI_FIRE_PAUSE = 0.15f;
                            if (CGeneral::GetRandomNumberInRange(0.0f, 1.0f) < TWEAK_HELI_FIRE_PAUSE)
                                m_LastTimeGunFired = CTimer::GetTimeInMilliseconds() + HELI_GUN_PAUSE_TIME;
                            else
                                m_LastTimeGunFired = CTimer::GetTimeInMilliseconds() + HELI_GUN_FIRE_INTERVAL;
                        }
                    }
                }
                else
                {
                    m_LastTimeSearchLightWasTooFarAwayToShoot = CTimer::GetTimeInMilliseconds();
                    m_LastTimeGunFired = m_LastTimeSearchLightWasTooFarAwayToShoot;
                }
            }
        }
    }
    else
    {
        m_LightBrightness = 0.0f;
    }

    if (AutoPilot.Mission == CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR)
    {
        if (m_nSwatOnBoard > 0)
        {
            SendDownSwat();
            g_InterestingEvents.Add(CInterestingEvents::ESwatTeamAbseiling, this);
        }
    }

    for (Int32 Rope = 0; Rope < NUM_HELI_SWAT_ROPES; Rope++)
    {
        if (m_SwatRopeActive[Rope])
        {
            m_SwatRopeActive[Rope]--;
            CRopes::RegisterRope((u_native)this + Rope, ROPETYPE_OTHER, GetMatrix() * FindSwatPositionRelativeToHeli(Rope), false, 0,
                                 false, NULL, HELI_SWAT_ROPE_LIFE_TIME);
            if (!m_SwatRopeActive[Rope])
            {
                CVector Temp = Multiply3x3(GetMatrix(), FindSwatPositionRelativeToHeli(Rope) * 0.05f);
                Temp.z = 0.0f;
                CRopes::SetSpeedOfTopNode((u_native)this + Rope, Temp);
            }
        }
    }

    UpdateWinch();

    ProcessWeapons();

    if (g_InterestingEvents.IsActive())
    {
        float fTimeStep = CTimer::GetTimeStepInSeconds();
        float fChance = fTimeStep / 10.0f;
        if (bFireSearchLightGun)
            fChance *= 2.0f;
        float fRandVal = CGeneral::GetRandomNumberInRange(0.0f, 1.0f);
        if (fRandVal < fChance)
            g_InterestingEvents.Add(CInterestingEvents::EHelicopterOverhead, this);
    }
}

// PC's mouse flying: these follow the handling header's constants in .rdata, and nothing says what they were called,
// as Planes.cpp's
// real name unknown: named from its use in the mouse flying of CHeli::ProcessControlInputs (was fConst_871674)
static const float HELI_MOUSE_CONTROL_MULT = 0.0025f;
// real name unknown: named from its use in the mouse flying of CHeli::ProcessControlInputs (was fConst_871678)
static const float HELI_MOUSE_CONTROL_RETURN_LIMIT = 0.5f;
// real name unknown: named from its use in the mouse flying of CHeli::ProcessControlInputs (was fConst_87167c)
static const float HELI_MOUSE_CONTROL_RETURN_RATE = 0.98f;

// PC's: Android reads the keyboard through CHID, and PC flies with the mouse, as CPlane::ProcessControlInputs does,
// and turns with the look buttons
void CHeli::ProcessControlInputs(uint8 CtrlNum)
{
    CPad *pPad = CPad::GetPad(CtrlNum);

    m_fThrottleControl = (pPad->GetAccelerate() - pPad->GetBrake()) / 255.0f;

    if (CCamera::m_bUseMouse3rdPerson && CVehicle::m_bEnableMouseFlying)
    {
        if (CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x != 0.0f ||
            CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y != 0.0f ||
            ((CMaths::Abs(m_fRollControl) > 0.0f || CMaths::Abs(m_fPitchControl) > 0.0f) &&
             CVehicle::m_nLastControlInput == 2 && CPad::GetPad(CtrlNum)->GetSteeringLeftRight() == 0 &&
             CPad::GetPad(CtrlNum)->GetSteeringUpDown() == 0))
        {
            CVehicle::m_nLastControlInput = 2;

            if (!CPad::GetPad(CtrlNum)->NewState.m_bVehicleMouseLook)
            {
                m_fRollControl -= CPad::GetPad(CtrlNum)->GetAmountMouseMoved().x * HELI_MOUSE_CONTROL_MULT;
                m_fPitchControl += CPad::GetPad(CtrlNum)->GetAmountMouseMoved().y * HELI_MOUSE_CONTROL_MULT;
            }

            if (CMaths::Abs(m_fRollControl) < HELI_MOUSE_CONTROL_RETURN_LIMIT)
                m_fRollControl *= CMaths::Pow(HELI_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());

            if (CMaths::Abs(m_fPitchControl) < HELI_MOUSE_CONTROL_RETURN_LIMIT)
                m_fPitchControl *= CMaths::Pow(HELI_MOUSE_CONTROL_RETURN_RATE, CTimer::GetTimeStep());
        }
        else if (pPad->GetSteeringLeftRight() != 0 || pPad->GetSteeringUpDown() != 0 ||
                 CVehicle::m_nLastControlInput != 2)
        {
            CVehicle::m_nLastControlInput = 0;
            m_fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
            m_fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
        }
    }
    else
    {
        CVehicle::m_nLastControlInput = 0;
        m_fPitchControl = pPad->GetSteeringUpDown() / PAD_STICK_RANGE;
        m_fRollControl = -pPad->GetSteeringLeftRight() / PAD_STICK_RANGE;
    }

    m_fPitchControl = CMaths::Max(-1.0f, CMaths::Min(1.0f, m_fPitchControl));
    m_fRollControl = CMaths::Max(-1.0f, CMaths::Min(1.0f, m_fRollControl));

    m_fYawControl = pPad->GetLookRight();
    if (pPad->GetLookLeft())
        m_fYawControl = -1.0f;

    // the horn button hovers: pitch and roll steer against the heli's drift (clamped to +-2)
    if (pPad->GetHorn() && GetMatrix().GetUp().z > 0.0f)
    {
        m_fYawControl = 0.0f;

        CVector vecTemp = CrossProduct(CVector(0.0f, 0.0f, 1.0f), GetMatrix().GetRight());
        vecTemp.Normalise();
        m_fPitchControl = CLAMP(DotProduct(m_vecMoveSpeed, vecTemp) * pFlyingHandling->fPitchStabilise, -2.0f, 2.0f);

        vecTemp = CrossProduct(GetMatrix().GetForward(), CVector(0.0f, 0.0f, 1.0f));
        vecTemp.Normalise();
        m_fRollControl = CLAMP(DotProduct(m_vecMoveSpeed, vecTemp) * pFlyingHandling->fRollStabilise, -2.0f, 2.0f);
    }

    SetSteerAngle(0.0f);
    SetBrakePedal(1.0f);
    SetGasPedal(0.0f);
    SetIsHandbrakeOn(false);

    if (pPad->DisablePlayerControls)
    {
        FindPlayerPed()->KeepAreaAroundPlayerClear();

        float Speed = m_vecMoveSpeed.Magnitude();

        if (Speed > 0.28f)
        {
            SetMoveSpeed(m_vecMoveSpeed * (0.28f / Speed));
        }
    }

    // badly damaged: it sinks and spins
    if (m_nHealth < VEHICLE_HEALTH_ON_FIRE)
    {
        m_fThrottleControl = -0.1f;
        m_fYawControl += 0.5f;
    }
}

// a heli's rotor spin-up a time step (#4956): HELI_ROTOR_SPIN_UP (0.001) a frame at PC's 25 fps, a frame being 2.0 of
// time step
#define HELI_ROTOR_SPIN_UP_PER_TIME_STEP 0.0005f
// an RC heli's (the RC Raider's and the RC Goblin's): HELI_RC_ROTOR_SPIN_UP (0.003) a 25 fps frame
#define HELI_RC_ROTOR_SPIN_UP_PER_TIME_STEP 0.0015f

// The throttle test is against the double 0.0 (`fcomp qword`), as the original's is
void CHeli::ProcessFlyingCarStuff()
{
    bool bDoRotorWooop = false;

    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE || GetStatus() == STATUS_PHYSICS)
    {
        if (m_aWheelAngularVelocity[1] < HELI_ROTOR_MAX_SPEED && !m_nPhysicalFlags.bIsInWater)
        {
            if (GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN)
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES), the full-size helis' fix below for the RC
                // helis: PC spins their rotor up by HELI_RC_ROTOR_SPIN_UP a frame, so one could fly 50 frames after it
                // was handed over: 2 s at 25 fps, 0.36 s at 140 and at once uncapped. Here it's per time step, PC's
                // 0.003 a 25 fps frame of 2.0 of time step, so at 25 fps nothing changes
                m_aWheelAngularVelocity[1] += HELI_RC_ROTOR_SPIN_UP_PER_TIME_STEP * CTimer::GetTimeStep();
            else
                // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC spins the
                // rotor up by HELI_ROTOR_SPIN_UP a frame (and down, below, by HELI_ROTOR_SPIN_DOWN a time step), and a
                // heli flies only once its rotor passes HELI_ROTOR_FLYING_SPEED, so the wait before it lifts off was
                // 150 frames: 6 s at 25 fps, 5 at 30, 1.1 at 140, 0.5 at 300 and none uncapped. Here the spin-up is per
                // time step, PC's 0.001 a 25 fps frame of 2.0 of time step, so at 25 fps nothing changes
                m_aWheelAngularVelocity[1] += HELI_ROTOR_SPIN_UP_PER_TIME_STEP * CTimer::GetTimeStep();
        }

        if (m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED)
        {
            bool bSittingOnWater = false;
            if (m_nPhysicalFlags.bForceFullWaterCheck && (GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_LEVIATHN))
                bSittingOnWater = true;

            if (m_nVehicleFlags.bIsRCVehicle)
            {
                FlyingControl(FLIGHTMODEL_RCHELI, m_fYawControl, m_fPitchControl, m_fRollControl, m_fThrottleControl);
            }
            else if (!(nNoOfContactWheels >= 4 || bSittingOnWater) || m_fThrottleControl > 0.0 ||
                     CMaths::Abs(m_vecMoveSpeed.x) > 0.02f || CMaths::Abs(m_vecMoveSpeed.y) > 0.02f ||
                     CMaths::Abs(m_vecMoveSpeed.z) > 0.02f)
            {
                FlyingControl(FLIGHTMODEL_HELI, m_fYawControl, m_fPitchControl, m_fRollControl, m_fThrottleControl);
            }
        }

        if (m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED * 0.1f && m_aCarNodes[HELI_STATIC_ROTOR])
        {
            float fRotorRadius = 0.0f;
            CMatrix matRotor;
            matRotor.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_STATIC_ROTOR]), false);

            RpAtomic *pRotorAtomic = NULL;
            RpAtomic **ppAtomicData = &pRotorAtomic;
            RwFrameForAllObjects(m_aCarNodes[HELI_STATIC_ROTOR], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
            {
                fRotorRadius = RpAtomicGetBoundingSphere(pRotorAtomic)->radius;

                if (fRotorRadius > 0.1f)
                {
                    float fRotorImpactMult = 1.0f;
                    if (GetModelIndex() == MODEL_RCRAIDER || GetModelIndex() == MODEL_RCGOBLIN)
                        fRotorImpactMult = 0.9f;
                    else if (GetModelIndex() == MODEL_SPARROW || GetModelIndex() == MODEL_SEASPAR)
                        fRotorImpactMult = 0.8f;
                    else if (GetModelIndex() == MODEL_HUNTER)
                        fRotorImpactMult = 0.5f;

                    if (GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PLAYER_REMOTE)
                    {
                        DoBladeCollision(matRotor.GetTranslate(), GetMatrix(), -3, fRotorRadius, fRotorImpactMult);
                    }
                }
            }

            if ((GetStatus() == STATUS_PLAYER || GetStatus() == STATUS_PHYSICS) &&
                m_aWheelAngularVelocity[1] > HELI_ROTOR_FLYING_SPEED * 0.05f)
                CWindModifiers::RegisterOne(GetPosition(), CWindModifier::HELI, CMaths::Min(1.0f, m_aWheelAngularVelocity[1] / HELI_ROTOR_FLYING_SPEED));
            else if (GetStatus() == STATUS_SIMPLE)
                CWindModifiers::RegisterOne(GetPosition(), CWindModifier::HELI, 1.0f);
        }

        if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN && m_aWheelAngularVelocity[1] < HELI_ROTOR_WOOOP_MAX &&
            m_aWheelAngularVelocity[1] > HELI_ROTOR_WOOOP_MIN)
            bDoRotorWooop = true;
    }
    else
    {
        if (pHandling->mFlags & MF_IS_HELI)
        {
            m_nVehicleFlags.bEngineOn = false;

            if (m_aWheelAngularVelocity[1] > CTimer::GetTimeStep() * HELI_ROTOR_SPIN_DOWN)
            {
                m_aWheelAngularVelocity[1] -= CTimer::GetTimeStep() * HELI_ROTOR_SPIN_DOWN;
                m_nNoOfStaticFrames = 0;
            }
            else
            {
                m_aWheelAngularVelocity[1] = 0.0f;
            }

            if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN &&
                m_aWheelAngularVelocity[1] < HELI_ROTOR_WOOOP_MAX && m_aWheelAngularVelocity[1] > HELI_ROTOR_WOOOP_MIN)
                bDoRotorWooop = true;
        }
    }

    if (bDoRotorWooop && m_aCarNodes[HELI_STATIC_ROTOR])
    {
        float fMag;
        CVector vecCameraOffset = TheCamera.GetPosition() - GetPosition();

        if (vecCameraOffset.MagnitudeSqr() < 400.0f && CMaths::Abs(PropRotate - m_aWheelPitchAngles[1]) > 0.5235988f)
        {
            CMatrix rotorMat, tempMat;
            rotorMat.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_STATIC_ROTOR]), false);

            CVector vecRotorRight = rotorMat.GetRight();
            vecRotorRight = Multiply3x3(GetMatrix(), vecRotorRight);

            fMag = CMaths::Sqrt(vecCameraOffset.MagnitudeSqr());
            vecCameraOffset /= MAX(0.01f, fMag);

            if (CMaths::Abs(DotProduct(vecCameraOffset, vecRotorRight)) > 0.95f)
            {
                m_VehicleAudioEntity.AddAudioEvent(AUDIO_EVENT_HELI_BLADE, 0.0f);
                PropRotate = m_aWheelPitchAngles[1];
            }
        }
    }
}

void CHeli::PreRender()
{
    CVehicle::PreRender();

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(GetModelIndex());
    CMatrix matrix;
    CVector posn;

    if (m_bSearchLightOn && m_LightBrightness > 0.0f)
    {
        if (CClock::GetIsTimeInRange(HELI_SEARCHLIGHT_ON_HOUR, HELI_SEARCHLIGHT_OFF_HOUR))
        {
            CVector offsetVec(0.0f, 3.5f, -0.3f);
            AddHeliSearchLight(GetMatrix() * offsetVec, CVector(m_SearchLightX, m_SearchLightY, m_SearchLightZ), 20.0f,
                               m_LightBrightness, (u_native)this + HELI_SEARCHLIGHT_ID_OFFSET, true, true);
        }
    }

    CColModel &colModel = GetColModel();

    if (m_nVehicleFlags.bVehicleColProcessed)
    {
        DoBurstAndSoftGroundRatios();

        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            float ratio = 1.0f - m_fSuspensionLength[i] / m_fLineLength[i];
            ratio = (m_aWheelRatios[i] - ratio) / (1.0f - ratio);

            pModelInfo->GetWheelPosn(i, posn, true);
            float fHeight = posn.z + pHandling->fSuspensionUpperLimit;

            if (ratio > 0.0f)
                fHeight -= ratio * m_fSuspensionLength[i];

            if (fHeight > m_aWheelSuspensionHeights[i] ||
                (m_nPhysicalFlags.bUsingSpecialColModel && (hFlagsLocal & HF_HYDRAULICS_INSTALLED)))
                m_aWheelSuspensionHeights[i] = fHeight;
            else
                m_aWheelSuspensionHeights[i] += (fHeight - m_aWheelSuspensionHeights[i]) * 0.75f;
        }
    }

    int nWheelOptions = 1;
    UpdateWheelMatrix(CAR_WHEEL_RR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LR, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_RF, nWheelOptions);
    UpdateWheelMatrix(CAR_WHEEL_LF, nWheelOptions);

    if (GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN)
    {
        DoHeliDustEffect(1.0f, 1.0f);
    }

    static float EXTRA_HELI_ROTOR_SPIN_SPEED_MULT = 1.66f;
    if (GetModelIndex() == MODEL_SPARROW || GetModelIndex() == MODEL_SEASPAR || GetModelIndex() == MODEL_MAVERICK || GetModelIndex() == MODEL_VCNMAV ||
        GetModelIndex() == MODEL_POLMAV)
        m_fMainRotorAngle -= m_aWheelAngularVelocity[1] * EXTRA_HELI_ROTOR_SPIN_SPEED_MULT * CTimer::GetTimeStep();
    else
        m_fMainRotorAngle -= m_aWheelAngularVelocity[1] * CTimer::GetTimeStep();
    while (m_fMainRotorAngle < -2.0f * PI)
        m_fMainRotorAngle += 2.0f * PI;

    // Android has one statement, `* (GetModelIndex() == 417 ? 2.0f : 2.3f)`, which picks the factor and multiplies once;
    // the original multiplies in each arm (`fadd st(0), st(0)` and `fmul 2.3`) before a shared subtraction, so it had an
    // if/else whose arms cl tail-merges
    if (GetModelIndex() == MODEL_LEVIATHN)
        m_fRearRotorAngle -= CTimer::GetTimeStep() * m_aWheelAngularVelocity[1] * 2.0f;
    else
        m_fRearRotorAngle -= CTimer::GetTimeStep() * m_aWheelAngularVelocity[1] * 2.3f;
    while (m_fRearRotorAngle > 2.0f * PI)
        m_fRearRotorAngle -= 2.0f * PI;

    if (m_aCarNodes[HELI_STATIC_ROTOR])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_STATIC_ROTOR]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateZ(m_fMainRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_MOVING_ROTOR])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_MOVING_ROTOR]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateZ(m_fMainRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_STATIC_ROTOR2])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_STATIC_ROTOR2]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateX(m_fRearRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    if (m_aCarNodes[HELI_MOVING_ROTOR2])
    {
        matrix.Attach(RwFrameGetMatrix(m_aCarNodes[HELI_MOVING_ROTOR2]), false);
        posn = matrix.GetTranslate();
        matrix.SetRotateX(m_fRearRotorAngle);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }

    CShadows::StoreShadowForVehicle(this, VEHICLE_SHADOW_HELI);
}

void CHeli::Render()
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(m_nModelIndex);
    DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + 3000;

    pModelInfo->SetVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4);

    // RV (#3296): libGTASA's ROTOR_MOVING_MAX_ALPHA is a function-local static (DIE order, 985), but PC uses the 255
    // immediate, and a static gives other bytes: cl 13 loads it (sta, rvn, 2026-11-21)
    int ROTOR_MOVING_MAX_ALPHA = 255;

    {
        int32 alpha1 = ROTOR_MOVING_MAX_ALPHA, alpha2 = 0;
        RpAtomic *pRotorAtomic = NULL;
        RpAtomic **ppAtomicData = &pRotorAtomic;

        if (m_aCarNodes[HELI_STATIC_ROTOR])
        {
            RwFrameForAllObjects(m_aCarNodes[HELI_STATIC_ROTOR], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha1);
        }

        pRotorAtomic = NULL;
        if (m_aCarNodes[HELI_STATIC_ROTOR2])
        {
            RwFrameForAllObjects(m_aCarNodes[HELI_STATIC_ROTOR2], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha1);
        }

        pRotorAtomic = NULL;
        if (m_aCarNodes[HELI_MOVING_ROTOR])
        {
            RwFrameForAllObjects(m_aCarNodes[HELI_MOVING_ROTOR], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha2);
        }

        pRotorAtomic = NULL;
        if (m_aCarNodes[HELI_MOVING_ROTOR2])
        {
            RwFrameForAllObjects(m_aCarNodes[HELI_MOVING_ROTOR2], GetCurrentAtomicObjectCB, ppAtomicData);
            if (pRotorAtomic)
                SetComponentAtomicAlpha(pRotorAtomic, alpha2);
        }
    }

    CEntity::Render();
}

void CHeli::Fix()
{
    Damage.ResetDamageStatus();
    m_nVehicleFlags.bIsDamaged = false;
}

void CHeli::SetupDamageAfterLoad()
{
    m_nVehicleFlags.bIsDamaged = false;
}

void CHeli::InitHelis()
{
    int32 C;

    // Android has one loop. The original stores pHelis from a zero of its own ahead of the lights' loop: a loop of its own,
    // unrolled whole before register allocation (no block or range of its own in the log), is what gives that zero; in
    // one loop the stores take the lights' zero (same constants and allocator lines either way)
    for (C = 0; C < NUM_RANDOM_HELIS; C++)
        pHelis[C] = NULL;

    for (C = 0; C < 2; C++)
    {
        HeliSearchLights[C].vecSourcePosition.Set(0.0f, 0.0f, 0.0f);
        HeliSearchLights[C].vecTargetPosition.Set(0.0f, 0.0f, 0.0f);
        HeliSearchLights[C].radius = 0.0f;
        HeliSearchLights[C].brightness = 0.0f;
    }

    NumberOfSearchLights = 0;
    bPoliceHelisAllowed = true;

    // A fix of PC's own (#4427, backA): PC leaves the next random heli test's time as it is. That time is the clock
    // plus 15 s, and the clock comes from the save, so after loading a save with an earlier clock in the same session
    // (an older save, or a new game) the time stayed ahead of the clock by the difference in play time. Until the
    // clock caught up there were no police or news helis at any wanted level: hours, after an older save. 0 is what
    // a new process starts with, which DoHeliGenerationAndRemoval tests at once
    TestForNewRandomHelisTimer = 0;
}

// Android's (its Heli.cpp:815); nothing reads it, but a global's definition is kept (8d3390)
float fRotRamp = 1.03f;

void CHeli::UpdateHelis()
{
    Int32 NumRandomHelis = 0, ReqNumHelis, Allowed;
    CHeli *pNewHeli;
    bool bWeHaveAPoliceHeli = false;

    NumberOfSearchLights = 0;

    ReqNumHelis = FindPlayerWanted()->NumOfHelisRequired();

    for (Int32 C = 0; C < NUM_RANDOM_HELIS; C++)
    {
        if (pHelis[C])
        {
            NumRandomHelis++;
            if (pHelis[C]->GetModelIndex() == MODEL_POLMAV && !pHelis[C]->m_nPhysicalFlags.bRenderScorched &&
                !pHelis[C]->m_nVehicleFlags.bIsDrowning)
            {
                bWeHaveAPoliceHeli = true;
            }
        }
    }

    if (CCullZones::PlayerNoRain() || CGame::currArea != AREA_MAIN_MAP)
        ReqNumHelis = 0;

    if (!bPoliceHelisAllowed)
        ReqNumHelis = 0;

    if (IsSandStorm(CWeather::OldWeatherType) || IsSandStorm(CWeather::NewWeatherType))
        ReqNumHelis = 0;

    bool bCreateNewsHeli = bWeHaveAPoliceHeli;
    for (Int32 C = 0; C < NUM_RANDOM_HELIS; C++)
    {
        if (pHelis[C] && pHelis[C]->GetModelIndex() == MODEL_VCNMAV)
            bCreateNewsHeli = false;
    }

    if (!CWanted::bUseNewsHeliInAdditionToPolice)
        bCreateNewsHeli = false;

    if (((bCreateNewsHeli && CStreaming::HasModelLoaded(MODEL_VCNMAV)) || (!bCreateNewsHeli && CStreaming::HasModelLoaded(MODEL_POLMAV))) &&
        // PC: `GetTimeInMilliseconds() > TestForNewRandomHelisTimer`, so a test due when the clock wrapped at 2^32 ms
        // (49.7 days) left no new police or news helis until it came back round (#4427, wrapA): the signed
        // difference; 0, the start's, keeps PC's own test
        (TestForNewRandomHelisTimer == 0
             ? CTimer::GetTimeInMilliseconds() > 0
             : CTimer::HasPassed(TestForNewRandomHelisTimer)))
    {
        TestForNewRandomHelisTimer = CTimer::GetTimeInMilliseconds() + HELI_NEW_RANDOM_HELI_TIME;

        if (NumRandomHelis < ReqNumHelis)
        {
            pNewHeli = GenerateHeli(FindPlayerPed(), bCreateNewsHeli);

            if (pHelis[0] == NULL)
            {
                pHelis[0] = pNewHeli;
                REGREF(pHelis[0], (CEntity **)&pHelis[0]);
            }
            else if (pHelis[1] == NULL)
            {
                pHelis[1] = pNewHeli;
                REGREF(pHelis[1], (CEntity **)&pHelis[1]);
            }
        }
    }

    for (int32 C = 0; C < NUM_RANDOM_HELIS; C++)
    {
        if (pHelis[C])
        {
            if (pHelis[C]->m_nPhysicalFlags.bRenderScorched || pHelis[C]->m_nVehicleFlags.bIsDrowning)
            {
                pHelis[C]->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
                pHelis[C] = NULL;
            }
            else if (pHelis[C]->AutoPilot.Mission == CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER &&
                     CMaths::Abs((FindPlayerCoors() - pHelis[C]->GetPosition()).Magnitude()) > HELI_REMOVE_DISTANCE)
            {
                CWorld::Remove(pHelis[C]);
                delete pHelis[C];
                pHelis[C] = NULL;
            }
        }
    }

    Allowed = ReqNumHelis;
    for (int32 C = 0; C < NUM_RANDOM_HELIS; C++)
    {
        if (pHelis[C] && pHelis[C]->AutoPilot.Mission != CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER)
        {
            if (Allowed > 0)
            {
                Allowed--;
            }
            else
            {
                pHelis[C]->AutoPilot.Mission = CAutoPilot::MISSION_HELI_FLY_AWAY_FROM_PLAYER;
                pHelis[C]->m_LowestFlightHeight = pHelis[C]->m_MinHeightAboveTerrain = HELI_FLY_AWAY_HEIGHT;
            }
        }
    }
}

void CHeli::AddHeliSearchLight(const CVector &vecSource, const CVector &vecDest, const float radius,
                               const float brightness, UInt32 UniqueID, bool8 clipIfColliding, bool8 bRenderGroundLight)
{
    HeliSearchLights[NumberOfSearchLights].vecSourcePosition.Set(vecSource.x, vecSource.y, vecSource.z);
    HeliSearchLights[NumberOfSearchLights].vecTargetPosition.Set(vecDest.x, vecDest.y, vecDest.z);
    HeliSearchLights[NumberOfSearchLights].radius = radius;
    HeliSearchLights[NumberOfSearchLights].brightness = brightness;
    HeliSearchLights[NumberOfSearchLights].UniqueID = UniqueID;
    HeliSearchLights[NumberOfSearchLights].ClipIfColliding = clipIfColliding;
    HeliSearchLights[NumberOfSearchLights].bRenderGroundLight = bRenderGroundLight;

    NumberOfSearchLights++;
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2924; closed as unimprovable, maintainer 2026-11-19)
// nullsub_428 is written as a free function with its placeholder name: nothing in the
// exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void nullsub_428()
{
}

void CHeli::RenderAllHeliSearchLights()
{
    UInt8 loop;

    for (loop = 0; loop < NumberOfSearchLights; loop++)
    {
        SearchLightCone(HeliSearchLights[loop].UniqueID, HeliSearchLights[loop].vecSourcePosition,
                        HeliSearchLights[loop].vecTargetPosition, HeliSearchLights[loop].radius,
                        HeliSearchLights[loop].brightness, HeliSearchLights[loop].ClipIfColliding,
                        HeliSearchLights[loop].bRenderGroundLight,
                        &HeliSearchLights[loop].vecEllipseCentre, &HeliSearchLights[loop].vecEllipseForward,
                        &HeliSearchLights[loop].vecEllipseSide, false, 0.05f, 0.0f, 0.0f, 1.0f);
    }
}

// alphaTop's sum is in parentheses: without them, in the loop's vertex positions cl stores all six members first,
// where the original loads posTop.x and subtracts position.x for stripVec between the stores of the top vertex's x and
// y (docs/symptoms/2026-11-11-1525-*). PC's corona is at the light itself (Android's is 15 towards the camera), only
// cornerVertices 2 and 3 are stored, as only they're read, and the cone's alpha uses CCustomBuildingDNPipeline's
// balance where Android calls cbrGetDayNightBalanceParam.
void CHeli::SearchLightCone(Int32 UniqueID, CVector position, CVector targetPos, float radius, float brightness,
                            bool8 clipIfColliding, bool8 doGroundLight, CVector *pVecEllipseCentre,
                            CVector *pVecEllipseForward, CVector *pVecEllipseSide, bool bFromScript, float topRadius,
                            float normalX, float normalY, float normalZ)
{
    CVector cornerVertices[4];
    float vertexAlphas[82];
    float vertexAlphaMults[82];

    {
        CVector targetVec;
        targetVec = targetPos - position;
        targetVec.Normalise();
        targetPos += targetVec * 3.0f;

        CColPoint colPoint;
        CEntity *pEntity;
        if (CWorld::ProcessLineOfSight(position, targetPos, colPoint, pEntity, true, false, false, false, false, false,
                                       false, false))
            targetPos = colPoint.GetPosition();

        CVector fakePos = position + targetVec * 100.0f;

        CVector lightToCam = TheCamera.GetPosition() - position;
        lightToCam.Normalise();

        float dotBrightness = DotProduct(targetVec, lightToCam);
        if (dotBrightness < 0.0f)
            dotBrightness = 0.0f;
        dotBrightness = dotBrightness * dotBrightness * dotBrightness * dotBrightness * dotBrightness * dotBrightness;

        // PC's corona is at the light itself, where Android's is 15 towards the camera
        CCoronas::RegisterCorona(UniqueID, NULL, 200, 200, 255, (UInt8)(dotBrightness * 255.0f), position,
                                 dotBrightness * 20.0f, 100.0f, CCoronas::CORONATYPE_SHINYSTAR,
                                 CCoronas::FLARETYPE_NONE, CCoronas::CORREFL_SIMPLE, CCoronas::LOSCHECK_OFF,
                                 CCoronas::TRAIL_OFF, 0.0f, false, CORONA_DEFAULT_PULL_TOWARDS_CAM, false,
                                 CORONA_DEFAULT_FADE_SPEED, false, false);

        float maxAlphaMult = 0.0f;

        TempBufferIndicesStored = 0;
        TempBufferVerticesStored = 0;

        for (int32 i = 0; i <= 40; i++)
        {
            CVector vecZ(0.0f, 0.0f, 1.0f);
            CVector vecRight = CrossProduct(targetVec, vecZ);
            vecRight.Normalise();
            CVector vecUp = CrossProduct(vecRight, targetVec);
            vecUp.Normalise();

            float offsetRight = CMaths::Sin(i * (PI / 20.0f));
            float offsetUp = CMaths::Cos(i * (PI / 20.0f));

            CVector posTop = position + vecRight * offsetRight * topRadius;
            posTop += vecUp * offsetUp * topRadius;

            CVector posBot = fakePos + vecRight * offsetRight * radius;
            posBot += vecUp * offsetUp * radius;

            float ratio = (posTop.z - targetPos.z) / (posTop.z - posBot.z);
            CVector topToBot = posBot - posTop;
            posBot = posTop + topToBot * ratio;

            if (i == 0)
                cornerVertices[0] = posBot;
            else if (i == 10)
                cornerVertices[1] = posBot;
            else if (i == 20)
                cornerVertices[2] = posBot;
            else if (i == 30)
                cornerVertices[3] = posBot;

            float lightLength = (posBot - posTop).Magnitude();
            if (lightLength > 100.0f)
            {
                CVector topToBot = posBot - posTop;
                topToBot.Normalise();
                posBot = posTop + topToBot * 100.0f;
            }

            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored], posTop.x, posTop.y, posTop.z);
            RwIm3DVertexSetPos(&TempVertexBuffer.m_3d[TempBufferVerticesStored + 1], posBot.x, posBot.y, posBot.z);

            float alphaTop = (0.1f + CCustomBuildingDNPipeline::GetDNBalanceParam() * 0.15f);
            float alphaBot = 0.0f;

            CVector stripVec = posTop - position;
            stripVec.Normalise();

            float dotProd = DotProduct(lightToCam, stripVec);
            dotProd = ABS(dotProd);
            dotProd = dotProd * dotProd;

            maxAlphaMult = MAX(dotProd, maxAlphaMult);

            vertexAlphas[TempBufferVerticesStored] = alphaTop;
            vertexAlphaMults[TempBufferVerticesStored] = dotProd;
            vertexAlphas[TempBufferVerticesStored + 1] = alphaBot;
            vertexAlphaMults[TempBufferVerticesStored + 1] = dotProd;

            if (i != 40)
            {
                TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
                TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 3;
                TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 1;

                TempBufferIndicesStored += 3;

                if (topRadius > 0.0f)
                {
                    TempBufferRenderIndexList[TempBufferIndicesStored] = TempBufferVerticesStored;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 1] = TempBufferVerticesStored + 2;
                    TempBufferRenderIndexList[TempBufferIndicesStored + 2] = TempBufferVerticesStored + 3;

                    TempBufferIndicesStored += 3;
                }
            }

            TempBufferVerticesStored += 2;
        }

        for (int32 i = 0; i < TempBufferVerticesStored; i++)
        {
            float colMult = vertexAlphas[i] * vertexAlphaMults[i] / maxAlphaMult;
            RwIm3DVertexSetRGBA(&TempVertexBuffer.m_3d[i], (UInt8)(colMult * 200.0f), (UInt8)(colMult * 200.0f),
                                (UInt8)(colMult * 255.0f), 0);
        }

        if (TempBufferIndicesStored > 0)
        {
            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL,
                                rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
        }

        CVector shadowPos = targetPos;
        CVector forward = cornerVertices[2] - shadowPos;
        CVector side = cornerVertices[3] - shadowPos;

        *pVecEllipseCentre = shadowPos;
        *pVecEllipseForward = forward;
        *pVecEllipseSide = side;

        if (doGroundLight)
        {
            shadowPos.z += 5.0f;
            forward *= 1.2f;
            side *= 1.2f;

            if (forward.Magnitude2D() < 100.0f && side.Magnitude2D() < 100.0f)
            {
                CVector camToLight = targetPos - TheCamera.GetPosition();
                camToLight.z = 0.0f;
                float distToCam = camToLight.Magnitude();

                if (distToCam > 25.0f)
                    return;
                else
                {
                    brightness *= 1.0f - distToCam * 0.04f;
                    brightness *= 0.5f;
                    CShadows::StoreShadowToBeRendered(
                        SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, &shadowPos, forward.x, forward.y, side.x, side.y,
                        (Int16)(brightness * 128.0f), (UInt8)(brightness * 200.0f), (UInt8)(brightness * 200.0f),
                        (UInt8)(brightness * 255.0f), SHADOW_DEFAULT_DEPTH, true, 1.0f, NULL, false);
                }
            }
        }
    }
}

CHeli *CHeli::GenerateHeli(CPed *pTargetPed, bool bNewsHeli)
{
    CHeli *pNewHeli;
    CVector Coors;
    float Angle;
    Int8 PotentialHeliNumber;  // unused

    if (bNewsHeli)
        pNewHeli = new CHeli(MODEL_VCNMAV, PERMANENT_VEHICLE);
    else
        pNewHeli = new CHeli(MODEL_POLMAV, PERMANENT_VEHICLE);

    Coors = pTargetPed->GetPosition();

    Angle = (CGeneral::GetRandomNumber() & 255) * (6.28f / 256.0f);
    Coors.x += HELI_GENERATE_DISTANCE * CMaths::Cos(Angle);
    Coors.y += HELI_GENERATE_DISTANCE * CMaths::Sin(Angle);

    if (Coors.x < -3000.0f || Coors.x > 3000.0f || Coors.y < -3000.0f || Coors.y > 3000.0f)
    {
        Angle += PI;
        Coors = pTargetPed->GetPosition();
        Coors.x += HELI_GENERATE_DISTANCE * CMaths::Cos(Angle);
        Coors.y += HELI_GENERATE_DISTANCE * CMaths::Sin(Angle);
    }

    Coors.z += HELI_GENERATE_HEIGHT;

    if ((Coors - CVector(HELI_CHILIAD_X, HELI_CHILIAD_Y, 0.0f)).Magnitude2D() < HELI_CHILIAD_RADIUS)
    {
        Coors = pTargetPed->GetPosition();
        // the original's rows have the add on a line of its own (1567, at the column of a `+=`) and the Max on the next
        Coors.z += HELI_CHILIAD_HEIGHT;
        Coors.z = CMaths::Max(Coors.z, HELI_CHILIAD_MIN_Z);
    }

    // as Android has it: the DWARF has this Max inlined at 1577, FindGroundZForCoord at 1577:33 and the + at :79, and
    // GetMatrix and SetTranslate(const CVector &) at 1579
    Coors.z = CMaths::Max(Coors.z, CWorld::FindGroundZForCoord(Coors.x, Coors.y) + HELI_GENERATE_GROUND_CLEARANCE);
    pNewHeli->GetMatrix().SetTranslate(Coors);

    pNewHeli->SetStatus(STATUS_PHYSICS);
    pNewHeli->m_nVehicleFlags.bIsLocked = true;

    for (PotentialHeliNumber = 0; PotentialHeliNumber < NUM_RANDOM_HELIS; PotentialHeliNumber++)
    {
        if (pHelis[PotentialHeliNumber] == NULL)
            break;
    }

    if (bNewsHeli)
    {
        pNewHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_NEWS_BEHAVIOUR;
        pNewHeli->AutoPilot.pTargetEntity = FindPlayerPed();
        pNewHeli->AutoPilot.CruiseSpeed = HELI_NEWS_CRUISE_SPEED;
    }
    else
    {
        pNewHeli->AutoPilot.Mission = CAutoPilot::MISSION_HELI_POLICE_BEHAVIOUR;
        pNewHeli->AutoPilot.CruiseSpeed = HELI_POLICE_CRUISE_SPEED;
    }

    pNewHeli->m_LowestFlightHeight = HELI_POLICE_LOWEST_FLIGHT_HEIGHT;
    pNewHeli->m_MinHeightAboveTerrain = HELI_POLICE_MIN_HEIGHT_ABOVE_TERRAIN;
    pNewHeli->AutoPilot.pTargetEntity = pTargetPed;

    if (bNewsHeli)
    {
        pNewHeli->m_LowestFlightHeight = HELI_NEWS_LOWEST_FLIGHT_HEIGHT;
        pNewHeli->m_MinHeightAboveTerrain = HELI_NEWS_MIN_HEIGHT_ABOVE_TERRAIN;
    }

    pNewHeli->m_aWheelAngularVelocity[1] = HELI_GENERATED_ROTOR_SPEED;

    pNewHeli->SetMatrixForOrientation(Angle + PI);

    CWorld::Add(pNewHeli);
    pNewHeli->SetUpDriver(-1, false, false);

    return pNewHeli;
}

bool CHeli::TestSniperCollision(CVector *pStartCoors, CVector *pEndCoors)
{
    float DistZ, LineDist;
    bool bRetVal = false;

    LineDist = (*pEndCoors - *pStartCoors).Magnitude();
    DistZ = pEndCoors->z - pStartCoors->z;

    if (DistZ < LineDist * 0.5f)
    {
        for (int32 C = 0; C < NUM_RANDOM_HELIS; C++)
        {
            if (pHelis[C] && !pHelis[C]->m_nPhysicalFlags.bNotDamagedByBullets)
            {
                CVector Pos = pHelis[C]->GetMatrix() * CVector(-0.43f, 1.49f, 1.5f);

                if (CCollision::DistToLine(pStartCoors, pEndCoors, &Pos) < 0.8f)
                {
                    // the constant first, as libGTASA.so's line table has it (Heli.cpp:1656: the add at column 37, the
                    // call's conversion at 39, the store at 28); Android's `GetRandomTrueFalse() * 0.1f - 0.05f` loads
                    // pHelis[C] before the setl here
                    pHelis[C]->ZRotSpeed = -0.05f + CGeneral::GetRandomTrueFalse() * 0.1f;
                    pHelis[C]->BlowUpCar(FindPlayerPed(), false);
                    pHelis[C]->m_nSwatOnBoard = 0;
                    bRetVal = true;
                }
            }
        }
    }

    return bRetVal;
}

void CHeli::Pre_SearchLightCone()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)NULL);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATEREQUAL);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
}

void CHeli::Post_SearchLightCone()
{
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)2);

    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTION, (void *)rwALPHATESTFUNCTIONGREATER);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)2);
}

void CHeli::SpecialHeliPreRender()
{
}

bool CHeli::SendDownSwat()
{
    CVector TargetPedCoors = AutoPilot.pTargetEntity->GetPosition();

    if (m_nSwatOnBoard == 0)
        return false;

    if (m_nPhysicalFlags.bIsInWater || !CStreaming::HasModelLoaded(MODEL_SWAT))
        return false;

    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). CHeli::ProcessControl calls
    // this every frame, and the 1 in 128 chance below was drawn each time, so a police heli hovering near CJ sent its
    // four SWAT men down the ropes far faster at high frame rates: a man every 5.1 s on average at 25 fps, 0.9 s at 140
    // and 0.4 s at 300 (all four down in 1-4 s at 140 fps, 0.4 s uncapped). Here the chance is drawn once every 40 ms of
    // the game clock, PC's frame at its 25 fps
    if (!CTimer::IsNewStep(HELI_SWAT_FRAME_MS))
        return false;

    if (CGeneral::GetRandomNumber() & 127)
        return false;

    if ((GetPosition() - TargetPedCoors).Magnitude() > 50.0f)
        return false;

    if (m_vecMoveSpeed.Magnitude() > 0.1f)
        return false;

    CPed *pPed;
    CVector vecHeliPosition;

    CMatrix Matrix(*m_pMat);

    vecHeliPosition = Multiply3x3(Matrix, FindSwatPositionRelativeToHeli(m_nSwatOnBoard - 1));
    vecHeliPosition += GetPosition();

    float TempZ = CWorld::FindGroundZFor3DCoord(vecHeliPosition.x, vecHeliPosition.y, vecHeliPosition.z, NULL, NULL);

    if (ABS(TargetPedCoors.z - TempZ) < 2.5f)
    {
        float WaterZ;

        if (!CWaterLevel::GetWaterLevelNoWaves(vecHeliPosition.x, vecHeliPosition.y, vecHeliPosition.z, &WaterZ, NULL,
                                               NULL) ||
            WaterZ < TempZ)
        {
            // RegisterRope gives true or false (#4427, see there)
            if (CRopes::RegisterRope((u_native)this + m_nSwatOnBoard - 1, ROPETYPE_OTHER, vecHeliPosition, false, 0, false, NULL,
                                     HELI_SWAT_ROPE_LIFE_TIME))
            {
                pPed = CPopulation::AddPed(PEDTYPE_COP, COPTYPE_HELI_SWAT, vecHeliPosition, true);

                CTaskComplexSequence *pTask = new CTaskComplexSequence();
                pTask->AddTask(new CTaskComplexUseSwatRope((u_native)this + m_nSwatOnBoard - 1, this));
                pTask->AddTask(new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8)));
                pPed->GetPedIntelligence()->AddTaskPrimary(pTask, false);

                pPed->SetUsesCollision(false);

                m_nSwatOnBoard--;
                m_SwatRopeActive[m_nSwatOnBoard] = HELI_SWAT_ROPE_TIME;

                CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_ABSEIL, 4.0f);

                return true;
            }
        }
    }

    return false;
}

CVector CHeli::FindSwatPositionRelativeToHeli(Int32 SwatNumber)
{
    switch (SwatNumber)
    {
    case 3:
        return CVector(1.2f, 1.0f, -0.5f);
    case 2:
        return CVector(-1.2f, 1.0f, -0.5f);
    case 1:
        return CVector(1.2f, -1.0f, -0.5f);
    case 0:
        return CVector(-1.2f, -1.0f, -0.5f);
    }

    return CVector(0.0f, 0.0f, 0.0f);
}

void CHeli::BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene)
{
    if (!m_nVehicleFlags.bCanBeDamaged)
        return;

    if (GetStatus() != STATUS_PLAYER && AutoPilot.Mission != CAutoPilot::MISSION_HELI_CRASH_AND_BURN && GetModelIndex() != MODEL_RCRAIDER && GetModelIndex() != MODEL_RCGOBLIN)
    {
        AutoPilot.Mission = CAutoPilot::MISSION_HELI_CRASH_AND_BURN;
        m_nHealth = 0.0f;
        return;
    }

    if (pCulprit == FindPlayerPed() || pCulprit == FindPlayerVehicle())
    {
        CWorld::Players[CWorld::PlayerInFocus].HavocCaused += BLOWN_UP_VEHICLE_HAVOC;
        CWorld::Players[CWorld::PlayerInFocus].CurrentChaseValue += 10.0f;
        CStats::IncrementStat(PROPERTY_DESTROYED, CGeneral::GetRandomNumber() % BLOWN_UP_VEHICLE_PROPERTY_SPREAD +
                                                      BLOWN_UP_VEHICLE_PROPERTY_MIN);
    }

    if (GetModelIndex() == MODEL_VCNMAV)
    {
        CWanted::bUseNewsHeliInAdditionToPolice = false;
    }

    if (GetStatus() == STATUS_PLAYER)
    {
        m_nFlags.bUsesCollision = false;
        m_nFlags.bIsVisible = false;
        m_vecMoveSpeed.x = m_vecMoveSpeed.y = m_vecMoveSpeed.z = 0.0f;
        m_vecTurnSpeed.x = m_vecTurnSpeed.y = m_vecTurnSpeed.z = 0.0f;
    }

    SetStatus(STATUS_WRECKED);
    m_nPhysicalFlags.bRenderScorched = true;
    m_nTimeOfDeath = CTimer::GetTimeInMilliseconds();

    CVisibilityPlugins::SetClumpForAllAtomicsFlag((RpClump *)m_pRwObject, VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES);

    Damage.FuckCarCompletely(false);

    if (m_nModelIndex != MODEL_RCRAIDER && m_nModelIndex != MODEL_RCGOBLIN)
    {
        SetBumperDamage(FRONT_BUMPER, false);
        SetBumperDamage(REAR_BUMPER, false);

        SetDoorDamage(BONNET, false);
        SetDoorDamage(BOOT, false);

        SetDoorDamage(FRONT_LEFT_DOOR, false);
        SetDoorDamage(FRONT_RIGHT_DOOR, false);
        SetDoorDamage(REAR_LEFT_DOOR, false);
        SetDoorDamage(REAR_RIGHT_DOOR, false);

        // Fix from SilentPatch (MIT, by Silent): the wheel that comes off is the one the damage manager dropped, not
        // always the front left one (CAutomobile::HideDestroyedWheels)
        HideDestroyedWheels(true);
    }

    m_nHealth = 0.0f;
    DelayedExplosion = 0;
    BombOnBoard = 0;

    TheCamera.CamShake(0.4f, GetPosition().x, GetPosition().y, GetPosition().z);

    CVector Temp;  // unused: libGTASA's DWARF declares it here, with no location

    KillPedsInVehicle();

    m_nVehicleFlags.bEngineOn = false;
    OverrideLights = NO_CAR_LIGHT_OVERRIDE;
    m_nVehicleFlags.bLightsOn = false;
    m_nVehicleFlags.bSirenOrAlarm = false;
    m_nAutomobileFlags.bTaxiLight = false;

    if (m_nVehicleFlags.bIsAmbulanceOnDuty)
    {
        m_nVehicleFlags.bIsAmbulanceOnDuty = false;
        CCarCtrl::NumAmbulancesOnDuty--;
    }

    if (m_nVehicleFlags.bIsFireTruckOnDuty)
    {
        m_nVehicleFlags.bIsFireTruckOnDuty = false;
        CCarCtrl::NumFireTrucksOnDuty--;
    }

    ChangeLawEnforcerState(false);

    gFireManager.StartFire(this, pCulprit, FIRE_DEFAULT_SIZE, true, FIRE_ENTITY_BURN_TIME, 0);

    CDarkel::RegisterCarBlownUpByPlayer(this, 0);

    if (m_nModelIndex == MODEL_RCRAIDER || m_nModelIndex == MODEL_RCGOBLIN)
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_TINY, GetPosition(), 0, true, -1.0f, false);
    else
        CExplosion::AddExplosion(this, pCulprit, EXP_TYPE_HELI, GetPosition(), 0, true, -1.0f, false);
}

void CHeli::SwitchPoliceHelis(bool bSwitch)
{
    bPoliceHelisAllowed = bSwitch;
}
