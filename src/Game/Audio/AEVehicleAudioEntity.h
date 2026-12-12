// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "AETwinLoopSoundManager.h"
#include "../Core/dma.h"
#include "../Vehicles/handlingMgr.h"

class CAESound;
class CEntity;
class CPhysical;
class CPlayerPed;
class CVehicle;

// the engine sounds, m_EngineSounds' indices
enum
{
    AE_SOUND_ENGINE_OFF,
    AE_SOUND_CAR_REV,
    AE_SOUND_CAR_ID,
    AE_SOUND_PLAYER_CRZ,
    AE_SOUND_PLAYER_AC,
    AE_SOUND_PLAYER_OFF,
    AE_SOUND_PLAYER_REVERSE,
    AE_SOUND_NITRO1,
    AE_SOUND_NITRO2,
    AE_SOUND_STEAM,
    AE_SOUND_FUCKED,
    AE_SOUND_MOVING_PARTS,
    AE_SOUND_ENGINE_MAX
};

// what GetVehicleTypeForAudio returns
enum
{
    AE_VEHICLE_AUDIO_TYPE_CAR,
    AE_VEHICLE_AUDIO_TYPE_BIKE,
    AE_VEHICLE_AUDIO_TYPE_GENERIC
};

// tVehicleAudioSettings::RadioType: from the DWARF, an anonymous enum (AEVehicleAudioEntity.h:39)
enum
{
    AE_RADIO,
    AE_RADIO_NONE,
    AE_RADIO_OFF,
    AE_RADIO_ES,
    AE_RADIO_TAXI,
};

// 0x24 bytes, as GetVehicleAudioSettings copies it
struct tVehicleAudioSettings
{
    Int8 VehicleAudioType;  // 0x00
    short PlayerBank;  // 0x02
    short DummyBank;  // 0x04
    Int8 BassSetting;  // 0x06
    float BassFactor;  // 0x08
    float EnginePitch;  // 0x0c
    Int8 HornType;  // 0x10
    float HornPitch;  // 0x14
    Int8 DoorType;  // 0x18
    Int8 EngineUpgrade;  // 0x19
    Int8 RadioStation;  // 0x1a
    Int8 RadioType;  // 0x1b
    Int8 VehicleAudioTypeForName;  // 0x1c
    float EngineVolumeOffset;  // 0x20
};

typedef struct
{
    Int16 EngineSoundType;
    CAESound *SoundPtr;
} tEngineSound;

typedef struct
{
    Int16 BankId;
    Int16 NumberOfUsers;
} tDummyEngineSlot;

// the dummy engine slots (s_DummyEngineSlots). Real name unknown: Android has the literal
#define NUM_DUMMY_ENGINE_SLOTS 10  // real name unknown

// 0x4c bytes
class cVehicleParams
{
public:
    Int32 nSpecificVehicleType;  // 0x00
    int32 nBaseVehicleType;  // 0x04
    Bool8 bDistanceCalculated;  // 0x08
    float fDistSqr;  // 0x0c
    CVehicle *pVehicle;  // 0x10
    cTransmission *pTransmission;  // 0x14
    UInt32 nModelIndexMinusOffset;  // 0x18
    float fSpeed;  // 0x1c
    Int16 ThisAccel;  // 0x20
    Int16 ThisBrake;  // 0x22
    float fAbsSpeed;  // 0x24
    float fZOverSpeed;  // 0x28
    float fSpeedRatio;  // 0x2c
    float *p_fGasPedalAudioRevs;  // 0x30
    float fPrevSpeed;  // 0x34
    UInt8 RealGear;  // 0x38
    Bool8 bHandbrakeOn;  // 0x39
    float fRealRevsRatio;  // 0x3c
    float fWheelSpin;  // 0x40
    Int16 NumGears;  // 0x44
    UInt8 NumDriveWheelsOnGround;  // 0x46
    UInt8 NumDriveWheelsOnGroundLastFrame;  // 0x47
    tWheelState *pWheelState;  // 0x48
    cVehicleParams()
    {
        nSpecificVehicleType = -1;
        nBaseVehicleType = -1;
        bDistanceCalculated = FALSE;
        fDistSqr = 0.0f;
        pVehicle = NULL;
        pTransmission = NULL;
        nModelIndexMinusOffset = 0;
        fSpeed = 0.0f;
        ThisAccel = 0;
        ThisBrake = 0;
        fAbsSpeed = 0.0f;
        fSpeedRatio = 0.0f;
        p_fGasPedalAudioRevs = NULL;
        fPrevSpeed = 0.0f;
        RealGear = 0;
        bHandbrakeOn = FALSE;
        fRealRevsRatio = 0.0f;
        fWheelSpin = 0.0f;
    }
};

