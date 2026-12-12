#include <new>
#include "VehicleModelInfo.h"
#include "ModelInfo.h"
#include "../Animation/AnimManager.h"
#include "../Control/cheat.h"
#include "../Core/General.h"
#include "../Core/ModelIds.h"
#include "../Core/Timer.h"
#include "../Core/player.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Renderer/HierarchyIds.h"
#include "../Renderer/weather.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include <rpmatfx.h>
#include <ctype.h>
#include <math.h>
#include <string.h>

#include "../RwStuff/NodeNamePlugin.h"

// The numbers left bare in this file (#4452) are Android's literals too: the material name prefixes' lengths for
// strncmp ("remap", "windscreen", "toprotor", "rearrotor"), name buffers, the four car colours by index (ms_currentCol,
// m_lastCol, m_possibleColours: primary to quaternary, as VEHICLE_MATCOL_* test them), the four lights and wheels, the
// passenger seats' counts (a coach or bus's 8, three doors for an unknown model), gStoredMaterials' room, the
// environment map's 60 degrees and full alpha

int8 CVehicleModelInfo::ms_compsToUse[2] = {-2, -2};

// The original's .bss (b4dbe8-b4e6d8) is the plain definitions reversed, gStoredMaterials to ms_numWheelUpgrades, then
// the statics VehicleModelInfo.h's bodies touch first, in the reverse of that order (ms_compsUsed, ms_pRemapTexture,
// ms_vehicleColourTable, m_pInfoPool), then the run from gbUseCarColTex (b4e684) to initialised (b4e6bc) in definition
// order, then the header constants and ms_linkedUpgrades. That run's zero initialisers stand for that: under /Yu, a
// zero-initialised global comes after the plain ones, in definition order (docs/symptoms/2026-11-20-1342-*). Android's
// have none (K, #3296).
bool gbUseCarColTex = false;

CPool<CVehicleModelInfo::CVehicleStructure, CVehicleModelInfo::CVehicleStructure>
    *CVehicleModelInfo::CVehicleStructure::m_pInfoPool;

// 16 and nothing else, where Android has {5, 0, 1}
RwSurfaceProperties gLightSurfProps = {16.0f, 0.0f, 0.0f};

