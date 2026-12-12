#include "BreakObject.h"
#include "Object.h"
#include "ObjectData.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Core/General.h"
#include "../Core/World.h"
#include "../Effects/fx.h"
#include "../Effects/fxEmitter.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/PostEffects.h"
#include "../RwStuff/lights.h"
#include <rpworld.h>
#include <math.h>
#include "../Core/Arch64Serialize.h"

// BreakInfo_t as a breakable geometry's plugin data stores it (#4421; Android's Arch64Serialize.h has it, the arm64
// DWARF's): PC's 0x34 bytes, the array pointers as plain 32-bit values
typedef struct
{
    uint32 version;
    uint16 numVerts;
    fakePtr verts;
    fakePtr texCoords;
    fakePtr preLitCols;
    uint16 numTris;
    fakePtr vtxIndices;
    fakePtr groupId;
    uint16 numGroups;
    fakePtr pTexture;
    fakePtr texNames;
    fakePtr texMaskNames;
    fakePtr matCols;
} BreakInfo_tSerialize;
static_assert(sizeof(BreakInfo_tSerialize) == 0x34, "the breakable plugin's header is 0x34 bytes");

// Update's angle conversion is Maths.h's RADTODEG: libGTASA's row 1244:14 puts the multiply and the divide in one
// column (was `angle * 180.0f / PI`)

// the breakable plugin's ID: Android's name, which it marks as its own and not confirmed as the original's
#define rwID_BREAKABLEPLUGIN 0x253F2FD

BreakManager_c g_breakMan;
RwInt32 g_BreakablePlugin;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's BreakObject.cpp has 39 of their 39 values as literals too, and no name
// is known for them, so they stay numbers (#4452).
// Its ints are the breakable plugin's format, as Android writes them: 3 floats a vertex and a material colour, 4 bytes
// a prelit colour, 3 indices a triangle, and the fragments' random timer (256 to 288)

void *BreakableConstructor(void *geom, RwInt32 offset, RwInt32 size)
{
    if (g_BreakablePlugin > 0)
    {
        *RWPLUGINOFFSET(BreakInfo_t *, geom, g_BreakablePlugin) = NULL;
    }

    return geom;
}

void *BreakableDestructor(void *geom, RwInt32 offset, RwInt32 size)
{
    BreakInfo_t **ppInfo = RWPLUGINOFFSET(BreakInfo_t *, geom, g_BreakablePlugin);
    BreakInfo_t *pInfo = *ppInfo;

    if (g_BreakablePlugin > 0 && pInfo)
    {
        for (int32 groupId = 0; groupId < pInfo->numGroups; groupId++)
        {
            if (pInfo->pTexture[groupId])
                RwTextureDestroy(pInfo->pTexture[groupId]);
        }

        // A memory-safety fix of PC's own code (#4427, found by the sanitizer run): BreakableStreamRead makes the info
        // and its arrays as one `new char[]` block, which PC frees with `delete` as one BreakInfo_t. That's undefined:
        // cl's and the ports' runtimes happen to free it the same way, but a sized `delete` (C++14) would tell the
        // allocator the block is sizeof(BreakInfo_t) bytes, not its kilobytes. Free it as what it was made as
        delete[] (char *)pInfo;
    }

    return geom;
}

RwStream *BreakableStreamWrite(RwStream *pStream, RwInt32 len, const void *pData, RwInt32 offset, RwInt32 size)
{
    BreakInfo_t **ppInfo = RWPLUGINOFFSET(BreakInfo_t *, pData, g_BreakablePlugin);

    // the ports' (#4421): the pointer as PC's 32-bit presence value
    fakePtr Present = *ppInfo != NULL;
    RwStreamWrite(pStream, &Present, sizeof(Present));

    BreakInfo_t *pInfo = *ppInfo;

    if (!pInfo)
        return pStream;

    BreakInfo_tSerialize Header;
    memset(&Header, 0, sizeof(Header));
    Header.version = pInfo->version;
    Header.numVerts = pInfo->numVerts;
    Header.numTris = pInfo->numTris;
    Header.numGroups = pInfo->numGroups;
    RwStreamWrite(pStream, &Header, sizeof(Header));

    RwStreamWrite(pStream, pInfo->verts, pInfo->numVerts * 3 * sizeof(float));
    RwStreamWrite(pStream, pInfo->texCoords, pInfo->numVerts * 2 * sizeof(float));
    RwStreamWrite(pStream, pInfo->preLitCols, pInfo->numVerts * 4 * sizeof(uint8));
    RwStreamWrite(pStream, pInfo->vtxIndices, pInfo->numTris * 3 * sizeof(uint16));
    RwStreamWrite(pStream, pInfo->groupId, sizeof(uint16) * pInfo->numTris);
    RwStreamWrite(pStream, pInfo->texNames, sizeof(Name32_t) * pInfo->numGroups);
    RwStreamWrite(pStream, pInfo->texMaskNames, sizeof(Name32_t) * pInfo->numGroups);
    RwStreamWrite(pStream, pInfo->matCols, pInfo->numGroups * 3 * sizeof(float));

    return pStream;
}

