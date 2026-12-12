#include "BaseModelInfo.h"
#include "ModelInfo.h"
#include "TimeModelInfo.h"
#include "../Collision/ColModel.h"
#include "../Renderer/2DEffect.h"
#include "../RwStuff/TxdStore.h"


CBaseModelInfo::CBaseModelInfo()
    : m_numRefs(0),
      m_txdIndex(-1)
{
}

void CBaseModelInfo::Init()
{
    m_numRefs = 0;
    m_txdIndex = -1;
    m_pColModel = NULL;
    m_n2dEffects = -1;
    m_num2dEffects = 0;
    m_dynamicIndex = -1;
    m_lodDistance = MI_DEFAULT_LOD_DISTANCE;
    m_pRwObject = NULL;
    m_flags = 0;
    SetOwnsColModel(true);
    // the flag set in place, SetIsBackFaceCulled(true)'s body, where Android calls it: the original has
    // SetIsBackFaceCulled's copy (5b32c0) among FileLoader_overlay.cpp's and none among this file's, which has
    // SetOwnsColModel's (4c4a10). libGTASA's rows can't tell (both stores fold into the one at line 36) (#3751)
    m_flags |= MI_IS_BACKFACE_CULLED;
}

void CBaseModelInfo::Shutdown()
{
    DeleteRwObject();
    DeleteCollisionModel();
    SetOwnsColModel(true);

    m_n2dEffects = -1;
    m_num2dEffects = 0;
    m_dynamicIndex = -1;
    m_txdIndex = -1;
}

void CBaseModelInfo::SetTexDictionary(const char *pName)
{
    m_txdIndex = CTxdStore::FindTxdSlot(pName);
    if (m_txdIndex == -1)
        m_txdIndex = CTxdStore::AddTxdSlot(pName);
}

void CBaseModelInfo::ClearTexDictionary()
{
    m_txdIndex = -1;
}

void CBaseModelInfo::AddTexDictionaryRef()
{
    CTxdStore::AddRef(m_txdIndex);
}

void CBaseModelInfo::RemoveTexDictionaryRef()
{
    CTxdStore::RemoveRef(m_txdIndex);
}

void CBaseModelInfo::AddRef()
{
    m_numRefs++;
    AddTexDictionaryRef();
}

void CBaseModelInfo::RemoveRef()
{
    m_numRefs--;
    RemoveTexDictionaryRef();
}

void CBaseModelInfo::SetColModel(CColModel *pColModel, bool bOwnColModel)
{
    m_pColModel = pColModel;
    SetOwnsColModel(bOwnColModel);

    if (bOwnColModel)
    {
        CTimeInfo *pTimeInfo = GetTimeInfo();
        if (pTimeInfo)
        {
            int32 otherModel = pTimeInfo->GetOtherTimeModel();
            if (otherModel != -1)
            {
                CBaseModelInfo *pOtherModel = CModelInfo::GetModelInfo(otherModel);
                pOtherModel->SetColModel(pColModel, false);
            }
        }
    }
}

void CBaseModelInfo::DeleteCollisionModel()
{
    if (m_pColModel && GetOwnsColModel())
    {
        delete m_pColModel;
    }

    m_pColModel = NULL;
}

void CBaseModelInfo::Init2dEffects()
{
    m_n2dEffects = -1;
    m_num2dEffects = 0;
}

C2dEffect *CBaseModelInfo::Get2dEffect(int32 i)
{
    RpGeometry *pGeom = NULL;
    int32 num2dEffects = m_num2dEffects;

    if (GetRwModelType() == rpATOMIC && GetRwObject())
    {
        RpAtomic *pAtomic = (RpAtomic *)GetRwObject();
        pGeom = RpAtomicGetGeometry(pAtomic);
        num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
    }
    else if (GetRwModelType() == rpCLUMP && GetRwObject())
    {
        RpAtomic *pAtomic = Get2DEffectAtomic((RpClump *)GetRwObject());
        if (pAtomic)
        {
            pGeom = RpAtomicGetGeometry(pAtomic);
            num2dEffects -= RpGeometryGetNum2dEffects(pGeom);
        }
    }

    if (i >= num2dEffects)
        return RpGeometryGet2dEffect(pGeom, i - num2dEffects);

    C2dEffect *pEff = &CModelInfo::Get2dEffectStore().FirstElement()[m_n2dEffects + i];
    return pEff;
}

void CBaseModelInfo::Add2dEffect(C2dEffect *pEffect)
{
    if (m_n2dEffects < 0)
    {
        m_n2dEffects = pEffect - CModelInfo::Get2dEffectStore().FirstElement();
        m_num2dEffects = 1;
    }
    else
    {
        m_num2dEffects++;
    }
}
