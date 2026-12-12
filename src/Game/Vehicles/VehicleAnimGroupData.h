// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

#include <string.h>

// CVehicleAnimGroup::m_specialFlags' bits, named from the accessors that test them (whose polarity is unconfirmed). Real
// names unknown: Android has the literals
#define VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_OUT 0x1  // real name unknown
#define VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_IN 0x2  // real name unknown
#define VAG_SPECIAL_KART_DRIVE_ANIMS 0x4  // real name unknown
#define VAG_SPECIAL_TRUCK_DRIVE_ANIMS 0x8  // real name unknown
#define VAG_SPECIAL_LOCKED_DOOR 0x20  // real name unknown
#define VAG_SPECIAL_NO_OPEN_DOOR_BEFORE_GETTING_IN 0x40  // real name unknown

// CVehicleAnimGroupData::m_vehicleAnimGroups' size. Real name unknown: Android has the literal
#define NUM_VEHICLE_ANIM_GROUPS 30  // real name unknown

// the vehicle animations' types, CVehicleAnimGroup::GetGroup's compressed indices: libGTASA's DWARF names them in the
// enum eVehicleAnimTypes (AnimManagerData.h), its GETIN types' doubled TYPE_ and all; #defines here, as the rest of
// #4452's names
#define ANIM_VEH_TYPE_ALIGN 0
#define ANIM_VEH_TYPE_OPEN_OUTSIDE_FRONT 1
#define ANIM_VEH_TYPE_OPEN_OUTSIDE_REAR 2
#define ANIM_VEH_TYPE_TYPE_GETIN_FRONT 3
#define ANIM_VEH_TYPE_TYPE_GETIN_REAR 4
#define ANIM_VEH_TYPE_PULLOUT 5
#define ANIM_VEH_TYPE_CLOSE_INSIDE_FRONT 6
#define ANIM_VEH_TYPE_CLOSE_INSIDE_REAR 7
#define ANIM_VEH_TYPE_SHUFFLE 8
#define ANIM_VEH_TYPE_GETOUT_FRONT 9
#define ANIM_VEH_TYPE_GETOUT_REAR 10
#define ANIM_VEH_TYPE_JACKED 11
#define ANIM_VEH_TYPE_CLOSE_OUTSIDE_FRONT 12
#define ANIM_VEH_TYPE_CLOSE_OUTSIDE_REAR 13
#define ANIM_VEH_TYPE_JUMPOUT 14
#define ANIM_VEH_TYPE_CLOSE_DOOR_ROLLING 15
#define ANIM_VEH_TYPE_FALL_OUT 16
#define ANIM_VEH_TYPE_OPEN_OUTSIDE_LOCKED 17

class CVehicleAnimGroup
{
public:
    // m_criticalBlendTimes' indices (the DWARF's anonymous enum, VehicleAnimGroupData.h:22)
    enum
    {
        GET_IN,
        JUMP_OUT,
        GET_OUT,
        JACKED_OUT,
        FALL_OUT,
        MAX_INOUT,
    };

    // the door offsets' indices (anonymous in the DWARF, VehicleAnimGroupData.h:41)
    enum
    {
        ANIM_OFFSET_GET_IN_FRONT_DOOR,
        ANIM_OFFSET_GET_IN_REAR_DOOR,
        ANIM_OFFSET_GET_IN_WINDOW,
        ANIM_OFFSET_GET_OUT_FRONT_DOOR,
        ANIM_OFFSET_GET_OUT_REAR_DOOR,
        ANIM_OFFSET_JACKED_LHS,
        ANIM_OFFSET_JACKED_RHS,
        MAX_ANIM_OFFSETS,
    };

