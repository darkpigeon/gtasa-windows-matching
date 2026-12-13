// Partial: declarations are added as decompiled units need them.
// Android's replay.cpp has no code and no CReplay in its debug info, so everything here is from this binary. Only the
// names its labels give are used: CReplay's members, CAddressInReplayBuffer, CPacketVehicleUpdate, CPacketNewPed and
// CPacketPlayerClothes. Members nothing names are field_<offset> here; the other packets' classes are
// named from their use (#3299). Packets are told apart by their first byte.
#pragma once

#include "../Core/dma.h"
#include "../Core/player.h"
#include "../Core/Pools.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"
#include "../Core/Arch64Serialize.h"

class CPed;
class CVehicle;

// The numbers left bare in this header (#4452): the packets' paddings, a vector's 3 and a car's 4 wheels (DamageMgr.h's
// MAX_WHEELS), and CPacketPlayerClothes' 10 model and 18 texture keys (clothes.h's CLOTHES_MAX_MODELS and
// CLOTHES_MAX_TEXTURES); this header includes neither

// 0xc bytes: CReplay::Record at 97fb70 is one, and the one at 97fb64 is what playback reads (CreatePlayerPed reads its
// byte at 8, TriggerPlayback sets all three)
class CAddressInReplayBuffer
{
public:
    uint32 field_0;  // 0x0: the offset into the buffer
    uint8 *field_4;  // 0x4: the buffer
    uint8 field_8;  // 0x8: the buffer's index
};

// 0x34 bytes (CReplay::FindSizeOfPacket's size for type 1, and the derived packets' members start there). What each
// member holds is from Fill, which fills one from a vehicle, and Extract, which puts it back.
class CPacketVehicleUpdate
{
public:
    uint8 field_0;  // 0x0: the packet type
    uint8 field_1;  // 0x1: the vehicle's index in the vehicle pool
    uint8 field_2;  // 0x2: m_nHealth / 4
    uint8 field_3;  // 0x3: m_fGasPedal * 100
    CCompressedMatrixNotAligned field_4;  // 0x4: the vehicle's matrix
    int8 field_18[2];  // 0x18: an automobile's Door[2] and Door[3]'s m_fAngle
    Int16 field_1a;  // 0x1a: the model index (StreamAllNecessaryCarsAndPeds)
    uint32 field_1c;  // 0x1c: an automobile's Damage.m_Panels
    int8 field_20[3];  // 0x20: m_vecMoveSpeed
    int8 field_23;  // 0x23: m_fSteerAngle, or GunOrientation for model 432
    int8 field_24[4];  // 0x24: an automobile's m_aWheelRatios
    int8 field_28[4];  // 0x28: an automobile's m_aWheelPitchAngles
    uint8 field_2c;  // 0x2c: an automobile's missing doors, a bit each
    uint8 field_2d;  // 0x2d: m_colour1
    uint8 field_2e;  // 0x2e: m_colour2
    uint8 field_2f_0 : 1;  // 0x2f: bRenderScorched
    uint8 field_2f_1 : 1;  // bIsVisible
    uint8 field_2f_2 : 1;  // bTunnel
    uint8 field_2f_3 : 1;  // bTunnelTransition
    uint8 field_30;  // 0x30: m_vehicleType
    uint8 _pad31[0x3];

    // real name unknown: named from what it does, after Extract, which puts it back (was sub_45b730)
    void Fill(CVehicle *pVehicle, uint8 Index);
    void Extract(CVehicle *pVehicle, float Interpolation);
    // The car packet is this class alone; the other vehicle types' packets are classes derived from it (below)
    // real name unknown: named from what it does for a car (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45BF70)
    void FillCar(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a car (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45BF80)
    void ExtractCar(CVehicle *pVehicle, float Interpolation);
};

// The packet types this binary's labels don't name, each a class of its own (#1062). Real names unknown: the classes and
// their members are named from their use in RecordThisFrame, which writes them, and PlayBackThisFrameInterpolation,
// which reads them (they were reached by offset). FindSizeOfPacket gives their sizes.

// real name unknown: named from its use (was packet type 2, 0x38 bytes): the ride animation's angles after the vehicle's
class CPacketBikeUpdate : public CPacketVehicleUpdate
{
public:
    int8 m_nLeanAngle;  // 0x34: m_fLeanAngle * 50
    int8 m_nBarSteerAngle;  // 0x35: m_fBarSteerAngle * 50
    uint8 _pad36[2];

