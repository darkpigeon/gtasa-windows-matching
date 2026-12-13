// CReplay, from this binary alone: Android's replay.cpp compiles to nothing. Its functions are filed under
// Game/Core/player.cpp in config/functions.csv, but they sit between remote.cpp and restart.cpp, as replay.cpp would.
#include <new>
#include <string.h>
#include "../Core/Camera.h"
#include "replay.h"
#include "../Animation/RpAnimBlend.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/AEVehicleAudioEntity.h"
#include "../Audio/AudioEngine.h"
#include "../Collision/Collision.h"
#include "../Core/Clock.h"
#include "../Core/Debug.h"
#include "../Core/FileMgr.h"
#include "../Core/Fire.h"
#include "../Core/Game.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/controllerconfig.h"
#include "../Core/zones.h"
#include "../FrontEnd/Frontend.h"
#include "../Objects/Object.h"
#include "../Clothes/clothes.h"
#include "../Core/World.h"
#include "../Core/player.h"
// AnimBlendAssocGroup.h here and AnimManager.h after AnimBlendAssociation.h: the original's layout places them, as
// replay.obj's run has CAnimBlendAssocGroup's, CAnimBlendAssociation's and CAnimManager's copies in that order, which is
// AnimManager.obj's own run order
#include "../Animation/AnimBlendAssocGroup.h"
// it calls CAnimBlendAssociation's members, and Ped.h no longer brings the header: here, where it reached it through
// CivilianPed.h's Ped.h before
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
// entryexits.h isn't in the unit's precompiled header (precompiled_maths.h): its line is where the original's run has
// CEntryExitManager::GetEnterState's copy (45b100), after CAnimBlendAssociation's
#include "../Control/entryexits.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/copped.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/Draw.h"
#include "../Renderer/color.h"
#include "../Renderer/fluff.h"
#include "../Renderer/skidmarks.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/font.h"
#include "../Renderer/RealTimeShadow.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Text/text.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/train.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponEffects.h"
#include "../Weapons/explosion.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"
#include "../Core/ModelIds.h"

// FindSizeOfPacket's cases are grouped by size, in the order of the original's blocks, as nothing gives the packet
// types' real names to give their order.

#include "../Network/NetMessages.h"

// The numbers left bare in this file (#4452): the anim blend deltas (100.0f, 1000.0f for an instant blend), the replay
// text's CRGBA colour, the camera matrix's rows taken 4 floats apart (explained at the loops) and the debug sum of a
// packet's bytes (explained at its FAKEMATCH); the unused arrays are sized as the original's bytes are

// The file's .bss in the reverse of the original's order (97f668-a430b0), as the precompiled header lays out what has no
// initialiser last defined first (decompiling.md, "The order of a file's .bss"). What the globals are isn't known, so
// they're named from their use; the unused ones nothing refers to are only where the original has bytes nothing names.
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_a4308c)
enum
{
    REPLAY_BUFFER_UNUSED,
    REPLAY_BUFFER_FULL,
    REPLAY_BUFFER_RECORDING,
};
uint32 aUnusedA4308C[3] = {0};
uint8 CReplay::Mode;
bool CReplay::bReplayEnabled = true;
#ifdef PLATFORM_PSP
uint8 CReplay::Buffers[REPLAY_NUM_BUFFERS][4];  // (replay.h: no replays on the PSP)
#else
uint8 CReplay::Buffers[REPLAY_NUM_BUFFERS][REPLAY_BUFFER_SIZE];
#endif
// real name unknown: named from its use: each buffer's state (was unk_97fb7c)
uint8 aBufferStates[REPLAY_NUM_BUFFERS];  // each buffer's state: 0 unused, 1 full, 2 being recorded
CAddressInReplayBuffer CReplay::Record;
// real name unknown: named from its use: where playback reads, as CReplay::Record is where recording writes (was unk_97fb64)
CAddressInReplayBuffer PlaybackAddress;  // where playback reads, as CReplay::Record is where recording writes
// what StoreStuffInMem keeps, and RestoreStuffFromMem puts back
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb60)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb5c)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb58)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb54)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb50)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb4c)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb48)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb44)
uint32 StoredTimeInMilliseconds, StoredTimeInMillisecondsNonClipped, StoredPreviousTimeInMilliseconds, StoredPPreviousTimeInMilliseconds, StoredPPPreviousTimeInMilliseconds, StoredPPPPreviousTimeInMilliseconds, StoredTimeInMillisecondsPauseMode, StoredFrameCounter;
// real name unknown: named from its use in CReplay::Update (was unk_97fb40)
uint32 LastRecordTime;  // when Update last recorded a frame
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb3c)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb38)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fb34)
float StoredTimeScale, StoredTimeStep, StoredTimeStepNonClipped;
// real name unknown: named from its use: CReplay::TriggerPlayback's CamMode (was unk_97fb30)
uint8 PlaybackCamMode;  // TriggerPlayback's first four arguments
// real name unknown: named from its use: CReplay::TriggerPlayback's CamX (was unk_97fb2c)
// real name unknown: named from its use: CReplay::TriggerPlayback's CamY (was unk_97fb28)
// real name unknown: named from its use: CReplay::TriggerPlayback's CamZ (was unk_97fb24)
float PlaybackCamX, PlaybackCamY, PlaybackCamZ;
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97fb10)
uint32 aUnused97FB10[5];
// real name unknown: only cleared, in CReplay::Init (was unk_97fb0c)
// real name unknown: only cleared, in CReplay::Init (was unk_97fb08)
// real name unknown: only cleared, in CReplay::Init (was unk_97fb04)
// real name unknown: only cleared, in CReplay::Init (was unk_97fb00)
uint32 nUnusedInit1, nUnusedInit2, nUnusedInit3, nUnusedInit4;
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97fafc)
uint32 nUnused97FAFC;
uint8 *CReplay::pStoredCam;
uint32 nUnusedInit5; // real name unknown: only cleared, in CReplay::Init (was unk_97faf4)
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97faf0)
uint32 nUnused97FAF0;
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97faef)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97faee)
uint8 StoredGameClockHours, StoredGameClockMinutes;
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97faec)
Int16 StoredOldWeatherType;
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fae8)
Int16 StoredNewWeatherType;
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fae4)
float StoredWeatherInterpolation;
bool CReplay::bPlayingBackFromFile;
bool CReplay::bAllowLookAroundCam;
// ProcessLookAroundCam's: the camera's distance, pitch and heading from the point at PlaybackCamTargetX, and something that
// turns the look-around camera off
// real name unknown: named from its use in CReplay::ProcessLookAroundCam (was unk_97fadc)
// real name unknown: named from its use in CReplay::ProcessLookAroundCam (was unk_97fad8)
// real name unknown: named from its use in CReplay::ProcessLookAroundCam (was unk_97fad4)
float LookAroundCamHeading, LookAroundCamPitch, LookAroundCamDist;
uint32 LookAroundCamCounter; // real name unknown: named from its use in CReplay::ProcessLookAroundCam (was unk_97fad0)
// the time steps left before the look-around camera goes back (#4956): LookAroundCamCounter stays non-zero until then
static float LookAroundCamTimeLeft;
// whether ProcessLookAroundCam has taken this frame's mouse movement and time step (#4956): a playback frame that plays
// more than one recorded frame (Update) runs it once for each, and only the first of them takes them
static bool bLookAroundCamFrameTaken;
// real name unknown: named from its use in CReplay::FinishPlayback (was unk_97facc)
bool bLoadSceneAfterPlayback;  // TriggerPlayback asks FinishPlayback to load the scene at the three floats below
// real name unknown: named from its use in CReplay::FinishPlayback (was unk_97fac8)
// real name unknown: named from its use in CReplay::FinishPlayback (was unk_97fac4)
// real name unknown: named from its use in CReplay::FinishPlayback (was unk_97fac0)
float LoadSceneX, LoadSceneY, LoadSceneZ;  // where FinishPlayback loads the scene, kept by TriggerPlayback
// real name unknown: named from its use: kept by CReplay::TriggerPlayback (was unk_97fabc)
Int32 StoredRadioStation;  // the radio station, kept by TriggerPlayback
// real name unknown: named from its use: kept by CReplay::TriggerPlayback (was unk_97fab8)
uint8 StoredCurrArea;  // CGame::currArea, kept by TriggerPlayback
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fab4)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fab0)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97faac)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97faa8)
Int32 StoredNumCivMale, StoredNumCivFemale, StoredNumCop, StoredNumEmergency;
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa80)
Int32 aStoredNumGang[NUM_GANGS];
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa7c)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa78)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa74)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa70)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa6c)
// real name unknown: kept by CReplay::StoreStuffInMem for RestoreStuffFromMem (was unk_97fa68)
Int32 StoredNumDealers, StoredTotalCarPassengerPeds, StoredTotalCivPeds, StoredTotalGangPeds, StoredTotalPeds, StoredTotalMissionPeds;
int32 CReplay::m_PedPoolConversion[NUM_PEDS];
int32 CReplay::m_VehiclePoolConversion[NUM_VEHICLES];
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97f67c)
uint32 nUnused97F67C;
// real name unknown: named from its use: what the replay camera looks at (was unk_97f678)
// real name unknown: named from its use: what the replay camera looks at (was unk_97f674)
// real name unknown: named from its use: what the replay camera looks at (was unk_97f670)
float PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ;  // what the replay camera looks at, z first
// real name unknown: named from its use in CReplay::ProcessLookAroundCam, set from the camera packet (was unk_97f66d)
bool8 bLookAroundCamDisabled;
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97f66c)
bool8 bUnused97F66C;
// real name unknown: nothing refers to it: a placeholder for what the original has there (was unk_97f668)
uint32 nUnused97F668;
// Copying it here is what emits CPlayerInfo's and CPlayerPedData's implicit operator=s (45def0 and 45c4b0), both
// moved in the cracked exe. CPlayerInfo's is equivalent: it differs only in base and index swapped in m_skinName's copy
// loop (45e1b6). It isn't dual (solo35, checked again by hd19 on 2026-11-18): Steam's 462910 (certain) copies a byte at
// 0x146 (`movzx ecx, byte ptr [edi + 0x146]; mov [esi + 0x146], cl`) that 1.0's CPlayerInfo hasn't, so Steam's class
// differs, and VC10 from this source is 0x316 bytes against Steam's 0x326. CPlayerPedData's is dual: its bit field copies at 0x34 read an esi that's never set and skip bits
// 0 to 8 in the compact exe, as the crack nopped the SecuROM check that stood for them (10 nops at 1561d4c in the
// cracked exe) and our base's maker dropped the nops (tools/securom/crack-nops.csv). The rest is cl's, and (steam2) the
// source compiles with VC10 to Steam's 460b10 (certain) byte for byte, which vouches for the bit copies too (tl1).
// try-func.py --dual leaves out cl's code the nops stood for, and compares the rest as an equivalent function's.
// (tri2, 2026-11-13) Triage: CPlayerPedData's first copied bit is bit 0 here (`and edx, 1`) and bit 9 in the original
// (`and edx, 200h`), with esi read before it's set: crack bytes, not a back-end stage [48/550]
CPlayerInfo CReplay::PlayerInfo;

// Defined after IsThisVehicleUsedInRecording (below), and DealWithNewPedPacket calls it first
void RestorePlayerClothes(CPedClothesDesc *pClothes, CPacketPlayerClothes *pPacket);

void PrintElementsInPtrList()
{
}

bool HasAnimGroupLoaded(AssocGroupId groupId)
{
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimBlendAssoc(groupId)->GetAnimBlock();
    if (pAnimBlock == NULL)
        return false;
    return pAnimBlock->m_loaded;
}

void CReplay::DisableReplays()
{
    bReplayEnabled = false;
}

void CReplay::EnableReplays()
{
    bReplayEnabled = true;
}

// the ped's animations as the ped update packet keeps them
// real name unknown: named from what it does (PC only) (was sub_45b170)
void StorePedAnimations(CPed *pPed, CStoredAnimationState *pState)
{
    CAnimBlendAssociation *p2ndAnim;
    float BlendVal2nd;
    CAnimBlendAssociation *pAnim =
        RpAnimBlendClumpGetMainAssociation((RpClump *)pPed->m_pRwObject, &p2ndAnim, &BlendVal2nd);
    if (pAnim)
    {
        pState->m_nAnimId = pAnim->GetAnimId();
        pState->m_nTime = CLAMP(pAnim->GetCurrentTime(), 0.0f, REPLAY_ANIM_TIME_MAX) * REPLAY_ANIM_TIME_PACK;
        pState->m_nSpeed = CLAMP(pAnim->GetSpeed(), 0.0f, REPLAY_ANIM_SPEED_MAX) * REPLAY_ANIM_SPEED_PACK;
        pState->m_nGroupId = pAnim->GetAnimGrp();
    }
    else
    {
        pState->m_nAnimId = ANIM_STD_IDLE;
        pState->m_nTime = 0;
        pState->m_nSpeed = REPLAY_ANIM_SPEED_PACKED_NORMAL;
        pState->m_nGroupId = 0;
    }
    if (p2ndAnim)
    {
        pState->m_nSecondAnimId = p2ndAnim->GetAnimId();
        pState->m_nSecondTime = CLAMP(p2ndAnim->GetCurrentTime(), 0.0f, REPLAY_ANIM_TIME_MAX) *
            REPLAY_ANIM_TIME_PACK;
        pState->m_nSecondSpeed = CLAMP(p2ndAnim->GetSpeed(), 0.0f, REPLAY_ANIM_SPEED_MAX) * REPLAY_ANIM_SPEED_PACK;
        pState->m_nSecondBlend = CLAMP(BlendVal2nd, 0.0f, REPLAY_ANIM_BLEND_MAX) * REPLAY_ANIM_BLEND_PACK;
        pState->m_nSecondGroupId = p2ndAnim->GetAnimGrp();
    }
    else
    {
        pState->m_nSecondAnimId = 0;
        pState->m_nSecondTime = 0;
        pState->m_nSecondSpeed = 0;
        pState->m_nSecondBlend = 0;
        pState->m_nSecondGroupId = 0;
    }
    CAnimBlendAssociation *pPartialAnim = RpAnimBlendClumpGetMainPartialAssociation((RpClump *)pPed->m_pRwObject);
    if (pPartialAnim && pPartialAnim->GetAnimId() >= 0)
    {
        pState->m_nPartialAnimId = pPartialAnim->GetAnimId();
        pState->m_nPartialTime = CLAMP(pPartialAnim->GetCurrentTime(), 0.0f, REPLAY_ANIM_TIME_MAX) *
            REPLAY_ANIM_TIME_PACK;
        pState->m_nPartialSpeed = CLAMP(pPartialAnim->GetSpeed(), 0.0f, REPLAY_ANIM_SPEED_MAX) *
            REPLAY_ANIM_SPEED_PACK;
        pState->m_nPartialBlend = CLAMP(pPartialAnim->GetBlendAmount(), 0.0f, REPLAY_ANIM_BLEND_MAX) *
            REPLAY_ANIM_BLEND_PACK;
        pState->m_nPartialGroupId = pPartialAnim->GetAnimGrp();
    }
    else
    {
        pState->m_nPartialAnimId = 0;
        pState->m_nPartialTime = 0;
        pState->m_nPartialSpeed = 0;
        pState->m_nPartialBlend = 0;
        pState->m_nPartialGroupId = 0;
    }
}

// puts back what StorePedAnimations kept
// real name unknown: named from what it does (PC only) (was sub_45b4d0)
// (lbl, 2026-11-23) PC only, so libGTASA has no copy and Steam has no pair. The second anim's missing-group arm was a
// `goto` past the `if (pAnim)` block. `pAnim = NULL;` there gives the same bytes without a label
void RestorePedAnimations(CPed *pPed, CStoredAnimationState *pState)
{
    CAnimBlendAssociation *pAnim;
    if (pState->m_nAnimId <= ANIM_STD_IDLE)
        pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup,
                                             (AnimationId)pState->m_nAnimId, 100.0f);
    else if (HasAnimGroupLoaded((AssocGroupId)pState->m_nGroupId))
        pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, (AssocGroupId)pState->m_nGroupId,
                                             (AnimationId)pState->m_nAnimId, 100.0f);
    else
        pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_STD_PED, ANIM_STD_WALK, 100.0f);
    pAnim->SetCurrentTime(pState->m_nTime * REPLAY_ANIM_TIME_UNPACK);
    pAnim->SetSpeed(pState->m_nSpeed * REPLAY_ANIM_SPEED_UNPACK);
    pAnim->SetBlend(1.0f, 1.0f);
    pAnim->ClearCallback();

    if (pState->m_nSecondBlend && pState->m_nSecondAnimId)
    {
        float CurrentTime = pState->m_nSecondTime * REPLAY_ANIM_TIME_UNPACK;
        float Speed = pState->m_nSecondSpeed * REPLAY_ANIM_SPEED_UNPACK;
        float Blend = pState->m_nSecondBlend * REPLAY_ANIM_BLEND_UNPACK;
        if (pState->m_nSecondAnimId <= ANIM_STD_IDLE)
            pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, pPed->m_motionAnimGroup,
                                                 (AnimationId)pState->m_nSecondAnimId, 100.0f);
        else if (CAnimManager::GetAnimBlendAssoc((AssocGroupId)pState->m_nSecondGroupId)->GetNumAnimations() > 0)
            pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, (AssocGroupId)pState->m_nSecondGroupId,
                                                 (AnimationId)pState->m_nSecondAnimId, 100.0f);
        else
            pAnim = NULL;  // what the `if (pAnim)` below tests for; cl threads it into the test (no code)
        if (pAnim)
        {
            pAnim->SetCurrentTime(CurrentTime);
            pAnim->SetSpeed(Speed);
            pAnim->SetBlend(Blend, 1.0f);
            pAnim->ClearCallback();
        }
    }
    RpAnimBlendClumpRemoveAssociations((RpClump *)pPed->m_pRwObject, ABA_FLAG_ISPARTIAL);
    if (pState->m_nPartialAnimId)
    {
        float CurrentTime = pState->m_nPartialTime * REPLAY_ANIM_TIME_UNPACK;
        float Speed = pState->m_nPartialSpeed * REPLAY_ANIM_SPEED_UNPACK;
        float Blend = pState->m_nPartialBlend * REPLAY_ANIM_BLEND_UNPACK;
        if (Blend > 0.0f && pState->m_nPartialAnimId != ANIM_STD_IDLE &&
            HasAnimGroupLoaded((AssocGroupId)pState->m_nPartialGroupId))
        {
            pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, (AssocGroupId)pState->m_nPartialGroupId,
                                                 (AnimationId)pState->m_nPartialAnimId, 1000.0f);
            pAnim->SetCurrentTime(CurrentTime);
            pAnim->SetSpeed(Speed);
            pAnim->SetBlendAmount(Blend);
            pAnim->SetBlendDelta(0.0f);
        }
    }
}

