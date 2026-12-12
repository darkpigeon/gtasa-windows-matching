/* PC only: the stencil shadows, which Android doesn't have, so all of this is written from the asm, and the names are
   made up unless a label gave them */

// the original's file defines d3d8.h's 12 IIDs at 87275c-87281c, after its plain .rdata (MAX_HORIZ_MOUSE_ACCEL and
// handlingMgr.h's constants) and before birds.cpp's, in its .rdata's run: the DirectX 9.0b SDK's d3d8.h read under
// INITGUID gives exactly those, in that order, and as cl writes the file's plain .rdata where its last member is, ahead
// of the game's headers. windows.h comes in ahead of <initguid.h>, or its own headers' GUIDs would be made too, and its
// MoveMemory macro would rename CMemoryMgr's (controllerconfig.h's #undef). dxguid.lib has the same GUIDs, which LINK
// would pull and put among the libraries' data
// sa_modern leaves out d3d8.h, which the Windows SDK doesn't have: nothing here uses it, it was only read for where the
// original's GUIDs are
#ifndef PLATFORM_LINUX // the Linux port defines no DirectX GUIDs (docs/linux-port.md)
#include <windows.h>
#include <initguid.h>
#undef MoveMemory
#endif
#include <rwcore.h>
#include <rpworld.h>

#include "Sprite.h"
#include "color.h"
#include "sprite2d.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Effects/fx.h"
#include "../Maths/Vector.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Pools.h"
#include "../Core/PtrList.h"
#include "../Core/Sector.h"
#include "../Core/TimeCycle.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/handlingMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/setup.h"
#include "../skeleton/skeleton.h"

// LittleTest
#include "../Core/Pad.h"

// The numbers left bare in this file (#4452) are the shadow volumes' geometry: a triangle's 3 corners and 3 edges, a
// quad's 6 vertices (two triangles) and its 4 corners as subscripts, and the colours' components and alphas, written as
// literals by Android too.

// The stencil shadows' constants, here with CStencilShadowObject, which only this file knows (StencilShadows.h, which
// this file doesn't include, only declares what other units call). All PC only, so all names are made up
// the shadow objects, and their m_nType: a building's or object's shadow, or a vehicle's
#define MAX_STENCIL_SHADOW_OBJECTS 64  // real name unknown
#define STENCIL_SHADOW_TYPE_BUILDING 1  // real name unknown
#define STENCIL_SHADOW_TYPE_VEHICLE 2  // real name unknown
// the frame buffer depth (bits) the stencil shadows need
#define STENCIL_SHADOW_MIN_RASTER_DEPTH 32  // real name unknown
// how far a volume is pushed away from the light: a plane's or heli's, any other vehicle's, and a building's
#define STENCIL_SHADOW_FLYING_EXTRUDE 40.0f  // real name unknown
#define STENCIL_SHADOW_VEHICLE_EXTRUDE 5.0f  // real name unknown
#define STENCIL_SHADOW_BUILDING_EXTRUDE 60.0f  // real name unknown
// the distance from the centre the entities get their shadows within, and its square
#define STENCIL_SHADOW_RANGE 50.0f  // real name unknown
#define STENCIL_SHADOW_RANGE_SQR 2500.0f  // real name unknown

/* An entity's shadow, kept in one of two lists: the free ones and the ones in use */
class CStencilShadowObject
{
public:
    CEntity *m_pOwner;
    Int16 m_nNumShadowTriangles;
    UInt8 m_nType; /* STENCIL_SHADOW_TYPE_BUILDING or STENCIL_SHADOW_TYPE_VEHICLE */
    Int32 m_nMaxVertices;
    Int32 m_nNumVertices;
    CVector *m_pVertices;
    CStencilShadowObject *m_pNext;
    CStencilShadowObject *m_pPrev;

    CStencilShadowObject();
    ~CStencilShadowObject();
    CStencilShadowObject *Init(CEntity *pEntity, UInt8 type);
    void Shutdown();
};

// the original's file works out Camera.h and handlingMgr.h's constants at startup (854aa0-854b40, #383), and then
// constructs these (854b60)
CStencilShadowObject aStencilShadowObjects[MAX_STENCIL_SHADOW_OBJECTS];

// The file's plain globals, defined last to first as the original's .bss has them (c6a168-c6a17c)
struct CStencilShadowEdge;
CVector *pointOut;
CVector *pointIn;
CStencilShadowEdge *pStencilShadowEdges;
CStencilShadowObject *pStencilShadowObjects;
CStencilShadowObject *pFreeStencilShadowObjects;

RwV3d vecStencilShadowLightDirection = {1.0f, 1.0f, -2.0f};

/* A shadow's silhouette edges, while it's built: pairs of indices into pointOut */
struct CStencilShadowEdge
{
    UInt16 m_nVertex1;
    UInt16 m_nVertex2;
};

CStencilShadowObject::CStencilShadowObject()
{
}

CStencilShadowObject::~CStencilShadowObject()
{
}

