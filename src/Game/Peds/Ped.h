// Partial: declarations are added as decompiled units need them. The virtuals are in the order of _ZTV4CPed.
#pragma once

#include <stddef.h>

// AnimBlendAssociation.h isn't included: neither Android's Ped.h nor libGTASA's DWARF Ped.h has it, and this header only
// needs the class by pointer. Its readers then reach its copies where the original's do (EventHandler.cpp's IsFlagSet
// and GetBlendDelta at 4b84e0/4b84f0, after Events.h's)
class CAnimBlendAssociation;
#include "../Animation/AnimManagerData.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/AEPedWeaponAudioEntity.h"
#include "../Collision/StoredCollPoly.h"
#include "../Core/Physical.h"
#include "../Maths/Vector2D.h"
#include "../Weapons/Weapon.h"
#include "PedIK.h"
// after PedIK.h: Ped.obj has CAEPedAudioEntity's copies (5de8d0-5de980) after CPedIK's (5de840-5de8c0).
// AEPedWeaponAudioEntity.h's (5de990, 5de9e0) come there too, but with it here as well, TaskGangs.obj's callers of
// CPlaceable's inlines wait on the precompiled GetTranslate (12 own functions out of place,
// docs/symptoms/2026-11-24-0211-*), so it stays at the top
#include "../Audio/AEPedAudioEntity.h"
#include "PedType.h"

class CPtrList;
#ifdef PLATFORM_PSP
// CPed::m_pspLostParts' bits: the parts gone (gore 2, PedFight.cpp)
#define PSP_LOST_HEAD 0x01
#define PSP_LOST_ARM_L 0x02
#define PSP_LOST_ARM_R 0x04
#define PSP_LOST_LEG_L 0x08
#define PSP_LOST_LEG_R 0x10
#define PSP_LOST_LIMBS (PSP_LOST_ARM_L | PSP_LOST_ARM_R | PSP_LOST_LEG_L | PSP_LOST_LEG_R)
// a flying arm or leg (CPed::SpawnFlyingComponent): a temporary object with a body part's collision. It only touches
// the ground (CPhysical's collision lists)
bool PspIsFlyingLimb(const class CEntity *pEntity);
#endif

class CPedIntelligence;
class CPlayerPedData;
class CPedStats;
class CWanted;
class CColPoint;
class CPedDamageResponse;
struct AnimBlendFrameData;
class CVehicle;
struct RpClump;

enum ePedState
{
    PED_NONE,
    PED_IDLE,
    PED_LOOK_ENTITY,
    PED_LOOK_HEADING,
    PED_WANDER_RANGE,
    PED_WANDER_PATH,
    PED_SEEK_POSITION,
    PED_SEEK_ENTITY,
    PED_FLEE_POSITION,
    PED_FLEE_ENTITY,
    PED_PURSUE,
    PED_FOLLOW_PATH,
    PED_SNIPER_MODE,
    PED_ROCKETLAUNCHER_MODE,
    PED_DUMMY,
    PED_PAUSE,
    PED_ATTACK,
    PED_FIGHT,
    PED_FACE_PHONE,
    PED_MAKE_PHONECALL,
    PED_CHAT,
    PED_MUG,
    PED_AIMGUN,
    PED_AI_CONTROL,
    PED_SEEK_CAR,
    PED_SEEK_BOAT_POSITION,
    PED_FOLLOW_ROUTE,
    PED_CPR,
    PED_SOLICIT,
    PED_BUY_ICE_CREAM,
    PED_INVESTIGATE_EVENT,
    PED_EVADE_STEP,
    PED_ON_FIRE,
    PED_SUNBATHE,
    PED_FLASH,
    PED_JOG,
    PED_ANSWER_MOBILE,
    PED_HANG_OUT,
    PED_STATES_NO_AI,
    PED_ABSEIL_FROM_HELI,
    PED_SIT,
    PED_JUMP,
    PED_FALL,
    PED_GETUP,
    PED_STAGGER,
    PED_EVADE_DIVE,
    PED_STATES_CAN_SHOOT,
    PED_ENTER_TRAIN,
    PED_EXIT_TRAIN,
    PED_ARREST_PLAYER,
    PED_DRIVING,
    PED_PASSENGER,
    PED_TAXI_PASSENGER,
    PED_OPEN_DOOR,
    PED_DIE,
    PED_DEAD,
    PED_DIE_BY_STEALTH,
    PED_CARJACK,
    PED_DRAGGED_FROM_CAR,
    PED_ENTER_CAR,
    PED_STEAL_CAR,
    PED_EXIT_CAR,
    PED_HANDS_UP,
    PED_ARRESTED,
    PED_DEPLOY_STINGER,
    PED_NUM_STATES,
};