    // real name unknown: named from what it does for a bike (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45c070)
    void Fill(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a bike (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45c0d0)
    void Extract(CVehicle *pVehicle, float Interpolation);
};

// real name unknown: named from its use (was packet type 15, 0x38 bytes): the ride animation's angles after the vehicle's
class CPacketBmxUpdate : public CPacketVehicleUpdate
{
public:
    int8 m_nLeanAngle;  // 0x34: m_fLeanAngle * 50
    int8 m_nBarSteerAngle;  // 0x35: m_fBarSteerAngle * 50
    uint8 _pad36[2];

    // real name unknown: named from what it does for a BMX (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45bf90)
    void Fill(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a BMX (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45bff0)
    void Extract(CVehicle *pVehicle, float Interpolation);
};

// real name unknown: named from its use (was packet type 16, 0x38 bytes)
class CPacketHeliUpdate : public CPacketVehicleUpdate
{
public:
    float m_fWheelAngularVelocity;  // 0x34: CHeli's m_aWheelAngularVelocity[1]

    // real name unknown: named from what it does for a heli (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45C1B0)
    void Fill(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a heli (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45C1E0)
    void Extract(CVehicle *pVehicle, float Interpolation);
};

// real name unknown: named from its use (was packet type 17, 0x3c bytes)
class CPacketPlaneUpdate : public CPacketVehicleUpdate
{
public:
    float m_fEngineSpeed;  // 0x34
    float m_fPropellerAngle;  // 0x38

    // real name unknown: named from what it does for a plane (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45C150)
    void Fill(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a plane (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45C180)
    void Extract(CVehicle *pVehicle, float Interpolation);
};

// real name unknown: named from its use (was packet type 18, 0x4c bytes)
class CPacketTrainUpdate : public CPacketVehicleUpdate
{
public:
    float m_fLinearSpeed;  // 0x34
    float m_fPositionOnTrack;  // 0x38
    float m_fOffsetFromLeader;  // 0x3c
    uint32 m_nLinkedToForward;  // 0x40: the linked train's index in the vehicle pool plus one, or 0
    uint32 m_nLinkedToBackward;  // 0x44: as m_nLinkedToForward
    uint8 m_nTrainType;  // 0x48
    uint8 _pad49[3];

