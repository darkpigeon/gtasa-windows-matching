// FAKEMATCH (#4918): Route.h is read here only for its IL. The original's unit parsed more IL of its
// own ahead of its functions than ours, so the one precompiled header's inlines its functions use were ready for
// them (their copies and the functions come out in the original's order); which header gave it isn't known (#4885)
#include "../../Game/Control/Route.h"
#include "ColModel.h"
#include "ColTriangle.h"
#include "Collision.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../RwStuff/MemoryMgr.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (849150-8491f0, between streaming.cpp's
// and ColStore.cpp's, into 96553c-965550, #383), so PC's Pools.h or Collision.h reached both headers
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// Android's place (ColModel.cpp:10): CBox's and CSphere's implicit constructors come out here, at their first user,
// as the original's two at 40f010 and 40f020 do, and the constructor waits (#3750, std)
// Matches but for the encoding: cl addresses the temporaries as [esp + 0] with a zero byte, and the original as
// [esp]; a named local, one local reused and the setters' form leave it as it is
CBoundingBox::CBoundingBox()
{
    m_boxBound.m_vecMin = CVector(1.0f, 1.0f, 1.0f);
    m_boxBound.m_vecMax = CVector(-1.0f, -1.0f, -1.0f);
}

CCollisionData::CCollisionData()
    : m_nNoOfSpheres(0),
      m_pSphereArray(NULL),
      m_nNoOfLines(0),
      m_pLineArray(NULL),
      m_nNoOfBoxes(0),
      m_pBoxArray(NULL),
      m_nNoOfTriangles(0),
      m_pTriCompressedVectorArray(NULL),
      m_pTriangleArray(NULL),
      m_pTrianglePlaneArray(NULL),
      m_useDisksNotLines(false),
      m_useColModelSections(false),
      m_hasShadowTris(false),
      m_nNoOfShadTriangles(0),
      m_nNoOfShadTriangleVerts(0),
      m_pTriCompressedShadVectorArray(NULL),
      m_pShadTriangleArray(NULL)
{
}

// the counts and arrays are cleared with the lines second, where Android's clears them third
void CCollisionData::RemoveCollisionVolumes()
{
    if (m_pSphereArray)
        CMemoryMgr::Free(m_pSphereArray);

    if (m_pLineArray)
        CMemoryMgr::Free(m_pLineArray);

    if (m_pBoxArray)
        CMemoryMgr::Free(m_pBoxArray);

    if (m_pTriCompressedVectorArray)
        CMemoryMgr::Free(m_pTriCompressedVectorArray);

    if (m_pTriangleArray)
        CMemoryMgr::Free(m_pTriangleArray);

    if (m_pShadTriangleArray)
        CMemoryMgr::Free(m_pShadTriangleArray);

    if (m_pTriCompressedShadVectorArray)
        CMemoryMgr::Free(m_pTriCompressedShadVectorArray);

    CCollision::RemoveTrianglePlanes(this);

    m_nNoOfSpheres = 0;
    m_nNoOfLines = 0;
    m_nNoOfBoxes = 0;
    m_nNoOfTriangles = 0;

    m_pSphereArray = NULL;
    m_pLineArray = NULL;
    m_pBoxArray = NULL;
    m_pTriCompressedVectorArray = NULL;
    m_pTriangleArray = NULL;

    m_pShadTriangleArray = NULL;
    m_pTriCompressedShadVectorArray = NULL;
}