// The frame lists are Android's, entry for entry, but the original has them in this order, plane's and heli's
// before truck's: their definitions' order
static RwObjectNameIdAssocation carIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_rr_dummy", CAR_DOOR_RR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"door_lf_dummy", CAR_DOOR_LF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR | VEHCOMP_TOP},
    {"door_lr_dummy", CAR_DOOR_LR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR | VEHCOMP_TOP},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR | VEHCOMP_TOP},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", CAR_EXHAUST, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", CAR_MISC_A, 0},
    {"misc_b", CAR_MISC_B, 0},
    {"misc_c", CAR_MISC_C, 0},
    {"misc_d", CAR_MISC_D, 0},
    {"misc_e", CAR_MISC_E, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"ug_bonnet", VEH_UPGRADE_BONNET, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left", VEH_UPGRADE_BONNET_LEFT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right", VEH_UPGRADE_BONNET_RIGHT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_dam", VEH_UPGRADE_BONNET_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_left_dam", VEH_UPGRADE_BONNET_LEFT_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_bonnet_right_dam", VEH_UPGRADE_BONNET_RIGHT_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler", VEH_UPGRADE_SPOILER, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_spoiler_dam", VEH_UPGRADE_SPOILER_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_left", VEH_UPGRADE_WING_LEFT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_wing_right", VEH_UPGRADE_WING_RIGHT, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_frontbullbar", VEH_UPGRADE_FRONTBULLBAR, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_backbullbar", VEH_UPGRADE_BACKBULLBAR, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights", VEH_UPGRADE_FRONTLIGHTS, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_lights_dam", VEH_UPGRADE_FRONTLIGHTS_DAMAGED, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_roof", VEH_UPGRADE_ROOF, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {"ug_nitro", VEH_UPGRADE_NITRO, VEHCOMP_NO_FRAME_ID | VEHCOMP_UPGRADE_POSN},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation planeIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_rr_dummy", CAR_DOOR_RR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"door_lr_dummy", CAR_DOOR_LR, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_ALPHA | VEHCOMP_DONTCULL},
    {"static_prop", PLANE_STATIC_PROP, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop", PLANE_MOVING_PROP, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_prop2", PLANE_STATIC_PROP2, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop2", PLANE_MOVING_PROP2, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"rudder", PLANE_RUDDER, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_l", PLANE_ELEVATOR_L, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevator_r", PLANE_ELEVATOR_R, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"aileron_l", PLANE_AILERON_L, VEHCOMP_DAMAGEABLE},
    {"aileron_r", PLANE_AILERON_R, VEHCOMP_DAMAGEABLE},
    {"gear_l", PLANE_GEAR_L, 0},
    {"gear_r", PLANE_GEAR_R, 0},
    {"misc_a", PLANE_MISC_A, 0},
    {"misc_b", PLANE_MISC_B, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"aileron_pos", PLANE_AILERON_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"elevator_pos", PLANE_ELEVATOR_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"rudder_pos", PLANE_RUDDER_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"wingtip_pos", PLANE_WINGTIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation heliIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_rr_dummy", CAR_DOOR_RR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"door_lf_dummy", CAR_DOOR_LF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FRONTDOOR | VEHCOMP_DONTCULL},
    {"door_lr_dummy", CAR_DOOR_LR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_REARDOOR | VEHCOMP_DONTCULL},
    {"static_rotor", HELI_STATIC_ROTOR, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_rotor", HELI_MOVING_ROTOR, VEHCOMP_DAMAGEABLE | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_rotor2", HELI_STATIC_ROTOR2, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_rotor2", HELI_MOVING_ROTOR2,
     VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"rudder", HELI_RUDDER, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"elevators", HELI_ELEVATORS, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", HELI_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", HELI_MISC_B, VEHCOMP_DAMAGEABLE},
    {"misc_c", HELI_MISC_C, VEHCOMP_DAMAGEABLE},
    {"misc_d", HELI_MISC_D, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation truckIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"transmission_f", TRUCK_TRANSMISSION_F, 0},
    {"transmission_r", TRUCK_TRANSMISSION_R, 0},
    {"loadbay", TRUCK_LOADBAY, VEHCOMP_DAMAGEABLE},
    {"misc_a", TRUCK_MISC_A, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation quadIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"body_front_dummy", QUAD_BODY_F, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"body_rear_dummy", QUAD_BODY_R, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"suspension_rf", QUAD_SUSPENSION_RF, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"suspension_lf", QUAD_SUSPENSION_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"rear_axle", QUAD_REAR_AXLE, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"handlebars", QUAD_HANDLEBARS, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"misc_a", QUAD_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", QUAD_MISC_B, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation boatIds[] = {
    {"boat_moving_hi", BOAT_MOVING, 0},
    {"boat_rudder_hi", BOAT_RUDDER, 0},
    {"boat_flap_left", BOAT_FLAP_LEFT, 0},
    {"boat_flap_right", BOAT_FLAP_RIGHT, 0},
    {"boat_rearflap_left", BOAT_REARFLAP_LEFT, 0},
    {"boat_rearflap_right", BOAT_REARFLAP_RIGHT, 0},
    {"static_prop", BOAT_STATIC_PROP, VEHCOMP_REAR | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop", BOAT_MOVING_PROP, VEHCOMP_REAR | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"static_prop2", BOAT_STATIC_PROP2, VEHCOMP_REAR | VEHCOMP_UNIQUE_MATERIALS},
    {"moving_prop2", BOAT_MOVING_PROP2, VEHCOMP_REAR | VEHCOMP_ALPHA | VEHCOMP_UNIQUE_MATERIALS},
    {"windscreen_hi_ok", BOAT_WINDSCREEN, VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"ped_frontseat", BOAT_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trainIds[] = {
    {"door_lf_dummy", TRAIN_DOORLHS, VEHCOMP_DAMAGEABLE | VEHCOMP_LEFT},
    {"door_rf_dummy", TRAIN_DOORRHS, VEHCOMP_DAMAGEABLE | VEHCOMP_RIGHT},
    {"wheel_rf1_dummy", TRAIN_WHEEL_RF1, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rf2_dummy", TRAIN_WHEEL_RF2, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rf3_dummy", TRAIN_WHEEL_RF3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb1_dummy", TRAIN_WHEEL_RR1, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb2_dummy", TRAIN_WHEEL_RR2, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb3_dummy", TRAIN_WHEEL_RR3, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf1_dummy", TRAIN_WHEEL_LF1, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf2_dummy", TRAIN_WHEEL_LF2, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lf3_dummy", TRAIN_WHEEL_LF3, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb1_dummy", TRAIN_WHEEL_LR1, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb2_dummy", TRAIN_WHEEL_LR2, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb3_dummy", TRAIN_WHEEL_LR3, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"bogie_front", TRAIN_BOGIE_FRONT, VEHCOMP_PARENT_CLONE},
    {"bogie_rear", TRAIN_BOGIE_REAR, VEHCOMP_CLONE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_left_entry", TRAIN_FRONT_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_mid_entry", TRAIN_MID_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {"ped_right_entry", TRAIN_REAR_POS, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION | VEHCOMP_DOOR},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakeHeliIds[] = {
    {"chassis_dummy", FAKE_HELI_CHASSIS, VEHCOMP_DAMAGEABLE},
    {"toprotor", FAKE_HELI_TOPROTOR, VEHCOMP_ALPHA},
    {"backrotor", FAKE_HELI_REARROTOR, VEHCOMP_ALPHA},
    {"tail", FAKE_HELI_TAIL, 0},
    {"topknot", FAKE_HELI_TOPKNOT, 0},
    {"skid_left", FAKE_HELI_SKID_LEFT, 0},
    {"skid_right", FAKE_HELI_SKID_RIGHT, 0},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation fakePlaneIds[] = {
    {"wheel_front_dummy", FAKE_PLANE_FRONTWHEELS, 0},
    {"wheel_rear_dummy", FAKE_PLANE_REARWHEELS, 0},
    {"propeller", FAKE_PLANE_PROPELLER, VEHCOMP_FRONT | VEHCOMP_ALPHA},
    {"light_tailplane", FAKE_PLANE_TAILLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_left", FAKE_PLANE_LEFTLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"light_right", FAKE_PLANE_RIGHTLIGHT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bikeIds[] = {
    {"chassis_dummy", BIKE_CHASSIS, 0},
    {"forks_front", BIKE_FORKS, 0},
    {"forks_rear", BIKE_SWINGARM, 0},
    {"wheel_front", BIKE_WHEEL_F, 0},
    {"wheel_rear", BIKE_WHEEL_R, 0},
    {"mudguard", BIKE_MUDGUARD_F, 0},
    {"handlebars", BIKE_HANDLEBARS, 0},
    {"misc_a", BIKE_MISC_A, 0},
    {"misc_b", BIKE_MISC_B, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", BIKE_BARGRIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", BIKE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", BIKE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation bmxIds[] = {
    {"chassis_dummy", BMX_CHASSIS, 0},
    {"forks_front", BMX_FORKS, 0},
    {"forks_rear", BMX_SWINGARM, 0},
    {"wheel_front", BMX_WHEEL_F, 0},
    {"wheel_rear", BMX_WHEEL_R, 0},
    {"handlebars", BMX_HANDLEBARS, 0},
    {"chainset", BMX_CHAINSET, 0},
    // the frames' names and ids cross over, as the original's do
    {"pedal_r", BMX_PEDAL_L, 0},
    {"pedal_l", BMX_PEDAL_R, 0},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"bargrip", BIKE_BARGRIP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", BIKE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", BIKE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

static RwObjectNameIdAssocation trailerIds[] = {
    {"chassis", CAR_CHASSIS, 0},
    {"wheel_rf_dummy", CAR_WHEEL_RF, VEHCOMP_RIGHT | VEHCOMP_PARENT_WHEEL},
    {"wheel_rm_dummy", CAR_WHEEL_RM, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_rb_dummy", CAR_WHEEL_RR, VEHCOMP_WHEEL | VEHCOMP_RIGHT},
    {"wheel_lf_dummy", CAR_WHEEL_LF, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lm_dummy", CAR_WHEEL_LM, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"wheel_lb_dummy", CAR_WHEEL_LR, VEHCOMP_WHEEL | VEHCOMP_LEFT},
    {"door_rf_dummy", CAR_DOOR_RF,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_rr_dummy", CAR_DOOR_RR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_RIGHT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"door_lf_dummy", CAR_DOOR_LF, VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_FLAT | VEHCOMP_FRONTDOOR},
    {"door_lr_dummy", CAR_DOOR_LR,
     VEHCOMP_DAMAGEABLE | VEHCOMP_DOOR | VEHCOMP_LEFT | VEHCOMP_REAR | VEHCOMP_FLAT | VEHCOMP_REARDOOR},
    {"bump_front_dummy", CAR_BUMPFRONT, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT},
    {"bump_rear_dummy", CAR_BUMPREAR, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"wing_rf_dummy", CAR_WING_RF, VEHCOMP_DAMAGEABLE},
    {"wing_lf_dummy", CAR_WING_LF, VEHCOMP_DAMAGEABLE},
    {"bonnet_dummy", CAR_BONNET, VEHCOMP_DAMAGEABLE},
    {"boot_dummy", CAR_BOOT, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"windscreen_dummy", CAR_WINDSCREEN, VEHCOMP_DAMAGEABLE | VEHCOMP_FRONT | VEHCOMP_ALPHA | VEHCOMP_WINDSCREEN},
    {"exhaust_ok", CAR_EXHAUST, VEHCOMP_DAMAGEABLE | VEHCOMP_REAR},
    {"misc_a", CAR_MISC_A, VEHCOMP_DAMAGEABLE},
    {"misc_b", CAR_MISC_B, VEHCOMP_DAMAGEABLE},
    {"misc_c", CAR_MISC_C, VEHCOMP_DAMAGEABLE},
    {"ped_frontseat", VEHICLE_FRONTSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_backseat", VEHICLE_BACKSEAT_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights", VEHICLE_HEADLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights", VEHICLE_TAILLIGHTS_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"headlights2", VEHICLE_HEADLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"taillights2", VEHICLE_TAILLIGHTS2_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"exhaust", VEHICLE_EXHAUST_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"engine", VEHICLE_ENGINE_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"petrolcap", VEHICLE_PETROLCAP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"hookup", VEHICLE_HOOKUP_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"ped_arm", VEHICLE_PEDARM_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_c", VEHICLE_MISC_C_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_d", VEHICLE_MISC_D_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_a", VEHICLE_MISC_A_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"miscpos_b", VEHICLE_MISC_B_POSN, VEHCOMP_NO_FRAME_ID | VEHCOMP_POSITION},
    {"extra1", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra2", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra3", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra4", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra5", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {"extra6", 0, VEHCOMP_NO_FRAME_ID | VEHCOMP_EXTRA | VEHCOMP_ALPHA},
    {NULL, 0, 0},
};

VehicleDesc CVehicleModelInfo::ms_vehicleDescs[] = {
    {carIds},   {truckIds},    {quadIds},      {heliIds}, {planeIds}, {boatIds},
    {trainIds}, {fakeHeliIds}, {fakePlaneIds}, {bikeIds}, {bmxIds},   {trailerIds},
};

// holds the common vehicle textures: FileLoader's SetupCommonData sets it (PC's, after gbUseCarColTex: b4e688)
RwTexDictionary *vehicleTxd = NULL;

RwRGBA CVehicleModelInfo::ms_vehicleColourTable[NUM_VEHICLE_COLOURS];
RwTexture *CVehicleModelInfo::ms_pLightsTexture = NULL;
RwTexture *CVehicleModelInfo::ms_pLightsOnTexture = NULL;
// the labels of these two, and of GetNumWheelUpgrades and GetWheelUpgrade, are the wrong way round: the 120 bytes are the wheels
int16 CVehicleModelInfo::ms_numWheelUpgrades[NUM_WHEEL_UPGRADE_CLASSES];
int16 CVehicleModelInfo::ms_upgradeWheels[NUM_WHEEL_UPGRADE_CLASSES][MAX_WHEEL_UPGRADES];
int8 CVehicleModelInfo::ms_compsUsed[2];
uint8 CVehicleModelInfo::ms_currentCol[NUM_VEHICLE_COLOUR_SLOTS];
RwTexture *CVehicleModelInfo::ms_pRemapTexture;
CVehicleModelInfo::CLinkedUpgradeList CVehicleModelInfo::ms_linkedUpgrades;

RwTexture *gpWhiteTexture;

bool CVehicleModelInfo::ms_lightsOn[4];

// real name unknown: three unread dwords of PC's (b4e694-b4e6a0) between ms_pLightsOnTexture and gDefaultFindCB in the
// zero-initialised run, which libGTASA's unit doesn't have (cl keeps an unread static with an initialiser)
static int32 vehicleModelInfoUnreferencedWord1 = 0;
static int32 vehicleModelInfoUnreferencedWord2 = 0;
static int32 vehicleModelInfoUnreferencedWord3 = 0;

static RwTextureCallBackFind gDefaultFindCB = NULL;

static int32 wheelIds[4] = {CAR_WHEEL_LF, CAR_WHEEL_LR, CAR_WHEEL_RF, CAR_WHEEL_RR};

// Saves a material value SetEditableMaterialsCB or RemoveWindowAlphaCB is about to change, for ResetEditableMaterials:
// its address, then its old word. libGTASA's rows put each whole save (Android's three pushes there: the address, the
// value's size and the old value) on one row at one column, where the pushes written out have a row each: a macro
// (#2777). real name unknown: named from what it does
// the ports' (#4421): an address doesn't fit a uint32, nor does a texture pointer, so each save is three words, as
// Android's: the address, the value's size (a pointer's, or the word PC saves of the others) and the old value
#define STORE_MATERIAL_VALUE(pp, pValue)                                                                              \
    (*(*(pp))++ = (u_native)(pValue), *(*(pp))++ = sizeof(*(pValue)) == sizeof(u_native) ? sizeof(u_native) : 4,      \
     *(*(pp))++ = sizeof(*(pValue)) == sizeof(u_native) ? *(u_native *)(pValue) : *(uint32 *)(pValue))
#define MATERIAL_WORD u_native

static u_native gStoredMaterials[768];

// Android's, which its FindEditableMaterialList keeps the most of; PC's doesn't, so nothing reads them, but the original
// has their five dwords (b4e6a4-b4e6b8) in the zero-initialised run, between gDefaultFindCB and pMatFxIdentityFrame as
// Android's definitions are. cl drops an unread static without an initialiser, and keeps one with.
static int32 maxNumMat1 = 0;
static int32 maxNumMat2 = 0;
static int32 maxNumMat3 = 0;
static int32 maxNumMat4 = 0;
static int32 maxNumDirt = 0;

static RwFrame *pMatFxIdentityFrame = NULL;
static float fEnvMapCoefficient = 0.25f;
static bool initialised = false;

CVehicleModelInfo::CVehicleStructure::CVehicleStructure()
{
    int32 i;

    for (i = 0; i < VEHICLE_MAX_POSNS; i++)
        m_positions[i] = CVector(0.0f, 0.0f, 0.0f);

    for (i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgrades[i].parentCompId = -1;

    for (i = 0; i < NUM_VEHICLE_EXTRAS; i++)
        m_pXtraAtomic[i] = NULL;
    m_numXtraAtomics = 0;

    m_nFlagDamageModelsAvailable = 0;
}

CVehicleModelInfo::CVehicleStructure::~CVehicleStructure()
{
    for (int32 i = 0; i < m_numXtraAtomics; i++)
    {
        RwFrame *pFrame = RpAtomicGetFrame(m_pXtraAtomic[i]);
        RpAtomicDestroy(m_pXtraAtomic[i]);
        RwFrameDestroy(pFrame);
    }
}

void CVehicleModelInfo::ShutdownLightTexture()
{
    if (ms_pLightsTexture)
    {
        RwTextureDestroy(ms_pLightsTexture);
        ms_pLightsTexture = NULL;
    }

    if (ms_pLightsOnTexture)
    {
        RwTextureDestroy(ms_pLightsOnTexture);
        ms_pLightsOnTexture = NULL;
    }
}

void CVehicleModelInfo::CLinkedUpgradeList::AddUpgradeLink(int16 m1, int16 m2)
{
    m_model1[m_number] = m1;
    m_model2[m_number] = m2;
    m_number++;
}

int16 CVehicleModelInfo::CLinkedUpgradeList::FindOtherUpgrade(int16 modelId) const
{
    int32 i = m_number;

    while (i--)
    {
        if (m_model1[i] == modelId)
            return m_model2[i];
        if (m_model2[i] == modelId)
            return m_model1[i];
    }

    return -1;
}

RwTexture *CVehicleModelInfo::FindTextureCB(const char *pTexname)
{
    RwTexture *pFound = RwTexDictionaryFindNamedTexture(vehicleTxd, pTexname);

    if (pFound == NULL)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(RwTexDictionaryGetCurrent(), pTexname);

        if (!strncmp(pTexname, "remap", 5))
        {
            if (pTexture == NULL)
            {
                char name[32];

                strcpy(name, pTexname);
                name[0] = '#';
                return RwTexDictionaryFindNamedTexture(RwTexDictionaryGetCurrent(), name);
            }

            pTexture->name[0] = '#';
        }

        return pTexture;
    }

    return pFound;
}

void CVehicleModelInfo::UseCommonVehicleTexDicationary()
{
    gDefaultFindCB = RwTextureGetFindCallBack();
    RwTextureSetFindCallBack(FindTextureCB);
}

void CVehicleModelInfo::StopUsingCommonVehicleTexDicationary()
{
    RwTextureSetFindCallBack(gDefaultFindCB);
    gDefaultFindCB = NULL;
}

CVehicleModelInfo::CVehicleModelInfo()
{
    m_pStructure = NULL;
    m_numPossibleColours = 0;
    m_animFileIndex = (char *)-1;
    m_flags = 0;

    for (int32 i = 0; i < VEH_UPGRADE_MAX; i++)
        m_upgradeModels[i] = -1;

    for (int32 i = 0; i < NUM_VEHICLE_REMAPS; i++)
        m_remaps[i] = -1;
}

void CVehicleModelInfo::SetAnimFile(const char *pName)
{
    if (!stricmp(pName, "null"))
    {
        m_animFileIndex = (char *)-1;
        return;
    }

    m_animFileIndex = new char[strlen(pName) + 1];
    strcpy(m_animFileIndex, pName);
}

void CVehicleModelInfo::ConvertAnimFileIndex()
{
    if (m_animFileIndex == (char *)-1)
        return;

    int32 index = CAnimManager::GetAnimationBlockIndex(m_animFileIndex);

    delete[] m_animFileIndex;
    m_animFileIndex = (char *)(s_native)index;
}

// GTA_FIXES only (SetClump's fix from SilentPatch): an atomic of a door_lf frame no longer culled as a left-side part
static RpAtomic *ClearLeftFrontDoorLeftFlagCB(RpAtomic *pAtomic, void *pData)
{
    if (strncmp(GetFrameNodeName(RpAtomicGetFrame(pAtomic)), "door_lf", 7) == 0)
        CVisibilityPlugins::ClearAtomicFlag(pAtomic, VEHICLE_ATOMIC_LEFT);
    return pAtomic;
}

void CVehicleModelInfo::SetClump(RpClump *pClump)
{
    m_pStructure = new CVehicleStructure;

    CClumpModelInfo::SetClump(pClump);
    SetAtomicRenderCallbacks();
    SetFrameIds(ms_vehicleDescs[m_vehicleType].pAssocArray);
    SetRenderPipelines();

    PreprocessHierarchy();

    // Fix from SilentPatch (MIT, by Silent): a vehicle with the Rustler's animations has a left front door that
    // opens upwards. The Hunter's (heliIds) was still marked a left-side part, so seen from the right
    // CVisibilityPlugins' alpha sort took it for one on the body's far side, and the cabin's interior vanished
    // through its glass. Only the Hunter is affected: planeIds' door_lf isn't a left-side part
    if (GetAnimFileIndex() != -1 && GetAnimFileIndex() == CAnimManager::GetAnimationBlockIndex("rustler"))
        RpClumpForAllAtomics((RpClump *)m_pRwObject, ClearLeftFrontDoorLeftFlagCB, NULL);

    ReduceMaterialsInVehicle();

    FindEditableMaterialList();

    SetCarCustomPlate();
}

// Matched (ch20, 2026-11-13) from a 9-byte draft that had the original's code with pClump's and pParentFrame's stack
// slots swapped. fr1's reading with the frame log (docs/decompiling.md#the-stack-frame): pClump has 5 references and
// pParentFrame needs 5 to stay ahead of it, with only 4 in the listing, so one was in code cl merged afterwards.
// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2238).
// GetFrameFromId is called from two ifs, where Android has one test (and RpClumpGetFrame in each of
// its arms, which gives the count too, but the two copies get different scratch registers and don't merge: 212
// bytes). The frame is packed before cross-jumping, so the second arm's store is the fifth reference, and the two calls
// are merged into the one at 4c96b5 (docs/symptoms/2026-11-13-0710-code-cl-merges-*). The split isn't decided: bike
// alone and then the other two, or three arms, match too; `< boat` first is 5 bytes off.
RwObject *CVehicleModelInfo::CreateInstance()
{
    RpClump *pClump = (RpClump *)CClumpModelInfo::CreateInstance();

    if (m_pStructure->m_numXtraAtomics)
    {
        RwFrame *pParentFrame = NULL;

        if (m_vehicleType == VEHICLE_TYPE_BIKE || m_vehicleType == VEHICLE_TYPE_BMX)
            pParentFrame = CClumpModelInfo::GetFrameFromId(pClump, CAR_CHASSIS);
        else if (m_vehicleType < VEHICLE_TYPE_BOAT)
            pParentFrame = CClumpModelInfo::GetFrameFromId(pClump, CAR_CHASSIS);

        if (pParentFrame == NULL)
            pParentFrame = RpClumpGetFrame(pClump);

        int32 index = ChooseComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            RpAtomic *pAtomic = RpAtomicClone(m_pStructure->m_pXtraAtomic[index]);
            RwFrame *pFrame = RwFrameCreate();

            RwFrameTransform(pFrame, RwFrameGetMatrix(RpAtomicGetFrame(m_pStructure->m_pXtraAtomic[index])),
                             rwCOMBINEREPLACE);
            RpAtomicSetFrame(pAtomic, pFrame);

            RpClumpAddAtomic(pClump, pAtomic);

            RwFrameAddChild(pParentFrame, pFrame);
        }
        ms_compsUsed[0] = index;

        index = ChooseSecondComponent();
        if (index != -1 && m_pStructure->m_pXtraAtomic[index])
        {
            RpAtomic *pAtomic = RpAtomicClone(m_pStructure->m_pXtraAtomic[index]);
            RwFrame *pFrame = RwFrameCreate();

            RwFrameTransform(pFrame, RwFrameGetMatrix(RpAtomicGetFrame(m_pStructure->m_pXtraAtomic[index])),
                             rwCOMBINEREPLACE);
            RpAtomicSetFrame(pAtomic, pFrame);

            RpClumpAddAtomic(pClump, pAtomic);

            RwFrameAddChild(pParentFrame, pFrame);
        }
        ms_compsUsed[1] = index;
    }
    else
    {
        ms_compsUsed[0] = -1;
        ms_compsUsed[1] = -1;
        // Fix from SilentPatch (MIT, by Silent): the extras asked for (SetComponentsToUse: a stored car, a script) are
        // used up by a model with none too. ChooseComponent and ChooseSecondComponent take the request back only when
        // they run, so PC kept it for the next vehicle with extras, which got the wrong ones or none: taxis with no
        // light, bikes with no engine
        ms_compsToUse[0] = -2;
        ms_compsToUse[1] = -2;
    }

    RpClumpForAllAtomics(pClump, SetEnvironmentMapAtomicCB, (void *)0);

    return (RwObject *)pClump;
}

void CVehicleModelInfo::DisableEnvMap()
{
    if (m_pRwObject)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetEnvironmentMapAtomicCB, (void *)ENVMAP_DISABLED);
}

void CVehicleModelInfo::SetEnvMapCoeff(float coeff)
{
    UInt32 intCoeff = CMaths::Floor(coeff * ENVMAP_COEFF_SCALE);

    if (m_pRwObject)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetEnvMapCoeffAtomicCB, (void *)intCoeff);
}

void CVehicleModelInfo::DeleteRwObject()
{
    if (m_pStructure)
    {
        delete m_pStructure;
        m_pStructure = NULL;
    }

    CClumpModelInfo::DeleteRwObject();
}

RwFrame *CVehicleModelInfo::CollapseFramesCB(RwFrame *pFrame, void *pData)
{
    RwFrameForAllChildren(pFrame, CollapseFramesCB, pData);
    RwFrameForAllObjects(pFrame, MoveObjectsCB, pData);
    RwFrameDestroy(pFrame);

    return pFrame;
}

RwObject *CVehicleModelInfo::MoveObjectsCB(RwObject *pObj, void *pData)
{
    RpAtomicSetFrame((RpAtomic *)pObj, (RwFrame *)pData);

    return pObj;
}

RpAtomic *CVehicleModelInfo::HideDamagedAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);

    if (strstr(GetFrameNodeName(pFrame), "_dam"))
    {
        rwObjectSetFlags(pAtomic, 0);
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_DAMAGED);
    }
    else if (strstr(GetFrameNodeName(pFrame), "_ok"))
        CVisibilityPlugins::SetAtomicFlag(pAtomic, VEHICLE_ATOMIC_OK);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::HideAllComponentsAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);  // unused: libGTASA's DWARF declares it here, with no location

    if (CVisibilityPlugins::GetAtomicId(pAtomic) & (uint32)(u_native)pData)
        rwObjectSetFlags(pAtomic, 0);
    else
        rwObjectSetFlags(pAtomic, rpATOMICRENDER);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::HasAlphaMaterialCB(RpMaterial *pMaterial, void *pData)
{
    const RwRGBA *pColour = RpMaterialGetColor(pMaterial);

    if (pColour->alpha != 255)
    {
        *(bool *)pData = true;
        return NULL;
    }

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_RealHeli(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (!strcmp(pName, "moving_rotor"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliRotorAlphaCB);
    else if (!strcmp(pName, "moving_rotor2"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliTailRotorAlphaCB);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleReallyLowDetailCB);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else if (!strncmp(pName, "windscreen", 10))
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_BigVehicle(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                    CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                        CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_BigVehicle);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                        CVisibilityPlugins::RenderVehicleHiDetailCB_BigVehicle);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Boat(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);
    bool hasAlpha = false;

    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

    if (!strcmp(pName, "boat_hi"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);
    else if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleLoDetailCB_Boat);
    else
    {
        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailAlphaCB_Boat);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderVehicleHiDetailCB_Boat);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Heli(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (!strncmp(pName, "toprotor", 8))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliRotorAlphaCB);
    else if (!strncmp(pName, "rearrotor", 9))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderHeliTailRotorAlphaCB);
    else
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    return pAtomic;
}

RpAtomic *CVehicleModelInfo::SetAtomicRendererCB_Train(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    const char *pName = GetFrameNodeName(pFrame);

    if (strstr(pName, "_vlo"))
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic,
                                                    CVisibilityPlugins::RenderVehicleReallyLowDetailCB_BigVehicle);
    else
    {
        bool hasAlpha = false;

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), HasAlphaMaterialCB, &hasAlpha);

        if (hasAlpha)
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailAlphaCB);
        else
            CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderTrainHiDetailCB);
    }

    HideDamagedAtomicCB(pAtomic, NULL);

    return pAtomic;
}

void CVehicleModelInfo::SetAtomicRenderCallbacks()
{
    if (GetVehicleClass() == VEHICLE_TYPE_TRAIN)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_Train, NULL);
    else if (GetVehicleClass() == VEHICLE_TYPE_FAKE_PLANE || GetVehicleClass() == VEHICLE_TYPE_PLANE)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_BigVehicle, NULL);
    else if (GetVehicleClass() == VEHICLE_TYPE_BOAT)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_Boat, m_pRwObject);
    else if (GetVehicleClass() == VEHICLE_TYPE_HELI)
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB_RealHeli, m_pRwObject);
    else
        RpClumpForAllAtomics((RpClump *)m_pRwObject, SetAtomicRendererCB, m_pRwObject);
}

RwObject *CVehicleModelInfo::SetAtomicFlagCB(RwObject *pObj, void *pData)
{
    CVisibilityPlugins::SetAtomicFlag((RpAtomic *)pObj, (uint32)(u_native)pData);

    return pObj;
}

RwObject *CVehicleModelInfo::ClearAtomicFlagCB(RwObject *pObj, void *pData)
{
    CVisibilityPlugins::ClearAtomicFlag((RpAtomic *)pObj, (uint32)(u_native)pData);

    return pObj;
}

RwObject *GetOkAndDamagedAtomicCB(RwObject *pObj, void *pData)
{
    if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObj) & VEHICLE_ATOMIC_OK)
        ((RpAtomic **)pData)[0] = (RpAtomic *)pObj;
    else if (CVisibilityPlugins::GetAtomicId((RpAtomic *)pObj) & VEHICLE_ATOMIC_DAMAGED)
        ((RpAtomic **)pData)[1] = (RpAtomic *)pObj;

    return pObj;
}

