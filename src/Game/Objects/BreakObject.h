// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "../Core/dma.h"

class BreakObject_c;
class CObject;

// #4452: a name's 32 bytes and a triangle's 3 corners, as Android has them
typedef struct
{
    char name[32];
} Name32_t;

// 0x34 bytes: what BreakableStreamRead reads and copies
typedef struct
{
    uint32 version;
    uint16 numVerts;
    float *verts;
    float *texCoords;
    uint8 *preLitCols;
    uint16 numTris;
    uint16 *vtxIndices;
    uint16 *groupId;
    uint16 numGroups;
    RwTexture **pTexture;
    Name32_t *texNames;
    Name32_t *texMaskNames;
    float *matCols;
} BreakInfo_t;

// 0x48 bytes
typedef struct
{
    RwV3d m_verts[3];
    RwTexCoords m_texCoords[3];
    RwRGBA m_col[3];
} BreakTri_t;

// 0x74 bytes
typedef struct
{
    RwMatrix m_mat;
    RwV3d m_vel;  // 0x40
    bool8 m_atRest;  // 0x4c
    uint16 m_numTris;  // 0x4e
    BreakTri_t *m_tris;  // 0x50
    RwTexture *m_pTexture;  // 0x54
    uint8 m_restAxisId;  // 0x58
    float m_restHeight;  // 0x5c
    float m_spinSpeed;  // 0x60
    RwV3d m_spinAxis;  // 0x64
    int32 m_timer;  // 0x70
} BreakGroup_t;

// 0x20 bytes
class BreakObject_c
{
    bool8 m_smashed;
    bool8 m_active;
    bool8 m_produceSparks;
    bool8 m_drawLast;
    int32 m_numGroups;
    BreakGroup_t *m_groups;
    int32 m_age;
    float m_groundZ;
    RwV3d m_groundNormal;
    friend class BreakManager_c;
public:
    BreakObject_c();
    ~BreakObject_c();
    bool8 Init(CObject *pObj, RwV3d *vel, float error, int32 breakStyle);
    void Exit();
    void Update(float timeStep);
    void Render(bool8 renderAlphas);
    void DoCollision(BreakGroup_t *group, float timeStep);
    void DoCollisionResponse(BreakGroup_t *group, float timeStep, RwV3d *groundNormal, float groundZ);
    void CalcGroupCenter(BreakGroup_t *group);
    void SetGroupData(RwMatrix *objMat, RwV3d *vel, float error);
    void SetBreakInfo(BreakInfo_t *pInfo, int32 breakStyle);
};

// BreakManager_c's slots: the objects breaking at once. Real name unknown: Android has the literal
#define MAX_BREAK_OBJECTS 64  // real name unknown

class BreakManager_c
{
    BreakObject_c m_breakObjects[MAX_BREAK_OBJECTS];
public:
    BreakManager_c();
    ~BreakManager_c();
    bool8 Init();
    void Exit();
    void Update(float timeStep);
    void Render(bool8 renderAlphas);
    bool8 Add(CObject *pObject, RwV3d *vel, float error, int32 breakStyle);
    void ResetAll();
private:
    BreakObject_c *GetFirstFreeSlot();
};

// BreakManager_c::Add's breakStyle: Android's names
#define BREAKSTYLE_GROUPS 0
#define BREAKSTYLE_SMASH 1

// BreakGroup_t::m_restAxisId, the group's matrix axis along its shortest extent: Android's names
#define BREAK_REST_AXIS_RIGHT 0
#define BREAK_REST_AXIS_UP 1
#define BREAK_REST_AXIS_AT 2

// a break object's age and its groups' timers count once every BREAK_OBJECT_FRAME_MS of the game clock (#4956): PC's
// frame at its 25 fps
#define BREAK_OBJECT_FRAME_MS 40

extern BreakManager_c g_breakMan;

// the breakable object plugin (BreakObject.cpp)
RwBool BreakablePluginAttach();
