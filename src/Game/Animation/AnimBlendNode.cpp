#include "AnimBlendNode.h"
#include "AnimBlendAssociation.h"
#include "AnimBlendSequence.h"
#include "../Maths/Quaternion.h"
#include "../Maths/Vector.h"

#ifdef PLATFORM_PSP

void CAnimBlendNode::Init()
{
    m_pAssociation = NULL;
    m_pSequence = NULL;
    m_pPlayer = NULL;
    m_fTimeRemaining = 0.0f;
    m_iPreviousFrame = -1;
    m_iCurrentFrame = -1;
}

void CAnimBlendNode::Destroy()
{
    if (m_pPlayer)
    {
        CAnimBlendPlayer::Free(m_pPlayer);
        m_pPlayer = NULL;
    }
}

bool CAnimBlendNode::UpdateTime()
{
    if (m_pSequence == NULL)
        return false;

    if (m_pPlayer == NULL || m_pPlayer->keyFrames != m_pSequence->m_pKeyFrames)
    {
        if (!FindKeyFrame(m_pAssociation->GetCurrentTime()))
            return false;
    }

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            return NextKeyFrameNoCalc();
    }

    return false;
}

void CAnimBlendNode::PspAdvanceOnly(bool)
{
    if (m_pSequence == NULL)
        return;

    if (m_pPlayer == NULL || m_pPlayer->keyFrames != m_pSequence->m_pKeyFrames)
    {
        if (!FindKeyFrame(m_pAssociation->GetCurrentTime()))
            return;
    }

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            NextKeyFrame();
    }
}

bool CAnimBlendNode::NextKeyFrameNoCalc()
{
    if (m_pPlayer == NULL || m_pPlayer->numFrames <= 1)
        return false;

    bool hasLooped = false;
    int32 guard = m_pPlayer->numFrames * 2 + 4;

    while (m_fTimeRemaining <= 0.0f && --guard > 0)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= m_pPlayer->numFrames)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                return false;
            }

            m_iCurrentFrame = 0;
            hasLooped = true;
        }

        m_pPlayer->AdvanceFrame();
        m_fTimeRemaining += m_pPlayer->GetNextTimeDelta();
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += (int16)m_pPlayer->numFrames;

    return hasLooped;
}

bool CAnimBlendNode::Update(CVector &translation, CQuaternion &rotation, float partialScale)
{
    bool hasLooped = false;

    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    rotation.x = 0.0f;
    rotation.y = 0.0f;
    rotation.z = 0.0f;
    rotation.w = 0.0f;

    if (m_pSequence == NULL)
        return false;

    if (m_pPlayer == NULL || m_pPlayer->keyFrames != m_pSequence->m_pKeyFrames)
    {
        if (!FindKeyFrame(m_pAssociation->GetCurrentTime()))
            return false;
    }

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            hasLooped = NextKeyFrame();
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        float kfDt = m_pPlayer->GetNextTimeDelta();
        float fAlpha = kfDt != 0.0f ? (kfDt - m_fTimeRemaining) / kfDt : 0.0f;

        if (m_pPlayer->flags & ABS_FLAG_HASTRANSLATION)
        {
            CVector vecTransDelta = m_pPlayer->GetNextTranslationDelta();
            translation = m_pPlayer->GetPrevTranslation() + vecTransDelta * fAlpha;
            translation *= blendAmount;
        }

        if (m_pPlayer->flags & ABS_FLAG_HASROTATION)
        {
            rotation.Slerp(m_pPlayer->GetPrevRotation(), m_pPlayer->GetNextRotation(), m_fTheta, m_fOOSinTheta,
                           fAlpha);
            rotation.Scale(blendAmount);
        }
    }

    return hasLooped;
}

bool CAnimBlendNode::NextKeyFrame()
{
    if (m_pPlayer == NULL || m_pPlayer->numFrames <= 1)
        return false;

    bool hasLooped = false;
    int32 guard = m_pPlayer->numFrames * 2 + 4;

    while (m_fTimeRemaining <= 0.0f && --guard > 0)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= m_pPlayer->numFrames)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                CalcDeltas();
                return false;
            }

            m_iCurrentFrame = 0;
            hasLooped = true;
        }

        m_pPlayer->AdvanceFrame();
        m_fTimeRemaining += m_pPlayer->GetNextTimeDelta();
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += (int16)m_pPlayer->numFrames;

    CalcDeltas();
    return hasLooped;
}

