// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "ColBox.h"
#include "ColLine.h"
#include "ColSphere.h"
#include "CompressedFloat.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CColTriangle;
class CColTrianglePlane;

// a collision record's four-character tag, read as a little-endian word: its version. Real names unknown: Android has
// the literals
#define COL_FILE_TAG_COLL 0x4C4C4F43  // "COLL", real name unknown
#define COL_FILE_TAG_COL2 0x324C4F43  // "COL2", real name unknown
#define COL_FILE_TAG_COL3 0x334C4F43  // "COL3", real name unknown
#define COL_FILE_TAG_COL4 0x344C4F43  // "COL4", real name unknown
// after the tag and the record's size, a record starts with the model's name and its model index (16 bits). Real names
// unknown: Android has the literals
#define COL_FILE_NAME_LENGTH 22  // real name unknown
#define COL_FILE_HEADER_SIZE 24  // real name unknown: the name and the model index
template <class T>
class CLink;

// 0x28 bytes: the box, then the sphere
class CBoundingBox
{
    // CWorld::ProcessLineOfSightSectorList grows and shrinks a col model's box and sphere directly
    friend class CWorld;
    CBox m_boxBound;  // 0x0
    CSphere m_sphereBound;  // 0x18
public:
    CBoundingBox();
    const CSphere &GetBoundSphere() const { return m_sphereBound; }
    CSphere &GetBoundSphere() { return m_sphereBound; }
    const CBox &GetBoundBox() const { return m_boxBound; }
    CBox &GetBoundBox() { return m_boxBound; }
    void SetBoundRadius(float r) { m_sphereBound.m_fRadius = r; }
    float GetBoundRadius() const;  // defined after CColModel: see there (FAKEMATCH #4863)
    void SetBoundOffset(const CVector &v) { m_sphereBound.m_vecCentre = v; }
    const CVector &GetBoundOffset() const { return m_sphereBound.m_vecCentre; }
    const CVector &GetBoundBoxMin() const { return m_boxBound.m_vecMin; }
    const CVector &GetBoundBoxMax() const { return m_boxBound.m_vecMax; }
    void SetBoundBoxMin(const CVector &vec) { m_boxBound.m_vecMin = vec; }
    void SetBoundBoxMax(const CVector &vec) { m_boxBound.m_vecMax = vec; }
    void SetBoundBoxMinZ(float fMinZ) { m_boxBound.m_vecMin.z = fMinZ; }
    void SetBoundBoxMaxZ(float fMaxZ) { m_boxBound.m_vecMax.z = fMaxZ; }
};

struct CColModelSection
{
    CBox bb;
    int16 startIndex;
    int16 endIndex;
};

#if defined(PLATFORM_PSP)
// Spatial 8x8 XY triangle grid for large ground/building collision models (after reVC-psp's CColGrid): stored out-of-band
// 16 bytes before m_pTrianglePlaneArray so sizeof(CCollisionData) and SetLinkPtr remain untouched.
#define COLGRID_MAX 8
// the triangle planes (and grids) CCollision keeps for the models last tested: what they hold now, and what making
// them has cost (the heartbeat's collision line takes the differences)
struct PspColPlaneStats
{
    unsigned int bytes, count;                 // now
    unsigned int made, madeTris, madeUs, grids;  // ever
};
extern PspColPlaneStats gPspColPlanes;
unsigned int PspPlaneBytes(int32 numTriangles, bool grid);

struct CColGrid
{
    int32 numCells;
    int32 numTris;
    void *triangles;
    float cellBox[COLGRID_MAX * COLGRID_MAX][4];
    uint16 start[COLGRID_MAX * COLGRID_MAX + 1];
    uint16 tris[1];
};
#endif

