// Camera.h ahead of handlingMgr.h (Automobile.h's): the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f and
// 50.0f (8722f8), and its initialisers have MIN_HORIZONTAL_ACCEL's first (854250)
// (and .bss has MIN_HORIZONTAL_ACCEL in its place among the header constants, c2b990-c2b9a8)
#include "../Core/Camera.h"
#include "door.h"
#include "Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "Vehicle.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../Maths/matrix.h"
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452), Android's literals too: the door's share of gravity (0.2f) and a popped
// door's random 0.75 to 1.5 of POP_OPEN_DOOR_ACCEL_LIMIT

float CDoor::DOOR_SPEED_MAX_CAPPED = 0.5f;
float CBouncingPanel::BOUNCE_SPRING_DAMP_MULT = 0.95f;
float CBouncingPanel::BOUNCE_SPRING_RETURN_MULT = 0.1f;
float CBouncingPanel::BOUNCE_VEL_CHANGE_LIMIT = 0.1f;
float CBouncingPanel::BOUNCE_HANGING_DAMP_MULT = 0.98f;
float CBouncingPanel::BOUNCE_HANGING_RETURN_MULT = 0.02f;

// Each is read by one function and they sit together in .rdata, with 0.97 and 0.98 there twice and a mov for some, so
// they aren't literals: the names are ours, from their addresses
static const float DOOR_SPEED_MIN_LIMIT = 0.001f;
static const float DOOR_SPEED_MIN_LIMIT_TRAIN = 0.002f;
static const float DOOR_DAMP_RATE = 0.97f;
static const float DOOR_DAMP_RATE_BOAT = 0.98f;
static const float DOOR_DAMP_RATE_FIRETRUCK = 0.92f;
static const float DOOR_DAMP_RATE_BONNET = 0.97f;
static const float DOOR_DAMP_RATE_CHASSIS = 0.98f;
static const float DOOR_DAMP_RATE_CHASSIS_CUTSCENE = 0.95f;
static const float DOOR_SPRING_RATE_CHASSIS = 0.06f;
static const float DOOR_APPLY_RATE_CHASSIS = 0.025f;
static const float DOOR_APPLY_RATE_CHASSIS_CUTSCENE = 0.0f;
static const float DOOR_SPEED_MAX_CAPPED_CHASSIS = 0.02f;
static const float DOOR_SPEED_MAX_CAPPED_FIRETRUCK = 0.05f;
static const float DOOR_SPRING_RATE_FIRETRUCK = 0.01f;
static const float DOOR_SLAM_SHUT_SPEED = 0.1f;
// CDoor::Process's per-time-step forms (#4850, #4956), m_fAngVel staying in radians per 25 fps frame: PC's values a
// frame at its 25 fps, a frame being 2.0 of time step. An amount is half its value a frame, a damping its square root.
// The share of m_fAngVel the angle moves by a time step (all of it in a 25 fps frame)
static const float DOOR_ANG_VEL_PER_TIME_STEP = 0.5f;
// the push under which a still door isn't moved: DOOR_SPEED_MIN_LIMIT (0.001) a frame at PC's 25 fps
static const float DOOR_SPEED_MIN_LIMIT_PER_TIME_STEP = 0.0005f;
// the dampings: DOOR_DAMP_RATE, _BOAT, _FIRETRUCK and _BONNET (0.97, 0.98, 0.92, 0.97) a frame at PC's 25 fps, per
// time step
static const float DOOR_DAMP_RATE_PER_TIME_STEP = 0.9848858f;
static const float DOOR_DAMP_RATE_BOAT_PER_TIME_STEP = 0.9899495f;
static const float DOOR_DAMP_RATE_FIRETRUCK_PER_TIME_STEP = 0.9591663f;
static const float DOOR_DAMP_RATE_BONNET_PER_TIME_STEP = 0.9848858f;
// CDoor::Process's and CBouncingPanel::ProcessPanel's push (#4956): the share of the centre of mass's term a time step
// (all of it once a frame at PC's 25 fps; see ProcessPanel)
static const float SWING_COM_TERM_PER_TIME_STEP = 0.5f;

