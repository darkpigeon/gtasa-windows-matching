#include "Projectile.h"
// the original's file works out Camera.h's constants at startup (84fde0, #383)
#include "../Core/Camera.h"

// The numbers left bare in this file (#4452): a projectile's physics constants, as Android has them

CProjectile::CProjectile(int32 nModelIndex)
{
    m_fMass = 1.0f;
    m_fTurnMass = 1.0f;
    m_fAirResistance = 0.99999f;
    m_fElasticity = 0.75f;
    // 0.0008f is one bit off: the original's constant is a quotient
    m_fBuoyancyConstant = 0.8f / 1000.0f;

    m_nFlags.bTunnelTransition = true;

    SetIsStatic(false);
    SetIgnoresExplosions(true);

    SetModelIndex(nModelIndex);

    ObjectCreatedBy = GAME_OBJECT;
}

CProjectile::~CProjectile()
{
}