// real name unknown: named from what it does (PC only): empties the temporary buffers (was sub_70F8F0)
void ResetStencilShadowBuffers()
{
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

// real name unknown: named from what it does (PC only): takes indices from the temporary buffer (was sub_70F900)
RwImVertexIndex *AllocStencilShadowIndices(Int32 *pFirstIndex, Int32 numIndices)
{
    RwImVertexIndex *pIndices = &TempBufferRenderIndexList[TempBufferIndicesStored];

    *pFirstIndex = TempBufferIndicesStored;
    TempBufferIndicesStored += numIndices;
    return pIndices;
}

// real name unknown: named from what it does (PC only): takes vertices from the temporary buffer (was sub_70F930)
RwIm3DVertex *AllocStencilShadowVertices(Int32 numVertices)
{
    RwIm3DVertex *pVertices = &TempVertexBuffer.m_3d[TempBufferVerticesStored];
    TempBufferVerticesStored += numVertices;
    return pVertices;
}

/* True for an object that's invisible, has exploded or has been shattered. The three flags are read into bools first,
   as the original's shift-and-test of each shows; tested straight in the return, cl tests the bits in place (2026-11-18) */
// real name unknown: named from what it does (PC only) (was sub_70F950)
inline bool IsStencilShadowCasterHidden(CEntity *pEntity)
{
    if (pEntity->GetIsTypeObject())
    {
        CObject *pObject = (CObject *)pEntity;
        bool bInvisible = !pEntity->GetIsVisible();
        bool bExploded = pObject->m_nObjectFlags.bHasExploded;
        bool bShattered = pObject->m_nObjectFlags.bHasBeenShattered;
        return bInvisible || bExploded || bShattered;
    }
    return false;
}

// PC-only function with no name or use in any source (was FAKEMATCH #2925; closed as unimprovable, maintainer 2026-11-19)
// StencilShadowsReturnThis is the copy of a thiscall function of an unknown class that returns its object
// (`mov eax, ecx`), which nothing in the exe calls. Without the class it's a free function with an invented name,
// and `__fastcall` passes its object in ecx as `this` would be.
// real name unknown: named from what it does (PC only); nothing calls it (was sub_70F990)
void *__fastcall StencilShadowsReturnThis(void *p)
{
    return p;
}

// PC-only stub with no name or use in any source (was FAKEMATCH #2925; closed as unimprovable, maintainer 2026-11-19)
// nullsub_449 is written as a free function with its placeholder name:
// nothing in the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
// It's defined ahead of AreStencilShadowsEnabled, as cl writes a function where its body is parsed: the original has
// that inline's copy (70f9b0) after it (definition order fitted to the original's layout, untagged: maintainer's ruling
// 2026-11-28 12:43Z, #3750; #3751 wp5)
void nullsub_449()
{
}

// real name unknown: named from what it does (PC only): medium effects quality or better and a 32-bit raster (was sub_70f9b0)
inline bool AreStencilShadowsEnabled()
{
    bool bEnabled = false;

    if (g_fx.GetFxQuality() >= FX_QUALITY_MEDIUM &&
        RwRasterGetDepth(RwCameraGetRaster(Scene.camera)) >= STENCIL_SHADOW_MIN_RASTER_DEPTH)
        bEnabled = true;
    return bEnabled;
}
#if defined(__GNUC__) || defined(__clang__)
// the other units' calls (Shadows.cpp, specialfx.cpp) take cl's out-of-line copy of the inline (70f9b0); clang and gcc
// emit one only where a use isn't inlined, so the port (and modern.py's clang link at -O2, #4714) takes its address
static bool (*const portAreStencilShadowsEnabled)() __attribute__((used)) = AreStencilShadowsEnabled;
#elif defined(_MSC_VER)
// the IDE projects' Normal build (MSVC, #4839): a modern cl emits the copy only where it's needed too, and has no
// attribute that keeps an unused object, so the pointer that takes its address has external linkage instead
extern bool (*const portAreStencilShadowsEnabled)();
bool (*const portAreStencilShadowsEnabled)() = AreStencilShadowsEnabled;
#endif

bool InitUnknownRenderingSubsystem()
{
    RwD3D9SetStencilClear(0);
    pFreeStencilShadowObjects = aStencilShadowObjects;
    pStencilShadowObjects = NULL;
    for (Int32 i = 0; i < MAX_STENCIL_SHADOW_OBJECTS; i++)
    {
        CStencilShadowObject *pObject = &aStencilShadowObjects[i];

        pObject->m_pOwner = NULL;
        pObject->m_nNumShadowTriangles = 0;
        pObject->m_nType = 0;
        pObject->m_nNumVertices = 0;
        pObject->m_nMaxVertices = 0;
        pObject->m_pVertices = NULL;
        if (i == 0)
            pObject->m_pPrev = NULL;
        else
            pObject->m_pPrev = &aStencilShadowObjects[i - 1];
        if (i == MAX_STENCIL_SHADOW_OBJECTS - 1)
            pObject->m_pNext = NULL;
        else
            pObject->m_pNext = &aStencilShadowObjects[i + 1];
    }
    return true;
}

/* Adds edge a-b to the silhouette, or takes it out if it's there already: an edge two triangles facing the light
   share isn't on it */
// real name unknown: named from what it does (PC only): adds or takes out a silhouette edge (was sub_70fa70)
static void AddStencilShadowEdge(CStencilShadowEdge *pEdges, UInt16 *pNumEdges, UInt16 a, UInt16 b)
{
    for (Int32 i = 0; i < *pNumEdges; i++)
    {
        if ((pEdges[i].m_nVertex1 == a && pEdges[i].m_nVertex2 == b) ||
            (pEdges[i].m_nVertex1 == b && pEdges[i].m_nVertex2 == a))
        {
            if (*pNumEdges > 1)
            {
                pEdges[i].m_nVertex1 = pEdges[*pNumEdges - 1].m_nVertex1;
                pEdges[i].m_nVertex2 = pEdges[*pNumEdges - 1].m_nVertex2;
            }
            (*pNumEdges)--;
            return;
        }
    }
    pEdges[*pNumEdges].m_nVertex1 = a;
    pEdges[*pNumEdges].m_nVertex2 = b;
    (*pNumEdges)++;
}

/* Builds a vehicle's shadow volume from its collision model's shadow mesh: the triangles facing the light as they are,
   the others pushed away from it, and the silhouette's edges joining the two */
// (frame2, 2026-11-15) The original's frame, read slot by slot with frame-model.py original, is sorted by
// references per byte only if the triangle's three points are one object (vecC alone, 500, sits below vecWorldA's 750)
// and the edge loop's two points share its slot as one 48-byte object (38 references over 48 bytes, 791, between the
// key-1000 slots and vecWorld's 750): the arrays below. The rest: vecOrigin and vecTip in a block of their own (not EH
// alias-live, so they share with vecFarA/vecFarC), each loop with its own index (two slots in the original), the far
// points computed A, B, C (the original's slots by computation order) and stored A, C, B, numTriangles before pEdges
// and the point pointers before numPoints (the order of their four stores), and the vertex count's `+= 3` in both
// arms (the jump optimiser merges the tails, so the add isn't scheduled into the loop test).
// The 48-byte object is the edge's quad, its four corners in one array: the two points, then each one pushed away from
// the light (fm4, 2026-11-19, #2611), where two separate far points left vec[2] and vec[3] unused. Both orders of the
// far corners give the same bytes; the index order (vec[2] from vec[0], vec[3] from vec[1]) is kept.
// real name unknown: named from what it does (PC only) (was sub_70fae0)
bool BuildVehicleStencilShadowVolume(CStencilShadowObject *pObject, const CVector &vecCentre)
{
    CEntity *pEntity = pObject->m_pOwner;
    float fExtrude;

    if (pEntity->GetIsTypeVehicle() && (((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_PLANE ||
                                        ((CVehicle *)pEntity)->GetVehicleType() == VEHICLE_TYPE_HELI))
        fExtrude = STENCIL_SHADOW_FLYING_EXTRUDE;
    else
        fExtrude = STENCIL_SHADOW_VEHICLE_EXTRUDE;

    CCollisionData *pColData = pEntity->GetColModel().GetCollisionData();

    if (!pColData)
        return false;
    if (pColData->m_nNoOfShadTriangles != pObject->m_nNumShadowTriangles)
        return false;

    CMatrix *pMatrix = &pEntity->GetMatrix();

    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        ((CBike *)pEntity)->CalculateLeanMatrix();
        pMatrix = &((CBike *)pEntity)->m_LeanMatrix;
    }

    CMatrix invMatrix;

    Invert(*pMatrix, invMatrix);

    CVector vecLight = vecStencilShadowLightDirection;
    CVector vecLocalLight;
    {
        CVector vecOrigin(0.0f, 0.0f, 0.0f);
        CVector vecTip = vecStencilShadowLightDirection;

        vecOrigin = invMatrix * vecOrigin;
        vecTip = invMatrix * vecTip;

        vecLocalLight = vecTip - vecOrigin;
    }
    Int32 numTriangles = pObject->m_nNumShadowTriangles;
    CStencilShadowEdge *pEdges = pStencilShadowEdges;
    UInt16 numEdges;

    pObject->m_nNumVertices = 0;
    numEdges = 0;
    CVector *pPointsIn = pointIn;
    CVector *pPointsOut = pointOut;
    Int32 numPoints = pColData->m_nNoOfShadTriangleVerts;

    for (Int32 i = 0; i < numPoints; i++)
        pColData->GetShadTrianglePoint(pPointsIn[i], i);
    TransformPoints(pPointsOut, numPoints, *pMatrix, pPointsIn);

    for (Int32 i = 0; i < numTriangles; i++)
    {
        CColTriangle &triangle = pColData->m_pShadTriangleArray[i];
        UInt16 a = triangle.m_nIndex1;
        UInt16 b = triangle.m_nIndex2;
        UInt16 c = triangle.m_nIndex3;
        CVector vecIn[3];
        CVector vecWorld[3];

        vecIn[0] = pPointsIn[a];
        vecIn[1] = pPointsIn[b];
        vecIn[2] = pPointsIn[c];
        vecWorld[0] = pPointsOut[a];
        vecWorld[1] = pPointsOut[b];
        vecWorld[2] = pPointsOut[c];
        CVector vecAB = vecIn[1] - vecIn[0];
        CVector vecAC = vecIn[2] - vecIn[0];
        CVector vecNormal;

        vecNormal.FromCross(vecAB, vecAC);

        if (DotProduct(vecNormal, vecLocalLight) >= 0.0f)
        {
            AddStencilShadowEdge(pEdges, &numEdges, a, b);
            AddStencilShadowEdge(pEdges, &numEdges, b, c);
            AddStencilShadowEdge(pEdges, &numEdges, c, a);
            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecWorld[0];
            *pVertices++ = vecWorld[2];
            *pVertices = vecWorld[1];
            pObject->m_nNumVertices += 3;
        }
        else
        {
            CVector vecFarA = vecWorld[0] + vecLight * fExtrude;
            CVector vecFarB = vecWorld[1] + vecLight * fExtrude;
            CVector vecFarC = vecWorld[2] + vecLight * fExtrude;

            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecFarA;
            *pVertices++ = vecFarC;
            *pVertices = vecFarB;
            pObject->m_nNumVertices += 3;
        }
    }

    for (Int32 i = 0; i < numEdges; i++)
    {
        UInt16 vertex1 = pEdges[i].m_nVertex1;
        UInt16 vertex2 = pEdges[i].m_nVertex2;
        CVector vec[4];

        vec[0] = pPointsOut[vertex1];
        vec[1] = pPointsOut[vertex2];
        vec[2] = vec[0] + vecLight * fExtrude;
        vec[3] = vec[1] + vecLight * fExtrude;

        if (pObject->m_nNumVertices + 6 >= pObject->m_nMaxVertices)
            break;
        CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

        *pVertices++ = vec[0];
        *pVertices++ = vec[1];
        *pVertices++ = vec[2];
        *pVertices++ = vec[1];
        *pVertices++ = vec[3];
        *pVertices = vec[2];
        pObject->m_nNumVertices += 6;
    }
    return true;
}

/* The same for a building or an object, pushed 60 away from the light */
bool someShittyCrash_afterCarBlownUp(CStencilShadowObject *pObject, const CVector &vecCentre)
{
    CEntity *pEntity = pObject->m_pOwner;

    CCollisionData *pColData = pEntity->GetColModel().GetCollisionData();

    if (!pColData)
        return false;
    if (pColData->m_nNoOfShadTriangles != pObject->m_nNumShadowTriangles)
        return false;

    CMatrix *pMatrix = &pEntity->GetMatrix();

    CMatrix invMatrix;

    Invert(*pMatrix, invMatrix);

    CVector vecLight = vecStencilShadowLightDirection;
    CVector vecLocalLight;
    {
        CVector vecOrigin(0.0f, 0.0f, 0.0f);
        CVector vecTip = vecStencilShadowLightDirection;

        vecOrigin = invMatrix * vecOrigin;
        vecTip = invMatrix * vecTip;

        vecLocalLight = vecTip - vecOrigin;
    }
    Int32 numTriangles = pObject->m_nNumShadowTriangles;
    CStencilShadowEdge *pEdges = pStencilShadowEdges;
    UInt16 numEdges;

    pObject->m_nNumVertices = 0;
    numEdges = 0;
    CVector *pPointsIn = pointIn;
    CVector *pPointsOut = pointOut;
    Int32 numPoints = pColData->m_nNoOfShadTriangleVerts;

    for (Int32 i = 0; i < numPoints; i++)
        pColData->GetShadTrianglePoint(pPointsIn[i], i);
    TransformPoints(pPointsOut, numPoints, *pMatrix, pPointsIn);

    for (Int32 i = 0; i < numTriangles; i++)
    {
        CColTriangle &triangle = pColData->m_pShadTriangleArray[i];
        UInt16 a = triangle.m_nIndex1;
        UInt16 b = triangle.m_nIndex2;
        UInt16 c = triangle.m_nIndex3;
        CVector vecIn[3];
        CVector vecWorld[3];

        vecIn[0] = pPointsIn[a];
        vecIn[1] = pPointsIn[b];
        vecIn[2] = pPointsIn[c];
        vecWorld[0] = pPointsOut[a];
        vecWorld[1] = pPointsOut[b];
        vecWorld[2] = pPointsOut[c];
        CVector vecAB = vecIn[1] - vecIn[0];
        CVector vecAC = vecIn[2] - vecIn[0];
        CVector vecNormal;

        vecNormal.FromCross(vecAB, vecAC);

        if (DotProduct(vecNormal, vecLocalLight) >= 0.0f)
        {
            AddStencilShadowEdge(pEdges, &numEdges, a, b);
            AddStencilShadowEdge(pEdges, &numEdges, b, c);
            AddStencilShadowEdge(pEdges, &numEdges, c, a);
            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecWorld[0];
            *pVertices++ = vecWorld[2];
            *pVertices = vecWorld[1];
            pObject->m_nNumVertices += 3;
        }
        else
        {
            CVector vecFarA = vecWorld[0] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
            CVector vecFarB = vecWorld[1] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
            CVector vecFarC = vecWorld[2] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;

            if (pObject->m_nNumVertices + 3 >= pObject->m_nMaxVertices)
                break;
            CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

            *pVertices++ = vecFarA;
            *pVertices++ = vecFarC;
            *pVertices = vecFarB;
            pObject->m_nNumVertices += 3;
        }
    }

    for (Int32 i = 0; i < numEdges; i++)
    {
        UInt16 vertex1 = pEdges[i].m_nVertex1;
        UInt16 vertex2 = pEdges[i].m_nVertex2;
        CVector vec[4];

        vec[0] = pPointsOut[vertex1];
        vec[1] = pPointsOut[vertex2];
        vec[2] = vec[0] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;
        vec[3] = vec[1] + vecLight * STENCIL_SHADOW_BUILDING_EXTRUDE;

        if (pObject->m_nNumVertices + 6 >= pObject->m_nMaxVertices)
            break;
        CVector *pVertices = &pObject->m_pVertices[pObject->m_nNumVertices];

        *pVertices++ = vec[0];
        *pVertices++ = vec[1];
        *pVertices++ = vec[2];
        *pVertices++ = vec[1];
        *pVertices++ = vec[3];
        *pVertices = vec[2];
        pObject->m_nNumVertices += 6;
    }
    return true;
}

// real name unknown: named from what it does (PC only) (was sub_710AF0)
bool SetStencilShadowLightFromLight(RpLight *pLight)
{
    if (!pLight)
        return false;
    CVector vecDir = RwFrameGetMatrix(RpLightGetFrame(pLight))->at;
    vecDir.Normalise();
    vecStencilShadowLightDirection = vecDir;
    return true;
}

// real name unknown: named from what it does (PC only) (was sub_710b50)
bool SetStencilShadowLightDirection(const CVector &vecDirection)
{
    CVector vecDir = vecDirection;
    vecDir.Normalise();
    vecStencilShadowLightDirection = vecDir;
    return true;
}

/* The entity's shadow, if it has one. Everything but ListEntities' vehicle loop has this inlined, and that loop calls
   it */
// real name unknown: named from what it does (PC only) (was sub_710ba0)
CStencilShadowObject *FindStencilShadowObject(CEntity *pEntity)
{
    for (CStencilShadowObject *pObject = pStencilShadowObjects; pObject; pObject = pObject->m_pNext)
    {
        if (pObject->m_pOwner == pEntity)
            return pObject;
    }
    return NULL;
}

/* A definition order fitted to the original's layout: StencilShadows is PC only, so no DWARF or Android text shows the
   original's. The next six come here, ahead of MoveStencilShadowObject and RenderStencilShadowVolumes (declared below).
   Init and Shutdown inline MoveStencilShadowObject and RenderStencilShadows calls RenderStencilShadowVolumes, both
   defined later, so cl holds those three a pass and writes them after the two distance functions, as the original's
   711160-7113b0 has them */
inline void MoveStencilShadowObject(CStencilShadowObject **ppFrom, CStencilShadowObject **ppTo, CStencilShadowObject *pObject);
bool RenderStencilShadowVolumes(const CRGBA &colourArg);

/* The signed square of an entity's distance from its bounding sphere: negative inside it. Two copies, one for each
   type of shadow */
// real name unknown: named from what it does (PC only): the first of two copies (was sub_711160)
static float GetStencilShadowDistSq(CEntity *pEntity, const CVector &vecCentre)
{
    CColModel &colModel = pEntity->GetColModel();
    CVector vecSphereCentre;

    pEntity->TransformIntoWorldSpace(vecSphereCentre, colModel.GetBoundOffset());
    float fRadius = colModel.GetBoundRadius();
    float fDistance = (vecCentre - vecSphereCentre).Magnitude();
    float fSign = 1.0f;

    if (fDistance < fRadius)
        fSign = -1.0f;
    fDistance -= fRadius;
    fSign *= fDistance;
    fSign *= fDistance;
    return fSign;
}

// real name unknown: named from what it does (PC only): the second of two copies, for vehicles (was sub_7111f0)
static float GetStencilShadowDistSq2(CEntity *pEntity, const CVector &vecCentre)
{
    CColModel &colModel = pEntity->GetColModel();
    CVector vecSphereCentre;

    pEntity->TransformIntoWorldSpace(vecSphereCentre, colModel.GetBoundOffset());
    float fRadius = colModel.GetBoundRadius();
    float fDistance = (vecCentre - vecSphereCentre).Magnitude();
    float fSign = 1.0f;

    if (fDistance < fRadius)
        fSign = -1.0f;
    fDistance -= fRadius;
    fSign *= fDistance;
    fSign *= fDistance;
    return fSign;
}

CStencilShadowObject *CStencilShadowObject::Init(CEntity *pEntity, UInt8 type)
{
    if (type > 0 && type <= 2)
    {
        CCollisionData *pColData = pEntity->GetColModel().GetCollisionData();

        if (pColData && pColData->m_hasShadowTris)
        {
            Int32 numTriangles = pColData->m_nNoOfShadTriangles;

            if (numTriangles <= 0)
                return NULL;
            m_nNumShadowTriangles = numTriangles;
            m_nMaxVertices = numTriangles * 15;
            m_pOwner = pEntity;
            m_nType = type;
            m_nNumVertices = 0;
            m_pVertices = (CVector *)CMemoryMgr::Malloc(m_nMaxVertices * sizeof(CVector), 0);
            REGREF(m_pOwner, &m_pOwner);
            MoveStencilShadowObject(&pFreeStencilShadowObjects, &pStencilShadowObjects, this);
            return this;
        }
    }
    return NULL;
}

void CStencilShadowObject::Shutdown()
{
    TIDYREF(m_pOwner, &m_pOwner);
    m_pOwner = NULL;
    m_nType = 0;
    m_nNumVertices = 0;
    m_nMaxVertices = 0;
    if (m_pVertices)
    {
        CMemoryMgr::Free(m_pVertices);
        m_pVertices = NULL;
    }
    MoveStencilShadowObject(&pStencilShadowObjects, &pFreeStencilShadowObjects, this);
}

void ShutdownStencilShadows() // real name unknown: named from what it does (PC only) (was sub_711390)
{
    CStencilShadowObject *pObject = pStencilShadowObjects;

    while (pObject)
    {
        CStencilShadowObject *pNext = pObject->m_pNext;

        pObject->Shutdown();
        pObject = pNext;
    }
}

/* Renders the shadows: the volumes into the stencil buffer, front faces counting up and back faces down, then a
   darkening rectangle over the screen wherever the count isn't zero */
bool RenderStencilShadows() // real name unknown: named from what it does (PC only) (was sub_7113b0)
{
    if (!AreStencilShadowsEnabled())
        return false;

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONMASK, (void *)0xffffffff);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONWRITEMASK, (void *)0xffffffff);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTION, (void *)rwSTENCILFUNCTIONALWAYS);
    RwRenderStateSet(rwRENDERSTATESTENCILFAIL, (void *)rwSTENCILOPERATIONKEEP);
    RwRenderStateSet(rwRENDERSTATESTENCILZFAIL, (void *)rwSTENCILOPERATIONKEEP);
    RwRenderStateSet(rwRENDERSTATESTENCILPASS, (void *)rwSTENCILOPERATIONKEEP);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONREF, (void *)0);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESTENCILZFAIL, (void *)rwSTENCILOPERATIONINCR);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLFRONT);
    RenderStencilShadowVolumes(CRGBA(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATESTENCILZFAIL, (void *)rwSTENCILOPERATIONDECR);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    RenderStencilShadowVolumes(CRGBA(0, 0, 0, 255));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEFLAT);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTIONREF, (void *)1);
    RwRenderStateSet(rwRENDERSTATESTENCILFUNCTION, (void *)rwSTENCILFUNCTIONLESSEQUAL);
    RwRenderStateSet(rwRENDERSTATESTENCILFAIL, (void *)rwSTENCILOPERATIONKEEP);
    RwRenderStateSet(rwRENDERSTATESTENCILZFAIL, (void *)rwSTENCILOPERATIONKEEP);
    RwRenderStateSet(rwRENDERSTATESTENCILPASS, (void *)rwSTENCILOPERATIONKEEP);
    CSprite2d::InitPerFrame();

    CRGBA colour(0, 0, 0, 50);

    colour.alpha = (colour.alpha * CTimeCycle::GetShadowStrength()) >> 8;
    CSprite2d::DrawRect(CRect(0.0f, 0.0f, (float)RsGlobal.screenWidth, (float)RsGlobal.screenHeight), colour);
    RwRenderStateSet(rwRENDERSTATESTENCILENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATESHADEMODE, (void *)rwSHADEMODEGOURAUD);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    return true;
}