RwStream *BreakableStreamRead(RwStream *pStream, RwInt32 len, void *pData, RwInt32 offset, RwInt32 size)
{
    BreakInfo_t **ppInfo = RWPLUGINOFFSET(BreakInfo_t *, pData, g_BreakablePlugin);

    // the ports' (#4421): PC's 32-bit presence value, then PC's 0x34-byte header
    fakePtr Present = 0;
    RwStreamRead(pStream, &Present, sizeof(Present));
    *ppInfo = (BreakInfo_t *)(u_native)Present;

    if (*ppInfo == NULL)
        return pStream;

    BreakInfo_tSerialize Header;
    RwStreamRead(pStream, &Header, sizeof(Header));
    BreakInfo_t info;
    memset(&info, 0, sizeof(info));
    info.version = Header.version;
    info.numVerts = Header.numVerts;
    info.numTris = Header.numTris;
    info.numGroups = Header.numGroups;

    int32 sizePInfo = sizeof(BreakInfo_t);
    int32 sizeVerts = info.numVerts * 3 * sizeof(float);
    int32 sizeTexCoords = info.numVerts * 2 * sizeof(float);
    int32 sizePreLitCols = info.numVerts * 4 * sizeof(uint8);
    int32 sizeVtxIndices = info.numTris * 3 * sizeof(uint16);
    int32 sizeGroupId = info.numTris * sizeof(uint16);
    int32 sizeTexNames = info.numGroups * sizeof(Name32_t);
    int32 sizeTexNamesM = info.numGroups * sizeof(Name32_t);
    int32 sizeMatCols = info.numGroups * 3 * sizeof(float);
    int32 sizePTexture = info.numGroups * sizeof(RwTexture *);

    int32 offVerts = sizePInfo;
    int32 offTexCoords = offVerts + sizeVerts;
    int32 offPreLitCols = offTexCoords + sizeTexCoords;
    int32 offVtxIndices = offPreLitCols + sizePreLitCols;
    int32 offGroupId = offVtxIndices + sizeVtxIndices;
    int32 offTexNames = offGroupId + sizeGroupId;
    int32 offTexNamesM = offTexNames + sizeTexNames;
    int32 offMatCols = offTexNamesM + sizeTexNamesM;
    int32 offPTexture = offMatCols + sizeMatCols;

    int32 allocSize = offPTexture + sizePTexture;

    *ppInfo = (BreakInfo_t *)new char[allocSize];
    BreakInfo_t *pInfo = *ppInfo;

    *pInfo = info;

    char *memPtr = (char *)pInfo;

    pInfo->verts = (float *)(memPtr + offVerts);
    RwStreamRead(pStream, (*ppInfo)->verts, sizeVerts);

    pInfo->texCoords = (float *)(memPtr + offTexCoords);
    RwStreamRead(pStream, (*ppInfo)->texCoords, sizeTexCoords);

    pInfo->preLitCols = (uint8 *)(memPtr + offPreLitCols);
    RwStreamRead(pStream, (*ppInfo)->preLitCols, sizePreLitCols);

    pInfo->vtxIndices = (uint16 *)(memPtr + offVtxIndices);
    RwStreamRead(pStream, (*ppInfo)->vtxIndices, sizeVtxIndices);

    pInfo->groupId = (uint16 *)(memPtr + offGroupId);
    RwStreamRead(pStream, (*ppInfo)->groupId, sizeGroupId);

    pInfo->texNames = (Name32_t *)(memPtr + offTexNames);
    RwStreamRead(pStream, (*ppInfo)->texNames, sizeTexNames);

    pInfo->texMaskNames = (Name32_t *)(memPtr + offTexNamesM);
    RwStreamRead(pStream, (*ppInfo)->texMaskNames, sizeTexNamesM);

    pInfo->matCols = (float *)(memPtr + offMatCols);
    RwStreamRead(pStream, (*ppInfo)->matCols, sizeMatCols);

    pInfo->pTexture = (RwTexture **)(memPtr + offPTexture);

    for (int32 groupId = 0; groupId < pInfo->numGroups; groupId++)
    {
        RwTexture *pTexture;
        if (pInfo->texMaskNames[groupId].name[0] == 0)
            pTexture = RwTextureRead(pInfo->texNames[groupId].name, NULL);
        else
            pTexture = RwTextureRead(pInfo->texNames[groupId].name, pInfo->texMaskNames[groupId].name);
        if (pTexture)
            pInfo->pTexture[groupId] = pTexture;
        else
            pInfo->pTexture[groupId] = NULL;
    }

    return pStream;
}