// the ped update packet, with its animations as StorePedAnimations keeps them
// real name unknown: named from what it does (PC only) (was sub_45c940)
void StorePedUpdatePacket(CPed *pPed, uint8 Index)
{
    CPacketPedUpdate *pPacket = (CPacketPedUpdate *)&CReplay::Record.field_4[CReplay::Record.field_0];
    pPacket->m_nIndex = Index;
    pPacket->m_nType = REPLAY_PACKET_PED_UPDATE;
    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a heading past pi wraps
    pPacket->m_nHeading = ClFtol(pPed->m_fCurrentHeading * REPLAY_ANGLE_PACK);
    pPacket->m_Matrix.CompressFromFullMatrix(*pPed->m_pMat);
    pPacket->m_nMotionAnimGroup = pPed->m_motionAnimGroup;
    pPacket->m_nLighting = pPed->m_lightingFromCollision * REPLAY_LIGHTING_PACK;
    pPacket->m_nFlags = (pPacket->m_nFlags & ~REPLAY_PED_FLAG_VISIBLE) |
        (pPed->m_nFlags.bIsVisible & REPLAY_PED_FLAG_VISIBLE);
    pPacket->m_nFlags = (pPacket->m_nFlags & ~REPLAY_PED_FLAG_TUNNEL) |
        ((pPed->m_nFlags.bTunnel << 1) & REPLAY_PED_FLAG_TUNNEL);
    pPacket->m_nFlags = (pPacket->m_nFlags & ~REPLAY_PED_FLAG_TUNNEL_TRANSITION) |
        ((pPed->m_nFlags.bTunnelTransition << 2) & REPLAY_PED_FLAG_TUNNEL_TRANSITION);
    if (pPed == FindPlayerPed() && gbFirstPersonRunThisFrame)
        pPacket->m_nFlags &= ~REPLAY_PED_FLAG_VISIBLE;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        pPacket->m_nVehicleIndex = (CPools::GetVehiclePool().GetIndex(pPed->m_pMyVehicle) >> POOL_INDEX_SHIFT) + 1;
    else
        pPacket->m_nVehicleIndex = 0;
    pPacket->m_nWeaponModel = pPed->WeaponModelInHand;
    StorePedAnimations(pPed, &pPacket->m_AnimState);
    CReplay::Record.field_0 += REPLAY_PACKET_PED_UPDATE_SIZE;
}

void CPacketVehicleUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_1 = Index;
    field_4.CompressFromFullMatrix(*pVehicle->m_pMat);
    // the ports (#4427, ubG): PC's low bits of __ftol2's 64-bit integer (dma.h's ClFtol); a negative health or
    // gas pedal wraps, and so do the speeds and angles below
    field_2 = ClFtol(CMaths::Min(VEHICLE_HEALTH_FULL, pVehicle->m_nHealth) * REPLAY_VEHICLE_HEALTH_PACK);
    field_3 = ClFtol(pVehicle->m_fGasPedal * REPLAY_GAS_PEDAL_PACK);
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        field_1c = ((CAutomobile *)pVehicle)->Damage.m_Panels;
    else
        field_1c = 0;
    field_20[0] = ClFtol(CLAMP(pVehicle->m_vecMoveSpeed.x, -REPLAY_MOVE_SPEED_MAX, REPLAY_MOVE_SPEED_MAX) *
        REPLAY_MOVE_SPEED_PACK);
    field_20[1] = ClFtol(CLAMP(pVehicle->m_vecMoveSpeed.y, -REPLAY_MOVE_SPEED_MAX, REPLAY_MOVE_SPEED_MAX) *
        REPLAY_MOVE_SPEED_PACK);
    field_20[2] = ClFtol(CLAMP(pVehicle->m_vecMoveSpeed.z, -REPLAY_MOVE_SPEED_MAX, REPLAY_MOVE_SPEED_MAX) *
        REPLAY_MOVE_SPEED_PACK);
    field_1a = pVehicle->m_nModelIndex;
    field_2d = pVehicle->m_colour1;
    field_2e = pVehicle->m_colour2;
    field_2f_1 = pVehicle->m_nFlags.bIsVisible;
    field_2f_2 = pVehicle->m_nFlags.bTunnel;
    field_2f_3 = pVehicle->m_nFlags.bTunnelTransition;
    if (pVehicle == FindPlayerVehicle() && gbFirstPersonRunThisFrame)
        field_2f_1 = false;
    if (pVehicle->m_nModelIndex == MODEL_RHINO)
        field_23 = ClFtol(((CAutomobile *)pVehicle)->GunOrientation * REPLAY_ANGLE_PACK);
    else
        field_23 = ClFtol(pVehicle->m_fSteerAngle * REPLAY_STEER_PACK);
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;
        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            field_24[i] = pCar->m_aWheelRatios[i] * REPLAY_WHEEL_RATIO_PACK;
            field_28[i] = ClFtol(pCar->m_aWheelPitchAngles[i] * REPLAY_ANGLE_PACK);
        }
        field_18[0] = pCar->Door[FRONT_LEFT_DOOR].m_fAngle * REPLAY_DOOR_ANGLE_PACK;
        field_18[1] = pCar->Door[FRONT_RIGHT_DOOR].m_fAngle * REPLAY_DOOR_ANGLE_PACK;
        field_2c = 0;
        if (pCar->Damage.m_Door[BONNET] == DT_DOOR_MISSING)
            field_2c = REPLAY_MISSING_BONNET;
        if (pCar->Damage.m_Door[BOOT] == DT_DOOR_MISSING)
            field_2c |= REPLAY_MISSING_BOOT;
        if (pCar->Damage.m_Door[FRONT_LEFT_DOOR] == DT_DOOR_MISSING)
            field_2c |= REPLAY_MISSING_FRONT_LEFT_DOOR;
        if (pCar->Damage.m_Door[FRONT_RIGHT_DOOR] == DT_DOOR_MISSING)
            field_2c |= REPLAY_MISSING_FRONT_RIGHT_DOOR;
        if (pCar->Damage.m_Door[REAR_LEFT_DOOR] == DT_DOOR_MISSING)
            field_2c |= REPLAY_MISSING_REAR_LEFT_DOOR;
        if (pCar->Damage.m_Door[REAR_RIGHT_DOOR] == DT_DOOR_MISSING)
            field_2c |= REPLAY_MISSING_REAR_RIGHT_DOOR;
    }
    field_2f_0 = pVehicle->m_nPhysicalFlags.bRenderScorched;
    field_30 = pVehicle->m_vehicleType;
}

void CPacketVehicleUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    if (pVehicle == NULL)
        return;

    CMatrix NewMatrix;
    field_4.DecompressIntoFullMatrix(NewMatrix);
    CMatrix OldMatrix(pVehicle->GetMatrix());
    OldMatrix.ScaleAll(1.0f - Interpolation);
    NewMatrix.ScaleAll(Interpolation);
    OldMatrix += NewMatrix;
    *pVehicle->m_pMat = OldMatrix;
    pVehicle->SetTurnSpeed(0.0f, 0.0f, 0.0f);
    pVehicle->m_nHealth = field_2 * REPLAY_VEHICLE_HEALTH_UNPACK;
    pVehicle->m_fGasPedal = field_3 * REPLAY_GAS_PEDAL_UNPACK;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        ApplyPanelDamageToCar(field_1c, (CAutomobile *)pVehicle, true);
    pVehicle->m_vecMoveSpeed = CVector(field_20[0] * REPLAY_MOVE_SPEED_UNPACK, field_20[1] * REPLAY_MOVE_SPEED_UNPACK,
                                       field_20[2] * REPLAY_MOVE_SPEED_UNPACK);
    pVehicle->m_nFlags.bIsVisible = field_2f_1;
    pVehicle->m_nFlags.bTunnel = field_2f_2;
    pVehicle->m_nFlags.bTunnelTransition = field_2f_3;
    if (pVehicle->m_nModelIndex == MODEL_RHINO)
    {
        ((CAutomobile *)pVehicle)->GunOrientation = field_23 * REPLAY_ANGLE_UNPACK;
        pVehicle->m_fSteerAngle = 0.0f;
    }
    else
        pVehicle->m_fSteerAngle = field_23 * REPLAY_STEER_UNPACK;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;
        for (int32 i = 0; i < MAX_WHEELS; i++)
        {
            pCar->m_aWheelRatios[i] = field_24[i] * REPLAY_WHEEL_RATIO_UNPACK;
            pCar->m_aWheelPitchAngles[i] = field_28[i] * REPLAY_ANGLE_UNPACK;
        }
        pCar->Door[FRONT_LEFT_DOOR].m_fAngle = field_18[0] * REPLAY_DOOR_ANGLE_UNPACK;
        pCar->Door[FRONT_RIGHT_DOOR].m_fAngle = field_18[1] * REPLAY_DOOR_ANGLE_UNPACK;
        pCar->Door[FRONT_LEFT_DOOR].m_fPrevAngle = pCar->Door[FRONT_LEFT_DOOR].m_fAngle;
        pCar->Door[FRONT_RIGHT_DOOR].m_fPrevAngle = pCar->Door[FRONT_RIGHT_DOOR].m_fAngle;
        if (field_18[0])
            pCar->Damage.m_Door[FRONT_LEFT_DOOR] = DT_DOOR_SWINGING_FREE;
        if (field_18[1])
            pCar->Damage.m_Door[FRONT_RIGHT_DOOR] = DT_DOOR_SWINGING_FREE;
        if ((field_2c & REPLAY_MISSING_BONNET) && pCar->Damage.GetDoorStatus(BONNET) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(BONNET, DT_DOOR_MISSING);
            pCar->SetDoorDamage(BONNET, true);
        }
        if ((field_2c & REPLAY_MISSING_BOOT) && pCar->Damage.GetDoorStatus(BOOT) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(BOOT, DT_DOOR_MISSING);
            pCar->SetDoorDamage(BOOT, true);
        }
        if ((field_2c & REPLAY_MISSING_FRONT_LEFT_DOOR) &&
            pCar->Damage.GetDoorStatus(FRONT_LEFT_DOOR) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(FRONT_LEFT_DOOR, DT_DOOR_MISSING);
            pCar->SetDoorDamage(FRONT_LEFT_DOOR, true);
        }
        if ((field_2c & REPLAY_MISSING_FRONT_RIGHT_DOOR) &&
            pCar->Damage.GetDoorStatus(FRONT_RIGHT_DOOR) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(FRONT_RIGHT_DOOR, DT_DOOR_MISSING);
            pCar->SetDoorDamage(FRONT_RIGHT_DOOR, true);
        }
        if ((field_2c & REPLAY_MISSING_REAR_LEFT_DOOR) && pCar->Damage.GetDoorStatus(REAR_LEFT_DOOR) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(REAR_LEFT_DOOR, DT_DOOR_MISSING);
            pCar->SetDoorDamage(REAR_LEFT_DOOR, true);
        }
        if ((field_2c & REPLAY_MISSING_REAR_RIGHT_DOOR) &&
            pCar->Damage.GetDoorStatus(REAR_RIGHT_DOOR) != DT_DOOR_MISSING)
        {
            pCar->Damage.SetDoorStatus(REAR_RIGHT_DOOR, DT_DOOR_MISSING);
            pCar->SetDoorDamage(REAR_RIGHT_DOOR, true);
        }
    }
    if (!pVehicle->m_nVehicleFlags.bEngineBroken)
        pVehicle->m_nVehicleFlags.bEngineOn = true;
    else
        pVehicle->m_nVehicleFlags.bEngineOn = false;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        ((CAutomobile *)pVehicle)->m_nDriveWheelsOnGround = MAX_WHEELS;
    pVehicle->SetAreaCode(CGame::currArea);
    CWorld::Remove(pVehicle);
    CWorld::Add(pVehicle);
    pVehicle->m_nPhysicalFlags.bRenderScorched = field_2f_0;
}

// type 1 is this class alone; the other vehicle types' packets are derived from it
void CPacketVehicleUpdate::FillCar(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_VEHICLE;
    Fill(pVehicle, Index);
}

void CPacketVehicleUpdate::ExtractCar(CVehicle *pVehicle, float Interpolation)
{
    Extract(pVehicle, Interpolation);
}

void CPacketBmxUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_BMX;
    CPacketVehicleUpdate::Fill(pVehicle, Index);
    m_nLeanAngle = pVehicle->GetRideAnimData()->m_fLeanAngle * REPLAY_LEAN_PACK;
    m_nBarSteerAngle = pVehicle->GetRideAnimData()->m_fBarSteerAngle * REPLAY_LEAN_PACK;
}

void CPacketBmxUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    CPacketVehicleUpdate::Extract(pVehicle, Interpolation);
    pVehicle->GetRideAnimData()->m_fBarSteerAngle = m_nBarSteerAngle * REPLAY_LEAN_UNPACK;
    pVehicle->GetRideAnimData()->m_fLeanAngle = m_nLeanAngle * REPLAY_LEAN_UNPACK;
    ((CBike *)pVehicle)->m_bLeanMatrix = false;
    ((CBike *)pVehicle)->CalculateLeanMatrix();
}

void CPacketBikeUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_BIKE;
    CPacketVehicleUpdate::Fill(pVehicle, Index);
    m_nLeanAngle = pVehicle->GetRideAnimData()->m_fLeanAngle * REPLAY_LEAN_PACK;
    m_nBarSteerAngle = pVehicle->GetRideAnimData()->m_fBarSteerAngle * REPLAY_LEAN_PACK;
}

void CPacketBikeUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    CPacketVehicleUpdate::Extract(pVehicle, Interpolation);
    pVehicle->GetRideAnimData()->m_fBarSteerAngle = m_nBarSteerAngle * REPLAY_LEAN_UNPACK;
    pVehicle->GetRideAnimData()->m_fLeanAngle = m_nLeanAngle * REPLAY_LEAN_UNPACK;
    ((CBike *)pVehicle)->m_bLeanMatrix = false;
    ((CBike *)pVehicle)->CalculateLeanMatrix();
}

void CPacketPlaneUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_PLANE;
    CPacketVehicleUpdate::Fill(pVehicle, Index);
    m_fPropellerAngle = ((CPlane *)pVehicle)->m_fPropellerAngle;
    m_fEngineSpeed = ((CPlane *)pVehicle)->m_fEngineSpeed;
}

void CPacketPlaneUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    CPacketVehicleUpdate::Extract(pVehicle, Interpolation);
    ((CPlane *)pVehicle)->m_fPropellerAngle = m_fPropellerAngle;
    ((CPlane *)pVehicle)->m_fEngineSpeed = m_fEngineSpeed;
}

void CPacketHeliUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_HELI;
    CPacketVehicleUpdate::Fill(pVehicle, Index);
    m_fWheelAngularVelocity = ((CHeli *)pVehicle)->m_aWheelAngularVelocity[1];
}

void CPacketHeliUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    CPacketVehicleUpdate::Extract(pVehicle, Interpolation);
    ((CHeli *)pVehicle)->m_aWheelAngularVelocity[1] = m_fWheelAngularVelocity;
}

