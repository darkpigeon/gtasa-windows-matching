#include "fxPrim.h"

#include <stdio.h>

#include "fxManager.h"
#include "fxUtils.h"

// The numbers left bare in this file (#4452) are Android's literals too: m_matVals_i16's twelve values, the matrix's
// right, up, at and position three by three

// Android's (its fxPrim.cpp:7): the file's .data (8a6230)
RwBlendFunction g_blendFunctions[FX_NUM_BLEND_FUNCTIONS] = {
    rwBLENDZERO,      rwBLENDONE,          rwBLENDSRCCOLOR,    rwBLENDINVSRCCOLOR,
    rwBLENDSRCALPHA,  rwBLENDINVSRCALPHA,  rwBLENDDESTALPHA,   rwBLENDINVDESTALPHA,
    rwBLENDDESTCOLOR, rwBLENDINVDESTCOLOR, rwBLENDSRCALPHASAT,
};

// a matrix entry stored as a signed 16-bit fraction. libGTASA's rows put all of each `x / 32767.0f` (the load, the
// conversion and the divide) at one column: a macro (#2777). real name unknown: named from what it does
#define FX_DIV32767(x) ((x) / FX_MATRIX_SCALE)

FxPrimBP_c::FxPrimBP_c()
{
    m_texturePtr = NULL;
    m_texturePtr2 = NULL;
    m_texturePtr3 = NULL;
    m_texturePtr4 = NULL;
}

FxPrimBP_c::~FxPrimBP_c()
{
    if (m_texturePtr)
    {
        RwTextureDestroy(m_texturePtr);
        m_texturePtr = NULL;
    }

    if (m_texturePtr2)
    {
        RwTextureDestroy(m_texturePtr2);
        m_texturePtr2 = NULL;
    }

    if (m_texturePtr3)
    {
        RwTextureDestroy(m_texturePtr3);
        m_texturePtr3 = NULL;
    }

    // this build tests the third one twice, and never the fourth
    if (m_texturePtr3)
    {
        RwTextureDestroy(m_texturePtr3);
        m_texturePtr3 = NULL;
    }
}

void FxPrimBP_c::GetRWMatrix(RwMatrix *mat)
{
    if (m_matVals_i16 == NULL)
    {
        mat->right.x = 1.0f;
        mat->right.y = 0.0f;
        mat->right.z = 0.0f;
        mat->up.x = 0.0f;
        mat->up.y = 1.0f;
        mat->up.z = 0.0f;
        mat->at.x = 0.0f;
        mat->at.y = 0.0f;
        mat->at.z = 1.0f;
        mat->pos.x = 0.0f;
        mat->pos.y = 0.0f;
        mat->pos.z = 0.0f;
    }
    else
    {
        mat->right.x = FX_DIV32767(m_matVals_i16[0]);
        mat->right.y = FX_DIV32767(m_matVals_i16[1]);
        mat->right.z = FX_DIV32767(m_matVals_i16[2]);

        mat->up.x = FX_DIV32767(m_matVals_i16[3]);
        mat->up.y = FX_DIV32767(m_matVals_i16[4]);
        mat->up.z = FX_DIV32767(m_matVals_i16[5]);

        mat->at.x = FX_DIV32767(m_matVals_i16[6]);
        mat->at.y = FX_DIV32767(m_matVals_i16[7]);
        mat->at.z = FX_DIV32767(m_matVals_i16[8]);

        mat->pos.x = FX_DIV32767(m_matVals_i16[9]);
        mat->pos.y = FX_DIV32767(m_matVals_i16[10]);
        mat->pos.z = FX_DIV32767(m_matVals_i16[11]);
    }
}

FxPrim_c::FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
    m_enabled = true;
}

FxPrim_c::~FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
}

void FxPrim_c::Enable(bool8 on)
{
    m_enabled = on;
}