// a ped's weapon slots, WEAPONSLOT_TYPE_UNARMED to WEAPONSLOP_TYPE_DETONATOR (m_WeaponSlots). Real name unknown: the
// DWARF's eWeaponSlot has no count and Android has the literal
#define NUM_WEAPON_SLOTS 13  // real name unknown
// CPed::ProcessControl: a fading ped's alpha steps out by PED_FADE_OUT_STEP and in by PED_FADE_IN_STEP a frame (a 40 ms
// step with GTA_FIXES), a bleeding ped's drops are drawn within the camera's 50 (squared here), and a drugged ped talks
// once in this many frames (40 ms steps with GTA_FIXES). PositionPedOutOfCollision leaves this much room between a ped
// and the car's bounding box, at its sides and ends. Real names unknown: Android has the literals
#define PED_FADE_OUT_STEP 8  // real name unknown
#define PED_FADE_IN_STEP 16  // real name unknown
#define PED_BLEED_DRAW_DIST_SQR 2500.0f  // real name unknown
// a bleeding ped's countdown (BleedingFrames) steps once every PED_BLEED_FRAME_MS of the game clock, and a pool is
// dropped once every PED_BLEED_POOL_MS (#4956): PC's frame at its 25 fps, and its four frames
#define PED_BLEED_FRAME_MS 40
#define PED_BLEED_POOL_MS 160
#define PED_DRUGGED_CHAT_PERIOD 16384  // real name unknown
#define PED_CAR_BOX_CLEARANCE 0.355f  // real name unknown
// CPed::PositionAttachedPed: a ped attached to a FIRELA with its offset's z more than this far down rides the ladder's
// node (CAR_MISC_B), the offset taken back up by PED_FIRELA_LADDER_Z_SHIFT. Real names unknown: Android has the
// literals
#define PED_FIRELA_LADDER_MIN_DEPTH 900.0f  // real name unknown
#define PED_FIRELA_LADDER_Z_SHIFT 1000.0f  // real name unknown

enum eMoveState
{
    PEDMOVE_NONE,
    PEDMOVE_STILL,
    PEDMOVE_TURN_L,
    PEDMOVE_TURN_R,
    PEDMOVE_WALK,
    PEDMOVE_JOG,
    PEDMOVE_RUN,
    PEDMOVE_SPRINT,
};

// CharCreatedBy values: the DWARF's anonymous enum of Ped.h (line 369)
enum
{
    UNUSED_CHAR,
    RANDOM_CHAR,
    MISSION_CHAR,
    REPLAY_CHAR,
};

