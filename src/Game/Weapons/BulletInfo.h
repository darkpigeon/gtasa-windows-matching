// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "WeaponInfo.h"

class CEntity;

// gaBulletInfo's bullets in flight at once and how long one flies (milliseconds); past WORLD_HALF_SIZE in x or y it's
// dropped. Real names unknown: Android has the literals
#define MAX_BULLETS 8  // real name unknown
#define BULLET_LIFETIME 1000  // real name unknown

class CBulletInfo
{
public:
    eWeaponType m_eBulletType;
    CEntity *m_pEntBulletOwner;
    // the clock's time the bullet ends (#4427, wrapA): a float in PC, see AddBullet
    UInt32 m_fTimeExpires;
    bool m_bBulletActive;
    CVector m_vecPosition;
    CVector m_vecVelocity;
    Int16 m_nBulletDamage;
    static void Initialise();
    static void Shutdown();
    static void Update();
    static bool AddBullet(CEntity *pEntBulletOwner, eWeaponType BulletType, CVector vecInitialPosition,
                          CVector vecInitialVelocity);
};