// Matches but for two loop heads: cl pads the sphere and triangle copy loops to 16 bytes (a jmp over lea ecx, [ecx]),
// and the original doesn't, though it pads the others the same way
CCollisionData &CCollisionData::Copy(const CCollisionData &cCol)
{
    uint32 i;

    if (cCol.m_nNoOfSpheres == 0)
    {
        m_nNoOfSpheres = 0;
        if (m_pSphereArray)
            CMemoryMgr::Free(m_pSphereArray);
        m_pSphereArray = NULL;
    }
    else
    {
        if (m_nNoOfSpheres != cCol.m_nNoOfSpheres)
        {
            m_nNoOfSpheres = cCol.m_nNoOfSpheres;
            if (m_pSphereArray)
                CMemoryMgr::Free(m_pSphereArray);
            m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(m_nNoOfSpheres * sizeof(CColSphere), 0);
        }
        for (i = 0; i < m_nNoOfSpheres; i++)
            m_pSphereArray[i] = cCol.m_pSphereArray[i];
    }

    if (cCol.m_nNoOfLines == 0)
    {
        m_nNoOfLines = 0;
        if (m_pLineArray)
            CMemoryMgr::Free(m_pLineArray);
        m_pLineArray = NULL;
    }
    else if (cCol.m_useDisksNotLines)
    {
        if (m_nNoOfDisks != cCol.m_nNoOfDisks || !m_useDisksNotLines)
        {
            m_nNoOfDisks = cCol.m_nNoOfDisks;
            if (m_pDiskArray)
                CMemoryMgr::Free(m_pDiskArray);
            m_pDiskArray = (CColDisk *)CMemoryMgr::Malloc(m_nNoOfDisks * sizeof(CColDisk), 0);
        }
        for (i = 0; i < m_nNoOfDisks; i++)
            m_pDiskArray[i] = cCol.m_pDiskArray[i];
    }
    else
    {
        if (m_nNoOfLines != cCol.m_nNoOfLines || m_useDisksNotLines)
        {
            m_nNoOfLines = cCol.m_nNoOfLines;
            if (m_pLineArray)
                CMemoryMgr::Free(m_pLineArray);
            m_pLineArray = (CColLine *)CMemoryMgr::Malloc(m_nNoOfLines * sizeof(CColLine), 0);
        }
        for (i = 0; i < m_nNoOfLines; i++)
            m_pLineArray[i] = cCol.m_pLineArray[i];
    }

    m_useDisksNotLines = cCol.m_useDisksNotLines;
    m_hasShadowTris = cCol.m_hasShadowTris;

    if (cCol.m_nNoOfBoxes == 0)
    {
        m_nNoOfBoxes = 0;
        if (m_pBoxArray)
            CMemoryMgr::Free(m_pBoxArray);
        m_pBoxArray = NULL;
    }
    else
    {
        if (m_nNoOfBoxes != cCol.m_nNoOfBoxes)
        {
            m_nNoOfBoxes = cCol.m_nNoOfBoxes;
            if (m_pBoxArray)
                CMemoryMgr::Free(m_pBoxArray);
            m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(m_nNoOfBoxes * sizeof(CColBox), 0);
        }
        for (i = 0; i < m_nNoOfBoxes; i++)
            m_pBoxArray[i] = cCol.m_pBoxArray[i];
    }

    if (cCol.m_nNoOfTriangles == 0)
    {
        m_nNoOfTriangles = 0;
        if (m_pTriangleArray)
            CMemoryMgr::Free(m_pTriangleArray);
        m_pTriangleArray = NULL;
        if (m_pTriCompressedVectorArray)
            CMemoryMgr::Free(m_pTriCompressedVectorArray);
        m_pTriCompressedVectorArray = NULL;
    }
    else
    {
        uint16 nCompressedEntries = 0;
        for (i = 0; i < cCol.m_nNoOfTriangles; i++)
        {
            if (cCol.m_pTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex1;
            if (cCol.m_pTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex2;
            if (cCol.m_pTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;

        if (m_pTriCompressedVectorArray)
            CMemoryMgr::Free(m_pTriCompressedVectorArray);

        if (nCompressedEntries > 0)
        {
            m_pTriCompressedVectorArray =
                (CollisionVector *)CMemoryMgr::Malloc(nCompressedEntries * sizeof(CollisionVector), 0);
            for (i = 0; i < nCompressedEntries; i++)
                m_pTriCompressedVectorArray[i] = cCol.m_pTriCompressedVectorArray[i];
        }

        if (m_nNoOfTriangles != cCol.m_nNoOfTriangles)
        {
            m_nNoOfTriangles = cCol.m_nNoOfTriangles;
            if (m_pTriangleArray)
                CMemoryMgr::Free(m_pTriangleArray);
            m_pTriangleArray = (CColTriangle *)CMemoryMgr::Malloc(m_nNoOfTriangles * sizeof(CColTriangle), 0);
        }
        for (i = 0; i < m_nNoOfTriangles; i++)
            m_pTriangleArray[i] = cCol.m_pTriangleArray[i];
    }

    if (cCol.m_nNoOfShadTriangles == 0 || !cCol.m_hasShadowTris)
    {
        m_nNoOfShadTriangles = 0;
        m_nNoOfShadTriangleVerts = 0;

        if (m_pShadTriangleArray)
            CMemoryMgr::Free(m_pShadTriangleArray);
        m_pShadTriangleArray = NULL;

        if (m_pTriCompressedShadVectorArray)
            CMemoryMgr::Free(m_pTriCompressedShadVectorArray);
        m_pTriCompressedShadVectorArray = NULL;
    }
    else
    {
        uint16 nCompressedEntries = 0;
        for (i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;

        if (m_pTriCompressedShadVectorArray)
            CMemoryMgr::Free(m_pTriCompressedShadVectorArray);

        if (nCompressedEntries > 0)
        {
            m_pTriCompressedShadVectorArray =
                (CollisionVector *)CMemoryMgr::Malloc(nCompressedEntries * sizeof(CollisionVector), 0);
            for (i = 0; i < nCompressedEntries; i++)
                m_pTriCompressedShadVectorArray[i] = cCol.m_pTriCompressedShadVectorArray[i];
        }

        if (m_nNoOfShadTriangles != cCol.m_nNoOfShadTriangles)
        {
            m_nNoOfShadTriangles = cCol.m_nNoOfShadTriangles;
            if (m_pShadTriangleArray)
                CMemoryMgr::Free(m_pShadTriangleArray);
            m_pShadTriangleArray =
                (CColTriangle *)CMemoryMgr::Malloc(m_nNoOfShadTriangles * sizeof(CColTriangle), 0);
        }
        for (i = 0; i < m_nNoOfShadTriangles; i++)
            m_pShadTriangleArray[i] = cCol.m_pShadTriangleArray[i];

        m_nNoOfShadTriangleVerts = cCol.m_nNoOfShadTriangleVerts;
    }

    return *this;
}

#if defined(PLATFORM_PSP)
extern int pspFreeHeapKB(void);
extern unsigned int pspTimeUs(void);
#endif

void CCollisionData::CalculateTrianglePlanes()
{
#if defined(PLATFORM_PSP)
    // Reserve 16 bytes in front of m_pTrianglePlaneArray for the CColGrid pointer (keeping SetLinkPtr at the end intact)
    uint8 *base = (uint8 *)CMemoryMgr::Malloc(
        16 + m_nNoOfTriangles * sizeof(CColTrianglePlane) + sizeof(CColTrianglePlane) + sizeof(void *), 0);
    *(CColGrid **)base = NULL;
    m_pTrianglePlaneArray = (CColTrianglePlane *)(base + 16);
#else
    // room for the link pointer after the planes (SetLinkPtr)
    m_pTrianglePlaneArray = (CColTrianglePlane *)CMemoryMgr::Malloc(
        // the ports' (#4421): room for an 8-byte link pointer at an 8-byte boundary too
        m_nNoOfTriangles * sizeof(CColTrianglePlane) + sizeof(CColTrianglePlane) + sizeof(void *), 0);
#endif

#if defined(PLATFORM_PSP)
    unsigned int start = pspTimeUs();
#endif
    for (int32 i = 0; i < m_nNoOfTriangles; i++)
        m_pTrianglePlaneArray[i].Set(m_pTriCompressedVectorArray, m_pTriangleArray[i]);

#if defined(PLATFORM_PSP)
    CColGrid *g = PspBuildGrid();
    *(CColGrid **)((uint8 *)m_pTrianglePlaneArray - 16) = g;
    gPspColPlanes.bytes += PspPlaneBytes(m_nNoOfTriangles, g != NULL);
    gPspColPlanes.count++;
    gPspColPlanes.made++;
    gPspColPlanes.madeTris += m_nNoOfTriangles;
    if (g)
        gPspColPlanes.grids++;
    gPspColPlanes.madeUs += pspTimeUs() - start;
#endif
}

#if defined(PLATFORM_PSP)
PspColPlaneStats gPspColPlanes;

unsigned int PspPlaneBytes(int32 numTriangles, bool grid)
{
    return 16 + (numTriangles + 1) * sizeof(CColTrianglePlane) + sizeof(void *) +
           (grid ? sizeof(CColGrid) + numTriangles * sizeof(uint16) : 0);
}

CColGrid *CCollisionData::PspBuildGrid()
{
    if (m_nNoOfTriangles < 48 || !m_pTriangleArray || !m_pTriCompressedVectorArray)
        return NULL;
#if defined(GTASA_PSP_LITE)
    // (was 2560 KB: the PSP-1000's heap has 1.1-1.5 MB free in play, so no model got its grid there and every test
    // went through all its triangles. A grid is 1.2 KB and 2 bytes a triangle)
    if (pspFreeHeapKB() < 640)
        return NULL;
#endif

    const float s = 1.0f / COMPRESSED_TRANSLATION_SCALE;
    float minx = 1.0e30f, miny = 1.0e30f, maxx = -1.0e30f, maxy = -1.0e30f;
    for (int32 i = 0; i < m_nNoOfTriangles; i++)
    {
        const CColTriangle &t = m_pTriangleArray[i];
        const CollisionVector &va = m_pTriCompressedVectorArray[t.m_nIndex1];
        const CollisionVector &vb = m_pTriCompressedVectorArray[t.m_nIndex2];
        const CollisionVector &vc = m_pTriCompressedVectorArray[t.m_nIndex3];
        float ax = va.x * s, bx = vb.x * s, cx = vc.x * s;
        float ay = va.y * s, by = vb.y * s, cy = vc.y * s;
        if (ax < minx) minx = ax;
        if (bx < minx) minx = bx;
        if (cx < minx) minx = cx;
        if (ax > maxx) maxx = ax;
        if (bx > maxx) maxx = bx;
        if (cx > maxx) maxx = cx;
        if (ay < miny) miny = ay;
        if (by < miny) miny = by;
        if (cy < miny) miny = cy;
        if (ay > maxy) maxy = ay;
        if (by > maxy) maxy = by;
        if (cy > maxy) maxy = cy;
    }

    float ex = maxx - minx, ey = maxy - miny;
    float cell = (ex > ey ? ex : ey) * (1.0f / COLGRID_MAX);
    if (cell < 6.0f)
        cell = 6.0f;
    int32 w = (int32)(ex / cell) + 1;
    int32 h = (int32)(ey / cell) + 1;
    if (w > COLGRID_MAX) w = COLGRID_MAX;
    if (h > COLGRID_MAX) h = COLGRID_MAX;
    if (w * h < 2)
        return NULL;

    CColGrid *g = (CColGrid *)CMemoryMgr::Malloc(sizeof(CColGrid) + m_nNoOfTriangles * sizeof(uint16), 0);
    if (!g)
        return NULL;
    uint8 *cellOf = (uint8 *)CMemoryMgr::Malloc(m_nNoOfTriangles, 0);
    if (!cellOf)
    {
        CMemoryMgr::Free(g);
        return NULL;
    }

    g->numCells = w * h;
    g->numTris = m_nNoOfTriangles;
    g->triangles = m_pTriangleArray;

    int32 count[COLGRID_MAX * COLGRID_MAX];
    for (int32 c = 0; c < w * h; c++)
    {
        count[c] = 0;
        g->cellBox[c][0] = g->cellBox[c][1] = 1.0e30f;
        g->cellBox[c][2] = g->cellBox[c][3] = -1.0e30f;
    }

    for (int32 i = 0; i < m_nNoOfTriangles; i++)
    {
        const CColTriangle &t = m_pTriangleArray[i];
        const CollisionVector &va = m_pTriCompressedVectorArray[t.m_nIndex1];
        const CollisionVector &vb = m_pTriCompressedVectorArray[t.m_nIndex2];
        const CollisionVector &vc = m_pTriCompressedVectorArray[t.m_nIndex3];
        float ax = va.x * s, bx = vb.x * s, cx = vc.x * s;
        float ay = va.y * s, by = vb.y * s, cy = vc.y * s;
        float midx = (ax + bx + cx) * (1.0f / 3.0f);
        float midy = (ay + by + cy) * (1.0f / 3.0f);
        int32 gx = (int32)((midx - minx) / cell);
        int32 gy = (int32)((midy - miny) / cell);
        if (gx < 0) gx = 0;
        if (gx >= w) gx = w - 1;
        if (gy < 0) gy = 0;
        if (gy >= h) gy = h - 1;
        int32 k = gy * w + gx;
        cellOf[i] = (uint8)k;
        count[k]++;
        float *cb = g->cellBox[k];
        if (ax < cb[0]) cb[0] = ax;
        if (bx < cb[0]) cb[0] = bx;
        if (cx < cb[0]) cb[0] = cx;
        if (ay < cb[1]) cb[1] = ay;
        if (by < cb[1]) cb[1] = by;
        if (cy < cb[1]) cb[1] = cy;
        if (ax > cb[2]) cb[2] = ax;
        if (bx > cb[2]) cb[2] = bx;
        if (cx > cb[2]) cb[2] = cx;
        if (ay > cb[3]) cb[3] = ay;
        if (by > cb[3]) cb[3] = by;
        if (cy > cb[3]) cb[3] = cy;
    }

    uint16 pos = 0;
    uint16 fill[COLGRID_MAX * COLGRID_MAX];
    for (int32 c = 0; c < w * h; c++)
    {
        g->start[c] = fill[c] = pos;
        pos = (uint16)(pos + count[c]);
    }
    g->start[w * h] = pos;

    for (int32 i = 0; i < m_nNoOfTriangles; i++)
        g->tris[fill[cellOf[i]]++] = (uint16)i;

    CMemoryMgr::Free(cellOf);
    return g;
}
#endif

// the vectors are compressed here, 1/128 to a unit (CompressedFloat.h)
void CCollisionData::GetTrianglePoint(CVector &pt, int32 index) const
{
    pt.x = DecompressTranslationFloat(m_pTriCompressedVectorArray[index].x);
    pt.y = DecompressTranslationFloat(m_pTriCompressedVectorArray[index].y);
    pt.z = DecompressTranslationFloat(m_pTriCompressedVectorArray[index].z);
}

void CCollisionData::GetShadTrianglePoint(CVector &pt, int32 index) const
{
    pt.x = DecompressTranslationFloat(m_pTriCompressedShadVectorArray[index].x);
    pt.y = DecompressTranslationFloat(m_pTriCompressedShadVectorArray[index].y);
    pt.z = DecompressTranslationFloat(m_pTriCompressedShadVectorArray[index].z);
}

void CCollisionData::RemoveTrianglePlanes()
{
#if defined(PLATFORM_PSP)
    if (m_pTrianglePlaneArray)
    {
        uint8 *base = (uint8 *)m_pTrianglePlaneArray - 16;
        CColGrid *g = *(CColGrid **)base;
        gPspColPlanes.bytes -= PspPlaneBytes(m_nNoOfTriangles, g != NULL);
        gPspColPlanes.count--;
        if (g)
            CMemoryMgr::Free(g);
        CMemoryMgr::Free(base);
    }
#else
    if (m_pTrianglePlaneArray)
        CMemoryMgr::Free(m_pTrianglePlaneArray);
#endif
    m_pTrianglePlaneArray = NULL;
}

void CCollisionData::SetLinkPtr(CLink<CCollisionData *> *pLink)
{
    u_native ptr = (u_native)&m_pTrianglePlaneArray[m_nNoOfTriangles];
    // the ports' (#4421): aligned to a pointer's size, as Android's arm64 build has it
    ptr = (ptr + sizeof(void *) - 1) & ~(u_native)(sizeof(void *) - 1);
    *(CLink<CCollisionData *> **)ptr = pLink;
}

CLink<CCollisionData *> *CCollisionData::GetLinkPtr()
{
    u_native ptr = (u_native)&m_pTrianglePlaneArray[m_nNoOfTriangles];
    // the ports' (#4421): aligned to a pointer's size, as Android's arm64 build has it
    ptr = (ptr + sizeof(void *) - 1) & ~(u_native)(sizeof(void *) - 1);
    return *(CLink<CCollisionData *> **)ptr;
}

// Android's frees the uncompressed data first when m_deleteUncompressed is set; here that bit decides whether the data
// is freed at all
CColModel::~CColModel()
{
    if (m_deleteUncompressed && m_pColData)
    {
        if (m_useSingleAlloc)
        {
            CCollision::RemoveTrianglePlanes(m_pColData);
            CMemoryMgr::Free(m_pColData);
        }
        else
        {
            m_pColData->RemoveCollisionVolumes();
            delete m_pColData;
        }
    }
}

// without Android's freeing of the uncompressed data
void CColModel::MakeMultipleAlloc()
{
    if (!m_useSingleAlloc)
        return;

    CCollisionData *p_newCollData = new CCollisionData;

    p_newCollData->Copy(*m_pColData);

    CMemoryMgr::Free(m_pColData);
    m_pColData = p_newCollData;
    m_useSingleAlloc = false;
}

CColModel &CColModel::operator=(const CColModel &cCol)
{
    GetBoundSphere() = cCol.GetBoundSphere();
    GetBoundBox() = cCol.GetBoundBox();

    if (m_pColData)
        m_pColData->Copy(*cCol.m_pColData);

    return *this;
}

void CColModel::AllocateData()
{
    m_useSingleAlloc = false;

    m_pColData = new CCollisionData;
}

// Matches but for the base and index of six adds, all the other way round (lea ecx, [edi + ebp] for the original's
// [ebp + edi]); the pointer's form and the locals' signedness leave them as they are
void CColModel::AllocateData(int32 numSpheres, int32 numBoxes, int32 numLines, int32 numVertices, int32 numTriangles,
                             bool bUseDisksNotLines)
{
    int32 size;
    int32 offset;

    m_useSingleAlloc = true;

    size = sizeof(CCollisionData);
    size += sizeof(CColSphere) * numSpheres;
    if (bUseDisksNotLines)
        size += sizeof(CColDisk) * numLines;
    else
        size += sizeof(CColLine) * numLines;
    size += sizeof(CColBox) * numBoxes;
    size += sizeof(CollisionVector) * numVertices;
    size = align4bytes(size);
    size += sizeof(CColTriangle) * numTriangles;

    m_pColData = (CCollisionData *)CMemoryMgr::Malloc(size, 0);
    // Fix from SilentPatch (MIT, by Silent): the data is CMemoryMgr::Malloc's, not CCollisionData's constructor's, and PC
    // sets every field below but the flags and the shadow triangles, which keep whatever the heap had. The temporary
    // models made here (CTempColModels' peds' and the detached car parts': doors, bumpers, panels, bonnets) could then
    // have colmodel sections or shadow triangles they haven't, and the collision and stencil shadow code read sections
    // or triangles from garbage pointers (the crash on car explosions). Cleared as the constructor clears them
    m_pColData->m_flags = 0;
    m_pColData->m_nNoOfShadTriangles = 0;
    m_pColData->m_nNoOfShadTriangleVerts = 0;
    m_pColData->m_pTriCompressedShadVectorArray = NULL;
    m_pColData->m_pShadTriangleArray = NULL;
    m_pColData->m_nNoOfSpheres = numSpheres;
    m_pColData->m_nNoOfLines = numLines;
    m_pColData->m_nNoOfBoxes = numBoxes;
    m_pColData->m_nNoOfTriangles = numTriangles;

    offset = sizeof(CCollisionData);
    m_pColData->m_pSphereArray = (CColSphere *)((uint8 *)m_pColData + offset);
    offset += numSpheres * sizeof(CColSphere);

    if (numLines)
    {
        m_pColData->m_pLineArray = (CColLine *)((uint8 *)m_pColData + offset);
        if (bUseDisksNotLines)
            offset += numLines * sizeof(CColDisk);
        else
            offset += numLines * sizeof(CColLine);
    }
    else
    {
        m_pColData->m_pLineArray = NULL;
    }

    if (numBoxes)
    {
        m_pColData->m_pBoxArray = (CColBox *)((uint8 *)m_pColData + offset);
        offset += numBoxes * sizeof(CColBox);
    }
    else
    {
        m_pColData->m_pBoxArray = NULL;
    }

    if (numVertices)
    {
        m_pColData->m_pTriCompressedVectorArray = (CollisionVector *)((uint8 *)m_pColData + offset);
        offset = align4bytes(offset + numVertices * sizeof(CollisionVector));
    }
    else
    {
        m_pColData->m_pTriCompressedVectorArray = NULL;
    }

    if (numTriangles)
        m_pColData->m_pTriangleArray = (CColTriangle *)((uint8 *)m_pColData + offset);
    else
        m_pColData->m_pTriangleArray = NULL;

    m_pColData->m_pTrianglePlaneArray = NULL;
    m_pColData->m_useDisksNotLines = bUseDisksNotLines;
}

void CColModel::AllocateData(int32 size)
{
    m_useSingleAlloc = true;

    m_pColData = (CCollisionData *)CMemoryMgr::Malloc(size, 0);
}

// without Android's freeing of the uncompressed data
void CColModel::RemoveCollisionVolumes()
{
    if (m_pColData)
    {
        if (m_useSingleAlloc)
        {
            CCollision::RemoveTrianglePlanes(m_pColData);
            CMemoryMgr::Free(m_pColData);
        }
        else
        {
            m_pColData->RemoveCollisionVolumes();
            delete m_pColData;
        }

        m_pColData = NULL;
    }
}

void CColModel::CalculateTrianglePlanes()
{
    if (m_pColData)
        m_pColData->CalculateTrianglePlanes();
}

void CColModel::RemoveTrianglePlanes()
{
    if (m_pColData)
        m_pColData->RemoveTrianglePlanes();
}

// the third bit starts set here, where Android's starts it clear
CColModel::CColModel()
    : m_pColData(NULL),
      m_level(0),
      m_hasCollisionVolumes(false),
      m_useSingleAlloc(false)
{
    m_deleteUncompressed = true;
}

void *CColModel::operator new(size_t nSize)
{
    return CPools::GetColModelPool().New();
}

// A draft, and out of the #ifdef for the CPool::Delete it brings, which matches and is at 40fbf0.
// One byte: lea eax, [ecx + edx] for the original's [edx + ecx] (symptoms/*pool-delete-lea-operands*)
void CColModel::operator delete(void *pVoid)
{
    CPools::GetColModelPool().Delete((CColModel *)pVoid);
}
