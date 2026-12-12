// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Ped.h"
#include "../Core/Wanted.h"
#include "../Core/player.h"

class CColPoint;
class CEventDamage;
class CPad;

enum eSprintType
{
    SPRINT_ON_FOOT,
    SPRINT_ON_BMX,
    SPRINT_ON_WATER,
    SPRINT_UNDER_WATER,
};

// how long the player holds the group control (back or forward, on foot) to disband the group. Real name unknown:
// Android has the literal
#define PLAYER_GROUP_DISBAND_HOLD_TIME 1200  // real name unknown
// the least GetWeaponRadiusOnScreen gives: the crosshair at its smallest, which CHud::DrawCrossHairs draws as a dot.
// Real name unknown: Android has the literal
#define PLAYER_MIN_WEAPON_RADIUS_ON_SCREEN 0.2f  // real name unknown

class CPlayerPed : public CPed
{
public:
    static bool bHasDisplayedPlayerQuitEnterCarHelpText;
    CPed *m_pMouseLockOnRecruitPed;  // 0x79c
    int m_iMouseLockOnRecruitTimer;  // 0x7a0
    CPlayerPed(int32 nPlayerInfoIndex, bool bForReplay);
    virtual ~CPlayerPed();  // vtable 0
    virtual void ProcessControl();  // vtable 10
    virtual void SetMoveAnim() {}  // vtable 23
    virtual bool Save();  // vtable 24
    virtual bool Load();  // vtable 25
    static void SetupPlayerPed(int32 nPlayerNum);
    static void RemovePlayerPed(int32 nPlayerNum);
    static void DeactivatePlayerPed(int32 nPlayerNum);
    static void ReactivatePlayerPed(int32 nPlayerNum);
    void KeepAreaAroundPlayerClear();
    void SetInitialState(bool bReplay);
    bool IsHidden() const;
    void MakeChangesForNewWeapon(int weaponSlot);
    static bool PedCanBeTargettedVehicleWise(CPed *pPed);
    void Clear3rdPersonMouseTarget();
    void Busted();
    void CheatWantedLevel(Int32 NewLevel);
    bool CanIKReachThisTarget(CVector Target, CWeapon *pWeapon, bool bTestYaw);
    CPlayerInfo *GetPlayerInfoForThisPlayerPed();
    void DoStuffToGoOnFire();
    void AnnoyPlayerPed(bool bUsingVees);
    void ClearAdrenaline();
    // libGTASA's DWARF declares this (PlayerPed.h:141); no libGTASA unit defines it: a payment (#3499)
    void SetNearbyPedsToInteractWithPlayer();
    // the body is from its inlined copy (CTaskComplexWaitForBus::CreateNextSubTask)
    // a fare is $5, Android's literal (#4452)
    void CollectBusFare() { m_pPlayerData->m_busFaresCollected += 5; }
    // libGTASA's DWARF declares these (PlayerPed.h:144-145); no libGTASA unit defines them: a payment (#3499)
    UInt32 GetCollectedBusFare();
    void ResetCollectedBusFare();
    void DisbandPlayerGroup();
    void ProcessGroupBehaviour(CPad *pPad);
    void MakeThisPedJoinOurGroup(CPed *pCandidate);
    void MakePlayerGroupDisappear();
    void MakePlayerGroupReappear();
    bool HandleSprintEnergy(bool bSprint, float fRate);
    float ControlButtonSprint(eSprintType nSprintType);
    float GetButtonSprintResults(eSprintType nSprintType);
    void ResetPlayerBreath();
    void HandlePlayerBreath(bool bUnderwater, float fRate);
    // libGTASA's DWARF declares this (PlayerPed.h:88); no libGTASA unit defines it: a payment (#3499)
    void PlayerControlRocketLauncher(CPad *);
    // libGTASA's DWARF declares this (PlayerPed.h:90); no libGTASA unit defines it
    void PlayIdleAnimations(CPad *);
    void SetRealMoveAnim();
    void SetPlayerMoveBlendRatio(CVector *pvecTarget);
    void MakeGroupRespondToPlayerTakingDamage(const CEventDamage &eventDamage);
    void ForceGroupToAlwaysFollow(bool bOn);
    void ForceGroupToNeverFollow(bool bOn);
    void TellGroupToStartFollowingPlayer(bool bFollow, bool bPlaySound, bool bChangeFollowEvenWhenEmpty);
    void PlayerHasJustAttackedSomeone();
    void PlayerWantsToAttack();
    CPed *FindPedToAttack();
    bool MovementDisabledBecauseOfTargeting();
    float FindTargetPriority(CEntity *pTarget);
    bool DoesTargetHaveToBeBroken(CEntity *pTargetEnt, CWeapon *pWeapon);
    void EvaluateTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue, float fWeaponRange,
                        float fLookOrientation, bool bTargetMustBeOnScreen);
    void EvaluateNeighbouringTarget(CEntity *pTarget, CEntity **ppOldTarget, float *pOldTargetValue, float fWeaponRange,
                                    float OrientationToTarget, bool bDirection);
    void ReApplyMoveAnims();
    void ProcessAnimGroups();
    void ProcessWeaponSwitch(CPad *pPad);
    bool FindWeaponLockOnTarget();
    bool FindNextWeaponLockOnTarget(CEntity *pOldTarget, bool bDirection);
    bool DoesPlayerWantNewWeapon(eWeaponType newWeapon, bool bInCar);
    void ProcessPlayerWeapon(CPad *pPad);
    void UpdateCameraWeaponModes(CPad *pPad);
    float GetWeaponRadiusOnScreen();
    void Compute3rdPersonMouseTarget(bool bUseCrosshair);
    void DrawTriangleForMouseRecruitPed() const;
    void ResetSprintEnergy();
    CPad *GetPadFromPlayer();
    Bool8 CanPlayerStartMission();
    void SetWantedLevel(Int32 NewLevel);
    void MakeChangesForNewWeapon(eWeaponType NewWeaponType);
    void ClearWeaponTarget();
    void SetPlayerCanBeDamaged(Bool8 DmgeFlag) { m_pPlayerData->bCanBeDamaged = DmgeFlag; }
    void SetDisablePlayerSprint(bool8 bSprintFlag) { m_pPlayerData->m_bPlayerSprintDisabled = bSprintFlag; }
    void SetWantedLevelNoDrop(Int32 NewLevel);
    void PickWeaponAllowedFor2Player();
    Int32 GetWantedLevel() { return GetPlayerWanted()->GetWantedLevel(); }
    // libGTASA's DWARF declares this (PlayerPed.h:127); no libGTASA unit defines it: a payment (#3499)
    void DebugMarkVisiblePeds();
};
