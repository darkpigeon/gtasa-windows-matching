// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "Bike.h"

class CAnimBlendAssociation;
class CColModel;
class CEntity;
class CPed;

// 0x838 bytes
class CBmx : public CBike
{
public:
    float m_fControlJump;  // 0x814
    float m_fControlPedaling;  // 0x818
    float m_fSprintLeanAngle;  // 0x81c
    float m_fCrankAngle;  // 0x820
    float m_fPedalAngleL;  // 0x824
    float m_fPedalAngleR;  // 0x828
    float m_fMidWheelDistY;  // 0x82c
    float m_fMidWheelFracY;  // 0x830
    bool m_bIsFreewheeling;  // 0x834
    CBmx(int, UInt8);
    virtual ~CBmx();  // vtable 0
    virtual void ProcessControl();  // vtable 10
    virtual bool ProcessAI(uint32 &nProcContFlags);  // vtable 66
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);  // vtable 46
    void ProcessBunnyHop();
    static void LaunchBunnyHopCB(CAnimBlendAssociation *pAnim, void *pData);
    void GetFrameOffset(float &fZOffset, float &fAngleOffset);
    virtual void PreRender();  // vtable 17
    virtual float FindWheelWidth(bool bRear);  // vtable 63: end of Bmx.cpp, FAKEMATCH (#4396)
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 44
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41: end of Bmx.cpp, FAKEMATCH (#4396)
};