RwInt32 BreakableStreamGetSize(const void *pData, RwInt32 offset, RwInt32 size)
{
    return sizeof(BreakInfo_t);
}

RwBool BreakablePluginAttach()
{
    int iSize = 52;  // unused: libGTASA's DWARF (550, const 52)

    g_BreakablePlugin = RpGeometryRegisterPlugin(sizeof(BreakInfo_t *), rwID_BREAKABLEPLUGIN, BreakableConstructor,
                                                 BreakableDestructor, NULL);

    if (g_BreakablePlugin != -1)
    {
        if (RpGeometryRegisterPluginStream(rwID_BREAKABLEPLUGIN, BreakableStreamRead, BreakableStreamWrite,
                                           BreakableStreamGetSize) < 0)
        {
            g_BreakablePlugin = -1;
        }
    }

    return g_BreakablePlugin != -1;
}

BreakObject_c::BreakObject_c()
{
    m_smashed = false;
    m_active = false;
    m_groups = NULL;
}

BreakObject_c::~BreakObject_c()
{
}

void BreakObject_c::CalcGroupCenter(BreakGroup_t *group)
{
    RwV3d minVec, maxVec;

    minVec.x = minVec.y = minVec.z = 9999999.0f;
    maxVec.x = maxVec.y = maxVec.z = -9999999.0f;

    for (int32 i = 0; i < group->m_numTris; i++)
    {
        for (int j = 0; j < 3; j++)
        {
            if (group->m_tris[i].m_verts[j].x < minVec.x)
            {
                minVec.x = group->m_tris[i].m_verts[j].x;
            }

            if (group->m_tris[i].m_verts[j].x > maxVec.x)
            {
                maxVec.x = group->m_tris[i].m_verts[j].x;
            }

            if (group->m_tris[i].m_verts[j].y < minVec.y)
            {
                minVec.y = group->m_tris[i].m_verts[j].y;
            }

            if (group->m_tris[i].m_verts[j].y > maxVec.y)
            {
                maxVec.y = group->m_tris[i].m_verts[j].y;
            }

            if (group->m_tris[i].m_verts[j].z < minVec.z)
            {
                minVec.z = group->m_tris[i].m_verts[j].z;
            }

            if (group->m_tris[i].m_verts[j].z > maxVec.z)
            {
                maxVec.z = group->m_tris[i].m_verts[j].z;
            }
        }
    }

    RwV3d centerOffset;
    centerOffset.x = (maxVec.x + minVec.x) * 0.5f;
    centerOffset.y = (maxVec.y + minVec.y) * 0.5f;
    centerOffset.z = (maxVec.z + minVec.z) * 0.5f;

    for (int32 i = 0; i < group->m_numTris; i++)
    {
        RwV3dSub(&group->m_tris[i].m_verts[0], &group->m_tris[i].m_verts[0], &centerOffset);
        RwV3dSub(&group->m_tris[i].m_verts[1], &group->m_tris[i].m_verts[1], &centerOffset);
        RwV3dSub(&group->m_tris[i].m_verts[2], &group->m_tris[i].m_verts[2], &centerOffset);
    }

    RwV3dSub(&minVec, &minVec, &centerOffset);
    RwV3dSub(&maxVec, &maxVec, &centerOffset);

    RwV3d wldCenterOffset;
    RwV3dTransformVector(&wldCenterOffset, &centerOffset, &group->m_mat);
    RwV3dAdd(&group->m_mat.pos, &group->m_mat.pos, &wldCenterOffset);

    float lenX = maxVec.x - minVec.x;
    float lenY = maxVec.y - minVec.y;
    float lenZ = maxVec.z - minVec.z;

    if (lenX <= lenY && lenX <= lenZ)
    {
        group->m_restAxisId = BREAK_REST_AXIS_RIGHT;
        group->m_restHeight = lenX * 0.5f;
    }
    else if (lenY <= lenX && lenY <= lenZ)
    {
        group->m_restAxisId = BREAK_REST_AXIS_UP;
        group->m_restHeight = lenY * 0.5f;
    }
    else if (lenZ <= lenY && lenZ <= lenX)
    {
        group->m_restAxisId = BREAK_REST_AXIS_AT;
        group->m_restHeight = lenZ * 0.5f;
    }
}

