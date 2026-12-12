#include "roadblocks.h"
#include "pathfind.h"
#include "../Collision/ColPoint.h"
#include "../Core/FileMgr.h"
#include "../Core/Fire.h"
#include "../Core/ModelIndices.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Core/World.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/DamageMgr.h"
#include "carctrl.h"
#include "../Event/Events.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/copped.h"
#include "../Peds/Gangs.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/pedplacement.h"
#include "../Peds/population.h"
#include "../Peds/PopCycle.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/ModelIds.h"

// The numbers left bare in this file (#4452) are Android's literals too: random turns of a byte centred on 0
// (`(GetRandomNumber() & 255) - 128.0f` times a scale), the barrier's random nudges in 16 steps of 0.05f and its
// own turn scale 0.003f, a weapon roll out of GetRandomNumberInRange(0, 100), the stand-still task's blend delta and
// the cops' places round a car or van (a data table)

// Android's definitions in Android's order. The original's .bss is InOrOut (a43438), then NumRoadBlocks and
// bGenerateDynamicRoadBlocks in definition order, then the header constants and the constructed arrays. Their zero
// initialisers stand for that: under /Yu, a zero-initialised global comes after the plain ones, in definition
// order (docs/symptoms/2026-11-20-1342-*). Android's have none (K, #3296).
int32 CRoadBlocks::NumRoadBlocks = 0;
CNodeAddress CRoadBlocks::RoadBlockNodes[MAXNUMROADBLOCKS];
bool8 CRoadBlocks::InOrOut[MAXNUMROADBLOCKS];
CScriptRoadBlock CRoadBlocks::aScriptRoadBlocks[MAXNUMSCRIPTROADBLOCKS];
bool CRoadBlocks::bGenerateDynamicRoadBlocks = false;

// Equivalent: The same instructions, but for the unrolled loop's first test: the original has the long form of je (0f 84) for a target
// that's in reach of the short one, 4 bytes more. A for with a break and an early return for C == 16 give the same je
void CRoadBlocks::RegisterScriptRoadBlock(CVector ArgCoors1, CVector ArgCoors2, bool bGangRoadBlock)
{
    Int32 C = 0;

    while (C < MAXNUMSCRIPTROADBLOCKS && aScriptRoadBlocks[C].bActive)
    {
        C++;
    }

    if (C < MAXNUMSCRIPTROADBLOCKS)
    {
        aScriptRoadBlocks[C].bActive = true;
        aScriptRoadBlocks[C].bSafeToCreate = true;
        aScriptRoadBlocks[C].Coors1 = ArgCoors1;
        aScriptRoadBlocks[C].Coors2 = ArgCoors2;
        aScriptRoadBlocks[C].bGangRoadBlock = bGangRoadBlock;
    }
}

// Equivalent: the original's loop padding is a 3-byte lea esp, [esp] where cl has 7 bytes, and junk follows its ret
void CRoadBlocks::Init()
{
    Int32 R;

    bGenerateDynamicRoadBlocks = false;

    for (R = 0; R < MAXNUMROADBLOCKS; R++)
    {
        InOrOut[R] = true;
    }

    s_native FileID = CFileMgr::OpenFile("data\\paths\\roadblox.dat", "rb");

    CFileMgr::Read(FileID, (char *)&NumRoadBlocks, sizeof(NumRoadBlocks));
    CFileMgr::Read(FileID, (char *)RoadBlockNodes, MAXNUMROADBLOCKS * sizeof(CNodeAddress));

    CFileMgr::CloseFile(FileID);

    ClearScriptRoadBlocks();
}

void CRoadBlocks::ClearScriptRoadBlocks()
{
    Int32 C;
    for (C = 0; C < MAXNUMSCRIPTROADBLOCKS; C++)
    {
        aScriptRoadBlocks[C].bActive = false;
    }
}

bool CRoadBlocks::GetRoadBlockNodeInfo(CNodeAddress Node, float &Width, CVector &VecAlongRoadBlock)
{
    CVector VecAlongRoad;
    CPathNode *pNode = ThePaths.FindNodePointer(Node);

    CLinkAddress Link1 = ThePaths.pAdjacentLinks[Node.GetRegion()][pNode->IndexAdjacentNodes];
    CLinkAddress Link2 = ThePaths.pAdjacentLinks[Node.GetRegion()][pNode->IndexAdjacentNodes + 1];

    if (!ThePaths.IsRegionLoaded(Link1) || !ThePaths.IsRegionLoaded(Link2))
    {
        return false;
    }
    else
    {
        CCarPathLink *pLink1 = ThePaths.FindLinkPointer(Link1);
        CCarPathLink *pLink2 = ThePaths.FindLinkPointer(Link2);

        Width = MAX(pLink1->LanesTo + pLink1->LanesFro, pLink2->LanesTo + pLink2->LanesFro) * ROADBLOCK_LANE_WIDTH +
                ROADBLOCK_WIDTH_MARGIN;

        VecAlongRoad.x = pLink2->GetCoorsX() - pLink1->GetCoorsX();
        VecAlongRoad.y = pLink2->GetCoorsY() - pLink1->GetCoorsY();
        VecAlongRoadBlock.x = VecAlongRoad.y;
        VecAlongRoadBlock.y = -VecAlongRoad.x;
        VecAlongRoadBlock.z = 0.0f;
        VecAlongRoadBlock.Normalise();

        return true;
    }
}