class CPedFlags
{
public:
    unsigned int bIsStanding : 1;
    unsigned int bWasStanding : 1;
    unsigned int bIsLooking : 1;
    unsigned int bIsRestoringLook : 1;
    unsigned int bIsAimingGun : 1;
    unsigned int bIsRestoringGun : 1;
    unsigned int bCanPointGunAtTarget : 1;
    unsigned int bIsTalking : 1;
    unsigned int bInVehicle : 1;
    unsigned int bIsInTheAir : 1;
    unsigned int bIsLanding : 1;
    unsigned int bHitSomethingLastFrame : 1;
    unsigned int bIsNearCar : 1;
    unsigned int bRenderPedInCar : 1;
    unsigned int bUpdateAnimHeading : 1;
    unsigned int bRemoveHead : 1;
    unsigned int bFiringWeapon : 1;
    unsigned int bHasACamera : 1;
    unsigned int bPedIsBleeding : 1;
    unsigned int bStopAndShoot : 1;
    unsigned int bIsPedDieAnimPlaying : 1;
    unsigned int bStayInSamePlace : 1;
    unsigned int bKindaStayInSamePlace : 1;
    unsigned int bBeingChasedByPolice : 1;
    unsigned int bNotAllowedToDuck : 1;
    unsigned int bCrouchWhenShooting : 1;
    unsigned int bIsDucking : 1;
    unsigned int bGetUpAnimStarted : 1;
    unsigned int bDoBloodyFootprints : 1;
    unsigned int bDontDragMeOutCar : 1;
    unsigned int bStillOnValidPoly : 1;
    unsigned int bAllowMedicsToReviveMe : 1;
    unsigned int bResetWalkAnims : 1;
    unsigned int bOnBoat : 1;
    unsigned int bBusJacked : 1;
    unsigned int bFadeOut : 1;
    unsigned int bKnockedUpIntoAir : 1;
    unsigned int bHitSteepSlope : 1;
    unsigned int bCullExtraFarAway : 1;
    unsigned int bTryingToReachDryLand : 1;
    unsigned int bCollidedWithMyVehicle : 1;
    unsigned int bRichFromMugging : 1;
    unsigned int bChrisCriminal : 1;
    unsigned int bShakeFist : 1;
    unsigned int bNoCriticalHits : 1;
    unsigned int bHasAlreadyBeenRecorded : 1;
    unsigned int bUpdateMatricesRequired : 1;
    unsigned int bFleeWhenStanding : 1;
    unsigned int bMiamiViceCop : 1;
    unsigned int bMoneyHasBeenGivenByScript : 1;
    unsigned int bHasBeenPhotographed : 1;
    unsigned int bIsDrowning : 1;
    unsigned int bDrownsInWater : 1;
    unsigned int bHeadStuckInCollision : 1;
    unsigned int bDeadPedInFrontOfCar : 1;
    unsigned int bStayInCarOnJack : 1;
    unsigned int bDontFight : 1;
    unsigned int bDoomAim : 1;
    unsigned int bCanBeShotInVehicle : 1;
    unsigned int bPushedAlongByCar : 1;
    unsigned int bNeverEverTargetThisPed : 1;
    unsigned int bThisPedIsATargetPriority : 1;
    unsigned int bCrouchWhenScared : 1;
    unsigned int bKnockedOffBike : 1;
    unsigned int bDonePositionOutOfCollision : 1;
    unsigned int bDontRender : 1;
    unsigned int bHasBeenAddedToPopulation : 1;
    unsigned int bHasJustLeftCar : 1;
    unsigned int bIsInDisguise : 1;
    unsigned int bDoesntListenToPlayerGroupCommands : 1;
    unsigned int bIsBeingArrested : 1;
    unsigned int bHasJustSoughtCover : 1;
    unsigned int bKilledByStealth : 1;
    unsigned int bDoesntDropWeaponsWhenDead : 1;
    unsigned int bCalledPreRender : 1;
    unsigned int bBloodPuddleCreated : 1;
    unsigned int bPartOfAttackWave : 1;
    unsigned int bClearRadarBlipOnDeath : 1;
    unsigned int bNeverLeavesGroup : 1;
    unsigned int bTestForBlockedPositions : 1;
    unsigned int bRightArmBlocked : 1;
    unsigned int bLeftArmBlocked : 1;
    unsigned int bDuckRightArmBlocked : 1;
    unsigned int bMidriffBlockedForJump : 1;
    unsigned int bFallenDown : 1;
    unsigned int bUseAttractorInstantly : 1;
    unsigned int bDontAcceptIKLookAts : 1;
    unsigned int bHasAScriptBrain : 1;
    unsigned int bWaitingForScriptBrainToLoad : 1;
    unsigned int bHasGroupDriveTask : 1;
    unsigned int bCanExitCar : 1;
    unsigned int CantBeKnockedOffBike : 2;
    unsigned int bHasBeenRendered : 1;
    unsigned int bIsCached : 1;
    unsigned int bPushOtherPeds : 1;
    unsigned int bHasBulletProofVest : 1;
    unsigned int bUsingMobilePhone : 1;
    unsigned int bUpperBodyDamageAnimsOnly : 1;
    unsigned int bStuckUnderCar : 1;
    unsigned int bKeepTasksAfterCleanUp : 1;
    unsigned int bIsDyingStuck : 1;
    unsigned int bIgnoreHeightCheckOnGotoPointTask : 1;
    unsigned int bForceDieInCar : 1;
    unsigned int bCheckColAboveHead : 1;
    unsigned int bIgnoreWeaponRange : 1;
    unsigned int bDruggedUp : 1;
    unsigned int bWantedByPolice : 1;
    unsigned int bSignalAfterKill : 1;
    unsigned int bCanClimbOntoBoat : 1;
    unsigned int bPedHitWallLastFrame : 1;
    unsigned int bIgnoreHeightDifferenceFollowingNodes : 1;
    unsigned int bMoveAnimSpeedHasBeenSetByTask : 1;
    unsigned int bGetOutUpsideDownCar : 1;
    unsigned int bJustGotOffTrain : 1;
    unsigned int bDeathPickupsPersist : 1;
    unsigned int bTestForShotInVehicle : 1;
    unsigned int bUnknown117 : 1;  // PC only: ~CPlayerPed keeps the group when it's set
};