void BreakObject_c::SetGroupData(RwMatrix *objMat, RwV3d *vel, float error)
{
    for (int32 j = 0; j < m_numGroups; j++)
    {
        m_groups[j].m_mat = *objMat;

        CalcGroupCenter(&m_groups[j]);

        if (vel == NULL)
        {
            m_groups[j].m_vel.x = CGeneral::GetRandomNumberInRange(-error, error);
            m_groups[j].m_vel.y = CGeneral::GetRandomNumberInRange(-error, error);
            m_groups[j].m_vel.z = CGeneral::GetRandomNumberInRange(-error, error);
        }
        else
        {
            m_groups[j].m_vel = *vel;

            if (error != 0.0f)
            {
                m_groups[j].m_vel.x += CGeneral::GetRandomNumberInRange(-error, error);
                m_groups[j].m_vel.y += CGeneral::GetRandomNumberInRange(-error, error);
                m_groups[j].m_vel.z += CGeneral::GetRandomNumberInRange(-error, error);
            }
        }

        m_groups[j].m_spinSpeed = CGeneral::GetRandomNumberInRange(3.0f, 6.0f);
        m_groups[j].m_spinAxis.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        m_groups[j].m_spinAxis.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        m_groups[j].m_spinAxis.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
        RwV3dNormalize(&m_groups[j].m_spinAxis, &m_groups[j].m_spinAxis);

        m_groups[j].m_atRest = false;
    }
}

