// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "List.h"
#include "../Core/dma.h"

struct RpHAnimBlendInterpFrame;
struct AnimBlendFrameData;

typedef void (*AnimBlendFrameCallback)(AnimBlendFrameData *, void *);

// AnimBlendFrameData::Flags bits: not in the DWARF (macros?); names ours, not the original's (unconfirmed), as Android
// has them. On frame 0, ANIMFRAME_COMPRESSED says the clump's animations run compressed (a cutscene's)
#define ANIMFRAME_IGNORE_ROTATION 0x2
#define ANIMFRAME_IGNORE_TRANSLATION 0x4
#define ANIMFRAME_VELOCITY_EXTRACTION 0x8
#define ANIMFRAME_VELOCITY_EXTRACTION_3D 0x10
#define ANIMFRAME_UPDATED_OFFSCREEN 0x20
#define ANIMFRAME_COMPRESSED 0x40
#define ANIMFRAME_UPDATED 0x80

// the frame data array and an association's node array are allocated on a 64-byte (cache line) boundary, their sizes
// rounded up to it. Real name unknown: Android has the literal
#define ANIM_BLEND_ALIGNMENT 64  // real name unknown

struct AnimBlendFrameData
{
    RwInt8 Flags;
    union
    {
        RwV3d posn;
        RwV3d bonePosition;
    };
    union
    {
        RwFrame *pFrame;
        RpHAnimBlendInterpFrame *pStdKeyFrame;
    };
    int32 boneTag;
};

class CAnimBlendAssociation;
class CAnimBlendHierarchy;

class CAnimBlendClumpData
{
    // not in the DWARF (friends never are): RpAnimBlendClump.cpp walks the association list
    friend CAnimBlendAssociation *RpAnimBlendClumpAddAssociation(RpClump *pClump, CAnimBlendAssociation *pAssociation,
                                                                 uint32 PlayFlags, float fStartTime,
                                                                 float fBlendAmount);
    friend void RpAnimBlendClumpSetBlendDeltas(RpClump *pClump, uint32 flag, float delta);
    friend void RpAnimBlendClumpRemoveAssociations(RpClump *pClump, uint32 flag);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, const char *pName);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, uint32 id);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetAssociation(RpClump *pClump, bool bStopFunctionConfusion,
                                                                 CAnimBlendHierarchy *pHierarchy);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation(RpClump *pClump, CAnimBlendAssociation **pp2ndAnim,
                                                                     float *pBlendVal2nd);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation(RpClump *pClump);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainAssociation_N(RpClump *pClump, int32 N);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetMainPartialAssociation_N(RpClump *pClump, int32 N);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump, uint32 flag);
    friend CAnimBlendAssociation *RpAnimBlendClumpGetFirstAssociation(RpClump *pClump);
    friend void RpAnimBlendClumpUpdateAnimations(RpClump *pClump, float timeStep, bool bOnScreen);
    friend void RpAnimBlendClumpPauseAllAnimations(RpClump *pClump);
    friend void RpAnimBlendClumpUnPauseAllAnimations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumAssociations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumPartialAssociations(RpClump *pClump);
    friend int32 RpAnimBlendClumpGetNumNonPartialAssociations(RpClump *pClump);
    friend CAnimBlendAssociation *RpAnimBlendClumpExtractAssociations(RpClump *pClump);
    friend void RpAnimBlendClumpGiveAssociations(RpClump *pClump, CAnimBlendAssociation *pAssociations);

    ListLink m_list;
    union
    {
        int32 m_numFrames;
        int32 m_numBones;
    };
    float *m_pExtractedVelocity;
    AnimBlendFrameData *m_pFrameDataArray;

public:
    // throw(): RpAnimBlendAllocateData's `new CAnimBlendClumpData` (4d5f50) has no exception handling in the original,
    // the only function in the game missing the EH /GX would give it (#533's scan of all 366 units); this may well be
    // the original's own spelling, and stands in for a per-file /GX- otherwise (maintainer, 2026-11-19)
    CAnimBlendClumpData() throw();
    ~CAnimBlendClumpData();
    void SetNumberOfBones(int32 num);
    int32 GetNumberOfBones() { return m_numBones; }
    // inline (AnimBlendClumpData.h:93): RpAnimBlendClumpInit's copy calls SetNumberOfBones
    void SetNumberOfFrames(int32 num) { SetNumberOfBones(num); }
    int32 GetNumberOfFrames() { return m_numFrames; }
    // The inline body isn't in the DWARF; from its users (IKChain_c::Init)
    AnimBlendFrameData *GetFrameDataArray() { return m_pFrameDataArray; }
    void ForAllFrames(AnimBlendFrameCallback cb, void *pData);
    // SetVelocityPtr to GetList in libGTASA's DWARF order (AnimBlendClumpData.h:102-107), as AnimBlendUpdate.obj's
    // copies of GetVelocityPtr and GetList are in the original (4d1370, 4d1380)
    void SetVelocityPtr(float *pVelocity) { m_pExtractedVelocity = pVelocity; }
    float *GetVelocityPtr() { return m_pExtractedVelocity; }
    // its one user (CCutsceneObject::SetModelIndex) sets the first frame's ANIMFRAME_VELOCITY_EXTRACTION_3D flag; the
    // clearing branch is unconfirmed
    void SetExtract3dVelocity(bool extract)
    {
        if (extract)
            m_pFrameDataArray[0].Flags |= ANIMFRAME_VELOCITY_EXTRACTION_3D;
        else
            m_pFrameDataArray[0].Flags &= ~ANIMFRAME_VELOCITY_EXTRACTION_3D;
    }
    ListLink *GetList() { return &m_list; }
    void LoadFramesIntoSPR();
    void ForAllFramesInSPR(AnimBlendFrameCallback cb, void *pData, uint32 addr);
};