void CAnimBlendNode::CalcDeltas()
{
    if (m_pPlayer == NULL || !(m_pPlayer->flags & ABS_FLAG_HASROTATION))
        return;

    float fCosT = DotProduct(m_pPlayer->GetPrevRotation(), m_pPlayer->GetNextRotation());
    if (fCosT > 1.0f)
        fCosT = 1.0f;
    else if (fCosT < -1.0f)
        fCosT = -1.0f;

    m_fTheta = CMaths::ACos(fCosT);
    float fSinT = CMaths::Sin(m_fTheta);
    if (fSinT > 1e-6f)
    {
        m_fOOSinTheta = 1.0f / fSinT;
    }
    else
    {
        m_fTheta = 0.0f;
        m_fOOSinTheta = 0.0f;
    }
}

void CAnimBlendNode::GetCurrentTranslation(CVector &translation, float partialScale)
{
    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    if (m_pSequence == NULL)
        return;

    if (m_pPlayer == NULL || m_pPlayer->keyFrames != m_pSequence->m_pKeyFrames)
    {
        if (!FindKeyFrame(m_pAssociation->GetCurrentTime()))
            return;
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f && (m_pPlayer->flags & ABS_FLAG_HASTRANSLATION))
    {
        float kfDt = m_pPlayer->GetNextTimeDelta();
        float fAlpha = kfDt != 0.0f ? (kfDt - m_fTimeRemaining) / kfDt : 0.0f;
        CVector vecTransDelta = m_pPlayer->GetNextTranslationDelta();
        translation = m_pPlayer->GetPrevTranslation() + vecTransDelta * fAlpha;
        translation *= blendAmount;
    }
}

void CAnimBlendNode::GetEndTranslation(CVector &translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    if (m_pSequence == NULL)
        return;

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f && m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        translation = m_pSequence->GetEndTranslation() * blendAmount;
}

bool CAnimBlendNode::FindKeyFrame(float fCurrentTime)
{
    if (m_pSequence == NULL || m_pSequence->GetNumKeyFrames() < 1 || m_pSequence->m_pKeyFrames == NULL)
        return false;

    if (m_pPlayer == NULL)
    {
        m_pPlayer = CAnimBlendPlayer::Alloc();
        if (m_pPlayer == NULL)
            return false;
        m_pPlayer->Init(m_pSequence->m_pKeyFrames, m_pSequence->m_bitsFlag, m_pSequence->GetNumKeyFrames());
    }
    else if (m_pPlayer->keyFrames != m_pSequence->m_pKeyFrames)
    {
        m_pPlayer->Init(m_pSequence->m_pKeyFrames, m_pSequence->m_bitsFlag, m_pSequence->GetNumKeyFrames());
    }

    if (fCurrentTime < 0.0f)
        fCurrentTime = 0.0f;

    m_iCurrentFrame = 0;
    m_iPreviousFrame = 0;
    m_pPlayer->SeekToStart();

    if (m_pPlayer->numFrames == 1)
    {
        m_pPlayer->currentRotation = m_pPlayer->nextRotation;
        m_pPlayer->currentTranslation = m_pPlayer->nextTranslation;
        m_fTimeRemaining = 0.0f;
        CalcDeltas();
    }
    else
    {
        m_iCurrentFrame++;
        m_pPlayer->AdvanceFrame();

        int32 guard = m_pPlayer->numFrames * 2 + 4;
        while (fCurrentTime > m_pPlayer->GetNextTimeDelta() && --guard > 0)
        {
            fCurrentTime -= m_pPlayer->GetNextTimeDelta();

            if (m_iCurrentFrame + 1 >= m_pPlayer->numFrames)
            {
                if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
                {
                    CalcDeltas();
                    m_fTimeRemaining = 0.0f;
                    return false;
                }

                m_iCurrentFrame = 0;
                m_pPlayer->SeekToStart();
            }

            m_iPreviousFrame = m_iCurrentFrame;
            m_iCurrentFrame++;
            m_pPlayer->AdvanceFrame();
        }

        m_fTimeRemaining = m_pPlayer->GetNextTimeDelta() - fCurrentTime;
        if (m_fTimeRemaining < 0.0f)
            m_fTimeRemaining = 0.0f;
        CalcDeltas();
    }

    return true;
}

