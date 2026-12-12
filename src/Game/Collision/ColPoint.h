// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "ColData.h"

// the size of the CColPoint arrays that CCollision::ProcessColModels fills: it adds a point only while it has fewer
// than MAX_COLLISION_POINTS - 1. Real name unknown: Android has the literals
#define MAX_COLLISION_POINTS 32  // real name unknown

// 0x2c bytes
// up to the last one used
enum
{
    COLPOINT_PIECETYPE_DEFAULT,
    COLPOINT_PIECETYPE_BONNET,
    COLPOINT_PIECETYPE_TRUNK,
    COLPOINT_PIECETYPE_FRONTBUMPER,
    COLPOINT_PIECETYPE_REARBUMPER,
    COLPOINT_PIECETYPE_FRONTLEFTDOOR,
    COLPOINT_PIECETYPE_FRONTRIGHTDOOR,
    COLPOINT_PIECETYPE_REARLEFTDOOR,
    COLPOINT_PIECETYPE_REARRIGHTDOOR,
    COLPOINT_PIECETYPE_FRONTLEFTWING,
    COLPOINT_PIECETYPE_FRONTRIGHTWING,
    COLPOINT_PIECETYPE_REARLEFTWING,
    COLPOINT_PIECETYPE_REARRIGHTWING,
    COLPOINT_PIECETYPE_FRONTLEFTWHEEL,
    COLPOINT_PIECETYPE_FRONTRIGHTWHEEL,
    COLPOINT_PIECETYPE_REARLEFTWHEEL,
    COLPOINT_PIECETYPE_REARRIGHTWHEEL,
    COLPOINT_PIECETYPE_FRONTBIKEWHEEL,
    COLPOINT_PIECETYPE_REARBIKEWHEEL,
    COLPOINT_PIECETYPE_WINDSCREEN,
};

// Each run of member functions is in libGTASA's DWARF declaration order, the order of the original's copies of the
// inline bodies (cl 13 writes them out in definition order; the virtuals keep the vtable's order)
class CColPoint
{
public:
    // public, where libGTASA's DWARF has it private (with no friend records): CCarCtrl::GenerateOneRandomCar and
    // CPed::ProcessEntityCollision read it directly. Android's ColPoint.h makes both friends, but `friend class
    // CCarCtrl;` is a name more in every unit including this (+1 on Stats.cpp's keys, which have no room; #2512's
    // CShopping::LoadStats failed at one too)
    CVector m_vecPosition;
private:
    float pad;
    CVector m_vecNormal;
    float pad2;
    ColData m_dataA;
    ColData m_dataB;
    float m_fDepth;
public:
    // no declared constructor, as in libGTASA's DWARF (ColPoint.h:63) and Android: the implicit one (CVector's
    // members make it non-trivial) is carctrl.cpp's copy at 4217b0, which CBike::ProcessEntityCollision's static array
    // builds through the vector constructor iterator. cl 13 makes it right after its first user in each unit, and
    // that user waits a pass, as the original's emission order shows (#3750)
    void SetPosition(float x, float y, float z) { m_vecPosition = CVector(x, y, z); }
    void SetPosition(const CVector &vec) { m_vecPosition = vec; }
    CVector &GetPosition() { return m_vecPosition; }
    void SetNormal(float x, float y, float z) { m_vecNormal = CVector(x, y, z); }
    void SetNormal(const CVector &vec) { m_vecNormal = vec; }
    CVector &GetNormal() { return m_vecNormal; }
    void SetDataA(const ColData &data) { m_dataA = data; }
    ColData GetDataA() { return m_dataA; }
    void SetSurfaceTypeA(uint8 nSurfaceType) { m_dataA.m_nSurfaceType = nSurfaceType; }
    uint8 GetSurfaceTypeA() { return m_dataA.m_nSurfaceType; }
    void SetPieceTypeA(uint8 nPieceType) { m_dataA.m_nPieceType = nPieceType; }
    uint8 GetPieceTypeA() { return m_dataA.m_nPieceType; }
    // libGTASA's DWARF declares these two (ColPoint.h:89, 90), as Android's ColPoint.h does, and no unit of libGTASA
    // defines them; they pay for the count-fragile units' header moves (#3499)
    void SetLightingA(uint8);
    uint8 GetLightingA();
    void SetDataB(const ColData &data) { m_dataB = data; }
    ColData GetDataB() { return m_dataB; }
    void SetSurfaceTypeB(uint8 nSurfaceType) { m_dataB.m_nSurfaceType = nSurfaceType; }
    uint8 GetSurfaceTypeB() { return m_dataB.m_nSurfaceType; }
    void SetPieceTypeB(uint8 nPieceType) { m_dataB.m_nPieceType = nPieceType; }
    uint8 GetPieceTypeB() { return m_dataB.m_nPieceType; }
    void SetLightingB(uint8 light) { m_dataB.m_lighting = light; }
    uint8 GetLightingB() { return m_dataB.m_lighting; }
    void SetDepth(float fDepth) { m_fDepth = fDepth; }
    float GetDepth() { return m_fDepth; }
    CColPoint &operator=(const CColPoint &p);
};