bool CDoor::Process(CVehicle *pVehicle, CVector &vecOldMoveSpeed, CVector &vecOldTurnSpeed, CVector &vecOffset)
{
    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;

    // the centre of mass's term once a frame, as in CBouncingPanel::ProcessPanel (#4956): see there
    CVector vecVelocityAboutPos = CrossProduct(pVehicle->m_vecTurnSpeed, vecOffset) + pVehicle->m_vecMoveSpeed;
    CVector vecAcceleration = (vecVelocityAboutPos - vecOldVelocity) +
                              (vecVelocity - vecVelocityAboutPos) * (SWING_COM_TERM_PER_TIME_STEP * CTimer::GetTimeStep());
    if (m_nDirn & DOOR_FLAG_BONNET)
        vecAcceleration.z += CTimer::GetTimeStep() * (PHYSICAL_GRAVITY * 0.2f);
    else
        vecAcceleration.z += CTimer::GetTimeStep() * PHYSICAL_GRAVITY;

    CMatrix mat(pVehicle->GetMatrix());
    vecAcceleration = Multiply3x3(vecAcceleration, mat);

    CVector vecDirn(0.0f, 0.0f, 0.0f);
    uint8 nDirn = m_nDirn & DOOR_DIRN_MASK;
    switch (nDirn)
    {
    case DOOR_DIRN_POS_X:
        vecDirn.x = 1.0f;
        break;
    case DOOR_DIRN_NEG_X:
        vecDirn.x = -1.0f;
        break;
    case DOOR_DIRN_POS_Y:
        vecDirn.y = 1.0f;
        break;
    case DOOR_DIRN_NEG_Y:
        vecDirn.y = -1.0f;
        break;
    case DOOR_DIRN_POS_Z:
        vecDirn.z = 1.0f;
        break;
    case DOOR_DIRN_NEG_Z:
        vecDirn.z = -1.0f;
        break;
    }

    float fSin = CMaths::Sin(m_fAngle);
    float fCos = CMaths::Cos(m_fAngle);
    float fAngVel;

    switch (m_nAxis)
    {
    case DOOR_AXIS_Z:
        vecDirn = CVector(fCos * vecDirn.x - fSin * vecDirn.y, fSin * vecDirn.x + fCos * vecDirn.y, vecDirn.z);
        fAngVel = CrossProduct(vecAcceleration, vecDirn).z;
        break;
    case DOOR_AXIS_X:
        vecDirn = CVector(vecDirn.x, fCos * vecDirn.y - fSin * vecDirn.z, fSin * vecDirn.y + fCos * vecDirn.z);
        fAngVel = CrossProduct(vecAcceleration, vecDirn).x;
        break;
    }

    // A fix of PC's own frame-rate dependence (#4850, GTA_FIXES: docs/decompiling.md): PC keeps m_fAngVel in radians
    // per frame, damps it by a fixed factor each frame, adds it to the angle once a frame and latches the door when it
    // shuts faster than DOOR_SLAM_SHUT_SPEED radians a frame, while the push it gets (the change in the car's velocity
    // over the frame) goes with the time step. So the faster the frame rate, the harder the damping and the faster in
    // radians a second a door has to shut to latch: at 100 fps a door that a turn swings shut and latches at 25 fps
    // bounces off its frame and stays open. Here m_fAngVel is in radians per 25 fps frame (PC's default rate, a frame
    // of 2.0 of time step) at every rate, and what PC does to it once a frame is done per time step: the dampings are
    // their per-time-step factors raised to the time step, the angle moves by half of m_fAngVel a time step, a push is
    // compared with half the minimum a time step, and the limits stay as they were: at 25 fps nothing changes. Its
    // units stay per frame, not per time step, so the caps, the slam speed and the pops that set it (CAutomobile's
    // 0.2 and -2.0) keep PC's values

    if (m_nDirn & DOOR_FLAG_SPRING)
    {
        // Android's test and arms, with each product bracketed (#586): the brackets renumber C2's temporary for
        // &m_fAngVel (tv596 -> tv597 in the commute log), so the angle's sum below loads m_fAngVel first, as the
        // original does; the second arm's alone renumbers it too but moves the arms' own code
        if (TheCamera.m_WideScreenOn ||
            (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile *)pVehicle)->nNoOfContactWheels == 0))
            m_fAngVel = (fAngVel * DOOR_APPLY_RATE_CHASSIS_CUTSCENE) + m_fAngVel;
        else
            m_fAngVel = (fAngVel * DOOR_APPLY_RATE_CHASSIS) + m_fAngVel;
    }
    else
    {
        if (CMaths::Abs(fAngVel) > DOOR_SPEED_MIN_LIMIT_PER_TIME_STEP * CTimer::GetTimeStep() ||
            CMaths::Abs(m_fAngVel) > DOOR_SPEED_MIN_LIMIT)
            m_fAngVel += fAngVel;
    }

    if (m_nDirn & DOOR_FLAG_SPRING)
    {
        float fRate = DOOR_DAMP_RATE_CHASSIS;
        if (TheCamera.m_WideScreenOn ||
            (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile *)pVehicle)->nNoOfContactWheels == 0))
            fRate = DOOR_DAMP_RATE_CHASSIS_CUTSCENE;
        m_fAngVel *= CMaths::Pow(fRate, CTimer::GetTimeStep());
        m_fAngVel -= m_fAngle * DOOR_SPRING_RATE_CHASSIS * CTimer::GetTimeStep();
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_BOAT_PER_TIME_STEP, CTimer::GetTimeStep());
    else if (pVehicle->GetModelIndex() == MODEL_FIRELA)
    {
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_FIRETRUCK_PER_TIME_STEP, CTimer::GetTimeStep());
        m_fAngVel -= m_fAngle * DOOR_SPRING_RATE_FIRETRUCK * CTimer::GetTimeStep();
    }
    else if (m_nDirn & DOOR_FLAG_BONNET)
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_BONNET_PER_TIME_STEP, CTimer::GetTimeStep());
    else
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_PER_TIME_STEP, CTimer::GetTimeStep());

    float fCapSpeed = DOOR_SPEED_MAX_CAPPED;
    if (m_nDirn & DOOR_FLAG_SPRING)
        fCapSpeed = DOOR_SPEED_MAX_CAPPED_CHASSIS;
    else if (m_nDirn & DOOR_FLAG_SLOW)
        fCapSpeed = DOOR_SPEED_MAX_CAPPED_FIRETRUCK;

    if (m_fAngVel > fCapSpeed)
        m_fAngVel = fCapSpeed;
    else if (m_fAngVel < -fCapSpeed)
        m_fAngVel = -fCapSpeed;

    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2396).
    // fAngle isn't in the DWARF. Android has m_fAngle += m_fAngVel and compares m_fAngle below;
    // the original keeps the new angle on the x87 stack for the comparisons, as cl does only for a named float local
    float fAngle = m_fAngle + m_fAngVel * DOOR_ANG_VEL_PER_TIME_STEP * CTimer::GetTimeStep();
    m_fAngle = fAngle;

    if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
        m_nDoorState = DOOR_STATE_SWINGING;

    bool bPosOpenRotation = !(m_fOpenAngle < m_fClosedAngle);

    if ((bPosOpenRotation && fAngle > m_fOpenAngle) || (!bPosOpenRotation && fAngle < m_fOpenAngle))
    {
        m_fAngle = m_fOpenAngle;
        m_fAngVel *= DOOR_HIT_OPEN_BOUNCE;
        if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
            m_nDoorState = DOOR_STATE_HIT_OPEN;
    }
    else if ((bPosOpenRotation && fAngle < m_fClosedAngle) || (!bPosOpenRotation && fAngle > m_fClosedAngle))
    {
        m_fAngle = m_fClosedAngle;
        if ((m_nDirn & DOOR_FLAG_LATCHES) && !(m_nDirn & DOOR_FLAG_KEEP_STATE) && CMaths::Abs(m_fAngVel) > DOOR_SLAM_SHUT_SPEED)
        {
            m_fAngVel = 0.0f;
            m_nDoorState = DOOR_STATE_SLAMMED_SHUT;
            return true;
        }
        else
        {
            if (m_nDirn & DOOR_FLAG_BONNET)
                m_fAngVel *= DOOR_BONNET_HIT_CLOSED_BOUNCE;
            else
                m_fAngVel *= DOOR_HIT_CLOSED_BOUNCE;
            if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
                m_nDoorState = DOOR_STATE_HIT_CLOSED;
        }
    }

    return false;
}

