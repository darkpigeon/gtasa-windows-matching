#pragma once

#include "../Core/dma.h"
#include "component.h"

class CAutomobile;

// GetComponentGroup's component number for none, before it finds one. Android's name (its DamageMgr.h:10)
#define DAMAGE_COMPONENT_NONE 254

// the engine's damage status (CDamageManager::m_Engine), from 0 up to DT_ENGINE_MAX: smoking, smoking heavily, and on
// fire (set when the car's health drops below 250; from it the engine burns). Real names unknown: Android has the
// literals
#define DT_ENGINE_SMOKING 100  // real name unknown
#define DT_ENGINE_HEAVY_SMOKE 200  // real name unknown
#define DT_ENGINE_ON_FIRE 225  // real name unknown
#define DT_ENGINE_FIRE_OUT 215  // real name unknown: a burning engine's status once its fire is put out
#define DT_ENGINE_MAX 250  // real name unknown

// wheel status (anonymous in the DWARF)
enum
{
    DT_WHEEL_INTACT,
    DT_WHEEL_BURST,
    DT_WHEEL_MISSING,
};

// door status (anonymous in the DWARF, DamageMgr.h:49)
enum
{
    DT_DOOR_INTACT,
    DT_DOOR_SWINGING_FREE,
    DT_DOOR_BASHED,
    DT_DOOR_BASHED_AND_SWINGING_FREE,
    DT_DOOR_MISSING,
};

// light status (anonymous in the DWARF, DamageMgr.h:67)
enum
{
    DT_LIGHT_OK,
    DT_LIGHT_SMASHED,
};

// aeroplane component status: the DWARF's anonymous enum (DamageMgr.h:82), as Android's text has it. Its 4 symbols are
// part of AnimManagerData.h's count payment (#4475): with them Camera's 51a740 and PedGroup's 5f8180 keep their bytes
enum
{
    DT_PLANE_INTACT,
    DT_PLANE_BASHED,
    DT_PLANE_MISSING,
};

// panel status (anonymous in the DWARF, DamageMgr.h:73)
enum
{
    DT_PANEL_INTACT,
    DT_PANEL_BASHED,
    DT_PANEL_BASHED2,
    DT_PANEL_MISSING,
};

typedef enum
{
    FRONT_LEFT_WHEEL,
    REAR_LEFT_WHEEL,
    FRONT_RIGHT_WHEEL,
    REAR_RIGHT_WHEEL,
    MAX_WHEELS,
} eWheels;

typedef enum
{
    BONNET,
    BOOT,
    FRONT_LEFT_DOOR,
    FRONT_RIGHT_DOOR,
    REAR_LEFT_DOOR,
    REAR_RIGHT_DOOR,
    MAX_DOORS,
} eDoors;

typedef enum
{
    FRONT_LEFT_PANEL,
    FRONT_RIGHT_PANEL,
    REAR_LEFT_PANEL,
    REAR_RIGHT_PANEL,
    WINDSCREEN_PANEL,
    FRONT_BUMPER,
    REAR_BUMPER,
    MAX_PANELS,
} ePanels;

typedef enum
{
    LEFT_HEADLIGHT,
    RIGHT_HEADLIGHT,
    LEFT_TAIL_LIGHT,
    RIGHT_TAIL_LIGHT,
    MAX_LIGHTS,
} eLights;

// how m_Lights and m_Panels pack their statuses: 2 bits a light, 4 bits a panel, and an aeroplane's components (from
// PLANE_STATIC_PROP) in m_Panels at 2 bits each. Real names unknown: Android has the literals
#define DT_LIGHT_STATUS_BITS 2  // real name unknown
#define DT_LIGHT_STATUS_MASK 3  // real name unknown
#define DT_PANEL_STATUS_BITS 4  // real name unknown
#define DT_PANEL_STATUS_MASK 15  // real name unknown
#define DT_PLANE_STATUS_BITS 2  // real name unknown
#define DT_PLANE_STATUS_MASK 3  // real name unknown

class CDamageManager
{
public:
    float fWheelDamageEffect;
    uint8 m_Engine;
    uint8 m_Wheel[MAX_WHEELS];
    uint8 m_Door[MAX_DOORS];
    uint32 m_Lights;
    uint32 m_Panels;
    bool GetComponentGroup(tComponent Component, tComponentGroup *pComponentGroup, uint8 *pComponentNumber);
    bool ProgressEngineDamage(float fDamageMultiplier);
    bool ProgressDoorDamage(uint8 ComponentNumber, CAutomobile *pCar);
    bool ProgressPanelDamage(uint8 ComponentNumber);
    bool ProgressWheelDamage(uint8 ComponentNumber);
    bool ProgressAeroplaneDamage(uint8 ComponentNumber);
    CDamageManager()
    {
        ResetDamageStatus();
        fWheelDamageEffect = 0.5f;
    }
    void ResetDamageStatus();
    void SetLightStatus(eLights LightID, uint32 Status);
    uint32 GetLightStatus(eLights LightID) const;
    void SetPanelStatus(int32 PanelID, uint32 Status);
    uint32 GetPanelStatus(int32 PanelID) const;
    void SetWheelStatus(int32 WheelID, uint32 Status);
    uint32 GetWheelStatus(int32 WheelID) const;
    void SetDoorStatus(eDoors DoorID, uint32 Status);
    void SetDoorStatus(int32 iDoorIndex, uint32 Status);
    uint32 GetDoorStatus(int32 iDoorIndex) const;
    uint32 GetDoorStatus(eDoors DoorID) const;
    void SetEngineStatus(uint32 Status);
    uint32 GetEngineStatus() const;
    void SetAeroplaneCompStatus(int32 CompID, uint32 Status);
    uint32 GetAeroplaneCompStatus(int32 CompID) const;
    bool ApplyDamage(CAutomobile *pAutomobile, tComponent Component, float fImpact, float fDamageMultiplier);
    void DisplayDamageData();
    void FuckCarCompletely(bool bKeepWheels);
    static int32 GetCarNodeIndexFromPanel(ePanels PanelIndex);
    static int32 GetCarNodeIndexFromDoor(eDoors DoorIndex);
};

// DamageMgr.cpp's
extern const float DAMAGE_THESHOLD;
