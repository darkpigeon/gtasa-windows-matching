#include "Placeable.h"
#include <stdio.h>
#include "Game.h"
#include <rwcore.h>

CMatrix gDummyMatrix(1.0f);

void CMatrixLink::Insert(CMatrixLink *pLink)
{
    pLink->m_pNext = m_pNext;
    m_pNext->m_pPrev = pLink;
    pLink->m_pPrev = this;
    m_pNext = pLink;
}

void CMatrixLink::Remove()
{
    m_pNext->m_pPrev = m_pPrev;
    m_pPrev->m_pNext = m_pNext;
}

void CMatrixLinkList::Init(int32 size)
{
    m_pStore = new CMatrixLink[size];

    m_firstLink1.m_pNext = &m_lastLink1;
    m_lastLink1.m_pPrev = &m_firstLink1;
    m_firstLink2.m_pNext = &m_lastLink2;
    m_lastLink2.m_pPrev = &m_firstLink2;
    m_firstFreeLink.m_pNext = &m_lastFreeLink;
    m_lastFreeLink.m_pPrev = &m_firstFreeLink;

    while (size--)
        m_firstFreeLink.Insert(&m_pStore[size]);
}

void CMatrixLinkList::Shutdown()
{
    delete[] m_pStore;
    m_pStore = NULL;
}

CMatrixLink *CMatrixLinkList::AddToList1()
{
    CMatrixLink *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->Remove();
        m_firstLink1.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

CMatrixLink *CMatrixLinkList::AddToList2()
{
    CMatrixLink *pNewLink = m_firstFreeLink.m_pNext;
    if (pNewLink != &m_lastFreeLink)
    {
        pNewLink->Remove();
        m_firstLink2.Insert(pNewLink);
        return pNewLink;
    }
    return NULL;
}

void CMatrixLinkList::MoveToList1(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstLink1.Insert(pLink);
}

void CMatrixLinkList::MoveToList2(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstLink2.Insert(pLink);
}

void CMatrixLinkList::MoveToFreeList(CMatrixLink *pLink)
{
    pLink->Remove();
    m_firstFreeLink.Insert(pLink);
}

int32 CMatrixLinkList::GetNumFree()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstFreeLink.m_pNext;
    while (pLink != &m_lastFreeLink)
    {
        count++;
        pLink = pLink->GetNext();
    }
    return count;
}

int32 CMatrixLinkList::GetNumUsed1()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstLink1.m_pNext;
    while (pLink != &m_lastLink1)
    {
        count++;
        pLink = pLink->GetNext();
    }
    return count;
}

int32 CMatrixLinkList::GetNumUsed2()
{
    int32 count = 0;
    CMatrixLink *pLink = m_firstLink2.m_pNext;
    while (pLink != &m_lastLink2)
    {
        count++;
        pLink = pLink->GetNext();
    }
    return count;
}

CMatrixLinkList gMatrixList;
#define NUM_MATRICES 900  // real name unknown: the matrices gMatrixList hands out

void PrintNumMatrices(char *pChar)
{
    sprintf(pChar, "Free %d, Used %d, Used2 %d", gMatrixList.GetNumFree(), gMatrixList.GetNumUsed1(),
            gMatrixList.GetNumUsed2());
}

RwV3d TransformPoint(const CSimpleTransform &t, const RwV3d &v)
{
    RwV3d result;
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y + t.GetTranslate().x;
    result.y = s * v.x + c * v.y + t.GetTranslate().y;
    result.z = v.z + t.GetTranslate().z;
    return result;
}

void TransformPoint(RwV3d &result, const CSimpleTransform &t, const RwV3d &v)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y + t.GetTranslate().x;
    result.y = s * v.x + c * v.y + t.GetTranslate().y;
    result.z = v.z + t.GetTranslate().z;
}

void TransformPoints(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    while (num--)
    {
        pResult->x = c * pSource->x - s * pSource->y + t.GetTranslate().x;
        pResult->y = s * pSource->x + c * pSource->y + t.GetTranslate().y;
        pResult->z = pSource->z + t.GetTranslate().z;
        pResult++;
        pSource++;
    }
}

RwV3d TransformVector(const CSimpleTransform &t, const RwV3d &v)
{
    RwV3d result;
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y;
    result.y = s * v.x + c * v.y;
    result.z = v.z;
    return result;
}

void TransformVector(RwV3d &result, const CSimpleTransform &t, const RwV3d &v)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    result.x = c * v.x - s * v.y;
    result.y = s * v.x + c * v.y;
    result.z = v.z;
}

void TransformVectors(RwV3d *pResult, int32 num, const CSimpleTransform &t, const RwV3d *pSource)
{
    float c = CMaths::Cos(t.GetHeading());
    float s = CMaths::Sin(t.GetHeading());
    while (num--)
    {
        pResult->x = c * pSource->x - s * pSource->y;
        pResult->y = s * pSource->x + c * pSource->y;
        pResult->z = pSource->z;
        pResult++;
        pSource++;
    }
}

void TransformVectors(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource)
{
    m.CopyToRwMatrix(CGame::m_pWorkingMatrix1);
    RwMatrixUpdate(CGame::m_pWorkingMatrix1);
    while (num--)
    {
        RwV3dTransformVector(pResult, pSource, CGame::m_pWorkingMatrix1);
        pResult++;
        pSource++;
    }
}

void TransformPoints(RwV3d *pResult, int32 num, const CMatrix &m, const RwV3d *pSource)
{
    m.CopyToRwMatrix(CGame::m_pWorkingMatrix1);
    RwMatrixUpdate(CGame::m_pWorkingMatrix1);
    while (num--)
    {
        RwV3dTransformPoint(pResult, pSource, CGame::m_pWorkingMatrix1);
        pResult++;
        pSource++;
    }
}