/* Moves pObject from the list ppFrom heads to the head of ppTo's */
// real name unknown: named from what it does (PC only): moves an object from one list to the head of another (was sub_710bc0)
inline void MoveStencilShadowObject(CStencilShadowObject **ppFrom, CStencilShadowObject **ppTo, CStencilShadowObject *pObject)
{
    if (!pObject->m_pPrev)
    {
        CStencilShadowObject *pNext = pObject->m_pNext;

        *ppFrom = pNext;
        if (pNext)
            pNext->m_pPrev = NULL;
    }
    else if (!pObject->m_pNext)
        pObject->m_pPrev->m_pNext = NULL;
    else
    {
        pObject->m_pNext->m_pPrev = pObject->m_pPrev;
        pObject->m_pPrev->m_pNext = pObject->m_pNext;
    }

    pObject->m_pNext = *ppTo;
    pObject->m_pPrev = NULL;
    *ppTo = pObject;
    if (pObject->m_pNext)
        pObject->m_pNext->m_pPrev = pObject;
}

// real name unknown: named from what it does (PC only) (was sub_710C20)
void FlushStencilShadowBuffers(bool bForce, Int32 numIndices, Int32 numVertices)
{
    if (TempBufferIndicesStored + numIndices >= TEMPBUFFERINDEXSIZE ||
        TempBufferVerticesStored + numVertices >= TEMPBUFFERVERTSIZE || bForce)
    {
        if (TempBufferIndicesStored && TempBufferVerticesStored)
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
            LittleTest();
            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL,
                                rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;
        }
    }
}