bool CRoadBlocks::ClearSpaceForRoadBlockObject(CVector BoxMinTrans, CVector BoxMaxTrans)
{
    Int16 NumObjectsInRange, Obj;
    CEntity *ObjectsInTheWay[ROADBLOCK_MAX_OBJECTS_IN_THE_WAY];
    CEntity *pObject;
    bool bCanDelete;

    CWorld::FindObjectsIntersectingCube(BoxMinTrans, BoxMaxTrans, &NumObjectsInRange, ROADBLOCK_MAX_OBJECTS_IN_THE_WAY,
                                        ObjectsInTheWay, false, true, true, true, false);

    if (NumObjectsInRange > ROADBLOCK_MAX_OBJECTS_IN_THE_WAY)
    {
        return false;
    }

    if (NumObjectsInRange > 0)
    {
        for (Obj = 0; Obj < NumObjectsInRange; Obj++)
        {
            pObject = ObjectsInTheWay[Obj];
            bCanDelete = false;

            if (pObject->GetIsTypeVehicle() && ((CVehicle *)pObject)->CanBeDeleted())
            {
                if (((CVehicle *)pObject)->m_nVehicleFlags.bCreateRoadBlockPeds)
                {
                    continue;
                }

                bCanDelete = true;
            }
            else if (pObject->GetIsTypePed() && ((CPed *)pObject)->CanBeDeleted())
            {
                bCanDelete = true;
            }
            else if (pObject->GetIsTypeObject() && ((CObject *)pObject)->ObjectCreatedBy != RANDOM_OBJECT &&
                     ((CObject *)pObject)->CanBeDeleted())
            {
                bCanDelete = true;
            }

            if (!bCanDelete)
            {
                return false;
            }

            CWorld::Remove(pObject);
            delete pObject;
        }
    }

    return true;
}