void BreakObject_c::SetBreakInfo(BreakInfo_t *pInfo, int32 breakStyle)
{
    if (breakStyle == BREAKSTYLE_SMASH)
        m_numGroups = pInfo->numTris;
    else
        m_numGroups = pInfo->numGroups;

    m_groups = new BreakGroup_t[m_numGroups];

    for (int32 j = 0; j < m_numGroups; j++)
    {
        m_groups[j].m_numTris = 0;
        m_groups[j].m_pTexture = NULL;

        int32 numSpaceReqd = 0;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            numSpaceReqd = 1;
        }
        else
        {
            for (int32 i = 0; i < pInfo->numTris; i++)
            {
                if (pInfo->groupId[i] == j)
                    numSpaceReqd++;
            }
        }

        m_groups[j].m_tris = new BreakTri_t[numSpaceReqd];

        m_groups[j].m_timer = CGeneral::GetRandomNumberInRange(256, 288);
    }

    for (int32 i = 0; i < pInfo->numTris; i++)
    {
        int32 groupId;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            groupId = i;
        }
        else
        {
            groupId = pInfo->groupId[i];
        }

        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2012).
        // Android has int32, which turns the first loop's base and index round
        uint32 triId = m_groups[groupId].m_numTris;

        int32 v1 = pInfo->vtxIndices[i * 3 + 0];
        int32 v2 = pInfo->vtxIndices[i * 3 + 1];
        int32 v3 = pInfo->vtxIndices[i * 3 + 2];

        m_groups[groupId].m_tris[triId].m_verts[0].x = pInfo->verts[v1 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[0].y = pInfo->verts[v1 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[0].z = pInfo->verts[v1 * 3 + 2];
        m_groups[groupId].m_tris[triId].m_verts[1].x = pInfo->verts[v2 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[1].y = pInfo->verts[v2 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[1].z = pInfo->verts[v2 * 3 + 2];
        m_groups[groupId].m_tris[triId].m_verts[2].x = pInfo->verts[v3 * 3 + 0];
        m_groups[groupId].m_tris[triId].m_verts[2].y = pInfo->verts[v3 * 3 + 1];
        m_groups[groupId].m_tris[triId].m_verts[2].z = pInfo->verts[v3 * 3 + 2];

        int32 groupId2;

        if (breakStyle == BREAKSTYLE_SMASH)
        {
            groupId2 = pInfo->groupId[i];
        }
        else
        {
            groupId2 = groupId;
        }

        m_groups[groupId].m_pTexture = pInfo->pTexture[groupId2];

        float matR = pInfo->matCols[groupId2 * 3 + 0];
        float matG = pInfo->matCols[groupId2 * 3 + 1];
        float matB = pInfo->matCols[groupId2 * 3 + 2];

        static float lastNonFXAmbR = 32.0f;
        static float lastNonFXAmbG = 32.0f;
        static float lastNonFXAmbB = 32.0f;

        if (!CPostEffects::IsVisionFXActive())
        {
            lastNonFXAmbR = AmbientLightColourForFrame.red * 255.0f;
            lastNonFXAmbG = AmbientLightColourForFrame.green * 255.0f;
            lastNonFXAmbB = AmbientLightColourForFrame.blue * 255.0f;
        }

        // MIN, not CMaths::Min (all nine): libGTASA's DWARF has no inlined call in this function, and each of its rows
        // (876-886) has the load, multiply, add, vmin and conversion at one column (59). That column is 7 to the right
        // of where the value starts, so something 7 characters long, such as a cast, comes before the macro there; what
        // it is can't be told
        m_groups[groupId].m_tris[triId].m_col[0].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v1 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[0].green =
            MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v1 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[0].blue =
            MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v1 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_col[1].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v2 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[1].green =
            MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v2 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[1].blue =
            MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v2 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_col[2].red = MIN(255.0f, lastNonFXAmbR + matR * pInfo->preLitCols[v3 * 4 + 0]);
        m_groups[groupId].m_tris[triId].m_col[2].green =
            MIN(255.0f, lastNonFXAmbG + matG * pInfo->preLitCols[v3 * 4 + 1]);
        m_groups[groupId].m_tris[triId].m_col[2].blue =
            MIN(255.0f, lastNonFXAmbB + matB * pInfo->preLitCols[v3 * 4 + 2]);

        m_groups[groupId].m_tris[triId].m_texCoords[0].u = pInfo->texCoords[v1 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[0].v = pInfo->texCoords[v1 * 2 + 1];
        m_groups[groupId].m_tris[triId].m_texCoords[1].u = pInfo->texCoords[v2 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[1].v = pInfo->texCoords[v2 * 2 + 1];
        m_groups[groupId].m_tris[triId].m_texCoords[2].u = pInfo->texCoords[v3 * 2 + 0];
        m_groups[groupId].m_tris[triId].m_texCoords[2].v = pInfo->texCoords[v3 * 2 + 1];

        m_groups[groupId].m_numTris++;
    }

    for (int32 j = 0; j < m_numGroups; j++)
    {
        if (m_groups[j].m_pTexture)
            m_groups[j].m_pTexture->refCount++;
    }
}

void BreakObject_c::Exit()
{
    if (m_groups)
    {
        for (int32 j = 0; j < m_numGroups; j++)
        {
            if (m_groups[j].m_pTexture)
            {
                RwTextureDestroy(m_groups[j].m_pTexture);
                m_groups[j].m_pTexture = NULL;
            }

            if (m_groups[j].m_tris)
            {
                delete[] m_groups[j].m_tris;
            }
        }

        delete[] m_groups;
    }

    m_active = false;
}

void BreakObject_c::DoCollisionResponse(BreakGroup_t *group, float timeStep, RwV3d *groundNormal, float groundZ)
{
    static float bounce = 0.85f;
    static float speedMult = 0.8f;
    static float error = 0.05f;

    RwV3d inRay;
    inRay.x = group->m_vel.x;
    inRay.y = group->m_vel.y;
    inRay.z = group->m_vel.z;
    float twoCosTheta = 2.0f * RwV3dDotProduct(groundNormal, &inRay) * bounce;

    inRay.x -= twoCosTheta * groundNormal->x;
    inRay.y -= twoCosTheta * groundNormal->y;
    inRay.z -= twoCosTheta * groundNormal->z;

    RwV3d randomVec;
    randomVec.x = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
    randomVec.y = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);
    randomVec.z = CGeneral::GetRandomNumberInRange(-1.0f, 1.0f);

    RwV3dNormalize(&randomVec, &randomVec);
    RwV3dScale(&randomVec, &randomVec, timeStep * error);

    float origLen = RwV3dLength(&inRay);

    RwV3dAdd(&inRay, &inRay, &randomVec);
    RwV3dNormalize(&inRay, &inRay);
    RwV3dScale(&inRay, &inRay, origLen);

    group->m_vel.x = inRay.x * speedMult;
    group->m_vel.y = inRay.y * speedMult;
    group->m_vel.z = inRay.z * speedMult;

    group->m_mat.pos.z = group->m_restHeight + groundZ;

    group->m_spinSpeed = 0.0f;

    if (origLen < 0.05f)
    {
        group->m_atRest = true;

        if (m_smashed)
            group->m_timer = 32 + CGeneral::GetRandomNumberInRange(0, 32);
    }

    if (!m_smashed)
    {
        FxPrtMult_c fxMults(1.0f, 1.0f, 1.0f, 0.1f, 0.3f, 0.0f, 0.15f);

        for (int32 i = 0; i < 4; i++)
        {
            CVector pos = CVector(group->m_mat.pos);
            pos.x += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);
            pos.y += CGeneral::GetRandomNumberInRange(-0.5f, 0.5f);

            CVector speed;
            speed.x = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            speed.y = CGeneral::GetRandomNumberInRange(-0.15f, 0.15f);
            speed.z = 0.0f;

            g_fx.m_fxSysSmoke2->AddParticle(&pos, &speed, 0.0f, &fxMults, FX_NO_ZROT, FX_LIGHT_MULT_FULL,
                                            FX_LIGHT_MULT_LIMIT, false);
        }

        if (m_produceSparks)
        {
            float speedOfObj = RwV3dLength(&group->m_vel);
            CVector pos = CVector(group->m_mat.pos);
            CVector dir = CVector(0.0f, 0.0f, 1.0f);
            CVector vecMoveSpeed;
            vecMoveSpeed.x = 0.0f;
            vecMoveSpeed.y = 0.0f;
            vecMoveSpeed.z = 0.0f;
            g_fx.AddSparks(pos, dir, 2.0f, speedOfObj * 100.0f, vecMoveSpeed, true, 0.4f, 1.0f);
        }
    }
}

void BreakObject_c::DoCollision(BreakGroup_t *group, float timeStep)
{
    if (group->m_mat.pos.z - group->m_restHeight < m_groundZ)
    {
        DoCollisionResponse(group, timeStep, &m_groundNormal, m_groundZ);
    }
}

void BreakObject_c::Update(float timeStep)
{
    bool8 allTimersEnded = true;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC counts a broken object's
    // age and its pieces' timers (256-288, or 32-64 for a smashed piece that has landed) once a frame, so its pieces
    // tumbled for 5 frames and stayed 256-288: 0.2 s and 10-11.5 s at 25 fps, 0.04 s and 1.8-2.1 s at 140, 0.017 s
    // and 0.9-1 s at 300, while their fall is on the time step, so above 60 fps they were gone before they had all
    // landed. Here they count once every 40 ms of the game clock, PC's frame at its 25 fps, so the debris lasts
    // 25 fps's time at every rate; at 25 fps nothing changes
    bool bNewFrame = CTimer::IsNewStep(BREAK_OBJECT_FRAME_MS);

    for (int32 j = 0; j < m_numGroups; j++)
    {
        if (!m_groups[j].m_atRest)
        {
            m_groups[j].m_vel.z -= timeStep * PHYSICAL_GRAVITY;

            m_groups[j].m_mat.pos.x += m_groups[j].m_vel.x * timeStep;
            m_groups[j].m_mat.pos.y += m_groups[j].m_vel.y * timeStep;
            m_groups[j].m_mat.pos.z += m_groups[j].m_vel.z * timeStep;

            if (m_age < 5)
            {
                RwMatrixRotate(&m_groups[j].m_mat, &m_groups[j].m_spinAxis, m_groups[j].m_spinSpeed * timeStep,
                               rwCOMBINEPRECONCAT);
            }
            else
            {
                RwV3d *objVec;

                if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_RIGHT)
                    objVec = &m_groups[j].m_mat.right;
                else if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_UP)
                    objVec = &m_groups[j].m_mat.up;
                else if (m_groups[j].m_restAxisId == BREAK_REST_AXIS_AT)
                    objVec = &m_groups[j].m_mat.at;

                RwV3d upAlignVec = m_groundNormal;
                float angle = acos(RwV3dDotProduct(&upAlignVec, objVec));

                if (CMaths::Abs(angle) > 0.01f)
                {
                    angle = RADTODEG(angle);
                    angle = angle * timeStep * 0.05f;

                    RwV3d rotAxis;
                    RwV3dCrossProduct(&rotAxis, objVec, &upAlignVec);
                    RwV3dNormalize(&rotAxis, &rotAxis);

                    RwV3d objPos = m_groups[j].m_mat.pos;
                    RwMatrixRotate(&m_groups[j].m_mat, &rotAxis, angle, rwCOMBINEPOSTCONCAT);
                    m_groups[j].m_mat.pos = objPos;
                }
            }

            DoCollision(&m_groups[j], timeStep);
        }

        if (bNewFrame)
            m_groups[j].m_timer--;

        if (m_groups[j].m_timer > 0)
        {
            allTimersEnded = false;
        }
        else
        {
            m_groups[j].m_timer = 0;
        }
    }

    if (allTimersEnded)
    {
        Exit();
    }

    if (bNewFrame)
        m_age++;
}

