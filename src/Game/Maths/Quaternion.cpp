// FAKEMATCH (#4918): AEUserRadioTrackManager.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Audio/AEUserRadioTrackManager.h"
#include "Quaternion.h"
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/pspvfpu.h"
#endif

void CQuaternion::Get(RwMatrix *pmat) const
{
    float x2 = x + x, y2 = y + y, z2 = z + z;
    float xx = x * x2, xy = x * y2, xz = x * z2;
    float yy = y * y2, yz = y * z2, zz = z * z2;
    float wx = w * x2, wy = w * y2, wz = w * z2;
    pmat->right.x = 1.0f - (yy + zz);
    pmat->up.x = xy - wz;
    pmat->at.x = xz + wy;
    pmat->right.y = xy + wz;
    pmat->up.y = 1.0f - (xx + zz);
    pmat->at.y = yz - wx;
    pmat->right.z = xz - wy;
    pmat->up.z = yz + wx;
    pmat->at.z = 1.0f - (xx + yy);
}

void CQuaternion::Get(float *pax, float *pay, float *paz) const
{
    RwMatrix mat;
    Get(&mat);

    *paz = CMaths::ATan2(mat.right.y, mat.up.y);
    if (*paz < 0.0f)
        *paz += TWOPI;
    float saz = CMaths::Sin(*paz);
    float caz = CMaths::Cos(*paz);

    *pax = CMaths::ATan2(-mat.at.y, mat.up.y * caz + mat.right.y * saz);
    if (*pax < 0.0f)
        *pax += TWOPI;

    *pay = CMaths::ATan2(-(mat.right.z * caz - mat.up.z * saz), mat.right.x * caz - mat.up.x * saz);
    if (*pay < 0.0f)
        *pay += TWOPI;
}

void CQuaternion::Get(RwV3d *pVec, float *fRotation) const
{
    *fRotation = CMaths::ACos(2.0f * w);
    float fOOSinRotation = 1.0f / CMaths::Sin(*fRotation);
    pVec->x = x * fOOSinRotation;
    pVec->y = y * fOOSinRotation;
    pVec->z = z * fOOSinRotation;
}

void CQuaternion::Multiply(const CQuaternion &quat1, const CQuaternion &quat2)
{
    x = quat1.y * quat2.z - quat2.y * quat1.z;
    y = quat1.z * quat2.x - quat2.z * quat1.x;
    z = quat1.x * quat2.y - quat2.x * quat1.y;
    x += quat1.x * quat2.w + quat2.x * quat1.w;
    y += quat1.y * quat2.w + quat2.y * quat1.w;
    z += quat1.z * quat2.w + quat2.z * quat1.w;
    w = quat1.w * quat2.w - (quat1.x * quat2.x + quat1.y * quat2.y + quat1.z * quat2.z);
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fTheta, float fOOSinTheta,
                        float fInterpValue)
{
    // fBeta weighs quatStart and fAlpha quatEnd: libGTASA's location lists have fAlpha in d0, the value that multiplies
    // quatEnd, and fBeta in d1, which multiplies quatStart; its rows 269, 274 and 278 put a five-letter name first
    float fAlpha, fBeta;

    if (fTheta == 0.0f)
        Copy(quatEnd);
    else
    {
#ifdef PLATFORM_PSP
        // both sines at once on the vector unit (pspvfpu.h; the C library's when it's off): the angles are in [0, pi/2]
        bool bFlip = fTheta > PI / 2.0f;
        if (bFlip)
            fTheta = PI - fTheta;
        float fSinBeta, fSinAlpha;
        pspSin2((1.0f - fInterpValue) * fTheta, fInterpValue * fTheta, &fSinBeta, &fSinAlpha);
        fBeta = fSinBeta * fOOSinTheta;
        fAlpha = bFlip ? -fSinAlpha * fOOSinTheta : fSinAlpha * fOOSinTheta;
#else
        if (fTheta > PI / 2.0f)
        {
            fTheta = PI - fTheta;
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = -CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
        else
        {
            fBeta = CMaths::Sin((1.0f - fInterpValue) * fTheta) * fOOSinTheta;
            fAlpha = CMaths::Sin(fInterpValue * fTheta) * fOOSinTheta;
        }
#endif
        x = fBeta * quatStart.x + fAlpha * quatEnd.x;
        y = fBeta * quatStart.y + fAlpha * quatEnd.y;
        z = fBeta * quatStart.z + fAlpha * quatEnd.z;
        w = fBeta * quatStart.w + fAlpha * quatEnd.w;
    }
}

void CQuaternion::Set(const RwMatrix &mat)
{
    // libGTASA's DWARF: t (9) then rs (10), declared before the first test; each test assigns t on its row (12, 23, 34:
    // the third's operators sit at -mat.right.x + mat.up.y's columns), as an r15c splice of this form shows
    float t;
    float rs;

    if ((t = mat.right.x + mat.up.y + mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        w = rs * 0.5f;
        rs = 0.5f / rs;
        x = (mat.up.z - mat.at.y) * rs;
        y = (mat.at.x - mat.right.z) * rs;
        z = rs * (mat.right.y - mat.up.x);
    }
    else if ((t = mat.right.x - mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        x = rs * 0.5f;
        rs = 0.5f / rs;
        y = (mat.up.x + mat.right.y) * rs;
        z = (mat.at.x + mat.right.z) * rs;
        w = (mat.up.z - mat.at.y) * rs;
    }
    else if ((t = -mat.right.x + mat.up.y - mat.at.z) >= 0.0f)
    {
        rs = CMaths::Sqrt(t + 1.0f);
        y = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.at.x - mat.right.z) * rs;
        x = (mat.up.x - mat.right.y) * rs;
        z = rs * (mat.at.y + mat.up.z);
    }
    else
    {
        rs = CMaths::Sqrt(-mat.right.x - mat.up.y + mat.at.z + 1.0f);
        z = rs * 0.5f;
        rs = 0.5f / rs;
        w = (mat.right.y - mat.up.x) * rs;
        x = (mat.at.x + mat.right.z) * rs;
        y = (mat.at.y + mat.up.z) * rs;
    }
}

void CQuaternion::Set(float ax, float ay, float az)
{
    float cx = CMaths::Cos(ax * 0.5f);
    float cy = CMaths::Cos(ay * 0.5f);
    float cz = CMaths::Cos(az * 0.5f);

    float sx = CMaths::Sin(ax * 0.5f);
    float sy = CMaths::Sin(ay * 0.5f);
    float sz = CMaths::Sin(az * 0.5f);

    float cxcy = cx * cy;
    float sxsy = sx * sy;
    float sxcy = sx * cy;
    float cxsy = cx * sy;

    w = cz * cxcy + sz * sxsy;
    x = sz * cxcy - cz * sxsy;
    y = cz * sxcy + sz * cxsy;
    z = cz * cxsy - sz * sxcy;
}

void CQuaternion::Set(RwV3d *pVec, float fRotation)
{
    float fCosRotation = CMaths::Cos(fRotation * 0.5f);
    float fSinRotation = CMaths::Sin(fRotation * 0.5f);

    x = pVec->x * fSinRotation;
    y = pVec->y * fSinRotation;
    z = pVec->z * fSinRotation;
    w = fCosRotation;
}

void CQuaternion::Slerp(const CQuaternion &quatStart, const CQuaternion &quatEnd, float fInterpValue)
{
    float fTheta, fOOSinTheta;
    InitSlerp(quatStart, quatEnd, &fTheta, &fOOSinTheta);
    Slerp(quatStart, quatEnd, fTheta, fOOSinTheta, fInterpValue);
}