bool CDoor::ProcessImpact(CVehicle *pVehicle, CVector &vecOldMoveSpeed, CVector &vecOldTurnSpeed, CVector &vecOffset)
{
    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;

    CVector vecAcceleration = vecVelocity - vecOldVelocity;

    CMatrix mat(pVehicle->GetMatrix());

    CVector vecDirection;
    uint8 nDirn = m_nDirn & DOOR_DIRN_MASK;
    switch (nDirn)
    {
    case DOOR_DIRN_POS_X:
        vecDirection = pVehicle->GetMatrix().GetRight();
        break;
    case DOOR_DIRN_NEG_X:
        vecDirection = -pVehicle->GetMatrix().GetRight();
        break;
    case DOOR_DIRN_POS_Y:
        vecDirection = pVehicle->GetMatrix().GetForward();
        break;
    case DOOR_DIRN_NEG_Y:
        vecDirection = -pVehicle->GetMatrix().GetForward();
        break;
    case DOOR_DIRN_POS_Z:
        vecDirection = pVehicle->GetMatrix().GetUp();
        break;
    case DOOR_DIRN_NEG_Z:
        vecDirection = -pVehicle->GetMatrix().GetUp();
        break;
    }

    float fAngVel;
    switch (m_nAxis)
    {
    case DOOR_AXIS_Z:
        fAngVel = CrossProduct(vecAcceleration, vecDirection).z;
        break;
    case DOOR_AXIS_X:
        fAngVel = CrossProduct(vecAcceleration, vecDirection).x;
        break;
    }

    // libGTASA's DWARF lists it before `this`: a function-local static (L254)
    static float POP_OPEN_DOOR_ACCEL_LIMIT = 0.1f;
    float fLimit = CGeneral::GetRandomNumberInRange(0.75f, 1.5f) * POP_OPEN_DOOR_ACCEL_LIMIT;

    bool bPosOpenRotation = !(m_fOpenAngle < m_fClosedAngle);

    if (bPosOpenRotation && fAngVel > fLimit)
        return true;
    else if (!bPosOpenRotation && fAngVel < -fLimit)
        return true;

    return false;
}