void BreakObject_c::Render(bool8 renderAlphas)
{
    if (renderAlphas != m_drawLast)
        return;

    if (m_numGroups <= 0)
        return;
    else
    {
        RwRaster *pRaster = NULL;
        RwRaster *pNewRaster;

        for (int32 j = 0; j < m_numGroups; j++)
        {
            if (m_groups[j].m_pTexture)
                pNewRaster = RwTextureGetRaster(m_groups[j].m_pTexture);
            else
                pNewRaster = NULL;

            if (pRaster != pNewRaster)
            {
                RenderEnd();
                pRaster = pNewRaster;
                RenderBegin(pRaster, NULL, rwIM3D_VERTEXUV);
            }

            if (!pNewRaster && pRaster == NULL)
            {
                RenderEnd();
                pRaster = NULL;
                RenderBegin(NULL, NULL, rwIM3D_VERTEXUV);
            }

            RwMatrix *trMat = &m_groups[j].m_mat;

            const int32 count = m_groups[j].m_numTris;
            for (int32 i = 0; i < count; i++)
            {
                RwV3d screenVec[3];
                RwV3dTransformPoints(screenVec, m_groups[j].m_tris[i].m_verts, 3, trMat);

                uint8 alpha;

                if (m_smashed)
                    alpha = m_groups[j].m_timer * 8 > 255 ? 255 : m_groups[j].m_timer * 8;
                else
                    alpha = m_groups[j].m_timer * 2 > 255 ? 255 : m_groups[j].m_timer * 2;

                RenderAddTri(screenVec[0].x, screenVec[0].y, screenVec[0].z, screenVec[1].x, screenVec[1].y, screenVec[1].z,
                             screenVec[2].x, screenVec[2].y, screenVec[2].z, m_groups[j].m_tris[i].m_texCoords[0].u,
                             m_groups[j].m_tris[i].m_texCoords[0].v, m_groups[j].m_tris[i].m_texCoords[1].u,
                             m_groups[j].m_tris[i].m_texCoords[1].v, m_groups[j].m_tris[i].m_texCoords[2].u,
                             m_groups[j].m_tris[i].m_texCoords[2].v, m_groups[j].m_tris[i].m_col[0].red,
                             m_groups[j].m_tris[i].m_col[0].green, m_groups[j].m_tris[i].m_col[0].blue, alpha,
                             m_groups[j].m_tris[i].m_col[1].red, m_groups[j].m_tris[i].m_col[1].green,
                             m_groups[j].m_tris[i].m_col[1].blue, alpha, m_groups[j].m_tris[i].m_col[2].red,
                             m_groups[j].m_tris[i].m_col[2].green, m_groups[j].m_tris[i].m_col[2].blue, alpha);
            }
        }

        RenderEnd();
    }
}