    // real name unknown: named from what it does for a train (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45cd10)
    void Fill(CVehicle *pVehicle, uint8 Index);
    // real name unknown: named from what it does for a train (RecordThisFrame's dispatch; each Extract is its Fill's neighbour) (was sub_45cdb0)
    void Extract(CVehicle *pVehicle, float Interpolation);
};

// real name unknown: named from its use in StorePedAnimations and RestorePedAnimations (was offset 4 of the ped update
// packet): for the main, second and partial animations, the id, the current time, the speed and the group, and the
// blend amount of the second and partial ones
class CStoredAnimationState
{
public:
    uint16 m_nAnimId;  // 0x0
    uint8 m_nTime;  // 0x2: the current time * 63.75
    uint8 m_nSpeed;  // 0x3: the speed * 85
    uint8 m_nGroupId;  // 0x4
    uint8 _pad5;
    uint16 m_nSecondAnimId;  // 0x6
    uint8 m_nSecondTime;  // 0x8
    uint8 m_nSecondSpeed;  // 0x9
    uint8 m_nSecondBlend;  // 0xa: the blend amount * 127.5
    uint8 m_nSecondGroupId;  // 0xb
    uint16 m_nPartialAnimId;  // 0xc
    uint8 m_nPartialTime;  // 0xe
    uint8 m_nPartialSpeed;  // 0xf
    uint8 m_nPartialBlend;  // 0x10
    uint8 m_nPartialGroupId;  // 0x11
};

// real name unknown: named from its use in StorePedUpdatePacket and CReplay::ProcessPedUpdate (was packet type 4, 0x34
// bytes)
class CPacketPedUpdate
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 m_nIndex;  // 0x1: the ped's index in the ped pool
    int8 m_nHeading;  // 0x2: m_fCurrentHeading * 40.764328
    uint8 m_nVehicleIndex;  // 0x3: the ped's vehicle's index in the vehicle pool plus one, or 0
    CStoredAnimationState m_AnimState;  // 0x4
    uint8 _pad16[2];
    CCompressedMatrixNotAligned m_Matrix;  // 0x18
    Int16 m_nWeaponModel;  // 0x2c: WeaponModelInHand
    Int16 m_nMotionAnimGroup;  // 0x2e
    uint8 m_nLighting;  // 0x30: m_lightingFromCollision * 100
    uint8 m_nFlags;  // 0x31: bIsVisible, bTunnel and bTunnelTransition, a bit each
    uint8 _pad32[2];
};

// real name unknown: named from its use (was packet type 5, 0x58 bytes): the camera's matrix and what it looks at
class CPacketCamera
{
public:
    uint8 m_nType;  // 0x0: the packet type
    bool8 m_bInRemoteVehicle;  // 0x1: the player's in a remote-controlled vehicle (turns the look-around camera off)
    uint8 _pad2[2];
    // the ports' (#4421): PC's 32-bit CMatrix (Arch64Serialize.h). With 64-bit pointers a CMatrix is 0x50 bytes and
    // 8-aligned, which put m_vecPlayerCoors at 0x58, past the packet's REPLAY_PACKET_CAMERA_SIZE: the clock and weather
    // packets recorded after it overwrote it, so the replay's camera looked at a point made of their bytes and
    // TriggerPlayback loaded the scene around it
    CMatrixSerialize m_Matrix;
    CVector m_vecPlayerCoors;  // 0x4c: the player's position, which the replay camera looks at
};

// real name unknown: named from its use (was packet type 6, 4 bytes)
class CPacketClock
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 m_nHours;  // 0x1
    uint8 m_nMinutes;  // 0x2
    uint8 _pad3;
};

// real name unknown: named from its use (was packet type 7, 8 bytes)
class CPacketWeather
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 m_nOldWeatherType;  // 0x1
    uint8 m_nNewWeatherType;  // 0x2
    uint8 _pad3;
    float m_fInterpolationValue;  // 0x4
};

// real name unknown: named from its use (was packet type 9, 8 bytes)
class CPacketTimer
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 _pad1[3];
    uint32 m_nTimeInMilliseconds;  // 0x4
};

// real name unknown: named from its use (was packet type 10, 0x1c bytes): one of CBulletTraces::aTraces
class CPacketBulletTrace
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 _pad1[2];
    uint8 m_nIndex;  // 0x3: the trace's index in CBulletTraces::aTraces
    CVector m_vecStart;  // 0x4
    CVector m_vecEnd;  // 0x10
};

// real name unknown: named from its use (was packet type 12, 0x10 bytes): the camera shake, the video and lift cameras
// and the area
class CPacketMisc
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 _pad1[3];
    uint32 m_nCamShakeStart;  // 0x4
    float m_fCamShakeForce;  // 0x8
    uint8 m_nCurrArea;  // 0xc
    uint8 m_nFlags;  // 0xd: CSpecialFX's bVideoCam and bLiftCam, a bit each
    uint8 _padE[2];
};

// real name unknown: named from its use (was packet type 13, 4 bytes)
class CPacketDeletedVehicle
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 _pad1;
    Int16 m_nIndex;  // 0x2: the vehicle's index in the vehicle pool
};

