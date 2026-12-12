#pragma once

class CColModel;

#define NUM_CUTOBJ_COLMODELS 20  // name ours, not the original's (unconfirmed)

class CTempColModels
{
public:
    static CColModel ms_colModelBBox;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3377).
    // the original's array is 4-aligned in TempColModels.cpp's .bss (968a30, at +0x34), which cl 13
    // only gives a dynamically initialised static member of 64 bytes or more with this on its declaration
    static __declspec(align(4)) CColModel ms_colModelCutObj[NUM_CUTOBJ_COLMODELS];
    static CColModel ms_colModelPed1;
    static CColModel ms_colModelPed2;
    static CColModel ms_colModelDoor1;
    static CColModel ms_colModelBumper1;
    static CColModel ms_colModelPanel1;
    static CColModel ms_colModelBonnet1;
    static CColModel ms_colModelBoot1;
    static CColModel ms_colModelWheel1;
    static CColModel ms_colModelBodyPart1;
    static CColModel ms_colModelBodyPart2;
    static CColModel ms_colModelWeapon;

    static void Initialise();
    static void Shutdown();
};