void CVehicleModelInfo::SetVehicleComponentFlags(RwFrame *pFrame, uint32 flags)
{
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(m_handlingId);

    if (flags & VEHCOMP_FLAT)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FLAT);

    if (flags & VEHCOMP_DONTCULL)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_DONTCULL);

    if (flags & VEHCOMP_UNIQUE_MATERIALS)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_UNIQUE_MATERIALS);

    if (flags & VEHCOMP_FRONT)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FRONT);
    else
    {
        if ((flags & VEHCOMP_REAR) && ((pHandling->mFlags & MF_IS_VAN) || !(flags & (VEHCOMP_LEFT | VEHCOMP_RIGHT))))
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_REAR);
        else if (flags & VEHCOMP_LEFT)
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_LEFT);
        else if (flags & VEHCOMP_RIGHT)
            RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_RIGHT);
    }

    if ((flags & VEHCOMP_TOP) &&
        ((pHandling->mFlags & MF_IS_HATCHBACK) || (flags & (VEHCOMP_REARDOOR | VEHCOMP_FRONTDOOR))))
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_TOP);

    if (flags & VEHCOMP_REARDOOR)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_REARDOOR);
    else if (flags & VEHCOMP_FRONTDOOR)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_FRONTDOOR);

    if (flags & VEHCOMP_ALPHA)
        RwFrameForAllObjects(pFrame, SetAtomicFlagCB, (void *)VEHICLE_ATOMIC_ALPHA);
}

