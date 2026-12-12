#include "player.h"
#include <string.h>
#include "Clock.h"
#include "General.h"
#include "Stats.h"
#include "Timer.h"
#include "Fire.h"
#include "Pad.h"
#include "PtrList.h"
#include "Camera.h"
#include "World.h"
#include "Game.h"
#include "Renderer.h"
#include "Wanted.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/entryexits.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Control/remote.h"
#include "../Control/replay.h"
#include "../Control/bridge.h"
#include "../Control/pathfind.h"
#include "../Control/script.h"
#include "../Clothes/clothes.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/menusystem.h"
#include "../Maths/Maths.h"
#include "../Renderer/Coronas.h"
#include "../Renderer/zonecull.h"
#include "../Renderer/Draw.h"
#include "../Renderer/Sprite.h"
#include "../Objects/Object.h"
#include "../Peds/PedGeometryAnalyser.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/PlayerSkin.h"
#include "../Renderer/Streaming.h"
#include "../skeleton/skeleton.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/cranes.h"
#include "../Weapons/ProjectileInfo.h"
#include "../Weapons/explosion.h"
#include "ModelIds.h"


static CVector NullVec(0.0f, 0.0f, 0.0f);

// How high above the ground a flying vehicle must be for the player to need a parachute: Android's TweakFloat, a
// constant in this file's .rdata here
static const float PLAYER_GET_PARACHUTE_HEIGHT = 50.0f;

// Android's statics (its player.cpp:1502-1504); the precompiled header lays the file's zero statics out last defined
// first, so OldTime (b9b8f8), OldTargetY (b9b920), OldTargetX (b9b948), then NullVec
static float OldTargetX[2][5];
static float OldTargetY[2][5];
static UInt32 OldTime[2][5];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's player.cpp has 61 of their 64 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

CPlayerInfo::CPlayerInfo()
{
    m_pSkinTexture = NULL;
    m_bParachuteReferenced = false;
    m_nRequireParachuteTimer = 0;
}

void CPlayerInfo::Clear()
{
    pPed = NULL;
    pRemoteVehicle = NULL;
    if (pSpecCar)
    {
        pSpecCar->m_nPhysicalFlags.bUsingSpecialColModel = false;
        pSpecCar = NULL;
    }

    Score = DisplayScore = 0;
    PlayerState = PLAYERSTATE_PLAYING;
    CarDensityForCurrentZone = 0;
    RoadDensityAroundPlayer = 1.0f;
    bAfterRemoteVehicleExplosion = false;
    bCreateRemoteVehicleExplosion = false;
    bFadeAfterRemoteVehicleExplosion = false;

    bTaxiTimerScore = m_bTryingToExitCar = false;
    TaxiTimer = 0;
    vehicle_time_counter = CTimer::GetTimeInMilliseconds();

    CollectablesPickedUp = 0;
    TotalNumCollectables = 3;

    LastTimeEnergyLost = 0;
    LastTimeArmourLost = 0;
    LastTimeBigGunFired = 0;
    TimesUpsideDownInARow = TimesStuckInARow = 0;
    nCarTwoWheelCounter = 0;
    fCarTwoWheelDist = 0.0f;
    nCarLess3WheelCounter = 0;
    nBikeRearWheelCounter = 0;
    fBikeRearWheelDist = 0.0f;
    nBikeFrontWheelCounter = 0;
    fBikeFrontWheelDist = 0.0f;
    nTempBufferCounter = 0;
    nBestCarTwoWheelsTimeMs = 0;
    fBestCarTwoWheelsDistM = 0.0f;
    nBestBikeWheelieTimeMs = 0;
    fBestBikeWheelieDistM = 0.0f;
    nBestBikeStoppieTimeMs = 0;
    fBestBikeStoppieDistM = 0.0f;

    DoesNotGetTired = false;
    FastReload = false;
    FireProof = false;
    MaxHealth = MaxArmour = 100;
    bGetOutOfJailFree = false;
    bFreeHealthCare = false;
    bCanDoDriveBy = true;

    TimeOfLastCarExplosionCaused = 0;
    ExplosionMultiplier = 0;
    HavocCaused = 0;

    // the player in focus's, not this one's
    CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;

    CurrentChaseValue = 0.0f;

    m_nLastBustMessageNumber = 1;
    m_nBustedAudioStatus = 0;

    CrossHair.SwitchCrossHairOff();

    m_nRequireParachuteTimer = 0;
    if (m_bParachuteReferenced)
        StreamParachuteWeapon(false);
}

// PC checks for a door to get in by here, before working out the distance, where Android does it in EvaluateCarPosition
void CPlayerInfo::SetLastTargetVehicle(CVehicle *pTargetVehicle)
{
    TIDYREF(pLastTargetVehicle, (CEntity **)&pLastTargetVehicle);
    pLastTargetVehicle = pTargetVehicle;
    if (pTargetVehicle)
        REGREF(pTargetVehicle, (CEntity **)&pLastTargetVehicle);
}

bool CPlayerInfo::IsPlayerInRemoteMode()
{
    if (pRemoteVehicle)
        return true;
    if (bAfterRemoteVehicleExplosion)
        return true;
    return false;
}

// PC has no GetNearestCarDoor check here: FindClosestCarSectorList has made it
void CPlayerInfo::EvaluateCarPosition(CEntity *pEntity, CPed *pPed, float Distance, float *pCloseness,
                                      CVehicle **ppClosestVehicle)
{
    float PedOrientation, CarOrientation, AngleDiff, Closeness;

    PedOrientation = CGeneral::GetATanOfXY(pPed->GetMatrix().GetForward().x, pPed->GetMatrix().GetForward().y);
    CarOrientation = CGeneral::GetATanOfXY(pEntity->GetPosition().x - pPed->GetPosition().x,
                                           pEntity->GetPosition().y - pPed->GetPosition().y);
    AngleDiff = PedOrientation - CarOrientation;
    while (AngleDiff > PI)
        AngleDiff -= TWOPI;
    while (AngleDiff < -PI)
        AngleDiff += TWOPI;
    AngleDiff = ABS(AngleDiff);

    Closeness = (10.0f - Distance) * (1.0f - AngleDiff / TWOPI);

    if (Closeness >= *pCloseness)
    {
        *pCloseness = Closeness;
        *ppClosestVehicle = (CVehicle *)pEntity;
    }
}