bool CRoadBlocks::GenerateRoadBlockPedsForCar(CVehicle *pVehicle, int nOrientationToCar, ePedType pedType)
{
    CPed *pNewPed;
    float PosMultiplier;
    int i;
    int32 modelId = 0;
    eCopType copType;
    CMatrix matNew;
    bool bCarIsVan = false;

    CVector vecPositionsCar[ROADBLOCK_NUM_PED_POSITIONS] = {
        CVector(-1.5f, 1.9f, 0.0f), CVector(-1.5f, -2.6f, 0.0f), CVector(1.5f, 1.9f, 0.0f),
        CVector(1.5f, -2.6f, 0.0f), CVector(-1.5f, 0.0f, 0.0f),  CVector(1.5f, 0.0f, 0.0f)};

    CVector vecPositionsVan[ROADBLOCK_NUM_PED_POSITIONS] = {
        CVector(0.0f, 3.2f, 0.0f),   CVector(1.5f, -1.8f, 0.0f), CVector(0.0f, 3.2f, 0.0f),
        CVector(-1.5f, -1.8f, 0.0f), CVector(-1.5f, 0.0f, 0.0f), CVector(1.5f, 0.0f, 0.0f)};

    CEntity *pPlayer;
    CVector vecPositionForPed;

    if (FindPlayerVehicle())
    {
        pPlayer = FindPlayerVehicle();
    }

    if (pedType == PEDTYPE_COP)
    {
        switch (pVehicle->GetModelIndex())
        {
        case MODEL_ENFORCER:
            copType = COPTYPE_SWAT;
            modelId = MODEL_SWAT;
            bCarIsVan = true;
            break;

        case MODEL_FBIRANCH:
            copType = COPTYPE_FBI;
            modelId = MODEL_FBI;
            bCarIsVan = true;
            break;

        case MODEL_BARRACKS:
            copType = COPTYPE_ARMY;
            modelId = MODEL_ARMY;
            bCarIsVan = true;
            break;

        case MODEL_COPCARRU:
            copType = COPTYPE_NORMAL;
            bCarIsVan = true;
            break;

        default:
            copType = COPTYPE_NORMAL;
            bCarIsVan = false;
            break;
        }
    }
    else if (pedType >= PEDTYPE_GANG1 && pedType <= PEDTYPE_GANG10)
    {
        for (i = 0; i < NUM_GANGS; i++)
        {
            if (CPopCycle::m_pCurrZoneInfo->aGangStrengths[i] > 0)
            {
                modelId = CGangs::ChooseGangPedModel(i);

                if (modelId != -1)
                {
                    break;
                }
            }
        }

        // Fix from SilentPatch (MIT, by Silent): gang roadblocks in a zone with no gang ("End of the Line") spawned
        // clones of CJ. modelId starts at 0, CJ's model, and stays 0 when no gang has a strength in the zone, so the
        // roadblock's peds were made with it. With no gang's model there are no peds
        if (modelId <= 0)
        {
            return false;
        }
    }

    PosMultiplier = pVehicle->GetColModel().GetBoundRadius() /
                    CModelInfo::GetColModel(CStreaming::GetDefaultCopCarModel(false)).GetBoundRadius();

    for (i = 0; i < pVehicle->NumPedsForRoadBlock; i++)
    {
        if (bCarIsVan)
        {
            vecPositionForPed = pVehicle->GetMatrix() *
                                (vecPositionsVan[nOrientationToCar * ROADBLOCK_MAX_PEDS_PER_CAR + i] * PosMultiplier);
        }
        else
        {
            vecPositionForPed = pVehicle->GetMatrix() *
                                (vecPositionsCar[nOrientationToCar * ROADBLOCK_MAX_PEDS_PER_CAR + i] * PosMultiplier);
        }

        if (pedType == PEDTYPE_COP)
        {
            if (copType == COPTYPE_NORMAL || CStreaming::HasModelLoaded(modelId))
            {
                pNewPed = new CCopPed(copType);

                if (copType == COPTYPE_NORMAL)
                {
                    pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
                }
            }
            else
            {
                pNewPed = new CCopPed(COPTYPE_NORMAL);
                pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
            }
        }
        else
        {
            pNewPed = new CCivilianPed(pedType, modelId);
            pNewPed->SetCurrentWeapon(WEAPONTYPE_PISTOL);
        }

        CPedPlacement::FindZCoorForPed(&vecPositionForPed);

        pNewPed->SetPosition(vecPositionForPed);
        pNewPed->SetOrientation(0.0f, 0.0f, -PI / 2.0f);

        if (pedType == PEDTYPE_COP)
        {
            ((CCopPed *)pNewPed)->m_bRoadBlockCop = true;
            pNewPed->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexWanderCop(PEDMOVE_STILL, CGeneral::GetRandomNumberInRange(0, WANDER_NUM_DIRS)), false);
        }

        pNewPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);

        pNewPed->m_nPedFlags.bStayInSamePlace = true;
        pNewPed->m_nPedFlags.bNotAllowedToDuck = true;
        pNewPed->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + ROADBLOCK_PED_KEEP_TIME;

        if (!bCarIsVan || nOrientationToCar != ROADBLOCK_PEDS_FACING)
        {
            pNewPed->m_nPedFlags.bCrouchWhenShooting = true;
        }
        else
        {
            pNewPed->m_nPedFlags.bCrouchWhenShooting = false;
        }

        pNewPed->m_pMyVehicle = pVehicle;
        REGREF(pVehicle, (CEntity **)&pNewPed->m_pMyVehicle);
        pNewPed->m_nPedFlags.bCullExtraFarAway = true;
        CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewPed->GetRwObject(), 0);

        if (pedType != PEDTYPE_COP)
        {
            Int32 RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            eWeaponType weaponType = WEAPONTYPE_UNARMED;

            if (CGangs::Gang[pedType - PEDTYPE_GANG1].ThirdWeapon)
            {
                if (RandomInt < ROADBLOCK_GANG_WEAPON1_PERCENT)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
                }
                else if (RandomInt < ROADBLOCK_GANG_WEAPON2_PERCENT)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon;
                }
                else
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].ThirdWeapon;
                }
            }
            else if (CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon)
            {
                if (RandomInt >= ROADBLOCK_GANG_SECOND_WEAPON_PERCENT)
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].SecondWeapon;
                }
                else
                {
                    weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
                }
            }
            else
            {
                weaponType = CGangs::Gang[pedType - PEDTYPE_GANG1].FirstWeapon;
            }

            if (weaponType)
            {
                pNewPed->GiveDelayedWeapon(weaponType, ROADBLOCK_GANG_AMMO);
                pNewPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
            }
        }

        CWorld::Add(pNewPed);

        {
            CTaskComplexKillPedOnFoot *pTaskKill = new CTaskComplexKillPedOnFoot(FindPlayerPed(), -1, 0, 0, 0, 1);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTaskKill, false);
            pNewPed->GetPedIntelligence()->AddEvent(event, false);
        }
    }

    return true;
}