void CVehicleModelInfo::PreprocessHierarchy()
{
    VehicleDesc *pVehicle = &ms_vehicleDescs[m_vehicleType];
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(m_handlingId);
    int32 i;
    RwFrame *pFrame;
    RwMatrix *pMatrix;
    RpAtomic *pAtomic;
    RpAtomic *pParentWheelAtomic = NULL;
    RpAtomic *pParentCloneAtomic = NULL;

    m_numDoors = 0;

    i = 0;
    while (pVehicle->pAssocArray[i].pName != NULL)
    {
        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
        {
            RwObjectNameAssoc nameAssoc;

            nameAssoc.pObject = NULL;
            nameAssoc.pName = pVehicle->pAssocArray[i].pName;
            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromNameWithoutIdCB, &nameAssoc);
            if (nameAssoc.pObject)
            {
                if (pVehicle->pAssocArray[i].flags & VEHCOMP_POSITION)
                {
                    pFrame = (RwFrame *)nameAssoc.pObject;
                    pMatrix = RwFrameGetMatrix(pFrame);

                    CVector vecPos = pMatrix->pos;
                    m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId] = vecPos;

                    pFrame = RwFrameGetParent(pFrame);
                    if (pFrame)
                    {
                        while (RwFrameGetParent(pFrame))
                        {
                            pMatrix = RwFrameGetMatrix(pFrame);
                            RwV3dTransformPoints(&m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId],
                                                 &m_pStructure->m_positions[pVehicle->pAssocArray[i].hierId], 1,
                                                 pMatrix);
                            pFrame = RwFrameGetParent(pFrame);
                        }
                    }

                    RwFrameDestroy((RwFrame *)nameAssoc.pObject);
                }
                else if (pVehicle->pAssocArray[i].flags & VEHCOMP_UPGRADE_POSN)
                {
                    pFrame = (RwFrame *)nameAssoc.pObject;
                    const int32 id = pVehicle->pAssocArray[i].hierId;
                    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);
                    RwFrame *pParentFrame = RwFrameGetParent(pFrame);
                    const int32 parentId = (int32)CVisibilityPlugins::GetFrameHierarchyId(pParentFrame);

                    CVector vecPos = pMatrix->pos;
                    m_pStructure->m_upgrades[id].posn = vecPos;
                    m_pStructure->m_upgrades[id].quat.Set(*pMatrix);
                    m_pStructure->m_upgrades[id].parentCompId = parentId;
                }
                else
                {
                    pFrame = (RwFrame *)nameAssoc.pObject;
                    pAtomic = (RpAtomic *)GetFirstObject(pFrame);

                    RpClumpRemoveAtomic((RpClump *)m_pRwObject, pAtomic);
                    RwFrameRemoveChild(pFrame);
                    SetVehicleComponentFlags(pFrame, pVehicle->pAssocArray[i].flags);

                    m_pStructure->m_pXtraAtomic[m_pStructure->m_numXtraAtomics++] = pAtomic;
                }
            }
        }

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_PARENT_WHEEL | VEHCOMP_PARENT_CLONE))
        {
            RwObjectIdAssoc assoc;

            assoc.pObject = NULL;
            assoc.id = pVehicle->pAssocArray[i].hierId;
            RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromIdCB, &assoc);
            pFrame = (RwFrame *)assoc.pObject;

            while (pFrame)
            {
                if (GetFirstObject(pFrame))
                {
                    if (pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL)
                        pParentWheelAtomic = (RpAtomic *)GetFirstObject(pFrame);
                    else
                        pParentCloneAtomic = (RpAtomic *)GetFirstObject(pFrame);
                    break;
                }

                pFrame = GetFirstChild(pFrame);
            }
        }
        i++;
    }

    i = 0;
    while (pVehicle->pAssocArray[i].pName != NULL)
    {
        RwObjectIdAssoc assoc;

        if (pVehicle->pAssocArray[i].flags & (VEHCOMP_POSITION | VEHCOMP_EXTRA | VEHCOMP_UPGRADE_POSN))
        {
            i++;
            continue;
        }

        assoc.pObject = NULL;
        assoc.id = pVehicle->pAssocArray[i].hierId;
        RwFrameForAllChildren(RpClumpGetFrame((RpClump *)m_pRwObject), FindFrameFromIdCB, &assoc);

        if (assoc.pObject != NULL)
        {
            if (pVehicle->pAssocArray[i].flags & VEHCOMP_DOOR)
                m_numDoors++;

            if (pVehicle->pAssocArray[i].flags & VEHCOMP_DAMAGEABLE)
            {
                RpAtomic *pAtomics[2] = {NULL, NULL};

                RwFrameForAllChildren((RwFrame *)assoc.pObject, CollapseFramesCB, assoc.pObject);
                RwFrameUpdateObjects((RwFrame *)assoc.pObject);

                RwFrameForAllObjects((RwFrame *)assoc.pObject, GetOkAndDamagedAtomicCB, pAtomics);
                if (pAtomics[0] && pAtomics[1])
                {
                    RpAtomicSetRenderCallBack(pAtomics[1], RpAtomicGetRenderCallBack(pAtomics[0]));

                    m_pStructure->m_nFlagDamageModelsAvailable |= (1 << pVehicle->pAssocArray[i].hierId);
                }
            }

            SetVehicleComponentFlags((RwFrame *)assoc.pObject, pVehicle->pAssocArray[i].flags);

            if (pVehicle->pAssocArray[i].flags & (VEHCOMP_WHEEL | VEHCOMP_PARENT_WHEEL))
            {
                if (pParentWheelAtomic)
                {
                    if (!(pVehicle->pAssocArray[i].flags & VEHCOMP_PARENT_WHEEL))
                    {
                        pAtomic = RpAtomicClone(pParentWheelAtomic);
                        RpAtomicSetFrame(pAtomic, (RwFrame *)assoc.pObject);
                        RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);

                        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);

                    }
                    else
                    {
                        RwFrameForAllChildren((RwFrame *)assoc.pObject, CollapseFramesCB, assoc.pObject);
                        RwFrameUpdateObjects((RwFrame *)assoc.pObject);
                        CVisibilityPlugins::SetAtomicRenderCallback(pParentWheelAtomic,
                                                                    CVisibilityPlugins::RenderWheelAtomicCB);
                    }

                    // Fix from SilentPatch (MIT, by Silent): dual rear wheels (MF_DOUBLE_REAR_WHEELS: the Yosemite, the
                    // Tanker and others) show. PC set the extra wheel's matrix to the identity and then moved it, but
                    // left it marked as the identity (rwMATRIXINTERNALIDENTITY), so RenderWare skipped the move and
                    // drew the extra wheel inside the other; RwMatrixUpdate clears the mark. A trailer's front wheels
                    // are doubled too, the parent wheel (wheel_rf_dummy) with them, as SilentPatch does
                    if ((m_vehicleType == VEHICLE_TYPE_TRAILER || (pVehicle->pAssocArray[i].hierId != CAR_WHEEL_RF &&
                                                                    pVehicle->pAssocArray[i].hierId != CAR_WHEEL_LF)) &&
                        (pHandling->mFlags & MF_DOUBLE_REAR_WHEELS))
                    {
                        pAtomic = RpAtomicClone(pParentWheelAtomic);
                        RwFrame *pExtraFrame = RwFrameCreate();
                        RpAtomicSetFrame(pAtomic, pExtraFrame);
                        RwFrameAddChild((RwFrame *)assoc.pObject, pExtraFrame);
                        RwMatrix *pExtraMatrix = RwFrameGetMatrix(pExtraFrame);
                        RwMatrixSetIdentityMacro(pExtraMatrix);
                        static float DOUBLE_WHEEL_POS_MULT = 1.15f;
                        pExtraMatrix->pos.x = -0.25f * DOUBLE_WHEEL_POS_MULT;
                        RwMatrixUpdate(pExtraMatrix);

                        RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);

                        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
                    }
                }
            }
            else if ((pVehicle->pAssocArray[i].flags & VEHCOMP_CLONE) && pParentCloneAtomic)
            {
                pAtomic = RpAtomicClone(pParentCloneAtomic);
                RpAtomicSetFrame(pAtomic, (RwFrame *)assoc.pObject);
                RpClumpAddAtomic((RpClump *)m_pRwObject, pAtomic);
                CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, CVisibilityPlugins::RenderWheelAtomicCB);
            }
        }
        i++;
    }
}