// CantBeKnockedOffBike values: the DWARF's anonymous enum of Ped.h
enum
{
    KNOCKOFFBIKE_DEFAULT,
    KNOCKOFFBIKE_NEVER,
    KNOCKOFFBIKE_ALWAYSNORMAL,
    KNOCKOFFBIKE_EASY,
};

// m_fHitHeadHeight when nothing is above the ped's head. Real name unknown: Android has the literal
#define PED_NO_HIT_HEAD_HEIGHT 99999.99f  // real name unknown
// CPed::DoFootLanded's footprints (and CTaskSimpleJump::Launch's blood ones, both feet at a jump): a shadow this far
// under the foot and ahead of it, this long each way (the sand prints flip it); a blood print is this wide each way and
// stays this many milliseconds, and each one takes this off m_nTimeOfDeath's count (TaskBasic.h's
// BLOODY_FOOTPRINTS_COUNT).
// Real names unknown: Android has the literals
#define PED_FOOTPRINT_DROP 0.1f  // real name unknown
#define PED_FOOTPRINT_FORWARD 0.2f  // real name unknown
#define PED_FOOTPRINT_HALF_LENGTH 0.26f  // real name unknown
#define PED_BLOODY_FOOTPRINT_HALF_WIDTH 0.14f  // real name unknown
#define PED_BLOODY_FOOTPRINT_LIFETIME 3000  // real name unknown
#define PED_BLOODY_FOOTPRINT_STEP 20  // real name unknown
// the count's extra step a frame (CPed::PlayFootSteps) comes once every this many ms of the game clock (#4956): PC's frame
// at its 25 fps
#define PED_BLOODY_FOOTPRINT_FRAME_MS 40