// OurMat's translation is read and written through its members where libGTASA's columns show the original did (r4d,
// 2026-11-25, Android's text with each form spliced in and compiled with r15c): `OurMat.tx +=`/`OurMat.ty +=` fit 947
// and 948 exactly (14, 17, 46, 52), `OurMat.tz -= BoundBoxMin.z` 954 (15, 30), `OurMat.tz +=` 801's `+=` (15), and the
// ground test's `OurMat.tz =` 950's `=` (14); `GetTranslate().` puts each 14 columns later. The objects are placed with
// CPlaceable's three-float SetPosition, the inline libGTASA has at 782 and 968, whose two rows are 22 columns apart, as
// `OurMat.tx, OurMat.ty, OurMat.tz` puts them. With these, cl numbers OurMat's members as the original did (the dead
// flag block that #2751 tracked did that before). The four car arms' RandomRot right-hand sides are in brackets for the
// scheduler's nodes (the barrier's has libGTASA's columns, see there; the brackets were accepted as readable,
// 2026-11-24). The cars' z adjustment is PC's `(z - min) + 0.3f`, as the compact exe computes it (Android and Steam's
// VC10 build add `0.3f - min`). Other forms read off the asm, before it matched: ModelIndex == 433 before
// bGangRoadBlock, AlongLine += at the top of each placing branch so that both end in RotateZ, the random rotations in
// float ((... & 255) - 128.0f), SetTotalDamage before the blow-up, bStartFire cleared before the gang test, if/else for
// NumPedsForRoadBlock and PedsPositionForRoadBlock, the barriers' matrix written member by member (frame 0x10c), and
// the AutoPilot lanes stored OldLane first. cl only emits the inline copy of CMatrix::SetTranslateOnly (460c50) for
// this function.
void CRoadBlocks::CreateRoadBlockBetween2Points(CVector Point1, CVector Point2, Bool bGangRoadBlock)
{
    float Width, Gap, CarLength, CarWidth, AlongLine, RandomRot, BarrierLength, BarrierWidth;
    CVector DiffUnit, TowardPlayerUnit, Diff, Center;
    Int32 Num, NumCars, NumObjects;
    CMatrix OurMat;
    UInt32 ModelIndex;
    CAutomobile *pNewCar;
    CObject *pNewObj;
    bool bGroundFound;
    bool aCarsFacingPlayer[ROADBLOCK_MAX_CARS];
    CVector BoundBoxMin, BoundBoxMax, BoxMinTrans, BoxMaxTrans;

    Diff = Point2 - Point1;

    Width = Diff.Magnitude();
    Center = (Point1 + Point2) * 0.5f;
    DiffUnit = Diff;
    DiffUnit.Normalise();

    TowardPlayerUnit.x = DiffUnit.y;
    TowardPlayerUnit.y = -DiffUnit.x;
    TowardPlayerUnit.z = 0.0f;
    TowardPlayerUnit.Normalise();

    if (DotProduct(FindPlayerCoors() - Center, TowardPlayerUnit) < 0.0f) TowardPlayerUnit *= -1.0f;

    if (bGangRoadBlock)
    {
        ModelIndex = CPopulation::PickRiotRoadBlockCar();

        if (ModelIndex == -1)
        {
            return;
        }
    }
    else
    {
        if (FindPlayerWanted()->AreArmyRequired())
        {
            ModelIndex = MODEL_BARRACKS;
        }
        else if (FindPlayerWanted()->AreFbiRequired())
        {
            ModelIndex = MODEL_FBIRANCH;
        }
        else if (FindPlayerWanted()->AreSwatRequired())
        {
            ModelIndex = MODEL_ENFORCER;
        }
        else
        {
            ModelIndex = CStreaming::GetDefaultCopCarModel(false);
        }

        if (!CStreaming::HasModelLoaded(ModelIndex))
        {
            ModelIndex = CStreaming::GetDefaultCopCarModel(false);
        }

        if (ModelIndex == MODEL_COPBIKE)
        {
            return;
        }
    }

    BoundBoxMin = CModelInfo::GetColModel(ModelIndex).GetBoundBoxMin();
    BoundBoxMax = CModelInfo::GetColModel(ModelIndex).GetBoundBoxMax();

    CarWidth = BoundBoxMax.x - BoundBoxMin.x + ROADBLOCK_CAR_WIDTH_MARGIN;
    CarLength = BoundBoxMax.y - BoundBoxMin.y + ROADBLOCK_CAR_LENGTH_MARGIN;

    if (bGangRoadBlock)
    {
        CarLength += ROADBLOCK_GANG_CAR_LENGTH_MARGIN;
    }

    NumCars = 0;
    Gap = Width;

    for (Num = 0; Num < ROADBLOCK_MAX_CARS; Num++)
    {
        if (ModelIndex == MODEL_BARRACKS || bGangRoadBlock)
        {
            aCarsFacingPlayer[Num] = false;
        }
        else
        {
            aCarsFacingPlayer[Num] = CGeneral::GetRandomNumber() & 1;
        }

        if (aCarsFacingPlayer[Num])
        {
            if (Gap >= CarWidth)
            {
                Gap -= CarWidth;
                NumCars++;
                if (NumCars == ROADBLOCK_MAX_CARS)
                    break;
            }
            else
            {
                break;
            }
        }
        else
        {
            if (Gap >= CarLength)
            {
                Gap -= CarLength;
                NumCars++;
                if (NumCars == ROADBLOCK_MAX_CARS)
                    break;
            }
            else
            {
                break;
            }
        }
    }

    Gap /= NumCars + 1;
    AlongLine = Gap;

    for (Num = 0; Num < NumCars; Num++)
    {
        bool bPlaceOnSide = false;

        if (aCarsFacingPlayer[Num])
        {
            AlongLine += CarWidth * 0.5f;

            OurMat.xy = TowardPlayerUnit.x;
            OurMat.yy = TowardPlayerUnit.y;
            OurMat.zy = TowardPlayerUnit.z;
            OurMat.xx = TowardPlayerUnit.y;
            OurMat.yx = -TowardPlayerUnit.x;
            OurMat.zx = 0.0f;
            OurMat.xz = 0.0f;
            OurMat.yz = 0.0f;
            OurMat.zz = 1.0f;

            if (bGangRoadBlock)
            {
                // the brackets' scheduler node orders the shared RotateZ tail's loads
                RandomRot = (((CGeneral::GetRandomNumber() & 255) - 128.0f) * ROADBLOCK_GANG_FACING_ROT_SCALE);
            }
            else
            {
                // the brackets' scheduler node orders the shared RotateZ tail's loads
                RandomRot = (((CGeneral::GetRandomNumber() & 255) - 128.0f) * ROADBLOCK_FACING_ROT_SCALE);
            }

            OurMat.RotateZ(RandomRot);
        }
        else
        {
            AlongLine += CarLength * 0.5f;

            if (bGangRoadBlock)
            {
                bPlaceOnSide = (CGeneral::GetRandomNumber() & 255) < ROADBLOCK_GANG_ON_SIDE_CHANCE;
            }

            OurMat.xy = DiffUnit.x;
            OurMat.yy = DiffUnit.y;
            OurMat.zy = DiffUnit.z;

            if (bPlaceOnSide)
            {
                OurMat.xx = 0.0f;
                OurMat.yx = 0.0f;
                OurMat.zx = 1.0f;
                OurMat.xz = -DiffUnit.y;
                OurMat.yz = DiffUnit.x;
                OurMat.zz = 0.0f;
            }
            else
            {
                OurMat.xx = DiffUnit.y;
                OurMat.yx = -DiffUnit.x;
                OurMat.zx = 0.0f;
                OurMat.xz = 0.0f;
                OurMat.yz = 0.0f;
                OurMat.zz = 1.0f;
            }

            if (CGeneral::GetRandomNumber() & 1)
            {
                if (bPlaceOnSide)
                {
                    OurMat.RotateY(PI);
                }
                else
                {
                    OurMat.RotateZ(PI);
                }
            }

            if (bGangRoadBlock)
            {
                // the brackets' scheduler node orders the shared RotateZ tail's loads
                RandomRot = (((CGeneral::GetRandomNumber() & 255) - 128.0f) * ROADBLOCK_GANG_ACROSS_ROT_SCALE);
            }
            else
            {
                // the brackets' scheduler node orders the shared RotateZ tail's loads
                RandomRot = (((CGeneral::GetRandomNumber() & 255) - 128.0f) * ROADBLOCK_ACROSS_ROT_SCALE);
            }

            OurMat.RotateZ(RandomRot);
        }

        OurMat.SetTranslateOnly(Point1 + AlongLine * DiffUnit);

        if (bPlaceOnSide)
        {
            OurMat.GetTranslate().z = OurMat.GetTranslate().z - BoundBoxMin.x + ROADBLOCK_CAR_Z_OFFSET;
        }
        else
        {
            OurMat.GetTranslate().z = OurMat.GetTranslate().z - BoundBoxMin.z + ROADBLOCK_CAR_Z_OFFSET;
        }

        AlongLine += CarLength * 0.5f + Gap;

        BoxMinTrans = Multiply3x3(BoundBoxMin, OurMat);
        BoxMinTrans += OurMat.GetTranslate();
        BoxMaxTrans = Multiply3x3(BoundBoxMax, OurMat);
        BoxMaxTrans += OurMat.GetTranslate();

        if (ClearSpaceForRoadBlockObject(BoxMinTrans, BoxMaxTrans))
        {
            if (bGangRoadBlock && (bPlaceOnSide || (CGeneral::GetRandomNumber() & 255) < ROADBLOCK_GANG_WRECK_CHANCE))
            {
                pNewObj = new CObject(MI_ROADBLOCKFUCKEDCAR1, true);
                pNewObj->GetMatrix() = OurMat;
                pNewObj->SetPosition(OurMat.tx, OurMat.ty, OurMat.tz);
                pNewObj->SetIsStatic(false);

                CObject::nNoTempObjects++;
                pNewObj->ObjectCreatedBy = TEMP_OBJECT;
                pNewObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + ROADBLOCK_TEMP_OBJECT_LIFETIME;

                CWorld::Add(pNewObj);

                gFireManager.StartFire(pNewObj, NULL, ROADBLOCK_FIRE_SIZE, true, ROADBLOCK_FIRE_BURN_TIME,
                                       ROADBLOCK_FIRE_GENERATIONS);

                if (pNewObj->m_pFire)
                {
                    pNewObj->m_pFire->m_RemovalDist = ROADBLOCK_FIRE_REMOVAL_DIST;
                }
            }
            else
            {
                bool bStartFire;

                pNewCar = new CAutomobile(ModelIndex, RANDOM_VEHICLE, true);
                pNewCar->SetStatus(STATUS_ABANDONED);

                OurMat.tz += pNewCar->GetHeightAboveRoad() - ROADBLOCK_CAR_HEIGHT_ADJUST;

                pNewCar->GetMatrix() = OurMat;
                pNewCar->PlaceOnRoadProperly();

                pNewCar->SetIsStatic(false);
                pNewCar->UpdateRwMatrix();

                pNewCar->m_eDoorLockState = CARLOCK_UNLOCKED;

                CCarCtrl::JoinCarWithRoadSystem(pNewCar);

                pNewCar->m_nVehicleFlags.bEngineOn = false;
                pNewCar->AutoPilot.Mission = CAutoPilot::MISSION_NONE;
                pNewCar->AutoPilot.TempAction = CAutoPilot::TEMPACT_NONE;
                pNewCar->AutoPilot.NewLane = pNewCar->AutoPilot.OldLane = 0;
                pNewCar->AutoPilot.CruiseSpeed = pNewCar->AutoPilot.ActualSpeed = 0;
                pNewCar->m_nVehicleFlags.bNeverUseSmallerRemovalRange = true;
                pNewCar->m_nVehicleFlags.bIsLocked = false;

                bStartFire = false;

                if (bGangRoadBlock)
                {
                    if (CGeneral::GetRandomNumberInRange(0, ROADBLOCK_GANG_CAR_DAMAGED_ODDS) == 0)
                    {
                        pNewCar->SetTotalDamage(true);
                    }
                    else
                    {
                        pNewCar->BlowUpCarCutSceneNoExtras(true, true, true, true);
                        pNewCar->m_nTimeOfDeath += ROADBLOCK_WRECK_DEATH_TIME_DELAY;
                        bStartFire = true;
                    }
                }
                else
                {
                    if (pNewCar->UsesSiren())
                    {
                        if (CGeneral::GetRandomNumber() & 1)
                        {
                            pNewCar->m_nVehicleFlags.bSirenOrAlarm = true;
                        }
                    }
                }

                if (pNewCar->GetMatrix().GetUp().z > ROADBLOCK_CAR_MIN_UP_Z)
                {
                    CVisibilityPlugins::SetClumpAlpha((RpClump *)pNewCar->GetRwObject(), 0);
                    CWorld::Add(pNewCar);

                    pNewCar->m_nVehicleFlags.bCreateRoadBlockPeds = true;
                    pNewCar->DontUseSmallerRemovalRange = CTimer::GetTimeInMilliseconds() + ROADBLOCK_CAR_KEEP_TIME;
                    if (NumCars > ROADBLOCK_CROWDED_NUM_CARS)
                    {
                        pNewCar->NumPedsForRoadBlock = 1;
                    }
                    else
                    {
                        pNewCar->NumPedsForRoadBlock = ROADBLOCK_MAX_PEDS_PER_CAR;
                    }

                    // where GenerateRoadBlockPedsForCar puts the peds (its nOrientationToCar): 0 on the car's left,
                    // 1 on its right, 2 at its sides when it faces the player
                    if (aCarsFacingPlayer[Num])
                    {
                        pNewCar->PedsPositionForRoadBlock = ROADBLOCK_PEDS_FACING;

                        int32 PanelId = CDamageManager::GetCarNodeIndexFromDoor(FRONT_LEFT_DOOR);

                        if (pNewCar->m_aCarNodes[PanelId])
                        {
                            pNewCar->OpenDoor(NULL, PanelId, FRONT_LEFT_DOOR, 1.0f, true);
                        }

                        if (pNewCar->NumPedsForRoadBlock > 1)
                        {
                            PanelId = CDamageManager::GetCarNodeIndexFromDoor(FRONT_RIGHT_DOOR);

                            if (pNewCar->m_aCarNodes[PanelId])
                            {
                                pNewCar->OpenDoor(NULL, PanelId, FRONT_RIGHT_DOOR, 1.0f, true);
                            }
                        }
                    }
                    else
                    {
                        // the side away from the player, behind the car
                        if (DotProduct(pNewCar->GetMatrix().GetRight(), pNewCar->GetPosition() - FindPlayerCoors()) <
                            0.0f)
                        {
                            pNewCar->PedsPositionForRoadBlock = ROADBLOCK_PEDS_LEFT;
                        }
                        else
                        {
                            pNewCar->PedsPositionForRoadBlock = ROADBLOCK_PEDS_RIGHT;
                        }
                    }

                    if (bStartFire)
                    {
                        gFireManager.StartFire(pNewCar, NULL, ROADBLOCK_FIRE_SIZE, true, ROADBLOCK_FIRE_BURN_TIME,
                                               ROADBLOCK_FIRE_GENERATIONS);

                        if (pNewCar->m_pFire)
                        {
                            pNewCar->m_pFire->m_RemovalDist = ROADBLOCK_FIRE_REMOVAL_DIST;
                        }
                    }
                }
                else
                {
                    delete pNewCar;
                }
            }
        }
    }

    if (!bGangRoadBlock)
    {
        int32 MI = MI_ROADWORKBARRIER1;

        BoundBoxMin = CModelInfo::GetColModel(MI).GetBoundBoxMin();
        BoundBoxMax = CModelInfo::GetColModel(MI).GetBoundBoxMax();

        BarrierLength = BoundBoxMax.x - BoundBoxMin.x + ROADBLOCK_BARRIER_LENGTH_MARGIN;
        NumObjects = Width / BarrierLength;
        NumObjects = MIN(ROADBLOCK_MAX_BARRIERS, NumObjects);

        Gap = Width - BarrierLength * NumObjects;
        Gap /= NumObjects + 1;

        CObject::DeleteAllTempObjectsInArea(Center, Width * 0.5f);

        for (Num = 0; Num < NumObjects; Num++)
        {
            AlongLine = Gap * (Num + 1) + BarrierLength * (Num + 0.5f);

            OurMat.SetUnity();
            OurMat.SetTranslate(0.0f, 0.0f, 0.0f);
            OurMat.xy = DiffUnit.y;
            OurMat.yy = -DiffUnit.x;
            OurMat.zy = 0.0f;
            OurMat.xx = DiffUnit.x;
            OurMat.yx = DiffUnit.y;
            OurMat.zx = DiffUnit.z;
            OurMat.xz = 0.0f;
            OurMat.yz = 0.0f;
            OurMat.zz = 1.0f;

            // libGTASA's columns (942: the multiply at 23, the subtraction at 65) are this text's, at the file's spacing:
            // the constant first, where Android has it last, and 42 characters from the `*` to the `-`, three more
            // than `0.003f * ((CGeneral::GetRandomNumber() & 255) - 128.0f)` has. Of the bracket placements that use
            // those three, this one alone matches; the brackets' scheduler node moves the block's region cut.
            RandomRot = 0.003f * ((((CGeneral::GetRandomNumber()) & 255) - 128.0f));
            OurMat.RotateZ(RandomRot);

            OurMat.SetTranslateOnly(Point1 + AlongLine * DiffUnit + ROADBLOCK_BARRIER_DIST * TowardPlayerUnit);

            OurMat.tx += (CGeneral::GetRandomNumber() & 15) * 0.05f;
            OurMat.ty += (CGeneral::GetRandomNumber() & 15) * 0.05f;

            OurMat.tz = CWorld::FindGroundZFor3DCoord(OurMat.tx, OurMat.ty,
                                                      OurMat.tz + ROADBLOCK_BARRIER_GROUND_PROBE_HEIGHT, &bGroundFound,
                                                      NULL);

            if (bGroundFound)
            {
                OurMat.tz -= BoundBoxMin.z;

                BoxMinTrans = Multiply3x3(BoundBoxMin, OurMat);
                BoxMinTrans += OurMat.GetTranslate();
                BoxMaxTrans = Multiply3x3(BoundBoxMax, OurMat);
                BoxMaxTrans += OurMat.GetTranslate();

                if (ClearSpaceForRoadBlockObject(BoxMinTrans, BoxMaxTrans))
                {
                    pNewObj = new CObject(MI, true);
                    pNewObj->GetMatrix() = OurMat;
                    pNewObj->SetPosition(OurMat.tx, OurMat.ty, OurMat.tz);

                    CObject::nNoTempObjects++;
                    pNewObj->ObjectCreatedBy = TEMP_OBJECT;
                    pNewObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + ROADBLOCK_TEMP_OBJECT_LIFETIME;

                    CWorld::Add(pNewObj);
                }
            }
        }
    }
}