void CReplay::Display()
{
    // real name unknown: named from its use (was unk_a43240). A function's static: its own section after the file's
    // .bss (a43240), where the original has it, as no global of the file can come after CReplay::PlayerInfo there
    static uint32 nReplayDisplayFrameCounter;

    if (Mode == REPLAY_MODE_RECORD)
        return;

    nReplayDisplayFrameCounter = (nReplayDisplayFrameCounter + 1) & 0xffff;
    if (nReplayDisplayFrameCounter & REPLAY_TEXT_FLASH_BIT)
    {
        CFont::SetScale(REPLAY_TEXT_SCALE * HUD_MULT_X,
                        REPLAY_TEXT_SCALE * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
        CFont::SetOrientation(FO_LEFT);
        CFont::SetBackground(false, false);
        CFont::SetCentreSize(RsGlobal.screenWidth - REPLAY_TEXT_MARGIN);
        CFont::SetProportional(true);
        CFont::SetColor(CRGBA(255, 255, 200, 200));
        CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
        if (Mode == REPLAY_MODE_PLAYBACK)
            CFont::PrintString(RsGlobal.screenWidth / REPLAY_TEXT_X_DIVISOR,
                               RsGlobal.screenHeight / REPLAY_TEXT_Y_DIVISOR, TheText.Get("REPLAY"));
    }
}

void CReplay::SaveReplayToHD()
{
#ifdef PLATFORM_PSP
    return;
#endif
    // (fix) nothing written when the user's folder isn't there: PC wrote replay.rep into the current folder, the game's
    // (CFileMgr::SetDirMyDocuments)
    if (!CFileMgr::SetDirMyDocuments())
    {
        CFileMgr::SetDir("");
        return;
    }
    s_native fid = CFileMgr::OpenFileForWriting("replay.rep");
    // A fix of PC's own (#4427): PC tested `fid >= 0`, but a file that can't be opened is 0 (fopen's NULL), so a
    // replay.rep that couldn't be written (a read-only file or user folder, a folder of that name) went on to write
    // through no file and crashed the game. As CFileMgr's other callers test it
    if (fid > 0)
    {
        // the original's literal is 9 to 12 bytes: its .rdata has 4 zeros after "GtaSA29" that nothing points at and no
        // other item of replay.obj accounts for (859c5c, before "replay.rep"), and both users push the one address
        // (LINK 7.0 packs the strings, #3736). Which of the four lengths isn't known: the bytes are the same
        CFileMgr::Write(fid, "GtaSA29\0", REPLAY_FILE_HEADER_SIZE);

        int32 i;
        for (i = 0; i < REPLAY_NUM_BUFFERS; i++)
        {
            if (aBufferStates[i] == REPLAY_BUFFER_RECORDING)
                break;
        }
        int32 Current = (i + 1) % REPLAY_NUM_BUFFERS;
        while (aBufferStates[Current] != REPLAY_BUFFER_RECORDING && aBufferStates[Current] != REPLAY_BUFFER_FULL)
            Current = (Current + 1) % REPLAY_NUM_BUFFERS;

        CFileMgr::Write(fid, (char *)Buffers[Current], REPLAY_BUFFER_SIZE);
        while (aBufferStates[Current] != REPLAY_BUFFER_RECORDING)
        {
            Current = (Current + 1) % REPLAY_NUM_BUFFERS;
            CFileMgr::Write(fid, (char *)Buffers[Current], REPLAY_BUFFER_SIZE);
        }
        CFileMgr::CloseFile(fid);
    }
    CFileMgr::SetDir("");
}

bool8 replayNotInProgress()
{
    return CReplay::Mode != REPLAY_MODE_PLAYBACK;
}

int32 GetPedPoolConversion(int32 Index) // real name unknown: named from what it does (was sub_45C450)
{
    return CReplay::m_PedPoolConversion[Index];
}

int32 GetVehiclePoolConversion(int32 Index) // real name unknown: named from what it does (was sub_45C460)
{
    return CReplay::m_VehiclePoolConversion[Index];
}

bool IsPedPoolConversionValid(int32 Index) // real name unknown: named from what it does (was sub_45C470)
{
    return CReplay::m_PedPoolConversion[Index] >= 0;
}

bool IsVehiclePoolConversionValid(int32 Index) // real name unknown: named from what it does (was sub_45C490)
{
    return CReplay::m_VehiclePoolConversion[Index] >= 0;
}

// reads the ped update packet that StorePedUpdatePacket writes
void CReplay::ProcessPedUpdate(CPed *pPed, float Interpolation, CAddressInReplayBuffer *pAddress)
{
    CPacketPedUpdate *pPacket = (CPacketPedUpdate *)&pAddress->field_4[pAddress->field_0];
    if (pPed)
    {
        pPed->m_fCurrentHeading = pPacket->m_nHeading * REPLAY_ANGLE_UNPACK;
        pPed->m_fDesiredHeading = pPacket->m_nHeading * REPLAY_ANGLE_UNPACK;
        CMatrix NewMatrix;
        pPacket->m_Matrix.DecompressIntoFullMatrix(NewMatrix);
        CMatrix OldMatrix(pPed->GetMatrix());
        OldMatrix.ScaleAll(1.0f - Interpolation);
        NewMatrix.ScaleAll(Interpolation);
        OldMatrix += NewMatrix;
        *pPed->m_pMat = OldMatrix;
        if (pPacket->m_nVehicleIndex)
        {
            TIDYREF(pPed->m_pMyVehicle, (CEntity **)&pPed->m_pMyVehicle);
            pPed->m_pMyVehicle = CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pPacket->m_nVehicleIndex - 1]);
            if (pPed->m_pMyVehicle)
            {
                REGREF(pPed->m_pMyVehicle, (CEntity **)&pPed->m_pMyVehicle);
                if (pPacket->m_nVehicleIndex)
                    pPed->m_nPedFlags.bInVehicle = true;
                else
                    pPed->m_nPedFlags.bInVehicle = false;
            }
        }
        else
        {
            pPed->m_nPedFlags.bInVehicle = false;
            TIDYREF(pPed->m_pMyVehicle, (CEntity **)&pPed->m_pMyVehicle);
            pPed->m_pMyVehicle = NULL;
        }
        if (pPacket->m_nMotionAnimGroup != pPed->m_motionAnimGroup)
        {
            pPed->m_motionAnimGroup = (AssocGroupId)pPacket->m_nMotionAnimGroup;
            if (pPed == FindPlayerPed())
                ((CPlayerPed *)pPed)->ReApplyMoveAnims();
        }
        pPed->m_nFlags.bIsVisible = pPacket->m_nFlags;
        pPed->m_nFlags.bTunnel = pPacket->m_nFlags >> 1;
        pPed->m_nFlags.bTunnelTransition = pPacket->m_nFlags >> 2;
        pPed->m_lightingFromCollision = pPacket->m_nLighting * REPLAY_LIGHTING_UNPACK;
        RestorePedAnimations(pPed, &pPacket->m_AnimState);
        pPed->RemoveWeaponModel(-1);
        Int16 WeaponModel = pPacket->m_nWeaponModel;
        if (WeaponModel != -1)
        {
            if (CStreaming::HasModelLoaded(WeaponModel))
                pPed->AddWeaponModel(WeaponModel);
            else
                CStreaming::RequestModel(WeaponModel, 0);
        }
        pPed->SetAreaCode(CGame::currArea);
        CWorld::Remove(pPed);
        CWorld::Add(pPed);
    }
    pAddress->field_0 += REPLAY_PACKET_PED_UPDATE_SIZE;
}

// Equivalent: the only difference is base and index swapped in the first index's lea ([edx + eax + 1] where the
// original has [eax + edx + 1], 45cd7b), in a function that's moved in the cracked exe: rewritten bytes. It also has
// to be compiled for cl to emit the vehicle pool's GetJustIndex (45c900).
void CPacketTrainUpdate::Fill(CVehicle *pVehicle, uint8 Index)
{
    field_0 = REPLAY_PACKET_TRAIN;
    CPacketVehicleUpdate::Fill(pVehicle, Index);
    CTrain *pTrain = (CTrain *)pVehicle;
    m_fLinearSpeed = pTrain->LinearSpeed;
    m_fPositionOnTrack = pTrain->PositionOnTrack;
    m_fOffsetFromLeader = pTrain->OffsetFromLeader;
    m_nTrainType = pTrain->TrainType;
    m_nLinkedToForward = 0;
    m_nLinkedToBackward = 0;
    if (pTrain->pLinkedToForward)
        m_nLinkedToForward = CPools::GetVehiclePool().GetJustIndex(pTrain->pLinkedToForward) + 1;
    if (pTrain->pLinkedToBackward)
        m_nLinkedToBackward = CPools::GetVehiclePool().GetJustIndex(pTrain->pLinkedToBackward) + 1;
}

void CPacketTrainUpdate::Extract(CVehicle *pVehicle, float Interpolation)
{
    CPacketVehicleUpdate::Extract(pVehicle, Interpolation);
    CTrain *pTrain = (CTrain *)pVehicle;
    pTrain->LinearSpeed = m_fLinearSpeed;
    pTrain->PositionOnTrack = m_fPositionOnTrack;
    pTrain->OffsetFromLeader = m_fOffsetFromLeader;
    pTrain->TrainType = m_nTrainType;
    if (m_nLinkedToForward)
    {
        TIDYREF(pTrain->pLinkedToForward, (CEntity **)&pTrain->pLinkedToForward);
        pTrain->pLinkedToForward =
            (CTrain *)CPools::GetVehiclePool().GetSlot(CReplay::m_VehiclePoolConversion[m_nLinkedToForward - 1]);
        if (pTrain->pLinkedToForward)
            REGREF(pTrain->pLinkedToForward, (CEntity **)&pTrain->pLinkedToForward);
    }
    if (m_nLinkedToBackward)
    {
        TIDYREF(pTrain->pLinkedToBackward, (CEntity **)&pTrain->pLinkedToBackward);
        pTrain->pLinkedToBackward =
            (CTrain *)CPools::GetVehiclePool().GetSlot(CReplay::m_VehiclePoolConversion[m_nLinkedToBackward - 1]);
        if (pTrain->pLinkedToBackward)
            REGREF(pTrain->pLinkedToBackward, (CEntity **)&pTrain->pLinkedToBackward);
    }
}

// Equivalent: moved in the cracked exe, and differs only in rewritten bytes (base and index swapped in GetSlot's flag
// read at 45ced0, a 5-byte push 0 at 45cefd, a near jmp at 45cf8f). With the flag set after SetStatus, the ped flags'
// or takes ecx as the original's does. Kept above CreatePlayerPed, which only matches with this compiled above it.
// Not dual (solo32, 2026-11-14): Steam's 461500 tests the pool index's sign (`test eax, eax; js`) before GetSlot's
// flag read, a test 1.0 has nowhere, so Steam's pool getter isn't 1.0's (docs/symptoms/2026-11-14-0645).
CPed *CReplay::DealWithNewPedPacket(CPacketNewPed *pPacket, bool bPlayer, CPacketPlayerClothes *pClothes)
{
    CPed *pPed = CPools::GetPedPool().GetSlot(m_PedPoolConversion[pPacket->field_1]);
    if (pPed == NULL)
    {
        if (pPacket->field_4 == PEDTYPE_PLAYER1 && bPlayer)
        {
            CStreaming::RequestModel(pPacket->field_2, 0);
            CStreaming::LoadAllRequestedModels(false);
        }
        if (CStreaming::ms_aInfoForModel[pPacket->field_2].GetStatus() == STRINFO_LOADED)
        {
            if (pPacket->field_4 == PEDTYPE_PLAYER1)
            {
                int32 PedIndex = m_PedPoolConversion[pPacket->field_1];
                pPed = new (PedIndex << POOL_INDEX_SHIFT) CPlayerPed(0, true);
                RestorePlayerClothes(pPed->GetPlayerData()->m_pClothes, pClothes);
                CClothes::RebuildPlayer((CPlayerPed *)pPed, true);
                // Fix from SilentPatch (MIT, by Silent): a replay of CJ with another body type crashed. The replay's
                // CJ moves with the motion group it recorded (fat, muscular or normal), but RebuildPlayer streams in
                // only the one that today's fat and muscle stats ask for, so the recorded group's animations may not
                // be loaded. Both body types' animation blocks are loaded here; rebuilding the player after the replay
                // (FinishPlayback) lets the one he doesn't use go again
                CStreaming::RequestAnimations(CAnimManager::GetAnimationBlockIndex("fat"),
                                              STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
                CStreaming::RequestAnimations(CAnimManager::GetAnimationBlockIndex("muscular"),
                                              STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
                CStreaming::LoadAllRequestedModels(true);
            }
            else
            {
                if (bPlayer)
                    return NULL;
                int32 PedRef = m_PedPoolConversion[pPacket->field_1] << POOL_INDEX_SHIFT;
                pPed = new (PedRef) CCivilianPed((ePedType)pPacket->field_4, pPacket->field_2);
            }
            pPed->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
            pPed->m_nPedFlags.bUnknown117 = true;
            pPed->m_pMat->SetUnity();
            pPed->SetCharCreatedBy(REPLAY_CHAR);
            CWorld::Remove(pPed);
            CWorld::Add(pPed);
            return pPed;
        }
        CStreaming::RequestModel(pPacket->field_2, 0);
    }
    return NULL;
}

// (lines, 2026-11-14) No line table to read: Android's replay.cpp has no code in libGTASA.so (DWARF only).
// Sets the camera for TriggerPlayback's camera modes: 1 looks down on the point at PlaybackCamTargetX, 2 looks at it from
// TriggerPlayback's coordinates. Not moved in the cracked exe, so it's the source.
// Matched (a45, 2026-11-16) with Forward, Up and Right declared at the function's top. Mode 2's
// copy into the RwMatrix needs Right.z's load ahead of m_cameraMatrix.tx's (45d1d8), and both are the first loads of
// the block's second scheduler region. A function-scope local's loads depend on every later store through a pointer
// (pMatrix), a block-scope one's don't (even with its address stored in a static pointer), so Right.z's load gets the
// twelve pMatrix stores as successors (38 + 14 against tx's 37 + 13) and goes first. Right alone at the top matches
// too. The draft's earlier notes (regions, block ends, brackets, copy orders) are in this file's history.
// (fm-2895, 2026-11-18) The rule is the pointer's scope, not the function's: Right needs to be declared in the scope
// that declares pMatrix (or an outer one). The whole body inside one extra block, Right with pFrame and pMatrix,
// matches; Right in a block round the switch only, in the switch body (case 2 without braces) or in case 2's block
// beside a block-local copy of pMatrix (propagated away) is the same 5 bytes off. ProcessLookAroundCam's CamPos fits
// it: declared in pMatrix's block, its loads wait for the stores. pMatrix is used after the switch, so with this
// switch Right can't go into case 2's block. (fmb, 2026-11-20) Was FAKEMATCH #2895, now a note: this is PC-only code
// with no row or DWARF anywhere, the declaration at the top is plain C, and every other placement measured differs,
// so it's taken as PC's own source.
void SetUpReplayCamera() // real name unknown: named from what it does (PC only) (was sub_45d060)
{
    CVector Forward, Up, Right; // in pMatrix's scope, for Right.z's load order (see above)
    RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
    switch (PlaybackCamMode)
    {
    case REPLAY_CAM_MODE_TOP_DOWN:
        TheCamera.m_cameraMatrix.tx = PlaybackCamTargetX;
        TheCamera.m_cameraMatrix.ty = PlaybackCamTargetY;
        TheCamera.m_cameraMatrix.tz = PlaybackCamTargetZ + REPLAY_TOP_DOWN_CAM_HEIGHT;
        TheCamera.m_cameraMatrix.xy = 0.0f;
        TheCamera.m_cameraMatrix.yy = 0.0f;
        TheCamera.m_cameraMatrix.zy = -1.0f;
        TheCamera.m_cameraMatrix.xz = 0.0f;
        TheCamera.m_cameraMatrix.yz = 1.0f;
        TheCamera.m_cameraMatrix.zz = 0.0f;
        TheCamera.m_cameraMatrix.xx = 1.0f;
        TheCamera.m_cameraMatrix.yx = 0.0f;
        TheCamera.m_cameraMatrix.zx = 0.0f;
        pMatrix->pos.x = TheCamera.m_cameraMatrix.tx;
        pMatrix->pos.y = TheCamera.m_cameraMatrix.ty;
        pMatrix->pos.z = TheCamera.m_cameraMatrix.tz;
        pMatrix->at.x = TheCamera.m_cameraMatrix.xy;
        pMatrix->at.y = TheCamera.m_cameraMatrix.yy;
        pMatrix->at.z = TheCamera.m_cameraMatrix.zy;
        pMatrix->up.x = TheCamera.m_cameraMatrix.xz;
        pMatrix->up.y = TheCamera.m_cameraMatrix.yz;
        pMatrix->up.z = TheCamera.m_cameraMatrix.zz;
        pMatrix->right.x = TheCamera.m_cameraMatrix.xx;
        pMatrix->right.y = TheCamera.m_cameraMatrix.yx;
        pMatrix->right.z = TheCamera.m_cameraMatrix.zx;
        break;
    case REPLAY_CAM_MODE_FIXED:
    {
        TheCamera.m_cameraMatrix.tx = PlaybackCamX;
        TheCamera.m_cameraMatrix.ty = PlaybackCamY;
        TheCamera.m_cameraMatrix.tz = PlaybackCamZ;
        Forward = CVector(PlaybackCamTargetX - PlaybackCamX, PlaybackCamTargetY - PlaybackCamY, PlaybackCamTargetZ - PlaybackCamZ);
        Forward.Normalise();
        Up = CVector(0.0f, 0.0f, 1.0f);
        Right = CrossProduct(Up, Forward);
        Right.Normalise();
        Up = CrossProduct(Forward, Right);
        Up.Normalise();
        TheCamera.m_cameraMatrix.GetForward() = Forward;
        TheCamera.m_cameraMatrix.GetUp() = Up;
        TheCamera.m_cameraMatrix.GetRight() = Right;
        pMatrix->pos.x = TheCamera.m_cameraMatrix.tx;
        pMatrix->pos.y = TheCamera.m_cameraMatrix.ty;
        pMatrix->pos.z = TheCamera.m_cameraMatrix.tz;
        pMatrix->at.x = TheCamera.m_cameraMatrix.xy;
        pMatrix->at.y = TheCamera.m_cameraMatrix.yy;
        pMatrix->at.z = TheCamera.m_cameraMatrix.zy;
        pMatrix->up.x = TheCamera.m_cameraMatrix.xz;
        pMatrix->up.y = TheCamera.m_cameraMatrix.yz;
        pMatrix->up.z = TheCamera.m_cameraMatrix.zz;
        pMatrix->right.x = TheCamera.m_cameraMatrix.xx;
        pMatrix->right.y = TheCamera.m_cameraMatrix.yx;
        pMatrix->right.z = TheCamera.m_cameraMatrix.zx;
        break;
    }
    }
    TheCamera.m_vecGameCamPos = TheCamera.GetPosition();
    TheCamera.CalculateDerivedValues(false, true);
    RwMatrixUpdate(pMatrix);
    RwFrameUpdateObjects(pFrame);
    RwFrameOrthoNormalize(pFrame);
}

void CReplay::EmptyPedsAndVehiclePools_NoDestructors()
{
    CPedPool &PedPool = CPools::GetPedPool();
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();

    int32 i = VehiclePool.GetSize();
    while (i--)
    {
        CVehicle *pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle)
            CWorld::Remove(pVehicle);
    }

    i = PedPool.GetSize();
    while (i--)
    {
        CPed *pPed = PedPool.GetSlot(i);
        if (pPed)
        {
            CWorld::Remove(pPed);
            if (pPed->m_pRealTimeShadow)
                g_realTimeShadowMan.ReturnRealTimeShadow(pPed->m_pRealTimeShadow);
        }
    }
}

void CReplay::MarkEverythingAsNew()
{
    CPedPool &PedPool = CPools::GetPedPool();
    int32 i = PedPool.GetSize();
    while (i--)
    {
        CPed *pPed = PedPool.GetSlot(i);
        if (pPed)
            pPed->m_nPedFlags.bHasAlreadyBeenRecorded = false;
    }

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    i = VehiclePool.GetSize();
    while (i--)
    {
        CVehicle *pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle)
            pVehicle->m_nVehicleFlags.bHasAlreadyBeenRecorded = false;
    }
}