// Takes a txd's name and slot: a txd named after a vehicle with digits on the end is one of its remaps. LoadCdDirectory calls it.
void AddVehicleRemapTxd(const char *pName, int32 txdIndex)
{
    char modelName[24];
    int32 length = (int32)strlen(pName);

    if (isdigit(pName[length - 1]))
    {
        int32 i = length - 2;

        while (isdigit(pName[i]))
            i--;

        i++;
        strncpy(modelName, pName, i);
        modelName[i] = 0;

        CBaseModelInfo *pModelInfo =
            CModelInfo::GetModelInfo(modelName, MODEL_LANDSTAL, VEHICLE_REMAP_SEARCH_LAST_MODEL);

        if (pModelInfo && pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
            ((CVehicleModelInfo *)pModelInfo)->AddRemap(txdIndex);
    }
}

void CVehicleModelInfo::GetWheelPosn(int32 num, CVector &posn, bool bSkipTransforms)
{
    RwFrame *pFrame;
    pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, wheelIds[num]);

    if (m_vehicleType == VEHICLE_TYPE_PLANE && !bSkipTransforms)
    {
        RwMatrix *pNodeLTM = RwMatrixCreate();
        *pNodeLTM = *RwFrameGetMatrix(pFrame);

        for (pFrame = RwFrameGetParent(pFrame); pFrame; pFrame = RwFrameGetParent(pFrame))
            RwMatrixTransform(pNodeLTM, RwFrameGetMatrix(pFrame), rwCOMBINEPOSTCONCAT);

        posn = *(CVector *)&pNodeLTM->pos;

        RwMatrixDestroy(pNodeLTM);
    }
    else
    {
        RwMatrix *pMat = RwFrameGetMatrix(pFrame);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;
    }
}