// 0x79c bytes: CCopPed's own members start at 0x79c (CCopPed's constructor)
class CPedIntelligence;

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CPed : public CPhysical
{
    // CTaskComplexLeaveCarAndDie::CreateFirstSubTask (642280) stores m_nPedState without SetPedState
    friend class CTaskComplexLeaveCarAndDie;
public:
    void SetIsStanding(bool bIsStanding) { m_nPedFlags.bIsStanding = bIsStanding; }
    void SetWasStanding(bool bWasStanding) { m_nPedFlags.bWasStanding = bWasStanding; }
    void KillPedWithCar(CVehicle *pVehicle, float fImpulse, bool bAddAnims);
    static void ShoulderBoneRotation(RpClump *pClump);
    CPedIntelligence *GetPedIntelligence() const { return m_pPedIntelligence; }
    CAEPedAudioEntity m_PedAudioEntity;  // 0x138
    CAEPedSpeechAudioEntity m_PedSpeechAudioEntity;  // 0x294
    CAEPedWeaponAudioEntity m_PedWeaponAudioEntity;  // 0x394
    CStoredCollPoly m_storedCollPoly;  // 0x43c
    float m_distTravelledSinceLastHeightCheck;  // 0x468
    CPedFlags m_nPedFlags;  // 0x46c
    CPedIntelligence *m_pPedIntelligence;  // 0x47c
protected:
    CPlayerPedData *m_pPlayerData;  // 0x480
    UInt8 CharCreatedBy;  // 0x484
public:
    AnimBlendFrameData *m_aPedFrames[19];  // 0x488: HierarchyIds.h's MAX_PED_NODES, not included here (#4452)
    AssocGroupId m_motionAnimGroup;  // 0x4d4
    CVector2D m_extractedVelocity;  // 0x4d8
    CAcquaintance m_acquaintances;  // 0x4e0
    RpClump *m_pWeaponClump;  // 0x4f4
    RwFrame *m_pWeaponFlashFrame;  // 0x4f8
    RpClump *m_pGogglesClump;  // 0x4fc
    bool *m_pbGogglesEffect;  // 0x500
    int16 m_nGunFlashBlendAmount;  // 0x504
    int16 m_nGunFlashBlendOutRate;  // 0x506
    int16 m_nGunFlashBlendAmount2;  // 0x508
    int16 m_nGunFlashBlendOutRate2;  // 0x50a
    static uint16 m_sGunFlashBlendStart;
    static uint16 m_sGunFlashBlendOutRate;
    CPedIK m_ik;  // 0x50c
    uint32 m_nAntiSpazTimer;  // 0x52c
private:
    friend class CTaskSimpleCarSetPedOut;
    friend class CTaskSimpleCarSetPedSlowDraggedOut;
    friend class CTaskSimpleCarSlowDragPedOut;
    friend class CEventHandler;  // ComputeReviveResponse stores m_nPedState
    ePedState m_nPedState;  // 0x530 (SetPedState)
public:
    eMoveState m_eMoveState;  // 0x534
    eMoveState m_eMoveStateAnim;  // 0x538
    // libGTASA's DWARF member between m_eMoveStateAnim and m_nHealth, as here (Android's Ped.h too; was _pad53c)
    eMoveState m_eStoredMoveState;  // 0x53c
    float m_nHealth;  // 0x540
    float m_nMaxHealth;  // 0x544
    float m_nArmour;  // 0x548
    UInt32 DontUseSmallerRemovalRange;  // 0x54c
    CVector2D m_vecCurrentVelocity;  // 0x550
    float m_fCurrentHeading;  // 0x558
    float m_fDesiredHeading;  // 0x55c
    float m_fHeadingChangeRate;  // 0x560
    float m_fHeadingChangeRateAccel;  // 0x564
    CPhysical *m_pGroundPhysical;  // 0x568
    CVector m_vecGroundOffset;  // 0x56c
    CVector m_vecGroundNormal;  // 0x578
    CEntity *m_pEntityStandingOn;  // 0x584
    float m_fHitHeadHeight;  // 0x588
    CVehicle *m_pMyVehicle;  // 0x58c
    CVehicle *m_pMyAccidentVehicle;  // 0x590
    class CAccident *m_pAccident;  // 0x594
    int32 m_nPedType;  // 0x598
    CPedStats *m_pPedStats;  // 0x59c
    CWeapon m_WeaponSlots[NUM_WEAPON_SLOTS];  // 0x5a0
    eWeaponType m_eStoredWeapon;  // 0x70c
    eWeaponType m_eDelayedWeapon;  // 0x710
    uint32 m_delayedAmmo;  // 0x714
    int8 m_nCurrentWeapon;  // 0x718
    uint8 m_nShootRate;  // 0x719
    uint8 m_nShootingAccuracy;  // 0x71a
    CEntity *m_pEntLockOnTarget;  // 0x71c
    CVector m_vecWeaponPrevPos;  // 0x720
    uint8 m_nWeaponSkill;  // 0x72c
    uint8 m_nExtraMeleeCombo;  // 0x72d
    uint8 m_nExtraMeleeComboFlags;  // 0x72e
    UInt8 BleedingFrames;  // 0x72f
    class CFire *m_pFire;  // 0x730
    float FireDamageMultiplier;  // 0x734
    CEntity *m_pEntLookEntity;  // 0x738
    float m_fLookHeading;  // 0x73c
    Int32 WeaponModelInHand;  // 0x740
    uint32 m_nUnconsciousTimer;  // 0x744
    uint32 m_nLookTimer;  // 0x748
    uint32 m_nAttackTimer;  // 0x74c
    UInt32 m_nTimeOfDeath;  // 0x750
    int8 m_nLimbRemoveIndex;  // 0x754
#ifdef PLATFORM_PSP
    // gore 2: the parts gone (PSP_LOST_*, PedFight.cpp), in the padding before m_MoneyCarried. PC keeps one part,
    // m_nLimbRemoveIndex, and draws only a lost head
    uint8 m_pspLostParts;  // 0x755
#endif
    UInt16 m_MoneyCarried;  // 0x756
    float m_wobble;  // 0x758
    float m_wobbleSpeed;  // 0x75c
    static int32 nCloseBlockedLosWaitTime;
    static int32 nFarBlockedLosWaitTime;
    int8 LastDamagedWeaponType;  // 0x760
    CEntity *pLastDamageEntity;  // 0x764
    UInt32 LastDamagedTime;  // 0x768
    CVector m_vecAttachOffset;  // 0x76c
    uint16 m_nAttachLookDirn;  // 0x778
    float m_fAttachHeadingLimit;  // 0x77c
    float m_fAttachVerticalLimit;  // 0x780
    int32 m_nOriginalWeaponAmmo;  // 0x784
    class CCoverPoint *m_pCoverPoint;  // 0x788
    class CEntryExit *m_pLastEntryExit;  // 0x78c
    float fRemoveRangeMultiplier;  // 0x790
    Int16 StreamedScriptBrainToLoad;  // 0x794 (CScriptsForBrains::StartNewStreamedScriptBrain)
    UInt32 LastTalkSfx;  // 0x798
    UInt8 GetPedRadioCategory(UInt32);

    UInt8 GetCharCreatedBy() const { return CharCreatedBy; }
    explicit CPed(uint32);
    virtual ~CPed();  // vtable 0
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void DeleteRwObject();  // vtable 8
    virtual void ProcessControl();  // vtable 10
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol,
                                                bool &bForceSoftCol);  // vtable 15
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed,
                                                  bool &bDoPreCheckAtHalfSpeed);  // vtable 16
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual bool SetupLighting();  // vtable 19
    virtual void RemoveLighting(bool reset);  // vtable 20
    virtual void FlagToDestroyWhenNextProcessed();  // vtable 21
    void SetJump();
    virtual int32 ProcessEntityCollision(CEntity *pEntity, CColPoint *aColPoints);  // vtable 22
    virtual void SetMoveAnim();  // vtable 23
    virtual bool Save();  // vtable 24
    virtual bool Load();  // vtable 25
    void SetRadioStation();
    void SetCharCreatedBy(const UInt8 a);
    Bool8 GetPedTalking();
    void DisablePedSpeech(Int16 Curtail);
    void EnablePedSpeech();
    void DisablePedSpeechForScriptSpeech(Int16 Curtail);
    void EnablePedSpeechForScriptSpeech();
    Bool8 CanPedHoldConversation();
    void SayScript(tAudioEvent ScriptID, Bool8 OverideSilence, Bool8 bForceAudible, Bool8 bFrontEnd);
    Int16 Say(UInt16 Phrase, UInt32 StartTimeDelay, float Probability, Bool8 bOverideSilence, Bool8 bForceAudible,
              Bool8 bFrontEnd);
    void PlayHitSound(CPed *);
    Bool8 ServiceTalkingWhenDead();
    void ServiceTalking();
    static void Initialise();
    static void Shutdown();
    void SetPedStats(ePedStats nIndex);
    void SetPedDefaultDecisionMaker();
    static void Update();
    float WorkOutHeadingForMovingFirstPerson(float CurrentHeading);
    bool IsPointerValid();
    bool OurPedCanSeeThisEntity(CEntity *pEntity, bool bForTargetingPurposes);
    void SortPeds(CPed **apPeds, int32 nStartIndex, int32 nEndIndex);
    int32 GetLocalDirection(const CVector2D &dir);
    bool IsPedInControl();
    bool IsPedShootable();
    bool UseGroundColModel();
    // real name unknown: named from what it does: a state up to PED_STATES_NO_AI but none of six; nothing calls it (was sub_5DF000)
    bool IsPedStateFreeForAI();  // PC only, no callers and no name: a test of m_nPedState, after UseGroundColModel in Ped.cpp
    bool CanSetPedState();
    bool CanBeArrested();
    bool CanStrafeOrMouseControl();
    void DoFootLanded(bool left, bool8 doWobble);
    void CalculateNewVelocity();
    void UpdatePosition();
    void CalculateNewOrientation();
    CWeapon *GetWeapon() { return &m_WeaponSlots[m_nCurrentWeapon]; }
    void SetShootingAccuracy(uint8 nShotAcc) { m_nShootingAccuracy = nShotAcc; }
    // libGTASA's DWARF declares this (Ped.h:936); no libGTASA unit defines it
    CEntity *GetMagnetizeTarget();
    void SetWeaponLockOnTarget(CEntity *pEntLockOnTarget)
    {
        TIDYREF(m_pEntLockOnTarget, &m_pEntLockOnTarget);
        m_pEntLockOnTarget = pEntLockOnTarget;
        if (m_pEntLockOnTarget)
            REGREF(m_pEntLockOnTarget, &m_pEntLockOnTarget);
    }
    CEntity *GetWeaponLockOnTarget() const { return m_pEntLockOnTarget; }
    // whether there's a lock-on target; PC only, and nothing names it, so the name follows #3299's rule (#2977). Its
    // out-of-line copy is 5098e0, and Camera.cpp's Process_Rocket inlines it (511b86)
    // real name unknown: named from what it does, after Android's GetWeaponLockOnTarget (was sub_5098E0)
    bool HasWeaponLockOnTarget() { return m_pEntLockOnTarget != NULL; }
    void GetHeadAndFootPositions(CVector &vecPedHead, CVector &vecPedFeet, bool bOffset);
    void AddWeaponModel(int32 weaponId);
    void RemoveWeaponModel(int32 weaponId);
    void AddGogglesModel(int32 weaponId, bool *pbEffectFlag);
    void RemoveGogglesModel();
    void PutOnGoggles();
    void TakeOffGoggles();
    bool IsWearingGoggles() { return m_pGogglesClump != NULL; }
    void SetCurrentWeapon(eWeaponType weaponType);
    void SetCurrentWeapon(int weaponSlot);
    int32 GiveWeapon(eWeaponType weaponType, UInt32 ammoQuantity, bool GenerateOldWeaponPickup);
    void GiveDelayedWeapon(eWeaponType weaponType, UInt32 ammo);
    int32 GetWeaponSlot(eWeaponType weaponType);
    void GrantAmmo(eWeaponType weaponType, UInt32 ammoQuantity);
    void SetAmmo(eWeaponType weaponType, UInt32 ammoQuantity);
    void ClearWeapon(eWeaponType weaponType);
    void ClearWeapons();
    bool DoWeHaveWeaponAvailable(eWeaponType weaponType);
    void RemoveWeaponWhenEnteringVehicle(int32 nVehicleType);
    void ReplaceWeaponWhenExitingVehicle();
    void RemoveWeaponForScriptedCutscene();
    void ReplaceWeaponForScriptedCutscene();
    bool DoGunFlash(int32 nDuration, bool bLHand);
    void SetGunFlashAlpha(bool bLHand);
    void ResetGunFlashAlpha();
    int8 GetWeaponSkill();
    int8 GetWeaponSkill(eWeaponType weaponType);
    void SetWeaponSkill(eWeaponType weaponType, int8 weaponSkill);
    float GetBikeRidingSkill();
    int32 GetPedState() const { return m_nPedState; }
    const char *GetPedStateString();
    void SetPedState(const ePedState pedState);
    void SetLookTimer(uint32 nTime);
    void ClearLook();
    bool TurnBody();
    void SetAimFlag(float fLookHeading);
    void SetAimFlag(CEntity *pLookEntity);
    void ClearAimFlag();
    void GiveWeaponWhenJoiningGang();
    bool CanUseTorsoWhenLooking();
    void SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride);
    void SetLookFlag(CEntity *pLookEntity, bool bIsPersistant, bool bOverride);
    void ClearLookFlag();
    void ClearAll();
    void SetMoveState(eMoveState MoveState);
    void SetMoveAnimSpeed(CAnimBlendAssociation *pAnim);
    void StopNonPartialAnims();
    void RestartNonPartialAnims();
    eMoveState GetMoveState() const { return m_eMoveState; }
    void SetPedType(int32 PedType) { m_nPedType = PedType; }
    int32 GetPedType() const { return m_nPedType; }
    bool GetIsStanding() const { return m_nPedFlags.bIsStanding; }
    bool GetWasStanding() const { return m_nPedFlags.bWasStanding; }
    Bool8 CanBeDeleted();
    Bool8 CanBeDeletedEvenInVehicle();
    bool CanSeeEntity(CEntity *pEntity, float viewAngle);
    void ReactToAttack(CEntity *);
    bool IsPlayer() const;
    void CreateDeadPedWeaponPickups();
    void CreateDeadPedPickupCoors(float *pResultX, float *pResultY, float *pResultZ);
    void SetPedPositionInCar();
    void SetPedPositionInTrain();
    void SetStayInSamePlaceFlag(bool bValue) { m_nPedFlags.bStayInSamePlace = bValue; }
    void SetKindaStayInSamePlaceFlag(bool bValue) { m_nPedFlags.bKindaStayInSamePlace = bValue; }
    void RemoveBodyPart(int32 index, int8 dirn);
    void SpawnFlyingComponent(int32 index, int8 dirn);