void CDoor::Open(float fAngRatio)
{
    m_fPrevAngle = m_fAngle;

    if (fAngRatio < 1.0f)
    {
        m_fAngle = m_fOpenAngle * fAngRatio;
        if (m_fAngle == 0.0f)
            m_fAngVel = 0.0f;
    }
    else
    {
        m_fAngle = m_fOpenAngle;
        if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
            m_nDoorState = DOOR_STATE_HIT_OPEN;
    }
}

float CDoor::GetAngleOpenRatio() const
{
    if (RetAngleWhenOpen() != 0.0f)
        return RetDoorAngle() / RetAngleWhenOpen();

    return 0.0f;
}

bool CDoor::IsClosed() const
{
    if (RetDoorAngle() == RetAngleWhenClosed())
        return true;

    return false;
}

bool CDoor::IsFullyOpen() const
{
    if (CMaths::Abs(RetDoorAngle()) >= CMaths::Abs(RetAngleWhenOpen()) - 0.5)
        return true;

    return false;
}

bool CTrainDoor::IsClosed() const
{
    if (RetDoorTrans() == RetTranslationWhenClosed())
        return true;

    return false;
}

bool CTrainDoor::IsFullyOpen() const
{
    if (CMaths::Abs(RetDoorTrans()) >= CMaths::Abs(RetTranslationWhenOpen()) - 0.5)
        return true;

    return false;
}

bool CTrainDoor::IsInUse()
{
    if (CMaths::Abs(m_fPrevTrans - m_fTrans) > DOOR_SPEED_MIN_LIMIT_TRAIN)
    {
        m_fPrevTrans = m_fTrans;
        return true;
    }
    m_fPrevTrans = m_fTrans;
    return false;
}

float CTrainDoor::RetTranslationWhenClosed() const
{
    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        return fMaxTrans;

    return fMinTrans;
}

float CTrainDoor::RetTranslationWhenOpen() const
{
    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        return fMinTrans;

    return fMaxTrans;
}

void CTrainDoor::Open(float fRatio)
{
    float fTransWhenFullyOpen;

    m_fPrevTrans = m_fTrans;

    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        fTransWhenFullyOpen = fMinTrans;
    else
        fTransWhenFullyOpen = fMaxTrans;

    if (fRatio < 1.0f)
        m_fTrans = fTransWhenFullyOpen * fRatio;
    else
    {
        m_nDoorState = DOOR_STATE_HIT_OPEN;
        m_fTrans = fTransWhenFullyOpen;
    }
}