// 0x30 bytes (CColModel::AllocateData's new): Android's members, without m_modelSec
class CCollisionData
{
public:
    int16 m_nNoOfSpheres;  // 0x0
    int16 m_nNoOfBoxes;  // 0x2
    int16 m_nNoOfTriangles;  // 0x4
    union
    {
        int8 m_nNoOfLines;  // 0x6
        int8 m_nNoOfDisks;
    };
    union
    {
        uint8 m_flags;  // 0x7
        struct
        {
            uint8 m_useDisksNotLines : 1;
            uint8 m_useColModelSections : 1;
            uint8 m_hasShadowTris : 1;
        };
    };
    CColSphere *m_pSphereArray;  // 0x8
    CColBox *m_pBoxArray;  // 0xc
    union
    {
        CColLine *m_pLineArray;  // 0x10
        CColDisk *m_pDiskArray;
    };
    CollisionVector *m_pTriCompressedVectorArray;  // 0x14
    CColTriangle *m_pTriangleArray;  // 0x18
    CColTrianglePlane *m_pTrianglePlaneArray;  // 0x1c
    int32 m_nNoOfShadTriangles;  // 0x20
    int32 m_nNoOfShadTriangleVerts;  // 0x24
    CollisionVector *m_pTriCompressedShadVectorArray;  // 0x28
    CColTriangle *m_pShadTriangleArray;  // 0x2c
    CCollisionData();
    int32 GetNoOfLines() { return m_useDisksNotLines ? 0 : m_nNoOfLines; }
    CColLine &GetLine(int32 index) { return m_pLineArray[index]; }
    // libGTASA's DWARF declares this (ColModel.h:101); no libGTASA unit defines it
    int32 GetNoOfDisks();
    CColDisk &GetDisk(int32 index) { return m_pDiskArray[index]; }
    CCollisionData &Copy(const CCollisionData &cCol);
    void RemoveCollisionVolumes();
    // the spheres' and the sections' getters at libGTASA's DWARF places (ColModel.h:108-109, :121-122), the order of the
    // original's copies (Collision.obj 411af0-411b20)
    int32 GetNoOfSpheres() { return m_nNoOfSpheres; }
    CColSphere &GetSphere(int32 index) { return m_pSphereArray[index]; }
    void GetTrianglePoint(CVector &pt, int32 index) const;
    void GetShadTrianglePoint(CVector &pt, int32 index) const;
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
    void SetLinkPtr(CLink<CCollisionData *> *pLink);
    CLink<CCollisionData *> *GetLinkPtr();
    // the count and the sections come right before the triangles here
    int32 GetNoOfColModelSections() { return m_useColModelSections ? ((int32 *)m_pTriangleArray)[-1] : 0; }
    const CColModelSection &GetColModelSection(int32 i)
    {
        return ((const CColModelSection *)((int32 *)m_pTriangleArray - 1))[-1 - i];
    }
#if defined(PLATFORM_PSP)
    CColGrid *PspGetGrid() const
    {
        if (!m_pTrianglePlaneArray)
            return NULL;
        CColGrid *g = *(CColGrid **)((uint8 *)m_pTrianglePlaneArray - 16);
        return (g && g->numTris == m_nNoOfTriangles && g->triangles == (void *)m_pTriangleArray) ? g : NULL;
    }
    CColGrid *PspBuildGrid();
#endif
};

// 0x30 bytes, the col model pool's stride
class CColModel : public CBoundingBox
{
public:
    uint8 m_level;  // 0x28
    uint8 m_hasCollisionVolumes : 1;  // 0x29
    uint8 m_useSingleAlloc : 1;
    // Android's third bit, by its place. Here the constructor sets it and the destructor frees the data only when
    // it's set, and nothing frees uncompressed data, so what it means here is unconfirmed
    uint8 m_deleteUncompressed : 1;
    CCollisionData *m_pColData;  // 0x2c
    void SetLevel(uint8 level) { m_level = level; }
    uint8 GetLevel() { return m_level; }
    CColModel();
    ~CColModel();
    static void *operator new(size_t nSize);
    static void operator delete(void *pVoid);
    CColModel &operator=(const CColModel &cCol);
    void AllocateData();
    void AllocateData(int32 numSpheres, int32 numBoxes, int32 numLines, int32 numVertices, int32 numTriangles,
                      bool bUseDisksNotLines);
    void AllocateData(int32 size);
    void RemoveCollisionVolumes();
    CCollisionData *GetCollisionData() { return m_pColData; }
    // libGTASA's DWARF also declares a const GetCollisionData (ColModel.h:204), which no libGTASA unit defines and PC
    // has no code for, so it's left out (lk5, #4475): it paid for GetBoundRadius's definition below, which costs every
    // unit that reads this header one symbol (CStats::ConstructStatLine 55a780, CPedGroup 5f8180)
    void CalculateTrianglePlanes();
    void RemoveTrianglePlanes();
    void MakeMultipleAlloc();
};

// FAKEMATCH (#4863): Android has GetBoundRadius's body in CBoundingBox. Its copy in streaming.obj (406d40) comes after
// CVector(float, float, float)'s precompiled one (406d20) and ahead of CVector::Magnitude2D's (406d50), so its body has
// to be parsed ~2 KB of streaming.cpp's IL later than in the class (a precompiled inline's copy comes out where the
// unit's IL passes its offset in the .pch, docs/symptoms/2026-11-25-1428-*): here, after CCollisionData's and
// CColModel's inlines, it is. Nothing says where the original's header had it
inline float CBoundingBox::GetBoundRadius() const { return m_sphereBound.m_fRadius; }