void CPlayerInfo::FindClosestCarSectorList(CPtrList &list, CPed *pPed, float MinX, float MinY, float MaxX, float MaxY,
                                           float *pCloseness, CVehicle **ppClosestVehicle)
{
    float Distance;
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity->GetUsesCollision() &&
            pEntity->GetIsTypeVehicle())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            if (pEntity->GetStatus() != STATUS_WRECKED && pEntity->GetStatus() != STATUS_TRAIN_MOVING)
            {
                if (pEntity->GetMatrix().GetUp().z > 0.3f ||
                    (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                {
                    CVector vecBoundCentre = pEntity->GetBoundCentre();

                    vecBoundCentre = pEntity->GetPosition();
                    vecBoundCentre.z = vecBoundCentre.z - ((CVehicle *)pEntity)->GetHeightAboveRoad() + 1.0f;

                    CVector vDiff;
                    vDiff.FromSubtract(pPed->GetPosition(), vecBoundCentre);

                    float fHeightDiff = DotProduct(vDiff, CVector(0.0f, 0.0f, 1.0f));

                    bool bIgnoreHeightCheck = false;
                    if (pEntity->GetModelIndex() == MODEL_AT400)
                    {
                        int iDoor = 0;
                        CVector vDoorPos;
                        if (CCarEnterExit::GetNearestCarDoor(*pPed, *(CVehicle *)pEntity, vDoorPos, iDoor))
                        {
                            fHeightDiff = CMaths::Abs(pPed->GetPosition().z - vDoorPos.z);
                            if (fHeightDiff < 1.0f)
                                bIgnoreHeightCheck = true;
                        }
                    }

                    if (bIgnoreHeightCheck || CMaths::Abs(fHeightDiff) < 2.0f ||
                        (((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                         vecBoundCentre.z < pPed->GetPosition().z &&
                         vecBoundCentre.z > pPed->GetPosition().z - 4.0f) ||
                        (((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT &&
                         pPed->m_pEntityStandingOn == pEntity))
                    {
                        if (((CVehicle *)pEntity)->m_nVehicleFlags.bConsideredByPlayer)
                        {
                            int iDoor = 0;
                            CVector vDoorPos;
                            if (CCarEnterExit::GetNearestCarDoor(*pPed, *(CVehicle *)pEntity, vDoorPos, iDoor))
                            {
                                CVector vDiff;
                                vDiff.FromSubtract(pPed->GetPosition(), pEntity->GetPosition());
                                vDiff.z = 0.0f;
                                Distance = vDiff.Magnitude();

                                if (Distance > 10.0f &&
                                    CPedGeometryAnalyser::LiesInsideBoundingBox(*pPed, pPed->GetPosition(), *pEntity))
                                    Distance = 10.0f;

                                if (Distance <= 10.0f)
                                {
                                    if (!CCranes::IsThisCarBeingCarriedByAnyCrane((CVehicle *)pEntity))
                                        EvaluateCarPosition(pEntity, pPed, Distance, pCloseness, ppClosestVehicle);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

// sub_56dbd0: Process's only callee of this shape, where Android calls FindObjectToSteal. PC looks twice as far ahead
// and around (3 where Android has 1.5, and 4.5 for the squared radius)
CObject *CPlayerInfo::FindObjectToSteal(CPed *pPed)
{
    CObject *pObject;
    CObject *pBestObject = NULL;
    float fBestValue = 1000.0f;

    CVector vecTargetPos = pPed->GetPosition() + 0.5f * pPed->m_pMat->GetForward() * 3.0f;
    CVector vecTempOffset;

    float MinX = vecTargetPos.x - 3.0f;
    float MaxX = vecTargetPos.x + 3.0f;
    float MinY = vecTargetPos.y - 3.0f;
    float MaxY = vecTargetPos.y + 3.0f;

    Int32 nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    Int32 nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    Int32 nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    Int32 nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (Int32 LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (Int32 LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CPtrNode *pNode = CWorld::GetRepeatSector(LoopX, LoopY).GetOverlapObjectPtrList().GetHeadPtr();
            while (pNode)
            {
                pObject = (CObject *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                vecTempOffset = pObject->GetPosition() - vecTargetPos;

                if (pObject->m_nObjectFlags.bIsStealable && pObject->GetScanCode() != CWorld::GetCurrentScanCode() &&
                    vecTempOffset.MagnitudeSqr() < 4.5f)
                {
                    float fValue = CMaths::Abs(DotProduct(vecTempOffset, pPed->GetMatrix().GetRight())) * 3.0f;
                    if (DotProduct(vecTempOffset, pPed->GetMatrix().GetForward()) < 0.0f)
                        fValue += 10.0f - DotProduct(vecTempOffset, pPed->GetMatrix().GetForward());
                    else
                        fValue += DotProduct(vecTempOffset, pPed->GetMatrix().GetForward());

                    if (fValue < fBestValue)
                        pBestObject = pObject;
                }
            }
        }
    }
    return pBestObject;
}

CVector CPlayerInfo::GetSpeed()
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return pPed->m_pMyVehicle->GetMoveSpeed();
    return pPed->GetMoveSpeed();
}

CVector CPlayerInfo::GetPos()
{
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        return pPed->m_pMyVehicle->GetPosition();
    return pPed->GetPosition();
}

CVector FindPlayerCoors(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (!CWorld::Players[Player].pPed)
        return CVector(0.0f, 0.0f, 0.0f);

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle->GetPosition();
    return CWorld::Players[Player].pPed->GetPosition();
}

const CVector &FindPlayerSpeed(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle->GetMoveSpeed();
    return CWorld::Players[Player].pPed->GetMoveSpeed();
}

CVehicle *FindPlayerVehicle(Int32 Player, bool bReturnRemoteVehicle)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    // nested as libGTASA's rows have it (player.cpp:1516 at columns 6 and 30, the pPed test alone): its bInVehicle test
    // (1518:7) has one column, the condition's, which a positive test gives under r15c (Android's `!` gives two, the
    // `!` and the load), and the remote test (1523) is a depth further in
    if (CWorld::Players[Player].pPed)
    {
        if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle)
        {
            // the remote-controlled vehicle (an RC car or plane) counts as the player's vehicle when asked for
            if (bReturnRemoteVehicle && CWorld::Players[Player].pRemoteVehicle)
                return CWorld::Players[Player].pRemoteVehicle;
            return CWorld::Players[Player].pPed->m_pMyVehicle;
        }
    }
    return NULL;
}

CEntity *FindPlayerEntity(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CWorld::Players[Player].pPed->m_nPedFlags.bInVehicle && CWorld::Players[Player].pPed->m_pMyVehicle)
        return CWorld::Players[Player].pPed->m_pMyVehicle;
    return CWorld::Players[Player].pPed;
}

CTrain *FindPlayerTrain(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (FindPlayerVehicle(Player) &&
        FindPlayerVehicle(Player)->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return (CTrain *)FindPlayerVehicle(Player);
    return NULL;
}

// PC has no CHID::GetInstanceIndex() check
CPlayerPed *FindPlayerPed(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;
    return CWorld::Players[Player].pPed;
}

CWanted *FindPlayerWanted(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;
    return CWorld::Players[Player].PlayerPedData.m_Wanted;
}

const CVector &FindPlayerCentreOfWorld(Int32 Player)
{
    if (Player < 0)
        Player = CWorld::PlayerInFocus;

    if (CCarCtrl::bCarsGeneratedAroundCamera)
        return TheCamera.GetPosition();
    if (CWorld::Players[Player].pRemoteVehicle)
        return CWorld::Players[Player].pRemoteVehicle->GetPosition();
    // Fix from SilentPatch (MIT, by Silent): PC asks for the player in focus's vehicle here, not Player's, so in two
    // player mode the second player in a car was centred on the first player's car (the radar's arrows below,
    // CRadar::DrawBlips)
    if (FindPlayerVehicle(Player))
        return FindPlayerVehicle(Player)->GetPosition();
    return CWorld::Players[Player].pPed->GetPosition();
}

const CVector &FindPlayerCentreOfWorld_NoSniperShift(Int32 Player)
{
    if (CCarCtrl::bCarsGeneratedAroundCamera)
        return TheCamera.GetPosition();
    if (CWorld::Players[Player].pRemoteVehicle)
        return CWorld::Players[Player].pRemoteVehicle->GetPosition();
    if (FindPlayerVehicle(Player))
        return FindPlayerVehicle(Player)->GetPosition();
    if (CWorld::Players[Player].pPed)
        return CWorld::Players[Player].pPed->GetPosition();
    return NullVec;
}

CVector FindPlayerCentreOfWorldForMap(Int32 Player)
{
    CVector playerPosn = FindPlayerCentreOfWorld(Player);
    CEntryExitManager::GetPositionRelativeToOutsideWorld(playerPosn);
    return playerPosn;
}

float FindPlayerHeading(Int32 Player)
{
    if (CWorld::Players[Player].pRemoteVehicle)
        return CWorld::Players[Player].pRemoteVehicle->GetHeading();
    if (FindPlayerVehicle(Player))
        return FindPlayerVehicle(Player)->GetHeading();
    return CWorld::Players[Player].pPed->GetHeading();
}

float FindPlayerHeight()
{
    return CWorld::Players[CWorld::PlayerInFocus].pPed->GetPosition().z;
}

Bool8 CPlayerInfo::IsRestartingAfterDeath()
{
    return PlayerState == PLAYERSTATE_HASDIED;
}

Bool8 CPlayerInfo::IsRestartingAfterArrest()
{
    return PlayerState == PLAYERSTATE_HASBEENARRESTED;
}

Bool8 CPlayerInfo::IsRestartingAfterMissionFailed()
{
    return PlayerState == PLAYERSTATE_FAILEDMISSION;
}

void CPlayerInfo::KillPlayer()
{
    char *pText;

    if (PlayerState != PLAYERSTATE_PLAYING)
        return;

    PlayerState = PLAYERSTATE_HASDIED;
    CDarkel::ResetOnPlayerDeath();
    pText = TheText.Get("DEAD");
    CMessages::AddBigMessage(pText, 4000, 2);
    CStats::IncrementStat(TIMES_DIED, 1.0f);
    CGangWars::EndGangWar(false);
}

void CPlayerInfo::ArrestPlayer()
{
    if (PlayerState != PLAYERSTATE_PLAYING)
        return;

    PlayerState = PLAYERSTATE_HASBEENARRESTED;
    m_nBustedAudioStatus = 0;
    CDarkel::ResetOnPlayerDeath();
    CStats::IncrementStat(TIMES_ARRESTED, 1.0f);
    CGangWars::EndGangWar(false);
}

// PC's SetHelpMessage takes no label, its muscle loss is 25 as its fat loss is, and starving costs 2 health
void CPlayerInfo::WorkOutEnergyFromHunger()
{
    if (CCheat::IsCheatActive(CCheat::NOFOOD_CHEAT))
        return;

    static bool8 message_displayed = false;
    static uint8 lastGameClockHours = CClock::GetGameClockHours();
    static uint8 time_start_muscle_dec = 0;

    if (CPad::GetPad(0)->IsDisabled() || CMenuSystem::NumMenusInUse() || TheCamera.m_WideScreenOn ||
        CCutsceneMgr::IsCutsceneRunning() || CGameLogic::IsCoopGameGoingOn() || pRemoteVehicle || pPed == NULL ||
        pPed->m_pAttachToEntity)
        return;

    // TimeLastEaten counts game hours since the player last ate
    if (CClock::GetGameClockHours() != lastGameClockHours)
    {
        if (TimeLastEaten == 0)
            time_start_muscle_dec = 0;
        TimeLastEaten++;
    }

    if (TimeLastEaten > PLAYER_HUNGRY_HOURS)
    {
        if (CClock::GetGameClockHours() != lastGameClockHours)
        {
            pPed->Say(CONTEXT_GLOBAL_STOMACH_RUMBLE, 0, 1.0f, false, false, false);
            CPad::GetPad(0)->StartShake(400, 110, 0);

            if (!message_displayed)
            {
                CHud::SetHelpMessage(TheText.Get("NOTEAT"), true, false, true);
                message_displayed = true;
            }
            else
            {
                bool8 stat_changed = false;
                if (CStats::GetStatValue(FAT) > 0.0f)
                {
                    CStats::DecrementStat(FAT, PLAYER_HUNGRY_STAT_LOSS);
                    CStats::DisplayScriptStatUpdateMessage(false, FAT, PLAYER_HUNGRY_STAT_LOSS);
                    stat_changed = true;
                    if (!time_start_muscle_dec)
                        time_start_muscle_dec = TimeLastEaten + PLAYER_HUNGRY_MUSCLE_DELAY_HOURS;
                }

                if (CStats::GetStatValue(BODY_MUSCLE) > 0 &&
                    (TimeLastEaten > time_start_muscle_dec || time_start_muscle_dec == 0))
                {
                    CStats::DecrementStat(BODY_MUSCLE, PLAYER_HUNGRY_STAT_LOSS);
                    CStats::DisplayScriptStatUpdateMessage(false, BODY_MUSCLE, PLAYER_HUNGRY_STAT_LOSS);
                    stat_changed = true;
                }
                if (!stat_changed)
                    pPed->m_nHealth -= 2.0f;
            }
        }
    }
    else
        message_displayed = false;

    if (CClock::GetGameClockHours() != lastGameClockHours)
        lastGameClockHours = CClock::GetGameClockHours();
}

void CPlayerInfo::PlayerFailedCriticalMission()
{
    if (PlayerState != PLAYERSTATE_PLAYING)
        return;

    PlayerState = PLAYERSTATE_FAILEDMISSION;
    CGameLogic::GameState = CGameLogic::GAMESTATE_FAILEDMISSION;
    CGameLogic::TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
    CDarkel::ResetOnPlayerDeath();
}

void CPlayerInfo::CancelPlayerEnteringCars(CVehicle *pSpecificCar)
{
}

// PC turns replays off while the player is safe, and has no m_bFreeAiming reset
void CPlayerInfo::MakePlayerSafe(bool bSafeState, float ExtinguishRange)
{
    CPad *pPad = pPed->GetPadFromPlayer();

    if (bSafeState)
    {
        PlayerPedData.m_Wanted->m_EverybodyBackOff = true;
        CWorld::StopAllLawEnforcersInTheirTracks();
        pPad->DisableControlsScript();
        CPad::StopPadsShaking();

        pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
        pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
        pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;
        pPed->SetPlayerCanBeDamaged(false);

        pPed->ClearAdrenaline();
        if (PlayerPedData.m_fSprintEnergy < 0.0f)
            PlayerPedData.m_fSprintEnergy = 0.0f;

        pPed->GetPedIntelligence()->ClearTasks(true, false);

        gFireManager.ExtinguishPoint(GetPos(), ExtinguishRange);
        CExplosion::RemoveAllExplosionsInArea(GetPos(), 4000.0f);
        CProjectileInfo::RemoveAllProjectiles();
        CWorld::SetAllCarsCanBeDamaged(false);
        CWorld::ExtinguishAllCarFiresInArea(GetPos(), ExtinguishRange);
        CReplay::DisableReplays();
        pPed->ClearWeaponTarget();
    }
    else
    {
        PlayerPedData.m_Wanted->m_EverybodyBackOff = false;
        pPad->EnableControlsScript();

        pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = false;
        pPed->m_nPhysicalFlags.bNotDamagedByBullets = false;
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = false;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = false;
        pPed->m_nPhysicalFlags.bNotDamagedByCollisions = false;
        pPed->m_nPhysicalFlags.bNotDamagedByMelee = false;
        pPed->SetPlayerCanBeDamaged(true);

        CWorld::SetAllCarsCanBeDamaged(true);
        CReplay::EnableReplays();
    }
}

void CPlayerInfo::BlowUpRCBuggy(bool bCauseExplosion)
{
    if (!pRemoteVehicle || pRemoteVehicle->m_nFlags.bRemoveFromWorld)
        return;

    CRemote::TakeRemoteControlledCarFromPlayer(bCauseExplosion);
    if (bCauseExplosion)
        pRemoteVehicle->BlowUpCar(FindPlayerPed(), false);
}

void CPlayerInfo::SetPlayerSkin(const char *pSkinName)
{
    strncpy(m_skinName, pSkinName, PLAYER_SKIN_NAME_LEN);
    LoadPlayerSkin();
}

void CPlayerInfo::LoadPlayerSkin()
{
    DeletePlayerSkin();
    m_pSkinTexture = CPlayerSkin::GetSkinTexture(m_skinName);
}

void CPlayerInfo::DeletePlayerSkin()
{
    if (m_pSkinTexture)
    {
        RwTextureDestroy(m_pSkinTexture);
        m_pSkinTexture = NULL;
    }
}

void CPlayerInfo::AddHealth(Int32 Amount)
{
    pPed->m_nHealth = MAX(pPed->m_nHealth, MIN(pPed->m_nHealth + Amount, (float)MaxHealth));
}

void CPlayerInfo::StreamParachuteWeapon(bool bAllowParachute)
{
    if (CGameLogic::IsCoopGameGoingOn() && bAllowParachute)
        return;

    if (bAllowParachute)
    {
        if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle &&
            (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE ||
             pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI))
        {
            if (m_nRequireParachuteTimer > CTimer::GetTimeElapsedInMilliseconds())
                m_nRequireParachuteTimer -= CTimer::GetTimeElapsedInMilliseconds();
            else if (pPed->m_pMyVehicle->GetPosition().z - TheCamera.CalculateGroundHeight(0) >
                     PLAYER_GET_PARACHUTE_HEIGHT)
                m_nRequireParachuteTimer = 5000;
            else
                m_nRequireParachuteTimer = 0;
        }

        if (m_nRequireParachuteTimer > 0)
        {
            CStreaming::RequestModel(MODEL_GUN_PARA, STRFLAG_MISSION_REQUIRED);
            m_bParachuteReferenced = true;
            return;
        }
    }

    if (m_bParachuteReferenced)
    {
        CStreaming::SetModelIsDeletable(MODEL_GUN_PARA);
        m_bParachuteReferenced = false;
        m_nRequireParachuteTimer = 0;
    }
}

void CPlayerInfo::GivePlayerParachute()
{
    if (m_nRequireParachuteTimer > 0 && CStreaming::HasModelLoaded(MODEL_GUN_PARA))
    {
        pPed->GiveWeapon(WEAPONTYPE_PARACHUTE, 1, true);
        pPed->m_eStoredWeapon = WEAPONTYPE_PARACHUTE;
    }
}

// PC reads bInvertLook4Pad, and folds the half field of view into one PI / 360. CCamera::FindCamFOV's label is still
// the placeholder CCamera__GetZoomFactor (its callers, CPickups::PictureTaken and this, are Android's FindCamFOV's).
void CPlayerCrossHair::Update(Int32 PlayerIndex, CPad *pPad)
{
    if (!bActivated)
        return;

    TargetX += CTimer::GetTimeStep() * pPad->GetSteeringLeftRight() / 3000.0f;
    if (CPad::bInvertLook4Pad)
        TargetY += CTimer::GetTimeStep() * pPad->GetSteeringUpDown() / 3000.0f;
    else
        TargetY -= CTimer::GetTimeStep() * pPad->GetSteeringUpDown() / 3000.0f;

    if (TargetX > 0.9f)
        TargetX = 0.9f;
    if (TargetX < -0.9f)
        TargetX = -0.9f;
    if (TargetY > 0.9f)
        TargetY = 0.9f;
    if (TargetY < -0.9f)
        TargetY = -0.9f;

    if (pPad->GetCarGunFired())
    {
        CamShakeNoPos(&TheCamera, 0.2f);

        CVector TargetCoors;
        TargetCoors = TheCamera.m_cameraMatrix.GetForward() -
                      TheCamera.m_cameraMatrix.GetRight() * TargetX *
                          CMaths::Tan(TheCamera.FindCamFOV() * (PI / 360.0f)) * CDraw::GetWideScreenScale() -
                      TheCamera.m_cameraMatrix.GetUp() *
                          (TargetY * CMaths::Tan(TheCamera.FindCamFOV() * (PI / 360.0f)) / CDraw::GetAspectRatio());
        TargetCoors *= 200.0f;
        TargetCoors += TheCamera.m_cameraMatrix.GetTranslate();

        CWeapon tempWeapon(WEAPONTYPE_M4, 5000);
        CVector vecFirePos = TheCamera.GetPosition();
        bool bTemp = CWorld::Players[PlayerIndex].pPed->m_nPedFlags.bDoomAim;
        CWorld::Players[PlayerIndex].pPed->m_nPedFlags.bDoomAim = false;
        tempWeapon.FireInstantHit(CWorld::Players[PlayerIndex].pPed, &vecFirePos, &vecFirePos, NULL, &TargetCoors, NULL,
                                  true, true);
        CWorld::Players[PlayerIndex].pPed->m_nPedFlags.bDoomAim = bTemp;
    }
}

// PC draws the sprites at a depth of 100, not 10
void CPlayerCrossHair::Render(Int32 PlayerIndex)
{
    if (bActivated)
    {
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVDESTALPHA);

        // libGTASA's DWARF has Cor as a function-local static (its DIE before the parameters, no location), declared
        // here in the bActivated block (2269, between the render states on 2263-2267 and 2270): the corona texture's
        // index, 8, which clang folded (Android's gpCoronaTexture[8]) as nothing writes it. PC reads it (8cdf1c, ahead
        // of CPlayerInfo::Process's statics) (was the invented global CrossHairCoronaIndex)
        static Int32 Cor = 8;

        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(gpCoronaTexture[Cor]));

        UInt32 R, G, B;
        if (PlayerIndex != 0)
        {
            R = 50;
            G = 0;
            B = 255;
        }
        else
        {
            R = 0;
            G = 255;
            B = 50;
        }

        for (Int32 C = 4; C >= 1; C--)
        {
            OldTargetX[PlayerIndex][C] = OldTargetX[PlayerIndex][C - 1];
            OldTargetY[PlayerIndex][C] = OldTargetY[PlayerIndex][C - 1];
            // A fix of PC's own bug (#4427): PC read row 2, past the end of OldTime (into OldTargetY, the next static),
            // not PlayerIndex's. Only OldTime[..][0] is read, so nothing shows the difference
            OldTime[PlayerIndex][C] = OldTime[PlayerIndex][C - 1];
        }
        OldTargetX[PlayerIndex][0] = TargetX;
        OldTargetY[PlayerIndex][0] = TargetY;
        OldTime[PlayerIndex][0] = CTimer::GetTimeInMilliseconds();

        for (Int32 C = 0; C < 5; C++)
        {
            float Rotation = PI / 4.0f;
            float Scale = CMaths::Sin((OldTime[PlayerIndex][0] & 1023) * (TWOPI / 1024.0f)) * 0.2f + 1.0f;
            for (Int32 Bla = 0; Bla < 3; Bla++)
            {
                for (Int32 Four = 0; Four < 4; Four++)
                {
                    float X = (1.0f + OldTargetX[PlayerIndex][C]) * RsGlobal.screenWidth * 0.5f +
                              Scale * (Bla * 10.0f + 20.0f) * CMaths::Sin(Rotation + Four * (PI / 2.0f));
                    float Y = (1.0f + OldTargetY[PlayerIndex][C]) * RsGlobal.screenHeight * 0.5f +
                              Scale * (Bla * 10.0f + 20.0f) * CMaths::Cos(Rotation + Four * (PI / 2.0f));
                    CSprite::RenderOneXLUSprite_Rotate_Aspect(X, Y, 100.0f, 15.0f, 15.0f, R, G, B, 255, 0.01f, 0.0f,
                                                              255);
                }
            }
            R /= 2;
            G /= 2;
            B /= 2;
        }

        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    }
}

CPlayerPedData::CPlayerPedData()
{
    m_Wanted = NULL;
    m_pClothes = NULL;
    m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
    SetInitialState();
    m_pSpecialAtomic = NULL;
    m_FireHSMissilePressedTime = 0;
    m_LastHSMissileTarget = NULL;
    m_LastHSMissileLOSTime = 0;
    m_bLastHSMissileLOS = true;
}

CPlayerPedData::~CPlayerPedData()
{
    if (m_Wanted)
    {
        delete m_Wanted;
        m_Wanted = NULL;
    }
    if (m_pClothes)
    {
        delete m_pClothes;
        m_pClothes = NULL;
    }
}

void CPlayerPedData::SetInitialState()
{
    m_ArrestingOfficer = NULL;
    m_vecFightMovement = CVector2D(0.0f, 0.0f);
    m_moveBlendRatio = 0.0f;
    m_nChosenWeapon = 0;
    m_nStandStillTimer = 0;
    m_bStoppedMoving = false;
    m_bAdrenaline = false;
    m_nCarDangerCounter = 0;
    m_pDangerCar = NULL;
    m_bHaveTargetSelected = false;
    m_nHitAnimDelayTimer = 0;
    m_fAttackButtonCounter = 0.0f;
    m_bFreeAiming = false;
    m_AdrenalineEndTime = 0;
    m_nDrunkenness = 0;
    m_bFadeDrunkenness = false;
    m_nDrugLevel = 0;
    m_nScriptLimitToGangSize = 99;
    m_fFPSMoveHeading = 0.0f;
    m_fLookPitch = 0.0f;
    m_fSkateBoardSpeed = 0.0f;
    m_fGunSpinSpeed = 0.0f;
    m_fGunSpinAngle = 0.0f;
    m_LastTimeFiring = 0;
    m_nTargetBone = 0;
    m_vecTargetBoneOffset = CVector(0.0f, 0.0f, 0.0f);
    m_busFaresCollected = 0;
    m_bPlayerSprintDisabled = false;
    m_bDontAllowWeaponChange = false;
    m_bInVehicleDontAllowWeaponChange = false;
    m_bForceInteriorLighting = false;
    m_DPadDownPressedInMilliseconds = 0;
    m_DPadUpPressedInMilliseconds = 0;
    m_JustBeenSnacking = false;
    bCanBeDamaged = true;
    m_bRenderWeapon = true;
    m_playersGangActive = true;
    m_wetness = 0;
    m_fSprintEnergy = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_SPRINT_ENERGY);
    m_fSprintControlCounter = 0.0f;
    m_fBreath = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_BREATH_UNDERWATER);
    m_bRequireHandleBreath = false;
    m_FireHSMissilePressedTime = 0;
    m_LastHSMissileTarget = NULL;
    m_LastHSMissileLOSTime = 0;
    m_bLastHSMissileLOS = true;
    m_pCurrentProstitutePed = NULL;
    m_pLastProstituteShagged = NULL;
    m_nModelIndexOfLastBuildingShot = -1;
}

void CPlayerPedData::AllocateData()
{
    if (!m_Wanted)
        m_Wanted = new CWanted();
    m_Wanted->Initialise();

    if (!m_pClothes)
        m_pClothes = new CPedClothesDesc;
    m_pClothes->Initialise();
}

void CPlayerPedData::DeAllocateData()
{
    if (m_Wanted)
        delete m_Wanted;
    m_Wanted = NULL;
    if (m_pClothes)
        delete m_pClothes;
    m_pClothes = NULL;
}

// Android's taxi-fare while loop, which cl turns into the division by 1000 (one second at a time, so Score's add and
// TaxiTimer's are the loop's, and Score is loaded ahead of the division into the register that otherwise holds 0x100).
// The if with `Difference / 1000` written out gave the same instructions but Score's load after the division (mrank,
// 2026-11-13). MIN and MAX take the constant first, as the original compares that way round, and the other player's
// vehicle goes to the driver or the passenger with an if/else, as the original reloads the passenger's NULL.
// PC's differs from Android's: it does nothing while a replay plays back, has no touch widgets, no co-op passenger or
// put-down timer, and no bGetOject. The whole exit, pick-up and enter-vehicle block waits for the exit button (CPad's
// with no arguments), which is read before m_bTryingToExitCar is cleared. Its stats differ too: a wheelie or stoppie
// counts when either back (or front) wheel is down, and swimming when walk left/right or accelerate is held.
void CPlayerInfo::Process(Int32 PlayerNumber)
{
    CPad *pPad;
    float MinX, MinY, MaxX, MaxY;
    Int32 nLeft, nTop, nRight, nBottom;
    Int32 LoopX, LoopY;
    UInt32 CurrentTime, Difference;
    Bool8 ResetTaxiTimer = TRUE;  // unused: libGTASA's DWARF (249, const 1)

    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    pPad = CPad::GetPad(PlayerNumber);

    // taxi fares: a point for every second spent driving passengers around
    if (bTaxiTimerScore && pPed->m_nPedFlags.bInVehicle &&
        (pPed->m_pMyVehicle->GetModelIndex() == MODEL_TAXI || pPed->m_pMyVehicle->GetModelIndex() == MODEL_CABBIE) &&
        pPed->m_pMyVehicle->pDriver == pPed && pPed->m_pMyVehicle->m_nNumPassengers > 0)
    {
        CurrentTime = CTimer::GetTimeInMilliseconds();
        Difference = CurrentTime - TaxiTimer;
        while (Difference >= 1000)
        {
            Score++;
            TaxiTimer += 1000;
            Difference -= 1000;
        }
    }
    else
        TaxiTimer = CTimer::GetTimeInMilliseconds();

    // two-wheel, wheelie and stoppie records: a suspension ratio at BILLS_EXTENSION_LIMIT is a wheel off the ground
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
    {
        if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        {
            CAutomobile *pCar = (CAutomobile *)pPed->m_pMyVehicle;

            if (pCar->nNoOfContactWheels < 3)
                nCarLess3WheelCounter += CTimer::GetTimeElapsedInMilliseconds();
            else
                nCarLess3WheelCounter = 0;

            if (pCar->m_aRatioHistory[2] == BILLS_EXTENSION_LIMIT && pCar->m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT)
            {
                if (pCar->m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT &&
                    pCar->m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT && pCar->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nCarTwoWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fCarTwoWheelDist += pCar->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.5f);
                }
                else if (nCarTwoWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                    {
                        nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                        fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                        CStats::SetNewRecordStat(LONGEST_2WHEEL_TIME, (Int32)(nCarTwoWheelCounter / 1000));
                        CStats::SetNewRecordStat(LONGEST_2WHEEL_DIST, fCarTwoWheelDist);
                    }
                    nCarTwoWheelCounter = 0;
                    fCarTwoWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (pCar->m_aRatioHistory[0] == BILLS_EXTENSION_LIMIT &&
                     pCar->m_aRatioHistory[1] == BILLS_EXTENSION_LIMIT)
            {
                if (pCar->m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT &&
                    pCar->m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT && pCar->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nCarTwoWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fCarTwoWheelDist += pCar->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.5f);
                }
                else if (nCarTwoWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                    {
                        nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                        fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                        CStats::SetNewRecordStat(LONGEST_2WHEEL_TIME, (Int32)(nCarTwoWheelCounter / 1000));
                        CStats::SetNewRecordStat(LONGEST_2WHEEL_DIST, fCarTwoWheelDist);
                    }
                    nCarTwoWheelCounter = 0;
                    fCarTwoWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (nCarTwoWheelCounter > 0)
            {
                if (nCarTwoWheelCounter >= PLAYER_TWO_WHEELS_MIN_RECORD_TIME)
                {
                    nBestCarTwoWheelsTimeMs = nCarTwoWheelCounter;
                    fBestCarTwoWheelsDistM = fCarTwoWheelDist;
                    CStats::SetNewRecordStat(LONGEST_2WHEEL_TIME, (Int32)(nCarTwoWheelCounter / 1000));
                    CStats::SetNewRecordStat(LONGEST_2WHEEL_DIST, fCarTwoWheelDist);
                }
                nCarTwoWheelCounter = 0;
                fCarTwoWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }

            nBikeRearWheelCounter = 0;
            nBikeFrontWheelCounter = 0;
        }
        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        {
            CBike *pBike = (CBike *)pPed->m_pMyVehicle;

            if (pBike->m_aRatioHistory[0] == BILLS_EXTENSION_LIMIT &&
                pBike->m_aRatioHistory[1] == BILLS_EXTENSION_LIMIT && nBikeFrontWheelCounter == 0)
            {
                // wheelie
                if (pBike->m_aRatioHistory[2] < BILLS_EXTENSION_LIMIT ||
                    pBike->m_aRatioHistory[3] < BILLS_EXTENSION_LIMIT && pBike->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nBikeRearWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fBikeRearWheelDist += pBike->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.2f);
                }
                else if (nBikeRearWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nBikeRearWheelCounter >= PLAYER_WHEELIE_MIN_RECORD_TIME)
                    {
                        nBestBikeWheelieTimeMs = nBikeRearWheelCounter;
                        fBestBikeWheelieDistM = fBikeRearWheelDist;
                        CStats::SetNewRecordStat(LONGEST_WHEELIE_TIME, (Int32)(nBikeRearWheelCounter / 1000));
                        CStats::SetNewRecordStat(LONGEST_WHEELIE_DIST, fBikeRearWheelDist);
                    }
                    nBikeRearWheelCounter = 0;
                    fBikeRearWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else if (nBikeRearWheelCounter > 0)
            {
                if (nBikeRearWheelCounter >= PLAYER_WHEELIE_MIN_RECORD_TIME)
                {
                    nBestBikeWheelieTimeMs = nBikeRearWheelCounter;
                    fBestBikeWheelieDistM = fBikeRearWheelDist;
                    CStats::SetNewRecordStat(LONGEST_WHEELIE_TIME, (Int32)(nBikeRearWheelCounter / 1000));
                    CStats::SetNewRecordStat(LONGEST_WHEELIE_DIST, fBikeRearWheelDist);
                }
                nBikeRearWheelCounter = 0;
                fBikeRearWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }
            else if (pBike->m_aRatioHistory[2] == BILLS_EXTENSION_LIMIT &&
                     pBike->m_aRatioHistory[3] == BILLS_EXTENSION_LIMIT)
            {
                // stoppie
                if (pBike->m_aRatioHistory[0] < BILLS_EXTENSION_LIMIT ||
                    pBike->m_aRatioHistory[1] < BILLS_EXTENSION_LIMIT && pBike->GetDamageImpulseMagnitude() == 0.0f)
                {
                    nBikeFrontWheelCounter += CTimer::GetTimeElapsedInMilliseconds();
                    fBikeFrontWheelDist += pBike->m_fTrueDistanceTravelled;
                    nTempBufferCounter = MAX(0.0f, nTempBufferCounter + CTimer::GetTimeElapsedInMilliseconds() * -0.2f);
                }
                else if (nBikeFrontWheelCounter > 0 && nTempBufferCounter < PLAYER_STUNT_GRACE_TIME)
                    nTempBufferCounter += CTimer::GetTimeElapsedInMilliseconds();
                else
                {
                    if (nBikeFrontWheelCounter >= PLAYER_STOPPIE_MIN_RECORD_TIME)
                    {
                        nBestBikeStoppieTimeMs = nBikeFrontWheelCounter;
                        fBestBikeStoppieDistM = fBikeFrontWheelDist;
                        CStats::SetNewRecordStat(LONGEST_STOPPIE_TIME, (Int32)(nBikeFrontWheelCounter / 1000));
                        CStats::SetNewRecordStat(LONGEST_STOPPIE_DIST, fBikeFrontWheelDist);
                    }
                    nBikeFrontWheelCounter = 0;
                    fBikeFrontWheelDist = 0.0f;
                    nTempBufferCounter = 0;
                }
            }
            else
            {
                if (nBikeFrontWheelCounter >= PLAYER_STOPPIE_MIN_RECORD_TIME)
                {
                    nBestBikeStoppieTimeMs = nBikeFrontWheelCounter;
                    fBestBikeStoppieDistM = fBikeFrontWheelDist;
                    CStats::SetNewRecordStat(LONGEST_STOPPIE_TIME, (Int32)(nBikeFrontWheelCounter / 1000));
                    CStats::SetNewRecordStat(LONGEST_STOPPIE_DIST, fBikeFrontWheelDist);
                }
                nBikeFrontWheelCounter = 0;
                fBikeFrontWheelDist = 0.0f;
                nTempBufferCounter = 0;
            }

            nCarTwoWheelCounter = 0;
            nCarLess3WheelCounter = 0;
        }
        else
        {
            nCarTwoWheelCounter = 0;
            nCarLess3WheelCounter = 0;
            nBikeRearWheelCounter = 0;
            nBikeFrontWheelCounter = 0;
            nTempBufferCounter = 0;
        }
    }
    else
    {
        nCarTwoWheelCounter = 0;
        nCarLess3WheelCounter = 0;
        nBikeRearWheelCounter = 0;
        nBikeFrontWheelCounter = 0;
        nTempBufferCounter = 0;
    }

    WorkOutEnergyFromHunger();

    // the displayed score catches up with the real one
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The HUD's money counter rolls
    // towards the real money by a fixed step (12345, 1234, 123, 42 or 1, by the gap) once a frame, so +$1,000 took
    // 2.28 s to count up at 25 fps, 0.41 s at 140 and 0.19 s at 300. Here a step is taken once a frame that starts a
    // new DISPLAY_SCORE_STEP_MS of the game clock, one of PC's 25 fps frames, so at 25 fps nothing changes
    if (DisplayScore != Score &&
        CTimer::IsNewStep(DISPLAY_SCORE_STEP_MS))
    {
        Int32 Diff, AbsDiff, Change;
        Diff = Score - DisplayScore;
        AbsDiff = Diff < 0 ? -Diff : Diff;
        if (AbsDiff > 100000)
            Change = 12345;
        else if (AbsDiff > 10000)
            Change = 1234;
        else if (AbsDiff > 1000)
            Change = 123;
        else if (AbsDiff > 50)
            Change = 42;
        else
            Change = 1;
        if (Diff < 0)
            DisplayScore -= Change;
        else
            DisplayScore += Change;
    }

    pPed->m_nMaxHealth = CStats::GetFatAndMuscleModifier(STAT_MODIFIER_MAX_HEALTH);
    MaxHealth = pPed->m_nMaxHealth;

    if (pPed->m_nPedFlags.bInVehicle && CStats::GetStatValue(FLYING_SKILL) >= 400.0f)
        StreamParachuteWeapon(true);
    else if (m_bParachuteReferenced)
        StreamParachuteWeapon(false);

    if (EVERY_N_FRAMES(16))
    {
        if (pPed->m_nPedFlags.bInVehicle)
        {
            RoadDensityAroundPlayer =
                ThePaths.CalcRoadDensity(pPed->m_pMyVehicle->GetPosition().x, pPed->m_pMyVehicle->GetPosition().y);
        }
        else
        {
            RoadDensityAroundPlayer = ThePaths.CalcRoadDensity(pPed->GetPosition().x, pPed->GetPosition().y);
        }
    }
    RoadDensityAroundPlayer = (RoadDensityAroundPlayer - 1.0f) * 0.6f + 1.0f;
    RoadDensityAroundPlayer = MAX(0.5f, RoadDensityAroundPlayer);
    RoadDensityAroundPlayer = MIN(1.45f, RoadDensityAroundPlayer);

    // ME (#3296): libGTASA's CoopPassenger is mobile's co-op test here (`!TheCamera.IsTargetingActive(pPed) ||
    // CoopPassenger`, Android's text); PC tests the pad's target button (rvn2, 2026-11-21)
    if (!pPad->GetTarget() && pPed->m_nPedFlags.bCanExitCar && !pPed->m_nPedFlags.bUsingMobilePhone &&
        (pPad->ExitVehicleJustDown() ||
         (m_bTryingToExitCar && pPad->GetExitVehicle() && pPed->m_nPedFlags.bInVehicle)))
    {
        m_bTryingToExitCar = false;

        if (pPed->m_nPedFlags.bInVehicle)
        {
            // leave the vehicle
            if (pRemoteVehicle)
            {
            }
            else if (pPed->m_pMyVehicle->pEntityWeAreOnForVisibilityCheck &&
                     CBridge::ThisIsABridgeObjectMovingUp(
                         pPed->m_pMyVehicle->pEntityWeAreOnForVisibilityCheck->GetModelIndex()))
            {
            }
            else if (pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED &&
                     pPed->m_pMyVehicle->GetStatus() != STATUS_TRAIN_MOVING &&
                     pPed->m_pMyVehicle->m_eDoorLockState != CARLOCK_LOCKED_PLAYER_INSIDE)
            {
                CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                if (!pTaskActive || pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                {
                    if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                    {
                        pPed->GetPedIntelligence()->AddTaskPrimary(
                            new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false), false);
                        pPed->m_nPedFlags.bTryingToReachDryLand = true;
                    }
                    else if (pPed->m_pMyVehicle->CanPedStepOutCar(false) ||
                             pPed->m_pMyVehicle->CanPedJumpOutCar(pPed))
                    {
                        pPed->GetPedIntelligence()->AddTaskPrimary(
                            new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false), false);
                        m_bTryingToExitCar = true;
                        GivePlayerParachute();
                    }
                    else if (pPed->m_pMyVehicle->GetStatus() == STATUS_PLAYER)
                        m_bTryingToExitCar = true;
                }
                else
                    m_bTryingToExitCar = true;
            }
        }
        else if (!pPed->m_pAttachToEntity)
        {
            // pick something up or get into a vehicle
            CObject *pStealObject = FindObjectToSteal(pPed);
            CTask *pTask = pPed->GetPedIntelligence()->GetTaskManager().GetSimplestActiveTask();
            CTaskSimpleHoldEntity *pTaskHold = pPed->GetPedIntelligence()->GetTaskHold(false);

            if (pTask->GetTaskType() != CTaskTypes::TASK_SIMPLE_CLIMB &&
                !pPed->GetPedIntelligence()->GetTaskFighting() && !(pTaskHold && pTaskHold->GetEntityBeingHeld()))
            {
                if (pStealObject)
                {
                    CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                    if (!pTaskActive || pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                    {
                        CTask *pTask = new CTaskComplexGoPickUpEntity(pStealObject, ANIM_CARRY_BOX);
                        CEventScriptCommand cEvent(TASK_PRIORITY_PRIMARY, pTask, false);
                        FindPlayerPed()->GetPedIntelligence()->AddEvent(cEvent, false);
                    }
                }
                else
                {
                    CVehicle *pTargetVehicle = NULL;
                    float CarCloseness = 0.0f;

                    MinX = pPed->GetPosition().x - 10.0f;
                    MaxX = pPed->GetPosition().x + 10.0f;
                    MinY = pPed->GetPosition().y - 10.0f;
                    MaxY = pPed->GetPosition().y + 10.0f;

                    nLeft = SECTOR_FROM_COORD(MinX);
                    nBottom = SECTOR_FROM_COORD(MinY);
                    nRight = SECTOR_FROM_COORD(MaxX);
                    nTop = SECTOR_FROM_COORD(MaxY);

                    CWorld::AdvanceCurrentScanCode();

                    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
                    {
                        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
                        {
                            FindClosestCarSectorList(CWorld::GetRepeatSector(LoopX, LoopY).GetOverlapVehiclePtrList(),
                                                     pPed, MinX, MinY, MaxX, MaxY, &CarCloseness, &pTargetVehicle);
                        }
                    }

                    if (pTargetVehicle && pTargetVehicle->GetVehicleType() == VEHICLE_TYPE_TRAILER &&
                        pTargetVehicle->m_pTowingVehicle)
                        pTargetVehicle = pTargetVehicle->m_pTowingVehicle;

                    // ME (#3296): libGTASA's pWidgetButtonEnterCar and vecVehicle are mobile's enter-car widget for the
                    // jet pack here (Android's text); PC drops it once a drivable car is found (rvn2, 2026-11-21)
                    if (pTargetVehicle && pTargetVehicle->CanBeDriven())
                    {
                        if (pPed->GetPedIntelligence()->GetTaskJetPack())
                            pPed->GetPedIntelligence()->GetTaskJetPack()->DropJetPack(pPed);

                        if (pTargetVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
                        {
                            CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                            if (pTaskActive && pTaskActive->GetTaskType() == CTaskTypes::TASK_COMPLEX_IN_WATER &&
                                pPed->GetPedIntelligence()->GetTaskSwim())
                            {
                                if (pTargetVehicle->GetModelIndex() == MODEL_SKIMMER || pTargetVehicle->GetModelIndex() == MODEL_VORTEX ||
                                    pTargetVehicle->GetModelIndex() == MODEL_SEASPAR || pTargetVehicle->GetModelIndex() == MODEL_LEVIATHN)
                                {
                                    int iDoor = 0;
                                    CVector vDoorPos;
                                    if (CCarEnterExit::GetNearestCarDoor(*pPed, *pTargetVehicle, vDoorPos, iDoor))
                                    {
                                        pPed->GetPedIntelligence()->GetTaskSwim()->SetPlayerSwimToTarget(vDoorPos,
                                                                                                         5000);
                                        pTaskActive = NULL;
                                    }
                                }
                            }

                            // ME (#3296): libGTASA's bFlameThrowerActive, bMinigunActive and bJetPackActive belong to
                            // mobile's extra guards on this test (widescreen, cutscene, firing, task types; Android's
                            // text); PC asks only whether the active task aborts (rvn2, 2026-11-21)
                            if (!pTaskActive ||
                                pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                            {
                                if (!CWorld::Players[1].pPed || CGameLogic::bPlayersCanBeInSeparateCars)
                                    pPed->GetPedIntelligence()->AddTaskPrimary(
                                        new CTaskComplexEnterCarAsDriver(pTargetVehicle), false);
                                else
                                {
                                    // two players: the second one gets in wherever the first one is
                                    Int32 OtherPlayer = (PlayerNumber + 1) % 2;
                                    CVehicle *pOtherGuyIsPassengerInThis = NULL;
                                    CVehicle *pOtherGuyIsDriverInThis = NULL;
                                    CTask *pDefaultTask =
                                        CWorld::Players[OtherPlayer].pPed->GetPedIntelligence()->GetTaskDefault();
                                    CTask *pPrimaryTask =
                                        CWorld::Players[OtherPlayer].pPed->GetPedIntelligence()->GetTaskPrimary();
                                    Int32 TaskType1 = 0;
                                    Int32 TaskType2 = 0;
                                    if (pDefaultTask)
                                        TaskType1 = pDefaultTask->GetTaskType();
                                    if (pPrimaryTask)
                                        TaskType2 = pPrimaryTask->GetTaskType();

                                    if (TaskType2 == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER)
                                        pOtherGuyIsDriverInThis =
                                            ((CTaskComplexEnterCarAsDriver *)pPrimaryTask)->GetTargetVehicle();
                                    else if (TaskType2 == CTaskTypes::TASK_COMPLEX_STEAL_CAR)
                                        pOtherGuyIsDriverInThis =
                                            ((CTaskComplexStealCar *)pPrimaryTask)->GetTargetVehicle();
                                    else if (TaskType2 == CTaskTypes::TASK_COMPLEX_DRAG_PED_FROM_CAR)
                                        pOtherGuyIsDriverInThis =
                                            ((CTaskComplexDragPedFromCar *)pPrimaryTask)->GetTargetVehicle();
                                    else if (TaskType2 == CTaskTypes::TASK_COMPLEX_ENTER_BOAT_AS_DRIVER)
                                        pOtherGuyIsDriverInThis =
                                            ((CTaskComplexEnterBoatAsDriver *)pPrimaryTask)->GetTargetVehicle();

                                    if (TaskType1 == CTaskTypes::TASK_SIMPLE_PLAYER_IN_CAR ||
                                        TaskType2 == CTaskTypes::TASK_SIMPLE_PLAYER_IN_CAR ||
                                        TaskType1 == CTaskTypes::TASK_SIMPLE_CAR_DRIVE ||
                                        TaskType2 == CTaskTypes::TASK_SIMPLE_CAR_DRIVE)
                                    {
                                        if (CWorld::Players[OtherPlayer].pPed->m_pMyVehicle->pDriver ==
                                            CWorld::Players[OtherPlayer].pPed)
                                            pOtherGuyIsDriverInThis = CWorld::Players[OtherPlayer].pPed->m_pMyVehicle;
                                        else
                                            pOtherGuyIsPassengerInThis =
                                                CWorld::Players[OtherPlayer].pPed->m_pMyVehicle;
                                    }
                                    if (TaskType2 == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
                                        pOtherGuyIsPassengerInThis =
                                            ((CTaskComplexEnterCarAsPassenger *)pPrimaryTask)->GetTargetVehicle();

                                    if (pOtherGuyIsDriverInThis == pTargetVehicle)
                                        pPed->GetPedIntelligence()->AddTaskPrimary(
                                            new CTaskComplexEnterCarAsPassenger(pTargetVehicle, 0, false), false);
                                    else if (pOtherGuyIsPassengerInThis == pTargetVehicle ||
                                             (!pOtherGuyIsDriverInThis && !pOtherGuyIsPassengerInThis))
                                        pPed->GetPedIntelligence()->AddTaskPrimary(
                                            new CTaskComplexEnterCarAsDriver(pTargetVehicle), false);
                                }
                            }
                        }
                        else if (!pTargetVehicle->pDriver)
                        {
                            CTask *pTaskActive = pPed->GetPedIntelligence()->GetTaskActive();
                            if (!pTaskActive ||
                                pTaskActive->MakeAbortable(pPed, CTask::ABORT_PRIORITY_URGENT, NULL))
                                pPed->GetPedIntelligence()->AddTaskPrimary(
                                    new CTaskComplexEnterCarAsDriver(pTargetVehicle), false);
                        }
                    }
                }
            }
        }
    }
    else
        m_bTryingToExitCar = false;

    // the RC vehicle blew up: fade out and back to the player
    if (bAfterRemoteVehicleExplosion)
    {
        UInt32 TimeSinceEvent, OldTimeSinceEvent;

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfRemoteVehicleExplosion;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfRemoteVehicleExplosion;
        // a second after the explosion: fade out
        if (OldTimeSinceEvent < 1000 && TimeSinceEvent >= 1000 && PlayerState == PLAYERSTATE_PLAYING &&
            bFadeAfterRemoteVehicleExplosion)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(1.0f, CCamera::FADE_OUT);
        }
        // two seconds after: back to the player, fading in
        if (TimeSinceEvent > 2000)
        {
            if (PlayerState == PLAYERSTATE_PLAYING && bFadeAfterRemoteVehicleExplosion)
            {
                TheCamera.RestoreWithJumpCut();
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(1.0f, CCamera::FADE_IN);
                TheCamera.Process();
                CTimer::Stop();
                CRenderer::RequestObjectsInFrustum(NULL, 0);
                CStreaming::LoadAllRequestedModels(false);
                CTimer::Update();
            }
            bAfterRemoteVehicleExplosion = false;
            if (CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle)
                CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle->m_nFlags.bRemoveFromWorld = true;
            CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle = NULL;
            if (FindPlayerVehicle())
                FindPlayerVehicle()->SetStatus(STATUS_PLAYER);
        }
    }

    // cars stuck upside down catch fire
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The check is made every 32
    // frames, and four checks in a row set the car on fire, so a car left on its roof caught fire after 5.1 s at 25 fps,
    // 1.1 s at 140 and 0.09 s uncapped. Here it's made every 32 of PC's 25 fps frames, 1280 ms of the game clock
    if (CTimer::IsNewStep(PLAYER_UPSIDE_DOWN_CHECK_MS))
    {
        if (FindPlayerVehicle() && pPed->m_nPedFlags.bInVehicle &&
            FindPlayerVehicle()->GetMatrix().GetUp().z < 0.0f &&
            FindPlayerVehicle()->m_vecMoveSpeed.Magnitude() < 0.05f &&
            (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
             FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BOAT) &&
            !FindPlayerVehicle()->m_nPhysicalFlags.bIsInWater)
        {
            if (FindPlayerVehicle()->GetMatrix().GetUp().z < -0.5f)
                TimesUpsideDownInARow += 2;
            else
                TimesUpsideDownInARow++;
        }
        else
            TimesUpsideDownInARow = 0;

        if (TimesUpsideDownInARow > PLAYER_MAX_UPSIDE_DOWN_CHECKS)
        {
            if (FindPlayerVehicle()->m_nVehicleFlags.bCanBeDamaged)
            {
                FindPlayerVehicle()->m_nHealth = MIN(VEHICLE_HEALTH_ON_FIRE - 1.0f, FindPlayerVehicle()->m_nHealth);
                if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                {
                    ((CAutomobile *)FindPlayerVehicle())->Damage.SetEngineStatus(DT_ENGINE_ON_FIRE);
                    ((CAutomobile *)FindPlayerVehicle())->pEntityThatSetUsOnFire = NULL;
                }
            }
        }
    }

    // distance travelled stats
    if (FindPlayerVehicle())
    {
        if (FindPlayerVehicle()->GetModelIndex() == MODEL_CADDY)
            CStats::IncrementStat(DIST_GOLF_CART, FindPlayerVehicle()->m_fTrueDistanceTravelled);
        else if (FindPlayerVehicle()->GetVehicleType() == VEHICLE_TYPE_BMX)
            CStats::IncrementStat(DIST_CYCLE, FindPlayerVehicle()->m_fTrueDistanceTravelled);
        else
        {
            if (FindPlayerVehicle()->GetVehicleAppearance() == APR_HELI)
                CStats::IncrementStat(DIST_HELICOPTOR, FindPlayerVehicle()->m_fTrueDistanceTravelled);
            if (FindPlayerVehicle()->GetVehicleAppearance() == APR_PLANE)
                CStats::IncrementStat(DIST_PLANE, FindPlayerVehicle()->m_fTrueDistanceTravelled);
            if (FindPlayerVehicle()->GetVehicleAppearance() == APR_CAR)
                CStats::IncrementStat(DIST_CAR, FindPlayerVehicle()->m_fTrueDistanceTravelled);
            if (FindPlayerVehicle()->GetVehicleAppearance() == APR_BIKE)
                CStats::IncrementStat(DIST_BIKE, FindPlayerVehicle()->m_fTrueDistanceTravelled);
            if (FindPlayerVehicle()->GetVehicleAppearance() == APR_BOAT)
                CStats::IncrementStat(DIST_BOAT, FindPlayerVehicle()->m_fTrueDistanceTravelled);
            if ((FindPlayerVehicle()->GetVehicleAppearance() == APR_PLANE ||
                 FindPlayerVehicle()->GetVehicleAppearance() == APR_HELI) &&
                FindPlayerVehicle()->m_vecMoveSpeed.Magnitude() > 0.2f)
                CStats::IncrementStat(FLIGHT_TIME, EACH_FRAME(CTimer::GetTimeStep()));
        }

        if (FindPlayerTrain() == NULL && FindPlayerVehicle()->m_vecMoveSpeed.MagnitudeSqr() > 0.0f)
        {
            switch (FindPlayerVehicle()->GetVehicleAppearance())
            {
            case APR_HELI:
            case APR_PLANE:
                CStats::UpdateStatsWhenFlying(FindPlayerVehicle());
                break;
            case APR_BOAT:
                break;
            case APR_BIKE:
                if (FindPlayerVehicle()->GetVehicleType() != VEHICLE_TYPE_BMX)
                    CStats::UpdateStatsWhenOnMotorBike((CBike *)FindPlayerVehicle());
                break;
            default:
                CStats::UpdateStatsWhenDriving(FindPlayerVehicle());
                break;
            }
        }
    }
    else if (FindPlayerPed()->m_fTrueDistanceTravelled > 0.0f)
    {
        if (pPed->GetPedIntelligence()->GetTaskSwim())
        {
            if (CPad::GetPad(0)->GetPedWalkLeftRight() || CPad::GetPad(0)->GetAccelerate())
                CStats::IncrementStat(DIST_SWIMMING, FindPlayerPed()->m_fTrueDistanceTravelled);
        }
        else if (pPed->GetPedIntelligence()->GetTaskJetPack())
            CStats::IncrementStat(FLIGHT_TIME_JETPACK, EACH_FRAME(CTimer::GetTimeStep()));
        else
            CStats::IncrementStat(DIST_FOOT, FindPlayerPed()->m_fTrueDistanceTravelled);
    }

    // chase value: how hard the cops are after the player
    if (!pPed->GetWantedLevel() || CTheScripts::IsPlayerOnAMission())
        CurrentChaseValue = 0.0f;
    else
    {
        float ReqChaseValue = 0.0f;
        float Delta;
        static bool bPlayerHasMoved = true;
        static bool bPlayerIsNearCarNodes = true;
        static CVector OldCoors;

        if (CTimer::IsNewStep(20000))
        {
            if ((OldCoors - FindPlayerCoors()).Magnitude() < 10.0f)
                bPlayerHasMoved = false;
            else
                bPlayerHasMoved = true;
            OldCoors = FindPlayerCoors();
            CNodeAddress ResultNode =
                ThePaths.FindNodeClosestToCoors(FindPlayerCoors(), 0, 60.0f, true, false, false, false, false);
            bPlayerIsNearCarNodes = ResultNode.IsEmpty() == false;
        }

        switch (pPed->GetWantedLevel())
        {
        case WANTED_LEVEL1:
            ReqChaseValue = 31.0f;
            break;
        case WANTED_LEVEL2:
            ReqChaseValue = 62.0f;
            break;
        case WANTED_LEVEL3:
            ReqChaseValue = 125.0f;
            break;
        case WANTED_LEVEL4:
            ReqChaseValue = 250.0f;
            break;
        case WANTED_LEVEL5:
            ReqChaseValue = 500.0f;
            break;
        case WANTED_LEVEL6:
            ReqChaseValue = 1000.0f;
            break;
        }
        Delta = ReqChaseValue - CurrentChaseValue;
        Delta *= CTimer::GetTimeStep() / 10000.0f;
        if (Delta < 0.0f || (bPlayerHasMoved && bPlayerIsNearCarNodes && !CCullZones::NoPolice() &&
                             CCullZones::PoliceAbandonCars() == false && CGame::currArea == AREA_MAIN_MAP))
            CurrentChaseValue += Delta;
    }

    CrossHair.Update(PlayerNumber, pPad);

    Score = MIN(Score, PLAYER_MAX_SCORE);
    DisplayScore = MIN(DisplayScore, PLAYER_MAX_SCORE);
}
