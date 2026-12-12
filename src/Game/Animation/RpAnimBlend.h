// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rtquat.h>
#include <rphanim.h>
#include "../Core/dma.h"

// RpAnimBlendClumpInitSkinned's table of a skin's bone positions. Real name unknown: Android has the literal
#define MAX_SKIN_BONE_POSITIONS 64  // real name unknown

struct RpHAnimBlendInterpFrame
{
    RtQuat q;
    RwV3d t;
};

// Defined in RpAnimBlendClump.cpp; which header declares it isn't in the DWARF (this one, unconfirmed)
void RpAnimBlendClumpRemoveAllAssociations(RpClump *pClump);
void RpAnimBlendClumpRemoveAssociations(RpClump *pClump, uint32 flag);
struct AnimBlendFrameData *RpAnimBlendClumpFindFrame(RpClump *pClump, const char *pName);
struct AnimBlendFrameData *RpAnimBlendClumpFindBone(RpClump *pClump, uint32 boneTag);
struct AnimBlendFrameData *RpAnimBlendClumpFindFrameFromHashKey(RpClump *pClump, uint32 key);
void RpAnimBlendAllocateData(RpClump *pClump);
void RpAnimBlendClumpInit(RpClump *pClump);
void RpAnimBlendClumpFillFrameArray(RpClump *pClump, struct AnimBlendFrameData **ppFrameArray);
bool RpAnimBlendClumpIsInitialized(RpClump *pClump);
void RpAnimBlendClumpSetBlendDeltas(RpClump *pClump, uint32 flags, float fBlendDelta);
class CAnimBlendAssociation;
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, const char *pName);
CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump);
CAnimBlendAssociation *RpAnimBlendClumpExtractAssociations(RpClump *pClump);
void RpAnimBlendClumpGiveAssociations(RpClump *pClump, CAnimBlendAssociation *pAnims);
CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump, uint32 flag);
CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAssociation);
CAnimBlendAssociation *RpAnimBlendGetNextAssociation(CAnimBlendAssociation *pAssociation, uint32 flag);
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, uint32 id);
class CAnimBlendHierarchy;
CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, bool bStopFunctionConfusion,
                                                      CAnimBlendHierarchy *pHierarchy);
CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation(RpClump *pClump, CAnimBlendAssociation **pp2ndAnim,
                                                          float *pBlendVal2nd);
CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation(RpClump *pClump);
// Defined in AnimBlendUpdate.cpp; that this header declares it is unconfirmed
void RpAnimBlendClumpUpdateAnimations(RpClump *pClump, float timeStep, bool bOnScreen);
RpHAnimAnimation *RpAnimBlendCreateAnimationForHierarchy(RpHAnimHierarchy *pHierarchy);

// Defined in RpAnimBlend.cpp; that this header declares it is unconfirmed
extern RwInt32 ClumpOffset;
RwBool RpAnimBlendPluginAttach();

class CAnimBlendClumpData;
#define RPANIMBLENDCLUMPDATA(clump) (RWPLUGINOFFSET(CAnimBlendClumpData *, clump, ClumpOffset))
// the clump's CAnimBlendClumpData itself. libGTASA's rows put all of a `*RPANIMBLENDCLUMPDATA(c)` read (the slot's
// address and its load) at one column, the dereference's, where the two written out have a column each: a macro
// (#2777). real name unknown: named after the slot's macro
#define RPANIMBLENDCLUMPDATAPTR(clump) (*RPANIMBLENDCLUMPDATA(clump))