bool CAnimBlendNode::UpdateCompressed(CVector &translation, CQuaternion &rotation, float partialScale)
{
    return Update(translation, rotation, partialScale);
}

bool CAnimBlendNode::NextKeyFrameCompressed()
{
    return NextKeyFrame();
}

bool CAnimBlendNode::SetupKeyFrameCompressed()
{
    return FindKeyFrame(0.0f);
}

void CAnimBlendNode::CalcDeltasCompressed()
{
    CalcDeltas();
}

void CAnimBlendNode::GetCurrentTranslationCompressed(CVector &translation, float partialScale)
{
    GetCurrentTranslation(translation, partialScale);
}

void CAnimBlendNode::GetEndTranslationCompressed(CVector &translation, float partialScale)
{
    GetEndTranslation(translation, partialScale);
}

#else

void CAnimBlendNode::Init()
{
    m_pAssociation = NULL;
    m_pSequence = NULL;
    m_fTimeRemaining = 0.0f;
    m_iPreviousFrame = -1;
    m_iCurrentFrame = -1;
}

bool CAnimBlendNode::UpdateTime()
{
    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            return NextKeyFrameNoCalc();
    }

    return false;
}

#ifdef PLATFORM_PSP
void CAnimBlendNode::PspAdvanceOnly(bool compressed)
{
    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        // (with the deltas: the next full Update interpolates between these keyframes without working them out)
        if (m_fTimeRemaining <= 0.0f)
        {
            if (compressed)
                NextKeyFrameCompressed();
            else
                NextKeyFrame();
        }
    }
}
#endif

bool CAnimBlendNode::NextKeyFrameNoCalc()
{
    int32 numKeys = m_pSequence->GetNumKeyFrames();

    if (numKeys <= 1)
        return false;

    bool hasLooped = false;

    m_iPreviousFrame = m_iCurrentFrame;

    while (m_fTimeRemaining <= 0.0f)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= numKeys)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                return false;
            }

            m_iCurrentFrame = 0;
            hasLooped = true;
        }

        m_fTimeRemaining += m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime;
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += numKeys;

    return hasLooped;
}

bool CAnimBlendNode::Update(CVector &translation, CQuaternion &rotation, float partialScale)
{
    bool hasLooped = false;

    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    rotation.x = 0.0f;
    rotation.y = 0.0f;
    rotation.z = 0.0f;
    rotation.w = 0.0f;

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            hasLooped = NextKeyFrame();
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame *pKeyFrame1 = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0.0f)
            fAlpha = (pKeyFrame2->m_fDeltaTime - m_fTimeRemaining) / pKeyFrame2->m_fDeltaTime;
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector vecTransDelta = pKeyFrame2->m_vecTranslation - pKeyFrame1->m_vecTranslation;
            translation = pKeyFrame1->m_vecTranslation + vecTransDelta * fAlpha;
            translation *= blendAmount;
        }

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
        {
            rotation.Slerp(CQuaternion(pKeyFrame1->m_quatRotation), CQuaternion(pKeyFrame2->m_quatRotation), m_fTheta,
                           m_fOOSinTheta, fAlpha);
            rotation.Scale(blendAmount);
        }
    }

    return hasLooped;
}

bool CAnimBlendNode::NextKeyFrame()
{
    int32 numKeys = m_pSequence->GetNumKeyFrames();

    if (numKeys <= 1)
        return false;

    bool hasLooped = false;

    m_iPreviousFrame = m_iCurrentFrame;

    while (m_fTimeRemaining <= 0.0f)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= numKeys)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                return false;
            }

            m_iCurrentFrame = 0;
            hasLooped = true;
        }

        m_fTimeRemaining += m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime;
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += numKeys;

    CalcDeltas();

    return hasLooped;
}