bool CVehicleModelInfo::GetOriginalCompPosition(CVector &posn, int32 nId)
{
    RwFrame *pFrame;
    pFrame = CClumpModelInfo::GetFrameFromId((RpClump *)m_pRwObject, nId);

    if (pFrame)
    {
        RwMatrix *pMat = RwFrameGetMatrix(pFrame);
        posn.x = pMat->pos.x;
        posn.y = pMat->pos.y;
        posn.z = pMat->pos.z;

        return true;
    }

    return false;
}

bool IsValidCompRule(int32 rule)
{
    switch (rule)
    {
    case COMPRULE_ONE_OF_IF_RAIN:
        if (CWeather::OldWeatherType != WEATHER_RAINY_COUNTRYSIDE && CWeather::NewWeatherType != WEATHER_RAINY_COUNTRYSIDE &&
            CWeather::OldWeatherType != WEATHER_RAINY_SF && CWeather::NewWeatherType != WEATHER_RAINY_SF)
            return false;
    }

    return true;
}

int32 GetListOfComponentsNotUsedByRules(uint32 mask, int32 numComps, int32 *pArray)
{
    int32 value;
    int32 array[NUM_VEHICLE_EXTRAS] = {0, 1, 2, 3, 4, 5};
    int32 i;
    int32 count = 0;

    // the first rule's extras (and any extra at all for rule 4, any of the first five) are taken
    if (((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) &&
        IsValidCompRule((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK))
    {
        if (((mask >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) == COMPRULE_ANY)
            return 0;

        for (i = 0; i < COMPRULE_MAX_COMPS; i++)
        {
            value = (mask >> (COMPRULE_COMP_BITS * i)) & COMPRULE_COMP_MASK;
            if (value != COMPRULE_NO_COMP)
                array[value] = COMPRULE_NO_COMP;
        }
    }

    // and the second rule's
    if ((mask >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)) &&
        IsValidCompRule(mask >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)))
    {
        for (i = 0; i < COMPRULE_MAX_COMPS; i++)
        {
            value = (mask >> (COMPRULE_COMP_BITS * i + COMPRULE_SECOND_SHIFT)) & COMPRULE_COMP_MASK;
            if (value != COMPRULE_NO_COMP)
                array[value] = COMPRULE_NO_COMP;
        }
    }

    for (i = 0; i < numComps; i++)
    {
        if (array[i] != COMPRULE_NO_COMP)
        {
            *pArray++ = i;
            count++;
        }
    }

    return count;
}

int32 CountCompsInRule(int32 comps)
{
    int32 count = 0;

    while (comps)
    {
        if ((comps & COMPRULE_COMP_MASK) != COMPRULE_NO_COMP)
            count++;
        comps >>= COMPRULE_COMP_BITS;
    }

    return count;
}

int32 ChooseComponent(int32 rule, int32 comps)
{
    int32 numComps;
    int32 rnd;

    switch (rule)
    {
    case COMPRULE_ONE_OF:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(0, numComps);
        return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
    case COMPRULE_ONE_OF_IF_RAIN:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(0, numComps);
        return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
    case COMPRULE_ONE_OF_OR_NONE:
        numComps = CountCompsInRule(comps);
        rnd = CGeneral::GetRandomNumberInRange(-1, numComps);
        if (rnd == -1)
            return -1;
        return (comps >> (COMPRULE_COMP_BITS * rnd)) & COMPRULE_COMP_MASK;
    case COMPRULE_ANY:
        // Fix from SilentPatch (MIT, by Silent): any of the six extras. PC's range, 0 to COMPRULE_ANY_NUM_EXTRAS (5),
        // is 0 to 4 (the int GetRandomNumberInRange leaves out its max), so extra6 was never picked
        return CGeneral::GetRandomNumberInRange(0, NUM_VEHICLE_EXTRAS);
    }

    return -1;
}

int32 CVehicleModelInfo::ChooseComponent()
{
    int32 compArray[NUM_VEHICLE_EXTRAS];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[0] != -2)
    {
        index = ms_compsToUse[0];
        ms_compsToUse[0] = -2;
        return index;
    }

    if (((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) &&
        IsValidCompRule((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK))
        index = ::ChooseComponent((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK,
                                  m_compRules & COMPRULE_COMPS_MASK);
    else if (CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

int32 CVehicleModelInfo::ChooseSecondComponent()
{
    int32 compArray[NUM_VEHICLE_EXTRAS];
    int32 number;
    int32 index = -1;

    if (ms_compsToUse[1] != -2)
    {
        index = ms_compsToUse[1];
        ms_compsToUse[1] = -2;
        return index;
    }

    if ((m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)) &&
        IsValidCompRule(m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT)))
        index = ::ChooseComponent(m_compRules >> (COMPRULE_SECOND_SHIFT + COMPRULE_KIND_SHIFT),
                                  (m_compRules >> COMPRULE_SECOND_SHIFT) & COMPRULE_COMPS_MASK);
    else if (((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) &&
             IsValidCompRule((m_compRules >> COMPRULE_KIND_SHIFT) & COMPRULE_COMP_MASK) &&
             CGeneral::GetRandomNumberInRange(0, 3) < 2)
    {
        number = GetListOfComponentsNotUsedByRules(m_compRules, m_pStructure->m_numXtraAtomics, compArray);
        if (number)
            index = compArray[CGeneral::GetRandomNumberInRange(0, number)];
    }

    return index;
}

bool CVehicleModelInfo::IsUpgradeAvailable(VehicleUpgradePosn upgrade)
{
    return m_pStructure->m_upgrades[upgrade].parentCompId >= 0;
}

RpMaterial *CVehicleModelInfo::SetEditableMaterialsCB(RpMaterial *pMat, void *pData)
{
    MATERIAL_WORD **ppData = (MATERIAL_WORD **)pData;
    int32 index;
    uint32 matCol = *(uint32 *)RpMaterialGetColor(pMat) & VEHICLE_MATCOL_MASK;

    if (ms_pRemapTexture && RpMaterialGetTexture(pMat) && RpMaterialGetTexture(pMat)->name[0] == '#')
    {
        STORE_MATERIAL_VALUE(ppData, &pMat->texture);
        pMat->texture = ms_pRemapTexture;
    }

    if (RpMaterialGetTexture(pMat) == ms_pLightsTexture)
    {
        index = -1;

        if (matCol == VEHICLE_MATCOL_LIGHT_FRONT_LEFT)
            index = FRONT_LEFT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_FRONT_RIGHT)
            index = FRONT_RIGHT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_REAR_LEFT)
            index = REAR_LEFT_LIGHT;
        else if (matCol == VEHICLE_MATCOL_LIGHT_REAR_RIGHT)
            index = REAR_RIGHT_LIGHT;

        STORE_MATERIAL_VALUE(ppData, RpMaterialGetColor(pMat));

        *(uint32 *)RpMaterialGetColor(pMat) |= VEHICLE_MATCOL_MASK;

        if (index != -1 && ms_lightsOn[index])
        {
            STORE_MATERIAL_VALUE(ppData, &pMat->texture);
            STORE_MATERIAL_VALUE(ppData, &pMat->surfaceProps);
            // Fix from SilentPatch (MIT, by Silent): vehicle lights no longer get dark after they were first lit. The
            // save above keeps only the surface properties' first word (ambient), but the next line replaces all
            // three with gLightSurfProps' (specular and diffuse 0), so ResetEditableMaterials left the light's
            // material with the lit diffuse and specular for good. The other two words are saved as well.
            STORE_MATERIAL_VALUE(ppData, &pMat->surfaceProps.specular);
            STORE_MATERIAL_VALUE(ppData, &pMat->surfaceProps.diffuse);
            pMat->texture = ms_pLightsOnTexture;
            pMat->surfaceProps = gLightSurfProps;
        }
    }
    else
    {
        if (matCol == VEHICLE_MATCOL_PRIMARY)
            index = ms_currentCol[0];
        else if (matCol == VEHICLE_MATCOL_SECONDARY)
            index = ms_currentCol[1];
        else if (matCol == VEHICLE_MATCOL_TERTIARY)
            index = ms_currentCol[2];
        else if (matCol == VEHICLE_MATCOL_QUATERNARY)
            index = ms_currentCol[3];
        else
            return pMat;

        STORE_MATERIAL_VALUE(ppData, RpMaterialGetColor(pMat));
        RpMaterialGetColor(pMat)->red = ms_vehicleColourTable[index].red;
        RpMaterialGetColor(pMat)->green = ms_vehicleColourTable[index].green;
        RpMaterialGetColor(pMat)->blue = ms_vehicleColourTable[index].blue;
    }

    return pMat;
}

RpMaterial *RemoveWindowAlphaCB(RpMaterial *pMat, void *pData)
{
    MATERIAL_WORD **ppData = (MATERIAL_WORD **)pData;

    if (RpMaterialGetColor(pMat)->alpha < 255)
    {
        STORE_MATERIAL_VALUE(ppData, RpMaterialGetColor(pMat));
        *(uint32 *)RpMaterialGetColor(pMat) = 0;
    }

    return pMat;
}

RpAtomic *CVehicleModelInfo::SetEditableMaterialsCB(RpAtomic *pAtomic, void *pData)
{
    if (RpAtomicGetFlags(pAtomic) & rpATOMICRENDER)
    {
        if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_DONTRENDERALPHA)
            RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), RemoveWindowAlphaCB, pData);

        RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEditableMaterialsCB, pData);
    }

    return pAtomic;
}