#ifdef PLATFORM_PSP
    void PspHideLostLimbs(struct RpHAnimHierarchy *pHierarchy);  // (PedFight.cpp)
    void PspBleedFromLostLimbs();
#endif
    uint8 DoesLOSBulletHitPed(CColPoint &colPoint);
    uint8 IsPedHeadAbovePos(float fTestHeight);
    void SetHeadingRate(float fRate) { m_fHeadingChangeRate = fRate; }
    void RestoreHeadingRate();
    static void RestoreHeadingRateCB(CAnimBlendAssociation *pAnim, void *pData);
    void CreateDeadPedMoney();
    void DeadPedMakesTyresBloody();
    void MakeTyresMuddySectorList(CPtrList &list);
    void StopPlayingHandSignal();
    void RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta);
    bool PositionPedOutOfCollision(int nDoor, CVehicle *pVehicle, bool bUseNodes);
    bool PositionAnyPedOutOfCollision();
    static void FinishJumpCB(CAnimBlendAssociation *pAnim, void *pData);
    CEntity *AttachPedToEntity(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit,
                               eWeaponType nWeaponType);
    CEntity *AttachPedToBike(CEntity *pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, float fVerticalLimit,
                             eWeaponType nWeaponType);
    void DettachPedFromEntity();
    void Undress(char *ModelFilename);
    void nullsub_367(int32);
    void Dress();
    void UpdateStatEnteringVehicle();
    void UpdateStatLeavingVehicle();
    void ReleaseCoverPoint();
    CEntity *GetEntityThatThisPedIsHolding();
    void DropEntityThatThisPedIsHolding(bool8 deleteObj);
    CEntity *GiveObjectToPedToHold(int32 modelIndex, bool8 dropCurrentObj);
    Bool8 PedIsInvolvedInConversation();
    Bool8 PedIsReadyForConversation(bool bRandomConversation);
    bool PedCanPickUpPickUp();
    CPlayerPedData *GetPlayerData() const { return m_pPlayerData; }
    CWanted *GetPlayerWanted() const;  // defined after the class: needs CPlayerPedData
    bool IsAlive() const;
    void SetDesiredHeading(const float fDesiredHeading) { m_fDesiredHeading = fDesiredHeading; }
    float GetDesireadHeading() const { return m_fDesiredHeading; }
    void SetCurrentHeading(const float fCurrentHeading) { m_fCurrentHeading = fCurrentHeading; }
    float GetCurrentHeading() const { return m_fCurrentHeading; }
    void SetHeadingChangeRate(const float fRate) { m_fHeadingChangeRate = fRate; }
    float GetHeadingChangeRate() const { return m_fHeadingChangeRate; }
    void SetHealth(const float);
    float GetHealth() const { return m_nHealth; }
    void SetArmour(const float);
    float GetArmour() const;
    void ApplyDamageResponse(const CPedDamageResponse &);
    void GetBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera);
    void GetTransformedBonePosition(RwV3d &posn, uint32 boneTag, bool bCalledFromCamera);
    class CTaskSimpleHoldEntity *GetHoldingTask();
    bool CanWeRunAndFireWithWeapon();
    void PlayFootSteps();
    void ProcessBuoyancy();
    void RequestDelayedWeapon();
    void SetIdle();
    void SetLook(float fLookHeading);
    void SetLook(CEntity *pLookEntity);
    void Look();
    void PreRenderAfterTest();
    void PositionAttachedPed();
    void GiveWeaponAtStartOfFight();
    bool8 CanThrowEntityThatThisPedIsHolding();
    bool8 IsPlayingHandSignal();
    float GetWalkAnimSpeed();
    bool DoesRenderAndPreRenderThroughVehicle() { return GetPedState() == PED_DRIVING; }
};