// real name unknown: named from what it does (PC only) (was sub_710cc0)
void FlushStencilShadowBuffersIfFull(Int32 numIndices, Int32 numVertices)
{
    if (TempBufferIndicesStored + numIndices >= TEMPBUFFERINDEXSIZE ||
        TempBufferVerticesStored + numVertices >= TEMPBUFFERVERTSIZE)
    {
        if (TempBufferIndicesStored && TempBufferVerticesStored)
        {
            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
            LittleTest();
            if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL,
                                rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
            {
                RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
                RwIm3DEnd();
            }
            TempBufferVerticesStored = 0;
            TempBufferIndicesStored = 0;
        }
    }
}

/* Draws every shadow's volume in colour, two triangles at a time and then the odd one out */
// real name unknown: named from what it does (PC only) (was sub_710d50)
bool RenderStencilShadowVolumes(const CRGBA &colourArg)
{
    CRGBA colour = colourArg;
    CStencilShadowObject *pNext;

    ResetStencilShadowBuffers();
    for (CStencilShadowObject *pObject = pStencilShadowObjects; pObject; pObject = pNext)
    {
        CVector *pShadowVertices;
        Int32 numQuads;
        Int32 i;
        Int32 q;

        pNext = pObject->m_pNext;
        pShadowVertices = pObject->m_pVertices;
        numQuads = pObject->m_nNumVertices / 6;
        i = 0;
        for (q = 0; q < numQuads; q++)
        {
            CVector v0 = pShadowVertices[i + 0];
            CVector v1 = pShadowVertices[i + 1];
            CVector v2 = pShadowVertices[i + 2];
            CVector v3 = pShadowVertices[i + 3];
            CVector v4 = pShadowVertices[i + 4];
            CVector v5 = pShadowVertices[i + 5];
            Int32 first;

            i += 6;
            FlushStencilShadowBuffersIfFull(6, 6);
            RwImVertexIndex *pIndices = AllocStencilShadowIndices(&first, 6);
            pIndices[0] = first;
            pIndices[1] = first + 1;
            pIndices[2] = first + 2;
            pIndices[3] = first + 3;
            pIndices[4] = first + 4;
            pIndices[5] = first + 5;
            // Accepted as the original's: PC-only code, class P1, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2826;
            // mobile has no stencil shadows, so there's no Android text, row or DWARF). The vertex pointer set again
            // for each vertex keeps each one's colour store next to its position: with one pointer cl's scheduler sinks
            // them below all the positions, and a CVector array with the setters in a loop is 804 bytes off
            RwIm3DVertex *pBase = AllocStencilShadowVertices(6);
            RwIm3DVertex *pVertices = pBase;
            RwIm3DVertexSetPos(pVertices, v0.x, v0.y, v0.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[1];
            RwIm3DVertexSetPos(pVertices, v1.x, v1.y, v1.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[2];
            RwIm3DVertexSetPos(pVertices, v2.x, v2.y, v2.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[3];
            RwIm3DVertexSetPos(pVertices, v3.x, v3.y, v3.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[4];
            RwIm3DVertexSetPos(pVertices, v4.x, v4.y, v4.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[5];
            RwIm3DVertexSetPos(pVertices, v5.x, v5.y, v5.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
        }
        if ((pObject->m_nNumVertices / 3) & 1)
        {
            CVector v0 = pShadowVertices[i + 0];
            CVector v1 = pShadowVertices[i + 1];
            CVector v2 = pShadowVertices[i + 2];
            Int32 first;

            FlushStencilShadowBuffersIfFull(3, 3);
            RwImVertexIndex *pIndices = AllocStencilShadowIndices(&first, 3);
            pIndices[0] = first;
            pIndices[1] = first + 1;
            pIndices[2] = first + 2;
            // Accepted as the original's: PC-only code, class P1, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2826;
            // mobile has no stencil shadows, so there's no Android text, row or DWARF). The vertex pointer set again
            // for each vertex keeps each one's colour store next to its position: with one pointer cl's scheduler sinks
            // them below all the positions, and a CVector array with the setters in a loop is 804 bytes off
            RwIm3DVertex *pBase = AllocStencilShadowVertices(3);
            RwIm3DVertex *pVertices = pBase;
            RwIm3DVertexSetPos(pVertices, v0.x, v0.y, v0.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[1];
            RwIm3DVertexSetPos(pVertices, v1.x, v1.y, v1.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
            pVertices = &pBase[2];
            RwIm3DVertexSetPos(pVertices, v2.x, v2.y, v2.z);
            RwIm3DVertexSetRGBA(pVertices, colour.red, colour.green, colour.blue, colour.alpha);
        }
    }

    if (TempBufferIndicesStored && TempBufferVerticesStored)
    {
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, NULL);
        LittleTest();
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXXYZ | rwIM3D_VERTEXRGBA))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
        TempBufferVerticesStored = 0;
        TempBufferIndicesStored = 0;
    }
    return true;
}

// real name unknown: named from what it does (PC only) (was sub_7116E0)
CStencilShadowObject *CreateStencilShadow(CEntity *pEntity, UInt8 type, bool bFindExisting)
{
    if (bFindExisting)
    {
        CStencilShadowObject *pObject = FindStencilShadowObject(pEntity);

        if (pObject)
            return pObject;
    }

    CStencilShadowObject *pObject = pFreeStencilShadowObjects;

    if (pObject && pObject->Init(pEntity, type))
        return pObject;
    return NULL;
}

void RemoveStencilShadow(CEntity *pEntity) // real name unknown: named from what it does (PC only) (was sub_711730)
{
    CStencilShadowObject *pObject = FindStencilShadowObject(pEntity);

    if (pObject)
        pObject->Shutdown();
}

/* Drops the shadows that are no longer wanted and, unless bCleanUpOnly, gives the vehicles, buildings and objects within
   50 of vecCentre theirs. False when it ran out of free shadows. The if/else and the nested ifs keep one epilogue for
   every return true, as the original has. PC only, so no text or rows show its loops. The object walks are `while`s,
   reading the next object first as the sector walks do; as `for (...; pObject = pNext)` the else arm's walk would leak
   its loop frequency onto the vehicle loop (docs/decompiling.md#cl-13s-inliner-weights) and cl would inline
   FindStencilShadowObject there, where the original calls it. The sector walks are written out twice: as a helper cl
   expands them only if it's __forceinline (cost78 253, too big to inline by weight at any frequency) */
bool CStencilShadows__ListEntities(const CVector &vecCentre, bool bCleanUpOnly)
{
    CStencilShadowObject *pObject;
    CStencilShadowObject *pNext;

    if (bCleanUpOnly)
    {
        pObject = pStencilShadowObjects;
        while (pObject)
        {
            CEntity *pEntity = pObject->m_pOwner;

            pNext = pObject->m_pNext;
            if (!pEntity || IsStencilShadowCasterHidden(pEntity))
                pObject->Shutdown();
            pObject = pNext;
        }
    }
    else
    {
        pObject = pStencilShadowObjects;
        while (pObject)
        {
            CEntity *pEntity = pObject->m_pOwner;

            pNext = pObject->m_pNext;
            if (pEntity && !IsStencilShadowCasterHidden(pEntity))
            {
                switch (pObject->m_nType)
                {
                case STENCIL_SHADOW_TYPE_BUILDING:
                    if (GetStencilShadowDistSq(pEntity, vecCentre) > STENCIL_SHADOW_RANGE_SQR ||
                        !pEntity->IsInCurrentArea())
                        pObject->Shutdown();
                    break;
                case STENCIL_SHADOW_TYPE_VEHICLE:
                    if (GetStencilShadowDistSq2(pEntity, vecCentre) > STENCIL_SHADOW_RANGE_SQR)
                        pObject->Shutdown();
                    break;
                }
            }
            else
                pObject->Shutdown();
            pObject = pNext;
        }

        if (pFreeStencilShadowObjects)
        {
            CVehiclePool *pPool = CPools::ms_pVehiclePool;
            Int32 size = pPool->GetSize();

            for (Int32 i = 0; i < size; i++)
            {
                CVehicle *pVehicle = pPool->GetSlot(i);

                if (!pVehicle)
                    continue;
                CColModel *pColModel = &pVehicle->GetColModel();
                if (pColModel && pColModel->GetCollisionData() && pColModel->GetCollisionData()->m_hasShadowTris &&
                    pVehicle->m_listEntryInfo.GetHeadPtr() && !FindStencilShadowObject(pVehicle) &&
                    GetStencilShadowDistSq2(pVehicle, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                {
                    if (!pFreeStencilShadowObjects)
                        return false;
                    pFreeStencilShadowObjects->Init(pVehicle, STENCIL_SHADOW_TYPE_VEHICLE);
                    if (!pFreeStencilShadowObjects)
                        return false;
                }
            }

            if (pFreeStencilShadowObjects)
            {
                CVector vecPos = vecCentre;
                float fMinX = vecPos.x - STENCIL_SHADOW_RANGE;
                float fMinY = vecPos.y - STENCIL_SHADOW_RANGE;
                float fMaxX = vecPos.x + STENCIL_SHADOW_RANGE;
                float fMaxY = vecPos.y + STENCIL_SHADOW_RANGE;
                Int32 nLeft = MAX((Int32)SECTOR_FROM_COORD(fMinX), 0);
                Int32 nTop = MAX((Int32)SECTOR_FROM_COORD(fMinY), 0);
                Int32 nRight = MIN((Int32)SECTOR_FROM_COORD(fMaxX), NUM_SECTORS_X - 1);
                Int32 nBottom = MIN((Int32)SECTOR_FROM_COORD(fMaxY), NUM_SECTORS_Y - 1);

                CWorld::AdvanceCurrentScanCode();
                for (Int32 y = nTop; y <= nBottom; y++)
                {
                    for (Int32 x = nLeft; x <= nRight; x++)
                    {
                        CPtrNode *pNode = CWorld::GetSector(x, y).GetOverlapBuildingPtrList().GetHeadPtr();

                        while (pNode)
                        {
                            CEntity *pEntity = (CEntity *)pNode->GetPtr();
                            pNode = pNode->GetNextPtr();

                            if (pEntity->m_nFlags.bIsProcObject || IsStencilShadowCasterHidden(pEntity))
                                continue;
                            CColModel *pColModel = &pEntity->GetColModel();
                            if (!pColModel || !pColModel->GetCollisionData() ||
                                !pColModel->GetCollisionData()->m_hasShadowTris)
                                continue;
                            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                                continue;
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                            if (!pEntity->IsInCurrentArea())
                                continue;
                            if (CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetModelType() != MI_TYPE_ATOMIC)
                                continue;
                            if (FindStencilShadowObject(pEntity))
                                continue;
                            if (GetStencilShadowDistSq(pEntity, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                            {
                                if (!pFreeStencilShadowObjects)
                                    return false;
                                pFreeStencilShadowObjects->Init(pEntity, STENCIL_SHADOW_TYPE_BUILDING);
                                if (!pFreeStencilShadowObjects)
                                    return false;
                            }
                        }

                        pNode = CWorld::GetRepeatSector(x, y).GetOverlapObjectPtrList().GetHeadPtr();

                        while (pNode)
                        {
                            CEntity *pEntity = (CEntity *)pNode->GetPtr();
                            pNode = pNode->GetNextPtr();

                            if (pEntity->m_nFlags.bIsProcObject || IsStencilShadowCasterHidden(pEntity))
                                continue;
                            CColModel *pColModel = &pEntity->GetColModel();
                            if (!pColModel || !pColModel->GetCollisionData() ||
                                !pColModel->GetCollisionData()->m_hasShadowTris)
                                continue;
                            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                                continue;
                            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                            if (!pEntity->IsInCurrentArea())
                                continue;
                            if (CModelInfo::GetModelInfo(pEntity->m_nModelIndex)->GetModelType() != MI_TYPE_ATOMIC)
                                continue;
                            if (FindStencilShadowObject(pEntity))
                                continue;
                            if (GetStencilShadowDistSq(pEntity, vecCentre) <= STENCIL_SHADOW_RANGE_SQR)
                            {
                                if (!pFreeStencilShadowObjects)
                                    return false;
                                pFreeStencilShadowObjects->Init(pEntity, STENCIL_SHADOW_TYPE_BUILDING);
                                if (!pFreeStencilShadowObjects)
                                    return false;
                            }
                        }
                    }
                }
            }
        }
    }
    return true;
}

bool CStencilShadows__Process(const CVector &vecCentre)
{
    // only this function reads them, and the original has them after the file's dynamically initialised array
    // (c6a898, c6a899), where a function's statics go (docs/decompiling.md, "The order of a file's .bss")
    static UInt8 nStencilShadowSlot;
    static UInt8 nStencilShadowFrame;

    if (!AreStencilShadowsEnabled())
        return false;

    nStencilShadowFrame++;
    if ((nStencilShadowFrame & 7) == 0)
        CStencilShadows__ListEntities(vecCentre, false);
    else
        CStencilShadows__ListEntities(vecCentre, true);

    pStencilShadowEdges = (CStencilShadowEdge *)CMemoryMgr::Malloc(0x6000, 0);
    pointIn = (CVector *)CMemoryMgr::Malloc(0x6000, 0);
    pointOut = (CVector *)CMemoryMgr::Malloc(0x6000, 0);

    Int32 numType1 = 0;
    CStencilShadowObject *pObject = pStencilShadowObjects;

    while (pObject)
    {
        CStencilShadowObject *pNext = pObject->m_pNext;

        switch (pObject->m_nType)
        {
        case STENCIL_SHADOW_TYPE_BUILDING:
            if ((numType1 & 3) == nStencilShadowSlot)
                someShittyCrash_afterCarBlownUp(pObject, vecCentre);
            numType1++;
            break;
        case STENCIL_SHADOW_TYPE_VEHICLE:
            BuildVehicleStencilShadowVolume(pObject, vecCentre);
            break;
        }
        pObject = pNext;
    }

    nStencilShadowSlot = (nStencilShadowSlot + 1) & 3;
    CMemoryMgr::Free(pStencilShadowEdges);
    pStencilShadowEdges = NULL;
    CMemoryMgr::Free(pointIn);
    pointIn = NULL;
    CMemoryMgr::Free(pointOut);
    pointOut = NULL;
    return true;
}
