#include "fxUtils.h"
#include "../Core/FileMgr.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84b730-84b7d0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

s_native OpenFile(const char *pFilename, const char *pReadString)
{
    return CFileMgr::OpenFile(pFilename, pReadString);
}

bool8 ReadLine(s_native id, char *pLine, int32 maxLen)
{
    return CFileMgr::ReadLine(id, pLine, maxLen);
}

int32 CloseFile(s_native id)
{
    return CFileMgr::CloseFile(id);
}

FxPrtMult_c::FxPrtMult_c()
{
    m_red = 1.0f;
    m_green = 1.0f;
    m_blue = 1.0f;
    m_alpha = 1.0f;
    m_size = 1.0f;
    m_rot = 1.0f;
    m_life = 1.0f;
}

FxPrtMult_c::FxPrtMult_c(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}

void FxPrtMult_c::SetUp(float red, float green, float blue, float alpha, float size, float rot, float life)
{
    m_red = red;
    m_green = green;
    m_blue = blue;
    m_alpha = alpha;
    m_size = size;
    m_rot = rot;
    m_life = life;
}