void CVehicleModelInfo::SetEditableMaterials(RpClump *pClump)
{
    MATERIAL_WORD *pData = gStoredMaterials;
    RpClumpForAllAtomics(pClump, SetEditableMaterialsCB, &pData);
    *pData = 0;
}

void CVehicleModelInfo::SetEditableMaterials(RpAtomic *pAtomic)
{
    MATERIAL_WORD *pData = gStoredMaterials;
    SetEditableMaterialsCB(pAtomic, &pData);
    *pData = 0;
}

void CVehicleModelInfo::ResetEditableMaterials(RpClump *pClump)
{
    MATERIAL_WORD *pData = gStoredMaterials;

    while (*pData)
    {
        u_native Address = *pData++;
        u_native Size = *pData++;
        if (Size == sizeof(u_native))
            *(u_native *)Address = *pData++;
        else
            *(uint32 *)Address = (uint32)*pData++;
    }
}

// FindEditableMaterialList's list of a model's dirt materials, filled in order
struct DirtMaterialList
{
    RpMaterial **ppMaterials;
    int32 num;
    int32 max;
};

static RpMaterial *FindDirtMaterialCB(RpMaterial *pMaterial, void *pData)
{
    DirtMaterialList *pList = (DirtMaterialList *)pData;
    RwTexture *pTexture = RpMaterialGetTexture(pMaterial);

    if (pTexture && rwstrcmp(RwTextureGetName(pTexture), "vehiclegrunge256") == 0 && pList->num < pList->max)
        pList->ppMaterials[pList->num++] = pMaterial;

    return pMaterial;
}

static RpAtomic *FindDirtMaterialsAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), FindDirtMaterialCB, pData);
    return pAtomic;
}

void CVehicleModelInfo::FindEditableMaterialList()
{
    // Fix from SilentPatch (MIT, by Silent): dirty cars get clean. PC's FindEditableMaterialList never fills
    // m_aDirtMaterials, so CCarFXRenderer::RemapDirt had nothing to give the vehicle's dirt level to, and every car
    // kept its model's own dirt texture. The model's and its extras' "vehiclegrunge256" materials go in it here, as
    // Android's has it (the stock models have 27 at most, of the 32 slots)
    const int32 maxDirtMaterials = sizeof(m_aDirtMaterials) / sizeof(m_aDirtMaterials[0]);
    DirtMaterialList dirtList = {m_aDirtMaterials, 0, maxDirtMaterials};

    RpClumpForAllAtomics(GetClump(), FindDirtMaterialsAtomicCB, &dirtList);
    for (int32 i = 0; i < m_pStructure->m_numXtraAtomics; i++)
        FindDirtMaterialsAtomicCB(m_pStructure->m_pXtraAtomic[i], &dirtList);
    for (int32 i = dirtList.num; i < maxDirtMaterials; i++)
        m_aDirtMaterials[i] = NULL;
    m_lastCol[0] = VEHICLE_COLOUR_NONE;
    m_lastCol[1] = VEHICLE_COLOUR_NONE;
    m_lastCol[2] = VEHICLE_COLOUR_NONE;
    m_lastCol[3] = VEHICLE_COLOUR_NONE;
}

void CVehicleModelInfo::SetVehicleColour(uint8 col1, uint8 col2, uint8 col3, uint8 col4)
{
    ms_currentCol[0] = col1;
    ms_currentCol[1] = col2;
    ms_currentCol[2] = col3;
    ms_currentCol[3] = col4;
    m_lastCol[0] = col1;
    m_lastCol[1] = col2;
    m_lastCol[2] = col3;
    m_lastCol[3] = col4;
}

void CVehicleModelInfo::ChooseVehicleColour(uint8 &col1, uint8 &col2, uint8 &col3, uint8 &col4, int32 inc)
{
    if (m_numPossibleColours == 0 || CCheat::IsCheatActive(CCheat::BLACKCARS_CHEAT))
    {
        col1 = 0;
        col2 = 0;
        col3 = 0;
        col4 = 0;
        return;
    }

    if (CCheat::IsCheatActive(CCheat::PINKCARS_CHEAT))
    {
        col1 = VEHICLE_COLOUR_PINK;
        col2 = VEHICLE_COLOUR_PINK;
        col3 = VEHICLE_COLOUR_PINK;
        col4 = VEHICLE_COLOUR_PINK;
        return;
    }

    m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
    col1 = m_possibleColours[0][m_lastColUsed];
    col2 = m_possibleColours[1][m_lastColUsed];
    col3 = m_possibleColours[2][m_lastColUsed];
    col4 = m_possibleColours[3][m_lastColUsed];

    if (m_numPossibleColours > 1)
    {
        CVehicle *pPlayerVehicle = FindPlayerVehicle();
        if (pPlayerVehicle && CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex()) == this)
        {
            if (pPlayerVehicle->m_colour1 == col1 && pPlayerVehicle->m_colour2 == col2 &&
                pPlayerVehicle->m_colour3 == col3 && pPlayerVehicle->m_colour4 == col4)
            {
                m_lastColUsed = (m_lastColUsed + inc) % m_numPossibleColours;
                col1 = m_possibleColours[0][m_lastColUsed];
                col2 = m_possibleColours[1][m_lastColUsed];
                col3 = m_possibleColours[2][m_lastColUsed];
                col4 = m_possibleColours[3][m_lastColUsed];
            }
        }
    }
}

int32 CVehicleModelInfo::GetNumRemaps()
{
    int32 count = 0;

    // A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). The remap is read before the bound is tested, so
    // a model with all NUM_VEHICLE_REMAPS paint jobs reads m_remaps[NUM_VEHICLE_REMAPS], past the array. That read is
    // undefined behaviour, and gcc (16, -O2) takes it as proof that the loop ends before it: it never reads the last
    // remap and counts at most NUM_VEHICLE_REMAPS - 1 (no stock vehicle has four, a mod's can). The bound first
    while (count < NUM_VEHICLE_REMAPS && m_remaps[count] != -1)
        count++;

    return count;
}

void CVehicleModelInfo::AddRemap(int16 txdIndex)
{
    int32 index = GetNumRemaps();
    m_remaps[index] = txdIndex;
}

void CVehicleModelInfo::AddWheelUpgrade(int32 wheelClass, int32 model)
{
    ms_upgradeWheels[wheelClass][ms_numWheelUpgrades[wheelClass]] = model;
    ms_numWheelUpgrades[wheelClass]++;
}

int32 CVehicleModelInfo::GetNumWheelUpgrades(int32 wheelClass)
{
    return ms_numWheelUpgrades[wheelClass];
}

int32 CVehicleModelInfo::GetWheelUpgrade(int32 wheelClass, int32 index)
{
    return ms_upgradeWheels[wheelClass][index];
}

void CVehicleModelInfo::DeleteVehicleColourTextures()
{
}

void CVehicleModelInfo::LoadEnvironmentMaps()
{
    char *environmentMapNames[6];

    int32 particleTxdId = CTxdStore::FindTxdSlot("particle");

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(particleTxdId);

    if (gpWhiteTexture == NULL)
    {
        gpWhiteTexture = RwTextureRead("white", NULL);
        gpWhiteTexture->name[0] = '@';
        *(uint8 *)&gpWhiteTexture->filterAddressing = rwFILTERLINEAR;
    }

    CTxdStore::PopCurrentTxd();
}

void CVehicleModelInfo::ShutdownEnvironmentMaps()
{
    initialised = false;

    RwTextureDestroy(gpWhiteTexture);
    gpWhiteTexture = NULL;

    if (pMatFxIdentityFrame)
        RwFrameDestroy(pMatFxIdentityFrame);
    pMatFxIdentityFrame = NULL;
}