// Equivalent: the only difference is the padding before the loop, three nops where cl has lea ecx, [ecx] (45d4bd). The
// function is moved in the cracked exe, so those are rewritten bytes (docs/decompiling.md, moved functions).
// Not dual (solo32, 2026-11-14): in Steam's 461a70 the inlined FindSizeOfPacket has 0x5c where 1.0 has 0x58, and its
// blocks in another order, so Steam's FindSizeOfPacket isn't 1.0's (docs/symptoms/2026-11-14-0645).
void CReplay::StreamAllNecessaryCarsAndPeds()
{
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i])
        {
            uint8 *pBuffer = Buffers[i];
            uint32 Offset = 0;
            while (pBuffer[Offset] != REPLAY_PACKET_END)
            {
                switch (pBuffer[Offset])
                {
                case REPLAY_PACKET_VEHICLE:
                    CStreaming::RequestModel(((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1a, 0);
                    break;
                case REPLAY_PACKET_BIKE:
                    CStreaming::RequestModel(((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1a, 0);
                    break;
                case REPLAY_PACKET_NEW_PED:
                    CStreaming::RequestModel(((CPacketNewPed *)&pBuffer[Offset])->field_2, 0);
                    break;
                // (fix, #4427) PC requested only the three packets above, so a replay loaded from replay.rep showed its
                // BMXs, helis, planes and trains only once playback had asked for their models and they had streamed
                // in, a second or two late (PlayBackThisFrameInterpolation skips a packet whose model isn't loaded)
                case REPLAY_PACKET_BMX:
                case REPLAY_PACKET_HELI:
                case REPLAY_PACKET_PLANE:
                case REPLAY_PACKET_TRAIN:
                    CStreaming::RequestModel(((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1a, 0);
                    break;
                }
                Offset += FindSizeOfPacket(pBuffer[Offset]);
            }
        }
    }
    CStreaming::LoadAllRequestedModels(false);
}

// The packet reads come out with base and index the other way round unless Offset is declared first, and the two
// stores of Address are scheduled after the second GetSlot unless DealWithNewPedPacket is compiled above.
CPed *CReplay::CreatePlayerPed()
{
    CPed *pPlayerPed = NULL;
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        int32 Slot = (PlaybackAddress.field_8 + i) % REPLAY_NUM_BUFFERS;
        if (aBufferStates[Slot])
        {
            uint32 Offset = 0;
            uint8 *pBuffer = Buffers[Slot];
            while (pBuffer[Offset] != REPLAY_PACKET_END)
            {
                switch (pBuffer[Offset])
                {
                case REPLAY_PACKET_NEW_PED:
                    if (pPlayerPed == NULL)
                        pPlayerPed = DealWithNewPedPacket(
                            (CPacketNewPed *)&pBuffer[Offset], true,
                            (CPacketPlayerClothes *)&pBuffer[Offset + REPLAY_PACKET_NEW_PED_SIZE]);
                    break;
                case REPLAY_PACKET_PED_UPDATE:
                    if (pPlayerPed)
                    {
                        int32 PedIndex = m_PedPoolConversion[((CPacketPedUpdate *)&pBuffer[Offset])->m_nIndex];
                        if (CPools::GetPedPool().GetSlot(PedIndex) == pPlayerPed)
                        {
                            CAddressInReplayBuffer Address;
                            Address.field_4 = pBuffer;
                            Address.field_0 = Offset;
                            ProcessPedUpdate(CPools::GetPedPool().GetSlot(PedIndex), 1.0f, &Address);
                            return pPlayerPed;
                        }
                    }
                    break;
                }
                Offset += FindSizeOfPacket(pBuffer[Offset]);
            }
        }
    }
    return NULL;
}

int32 CReplay::NumberFramesAvailableToPlay()
{
    int32 NumFrames = 0;
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i])
        {
            uint32 Offset = 0;
            while (Buffers[i][Offset] != REPLAY_PACKET_END)
            {
                if (Buffers[i][Offset] == REPLAY_PACKET_END_OF_FRAME)
                    NumFrames++;
                Offset += FindSizeOfPacket(Buffers[i][Offset]);
            }
        }
    }
    return NumFrames;
}

// Equivalent: copied component by component, the vector is read at [edx + ecx + 4c] for each word as in the
// original (a CVector copy takes its address with a lea first). What's left is base and index swapped in the type
// read and 2-byte padding, rewritten bytes in a function that's moved in the cracked exe.
// Not dual (solo32, 2026-11-14): Steam's 461eb0 inlines a FindSizeOfPacket that isn't 1.0's, as at
// StreamAllNecessaryCarsAndPeds.
void CReplay::FindFirstFocusCoordinate(CVector *pCoors)
{
    *pCoors = CVector(0.0f, 0.0f, 0.0f);
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i])
        {
            uint8 *pBuffer = Buffers[i];
            uint32 Offset = 0;
            while (pBuffer[Offset] != REPLAY_PACKET_END)
            {
                if (pBuffer[Offset] == REPLAY_PACKET_CAMERA)
                {
                    pCoors->x = ((CPacketCamera *)&pBuffer[Offset])->m_vecPlayerCoors.x;
                    pCoors->y = ((CPacketCamera *)&pBuffer[Offset])->m_vecPlayerCoors.y;
                    pCoors->z = ((CPacketCamera *)&pBuffer[Offset])->m_vecPlayerCoors.z;
                    return;
                }
                Offset += FindSizeOfPacket(pBuffer[Offset]);
            }
        }
    }
}

// (fm-2748b, 2026-11-18) Still both FAKEMATCHes. The logging compiler's commute lines show what the dead read does: it
// gives CamPos.y and .z the locals pool's freed numbers $24 and $26, under the target's $556 and $558, so the target's
// members rank first; without it they're $559 and $561 (CamPos.x is $491 against the target's $489 either way, which
// is the original's order already). So the original referred to CamPos.y and .z, but not x, ahead of the `+=`, or
// split them earlier. Not it, without the dead read (masked count, 6 without it): CamPos copied member by member in
// either order (85, 91), `CVector CamPos(Offset.x, Offset.y, Offset.z)` (74), the sums member by member from Offset
// (55), the target built first and Offset added (96), `CamPos.c += unk_...` in x,y,z (8), y,z,x (11) or z,y,x (10)
// order, `+= CVector(...) * 1.0f` (6). The declarations: Dir declared with the other three at the top and `CamPos +=
// Dir * 0.25f` (66, the frame), Dir at the top with `Dir *= 0.25f` (37), Up at its first use (59), Dir initialised
// in its declaration (115).
// Matched (asm13, 2026-11-16) with asm11's second reading, `Dir *= 0.25f; CamPos += Dir;`, and Forward, Up and Right
// declared at the top of the block (FAKEMATCH #2748, with asm8's dead CamPos read). Dir's 9 references put its slot
// ahead of Forward's and Right's, and the first block's FindPlayerCoors temporary ($T88036 in that log) then fell into
// Right's slot, the newest it could share; Forward and Right are address-taken, so declared at the top they're live
// from the start of that block, turn the temporary down, and it joins Offset's and Dir's slot as in the original.
// (asm11, 2026-11-16) The last slot, worked through with frame-model.py: the frame is sorted (132 bytes), and the
// original's -104 slot (Offset, Dir, $T88055 and the product's z) has 17 references in the listing, so its key stays
// under MouseY's (6/4) only if the product has at most 2 in the log: it can't move ahead of Dir's `- CamPos`
// temporary ($T88059, 6) in the list, so in the original the busiest slot ($T88059's, made after Offset's) must have
// turned the product down, i.e. something there was live across it. Every member of that slot is a front-end
// temporary dead at that point in ours. The other reading, z stored into Dir itself (`Dir *= 0.25f; CamPos += Dir;`,
// Dir 9 references), gives the original's frame only with Forward 1 and Right 2 references more (a search of
// whatif over Up, Forward, Right and Offset: no other change does), which nothing in their statements gives.
// (asm8, 2026-11-16) 8 masked instructions to 2, 2 bytes: a dead flag block after `CVector CamPos = Offset;` that reads
// CamPos.y and then CamPos.z (z then y gives the same) numbers those two members ahead of the target's `$T` members, so
// `CamPos += CVector(...)`'s y and z sums load the target first as the original does (y or z alone: 5). It's a probe
// (no evidence backs it), kept so the next try starts from 2. Left: `Dir * 0.25f`'s z, stored to and read back from
// [esp+10h] ($T88060, the product's temporary, packed with Dir's `CVector(...) - CamPos` temporary $T88059 in the
// frame's busiest slot) where the original uses Dir's own z ([esp+2Ch]). frame-model.py `original` puts every other
// local in the original's slot. `Dir *= 0.25f; CamPos += Dir;` stores z into Dir but swaps Forward and Right (18
// masked; whatif: Dir 2 references fewer would give the original's frame); `Dir = Dir * 0.25f`, `0.25f * Dir`, a
// `CVector Step` local: 2; `CamPos = CamPos + ...`: 9; Dir built by `-=` (52), its constructor or an initialiser
// (115) or member by member (116).
// (pull, 2026-11-15) The 15.0 arm's place SOLVED: the clamp is two statements, `LookAroundCamDist = CMaths::Min(LookAroundCamDist,
// 15.0f); LookAroundCamDist = CMaths::Max(LookAroundCamDist, 3.0f);`, and the stretch from the Magnitude store to the GetPosition()
// ternary's arms is now the original's byte for byte (219 -> 209 differing lines, the rest being the CamPos/Dir items
// below). Why: Max's test reads the global, which Min's 15.0 path has just stored, so the optimiser threads that path
// past the test (`retarget known`) and Min's 15.0 store is dead under Max's. The 15.0 arm then ends in its own `jmp`
// to the join, with Max's test between it and the join, so the late layout pass (10761e35) pulls the test and the
// join up behind Min's other arm's `jmp`, and the 15.0 arm goes down behind the ternary's `jmp`
// (docs/symptoms/2026-11-15-0711-the-late-layout-pass-pulls-*). Every one-if form keeps the 15.0 arm right before
// the join. The notes below are from before this change; the clamp forms they list are superseded.
// (shape, 2026-11-15) The 15.0 arm in block terms (dump.py's `regs` dump with the logging compiler): ours is
// [the `< 15.0` test jp L85749][the `> 3.0` test je L85751][`fstp st(0); fld 3.0` jmp L85751][L85749: `fld 15.0`]
// [L85751: the join, `LookAroundCamDist = f` with the next statement's GetPosition() ternary], which is reverse postorder
// (#2564: the jcc's target arm is walked first, so it lands right before the join and falls into it). The layout
// pass then pulls only the ternary's own block. The original's order is what `pull L85751 after` the 3.0 arm's jmp
// gives (the join up to the ternary's `jmp` moves up, the 15.0 arm goes down behind that jmp and jumps back), and
// the pass pulls a block only when nothing falls into it, so in the original the 15.0 arm didn't fall into the
// join at that point (457410's ammo arm is the same pull, blocked there by a register edge block). No missing loop,
// helper or inline: the function is PC-only, so no rows, columns or DWARF. Not it (592 bytes as now unless said):
// a static helper with returns or with a local (not inlined: 942), `float f = LookAroundCamDist` then the tests on f
// (929), `f = 15.0f` by an `if` ahead of `if (!(f > 3.0f))` (958), a ternary-like if/else then a second if on the
// global (606) or on f (928), a `bFar` flag tested in a second if (threaded back to this draft's code exactly).
// Next: what keeps a target arm from falling into its join at `order regs` (succ.py found 6 of 4463 jccs with the
// fall-through first), or the pull/move conditions in 10761e35.
// (solo63, 2026-11-14) PC-only (no definition in libGTASA), so line-diff and the DWARF have nothing on it. The 15.0
// arm: the block log (`order il` against `final`) shows ours keeps it between the then arm's `jmp` and the join, where
// the original's layout pulled the join up after the then arm and left the 15.0 arm after the next statement's
// GetPosition() `jmp`, which needs the join not fallen into at that point. Not it (count against 10): the clamp as
// `CMaths::Max(CMaths::Min(x, 15.0f), 3.0f)` into the global (16, immediates stored), MAX(MIN(...)) into the global
// or into f (both store immediates or keep the arm in line), two ifs `f = x < 15 ? x : 15; if (!(f > 3)) f = 3;`
// (13: the 15 path is threaded past the second test, but the global's store and reloads go), the arms the other way
// round (`if (!(x < 15.0f)) f = 15.0f; else {...}`), f starting at 15.0f with no else (12). The CamPos sum: the commute
// log ranks CamPos+4 $559 over $T+4 $555 (z $561/$557), which puts CamPos's member in the register; `CVector CamPos =
// Offset + CVector(...)` (93) and a named target CVector used for all four `CVector(PlaybackCamTargetX, ...)` (130, the frame
// back to 0x90) are far worse.
// (t34, 2026-11-13) 592 bytes off now, and 17 instructions of a sequence diff where there were 193 (6 of the 17 are
// only unlinked relocations). CamPos starts as a copy of Offset and the target is added after (`CVector CamPos =
// Offset; CamPos += CVector(...)`): the original copies Offset's three stores into CamPos's slot and adds the
// target's x straight from the global, and that gives its 0x84 frame and every slot but one. The sine is multiplied
// by CosPitch before the distance: `(CMaths::Sin(h) * CosPitch) * dist`. Left: (1) the 15.0 arm's place (ch12's
// note below); (2) in `CamPos += target` the y and z sums take CamPos's member as the fld operand where the original
// takes the target's: a symbol-number tie in the commute log (CamPos+4 $559 against $T+4 $555, z $561/$557, while x's
// $486/$484 already go the original's way); CamPos(Offset), CamPos declared at the top or assigned, and pEntity's
// NULL moved changed nothing; (3) `Dir * 0.25f`'s z: the original stores it into Dir.z ([esp+2c]) and reads it back,
// where ours uses the temporaries' slot. `Dir *= 0.25f; CamPos += Dir;` stores it there, but Dir's two more
// references then pack Dir's slot before Right's, so the first block's FindPlayerCoors temporary moves to Right's slot
// and Forward and Right swap (33 instructions). `frame-model.py whatif` gives the original's whole frame with Dir at
// 2 references fewer (or 1 fewer and Right 1 more); Offset reused for the direction, `Dir = Dir * 0.25f`,
// `0.25f * Dir` and `CamPos = CamPos + Dir * 0.25f` don't. The function has no arguments, so T3's dead argument slots
// don't come into it.
// Draft, 759 bytes off: the frame is 12 bytes bigger than the original's (0x90 against 0x84) and its slots are laid
// out differently (the original has the two mouse amounts at 0x28 and 0x18, the CColPoint at the top, three vectors
// under it and a temporary at the bottom), and the camera offset's three products go through temporaries in another
// order (the original multiplies the sine by CosPitch, then by the distance, and builds the line's start point between
// them). Declaring the locals up front in either order didn't get there. Not moved in the cracked exe. Left outside
// NONMATCHING so that cl emits CPad's three mouse inlines (45af70 to 45af90), which match.
// (u45, 2026-11-13) The fourth pass's U2 (two loads swapped at a region start) isn't what's left: besides ch12's 15.0
// arm (also as `!(x < 15.0f)` first, nested if/else, an else-if chain or a ternary into f: no better), `CamPos +=
// CVector(...)` adds y and z as `fxch; fadd [CamPos.y]` (the globals loaded first) where cl loads CamPos.y and adds
// st(2), then pops twice. 1 to 7 `int zzN = 0;` ahead of it and the components added one at a time don't move it.
// (ch12, 2026-11-13) The first clamp is a select kept on the x87 stack and stored once (`fld x`, then `fld x; fcomp
// 3.0`, `fstp st(0); fld 3.0`, and `fld 15.0` for the other arm): a float local set in each arm and assigned after
// gives those instructions, where every ternary on the global (and CMaths::Max, Min and Clamp) stores immediates in
// each arm. Its 15.0 arm is still laid out in line here and after the next block's jump in the original; the arms the
// other way round, an else-if chain and a ternary into the local didn't move it. The second clamp's lower test is
// `!(x > 3.0f)` (the original's `je`), not `x <= 3.0f`. Offset assigned from a CVector or member by member, and Cos
// written out at each use, changed nothing that's left.
// (asm2, 2026-11-15) `CVector CamPos = CVector(PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ) + Offset;` (the target first) is
// 91 masked instructions against 8.
void CReplay::ProcessLookAroundCam()
{
    if (bAllowLookAroundCam)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2748).
        // declared here for the frame, as address-taken locals are live from their block's start
        CVector Forward;
        CVector Up;
        CVector Right;
        float MouseX = CPad::GetPad(0)->GetAmountMouseMoved().x * REPLAY_LOOK_AROUND_MOUSE_SCALE;
        float MouseY = CPad::GetPad(0)->GetAmountMouseMoved().y * REPLAY_LOOK_AROUND_MOUSE_SCALE;
        // the frame's mouse movement turns the camera once, however many recorded frames the frame plays (#4956)
        if (bLookAroundCamFrameTaken)
        {
            MouseX = 0.0f;
            MouseY = 0.0f;
        }
        if (ABS(MouseX) > REPLAY_LOOK_AROUND_MOUSE_THRESHOLD || ABS(MouseY) > REPLAY_LOOK_AROUND_MOUSE_THRESHOLD)
        {
            if (LookAroundCamCounter == 0)
            {
                LookAroundCamDist = (FindPlayerCoors() - TheCamera.GetPosition()).Magnitude();
                LookAroundCamDist = CMaths::Min(LookAroundCamDist, REPLAY_LOOK_AROUND_MAX_DIST);
                LookAroundCamDist = CMaths::Max(LookAroundCamDist, REPLAY_LOOK_AROUND_MIN_DIST);
                LookAroundCamHeading = CMaths::ATan2(TheCamera.GetPosition().x - FindPlayerCoors().x,
                                           TheCamera.GetPosition().y - FindPlayerCoors().y);
            }
            LookAroundCamCounter = REPLAY_LOOK_AROUND_FRAMES;
            LookAroundCamTimeLeft = REPLAY_LOOK_AROUND_FRAMES * REPLAY_LOOK_AROUND_FRAME_TIME_STEP;
        }
        if (bLookAroundCamDisabled)
            LookAroundCamCounter = 0;
        else if (LookAroundCamCounter)
        {
            LookAroundCamHeading += MouseX;
            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC keeps the
            // look-around camera for 60 frames after the mouse stops, 2.4 s at 25 fps but 0.42 s at 140 and 0.2 s at
            // 300, where it snaps back between two movements of the mouse. Here the 60 are frames of PC's 25 fps,
            // counted in time steps (the game clock in a replay is the recording's, the time step the real frame's),
            // so it stays 2.4 s at every rate; at 25 fps nothing changes
            if (!bLookAroundCamFrameTaken)
                LookAroundCamTimeLeft -= CTimer::GetTimeStep();
            if (LookAroundCamTimeLeft <= 0.0f)
                LookAroundCamCounter = 0;
            if (CPad::GetPad(0)->GetLeftMouseButtonOn() && CPad::GetPad(0)->GetRightMouseButtonOn())
            {
                LookAroundCamDist += MouseY * REPLAY_LOOK_AROUND_ZOOM_SCALE;
                if (!(LookAroundCamDist < REPLAY_LOOK_AROUND_MAX_DIST))
                    LookAroundCamDist = REPLAY_LOOK_AROUND_MAX_DIST;
                else if (!(LookAroundCamDist > REPLAY_LOOK_AROUND_MIN_DIST))
                    LookAroundCamDist = REPLAY_LOOK_AROUND_MIN_DIST;
            }
            else
            {
                LookAroundCamPitch += MouseY;
                if (REPLAY_LOOK_AROUND_MIN_PITCH > LookAroundCamPitch)
                    LookAroundCamPitch = REPLAY_LOOK_AROUND_MIN_PITCH;
                else if (REPLAY_LOOK_AROUND_MAX_PITCH < LookAroundCamPitch)
                    LookAroundCamPitch = REPLAY_LOOK_AROUND_MAX_PITCH;
            }

            float CosPitch = CMaths::Cos(LookAroundCamPitch);
            RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
            RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
            CEntity *pEntity = NULL;
            CVector Offset((CMaths::Sin(LookAroundCamHeading) * CosPitch) * LookAroundCamDist, (CMaths::Cos(LookAroundCamHeading) * CosPitch) * LookAroundCamDist,
                           CMaths::Sin(LookAroundCamPitch) * LookAroundCamDist);
            CVector CamPos = Offset;
            // FAKEMATCH (#2748): asm8's dead read, which orders the target's sums below; not backed
            bool bDebug = false;
            if (bDebug)
            {
                MouseX = CamPos.y;
                MouseX = CamPos.z;
            }
            CamPos += CVector(PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ);
            CColPoint ColPoint;
            if (CWorld::ProcessLineOfSight(CVector(PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ), CamPos, ColPoint, pEntity, true,
                                           false, false, false, false, true, true, false))
            {
                CamPos = ColPoint.GetPosition();
                CVector Dir;
                Dir = CVector(PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ) - CamPos;
                Dir.Normalise();
                Dir *= REPLAY_WALL_STEP; // the product's z in Dir.z, with the declarations above (was FAKEMATCH #2748)
                CamPos += Dir;
            }
            Forward = CVector(PlaybackCamTargetX, PlaybackCamTargetY, PlaybackCamTargetZ) - CamPos;
            Forward.Normalise();
            Up = CVector(0.0f, 0.0f, 1.0f);
            Right = CrossProduct(Up, Forward);
            Right.Normalise();
            Up = CrossProduct(Forward, Right);
            Up.Normalise();
            TheCamera.m_cameraMatrix.GetForward() = Forward;
            TheCamera.m_cameraMatrix.GetUp() = Up;
            TheCamera.m_cameraMatrix.GetRight() = Right;
            TheCamera.m_cameraMatrix.GetTranslate() = CamPos;
            pMatrix->pos.x = TheCamera.m_cameraMatrix.tx;
            pMatrix->pos.y = TheCamera.m_cameraMatrix.ty;
            pMatrix->pos.z = TheCamera.m_cameraMatrix.tz;
            pMatrix->at.x = TheCamera.m_cameraMatrix.xy;
            pMatrix->at.y = TheCamera.m_cameraMatrix.yy;
            pMatrix->at.z = TheCamera.m_cameraMatrix.zy;
            pMatrix->up.x = TheCamera.m_cameraMatrix.xz;
            pMatrix->up.y = TheCamera.m_cameraMatrix.yz;
            pMatrix->up.z = TheCamera.m_cameraMatrix.zz;
            pMatrix->right.x = TheCamera.m_cameraMatrix.xx;
            pMatrix->right.y = TheCamera.m_cameraMatrix.yx;
            pMatrix->right.z = TheCamera.m_cameraMatrix.zx;
            TheCamera.CalculateDerivedValues(false, true);
            RwMatrixUpdate(pMatrix);
            RwFrameUpdateObjects(pFrame);
            RwFrameOrthoNormalize(pFrame);
        }
    }
    bLookAroundCamFrameTaken = true;
    RwCameraSetNearClipPlane(Scene.camera, REPLAY_NEAR_CLIP_PLANE);
    if (LookAroundCamCounter)
    {
        if (FindPlayerPed())
            FindPlayerPed()->m_nFlags.bIsVisible = true;
        if (FindPlayerVehicle())
            FindPlayerVehicle()->m_nFlags.bIsVisible = true;
    }
}