// 0x24c bytes: what's between CPhysical and pHandling in CVehicle
class CAEVehicleAudioEntity : public CAEAudioEntity
{
public:
    Int16 m_nStallCounter;  // 0x7c
    static CPlayerPed *s_pPlayerDriver;
    // Android's is a CPlayerPed *: this keeps main's type, as other files link to the name that goes with it
    static CVehicle *s_pPlayerAttachedForRadio;
    tVehicleAudioSettings m_VehicleAudioSetting;  // 0x80
    // the sound bank slots the vehicles' dummy engine banks load into, from SND_BANK_SLOT_DUMMY_ENGINE_0
    static tDummyEngineSlot s_DummyEngineSlots[NUM_DUMMY_ENGINE_SLOTS];
    static tVehicleAudioSettings *s_pVehicleAudioSettingsForRadio;
    static Int16 s_NextDummyEngineSlot;
private:
    Bool8 m_bInitialised;  // 0xa4
    Bool8 m_bPlayerDriven;  // 0xa5
    Bool8 m_bPlayerOnlyAttached;  // 0xa6
    Bool8 m_bPlayerDriverAboutToExit;  // 0xa7
    Bool8 m_bWreckedVehicle;  // 0xa8
    Int8 m_State;  // 0xa9
    UInt8 m_AudioGear;  // 0xaa
    float m_CrzCount;  // 0xac
    Bool8 m_bSingleGear;  // 0xb0
    Int16 m_nRainHitCount;  // 0xb2
    Int16 m_nStalledCount;  // 0xb4
    UInt32 m_nSwapStalledTime;  // 0xb8
    Bool8 m_bSilentStalled;  // 0xbc
    Bool8 m_bHelicoptorDisabled;  // 0xbd
    Bool8 m_bHornOn;  // 0xbe
    Bool8 m_bSirenOn;  // 0xbf
    Bool8 m_bFastSirenOn;  // 0xc0
    float m_HornVolume;  // 0xc4
    Bool8 m_bUsesSiren;  // 0xc8
    UInt32 m_TimeSplashLastTriggered;  // 0xcc
    UInt32 m_TimeBeforeAllowAccelerate;  // 0xd0
    UInt32 m_TimeBeforeAllowCruise;  // 0xd4
    float m_fEventVolume;  // 0xd8
    Int16 m_DummyEngineBank;  // 0xdc
    Int16 m_PlayerEngineBank;  // 0xde
    Int16 m_DummySlot;  // 0xe0
    tEngineSound m_EngineSounds[AE_SOUND_ENGINE_MAX];  // 0xe4
    UInt32 m_TimeLastServiced;  // 0x144
    Int16 m_ACPlayPositionThisFrame;  // 0x148
    Int16 m_ACPlayPositionLastFrame;  // 0x14a
    Int16 m_FramesAgoACLooped;  // 0x14c
    Int16 m_ACPlayPercentWhenStopped;  // 0x14e
    UInt32 m_TimeACStopped;  // 0x150
    Int16 m_ACPlayPositionWhenStopped;  // 0x154
    Int16 m_SurfaceSoundID;  // 0x156
    CAESound *m_SurfaceSoundPtr;  // 0x158
    Int16 m_RoadNoiseSoundID;  // 0x15c
    CAESound *m_RoadNoiseSoundPtr;  // 0x160
    Int16 m_FlatTyreSoundID;  // 0x164
    CAESound *m_FlatTyreSoundPtr;  // 0x168
    Int16 m_ReverseSoundID;  // 0x16c
    CAESound *m_ReverseSoundPtr;  // 0x170
    Int16 m_HornSoundID;  // 0x174
    CAESound *m_HornSoundPtr;  // 0x178
    CAESound *m_SirenSoundPtr;  // 0x17c
    CAESound *m_FastSirenSoundPtr;  // 0x180
    CAETwinLoopSoundEntity m_SkidSound;  // 0x184
    float m_CurrentRotorFrequency;  // 0x22c
    float m_CurrentDummyEngineVolume;  // 0x230
    float m_CurrentDummyEngineFrequency;  // 0x234
    float m_fMovingPartSmoothedSpeed;  // 0x238
    float m_fFadeIn;  // 0x23c
    float m_fFadeOut;  // 0x240
    Bool8 m_bNitroOnLastFrame;  // 0x244
    float m_CurrentNitroRatio;  // 0x248
    static Bool8 s_HelicoptorsDisabled;
public:
    CAEVehicleAudioEntity();
    ~CAEVehicleAudioEntity()
    {
        if (m_bInitialised)
            Terminate();
    }
    void AddAudioEvent(tAudioEvent AudioEvent, float fParam1);
    void AddAudioEvent(tAudioEvent AudioEvent, CEntity *pEntity);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);  // vtable 0
    static void StaticInitialise();
    static void StaticService();
    static tVehicleAudioSettings *StaticGetPlayerVehicleAudioSettingsForRadio();
    static void DisableHelicoptors();
    static void EnableHelicoptors();
    void Initialise(CEntity *pVehicle);
    void Terminate();
    void Service();
    Int16 GetVehicleTypeForAudio();
    // libGTASA's DWARF declares these (AEVehicleAudioEntity.h:194, 195, 198); no libGTASA unit defines them:
    // a payment (#3499)
    UInt8 GetAudioGear();
    Int16 GetPlayerEngineBank();
    Int16 GetACPlayPositionWhenStopped();
    UInt32 GetTimeACStopped() { return m_TimeACStopped; }
    Int16 GetACPlayPercentWhenStopped() { return m_ACPlayPercentWhenStopped; }
    void PlayerAboutToExitVehicleAsDriver();
    void DisableHelicoptor();
    void EnableHelicoptor();
    void TurnOnRadioForVehicle();
    void TurnOffRadioForVehicle();