RpMaterial *CVehicleModelInfo::GetMatFXEffectMaterialCB(RpMaterial *pMaterial, void *pData)
{
    if (RpMatFXMaterialGetEffects(pMaterial) != rpMATFXEFFECTNULL)
    {
        *(int32 *)pData = RpMatFXMaterialGetEffects(pMaterial);
        return NULL;
    }

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetEnvironmentMapAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEnvironmentMapCB, pData);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::SetEnvironmentMapCB(RpMaterial *pMaterial, void *pData)
{
    if ((uint32)(u_native)pData == ENVMAP_DISABLED)
    {
        RpMatFXMaterialSetEffects(pMaterial, rpMATFXEFFECTNULL);
        return pMaterial;
    }

    if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP)
    {
        RpMatFXMaterialSetEnvMapFrame(pMaterial, pMatFxIdentityFrame);

        if (RpMaterialGetTexture(pMaterial) == NULL)
            RpMaterialSetTexture(pMaterial, gpWhiteTexture);

        RpMatFXMaterialSetEnvMapCoefficient(pMaterial, fEnvMapCoefficient);
    }

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetEnvMapCoeffAtomicCB(RpAtomic *pAtomic, void *pData)
{
    RpGeometryForAllMaterials(RpAtomicGetGeometry(pAtomic), SetEnvMapCoeffCB, pData);

    return pAtomic;
}

RpMaterial *CVehicleModelInfo::SetEnvMapCoeffCB(RpMaterial *pMaterial, void *pData)
{
    UInt32 coeff = (uint32)(u_native)pData;

    if (RpMatFXMaterialGetEffects(pMaterial) == rpMATFXEFFECTENVMAP)
        RpMatFXMaterialSetEnvMapCoefficient(pMaterial, (RwReal)coeff / ENVMAP_COEFF_SCALE);

    return pMaterial;
}

RpAtomic *CVehicleModelInfo::SetRenderPipelinesCB(RpAtomic *pAtomic, void *pData)
{
    return pAtomic;
}

void CVehicleModelInfo::SetRenderPipelines()
{
    CCarFXRenderer::CustomCarPipeClumpSetup((RpClump *)m_pRwObject);

    if (pMatFxIdentityFrame == NULL)
    {
        RwV3d axis = {1.0f, 0.0f, 0.0f};

        pMatFxIdentityFrame = RwFrameCreate();
        RwMatrixRotate(RwFrameGetMatrix(pMatFxIdentityFrame), &axis, 60.0f, rwCOMBINEREPLACE);

        RwFrameUpdateObjects(pMatFxIdentityFrame);
        RwFrameGetLTM(pMatFxIdentityFrame);
    }
}

void CVehicleModelInfo::SetCarCustomPlate()
{
    pCustomPlateMaterial = NULL;
    SetCustomCarPlateText(NULL);
    SetCustomCarPlateDesign(CARPLATE_DESIGN_DEFAULT);

}

char *CVehicleModelInfo::GetCustomCarPlateText()
{
    if (tabCustomPlateText[0] == 0)
        return NULL;

    return tabCustomPlateText;
}

void CVehicleModelInfo::SetCustomCarPlateText(char *pText)
{
    if (pText)
        strncpy(tabCustomPlateText, pText, CARPLATE_NUM_CHARS);
    else
        tabCustomPlateText[0] = 0;
}

// The else round everything after the boat test keeps that test's return 0, which the others jump back to, and the back
// seat's own test, written the positive way, keeps its own copy at the end
int32 CVehicleModelInfo::GetMaximumNumberOfPassengersFromNumberOfDoors(int32 model_index)
{
    UInt8 num_of_doors;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(model_index);

    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BOAT)
        return 0;
    else
    {
        if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_TRAILER)
            return 0;

        if (model_index == -1)
            num_of_doors = 3;
        else if (model_index == MODEL_FIRETRUK || model_index == MODEL_JOURNEY)
            num_of_doors = 2;
        else if (model_index == MODEL_HUNTER)
            num_of_doors = 1;
        else
            num_of_doors = pModelInfo->GetNumberOfDoors();

        if (num_of_doors == 0)
        {
            if (pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BIKE || pModelInfo->GetVehicleClass() == VEHICLE_TYPE_BMX ||
                pModelInfo->GetVehicleClass() == VEHICLE_TYPE_QUADBIKE || (pHandling->mFlags & MF_TANDEM_SEATING))
            {
                CVector vecSeatPos = pModelInfo->GetBackSeatPosn();
                if (vecSeatPos.x != 0.0f || vecSeatPos.y != 0.0f || vecSeatPos.z != 0.0f)
                    return 1;
                return 0;
            }
            else if (model_index == MODEL_RCBANDIT || model_index == MODEL_RCTIGER)
                return 0;

            return 1;
        }

        if (pHandling->mFlags & MF_TANDEM_SEATING)
            return MAX(0, (num_of_doors - 2) / 2);

        if (model_index == MODEL_COACH || model_index == MODEL_BUS)
            return 8;

        return num_of_doors - 1;
    }
}

// The material comparison, out of line at 4c8b00 and inlined into AddUniqueMaterialToList's loop: whatever it found, it
// returns false, as its out-of-line copy compares the texture, colour and pipeline, loads the specular term and gives
// false either way. So the search loop is left with no body (add ecx, 4; dec eax; jne) and every material is appended,
// as Android's comment on AddUniqueMaterialToList says
// real name unknown: named from what it does: AddUniqueMaterialToList's comparison (was sub_4C8B00)
static bool AreMaterialsEqual(RpMaterial *pMaterial1, RpMaterial *pMaterial2)
{
    // Android's if has an empty body, which cl drops, comparison and all, before inlining. The original's last
    // compare ends in a bare `fnstsw ax`: its jump went only once the cross-jumper merged this `return false` into the
    // one below (`merge sunk` in the block log, after register allocation), so the test had a body that compiles the same
    if (pMaterial1->texture == pMaterial2->texture && *(uint32 *)&pMaterial1->color == *(uint32 *)&pMaterial2->color &&
        pMaterial1->pipeline == pMaterial2->pipeline &&
        pMaterial1->surfaceProps.specular == pMaterial2->surfaceProps.specular)
        return false;

    return false;
}

// Android's, which is void there; the out-of-line copy at 4c8b30 returns 0 (xor eax, eax) after the append
static int32 AddUniqueMaterialToList(RpMaterialList *pMatList, RpMaterial *pMat)
{
    for (int32 i = 0; i < pMatList->numMaterials; i++)
    {
        if (AreMaterialsEqual(pMatList->materials[i], pMat))
            return i;
    }

    _rpMaterialListAppendMaterial(pMatList, pMat);

    return 0;
}

// The early return is the original's: Android's if round the loop gives two copies of the return
static RpAtomic *UseReducedMaterialListCB(RpAtomic *pAtomic, void *pData)
{
    RpMaterialList *pMatList = (RpMaterialList *)pData;
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    RpMesh *pMesh = (RpMesh *)(pGeom->mesh + 1);

    if (CVisibilityPlugins::GetAtomicId(pAtomic) & VEHICLE_ATOMIC_UNIQUE_MATERIALS)
        return pAtomic;

    for (int32 i = 0; i < pGeom->mesh->numMeshes; i++)
    {
        RpMaterial *pMat = pMesh->material;
        AddUniqueMaterialToList(pMatList, pMat);
        pMesh++;
    }

    return pAtomic;
}

void CVehicleModelInfo::ReduceMaterialsInVehicle()
{
    RpMaterialList matList;
    RpClump *pClump = GetClump();

    CMemoryMgr::LockScratchPad();
    CMemoryMgr::InitScratchPad();

    matList.space = 20;
    matList.materials = (RpMaterial **)CMemoryMgr::Malloc(20 * sizeof(RpMaterial *), 0);
    matList.numMaterials = 0;

    uint32 time = CTimer::GetCurrentTimeInCycles();

    RpClumpForAllAtomics(pClump, UseReducedMaterialListCB, &matList);
    for (int32 i = 0; i < m_pStructure->m_numXtraAtomics; i++)
        UseReducedMaterialListCB(m_pStructure->m_pXtraAtomic[i], &matList);

    // timing left over from development: nothing reads it
    time = CTimer::GetCurrentTimeInCycles() - time;

    float timef = (float)time / CTimer::GetCyclesPerMillisecond();

    _rpMaterialListDeinitialize(&matList);

    CMemoryMgr::ReleaseScratchPad();

    CVisibilityPlugins::ClearClumpForAllAtomicsFlag(pClump, VEHICLE_ATOMIC_UNIQUE_MATERIALS);
}

void CVehicleModelInfo::SetupLightFlags(CVehicle *pVehicle)
{
    ms_lightsOn[FRONT_RIGHT_LIGHT] = pVehicle->m_bLightOnFR;
    ms_lightsOn[FRONT_LEFT_LIGHT] = pVehicle->m_bLightOnFL;
    ms_lightsOn[REAR_RIGHT_LIGHT] = pVehicle->m_bLightOnRR;
    ms_lightsOn[REAR_LEFT_LIGHT] = pVehicle->m_bLightOnRL;
}