// real name unknown: named from its use (was packet type 14, 4 bytes)
class CPacketDeletedPed
{
public:
    uint8 m_nType;  // 0x0: the packet type
    uint8 _pad1;
    Int16 m_nIndex;  // 0x2: the ped's index in the ped pool
};

// 8 bytes, type 3
class CPacketNewPed
{
public:
    uint8 field_0;  // 0x0: the packet type
    uint8 field_1;  // 0x1: the ped's index in the ped pool
    Int16 field_2;  // 0x2: the model index (StreamAllNecessaryCarsAndPeds)
    uint8 field_4;  // 0x4: the ped type, 0 for the player
    uint8 _pad5[0x3];
};

// 0x78 bytes, type 19: the player's clothes, as StorePlayerClothes fills it from a CPedClothesDesc and RestorePlayerClothes puts it back
class CPacketPlayerClothes
{
public:
    uint8 field_0;  // 0x0: the packet type
    uint8 _pad1[0x3];
    uint32 field_4[10];  // 0x4: the model keys
    uint32 field_2c[18];  // 0x2c: the texture keys
    Int16 field_74;  // 0x74: the fat stat
    Int16 field_76;  // 0x76: the strength stat
};

// real names unknown: named from their use in CReplay::Update, SaveReplayToHD and GoToNextBlock (were 8, 100000, and
// CReplay::Mode's 0 and 1)
#define REPLAY_NUM_BUFFERS 8
#define REPLAY_BUFFER_SIZE 100000
#define REPLAY_MODE_RECORD 0
#define REPLAY_MODE_PLAYBACK 1

// the packet types, each packet's first byte (FindSizeOfPacket's cases). Real names unknown: named from what
// RecordThisFrame writes and PlayBackThisFrameInterpolation reads
#define REPLAY_PACKET_END 0  // real name unknown: the end of the packets in a buffer
#define REPLAY_PACKET_VEHICLE 1  // real name unknown: CPacketVehicleUpdate alone (cars, quads, boats, trailers...)
#define REPLAY_PACKET_BIKE 2  // real name unknown: CPacketBikeUpdate
#define REPLAY_PACKET_NEW_PED 3  // real name unknown: CPacketNewPed
#define REPLAY_PACKET_PED_UPDATE 4  // real name unknown: CPacketPedUpdate
#define REPLAY_PACKET_CAMERA 5  // real name unknown: CPacketCamera
#define REPLAY_PACKET_CLOCK 6  // real name unknown: CPacketClock
#define REPLAY_PACKET_WEATHER 7  // real name unknown: CPacketWeather
#define REPLAY_PACKET_END_OF_FRAME 8  // real name unknown: the end of a recorded frame
#define REPLAY_PACKET_TIMER 9  // real name unknown: CPacketTimer
#define REPLAY_PACKET_BULLET_TRACE 10  // real name unknown: CPacketBulletTrace
#define REPLAY_PACKET_UNUSED 11  // real name unknown: only FindSizeOfPacket knows it, nothing writes or reads it
#define REPLAY_PACKET_MISC 12  // real name unknown: CPacketMisc
#define REPLAY_PACKET_DELETED_VEHICLE 13  // real name unknown: CPacketDeletedVehicle
#define REPLAY_PACKET_DELETED_PED 14  // real name unknown: CPacketDeletedPed
#define REPLAY_PACKET_BMX 15  // real name unknown: CPacketBmxUpdate
#define REPLAY_PACKET_HELI 16  // real name unknown: CPacketHeliUpdate
#define REPLAY_PACKET_PLANE 17  // real name unknown: CPacketPlaneUpdate
#define REPLAY_PACKET_TRAIN 18  // real name unknown: CPacketTrainUpdate
#define REPLAY_PACKET_PLAYER_CLOTHES 19  // real name unknown: CPacketPlayerClothes