    // the door times' indices (anonymous in the DWARF, VehicleAnimGroupData.h:32)
    enum
    {
        DOOR_TIME_OPEN_OUTSIDE,
        DOOR_TIME_CLOSE_INSIDE,
        DOOR_TIME_OPEN_INSIDE,
        DOOR_TIME_CLOSE_OUTSIDE,
        MAX_DOOR_TIMES,
    };

private:
    int8 m_firstGroup;
    int8 m_secondGroup;
    int m_flags;
    int m_specialFlags;
    float m_criticalBlendTimes[MAX_INOUT];
    float m_processDoorStartTimes[MAX_DOOR_TIMES];
    float m_processDoorStopTimes[MAX_DOOR_TIMES];
    CVector m_offsets[MAX_ANIM_OFFSETS];

public:
    // PC's copy (5bd420) zeroes in two loops, the first of them only five door offsets, which leaves the last two alone
    CVehicleAnimGroup()
    {
        int i;
        m_firstGroup = 0;
        m_secondGroup = 0;
        m_flags = 0;
        m_specialFlags = 0;
        for (i = 0; i < MAX_INOUT; i++)
        {
            m_criticalBlendTimes[i] = 0.0f;
            m_offsets[i] = CVector(0.0f, 0.0f, 0.0f);
        }
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = 0.0f;
            m_processDoorStopTimes[i] = 0.0f;
        }
    }
    ~CVehicleAnimGroup() {}
    CVehicleAnimGroup &operator=(const CVehicleAnimGroup &src)
    {
        From(src);
        return *this;
    }
    void From(const CVehicleAnimGroup &src)
    {
        int i;
        m_firstGroup = src.m_firstGroup;
        m_secondGroup = src.m_secondGroup;
        m_flags = src.m_flags;
        m_specialFlags = src.m_specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = src.m_criticalBlendTimes[i];
        // one loop for both door-time arrays, as Android has it: the copy (5b9e40) interleaves their stores
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = src.m_processDoorStartTimes[i];
            m_processDoorStopTimes[i] = src.m_processDoorStopTimes[i];
        }
    }
    int GetGroup(const int index);
    void Set(const int8 firstGroup, const int8 secondGroup, const int flags, const int specialFlags,
             const float *pCriticalBlendTimes, const float *pProcessDoorStartTimes, const float *pProcessDoorStopTimes)
    {
        int i;
        m_firstGroup = firstGroup;
        m_secondGroup = secondGroup;
        m_flags = flags;
        m_specialFlags = specialFlags;
        for (i = 0; i < MAX_INOUT; i++)
            m_criticalBlendTimes[i] = pCriticalBlendTimes[i];
        // one loop for both door-time arrays (Android has two): the copy (5b9eb0) interleaves their stores
        for (i = 0; i < MAX_DOOR_TIMES; i++)
        {
            m_processDoorStartTimes[i] = pProcessDoorStartTimes[i];
            m_processDoorStopTimes[i] = pProcessDoorStopTimes[i];
        }
    }
    float ComputeCriticalBlendTime(const int index);
    CVector ComputeAnimDoorOffsets(const int offsetType);
    void ComputeProcessDoorTimes(const int iProcessType, float &fStart, float &fStop)
    {
        fStart = m_processDoorStartTimes[iProcessType];
        fStop = m_processDoorStopTimes[iProcessType];
    }
    // the flags these test are from their inlined copies (TaskCarAccessories.cpp); the polarity is unconfirmed
    bool DoCloseDoorAfterGettingOut() const { return (m_specialFlags & VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_OUT) == 0; }
    bool DoCloseDoorAfterGettingIn() const { return (m_specialFlags & VAG_SPECIAL_NO_CLOSE_DOOR_AFTER_GETTING_IN) == 0; }
    bool DoOpenDoorBeforeGettingIn() const { return (m_specialFlags & VAG_SPECIAL_NO_OPEN_DOOR_BEFORE_GETTING_IN) == 0; }
    bool RunSpecialLockedDoor() const { return (m_specialFlags & VAG_SPECIAL_LOCKED_DOOR) ? true : false; }
    // from ProcessDrivingAnims's inlined copy (CVehicle)
    bool UseKartDriveAnims() const { return (m_specialFlags & VAG_SPECIAL_KART_DRIVE_ANIMS) ? true : false; }
    // the body is from its inlined copy (CTaskSimpleCarDrive::ProcessArmBopping)
    bool UseTruckDriveAnims() const { return (m_specialFlags & VAG_SPECIAL_TRUCK_DRIVE_ANIMS) ? true : false; }
    // libGTASA's DWARF declares this (VehicleAnimGroupData.h:161); no libGTASA unit defines it
    bool UseHoverDriveAnims() const;
};

class CVehicleAnimGroupData
{
public:
    // libGTASA's DWARF declares this (VehicleAnimGroupData.h:194); no libGTASA unit defines it
    CVehicleAnimGroupData();
    static CVehicleAnimGroup m_vehicleAnimGroups[NUM_VEHICLE_ANIM_GROUPS];
    static void Set(const int groupIndex, const CVehicleAnimGroup &a) { m_vehicleAnimGroups[groupIndex] = a; }
    static int GetAnimGroup(const int groupIndex, const int animIndex)
    {
        return m_vehicleAnimGroups[groupIndex].GetGroup(animIndex);
    }
    static float ComputeCriticalBlendTime(const int groupIndex, const int animIndex)
    {
        // the DWARF's const int local (VehicleAnimGroupData.h:215), Android's form; nothing reads it
        const int animGroup = GetAnimGroup(groupIndex, animIndex);
        return m_vehicleAnimGroups[groupIndex].ComputeCriticalBlendTime(animIndex);
    }
    static CVector ComputeAnimDoorOffsets(const int groupIndex, const int offsetType)
    {
        return m_vehicleAnimGroups[groupIndex].ComputeAnimDoorOffsets(offsetType);
    }
    static void ComputeProcessDoorTimes(const int groupIndex, const int iProcessType, float &fStart, float &fStop)
    {
        m_vehicleAnimGroups[groupIndex].ComputeProcessDoorTimes(iProcessType, fStart, fStop);
    }
    static bool DoCloseDoorAfterGettingOut(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingOut();
    }
    static bool DoCloseDoorAfterGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoCloseDoorAfterGettingIn();
    }
    static bool DoOpenDoorBeforeGettingIn(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].DoOpenDoorBeforeGettingIn();
    }
    static bool RunSpecialLockedDoor(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].RunSpecialLockedDoor();
    }
    static bool UseKartDriveAnims(const int groupIndex) { return m_vehicleAnimGroups[groupIndex].UseKartDriveAnims(); }
    static bool UseTruckDriveAnims(const int groupIndex)
    {
        return m_vehicleAnimGroups[groupIndex].UseTruckDriveAnims();
    }
    // libGTASA's DWARF declares this (VehicleAnimGroupData.h:268); no libGTASA unit defines it
    static bool UseHoverDriveAnims(const int);
};
