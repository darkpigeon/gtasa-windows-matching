#include "ObjectData.h"
#include "Object.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"

CObjectInfo CObjectData::ms_aObjectInfo[NUM_OBJECT_INFOS];

void CObjectData::SetObjectData(int32 nModelIndex, CObject &obj)
{
    if (CModelInfo::GetModelInfo(nModelIndex)->IsDynamic())
    {
        CObjectInfo &info = ms_aObjectInfo[CModelInfo::GetModelInfo(nModelIndex)->GetDynamicIndex()];
        obj.m_pObjectInfo = &info;

        obj.SetMass(info.m_fMass);
        obj.SetTurnMass(info.m_fTurnMass);
        obj.SetAirResistance(info.m_fAirResistance);
        obj.SetElasticity(info.m_fElasticity);
        obj.SetBuoyancyConstant(info.m_fBuoyancyConstant);
        obj.SetDamageEffect(info.m_nCollisionDamageEffect);

        if (info.m_fMass >= OBJECT_INFINITE_MASS_MIN)
        {
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nPhysicalFlags.bDoGravity = false;

            if (info.m_nCollisionDamageEffect == D_EFFECT_NONE)
                obj.SetIgnoresExplosions(true);
        }

        // Android switches on m_nCollisionSpecial: cl 13 compiles that switch 107 bytes off, this chain exactly
        if (info.m_nCollisionSpecial == OB_COL_SWINGDOOR)
        {
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nObjectFlags.bWasDoorLocked = false;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
        }
        else if (info.m_nCollisionSpecial == OB_COL_LOCKDOOR)
        {
            obj.m_nPhysicalFlags.bDoorPhysics = true;
            obj.m_nPhysicalFlags.bInfiniteMass = true;
            obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
            obj.m_nObjectFlags.bWasDoorLocked = true;
            obj.m_nObjectFlags.bDoorOpenedEnough = false;
        }
        else if (info.m_nCollisionSpecial == OB_COL_HANGING)
        {
            obj.m_nPhysicalFlags.bHangingPhysics = true;
            // a hanging object's centre of mass sits near its bottom, Android's 0.8f (#4452)
            obj.SetCentreOfMass(0.0f, 0.0f, CModelInfo::GetColModel(nModelIndex).GetBoundBoxMin().z * 0.8f);
        }
        else if (info.m_nCollisionSpecial == OB_COL_POOLBALL)
        {
            obj.m_nPhysicalFlags.bPoolBallPhysics = true;
            obj.m_nPhysicalFlags.bDoGravity = false;
        }
    }
    else
    {
        obj.m_pObjectInfo = &ms_aObjectInfo[OBJECT_INFO_DEFAULT];
        obj.m_fMass = OBJECT_INFINITE_MASS;  // not SetMass: the original inlines no SetMass here (its DWARF)
        obj.SetTurnMass(OBJECT_INFINITE_MASS);
        obj.m_nPhysicalFlags.bInfiniteMass = true;
        obj.m_nPhysicalFlags.bInfiniteMassFixed = true;
        obj.m_nPhysicalFlags.bDoGravity = false;
        obj.SetIgnoresExplosions(true);
    }
}