// the packets' sizes in bytes, as FindSizeOfPacket gives them and the recording and playback step over them.
// Real names unknown
#define REPLAY_PACKET_END_SIZE 0x4  // real name unknown
#define REPLAY_PACKET_VEHICLE_SIZE 0x34  // real name unknown
#define REPLAY_PACKET_BIKE_SIZE 0x38  // real name unknown
#define REPLAY_PACKET_NEW_PED_SIZE 0x8  // real name unknown
#define REPLAY_PACKET_PED_UPDATE_SIZE 0x34  // real name unknown
#define REPLAY_PACKET_CAMERA_SIZE 0x58  // real name unknown
#define REPLAY_PACKET_CLOCK_SIZE 0x4  // real name unknown
#define REPLAY_PACKET_WEATHER_SIZE 0x8  // real name unknown
#define REPLAY_PACKET_END_OF_FRAME_SIZE 0x4  // real name unknown
#define REPLAY_PACKET_TIMER_SIZE 0x8  // real name unknown
#define REPLAY_PACKET_BULLET_TRACE_SIZE 0x1c  // real name unknown
#define REPLAY_PACKET_UNUSED_SIZE 0x14  // real name unknown
#define REPLAY_PACKET_MISC_SIZE 0x10  // real name unknown
#define REPLAY_PACKET_DELETED_VEHICLE_SIZE 0x4  // real name unknown
#define REPLAY_PACKET_DELETED_PED_SIZE 0x4  // real name unknown
#define REPLAY_PACKET_BMX_SIZE 0x38  // real name unknown
#define REPLAY_PACKET_HELI_SIZE 0x38  // real name unknown
#define REPLAY_PACKET_PLANE_SIZE 0x3c  // real name unknown
#define REPLAY_PACKET_TRAIN_SIZE 0x4c  // real name unknown
#define REPLAY_PACKET_PLAYER_CLOTHES_SIZE 0x78  // real name unknown

// the ports (#4421): each packet's class fills exactly the bytes the recording and playback step over, whatever the
// pointers' size
static_assert(sizeof(CPacketVehicleUpdate) == REPLAY_PACKET_VEHICLE_SIZE, "the vehicle packet's size");
static_assert(sizeof(CPacketBikeUpdate) == REPLAY_PACKET_BIKE_SIZE, "the bike packet's size");
static_assert(sizeof(CPacketBmxUpdate) == REPLAY_PACKET_BMX_SIZE, "the BMX packet's size");
static_assert(sizeof(CPacketHeliUpdate) == REPLAY_PACKET_HELI_SIZE, "the helicopter packet's size");
static_assert(sizeof(CPacketPlaneUpdate) == REPLAY_PACKET_PLANE_SIZE, "the plane packet's size");
static_assert(sizeof(CPacketTrainUpdate) == REPLAY_PACKET_TRAIN_SIZE, "the train packet's size");
static_assert(sizeof(CPacketNewPed) == REPLAY_PACKET_NEW_PED_SIZE, "the new ped packet's size");
static_assert(sizeof(CPacketPedUpdate) == REPLAY_PACKET_PED_UPDATE_SIZE, "the ped packet's size");
static_assert(sizeof(CPacketCamera) == REPLAY_PACKET_CAMERA_SIZE, "the camera packet's size");
static_assert(sizeof(CPacketClock) == REPLAY_PACKET_CLOCK_SIZE, "the clock packet's size");
static_assert(sizeof(CPacketWeather) == REPLAY_PACKET_WEATHER_SIZE, "the weather packet's size");
static_assert(sizeof(CPacketTimer) == REPLAY_PACKET_TIMER_SIZE, "the timer packet's size");
static_assert(sizeof(CPacketBulletTrace) == REPLAY_PACKET_BULLET_TRACE_SIZE, "the bullet trace packet's size");
static_assert(sizeof(CPacketMisc) == REPLAY_PACKET_MISC_SIZE, "the misc packet's size");
static_assert(sizeof(CPacketDeletedVehicle) == REPLAY_PACKET_DELETED_VEHICLE_SIZE, "the deleted vehicle packet's size");
static_assert(sizeof(CPacketDeletedPed) == REPLAY_PACKET_DELETED_PED_SIZE, "the deleted ped packet's size");
static_assert(sizeof(CPacketPlayerClothes) == REPLAY_PACKET_PLAYER_CLOTHES_SIZE, "the player clothes packet's size");