// The outer test only sets bGenerateDynamicRoadBlocks, and the batch and the node loop run under a test of that flag
// (#3175). cl knows the flag's value on both paths, so the test leaves no code, but its edge lays the else store and
// the script road block right after the Width arm, as the original has them. libGTASA backs the form: it has both of
// the flag's stores on line-0 rows. An r15c compile of Android's file with this form gives that, because clang sinks
// the two stores into the flag's test and threads it, and all its other rows and code are unchanged. Android's own
// form (the true store next to the batch, no flag test) gives the stores rows of their own.
void CRoadBlocks::GenerateRoadBlocks()
{
    Int32 Batch;
    float Width, DiffX, DiffY, Width2, Distance;
    CMatrix OurMat, OurMat2;
    // unused; libGTASA's DWARF has it as a function-local static (its DIE before the located locals, no location)
    static Int16 NumCarsGenerated;
    Int32 ListNode, ListNode2;
    CNodeAddress Node, Node2;
    CVector VecAlongRoadBlock, VecAlongRoadBlock2, v1, v2;
    CPathNode *pNode, *pNode2;
    CColPoint TestColPoint;
    CEntity *pEntity;

    if (FindPlayerWanted()->m_nChanceOnRoadBlock && FindPlayerVehicle())
    {
        if (!bGenerateDynamicRoadBlocks)
        {
            for (ListNode = 0; ListNode < MAXNUMROADBLOCKS; ListNode++)
            {
                InOrOut[ListNode] = true;
            }
        }
        bGenerateDynamicRoadBlocks = true;
    }
    else
    {
        bGenerateDynamicRoadBlocks = false;
    }

    if (bGenerateDynamicRoadBlocks)
    {
        // a sixteenth of the list each frame
        Batch = CTimer::m_FrameCounter & ROADBLOCK_BATCH_MASK;

        for (ListNode = Batch * MAXNUMROADBLOCKS / ROADBLOCK_NUM_BATCHES;
             ListNode < MIN(NumRoadBlocks, (Batch + 1) * MAXNUMROADBLOCKS / ROADBLOCK_NUM_BATCHES); ListNode++)
        {
            Node = RoadBlockNodes[ListNode];

            if (!ThePaths.IsRegionLoaded(Node))
            {
                continue;
            }

            pNode = ThePaths.FindNodePointer(Node);

            DiffX = FindPlayerCoors().x - pNode->GetCoors().x;

            if (DiffX > -ROADBLOCK_GENERATE_DIST && DiffX < ROADBLOCK_GENERATE_DIST)
            {
                DiffY = FindPlayerCoors().y - pNode->GetCoors().y;

                if (DiffY > -ROADBLOCK_GENERATE_DIST && DiffY < ROADBLOCK_GENERATE_DIST)
                {
                    Distance = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);

                    if (Distance < ROADBLOCK_GENERATE_DIST)
                    {
                        if (!InOrOut[ListNode])
                        {
                            InOrOut[ListNode] = true;

                            if ((CGeneral::GetRandomNumber() & ROADBLOCK_CHANCE_MASK) <
                                FindPlayerWanted()->m_nChanceOnRoadBlock)
                            {
                                if (GetRoadBlockNodeInfo(Node, Width, VecAlongRoadBlock))
                                {
                                    if (pNode->Width)
                                    {
                                        float Reservation = pNode->Width / PF_HALF_WIDTH_SCALE;

                                        CreateRoadBlockBetween2Points(
                                            pNode->GetCoors() + (Reservation + Width * 0.5f) * VecAlongRoadBlock,
                                            pNode->GetCoors() + Reservation * VecAlongRoadBlock, false);
                                        CreateRoadBlockBetween2Points(
                                            pNode->GetCoors() - Reservation * VecAlongRoadBlock,
                                            pNode->GetCoors() - (Reservation + Width * 0.5f) * VecAlongRoadBlock,
                                            false);
                                    }
                                    else
                                    {
                                        for (ListNode2 = 0; ListNode2 < NumRoadBlocks; ListNode2++)
                                        {
                                            Node2 = RoadBlockNodes[ListNode2];

                                            if (ListNode != ListNode2 && !InOrOut[ListNode2] &&
                                                ThePaths.IsRegionLoaded(Node2))
                                            {
                                                pNode2 = ThePaths.FindNodePointer(Node2);

                                                DiffX = pNode->GetCoors().x - pNode2->GetCoors().x;

                                                if (DiffX > -ROADBLOCK_PAIR_NODE_DIST &&
                                                    DiffX < ROADBLOCK_PAIR_NODE_DIST)
                                                {
                                                    DiffY = pNode->GetCoors().y - pNode2->GetCoors().y;

                                                    if (DiffY > -ROADBLOCK_PAIR_NODE_DIST &&
                                                        DiffY < ROADBLOCK_PAIR_NODE_DIST)
                                                    {
                                                        if (GetRoadBlockNodeInfo(Node2, Width2, VecAlongRoadBlock2) &&
                                                            Width == Width2 &&
                                                            CMaths::Abs(DotProduct(VecAlongRoadBlock,
                                                                                   VecAlongRoadBlock2)) >
                                                                ROADBLOCK_PAIR_PARALLEL_DOT)
                                                        {
                                                            v1 = pNode->GetCoors() + CVector(0.0f, 0.0f, 1.0f);
                                                            v2 = pNode2->GetCoors() + CVector(0.0f, 0.0f, 1.0f);

                                                            if (!CWorld::ProcessLineOfSight(
                                                                    v1, v2, TestColPoint, pEntity, true, false, false,
                                                                    false, false, false, false, false))
                                                            {
                                                                VecAlongRoadBlock =
                                                                    pNode2->GetCoors() - pNode->GetCoors();
                                                                VecAlongRoadBlock.Normalise();

                                                                CreateRoadBlockBetween2Points(
                                                                    pNode2->GetCoors() +
                                                                        (Width * 0.5f) * VecAlongRoadBlock,
                                                                    pNode->GetCoors() -
                                                                        (Width * 0.5f) * VecAlongRoadBlock,
                                                                    false);

                                                                InOrOut[ListNode2] = true;

                                                                break;
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }

                                        if (ListNode2 == NumRoadBlocks)
                                        {
                                            CreateRoadBlockBetween2Points(
                                                pNode->GetCoors() + (Width * 0.5f) * VecAlongRoadBlock,
                                                pNode->GetCoors() - (Width * 0.5f) * VecAlongRoadBlock, false);
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        InOrOut[ListNode] = false;
                    }
                }
                else
                {
                    InOrOut[ListNode] = false;
                }
            }
            else
            {
                InOrOut[ListNode] = false;
            }
        }
    }

    // one script road block each frame
    Int32 ScriptRoadBlock = CTimer::m_FrameCounter & (MAXNUMSCRIPTROADBLOCKS - 1);

    if (aScriptRoadBlocks[ScriptRoadBlock].bActive)
    {
        // the DWARF's Center (307, no location) assigned on a line of its own (308: Coors2 at column 92), then Distance
        // with FindPlayerCoors at 310:24 and the compare at 312:7, `if (Distance < 90.0f)` two tabs in
        CVector Center;

        Center = (aScriptRoadBlocks[ScriptRoadBlock].Coors1 + aScriptRoadBlocks[ScriptRoadBlock].Coors2) * 0.5f;

        Distance = (Center - FindPlayerCoors()).Magnitude();

        if (Distance < ROADBLOCK_GENERATE_DIST)
        {
            if (aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate)
            {
                CreateRoadBlockBetween2Points(aScriptRoadBlocks[ScriptRoadBlock].Coors1,
                                              aScriptRoadBlocks[ScriptRoadBlock].Coors2,
                                              aScriptRoadBlocks[ScriptRoadBlock].bGangRoadBlock);

                aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate = false;
            }
        }
        else
        {
            aScriptRoadBlocks[ScriptRoadBlock].bSafeToCreate = true;
        }
    }
}
