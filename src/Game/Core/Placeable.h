// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwplcore.h>
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include "../Maths/matrix.h"

class CSimpleTransform
{
    CVector m_translate;
    float m_heading;
public:
    explicit CSimpleTransform(const CMatrix &m)
        : m_translate(m.tx, m.ty, m.tz)
    {
        m_heading = CMaths::ATan2(-m.xy, m.yy);
    }
    // zeroes: the original's copy in CEntity::GetIsBoundingBoxOnScreen clears all 16 bytes
    CSimpleTransform()
        : m_translate(0.0f, 0.0f, 0.0f),
          m_heading(0.0f)
    {
    }
    const CVector &GetTranslate() const { return m_translate; }
    void SetTranslate(float x, float y, float z)
    {
        m_translate.x = x;
        m_translate.y = y;
        m_translate.z = z;
    }
    // libGTASA's DWARF declares this (Placeable.h:25); no libGTASA or PC unit defines or calls it
    void SetTranslate(const CVector &);
    CVector &GetTranslate() { return m_translate; }
    float GetHeading() const { return m_heading; }
    // the DWARF's (Placeable.h:27), as are CPlaceable's GetReverseHeading and SetPitch and CMatrixLinkList's
    // GetFirstInList1, GetFirstInList2 and GetLastInList2; nothing here uses them
    float GetReverseHeading() const;
    void SetHeading(float heading) { m_heading = heading; }
    CVector GetRight() const { return CVector(CMaths::Cos(m_heading), CMaths::Sin(m_heading), 0.0f); }
    void Invert(const CSimpleTransform &orig);
    CVector GetForward() const { return CVector(-CMaths::Sin(m_heading), CMaths::Cos(m_heading), 0.0f); }
    CVector GetUp() const { return CVector(0.0f, 0.0f, 1.0f); }
    void UpdateMatrix(CMatrix *pMatrix) const;
    void UpdateRwMatrix(RwMatrix *pMatrix) const;
};

RwV3d TransformPoint(const CSimpleTransform &t, const RwV3d &v);
void TransformPoint(RwV3d &result, const CSimpleTransform &t, const RwV3d &v);
void TransformPoints(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource);
void TransformPoints(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource);
void TransformVectors(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource);
void TransformVectors(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource);

// 0x18 bytes
class CPlaceable
{
public:
    CSimpleTransform m_transform;  // 0x04
    CMatrix *m_pMat;  // 0x14
    CPlaceable();
    bool HasFullTransform() const { return m_pMat != NULL; }
    const CVector &GetPosition() const;
    CVector &GetPosition();
    Bool8 IsWithinArea(float x1, float y1, float x2, float y2) const;
    Bool8 IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const;
    static void InitMatrixArray();
    static void ShutdownMatrixArray();
    void AllocateStaticMatrix();
    void FreeStaticMatrix();
    void RemoveMatrix();
    // an if and two returns: CProjectileInfo::AddProjectile stores each arm into its local
    float GetHeading() const
    {
        if (m_pMat)
            return CMaths::ATan2(-m_pMat->xy, m_pMat->yy);
        return m_transform.GetHeading();
    }
    void AllocateMatrix();
    bool HasFullTransform() { return m_pMat != NULL; }
    CVector GetRight() const
    {
        if (m_pMat)
            return m_pMat->GetRight();
        return m_transform.GetRight();
    }
    CVector GetUp() const
    {
        if (m_pMat)
            return m_pMat->GetUp();
        return m_transform.GetUp();
    }
    // inline, defined after the class: cheat.cpp emits PC's copy (439a80), which every caller but
    // CRoadBlocks::GenerateRoadBlockPedsForCar calls
    void SetOrientation(float ax, float ay, float az);
    // libGTASA's DWARF declares this (Placeable.h:79); no libGTASA or PC unit defines or calls it
    void SetOrientation(const CVector &);
    CVector GetForward() const
    {
        if (m_pMat)
            return m_pMat->GetForward();
        return m_transform.GetForward();
    }
    float GetRoll() const
    {
        // the original's copies record fRoll in a block and an inlined Magnitude2D (CClouds::Render, Placeable.h:149-153)
        if (m_pMat)
        {
            float fRoll = m_pMat->GetRight().Magnitude2D();
            if (m_pMat->GetUp().z < 0.0f)
                fRoll *= -1.0f;  // Android negates; this build multiplies by -1 (CClouds::Render)
            return CMaths::ATan2(m_pMat->zx, fRoll);
        }
        return 0.0f;
    }
    CMatrix &GetMatrix()
    {
        if (!m_pMat)
        {
            AllocateMatrix();
            m_transform.UpdateMatrix(m_pMat);
        }
        return *m_pMat;
    }
    void SetPosition(const CVector &vec) { SetPosition(vec.x, vec.y, vec.z); }
    float GetReverseHeading() const;
    void SetHeading(float new_heading)
    {
        if (m_pMat)
            m_pMat->SetRotateZOnly(new_heading);
        else
            m_transform.SetHeading(new_heading);
    }
    void SetPitch(float);
    // const callers read the matrix without allocating one (CCarEnterExit::IsPlayerToQuitCarEnter)
    const CMatrix &GetMatrix() const { return *m_pMat; }
    // inline, though PC calls an out-of-line copy (5334f0, among Entity.cpp's)
    void TransformIntoWorldSpace(RwV3d &result, const RwV3d &vec) const
    {
        if (m_pMat)
            result = *m_pMat * vec;
        else
            TransformPoint(result, m_transform, vec);
    }
    // the other's body written out: the original's copies record the local v, not the two-argument one
    RwV3d TransformIntoWorldSpace(const RwV3d &vec) const
    {
        RwV3d v;
        if (m_pMat)
            v = *m_pMat * vec;
        else
            TransformPoint(v, m_transform, vec);
        return v;
    }
    virtual ~CPlaceable();  // vtable 0
    void SetMatrix(const CMatrix &mat);
    void SetPosition(float x, float y, float z)
    {
        if (m_pMat)
        {
            m_pMat->tx = x;
            m_pMat->ty = y;
            m_pMat->tz = z;
        }
        else
            m_transform.SetTranslate(x, y, z);
    }
};