// RecordThisFrame's room: what it counts before the vehicles', peds' and traces' packets, what it adds when it checks
// the buffer, and the bytes it keeps free at a buffer's end (RecordVehicleDeleted and RecordPedDeleted keep them too)
#define REPLAY_FRAME_BASE_SIZE 0x74  // real name unknown
#define REPLAY_FRAME_EXTRA_SIZE 0x14  // real name unknown
#define REPLAY_BUFFER_SPARE 16  // real name unknown

// the bits of the ped update packet's m_nFlags, of the misc packet's m_nFlags, and of the vehicle packet's missing
// doors (field_2c, a bit per door from the bonnet to the rear right door). Real names unknown
#define REPLAY_PED_FLAG_VISIBLE 1  // real name unknown: bIsVisible
#define REPLAY_PED_FLAG_TUNNEL 2  // real name unknown: bTunnel
#define REPLAY_PED_FLAG_TUNNEL_TRANSITION 4  // real name unknown: bTunnelTransition
#define REPLAY_MISC_FLAG_VIDEO_CAM 1  // real name unknown: CSpecialFX::bVideoCam
#define REPLAY_MISC_FLAG_LIFT_CAM 2  // real name unknown: CSpecialFX::bLiftCam
#define REPLAY_MISSING_BONNET 1  // real name unknown
#define REPLAY_MISSING_BOOT 2  // real name unknown
#define REPLAY_MISSING_FRONT_LEFT_DOOR 4  // real name unknown
#define REPLAY_MISSING_FRONT_RIGHT_DOOR 8  // real name unknown
#define REPLAY_MISSING_REAR_LEFT_DOOR 0x10  // real name unknown
#define REPLAY_MISSING_REAR_RIGHT_DOOR 0x20  // real name unknown

// how the packets squeeze values into bytes: the range kept, the factor that packs a value and the one that unpacks
// it (StorePedAnimations and RestorePedAnimations, the vehicle packets' Fill and Extract, the ped update packet).
// Real names unknown
#define REPLAY_ANIM_TIME_MAX 4.0f  // real name unknown
#define REPLAY_ANIM_TIME_PACK 63.75f  // real name unknown
#define REPLAY_ANIM_TIME_UNPACK 0.015686275f  // real name unknown
#define REPLAY_ANIM_SPEED_MAX 3.0f  // real name unknown
#define REPLAY_ANIM_SPEED_PACK 85.0f  // real name unknown
#define REPLAY_ANIM_SPEED_UNPACK 0.011764706f  // real name unknown
#define REPLAY_ANIM_SPEED_PACKED_NORMAL 85  // real name unknown: a speed of 1 packed, kept when there's no animation
#define REPLAY_ANIM_BLEND_MAX 2.0f  // real name unknown
#define REPLAY_ANIM_BLEND_PACK 127.5f  // real name unknown
#define REPLAY_ANIM_BLEND_UNPACK 0.007843138f  // real name unknown
#define REPLAY_ANGLE_PACK 40.764328f  // real name unknown: a heading or angle in radians to a signed byte (128 / pi)
#define REPLAY_ANGLE_UNPACK 0.02453125f  // real name unknown
#define REPLAY_DOOR_ANGLE_PACK 20.222929f  // real name unknown
#define REPLAY_DOOR_ANGLE_UNPACK 0.04944882f  // real name unknown
#define REPLAY_STEER_PACK 50.0f  // real name unknown: m_fSteerAngle
#define REPLAY_STEER_UNPACK 0.02f  // real name unknown
#define REPLAY_WHEEL_RATIO_PACK 50.0f  // real name unknown: an automobile's m_aWheelRatios
#define REPLAY_WHEEL_RATIO_UNPACK 0.02f  // real name unknown
#define REPLAY_LEAN_PACK 50.0f  // real name unknown: the ride animation's lean and bar steer angles
#define REPLAY_LEAN_UNPACK 0.02f  // real name unknown
#define REPLAY_MOVE_SPEED_MAX 4.0f  // real name unknown
#define REPLAY_MOVE_SPEED_PACK 8000.0f  // real name unknown
#define REPLAY_MOVE_SPEED_UNPACK 0.000125f  // real name unknown
#define REPLAY_VEHICLE_HEALTH_PACK 0.25f  // real name unknown
#define REPLAY_VEHICLE_HEALTH_UNPACK 4  // real name unknown
#define REPLAY_GAS_PEDAL_PACK 100.0f  // real name unknown
#define REPLAY_GAS_PEDAL_UNPACK 0.01f  // real name unknown
#define REPLAY_LIGHTING_PACK 100.0f  // real name unknown: a ped's m_lightingFromCollision
#define REPLAY_LIGHTING_UNPACK 0.01f  // real name unknown

