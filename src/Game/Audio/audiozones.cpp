#include "audiozones.h"
#include <string.h>

#include "../Core/Timer.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup (84d5f0)
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452) are Android's literals too: Update looks again every 16 frames (on frame
// 6 of them) or once the camera has moved 20 metres. Named since: the zones' arrays and the active zones' limits
// (audiozones.h, numH's #5280)

CAudioSphere CAudioZones::m_aSpheres[NUM_AUDIO_SPHERES];
CAudioBox CAudioZones::m_aBoxes[NUM_AUDIO_BOXES];
Int32 CAudioZones::m_NumSpheres;
Int32 CAudioZones::m_NumBoxes;
Int32 CAudioZones::m_NumActiveSpheres;
Int32 CAudioZones::m_NumActiveBoxes;
Int32 CAudioZones::m_aActiveSpheres[NUM_ACTIVE_AUDIO_ZONES];
Int32 CAudioZones::m_aActiveBoxes[NUM_ACTIVE_AUDIO_ZONES];
bool CAudioZones::m_bRenderAudioZones;

CVector LastUpdateCoors;

void CAudioZones::Init()
{
    m_NumSpheres = 0;
    m_NumBoxes = 0;
    m_NumActiveSpheres = 0;
    m_NumActiveBoxes = 0;
}

void CAudioZones::Update(bool bForceUpdate, CVector TestCoors)
{
    if (!bForceUpdate && (CTimer::m_FrameCounter & 15) != 6 && (TestCoors - LastUpdateCoors).Magnitude() < 20.0f)
        return;

    LastUpdateCoors = TestCoors;

    m_NumActiveSpheres = 0;
    m_NumActiveBoxes = 0;

    for (Int32 s = 0; s < m_NumSpheres; s++)
    {
        if (m_aSpheres[s].m_bActive)
        {
            if ((TestCoors - m_aSpheres[s].m_Coors).Magnitude() < m_aSpheres[s].m_Range &&
                m_NumActiveSpheres < NUM_ACTIVE_AUDIO_ZONES)
            {
                m_aActiveSpheres[m_NumActiveSpheres++] = s;
            }
        }
    }

    for (Int32 b = 0; b < m_NumBoxes; b++)
    {
        if (m_aBoxes[b].m_bActive)
        {
            if (m_aBoxes[b].GetMinX() < TestCoors.x && m_aBoxes[b].GetMaxX() > TestCoors.x)
            {
                if (m_aBoxes[b].GetMinY() < TestCoors.y && m_aBoxes[b].GetMaxY() > TestCoors.y)
                {
                    if (m_aBoxes[b].GetMinZ() < TestCoors.z && m_aBoxes[b].GetMaxZ() > TestCoors.z &&
                        m_NumActiveBoxes < NUM_ACTIVE_AUDIO_ZONES)
                    {
                        m_aActiveBoxes[m_NumActiveBoxes++] = b;
                    }
                }
            }
        }
    }
}

void CAudioZones::RegisterAudioSphere(char *pName, Int32 Sound, bool bActive, float CoorsX, float CoorsY, float CoorsZ,
                                      float Range)
{
    strcpy(m_aSpheres[m_NumSpheres].m_Name, pName);
    m_aSpheres[m_NumSpheres].m_Sound = Sound;
    m_aSpheres[m_NumSpheres].m_bActive = bActive;
    m_aSpheres[m_NumSpheres].m_Coors.x = CoorsX;
    m_aSpheres[m_NumSpheres].m_Coors.y = CoorsY;
    m_aSpheres[m_NumSpheres].m_Coors.z = CoorsZ;
    m_aSpheres[m_NumSpheres].m_Range = Range;
    m_NumSpheres++;
}

void CAudioZones::RegisterAudioBox(char *pName, Int32 Sound, bool bActive, float MinCoorsX, float MinCoorsY,
                                   float MinCoorsZ, float MaxCoorsX, float MaxCoorsY, float MaxCoorsZ)
{
    strcpy(m_aBoxes[m_NumBoxes].m_Name, pName);
    m_aBoxes[m_NumBoxes].m_Sound = Sound;
    m_aBoxes[m_NumBoxes].m_bActive = bActive;
    m_aBoxes[m_NumBoxes].SetMinCoors(CVector(MinCoorsX, MinCoorsY, MinCoorsZ));
    m_aBoxes[m_NumBoxes].SetMaxCoors(CVector(MaxCoorsX, MaxCoorsY, MaxCoorsZ));
    m_NumBoxes++;
}

void CAudioZones::SwitchAudioZone(char *pName, bool bNewActive)
{
    bool bChangeMade = false;

    for (Int32 s = 0; s < m_NumSpheres; s++)
    {
        if (!_stricmp(pName, m_aSpheres[s].m_Name))
        {
            m_aSpheres[s].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }

    for (Int32 b = 0; b < m_NumBoxes; b++)
    {
        if (!_stricmp(pName, m_aBoxes[b].m_Name))
        {
            m_aBoxes[b].m_bActive = bNewActive;
            bChangeMade = true;
        }
    }
}
