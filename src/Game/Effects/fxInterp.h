// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

// a time or key stored as 8.8 fixed point (fxInterp.cpp's and fxSystem.cpp's). libGTASA's rows put all of each `x / 256.0f` (the load, the conversion and
// the multiply) at one column, where written out the division has its own: a macro (#2777). real name unknown: named
// from what it does
#define FX_DIV256(x) ((x) / 256.0f)
// the fixed-point scales the effects' files are loaded into: times, FxInterpInfoU255_c's keys, a system's cull distance
// and FxSystem_c's const time are in 256ths (FX_DIV256 reads them back); FxInterpInfo32_c's keys in 1000ths and
// FxInterpInfo255_c's in 128ths. Real names unknown: Android has the literals
#define FX_FIXED_SCALE 256.0f  // real name unknown
#define FX_KEY32_SCALE 1000.0f  // real name unknown
#define FX_KEY255_SCALE 128.0f  // real name unknown

class FxInterpInfo_c
{
public:
    bool8 m_looped;
    int8 m_numKeys;
    int8 m_numAttribs;
    uint16 *m_times;
    FxInterpInfo_c();
    virtual ~FxInterpInfo_c();
    virtual void Load(s_native fileId) = 0;
};

class FxInterpInfoFloat_c : public FxInterpInfo_c
{
public:
    float **m_keys;
    FxInterpInfoFloat_c();
    virtual ~FxInterpInfoFloat_c();
    virtual void Load(s_native fileId);
    void GetVal(float *values, float t);
    float GetVal(int32 attribId, float t, float dt);
};

class FxInterpInfoU255_c : public FxInterpInfo_c
{
public:
    uint16 **m_keys;
    FxInterpInfoU255_c();
    virtual ~FxInterpInfoU255_c();
    virtual void Load(s_native fileId);
    void GetVal(float *values, float t);
};

class FxInterpInfo32_c : public FxInterpInfo_c
{
public:
    int16 **m_keys;
    FxInterpInfo32_c();
    virtual ~FxInterpInfo32_c();
    virtual void Load(s_native fileId);
    void GetVal(float *values, float t);
};

class FxInterpInfo255_c : public FxInterpInfo_c
{
public:
    int16 **m_keys;
    FxInterpInfo255_c();
    virtual ~FxInterpInfo255_c();
    virtual void Load(s_native fileId);
    void GetVal(float *values, float t);
};