// TriggerPlayback's camera modes (SetUpReplayCamera): the recorded camera, looking straight down from above the point
// the replay camera looks at, or looking at it from TriggerPlayback's coordinates. Real names unknown
#define REPLAY_CAM_MODE_RECORDED 0  // real name unknown
#define REPLAY_CAM_MODE_TOP_DOWN 1  // real name unknown
#define REPLAY_CAM_MODE_FIXED 2  // real name unknown
#define REPLAY_TOP_DOWN_CAM_HEIGHT 15.0f  // real name unknown

// ProcessLookAroundCam's mouse look: the mouse's scale and dead zone, the distance and pitch limits, the frames it
// stays on after the mouse stops, the zoom speed, the step back from a wall it hits and the near clip plane.
// Real names unknown
#define REPLAY_LOOK_AROUND_MOUSE_SCALE 0.005f  // real name unknown
#define REPLAY_LOOK_AROUND_MOUSE_THRESHOLD 0.01f  // real name unknown
#define REPLAY_LOOK_AROUND_MAX_DIST 15.0f  // real name unknown
#define REPLAY_LOOK_AROUND_MIN_DIST 3.0f  // real name unknown
#define REPLAY_LOOK_AROUND_FRAMES 60  // real name unknown
// the time step of PC's 25 fps frame, what REPLAY_LOOK_AROUND_FRAMES' frames are counted in (#4956)
#define REPLAY_LOOK_AROUND_FRAME_TIME_STEP 2.0f
#define REPLAY_LOOK_AROUND_ZOOM_SCALE 2.0f  // real name unknown
#define REPLAY_LOOK_AROUND_MIN_PITCH 0.1f  // real name unknown
#define REPLAY_LOOK_AROUND_MAX_PITCH 1.5f  // real name unknown
#define REPLAY_WALL_STEP 0.25f  // real name unknown: the look-around camera's step back from a wall it hits
#define REPLAY_NEAR_CLIP_PLANE 0.5f  // real name unknown

// the rest: Update's time between recorded frames (ms), Display's flashing "REPLAY" (the frame counter's bit that
// flashes it, its scale, its centre size's margin and the screen fractions it's printed at), TriggerPlayback's and
// FinishPlayback's fades (seconds), the field of view and the radius of the temporary objects cleared, and replay.rep's
// header length. Real names unknown
#define REPLAY_RECORD_INTERVAL 26  // real name unknown
#define REPLAY_TEXT_FLASH_BIT 0x20  // real name unknown
#define REPLAY_TEXT_SCALE 1.5f  // real name unknown
#define REPLAY_TEXT_MARGIN 20  // real name unknown
#define REPLAY_TEXT_X_DIVISOR 10  // real name unknown
#define REPLAY_TEXT_Y_DIVISOR 15  // real name unknown
#define REPLAY_START_FADE_TIME 1.5f  // real name unknown
#define REPLAY_FINISH_FADE_TIME 1.0f  // real name unknown
#define REPLAY_FOV 70.0f  // real name unknown
#define REPLAY_TEMP_OBJECT_CLEAR_RADIUS 999999.9f  // real name unknown
#define REPLAY_FILE_HEADER_SIZE 8  // real name unknown: "GtaSA29" and its terminator