#include "../Core/Arch64Serialize.h"

// 0x18c bytes (CPed::Save writes it with that size): Android's without the heading and the ped flags, laid out in
// another order. Here, after CPed, where libGTASA's DWARF declares it (Ped.h:549) and Android's Ped.h has it
class CPedSaveStructure
{
public:
    CVector m_Position;  // 0x00
    float m_nHealth;  // 0x0c
    float m_nArmour;  // 0x10
    // the ports save PC's 32-bit CWeapon (Arch64Serialize.h, #4421)
    CWeaponSaveStructure m_WeaponSlots[NUM_WEAPON_SLOTS];
    UInt8 m_CharCreatedBy;  // 0x180
    int8 m_nCurrentWeapon;  // 0x181
    uint8 m_nAreaCode;  // 0x182
    int32 m_lastEntryExit;  // 0x184
    uint8 m_nExtraMeleeCombo;  // 0x188
    uint8 m_nExtraMeleeComboFlags;  // 0x189

    void Construct(CPed *pPed);
    void Extract(CPed *pPed);
};

// SetAtomicVisibilityCB isn't declared here: Android's Ped.h doesn't, Ped.cpp defines it (libGTASA's DWARF too), and
// nothing else calls it
bool IsPedPointerValid(CPed *pPed);
bool IsPedPointerValid_NotInWorld(CPed *pPed);
// RemoveAnimsFromAnimationBlock and PlayRandomAnimationsFromAnimBlock aren't declared here: Android's Ped.h has
// neither (Ped.cpp defines them, as libGTASA's DWARF has it), and nothing outside Ped.cpp calls them

#include "../Core/player.h"

inline CWanted *CPed::GetPlayerWanted() const
{
    return m_pPlayerData ? m_pPlayerData->m_Wanted : NULL;
}

// an out-of-line copy lands where its address is taken (NetMessages.cpp's CBArray)
inline void CPed::FinishJumpCB(CAnimBlendAssociation *pAnim, void *pData)
{
}