void CSimpleTransform::UpdateRwMatrix(RwMatrix *pMatrix) const
{
    float c = CMaths::Cos(m_heading);
    float s = CMaths::Sin(m_heading);
    pMatrix->right.x = c;
    pMatrix->right.y = s;
    pMatrix->right.z = 0.0f;
    pMatrix->up.x = -s;
    pMatrix->up.y = c;
    pMatrix->up.z = 0.0f;
    pMatrix->at.x = 0.0f;
    pMatrix->at.y = 0.0f;
    pMatrix->at.z = 1.0f;
    pMatrix->pos.x = m_translate.x;
    pMatrix->pos.y = m_translate.y;
    pMatrix->pos.z = m_translate.z;
    RwMatrixUpdate(pMatrix);
}

void CSimpleTransform::UpdateMatrix(CMatrix *pMatrix) const
{
    pMatrix->SetTranslate(m_translate);
    pMatrix->SetRotateZOnly(m_heading);
}

int32 numMatrices;

CPlaceable::CPlaceable()
{
    m_pMat = NULL;
}

void CSimpleTransform::Invert(const CSimpleTransform &orig)
{
    float c = CMaths::Cos(orig.m_heading);
    float s = CMaths::Sin(orig.m_heading);
    m_translate.x = -c * orig.m_translate.x - s * orig.m_translate.y;
    m_translate.y = orig.m_translate.x * s - orig.m_translate.y * c;
    m_translate.z = -orig.m_translate.z;
    m_heading = -orig.m_heading;
}

void CPlaceable::SetMatrix(const CMatrix &mat)
{
    if (!m_pMat)
    {
        if (mat.zz == 1.0f)
        {
            m_transform = CSimpleTransform(mat);
            return;
        }
        AllocateMatrix();
    }
    *m_pMat = mat;
}

void CPlaceable::ShutdownMatrixArray()
{
    gMatrixList.Shutdown();
}

// FreeStaticMatrix and the destructor come ahead of AllocateStaticMatrix and RemoveMatrix (#3751, wp5), the
// original's layout: the destructor is defined before RemoveMatrix as in libGTASA's DIEs (Placeable.cpp:394, :590), so
// it waits for its callee and comes out after RemoveMatrix (54f490), with CMatrixLinkList()'s copy ahead of it (54f440)
// and `??_G` after AllocateMatrix (54f5d0); FreeStaticMatrix stays in cl's first pass at 54f010, ahead of matrix.h's
// CMatrix(float) (54f050), only when it's defined ahead of the destructor
void CPlaceable::FreeStaticMatrix()
{
    CMatrixLink *pLink = (CMatrixLink *)m_pMat;

    gMatrixList.MoveToList1(pLink);
}

// FAKEMATCH (#4979): the two IsWithinArea and InitMatrixArray are defined here, after FreeStaticMatrix, not ahead of
// ShutdownMatrixArray: they're held to the end either way, and with their IL out of the way ShutdownMatrixArray and
// FreeStaticMatrix come out ahead of the precompiled CMatrix(float) (54efd0, 54f010, 54f050) with Timer.h after tag.h
// in the one precompiled header (#4885)
Bool8 CPlaceable::IsWithinArea(float x1, float y1, float x2, float y2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    return posn.x >= x1 && posn.x <= x2 && posn.y >= y1 && posn.y <= y2;
}

Bool8 CPlaceable::IsWithinArea(float x1, float y1, float z1, float x2, float y2, float z2) const
{
    float temp_float;
    CVector posn = GetPosition();
    if (x1 > x2)
    {
        temp_float = x1;
        x1 = x2;
        x2 = temp_float;
    }
    if (y1 > y2)
    {
        temp_float = y1;
        y1 = y2;
        y2 = temp_float;
    }
    if (z1 > z2)
    {
        temp_float = z1;
        z1 = z2;
        z2 = temp_float;
    }
    return posn.x >= x1 && posn.x <= x2 && posn.y >= y1 && posn.y <= y2 && posn.z >= z1 && posn.z <= z2;
}

void CPlaceable::InitMatrixArray()
{
    gMatrixList.Init(NUM_MATRICES);
}

CPlaceable::~CPlaceable()
{
    if (m_pMat)
    {
        RemoveMatrix();
        numMatrices--;
    }
    m_pMat = &gDummyMatrix;
}
void CPlaceable::AllocateStaticMatrix()
{
    if (m_pMat)
    {
        gMatrixList.MoveToList2((CMatrixLink *)m_pMat);
        return;
    }
    CMatrixLink *pLink = gMatrixList.AddToList2();
    if (!pLink)
    {
        pLink = gMatrixList.GetLastInList1()->GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList2();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
}

// The early exit is libGTASA's (pLink at function scope, 552; one column on the test's row 548). Mobile edited the
// function around it: it calls m_pMat->SetUnity() on both exits, which PC's bytes don't have (aud23)
void CPlaceable::AllocateMatrix()
{
    if (m_pMat)
        return;

    CMatrixLink *pLink = gMatrixList.AddToList1();
    if (!pLink)
    {
        pLink = gMatrixList.GetLastInList1()->GetPrevious();
        pLink->pPlaceable->RemoveMatrix();
        pLink = gMatrixList.AddToList1();
    }
    pLink->pPlaceable = this;
    m_pMat = &pLink->matrix;
}

void CPlaceable::RemoveMatrix()
{
    CMatrixLink *pLink = (CMatrixLink *)m_pMat;
    m_transform = CSimpleTransform(*m_pMat);
    m_pMat = NULL;
    pLink->pPlaceable = NULL;
    gMatrixList.MoveToFreeList(pLink);
}