class CReplay
{
public:
    static uint8 Mode;  // REPLAY_MODE_RECORD or REPLAY_MODE_PLAYBACK
    // real name unknown: named from its use in streaming.cpp, whose copy is the only one in the binary (was sub_4073E0)
    static bool IsPlayingBack() { return Mode == REPLAY_MODE_PLAYBACK; }
    static bool bReplayEnabled;
    static bool bAllowLookAroundCam;
    static bool bPlayingBackFromFile;
    static uint8 *pStoredCam;
    static CAddressInReplayBuffer Record;
    // The ports (#4427): 4-aligned, as the packets are. They're read and written in place through their classes
    // (floats and 32-bit members, 4-byte alignment), at offsets that are multiples of 4, but a uint8 array asks for no
    // alignment: the i386 port's linker put it at an odd address, so every packet access was misaligned (undefined
    // behaviour; UBSan's alignment check reported 416 sites in replay.cpp). The packets' bytes are unchanged
#ifdef PLATFORM_PSP
    // the PSP has no replays (Update, the triggers and the recording of deletions return at once; 781 KB): the buffers
    // keep their end packets only, the one byte each Init and EmptyReplayBuffer write
    static __declspec(align(4)) uint8 Buffers[REPLAY_NUM_BUFFERS][4];
#else
    static __declspec(align(4)) uint8 Buffers[REPLAY_NUM_BUFFERS][REPLAY_BUFFER_SIZE];
#endif
    static CPlayerInfo PlayerInfo;
    static int32 m_PedPoolConversion[NUM_PEDS];
    static int32 m_VehiclePoolConversion[NUM_VEHICLES];

    static void Init();
    static void DisableReplays();
    static void EnableReplays();
    static void Update();
    static void Display();
    static void RecordThisFrame();
    static void RecordVehicleDeleted(CVehicle *pVehicle);
    static void RecordPedDeleted(CPed *pPed);
    static void GoToNextBlock();
    static void MarkEverythingAsNew();
    static void EmptyReplayBuffer();
    static void SaveReplayToHD();
    static void TriggerPlayback(uint8 CamMode, float CamX, float CamY, float CamZ, bool bDontLoadScene);
    static void FinishPlayback();
    static void PlayBackThisFrame();
    static bool PlayBackThisFrameInterpolation(CAddressInReplayBuffer *pAddress, float Interpolation,
                                               uint32 *pTimeAdvanced);
    static bool FastForwardToTime(uint32 Time);
    static uint32 FindSizeOfPacket(uint8 Type);
    static void StoreStuffInMem();
    static void RestoreStuffFromMem();
    static void StorePlayerInfoVariables();
    static void RestorePlayerInfoVariables();
    static void EmptyPedsAndVehiclePools_NoDestructors();
    static void InitialisePoolConversionTables();
    static void InitialisePedPoolConversionTable();
    static void InitialiseVehiclePoolConversionTable();
    static bool IsThisPedUsedInRecording(int32 Index);
    static bool IsThisVehicleUsedInRecording(int32 Index);
    static void StreamAllNecessaryCarsAndPeds();
    static CPed *CreatePlayerPed();
    static int32 NumberFramesAvailableToPlay();
    static void FindFirstFocusCoordinate(CVector *pCoors);
    static void ProcessLookAroundCam();
    static void ProcessPedUpdate(CPed *pPed, float Interpolation, CAddressInReplayBuffer *pAddress);
    static CPed *DealWithNewPedPacket(CPacketNewPed *pPacket, bool bPlayer, CPacketPlayerClothes *pClothes);
};

void PlayReplayFromHD();
bool8 replayNotInProgress();