void CAnimBlendNode::CalcDeltas()
{
    if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
    {
        const CAnimBlendKeyFrame *pKeyFrame = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);

        InitSlerp(CQuaternion(pKeyFrame->m_quatRotation), CQuaternion(pKeyFrame2->m_quatRotation), &m_fTheta,
                  &m_fOOSinTheta);
    }
}

void CAnimBlendNode::GetCurrentTranslation(CVector &translation, float partialScale)
{
    translation.x = 0.0f;
    translation.y = 0.0f;
    translation.z = 0.0f;

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame *pKeyFrame1 = &m_pSequence->GetKeyFrame(m_iPreviousFrame);
        const CAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0.0f)
            fAlpha = (pKeyFrame2->m_fDeltaTime - m_fTimeRemaining) / pKeyFrame2->m_fDeltaTime;
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector vecTransDelta = pKeyFrame2->m_vecTranslation - pKeyFrame1->m_vecTranslation;
            translation = pKeyFrame1->m_vecTranslation + vecTransDelta * fAlpha;
            translation *= blendAmount;
        }
    }
}

void CAnimBlendNode::GetEndTranslation(CVector &translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CAnimBlendKeyFrame *pKeyFrame1 = &m_pSequence->GetKeyFrame(m_pSequence->GetNumKeyFrames() - 1);

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            translation = pKeyFrame1->m_vecTranslation * blendAmount;
        }
    }
}

bool CAnimBlendNode::FindKeyFrame(float fCurrentTime)
{
    if (m_pSequence->GetNumKeyFrames() < 1)
        return false;

    m_iCurrentFrame = 0;
    m_iPreviousFrame = 0;

    if (m_pSequence->GetNumKeyFrames() == 1)
    {
        m_fTimeRemaining = 0.0f;
        CalcDeltas();
    }
    else
    {
        m_iCurrentFrame++;

        while (fCurrentTime > m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime)
        {
            fCurrentTime -= m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime;

            if (m_iCurrentFrame + 1 >= m_pSequence->GetNumKeyFrames())
            {
                if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
                {
                    CalcDeltas();
                    m_fTimeRemaining = 0.0f;
                    return false;
                }

                m_iCurrentFrame = 0;
            }

            m_iPreviousFrame = m_iCurrentFrame;
            m_iCurrentFrame++;
        }

        m_fTimeRemaining = m_pSequence->GetKeyFrame(m_iCurrentFrame).m_fDeltaTime - fCurrentTime;
        CalcDeltas();
    }

    return true;
}

bool CAnimBlendNode::UpdateCompressed(CVector &translation, CQuaternion &rotation, float partialScale)
{
    bool hasLooped = false;

    translation = CVector(0.0f, 0.0f, 0.0f);
    rotation = CQuaternion(0.0f, 0.0f, 0.0f, 0.0f);

    if (m_pAssociation->IsFlagSet(ABA_FLAG_ISPLAYING))
    {
        m_fTimeRemaining -= m_pAssociation->GetTimeStep();
        if (m_fTimeRemaining <= 0.0f)
            hasLooped = NextKeyFrameCompressed();
    }

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CCompressedAnimBlendKeyFrame *pKeyFrame1 = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        const CCompressedAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);
        float fAlpha;

        if (pKeyFrame2->m_fDeltaTime != 0)
            fAlpha = (DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime) - m_fTimeRemaining) /
                     DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime);
        else
            fAlpha = 0.0f;

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            CVector trans1, trans2;
            DecompressAnimTranslationVector(trans1, pKeyFrame1->m_vecTranslation);
            DecompressAnimTranslationVector(trans2, pKeyFrame2->m_vecTranslation);
            translation = trans1 + (trans2 - trans1) * fAlpha;
            translation *= blendAmount;
        }

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
        {
            QuaternionData quat1, quat2;
            DecompressQuaternion(quat1, pKeyFrame1->m_quatRotation);
            DecompressQuaternion(quat2, pKeyFrame2->m_quatRotation);
            rotation.Slerp(CQuaternion(quat1), CQuaternion(quat2), m_fTheta, m_fOOSinTheta, fAlpha);
            rotation.Scale(blendAmount);
        }
    }

    return hasLooped;
}