// Equivalent: the only difference is base and index swapped in the index read ([ecx + edx + 1], 45de08), in a function
// that's moved in the cracked exe, so rewritten bytes.
// Not dual (solo32, 2026-11-14): Steam's 462670 inlines a FindSizeOfPacket that isn't 1.0's, as at
// StreamAllNecessaryCarsAndPeds.
bool CReplay::IsThisPedUsedInRecording(int32 Index)
{
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i])
        {
            uint8 *pBuffer = Buffers[i];
            uint32 Offset = 0;
            while (pBuffer[Offset] != REPLAY_PACKET_END)
            {
                if (pBuffer[Offset] == REPLAY_PACKET_NEW_PED && ((CPacketNewPed *)&pBuffer[Offset])->field_1 == Index)
                    return true;
                Offset += FindSizeOfPacket(pBuffer[Offset]);
            }
        }
    }
    return false;
}

// Matched (ch20, 2026-11-13) from a 29-byte draft that had the same code with the registers permuted (the allocator's
// log: pPacket 100, ahead of the buffer's 86 and Offset's 72, where the original has the buffer in ecx, Offset in edx
// and pPacket in esi, and Index ahead of the switch's value). Each vehicle packet type has its own case with its own
// test, as FindSizeOfPacket has a return for each type: registers are allocated before cross-jumping, so the six
// copies count six times for the buffer, Offset and Index and not at all for pPacket, and cross-jumping then leaves
// the one copy the listing shows (docs/symptoms/2026-11-13-1204-a-register-priority-*). The bytes decide the count:
// one body under six labels leaves the registers permuted (29 bytes), as do 1+5 and 2+4 (23), and three, four or
// five bodies, grouped any way tried, are 155 bytes off. The cases' order changes nothing. Case 4 reads through pPacket;
// through pBuffer[Offset] it's 90 bytes off.
bool CReplay::IsThisVehicleUsedInRecording(int32 Index)
{
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i])
        {
            uint8 *pBuffer = Buffers[i];
            uint32 Offset = 0;
            while (pBuffer[Offset] != REPLAY_PACKET_END)
            {
                CPacketPedUpdate *pPacket = (CPacketPedUpdate *)&pBuffer[Offset];
                switch (pBuffer[Offset])
                {
                case REPLAY_PACKET_VEHICLE:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_BIKE:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_BMX:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_HELI:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_PLANE:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_TRAIN:
                    if (((CPacketVehicleUpdate *)&pBuffer[Offset])->field_1 == Index)
                        return true;
                    break;
                case REPLAY_PACKET_PED_UPDATE:
                    if (pPacket->m_nVehicleIndex && pPacket->m_nVehicleIndex - 1 == Index)
                        return true;
                    break;
                }
                Offset += FindSizeOfPacket(pBuffer[Offset]);
            }
        }
    }
    return false;
}

// The definitions from here to the end are in the order that makes cl 13 write the original's layout (45c4b0-460500):
// libGTASA has no replay.cpp, so PC's own layout is the evidence (rpl, 2026-11-29). StorePlayerInfoVariables is the
// first user of CPlayerInfo's implicit operator=, so cl writes CPlayerPedData's (45c4b0) at its slot among the functions
// that need nothing (after IsVehiclePoolConversionValid, ahead of StorePlayerClothes), CPlayerInfo's (45def0) at the
// same slot among the held ones (after IsThisVehicleUsedInRecording), and holds StorePlayerInfoVariables itself a round
// longer (45f020). RestorePlayerInfoVariables, a later user, then comes out in place, right after the copy. With
// RestorePlayerInfoVariables as the first user, it and the four functions that wait on it through calls
// (RestoreStuffFromMem, FinishPlayback, PlayBackThisFrameInterpolation, FastForwardToTime) were written last.
void CReplay::StorePlayerInfoVariables()
{
    PlayerInfo = CWorld::Players[0];
    CWorld::Players[0].PlayerPedData.m_Wanted = NULL;
    CWorld::Players[0].PlayerPedData.m_pClothes = NULL;
    CWorld::Players[0].PlayerPedData.m_ArrestingOfficer = NULL;
    CWorld::Players[0].m_pSkinTexture = NULL;
    CWorld::Players[0].PlayerPedData.m_MeleeWeaponAnimReferenced = ANIM_STD_PED;
    CWorld::Players[0].PlayerPedData.m_MeleeWeaponAnimReferencedExtra = ANIM_STD_PED;
}