// defined after the class, as libGTASA's DWARF has them (Placeable.h:127 and 137, the test's rows at column 5)
inline const CVector &CPlaceable::GetPosition() const
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

inline CVector &CPlaceable::GetPosition()
{
    if (m_pMat)
        return m_pMat->GetTranslate();
    return m_transform.GetTranslate();
}

// after the class and after GetPosition, where libGTASA's DWARF has it (Placeable.h:217). In the class, its call to
// GetPosition would come before GetPosition's body, so cl 13 would compile it, and every caller, at the end of the unit
// (#3750: CBike's, CBoat's and CTrain's Teleport come out in the original's place this way)
inline void CPlaceable::SetOrientation(float ax, float ay, float az)
{
    if (m_pMat)
    {
        CVector vec = GetPosition();
        m_pMat->SetRotate(ax, ay, az);
        m_pMat->Translate(vec.x, vec.y, vec.z);
    }
    else
        m_transform.SetHeading(az);
}

// 0x54 bytes
class CMatrixLink
{
public:
    CMatrix matrix;  // 0x0
    CPlaceable *pPlaceable;  // 0x48
private:
    CMatrixLink *m_pPrev;  // 0x4c
    CMatrixLink *m_pNext;  // 0x50
    friend class CMatrixLinkList;
public:
    void Insert(CMatrixLink *pLink);
    void Remove();
    CMatrixLink *GetPrevious() const { return m_pPrev; }
    CMatrixLink *GetNext() const { return m_pNext; }
};

class CMatrixLinkList
{
public:
    CMatrixLink m_firstLink1;  // 0x0
    CMatrixLink m_lastLink1;  // 0x54
    CMatrixLink m_firstLink2;  // 0xa8
    CMatrixLink m_lastLink2;  // 0xfc
    CMatrixLink m_firstFreeLink;  // 0x150
    CMatrixLink m_lastFreeLink;  // 0x1a4
    CMatrixLink *m_pStore;  // 0x1f8
    CMatrixLinkList() { m_pStore = NULL; }
    void Init(int32 size);
    void Shutdown();
    CMatrixLink *AddToList1();
    CMatrixLink *AddToList2();
    void MoveToFreeList(CMatrixLink *pLink);
    void MoveToList1(CMatrixLink *pLink);
    void MoveToList2(CMatrixLink *pLink);
    CMatrixLink *GetFirstInList1();
    // in the class, where libGTASA's DWARF declares it (Placeable.h:319); Placeable.cpp emits PC's copy (54e8d0)
    CMatrixLink *GetLastInList1() { return &m_lastLink1; }
    CMatrixLink *GetFirstInList2();
    CMatrixLink *GetLastInList2();
    int32 GetNumFree();
    int32 GetNumUsed1();
    int32 GetNumUsed2();
};
