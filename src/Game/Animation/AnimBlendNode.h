// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

class CAnimBlendAssociation;
class CAnimBlendSequence;
class CQuaternion;
class CVector;
#ifdef PLATFORM_PSP
struct CAnimBlendPlayer;
#endif

class CAnimBlendNode
{
    float m_fTheta;
    float m_fOOSinTheta;
    int16 m_iCurrentFrame;
    int16 m_iPreviousFrame;
    float m_fTimeRemaining;
    CAnimBlendSequence *m_pSequence;
    CAnimBlendAssociation *m_pAssociation;
#ifdef PLATFORM_PSP
    CAnimBlendPlayer *m_pPlayer;
#endif

public:
    void Init();
#ifdef PLATFORM_PSP
    void Destroy();
    void ClearPlayerOnCopy() { m_pPlayer = NULL; }
    void SetSequence(CAnimBlendSequence *pSequence)
    {
        if (pSequence == NULL && m_pPlayer != NULL)
            Destroy();
        m_pSequence = pSequence;
    }
#else
    void SetSequence(CAnimBlendSequence *pSequence) { m_pSequence = pSequence; }
#endif
    CAnimBlendSequence *GetSequence() const { return m_pSequence; }
    void SetAssociation(CAnimBlendAssociation *pAssociation) { m_pAssociation = pAssociation; }
    CAnimBlendAssociation *GetAssociation() const { return m_pAssociation; }
    // libGTASA's DWARF declares this (AnimBlendNode.h:39); no libGTASA unit defines it
    float GetTimeRemaining();
    bool FindKeyFrame(float fCurrentTime);
    void GetEndTranslation(CVector &translation, float partialScale);
    void GetCurrentTranslation(CVector &translation, float partialScale);
    bool Update(CVector &translation, CQuaternion &rotation, float partialScale);
    bool UpdateTime();
    void CalcDeltas();
    bool UpdateCompressed(CVector &translation, CQuaternion &rotation, float partialScale);
    void CalcDeltasCompressed();
    void GetEndTranslationCompressed(CVector &translation, float partialScale);
    void GetCurrentTranslationCompressed(CVector &translation, float partialScale);
    bool SetupKeyFrameCompressed();
#ifdef PLATFORM_PSP
    // the PSP's crowd mode: the clock and keyframes advanced, nothing interpolated (AnimBlendUpdate.cpp)
    void PspAdvanceOnly(bool compressed);
#endif

private:
    bool NextKeyFrame();
    bool NextKeyFrameNoCalc();
    bool NextKeyFrameCompressed();
};