BreakManager_c::BreakManager_c()
{
}

BreakManager_c::~BreakManager_c()
{
}

bool8 BreakManager_c::Init()
{
    return true;
}

void BreakManager_c::Exit()
{
}

void BreakManager_c::Update(float timeStep)
{
    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (m_breakObjects[i].m_active)
        {
            m_breakObjects[i].Update(timeStep);
        }
    }
}

void BreakManager_c::Render(bool8 renderAlphas)
{
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);

    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (m_breakObjects[i].m_active)
        {
            m_breakObjects[i].Render(renderAlphas);
        }
    }
}

BreakObject_c *BreakManager_c::GetFirstFreeSlot()
{
    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (!m_breakObjects[i].m_active)
            return &m_breakObjects[i];
    }

    return NULL;
}

void BreakManager_c::ResetAll()
{
    for (int32 i = 0; i < MAX_BREAK_OBJECTS; i++)
    {
        if (m_breakObjects[i].m_active)
        {
            m_breakObjects[i].Exit();
        }
    }
}

bool8 BreakObject_c::Init(CObject *pObj, RwV3d *vel, float error, int32 breakStyle)
{
    if (pObj->m_pRwObject == NULL)
        return false;

    if (RwObjectGetType(pObj->m_pRwObject) == rpATOMIC)
    {
        RpAtomic *pAtomic = (RpAtomic *)pObj->m_pRwObject;
        RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

        BreakInfo_t **ppBreakInfo = RWPLUGINOFFSET(BreakInfo_t *, pGeometry, g_BreakablePlugin);

        if (*ppBreakInfo == NULL)
            return false;

        SetBreakInfo(*ppBreakInfo, breakStyle);

        RwMatrix *objMat = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));
        SetGroupData(objMat, vel, error);

        m_smashed = breakStyle;
        m_active = true;

        m_age = 0;
        m_produceSparks = pObj->m_pObjectInfo->m_produceSparks;
        m_drawLast = pObj->m_nFlags.bDrawLast;

        CColPoint testColPoint;
        CEntity *testEntity;
        RwV3d *origPos = &objMat->pos;

        CVector objPos;

        if ((*ppBreakInfo)->version == 0)
        {
            objPos = CVector(*origPos);
            objPos.z += CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMin().z + 0.25f;
        }
        else
        {
            CVector bbMin = CModelInfo::GetColModel(pObj->GetModelIndex()).GetBoundBoxMin();
            CVector bbMax = CModelInfo::GetModelInfo(pObj->GetModelIndex())->GetColModel().GetBoundBoxMax();
            objPos.x = bbMin.x + (bbMax.x - bbMin.x) * 0.5f;
            objPos.y = bbMin.y + (bbMax.y - bbMin.y) * 0.5f;
            objPos.z = bbMin.z + (bbMax.z - bbMin.z) * 0.5f + 0.25f;
            objPos = pObj->GetMatrix() * objPos;
        }

        if (CWorld::ProcessVerticalLine(objPos, -1000.0f, testColPoint, testEntity, true, false, false, false,
                                        false, false, NULL))
        {
            m_groundZ = testColPoint.GetPosition().z;
            m_groundNormal = testColPoint.GetNormal();

            if (CMaths::Abs(m_groundNormal.x) < 0.01f && CMaths::Abs(m_groundNormal.y) < 0.01f &&
                CMaths::Abs(m_groundNormal.z) < 0.01f)
            {
                m_groundNormal.x = 0.0f;
                m_groundNormal.y = 0.0f;
                m_groundNormal.z = 1.0f;
            }
        }
        else
        {
            m_groundZ = -1000.0f;
            m_groundNormal.x = 0.0f;
            m_groundNormal.y = 0.0f;
            m_groundNormal.z = 1.0f;
        }

        return true;
    }

    return false;
}

bool8 BreakManager_c::Add(CObject *pObject, RwV3d *vel, float error, int32 breakStyle)
{
    BreakObject_c *pBreakObj = GetFirstFreeSlot();

    if (pBreakObj)
    {
        if (pBreakObj->Init(pObject, vel, error, breakStyle))
        {
            return true;
        }
    }

    return false;
}