void CBouncingPanel::ResetPanel()
{
    m_nComponentIndex = -1;
}

void CBouncingPanel::SetPanel(int16 nIndex, int16 nAxis, float fMult)
{
    m_nComponentIndex = nIndex;
    m_nBounceAxis = nAxis;
    m_fBounceApplyMult = fMult;

    m_vecBounceAngle = CVector(0.0f, 0.0f, 0.0f);
    m_vecBounceTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
}

void CBouncingPanel::ProcessPanel(CVehicle *pVehicle, RwFrame *pNode, CVector vecOldMoveSpeed, CVector vecOldTurnSpeed,
                                  float fReturnMult, float fDampMult)
{
    CMatrix matrix(RwFrameGetMatrix(pNode), false);
    CVector vecOffset = Multiply3x3(pVehicle->GetMatrix(), matrix.GetTranslate());

    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;
    // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). The push is the change in the
    // panel's velocity since the last frame, but the two velocities aren't worked out alike: GetSpeed turns about the
    // centre of mass (and adds the frictions), the old one about the car's position. So each frame's push carries the
    // turn speed crossed with the centre of mass, a velocity, not a change in one, and it's added once a frame: the
    // more frames, the more of it. A car swaying on its hydraulics had its loose bumper swing to 4 degrees at 25 fps,
    // 9 at 120, 23 at 300 and all the way round uncapped. Here that term is added per time step, half of it a time step
    // (all of it in a 25 fps frame): at 25 fps nothing changes. The cap, BOUNCE_VEL_CHANGE_LIMIT a frame, stays a
    // frame's: a landing's push comes partly in one frame (a cap a time step cut it by 38% uncapped) and partly spread
    // over several (PC's cap lets 55% more of it through uncapped, 9% at 120 fps)
    CVector vecVelocityAboutPos = CrossProduct(pVehicle->m_vecTurnSpeed, vecOffset) + pVehicle->m_vecMoveSpeed;
    CVector vecAccel = (vecVelocityAboutPos - vecOldVelocity) +
                       (vecVelocity - vecVelocityAboutPos) * (SWING_COM_TERM_PER_TIME_STEP * CTimer::GetTimeStep());
    vecAccel = Multiply3x3(vecAccel, pVehicle->GetMatrix());

    float fLimit;

    if (m_nBounceAxis == 0)
    {
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.z));
        m_vecBounceTurnSpeed.y += fLimit;
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.z += fLimit;
    }
    else if (m_nBounceAxis == 1)
    {
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.z));
        m_vecBounceTurnSpeed.x += fLimit;
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.z += fLimit;
    }
    else if (m_nBounceAxis == 2)
    {
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.x += fLimit;
        fLimit = m_fBounceApplyMult *
                 MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.x));
        m_vecBounceTurnSpeed.y += fLimit;
    }

    if (fReturnMult > -1.0f && fDampMult > -1.0f)
    {
        m_vecBounceTurnSpeed -= m_vecBounceAngle * fReturnMult * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(fDampMult, CTimer::GetTimeStep());
    }
    else if (m_nBounceAxis == 2)
    {
        m_vecBounceTurnSpeed -= BOUNCE_HANGING_RETURN_MULT * m_vecBounceAngle * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(BOUNCE_HANGING_DAMP_MULT, CTimer::GetTimeStep());
    }
    else
    {
        m_vecBounceTurnSpeed -= BOUNCE_SPRING_RETURN_MULT * m_vecBounceAngle * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(BOUNCE_SPRING_DAMP_MULT, CTimer::GetTimeStep());
    }

    m_vecBounceAngle += m_vecBounceTurnSpeed * CTimer::GetTimeStep();

    if (m_nBounceAxis == 0)
    {
        matrix.yx = m_vecBounceAngle.z;
        matrix.zx = m_vecBounceAngle.y;
    }
    else if (m_nBounceAxis == 1)
    {
        matrix.xy = m_vecBounceAngle.z;
        matrix.zy = m_vecBounceAngle.x;
    }
    else if (m_nBounceAxis == 2)
    {
        matrix.yz = m_vecBounceAngle.x;
        matrix.xz = m_vecBounceAngle.y;
    }

    matrix.UpdateRW();
}