private:
    void ProcessVehicle(CPhysical *pObject);
    void ProcessDummyVehicleEngine(cVehicleParams &VehicleParams);
    void ProcessPlayerVehicleEngine(cVehicleParams &vp);
    void ProcessDummyStateTransition(Int16 NewState, float fRatio, cVehicleParams &vp);
    void ProcessVehicleSkidding(cVehicleParams &VehicleParams);
    void ProcessVehicleRoadNoise(cVehicleParams &VehicleParams);
    void ProcessVehicleFlatTyre(cVehicleParams &VehicleParams);
    void ProcessReverseGear(cVehicleParams &VehicleParams);
    void CancelVehicleEngineSound(Int16 SoundType);
    void UpdateVehicleEngineSound(Int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void StartVehicleEngineSound(Int16 SoundType, float Frequency, float Volume);
    float GetVolumeForDummyIdle(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyIdle(float fRatio, float fFadeRatio);
    float GetVolumeForDummyRev(float fRatio, float fFadeRatio);
    float GetFrequencyForDummyRev(float fRatio, float fFadeRatio);
    void PlaySkidSound(Int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayRoadNoiseSound(Int16 RoadNoiseSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayFlatTyreSound(Int16 FlatTyreSoundID, float Frequency, float VehicleRelativeVolume);
    void PlayReverseSound(Int16 ReverseSoundID, float Frequency, float VehicleRelativeVolume);
    void UpdateGasPedalAudio(CVehicle *pVehicle, Int32 nVehicleType);
    Int16 RequestNewPlayerCarEngineSound(Int16 SoundType, float Frequency, float VehicleRelativeVolume);
    void JustGotInVehicleAsDriver();
    void JustGotOutOfVehicleAsDriver();
    void JustWreckedVehicle();
    Bool8 CopHeli();
    void GetAccelAndBrake(cVehicleParams &vp);
    Bool8 JustFinishedAccelerationLoop();
    tVehicleAudioSettings GetVehicleAudioSettings(Int16 ModelId);
    float GetFreqForPlayerEngineSound(cVehicleParams &vp, Int16 SoundType);
    float GetFreqForIdle(float fRatio);
    float GetVolForPlayerEngineSound(cVehicleParams &vp, Int16 SoundType);
    float GetVehicleDriveWheelSkidValue(CVehicle *pVehicle, int32 WheelState, float fGasPedalAudioRevs,
                                        cTransmission *pTransmission, float fSpeed);
    float GetVehicleNonDriveWheelSkidValue(CVehicle *pVehicle, int32 WheelState, cTransmission *pTransmission,
                                           float fSpeed);
    Bool8 IsAccInhibitedBackwards(cVehicleParams &vp);
    Bool8 IsAccInhibited(cVehicleParams &vp);
    Bool8 IsAccInhibitedForLowSpeed(cVehicleParams &vp);
    Bool8 IsAccInhibitedForTime();
    void InhibitAccForTime(UInt32 Time);
    Bool8 IsCrzInhibitedForTime();
    void InhibitCrzForTime(UInt32 Time);
    void ProcessRainOnVehicle(cVehicleParams &VehicleParams);
    void ProcessNitro(cVehicleParams &vp);
    void ProcessAircraft(cVehicleParams &vp);
    CVector GetAircraftNearPosition();
    void PlayAircraftSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Volume, float Frequency);
    void ProcessPlayerJet(cVehicleParams &vp);
    void ProcessPlayerProp(cVehicleParams &vp);
    void ProcessPlayerHeli(cVehicleParams &vp);
    void ProcessPlayerSeaPlane(cVehicleParams &vp);
    void ProcessDummyJet(cVehicleParams &vp);
    void ProcessDummyProp(cVehicleParams &vp);
    void ProcessAIProp(cVehicleParams &vp);
    void ProcessDummyHeli(cVehicleParams &vp);
    void ProcessAIHeli(cVehicleParams &vp);
    void ProcessDummySeaPlane(cVehicleParams &vp);
    void ProcessGenericJet(Bool8 bEngineOn, cVehicleParams &vp, float fEngineSpeed, float fAccelRatio,
                           float fBrakeRatio, float fStalledVolume, float fStalledFrequency);
    void ProcessPlayerBicycle(cVehicleParams &vp);
    void ProcessDummyBicycle(cVehicleParams &vp);
    void PlayBicycleSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Volume, float Frequency);
    float GetBaseVolumeForBicycleTyre(float fRatio);
    float GetFlyingMetalVolume(CPhysical *pPhysical);
    void ProcessVehicleSirenAlarmHorn(cVehicleParams &VehicleParams);
    void GetHornState(Bool8 *pbHornOn, cVehicleParams &VehicleParams);
    void GetSirenState(Bool8 *pbSirenOn, Bool8 *pbFastSirenOn, cVehicleParams &VehicleParams);
    void PlayHornOrSiren(Bool8 bHornOn, Bool8 bSirenOn, Bool8 bFastSirenOn, cVehicleParams &VehicleParams);
    void ProcessBoatEngine(cVehicleParams &VehicleParams);
    void UpdateBoatSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Frequency, float Volume);
    void StopGenericEngineSound(Int16 SoundType);
    void ProcessBoatMovingOverWater(cVehicleParams &VehicleParams);
    void ProcessDummyTrainEngine(cVehicleParams &VehicleParams);
    void ProcessPlayerTrainEngine(cVehicleParams &VehicleParams);
    void UpdateTrainSound(Int16 SoundType, Int16 SlotID, Int16 SoundID, float Frequency, float Volume);
    void ProcessTrainTrackSound(cVehicleParams &VehicleParams);
    void ProcessPlayerTrainBrakes(cVehicleParams &VehicleParams);
    void PlayTrainBrakeSound(Int16 SurfaceSoundID, float Frequency, float VehicleRelativeVolume);
    void ProcessSpecialVehicle(cVehicleParams &VehicleParams);
    void ProcessDummyRCPlane(cVehicleParams &vp);
    void ProcessPlayerRCPlane(cVehicleParams &vp);
    void ProcessDummyRCHeli(cVehicleParams &vp);
    void ProcessPlayerRCHeli(cVehicleParams &vp);
    void ProcessDummyRCCar(cVehicleParams &vp);
    void ProcessPlayerRCCar(cVehicleParams &vp);
    void ProcessDummyHovercraft(cVehicleParams &vp);
    void ProcessPlayerHovercraft(cVehicleParams &vp);
    void ProcessDummyGolfCart(cVehicleParams &vp);
    void ProcessPlayerGolfCart(cVehicleParams &vp);
    void ProcessPlayerCombine(cVehicleParams &vp);
    void ProcessEngineDamage(cVehicleParams &vp);
    void UpdateGenericVehicleSound(Int16 SoundType, Int16 SlotID, Int16 BankID, Int16 SoundID, float fFrequency,
                                   float fVolume, float fRollOff);
    void ProcessMovingParts(cVehicleParams &vp);
public:
    static Int16 RequestBankSlot(Int16 BankId);
    static void StoppedUsingBankSlot(Int16 AbsoluteBankSlotId);
    static Bool8 DoesBankSlotContainThisBank(Int16 AbsoluteBankSlotId, Int16 DummyEngineBank);
    static Int16 DemandBankSlot(Int16 BankId);
};
