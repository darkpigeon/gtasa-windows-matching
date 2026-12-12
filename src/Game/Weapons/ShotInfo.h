#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

class CEntity;

// gaShotInfo's shots at once (the area-effect weapons': flamethrower, spray can, extinguisher), and ms_afRandTable's
// spread values. Real names unknown: Android has the literals
#define MAX_SHOTS 100  // real name unknown
#define NUM_SHOT_RAND_VALUES 20  // real name unknown
// a shot's velocity's factor per time step (WEAPONINFO_SLOWSDOWN), and its radius's growth per time step
// (WEAPONINFO_EXPANDS)
#define SHOT_SLOW_DOWN_RATE 0.96f  // real name unknown
#define SHOT_EXPAND_RATE 0.075f  // real name unknown

class CShotInfo
{
private:
    eWeaponType m_eShotType;
    CVector m_vecShotPosition;
    CVector m_vecShotVelocity;
    float m_fShotRadius;
    CEntity *m_pEntShotOwner;
    // the clock's time the shot ends (#4427, wrapA): a float in PC, see AddShot
    UInt32 m_fTimeExpires;
    bool m_bShotActive;
    bool m_bSprayPaintDone;
    static float ms_afRandTable[NUM_SHOT_RAND_VALUES];
public:
    static void Initialise();
    static void Shutdown();
    static bool AddShot(CEntity *pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition,
                        CVector vecTargetPosition);
    static void Update();
    static Bool8 GetPositionOfPossibleFlame(UInt8 ShotIndex, CVector &vecFlamePosition);
};