// real name unknown: named from what it does (PC only) (was sub_45c750)
// The textures through GetTextureKeyArray, as RestorePlayerClothes writes them: the original's copy of
// CPedClothesDesc::GetTexture (474590) is among script12.cpp's, so this file didn't use it (#3751)
void StorePlayerClothes(CPedClothesDesc *pClothes, CPacketPlayerClothes *pPacket)
{
    pPacket->field_0 = REPLAY_PACKET_PLAYER_CLOTHES;
    int32 i;
    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
        pPacket->field_4[i] = pClothes->GetModel(i);
    for (i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        pPacket->field_2c[i] = pClothes->GetTextureKeyArray()[i];
    pPacket->field_74 = pClothes->GetFatStat();
    pPacket->field_76 = pClothes->GetStrengthStat();
}

// real name unknown: named from what it does (PC only) (was sub_45c7d0)
void RestorePlayerClothes(CPedClothesDesc *pClothes, CPacketPlayerClothes *pPacket)
{
    int32 i;
    for (i = 0; i < CLOTHES_MAX_MODELS; i++)
        pClothes->GetModelKeyArray()[i] = pPacket->field_4[i];
    for (i = 0; i < CLOTHES_MAX_TEXTURES; i++)
        pClothes->GetTextureKeyArray()[i] = pPacket->field_2c[i];
    pClothes->SetFatStat(pPacket->field_74);
    pClothes->SetStrengthStat(pPacket->field_76);
}

uint32 CReplay::FindSizeOfPacket(uint8 Type)
{
    switch (Type)
    {
    case REPLAY_PACKET_END:
        return REPLAY_PACKET_END_SIZE;
    case REPLAY_PACKET_CLOCK:
        return REPLAY_PACKET_CLOCK_SIZE;
    case REPLAY_PACKET_END_OF_FRAME:
        return REPLAY_PACKET_END_OF_FRAME_SIZE;
    case REPLAY_PACKET_DELETED_VEHICLE:
        return REPLAY_PACKET_DELETED_VEHICLE_SIZE;
    case REPLAY_PACKET_DELETED_PED:
        return REPLAY_PACKET_DELETED_PED_SIZE;
    case REPLAY_PACKET_BIKE:
        return REPLAY_PACKET_BIKE_SIZE;
    case REPLAY_PACKET_BMX:
        return REPLAY_PACKET_BMX_SIZE;
    case REPLAY_PACKET_HELI:
        return REPLAY_PACKET_HELI_SIZE;
    case REPLAY_PACKET_PLANE:
        return REPLAY_PACKET_PLANE_SIZE;
    case REPLAY_PACKET_TRAIN:
        return REPLAY_PACKET_TRAIN_SIZE;
    case REPLAY_PACKET_VEHICLE:
        return REPLAY_PACKET_VEHICLE_SIZE;
    case REPLAY_PACKET_PED_UPDATE:
        return REPLAY_PACKET_PED_UPDATE_SIZE;
    case REPLAY_PACKET_CAMERA:
        return REPLAY_PACKET_CAMERA_SIZE;
    case REPLAY_PACKET_NEW_PED:
        return REPLAY_PACKET_NEW_PED_SIZE;
    case REPLAY_PACKET_WEATHER:
        return REPLAY_PACKET_WEATHER_SIZE;
    case REPLAY_PACKET_TIMER:
        return REPLAY_PACKET_TIMER_SIZE;
    case REPLAY_PACKET_BULLET_TRACE:
        return REPLAY_PACKET_BULLET_TRACE_SIZE;
    case REPLAY_PACKET_MISC:
        return REPLAY_PACKET_MISC_SIZE;
    case REPLAY_PACKET_UNUSED:
        return REPLAY_PACKET_UNUSED_SIZE;
    case REPLAY_PACKET_PLAYER_CLOTHES:
        return REPLAY_PACKET_PLAYER_CLOTHES_SIZE;
    }
    return 0;
}

void CReplay::RestorePlayerInfoVariables()
{
    CWorld::Players[0] = PlayerInfo;
    PlayerInfo.PlayerPedData.m_Wanted = NULL;
    PlayerInfo.PlayerPedData.m_pClothes = NULL;
    PlayerInfo.PlayerPedData.m_ArrestingOfficer = NULL;
    PlayerInfo.m_pSkinTexture = NULL;
}

void CReplay::Init()
{
    Record.field_0 = 0;
    PlaybackAddress.field_0 = 0;
    PlaybackAddress.field_4 = NULL;
    PlaybackAddress.field_8 = 0;
    Mode = REPLAY_MODE_RECORD;
    nUnusedInit1 = 0;
    nUnusedInit2 = 0;
    nUnusedInit3 = 0;
    nUnusedInit4 = 0;
    pStoredCam = NULL;
    nUnusedInit5 = 0;
    for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
        aBufferStates[i] = REPLAY_BUFFER_UNUSED;
    Record.field_8 = 0;
    Record.field_4 = Buffers[0];
    aBufferStates[0] = REPLAY_BUFFER_RECORDING;
    Buffers[0][0] = REPLAY_PACKET_END;
    bPlayingBackFromFile = false;
    bLoadSceneAfterPlayback = false;
    LookAroundCamCounter = 0;
    bReplayEnabled = true;
    MarkEverythingAsNew();
}

void CReplay::GoToNextBlock()
{
    Record.field_4[Record.field_0] = REPLAY_PACKET_END;
    aBufferStates[Record.field_8] = REPLAY_BUFFER_FULL;
    Record.field_8 = (Record.field_8 + 1) % REPLAY_NUM_BUFFERS;
    aBufferStates[Record.field_8] = REPLAY_BUFFER_RECORDING;
    Record.field_4 = Buffers[Record.field_8];
    Record.field_0 = 0;
    Record.field_4[0] = REPLAY_PACKET_END;
    MarkEverythingAsNew();
}

// The first switch only matches with each case written out, in this order. The original calls FillBmx and FillBike
// (the BMX and bike packets) in the second vehicle loop (45e5fe, 45e620), and inlines the other packets.
void CReplay::RecordThisFrame()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CPedPool &PedPool = CPools::GetPedPool();
    uint32 MemoryNeeded = REPLAY_FRAME_BASE_SIZE;
    int32 i;
    // Accepted as the original's: class P1, maintainer 2026-11-20 on #3296 (was FAKEMATCH #1803). PC-only code: Android's
    // replay.cpp and libGTASA's DWARF have no RecordThisFrame, so there's no text, row or DWARF for it. Any two of the
    // three size loops as whiles keep FillBmx and FillBike out of line in the second vehicle loop, as the original has
    // them (weighted 93 against inlT 74); with three fors they weigh 52 and inline. Which two loops is open (T)
    i = 0;
    while (i < VehiclePool.GetSize())
    {
        CVehicle *pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle->m_pRwObject)
        {
            switch (pVehicle->m_vehicleType)
            {
            case VEHICLE_TYPE_CAR:
                MemoryNeeded += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_MONSTERTRUCK:
                MemoryNeeded += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_QUADBIKE:
                MemoryNeeded += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_BOAT:
                MemoryNeeded += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_TRAILER:
                MemoryNeeded += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_PLANE:
                MemoryNeeded += REPLAY_PACKET_PLANE_SIZE;
                break;
            case VEHICLE_TYPE_HELI:
                MemoryNeeded += REPLAY_PACKET_HELI_SIZE;
                break;
            case VEHICLE_TYPE_BIKE:
                MemoryNeeded += REPLAY_PACKET_BIKE_SIZE;
                break;
            case VEHICLE_TYPE_BMX:
                MemoryNeeded += REPLAY_PACKET_BMX_SIZE;
                break;
            case VEHICLE_TYPE_TRAIN:
                MemoryNeeded += REPLAY_PACKET_TRAIN_SIZE;
                break;
            }
        }
        i++;
    }
    i = 0;
    while (i < PedPool.GetSize())
    {
        CPed *pPed = PedPool.GetSlot(i);
        if (pPed && pPed->m_pRwObject)
        {
            if (!pPed->m_nPedFlags.bHasAlreadyBeenRecorded)
            {
                MemoryNeeded += REPLAY_PACKET_NEW_PED_SIZE;
                if (pPed->IsPlayer())
                    MemoryNeeded += REPLAY_PACKET_PLAYER_CLOTHES_SIZE;
            }
            MemoryNeeded += REPLAY_PACKET_PED_UPDATE_SIZE;
        }
        i++;
    }
    for (i = 0; i < MAX_NUM_BULLET_TRACES; i++)
    {
        if (CBulletTraces::aTraces[i].bIsUsed)
            MemoryNeeded += REPLAY_PACKET_BULLET_TRACE_SIZE;
    }
    if (Record.field_0 + MemoryNeeded + REPLAY_FRAME_EXTRA_SIZE > REPLAY_BUFFER_SIZE - REPLAY_BUFFER_SPARE)
        GoToNextBlock();

    CPacketCamera *pCamera = (CPacketCamera *)&Record.field_4[Record.field_0];
    pCamera->m_nType = REPLAY_PACKET_CAMERA;
    CopyToMatrixSerialize(&pCamera->m_Matrix, TheCamera.m_cameraMatrix);  // PC's 32-bit CMatrix (replay.h)
    pCamera->m_vecPlayerCoors.x = FindPlayerCoors().x;
    pCamera->m_vecPlayerCoors.y = FindPlayerCoors().y;
    pCamera->m_vecPlayerCoors.z = FindPlayerCoors().z;
    pCamera->m_bInRemoteVehicle = CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle != NULL;
    Record.field_0 += REPLAY_PACKET_CAMERA_SIZE;

    CPacketClock *pClock = (CPacketClock *)&Record.field_4[Record.field_0];
    pClock->m_nType = REPLAY_PACKET_CLOCK;
    pClock->m_nHours = CClock::ms_nGameClockHours;
    pClock->m_nMinutes = CClock::ms_nGameClockMinutes;
    Record.field_0 += REPLAY_PACKET_CLOCK_SIZE;

    CPacketWeather *pWeather = (CPacketWeather *)&Record.field_4[Record.field_0];
    pWeather->m_nType = REPLAY_PACKET_WEATHER;
    pWeather->m_nOldWeatherType = CWeather::OldWeatherType;
    pWeather->m_nNewWeatherType = CWeather::NewWeatherType;
    pWeather->m_fInterpolationValue = CWeather::InterpolationValue;
    Record.field_0 += REPLAY_PACKET_WEATHER_SIZE;

    CPacketTimer *pTimer = (CPacketTimer *)&Record.field_4[Record.field_0];
    pTimer->m_nType = REPLAY_PACKET_TIMER;
    pTimer->m_nTimeInMilliseconds = CTimer::m_snTimeInMilliseconds;
    Record.field_0 += REPLAY_PACKET_TIMER_SIZE;

    for (i = 0; i < VehiclePool.GetSize(); i++)
    {
        CVehicle *pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle && pVehicle->m_pRwObject)
        {
            switch (pVehicle->m_vehicleType)
            {
            case VEHICLE_TYPE_CAR:
            case VEHICLE_TYPE_MONSTERTRUCK:
            case VEHICLE_TYPE_QUADBIKE:
            case VEHICLE_TYPE_BOAT:
            case VEHICLE_TYPE_TRAILER:
                ((CPacketVehicleUpdate *)&Record.field_4[Record.field_0])->FillCar(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_VEHICLE_SIZE;
                break;
            case VEHICLE_TYPE_BMX:
                ((CPacketBmxUpdate *)&Record.field_4[Record.field_0])->Fill(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_BMX_SIZE;
                break;
            case VEHICLE_TYPE_BIKE:
                ((CPacketBikeUpdate *)&Record.field_4[Record.field_0])->Fill(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_BIKE_SIZE;
                break;
            case VEHICLE_TYPE_PLANE:
                ((CPacketPlaneUpdate *)&Record.field_4[Record.field_0])->Fill(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_PLANE_SIZE;
                break;
            case VEHICLE_TYPE_HELI:
                ((CPacketHeliUpdate *)&Record.field_4[Record.field_0])->Fill(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_HELI_SIZE;
                break;
            case VEHICLE_TYPE_TRAIN:
                ((CPacketTrainUpdate *)&Record.field_4[Record.field_0])->Fill(pVehicle, i);
                Record.field_0 += REPLAY_PACKET_TRAIN_SIZE;
                break;
            }
        }
    }
    for (i = 0; i < PedPool.GetSize(); i++)
    {
        CPed *pPed = PedPool.GetSlot(i);
        if (pPed && pPed->m_pRwObject)
        {
            if (!pPed->m_nPedFlags.bHasAlreadyBeenRecorded)
            {
                CPacketNewPed *pNewPed = (CPacketNewPed *)&Record.field_4[Record.field_0];
                pNewPed->field_0 = REPLAY_PACKET_NEW_PED;
                pNewPed->field_1 = i;
                pNewPed->field_2 = pPed->m_nModelIndex;
                if (pNewPed->field_2 >= MODEL_SPECIAL01 && pNewPed->field_2 <= MODEL_CUTOBJ01)
                    pNewPed->field_2 = MODEL_MALE01;
                pNewPed->field_4 = pPed->m_nPedType;
                Record.field_0 += REPLAY_PACKET_NEW_PED_SIZE;
                if (pPed->IsPlayer())
                {
                    StorePlayerClothes(pPed->GetPlayerData()->m_pClothes,
                               (CPacketPlayerClothes *)&Record.field_4[Record.field_0]);
                    Record.field_0 += REPLAY_PACKET_PLAYER_CLOTHES_SIZE;
                }
                pPed->m_nPedFlags.bHasAlreadyBeenRecorded = true;
            }
            StorePedUpdatePacket(pPed, i);
        }
    }
    for (i = 0; i < MAX_NUM_BULLET_TRACES; i++)
    {
        if (CBulletTraces::aTraces[i].bIsUsed)
        {
            CPacketBulletTrace *pTrace = (CPacketBulletTrace *)&Record.field_4[Record.field_0];
            pTrace->m_nType = REPLAY_PACKET_BULLET_TRACE;
            pTrace->m_nIndex = i;
            pTrace->m_vecStart.x = CBulletTraces::aTraces[i].Start.x;
            pTrace->m_vecStart.y = CBulletTraces::aTraces[i].Start.y;
            pTrace->m_vecStart.z = CBulletTraces::aTraces[i].Start.z;
            pTrace->m_vecEnd.x = CBulletTraces::aTraces[i].End.x;
            pTrace->m_vecEnd.y = CBulletTraces::aTraces[i].End.y;
            pTrace->m_vecEnd.z = CBulletTraces::aTraces[i].End.z;
            Record.field_0 += REPLAY_PACKET_BULLET_TRACE_SIZE;
        }
    }

    CPacketMisc *pMisc = (CPacketMisc *)&Record.field_4[Record.field_0];
    pMisc->m_nType = REPLAY_PACKET_MISC;
    pMisc->m_nCamShakeStart = TheCamera.m_uiCamShakeStart;
    pMisc->m_fCamShakeForce = TheCamera.m_fCamShakeForce;
    pMisc->m_nFlags = (pMisc->m_nFlags & ~REPLAY_MISC_FLAG_VIDEO_CAM) |
        (CSpecialFX::bVideoCam & REPLAY_MISC_FLAG_VIDEO_CAM);
    pMisc->m_nFlags = (pMisc->m_nFlags & ~REPLAY_MISC_FLAG_LIFT_CAM) |
        ((CSpecialFX::bLiftCam << 1) & REPLAY_MISC_FLAG_LIFT_CAM);
    pMisc->m_nCurrArea = CGame::currArea;
    Record.field_0 += REPLAY_PACKET_MISC_SIZE;

    Record.field_4[Record.field_0] = REPLAY_PACKET_END_OF_FRAME;
    Record.field_0 += REPLAY_PACKET_END_OF_FRAME_SIZE;
    Record.field_4[Record.field_0] = REPLAY_PACKET_END;
}

// Equivalent: the only difference is base and index swapped in the two packet addresses (45ebd9, 45ebe3), which the
// cracked exe has elsewhere: rewritten bytes.
void CReplay::RecordVehicleDeleted(CVehicle *pVehicle)
{
#ifdef PLATFORM_PSP
    return;  // (no replays on the PSP)
#endif
    if (Mode == REPLAY_MODE_RECORD)
    {
        if (Record.field_0 + REPLAY_PACKET_DELETED_VEHICLE_SIZE > REPLAY_BUFFER_SIZE - REPLAY_BUFFER_SPARE)
            GoToNextBlock();
        CPacketDeletedVehicle *pPacket = (CPacketDeletedVehicle *)&Record.field_4[Record.field_0];
        pPacket->m_nType = REPLAY_PACKET_DELETED_VEHICLE;
        pPacket->m_nIndex = CPools::GetVehiclePool().GetJustIndex(pVehicle);
        Record.field_0 += REPLAY_PACKET_DELETED_VEHICLE_SIZE;
        Record.field_4[Record.field_0] = REPLAY_PACKET_END;
    }
}

// Equivalent: as RecordVehicleDeleted, base and index swapped at 45ec49 and 45ec53, rewritten bytes. Compiled so that cl emits the ped pool's GetJustIndex (45c920), which nothing else here uses.
void CReplay::RecordPedDeleted(CPed *pPed)
{
#ifdef PLATFORM_PSP
    return;
#endif
    if (Mode == REPLAY_MODE_RECORD)
    {
        if (Record.field_0 + REPLAY_PACKET_DELETED_PED_SIZE > REPLAY_BUFFER_SIZE - REPLAY_BUFFER_SPARE)
            GoToNextBlock();
        CPacketDeletedPed *pPacket = (CPacketDeletedPed *)&Record.field_4[Record.field_0];
        pPacket->m_nType = REPLAY_PACKET_DELETED_PED;
        pPacket->m_nIndex = CPools::GetPedPool().GetJustIndex(pPed);
        Record.field_0 += REPLAY_PACKET_DELETED_PED_SIZE;
        Record.field_4[Record.field_0] = REPLAY_PACKET_END;
    }
}

void CReplay::EmptyReplayBuffer()
{
    if (Mode != REPLAY_MODE_PLAYBACK)
    {
        Record.field_0 = 0;
        for (int32 i = 0; i < REPLAY_NUM_BUFFERS; i++)
            aBufferStates[i] = REPLAY_BUFFER_UNUSED;
        Record.field_8 = 0;
        Record.field_4 = Buffers[0];
        aBufferStates[0] = REPLAY_BUFFER_RECORDING;
        Buffers[0][0] = REPLAY_PACKET_END;
        MarkEverythingAsNew();
    }
}

// The playback's own clock (#4956, CReplay::Update): whether it has started, the game time it has played up to, and the
// recorded time of the frame on show
static bool bPlaybackClockStarted;
static uint32 PlaybackClockTime;
static uint32 PlaybackShownTime;

// Whether the buffers hold a frame of the player that CreatePlayerPed can make him from (#4427, TriggerPlayback): in
// the order a playback reads them, the first new ped packet is the player's, and an update of that ped comes after
// it. Our name
static bool HasPlayerFrame()
{
    int32 Recording;
    for (Recording = 0; Recording < REPLAY_NUM_BUFFERS; Recording++)
    {
        if (aBufferStates[Recording] == REPLAY_BUFFER_RECORDING)
            break;
    }
    int32 PlayerIndex = -1;
    for (int32 i = 1; i <= REPLAY_NUM_BUFFERS; i++)
    {
        int32 Slot = (Recording + i) % REPLAY_NUM_BUFFERS;
        if (!aBufferStates[Slot])
            continue;
        uint8 *pBuffer = CReplay::Buffers[Slot];
        for (uint32 Offset = 0; pBuffer[Offset] != REPLAY_PACKET_END;
             Offset += CReplay::FindSizeOfPacket(pBuffer[Offset]))
        {
            if (pBuffer[Offset] == REPLAY_PACKET_NEW_PED && PlayerIndex < 0)
            {
                CPacketNewPed *pPacket = (CPacketNewPed *)&pBuffer[Offset];
                if (pPacket->field_4 != PEDTYPE_PLAYER1)
                    return false;
                PlayerIndex = pPacket->field_1;
            }
            else if (pBuffer[Offset] == REPLAY_PACKET_PED_UPDATE && PlayerIndex >= 0 &&
                     ((CPacketPedUpdate *)&pBuffer[Offset])->m_nIndex == PlayerIndex)
                return true;
        }
    }
    return false;
}

// TriggerPlayback, FinishPlayback and InitialisePoolConversionTables are defined ahead of functions they call
// (StoreStuffInMem, RestoreStuffFromMem and the two conversion tables), and StoreStuffInMem calls the held
// StorePlayerInfoVariables, so all four wait, which is where the original writes them (45f050-4600f0).
// Equivalent: the only differences are three compares encoded with opcode 38 (cmp al, bl at 4600fb, cmp cl, dl at 4601b1
// and 4601cd) where cl uses 3a, and a 6-byte jne at 460259 where cl's short one fits. The function is moved in the
// cracked exe, so these are rewritten bytes.
// Not dual (solo32, 2026-11-14): Steam's 464970 calls 75a5f0 straight after EndSnapShot's counterpart (74e180), a call
// 1.0 doesn't have; the rest is VC10's instruction for instruction (docs/symptoms/2026-11-12-1223).
void CReplay::TriggerPlayback(uint8 CamMode, float CamX, float CamY, float CamZ, bool bDontLoadScene)
{
#ifdef PLATFORM_PSP
    return;
#endif
    if (Mode != REPLAY_MODE_RECORD)
        return;
    // A fix of PC's own (#4427). PC started a playback whatever the buffers held, and CreatePlayerPed, finding no frame
    // of the player, left CWorld::Players[0].pPed NULL: CCamera::Restore crashed on it a few lines on. replay.rep's
    // buffers hold no such frame when they are each only an end packet (a file of zeros, or one F2 saved from emptied
    // buffers), which PlayReplayFromHD's walk takes as whole, so F3 crashed the game every time; and the buffers in
    // memory hold none for up to REPLAY_RECORD_INTERVAL ms after CReplay::Init empties them in play (the script's
    // BUILD_PLAYER_MODEL), until Update records the next frame, which F1 or F2 can fall in above 38 fps. The playback
    // doesn't start, and the replay records on, as when F1 is pressed with replays off
    if (!HasPlayerFrame())
        return;

    EndSnapShot();
    PlaybackCamMode = CamMode;
    Mode = REPLAY_MODE_PLAYBACK;
    bPlaybackClockStarted = false;  // Update's playback clock (#4956) starts at the first recorded frame
    PlaybackCamX = CamX;
    PlaybackCamY = CamY;
    PlaybackCamZ = CamZ;
    bPlayingBackFromFile = false;
    bAllowLookAroundCam = true;
    LookAroundCamCounter = 0;
    if (FindPlayerVehicle())
    {
        StoredRadioStation = AERadioTrackManager.GetCurrentRadioStationID();
        AudioEngine.StopRadio(NULL, false);
    }
    else
        StoredRadioStation = 0;
    StoredCurrArea = CGame::currArea;

    int32 i;
    for (i = 0; i < REPLAY_NUM_BUFFERS; i++)
    {
        if (aBufferStates[i] == REPLAY_BUFFER_RECORDING)
            break;
    }
    int32 Current = (i + 1) % REPLAY_NUM_BUFFERS;
    while (aBufferStates[Current] != REPLAY_BUFFER_RECORDING && aBufferStates[Current] != REPLAY_BUFFER_FULL)
        Current = (Current + 1) % REPLAY_NUM_BUFFERS;
    PlaybackAddress.field_8 = Current;
    PlaybackAddress.field_4 = Buffers[PlaybackAddress.field_8];
    PlaybackAddress.field_0 = 0;

    CObject::DeleteAllTempObjectsInArea(CVector(0.0f, 0.0f, 0.0f), REPLAY_TEMP_OBJECT_CLEAR_RADIUS);
    StoreStuffInMem();
    InitialisePedPoolConversionTable();
    InitialiseVehiclePoolConversionTable();
    EmptyPedsAndVehiclePools_NoDestructors();
    CSkidmarks::Clear();
    StreamAllNecessaryCarsAndPeds();
    CWorld::Players[0].pPed = (CPlayerPed *)CreatePlayerPed();

    if (!bDontLoadScene)
    {
        bLoadSceneAfterPlayback = true;
        LoadSceneX = TheCamera.GetPosition().x;
        LoadSceneY = TheCamera.GetPosition().y;
        LoadSceneZ = TheCamera.GetPosition().z;
        CVector Coors;
        FindFirstFocusCoordinate(&Coors);
        CGame::currLevel = CTheZones::GetLevelFromPosition(&Coors);
        CCollision::SortOutCollisionAfterLoad();
        CStreaming::LoadScene(Coors);
    }
    else
        bLoadSceneAfterPlayback = false;

    CWeaponEffects::ClearCrossHairs();
    CExplosion::ClearAllExplosions();
    CPlaneBanners::Init();
    gFireManager.DestroyAllFxSystems();
    TheCamera.Restore();
    CDraw::SetFOV(REPLAY_FOV);
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, CCamera::FADE_OUT);
    TheCamera.ProcessFade();
    TheCamera.Fade(REPLAY_START_FADE_TIME, CCamera::FADE_IN);
}

void CReplay::FinishPlayback()
{
    if (Mode == REPLAY_MODE_PLAYBACK)
    {
        RestoreStuffFromMem();
        // Fix from SilentPatch (MIT, by Silent): a cutscene after a replay of CJ in other clothes crashed. The replay's
        // CJ is rebuilt (DealWithNewPedPacket) into the player model that every player ped shares, with the replay's
        // clothes and body, and gOldClothesState records that build; RestoreStuffFromMem gives the real CJ back
        // without rebuilding it, so the model and the record no longer match his clothes. He's rebuilt here from his
        // own clothes and today's stats, which also lets the motion group animations he doesn't use go
        CClothes::RebuildPlayer(FindPlayerPed(), false);
        Mode = REPLAY_MODE_RECORD;
        if (bLoadSceneAfterPlayback)
        {
            CVector Coors(LoadSceneX, LoadSceneY, LoadSceneZ);
            CGame::currLevel = CTheZones::GetLevelFromPosition(&Coors);
            CCollision::SortOutCollisionAfterLoad();
            CStreaming::LoadScene(Coors);
        }
        bLoadSceneAfterPlayback = false;
        if (bPlayingBackFromFile)
        {
            Init();
            MarkEverythingAsNew();
        }
        TheCamera.SetFadeColour(0, 0, 0);
        TheCamera.Fade(0.0f, CCamera::FADE_OUT);
        TheCamera.ProcessFade();
        TheCamera.Fade(REPLAY_FINISH_FADE_TIME, CCamera::FADE_IN);
        gFireManager.RecreateFxSystems();
        AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
        AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
        if (FindPlayerVehicle())
        {
            FindPlayerVehicle()->m_VehicleAudioEntity.TurnOnRadioForVehicle();
            AudioEngine.RetuneRadio(StoredRadioStation);
        }
    }
}

void CReplay::StoreStuffInMem()
{
    pStoredCam = new uint8[sizeof(CCamera)];
    memcpy(pStoredCam, &TheCamera, sizeof(CCamera));
    StorePlayerInfoVariables();

    StoredTimeInMilliseconds = CTimer::m_snTimeInMilliseconds;
    StoredTimeInMillisecondsNonClipped = CTimer::m_snTimeInMillisecondsNonClipped;
    StoredPreviousTimeInMilliseconds = CTimer::m_snPreviousTimeInMilliseconds;
    StoredPPreviousTimeInMilliseconds = CTimer::m_snPPreviousTimeInMilliseconds;
    StoredPPPreviousTimeInMilliseconds = CTimer::m_snPPPreviousTimeInMilliseconds;
    StoredPPPPreviousTimeInMilliseconds = CTimer::m_snPPPPreviousTimeInMilliseconds;
    StoredTimeInMillisecondsPauseMode = CTimer::m_snTimeInMillisecondsPauseMode;
    StoredFrameCounter = CTimer::m_FrameCounter;
    StoredTimeScale = CTimer::ms_fTimeScale;
    StoredTimeStep = CTimer::ms_fTimeStep;
    StoredTimeStepNonClipped = CTimer::ms_fTimeStepNonClipped;
    StoredGameClockHours = CClock::ms_nGameClockHours;
    StoredGameClockMinutes = CClock::ms_nGameClockMinutes;
    StoredOldWeatherType = CWeather::OldWeatherType;
    StoredNewWeatherType = CWeather::NewWeatherType;
    StoredWeatherInterpolation = CWeather::InterpolationValue;
    StoredNumCivMale = CPopulation::ms_nNumCivMale;
    StoredNumCivFemale = CPopulation::ms_nNumCivFemale;
    StoredNumCop = CPopulation::ms_nNumCop;
    StoredNumEmergency = CPopulation::ms_nNumEmergency;
    StoredNumDealers = CPopulation::ms_nNumDealers;
    for (int32 i = 0; i < NUM_GANGS; i++)
        aStoredNumGang[i] = CPopulation::ms_nNumGang[i];
    StoredTotalCarPassengerPeds = CPopulation::ms_nTotalCarPassengerPeds;
    StoredTotalCivPeds = CPopulation::ms_nTotalCivPeds;
    StoredTotalGangPeds = CPopulation::ms_nTotalGangPeds;
    StoredTotalPeds = CPopulation::ms_nTotalPeds;
    StoredTotalMissionPeds = CPopulation::ms_nTotalMissionPeds;
}

void CReplay::InitialisePoolConversionTables()
{
    InitialisePedPoolConversionTable();
    InitialiseVehiclePoolConversionTable();
}

void CReplay::RestoreStuffFromMem()
{
    int32 i;
    for (i = 0; i < CPools::GetPedPool().GetSize(); i++)
    {
        CPed *pPed = CPools::GetPedPool().GetSlot(i);
        if (pPed)
        {
            if (pPed->m_nPedFlags.bUnknown117)
            {
                if (pPed->GetPlayerData())
                    pPed->GetPlayerData()->DeAllocateData();
                CWorld::Remove(pPed);
                delete pPed;
            }
            else
                CWorld::Add(pPed);
        }
    }
    for (i = 0; i < CPools::GetVehiclePool().GetSize(); i++)
    {
        CVehicle *pVehicle = CPools::GetVehiclePool().GetSlot(i);
        if (pVehicle)
        {
            if (pVehicle->m_nVehicleFlags.bUnknown59)
            {
                CWorld::Remove(pVehicle);
                delete pVehicle;
            }
            else
                CWorld::Add(pVehicle);
        }
    }

    memcpy(&TheCamera, pStoredCam, sizeof(CCamera));
    // A fix of PC's own (#4427): PC freed the copy with a plain delete, but StoreStuffInMem allocates it as an array
    // (new uint8[]), which only delete[] may free (undefined behaviour; AddressSanitizer stops on it at the end of
    // every replay)
    delete[] pStoredCam;
    pStoredCam = NULL;
    RestorePlayerInfoVariables();

    CTimer::m_snTimeInMilliseconds = StoredTimeInMilliseconds;
    CTimer::m_snTimeInMillisecondsNonClipped = StoredTimeInMillisecondsNonClipped;
    CTimer::m_snPreviousTimeInMilliseconds = StoredPreviousTimeInMilliseconds;
    CTimer::m_snPPreviousTimeInMilliseconds = StoredPPreviousTimeInMilliseconds;
    CTimer::m_snPPPreviousTimeInMilliseconds = StoredPPPreviousTimeInMilliseconds;
    CTimer::m_snPPPPreviousTimeInMilliseconds = StoredPPPPreviousTimeInMilliseconds;
    CTimer::m_snTimeInMillisecondsPauseMode = StoredTimeInMillisecondsPauseMode;
    CTimer::m_FrameCounter = StoredFrameCounter;
    CTimer::ms_fTimeScale = StoredTimeScale;
    CTimer::ms_fTimeStep = StoredTimeStep;
    CTimer::ms_fTimeStepNonClipped = StoredTimeStepNonClipped;
    CClock::SetGameClock(StoredGameClockHours, ++StoredGameClockMinutes, 0);
    CWeather::OldWeatherType = StoredOldWeatherType;
    CWeather::NewWeatherType = StoredNewWeatherType;
    CWeather::InterpolationValue = StoredWeatherInterpolation;
    CGame::currArea = StoredCurrArea;
    CPopulation::ms_nNumCivMale = StoredNumCivMale;
    CPopulation::ms_nNumCivFemale = StoredNumCivFemale;
    CPopulation::ms_nNumCop = StoredNumCop;
    CPopulation::ms_nNumEmergency = StoredNumEmergency;
    CPopulation::ms_nTotalCarPassengerPeds = StoredTotalCarPassengerPeds;
    CPopulation::ms_nTotalCivPeds = StoredTotalCivPeds;
    CPopulation::ms_nTotalGangPeds = StoredTotalGangPeds;
    CPopulation::ms_nTotalPeds = StoredTotalPeds;
    CPopulation::ms_nTotalMissionPeds = StoredTotalMissionPeds;
}

// Equivalent: the only difference is base and index swapped in the flag read (45ef43), rewritten bytes in a function
// that's moved in the cracked exe.
void CReplay::InitialisePedPoolConversionTable()
{
    int32 i;
    for (i = 0; i < NUM_PEDS; i++)
        m_PedPoolConversion[i] = -1;

    CPedPool &PedPool = CPools::GetPedPool();
    int32 Recorded = 0;
    for (i = 0; i < NUM_PEDS; i++)
    {
        CPed *pPed = PedPool.GetSlot(i);
        if (pPed == NULL)
        {
            while (!IsThisPedUsedInRecording(Recorded))
            {
                if (++Recorded >= NUM_PEDS)
                    return;
            }
            m_PedPoolConversion[Recorded++] = i;
            if (Recorded >= NUM_PEDS)
                return;
        }
    }
}

void CReplay::InitialiseVehiclePoolConversionTable()
{
    int32 i;
    for (i = 0; i < NUM_VEHICLES; i++)
        m_VehiclePoolConversion[i] = -1;

    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    int32 Recorded = 0;
    for (i = 0; i < NUM_VEHICLES; i++)
    {
        CVehicle *pVehicle = VehiclePool.GetSlot(i);
        if (pVehicle == NULL)
        {
            while (!IsThisVehicleUsedInRecording(Recorded))
            {
                if (++Recorded == NUM_VEHICLES)
                    return;
            }
            m_VehiclePoolConversion[Recorded++] = i;
        }
    }
}

bool CReplay::FastForwardToTime(uint32 Time)
{
    uint32 TimeAdvanced = 0;
    while (TimeAdvanced < Time)
    {
        if (PlayBackThisFrameInterpolation(&PlaybackAddress, 1.0f, &TimeAdvanced))
            return false;
    }
    return true;
}

// Whether a buffer read from replay.rep is one the replay can walk: packet by packet, with FindSizeOfPacket's sizes,
// to its end packet, within the buffer (#4427, PlayReplayFromHD)
static bool IsReplayBufferWhole(uint8 *pBuffer)
{
    uint32 Offset = 0;
    while (Offset < REPLAY_BUFFER_SIZE)
    {
        if (pBuffer[Offset] == REPLAY_PACKET_END)
            return true;
        uint32 Size = CReplay::FindSizeOfPacket(pBuffer[Offset]);
        if (Size == 0)
            return false;  // not a packet type
        Offset += Size;
    }
    return false;
}

void PlayReplayFromHD()
{
#ifdef PLATFORM_PSP
    return;
#endif
    CFileMgr::SetDirMyDocuments();
    s_native fid = CFileMgr::OpenFile("replay.rep", "rb");
    if (fid)
    {
        CFileMgr::Read(fid, gString, REPLAY_FILE_HEADER_SIZE);
        if (strncmp(gString, "GtaSA29\0", REPLAY_FILE_HEADER_SIZE))
        {
            CFileMgr::CloseFile(fid);
            CFileMgr::SetDir("");
            return;
        }

        // A fix of PC's own (#4427). PC read buffers for as long as the file had bytes, with no limit, and took the
        // last one read, whole or not, as the one being recorded. A replay.rep cut short after its header (a full
        // disk, a crash while it was written) set the state before aBufferStates, and TriggerPlayback then looked for a
        // buffer in use for ever: the game hung. A file of more than REPLAY_NUM_BUFFERS buffers was read on past Buffers'
        // end, over the replay's other globals. A buffer cut short kept the bytes of the replay recorded before after
        // its end, and a byte there that isn't a packet type (FindSizeOfPacket's 0) held every walk of the buffers on
        // it for ever. Here at most REPLAY_NUM_BUFFERS buffers are read, each whole and walkable to its end packet; the
        // replay plays those read before the first that isn't, and a file with none plays nothing. A replay.rep that
        // PC's SaveReplayToHD wrote whole reads as before
        int32 i = 0;
        while (i < REPLAY_NUM_BUFFERS &&
               CFileMgr::Read(fid, (char *)CReplay::Buffers[i], REPLAY_BUFFER_SIZE) == REPLAY_BUFFER_SIZE &&
               IsReplayBufferWhole(CReplay::Buffers[i]))
            aBufferStates[i++] = REPLAY_BUFFER_FULL;
        if (i == 0)
        {
            // nothing to play: the buffers the file was read into start the recording again
            CFileMgr::CloseFile(fid);
            CFileMgr::SetDir("");
            CReplay::EmptyReplayBuffer();
            return;
        }
        aBufferStates[i - 1] = REPLAY_BUFFER_RECORDING;
        for (; i < REPLAY_NUM_BUFFERS; i++)
            aBufferStates[i] = REPLAY_BUFFER_UNUSED;
        CFileMgr::CloseFile(fid);
        CFileMgr::SetDir("");
        // (fix, #4427) whole buffers with no frame of the player play nothing either (TriggerPlayback wouldn't start),
        // and start the recording again as above
        if (!HasPlayerFrame())
        {
            CReplay::EmptyReplayBuffer();
            return;
        }
        CReplay::TriggerPlayback(REPLAY_CAM_MODE_RECORDED, 0.0f, 0.0f, 0.0f, false);
        CReplay::bPlayingBackFromFile = true;
        CReplay::bAllowLookAroundCam = true;
        CReplay::StreamAllNecessaryCarsAndPeds();
    }
    CFileMgr::SetDir("");
}

void CReplay::PlayBackThisFrame()
{
    if (PlayBackThisFrameInterpolation(&PlaybackAddress, 1.0f, NULL))
    {
        AudioEngine.SetEffectsMasterVolume(FrontEndMenuManager.m_PrefsSfxVolume);
        AudioEngine.SetMusicMasterVolume(FrontEndMenuManager.m_PrefsMusicVolume);
    }
    else
    {
        ProcessLookAroundCam();
        AudioEngine.SetEffectsMasterVolume(0);
        AudioEngine.SetMusicMasterVolume(0);
    }
}

void CReplay::Update()
{
#ifdef PLATFORM_PSP
    return;  // nothing recorded, nothing played back (the PC's F1-F3)
#endif
    if (CCutsceneMgr::IsCutsceneProcessing() || CPad::GetPad(0)->DisablePlayerControls ||
        FrontEndMenuManager.m_field5c || CEntryExitManager::GetEnterState())
    {
        Init();
        return;
    }

    if (CTimer::m_CodePause || CTimer::m_UserPause)
        return;

    switch (Mode)
    {
    case REPLAY_MODE_RECORD:
        if (CTimer::m_snTimeInMilliseconds - LastRecordTime > REPLAY_RECORD_INTERVAL)
        {
            LastRecordTime = CTimer::m_snTimeInMilliseconds;
            RecordThisFrame();
        }
        break;
    case REPLAY_MODE_PLAYBACK:
        // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC plays one recorded
        // frame a frame. It records a frame when more than 26 ms have gone since the last, and plays back at 30 fps at
        // most (the frame limit osw.cpp keeps for a playback), so a replay recorded above 30 fps with the limiter off
        // played slow: 0.86x when recorded at 140 fps (a frame every 28.6 ms), 0.9x at 300 and 0.81x uncapped (27 ms).
        // Here the playback keeps a clock of its own, started at the first recorded frame's time and run on by each
        // frame's time, and plays every recorded frame that clock has passed: none in a frame shorter than the
        // recording's, more than one in a longer. Where the playback's frames are the recording's (25 fps) nothing
        // changes
        bLookAroundCamFrameTaken = false;  // a new frame's mouse movement and time step
        if (!bPlaybackClockStarted)
        {
            bPlaybackClockStarted = true;
            PlayBackThisFrame();
            PlaybackClockTime = PlaybackShownTime = CTimer::GetTimeInMilliseconds();
        }
        else
        {
            // the frame's time: the clock ran on from the time the frame on show set it to
            PlaybackClockTime += CTimer::GetTimeInMilliseconds() - CTimer::GetPreviousTimeInMilliseconds();
            // (fpsAud4) a recorded frame plays once the clock is more than half a recording step
            // (REPLAY_RECORD_INTERVAL / 2) past the one on show, not as soon as it is past it at all. A replay plays
            // its recorded frames one a frame where the frames are the recording's (PC's 25 or 30 fps both times),
            // and with no margin a frame that came a millisecond early or late (the frame limiter's own spread)
            // played none and the next two: at 30 fps with frames 1 ms off their 33.3 ms, one frame in three held or
            // skipped one, where PC plays one a frame. The playback's speed against the recording's is unchanged
            // (wrapA, #4427) as the clocks' signed difference: a plain compare held the playback on one frame, or
            // played them all at once, when a replay recorded across the game clock's wrap past 2^32 ms crossed it
            if (CTimer::GetTimeDifference(PlaybackClockTime, PlaybackShownTime + REPLAY_RECORD_INTERVAL / 2) <= 0)
                ProcessLookAroundCam();  // no new recorded frame: the look-around camera as PlayBackThisFrame runs it
            while (Mode == REPLAY_MODE_PLAYBACK &&
                   CTimer::GetTimeDifference(PlaybackClockTime, PlaybackShownTime + REPLAY_RECORD_INTERVAL / 2) > 0)
            {
                PlayBackThisFrame();
                PlaybackShownTime = CTimer::GetTimeInMilliseconds();
            }
        }
        break;
    }

    // the screen fade's byte (c3efab, CDraw::FadeValue; was the invented extern bReplayBlocked)
    if (CDraw::FadeValue || !bReplayEnabled)
        return;

    if (Mode == REPLAY_MODE_RECORD)
    {
        if (ControlsManager.GetIsKeyboardKeyJustDown(rsF1))
            TriggerPlayback(REPLAY_CAM_MODE_RECORDED, 0.0f, 0.0f, 0.0f, false);
        else if (ControlsManager.GetIsKeyboardKeyJustDown(rsF2))
            SaveReplayToHD();
        else if (ControlsManager.GetIsKeyboardKeyJustDown(rsF3))
            PlayReplayFromHD();
    }
    else if (Mode == REPLAY_MODE_PLAYBACK)
    {
        if (ControlsManager.GetIsKeyboardKeyJustDown(rsF1) || ControlsManager.GetIsKeyboardKeyJustDown(rsF3))
            FinishPlayback();
    }
}

#include "../Vehicles/Boat.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"

// Reversed from the asm (Android's replay.cpp is empty), with every case in the original's order and the same calls.
// The placement news take the pool handle from a variable, as DealWithNewPedPacket's PedRef does: the front end saves a
// placement argument for the unwind funclet only when it's a variable or has a call in it, and works a plain expression
// out again inside the funclet (docs/symptoms/2026-11-15-2035-eh-state-numbers-stores-and-funclet-order.md). The camera's
// RwMatrix stores through `RwFrameGetMatrix(pFrame)` each time fold every offset into [frame + k] as the original does,
// where a `RwMatrix *` local is worked out with `add eax, 10h`. cl 13 can't inline ScaleAll in case 5 by its own
// scores: with the inliner's loop term (s45, inl_score_site 10771671) it weighs 111 there against inlT 74, and its other
// callers (Extract, ProcessPedUpdate) call 45af40 from hotter blocks, so the original's copies were forced or written
// out; with them inlined, Interpolation is only read by the x87 and the -1 takes edi. Its history (s45, t45f, f45,
// g45) is in docs/journal.
// The packet's type is read once into Type, in the loop test, and the switch is on it (cfb, 2026-11-25; it was read
// three times, which was tagged).
// FAKEMATCH (#2781): three invented parts, each a measurement more than a form (no row backs any of this PC-only code):
// - the loop test's self-comparison `pAddress == pAddress`: a `while` whose body ends in a switch is always rotated,
//   and rotation copies only the header block, here the self-comparison, which global optimisation then removes, so
//   the 8 test stays the one test at the top as in the original (t45f). Why nothing readable does it (cfb): the folded
//   first test has to read through pAddress, or pAddress's home slot stays live through the loop (its first reference
//   is then inside it) and VehicleRef, pVehicle and the placement $Ts lose that slot (frame +4); and it has to be an
//   exit of its own, as the loop's frequency splits its one exit flow evenly over its exits (this test, the 8 test and
//   case 0's return), and with two exits case 17's CPacketPlaneUpdate::Extract weighs 74 (inlT 74) and isn't inlined.
//   A real `bFinished` flag set in case 0 gives the one top test, but as two exits, and a frame 4 bigger unless
//   pAddress is read before the loop; only a test that's always true reads through pAddress and folds;
// - the dead `if (bDebug)` block in case 5 (a probe of 29 terms in one local and a GetSlot call): every late
//   temporary has to be 160 higher, and case 18's argument $T in a later pool, for the GetSlot flag tests' and the
//   three `unk * (1 - Interpolation)` products' operand orders (f45);
// - case 5's camera matrix scaled row by row through CVector's operator*= (below).
bool CReplay::PlayBackThisFrameInterpolation(CAddressInReplayBuffer *pAddress, float Interpolation,
                                             uint32 *pTimeAdvanced)
{
    CVehicle *pVehicle;
    int32 VehicleRef;
    CBulletTraces::Init();
    uint8 *pPacket;
    uint8 Type;
    while (pAddress == pAddress && (Type = pAddress->field_4[pAddress->field_0]) != REPLAY_PACKET_END_OF_FRAME)
    {
        pPacket = &pAddress->field_4[pAddress->field_0];
        switch (Type)
        {
        case REPLAY_PACKET_VEHICLE:
        {
            CPacketVehicleUpdate *pUpdate = (CPacketVehicleUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    switch (pUpdate->field_30)
                    {
                    case VEHICLE_TYPE_TRAIN:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CTrain(pUpdate->field_1a, MISSION_VEHICLE);
                        break;
                    case VEHICLE_TYPE_BOAT:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CBoat(pUpdate->field_1a, MISSION_VEHICLE);
                        break;
                    case VEHICLE_TYPE_CAR:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CAutomobile(pUpdate->field_1a, MISSION_VEHICLE, true);
                        break;
                    case VEHICLE_TYPE_TRAILER:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CTrailer(pUpdate->field_1a, MISSION_VEHICLE);
                        break;
                    case VEHICLE_TYPE_QUADBIKE:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CQuadBike(pUpdate->field_1a, MISSION_VEHICLE);
                        break;
                    case VEHICLE_TYPE_MONSTERTRUCK:
                        VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                        pVehicle = new (VehicleRef)
                            CMonsterTruck(pUpdate->field_1a, MISSION_VEHICLE);
                        break;
                    }
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    if (pVehicle->m_vehicleType == VEHICLE_TYPE_BOAT)
                        ((CBoat *)pVehicle)->m_nBoatFlags.bLockedToXY = false;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                 Interpolation);
            pAddress->field_0 += REPLAY_PACKET_VEHICLE_SIZE;
            break;
        }
        case REPLAY_PACKET_HELI:
        {
            CPacketHeliUpdate *pUpdate = (CPacketHeliUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                    pVehicle = new (VehicleRef)
                        CHeli(pUpdate->field_1a, MISSION_VEHICLE);
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                    Interpolation);
            pAddress->field_0 += REPLAY_PACKET_HELI_SIZE;
            break;
        }
        case REPLAY_PACKET_BIKE:
        {
            CPacketBikeUpdate *pUpdate = (CPacketBikeUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                    pVehicle = new (VehicleRef)
                        CBike(pUpdate->field_1a, MISSION_VEHICLE);
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                    Interpolation);
            pAddress->field_0 += REPLAY_PACKET_BIKE_SIZE;
            break;
        }
        case REPLAY_PACKET_BMX:
        {
            CPacketBmxUpdate *pUpdate = (CPacketBmxUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                    pVehicle = new (VehicleRef)
                        CBmx(pUpdate->field_1a, MISSION_VEHICLE);
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                    Interpolation);
            pAddress->field_0 += REPLAY_PACKET_BMX_SIZE;
            break;
        }
        case REPLAY_PACKET_PLANE:
        {
            CPacketPlaneUpdate *pUpdate = (CPacketPlaneUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                    pVehicle = new (VehicleRef)
                        CPlane(pUpdate->field_1a, MISSION_VEHICLE);
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                    Interpolation);
            pAddress->field_0 += REPLAY_PACKET_PLANE_SIZE;
            break;
        }
        case REPLAY_PACKET_TRAIN:
        {
            CPacketTrainUpdate *pUpdate = (CPacketTrainUpdate *)pPacket;
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]) == NULL)
            {
                if (CStreaming::HasModelLoaded(pUpdate->field_1a))
                {
                    VehicleRef = m_VehiclePoolConversion[pUpdate->field_1] << POOL_INDEX_SHIFT;
                    pVehicle = new (VehicleRef)
                        CTrain(pUpdate->field_1a, MISSION_VEHICLE);
                    pVehicle->SetStatus(STATUS_PLAYER_PLAYBACKFROMBUFFER);
                    pVehicle->m_nVehicleFlags.bUnknown59 = true;
                    pVehicle->m_nFlags.bUsesCollision = false;
                    pUpdate->field_4.DecompressIntoFullMatrix(*pVehicle->m_pMat);
                    pVehicle->m_colour1 = pUpdate->field_2d;
                    pVehicle->m_colour2 = pUpdate->field_2e;
                    CWorld::Add(pVehicle);
                }
                else
                    CStreaming::RequestModel(pUpdate->field_1a, 0);
            }
            if (CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]))
                pUpdate->Extract(CPools::GetVehiclePool().GetSlot(m_VehiclePoolConversion[pUpdate->field_1]),
                                    Interpolation);
            pAddress->field_0 += REPLAY_PACKET_TRAIN_SIZE;
            break;
        }
        case REPLAY_PACKET_NEW_PED:
            DealWithNewPedPacket((CPacketNewPed *)pPacket, false, NULL);
            pAddress->field_0 += REPLAY_PACKET_NEW_PED_SIZE;
            break;
        case REPLAY_PACKET_PED_UPDATE:
            ProcessPedUpdate(CPools::GetPedPool().GetSlot(m_PedPoolConversion[((CPacketPedUpdate *)pPacket)->m_nIndex]), Interpolation, pAddress);
            break;
        case REPLAY_PACKET_CAMERA:
        {
            // FAKEMATCH (#2781): a probe, a dead block folded away with no code. Its terms open more pools of early
            // temporaries, so every late temporary is 160 higher (the GetSlot flag pointer -> tv1621, 1 - Interpolation
            // -> tv2058), and its local and the GetSlot call's inlined body (numbered after case 2's GetSlot opens the
            // locals' third pool, where the probe's terms come before it) keep the $Ts the original's: the second pool
            // at 1152, and only case 18's Extract test in the third (1312). (cpy5, 2026-11-24) 29 terms match; 30 to
            // 32 put the second pool at 1184 (cases 15 to 18 test the other way round), and without the call no term
            // count gives both
            bool bDebug = false;
            if (bDebug)
            {
                int32 Pad0 = pPacket[1] + pPacket[2] + pPacket[3] + pPacket[4] + pPacket[5] + pPacket[6] + pPacket[7] +
                             pPacket[8] + pPacket[9] + pPacket[10] + pPacket[11] + pPacket[12] + pPacket[13] +
                             pPacket[14] + pPacket[15] + pPacket[16] + pPacket[17] + pPacket[18] + pPacket[19] +
                             pPacket[20] + pPacket[21] + pPacket[22] + pPacket[23] + pPacket[24] + pPacket[25] +
                             pPacket[26] + pPacket[27] + pPacket[28] + pPacket[29];
                pVehicle = CPools::GetVehiclePool().GetSlot(VehicleRef);
            }
            // CMatrix::ScaleAll's loop written out, rows 0 to 12 inclusive as the original's `cmp eax, 0Ch; jle`
            // (`i < 16` gives `cmp eax, 10h; jl`); cl 13 can't inline ScaleAll here by its own scores (see above), and
            // the original has no copy of a helper with this body, so the loops were written here.
            // FAKEMATCH (#2781): the camera matrix's rows scaled through CVector's operator*= (an inline whose copy
            // the unit has anyway): its body is numbered with the inlined calls, after case 2's GetSlot, as a forced
            // helper's was, where the same loop written out element by element is numbered ahead of it and puts the
            // second $T pool at 1184 for any probe; it also gives the original's walking pointer. NewMatrix's loop
            // stays element by element, which keeps the original's indexed `[esp + eax * 4 + 4]`
            float OldScale = 1.0f - Interpolation;
            int32 i = 0;
            while (i <= 12)
            {
                *(CVector *)&(&TheCamera.m_cameraMatrix.xx)[i] *= OldScale;
                i += 4;
            }
            CMatrix NewMatrix;
            CopyFromMatrixSerialize(&NewMatrix, ((CPacketCamera *)pPacket)->m_Matrix);  // PC's 32-bit CMatrix (replay.h)
            i = 0;
            while (i <= 12)
            {
                (&NewMatrix.xx)[i + 0] *= Interpolation;
                (&NewMatrix.xx)[i + 1] *= Interpolation;
                (&NewMatrix.xx)[i + 2] *= Interpolation;
                i += 4;
            }
            TheCamera.m_cameraMatrix += NewMatrix;
            RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
            RwFrameGetMatrix(pFrame)->pos.x = TheCamera.m_cameraMatrix.tx;
            RwFrameGetMatrix(pFrame)->pos.y = TheCamera.m_cameraMatrix.ty;
            RwFrameGetMatrix(pFrame)->pos.z = TheCamera.m_cameraMatrix.tz;
            RwFrameGetMatrix(pFrame)->at.x = TheCamera.m_cameraMatrix.xy;
            RwFrameGetMatrix(pFrame)->at.y = TheCamera.m_cameraMatrix.yy;
            RwFrameGetMatrix(pFrame)->at.z = TheCamera.m_cameraMatrix.zy;
            RwFrameGetMatrix(pFrame)->up.x = TheCamera.m_cameraMatrix.xz;
            RwFrameGetMatrix(pFrame)->up.y = TheCamera.m_cameraMatrix.yz;
            RwFrameGetMatrix(pFrame)->up.z = TheCamera.m_cameraMatrix.zz;
            RwFrameGetMatrix(pFrame)->right.x = TheCamera.m_cameraMatrix.xx;
            RwFrameGetMatrix(pFrame)->right.y = TheCamera.m_cameraMatrix.yx;
            RwFrameGetMatrix(pFrame)->right.z = TheCamera.m_cameraMatrix.zx;
            PlaybackCamTargetX = Interpolation * ((CPacketCamera *)pPacket)->m_vecPlayerCoors.x + PlaybackCamTargetX * (1.0f - Interpolation);
            PlaybackCamTargetY = Interpolation * ((CPacketCamera *)pPacket)->m_vecPlayerCoors.y + PlaybackCamTargetY * (1.0f - Interpolation);
            PlaybackCamTargetZ = Interpolation * ((CPacketCamera *)pPacket)->m_vecPlayerCoors.z + PlaybackCamTargetZ * (1.0f - Interpolation);
            bLookAroundCamDisabled = ((CPacketCamera *)pPacket)->m_bInRemoteVehicle != 0;
            pAddress->field_0 += REPLAY_PACKET_CAMERA_SIZE;
            break;
        }
        case REPLAY_PACKET_CLOCK:
            CClock::SetGameClock(((CPacketClock *)pPacket)->m_nHours, ((CPacketClock *)pPacket)->m_nMinutes, 0);
            pAddress->field_0 += REPLAY_PACKET_CLOCK_SIZE;
            break;
        case REPLAY_PACKET_WEATHER:
            CWeather::OldWeatherType = ((CPacketWeather *)pPacket)->m_nOldWeatherType;
            CWeather::NewWeatherType = ((CPacketWeather *)pPacket)->m_nNewWeatherType;
            CWeather::InterpolationValue = ((CPacketWeather *)pPacket)->m_fInterpolationValue;
            pAddress->field_0 += REPLAY_PACKET_WEATHER_SIZE;
            break;
        case REPLAY_PACKET_TIMER:
            if (pTimeAdvanced)
                *pTimeAdvanced = ((CPacketTimer *)pPacket)->m_nTimeInMilliseconds;
            CTimer::m_snTimeInMilliseconds = ((CPacketTimer *)pPacket)->m_nTimeInMilliseconds;
            pAddress->field_0 += REPLAY_PACKET_TIMER_SIZE;
            break;
        case REPLAY_PACKET_BULLET_TRACE:
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].bIsUsed = true;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].Start.x = ((CPacketBulletTrace *)pPacket)->m_vecStart.x;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].Start.y = ((CPacketBulletTrace *)pPacket)->m_vecStart.y;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].Start.z = ((CPacketBulletTrace *)pPacket)->m_vecStart.z;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].End.x = ((CPacketBulletTrace *)pPacket)->m_vecEnd.x;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].End.y = ((CPacketBulletTrace *)pPacket)->m_vecEnd.y;
            CBulletTraces::aTraces[((CPacketBulletTrace *)pPacket)->m_nIndex].End.z = ((CPacketBulletTrace *)pPacket)->m_vecEnd.z;
            pAddress->field_0 += REPLAY_PACKET_BULLET_TRACE_SIZE;
            break;
        case REPLAY_PACKET_MISC:
            TheCamera.m_uiCamShakeStart = ((CPacketMisc *)pPacket)->m_nCamShakeStart;
            TheCamera.m_fCamShakeForce = ((CPacketMisc *)pPacket)->m_fCamShakeForce;
            CSpecialFX::bVideoCam = ((CPacketMisc *)pPacket)->m_nFlags & REPLAY_MISC_FLAG_VIDEO_CAM;
            CSpecialFX::bLiftCam = (((CPacketMisc *)pPacket)->m_nFlags >> 1) & 1;
            CGame::currArea = ((CPacketMisc *)pPacket)->m_nCurrArea;
            pAddress->field_0 += REPLAY_PACKET_MISC_SIZE;
            break;
        case REPLAY_PACKET_DELETED_PED:
        {
            int32 Index = m_PedPoolConversion[((CPacketDeletedPed *)pPacket)->m_nIndex];
            if (Index >= 0)
            {
                CPed *pPed = CPools::GetPedPool().GetSlot(Index);
                if (pPed)
                {
                    CWorld::Remove(pPed);
                    delete pPed;
                }
            }
            pAddress->field_0 += REPLAY_PACKET_DELETED_PED_SIZE;
            break;
        }
        case REPLAY_PACKET_DELETED_VEHICLE:
        {
            int32 Index = m_VehiclePoolConversion[((CPacketDeletedVehicle *)pPacket)->m_nIndex];
            if (Index >= 0)
            {
                pVehicle = CPools::GetVehiclePool().GetSlot(Index);
                if (pVehicle)
                {
                    CWorld::Remove(pVehicle);
                    delete pVehicle;
                }
            }
            pAddress->field_0 += REPLAY_PACKET_DELETED_VEHICLE_SIZE;
            break;
        }
        case REPLAY_PACKET_PLAYER_CLOTHES:
            pAddress->field_0 += REPLAY_PACKET_PLAYER_CLOTHES_SIZE;
            break;
        case REPLAY_PACKET_END_OF_FRAME:
            pAddress->field_0 += REPLAY_PACKET_END_OF_FRAME_SIZE;
            break;
        case REPLAY_PACKET_END:
            if (aBufferStates[pAddress->field_8] == REPLAY_BUFFER_RECORDING)
            {
                FinishPlayback();
                return true;
            }
            pAddress->field_8 = (pAddress->field_8 + 1) % REPLAY_NUM_BUFFERS;
            pAddress->field_0 = 0;
            pAddress->field_4 = Buffers[pAddress->field_8];
            break;
        }
    }
    pAddress->field_0 += REPLAY_PACKET_END_OF_FRAME_SIZE;
    SetUpReplayCamera();
    return false;
}