bool CAnimBlendNode::NextKeyFrameCompressed()
{
    int32 numKeys = m_pSequence->GetNumKeyFrames();

    if (numKeys <= 1)
        return false;

    bool hasLooped = false;

    m_iPreviousFrame = m_iCurrentFrame;

    while (m_fTimeRemaining <= 0.0f)
    {
        m_iCurrentFrame++;

        if (m_iCurrentFrame >= numKeys)
        {
            if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISLOOPED))
            {
                m_iCurrentFrame--;
                m_fTimeRemaining = 0.0f;
                return false;
            }

            m_iCurrentFrame = 0;
            hasLooped = true;
        }

        m_fTimeRemaining +=
            DecompressKeyframeTimeFloat(m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame).m_fDeltaTime);
    }

    m_iPreviousFrame = m_iCurrentFrame - 1;
    if (m_iPreviousFrame < 0)
        m_iPreviousFrame += numKeys;

    CalcDeltasCompressed();

    return hasLooped;
}

bool CAnimBlendNode::SetupKeyFrameCompressed()
{
    if (m_pSequence->GetNumKeyFrames() < 1)
        return false;

    m_iCurrentFrame = 1;
    m_iPreviousFrame = 0;

    if (m_pSequence->GetNumKeyFrames() == 1)
    {
        m_iCurrentFrame = 0;
        m_fTimeRemaining = 0.0f;
        CalcDeltasCompressed();
    }
    else
    {
        m_fTimeRemaining =
            DecompressKeyframeTimeFloat(m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame).m_fDeltaTime);
        CalcDeltasCompressed();
    }

    return true;
}

void CAnimBlendNode::CalcDeltasCompressed()
{
    if (m_pSequence->IsFlagSet(ABS_FLAG_HASROTATION))
    {
        const CCompressedAnimBlendKeyFrame *pKeyFrame = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        CCompressedAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);
        QuaternionData quat1, quat2;

        DecompressQuaternion(quat1, pKeyFrame->m_quatRotation);
        DecompressQuaternion(quat2, pKeyFrame2->m_quatRotation);

        float fCosT = DotProduct(quat1, quat2);
        if (fCosT < 0.0f)
        {
            quat2.v[0] = -quat2.v[0];
            quat2.v[1] = -quat2.v[1];
            quat2.v[2] = -quat2.v[2];
            quat2.v[3] = -quat2.v[3];
            CompressQuaternion(pKeyFrame2->m_quatRotation, quat2);
        }

        InitSlerp(quat1, quat2, &m_fTheta, &m_fOOSinTheta);
    }
}

void CAnimBlendNode::GetCurrentTranslationCompressed(CVector &translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        const CCompressedAnimBlendKeyFrame *pKeyFrame1 = &m_pSequence->GetCompressedKeyFrame(m_iPreviousFrame);
        const CCompressedAnimBlendKeyFrame *pKeyFrame2 = &m_pSequence->GetCompressedKeyFrame(m_iCurrentFrame);

        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            float fAlpha;

            if (pKeyFrame2->m_fDeltaTime != 0)
                fAlpha = (DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime) - m_fTimeRemaining) /
                         DecompressKeyframeTimeFloat(pKeyFrame2->m_fDeltaTime);
            else
                fAlpha = 0.0f;

            CVector trans1, trans2;
            DecompressAnimTranslationVector(trans1, pKeyFrame1->m_vecTranslation);
            DecompressAnimTranslationVector(trans2, pKeyFrame2->m_vecTranslation);
            translation = trans1 + (trans2 - trans1) * fAlpha;
            translation *= blendAmount;
        }
    }
}

void CAnimBlendNode::GetEndTranslationCompressed(CVector &translation, float partialScale)
{
    translation = CVector(0.0f, 0.0f, 0.0f);

    float blendAmount = m_pAssociation->GetBlendAmount();

    if (!m_pAssociation->IsFlagSet(ABA_FLAG_ISPARTIAL))
        blendAmount *= partialScale;

    if (blendAmount > 0.0f)
    {
        if (m_pSequence->IsFlagSet(ABS_FLAG_HASTRANSLATION))
        {
            DecompressAnimTranslationVector(
                translation, m_pSequence->GetCompressedKeyFrame(m_pSequence->GetNumKeyFrames() - 1).m_vecTranslation);
            translation *= blendAmount;
        }
    }
}

#endif
