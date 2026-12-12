// Partial: declarations are added as decompiled units need them.
#pragma once

#include "PedType.h"
#include "../Core/dma.h"
#include "../Core/Game.h"
#include "../Maths/Vector.h"

class C2dEffect;
class CObject;
class CPed;
class CVehicle;
class CVector;

// The DWARF's anonymous enum (population.h:44), as Android's population.h has it: the world zone a ped group's
// models are read for (CPopulation::GetNumPedsInGroup, GetPedGroupPed)
enum
{
    POP_WORLD_ZONE_DEFAULT,
    POP_WORLD_ZONE_SF,
    POP_WORLD_ZONE_VEGAS,
    POP_WORLD_ZONES,
};

// The DWARF's anonymous enum (population.h:62): a ped model's race (CPopulation::FindPedRaceFromName)
enum
{
    RACE_UNKNOWN,
    RACE_BLACK,
    RACE_WHITE,
    RACE_ORIENTAL,
    RACE_HISPANIC,
};

// CPopulation's ped and car groups: the type groups' (one for each world zone, but where m_TranslationArray shares
// one), the gangs' and the special ones after them, and the most models one group holds; a group's empty slots hold
// POP_GROUP_EMPTY_SLOT. Real names unknown: Android has the literals
#define NUM_PED_GROUPS 57  // real name unknown
#define NUM_POP_PED_GROUPS 33  // real name unknown: m_TranslationArray's rows, the ped groups before the world zones
#define MAX_PEDS_IN_PED_GROUP 21  // real name unknown
#define NUM_CAR_GROUPS 34  // real name unknown
#define MAX_CARS_IN_CAR_GROUP 23  // real name unknown
#define POP_GROUP_EMPTY_SLOT 2000  // real name unknown
// the special ped groups after the gangs': the drug dealers, the shopkeepers, the office workers, and the husbands and
// wives of StreamPedsForInterior's homes; the special car groups: the boats and the car cheats' (all cars cheap, all
// cars great, the ninja theme, the funhouse theme). Real names unknown: Android has the literals
#define POP_PED_GROUP_DEALERS 28  // real name unknown
#define POP_PED_GROUP_SHOPKEEPERS 29  // real name unknown
#define POP_PED_GROUP_OFFICE_WORKERS 30  // real name unknown
#define POP_PED_GROUP_HUSBANDS 31  // real name unknown
#define POP_PED_GROUP_WIVES 32  // real name unknown
#define POP_CAR_GROUP_BOATS 29  // real name unknown
#define POP_CAR_GROUP_CHEAP_CARS 30  // real name unknown
#define POP_CAR_GROUP_GREAT_CARS 31  // real name unknown
#define POP_CAR_GROUP_NINJA 32  // real name unknown
#define POP_CAR_GROUP_FUNHOUSE 33  // real name unknown
// the most models a CLoadedCarGroup holds, and m_LoadedGangCars' groups (one more than the gangs). Real names
// unknown: Android has the literals
#define MAX_LOADED_CAR_GROUP_MEMBERS 23  // real name unknown
#define NUM_LOADED_GANG_CAR_GROUPS 11  // real name unknown
// the lowest PopulateInterior fills (World.h's WORLD_INTERIOR_MIN_Z is where the player counts as inside). Real name
// unknown: Android has the literal
#define POP_INTERIOR_POPULATE_MIN_Z 900.0f  // real name unknown
// the most random peds outside and in an interior, as Initialise sets them. Real names unknown: Android has the
// literals
#define POP_DEFAULT_MAX_PEDS 25  // real name unknown
#define POP_DEFAULT_MAX_PEDS_INTERIOR 40  // real name unknown
// where peds are made around the player (scaled by PedCreationDistMultiplier, the outer two also by the camera's
// generation distance): the ring's inner and outer radius and the close ring's outer one; gangs are made, and kept,
// POP_GANG_EXTRA_DIST further out. Real names unknown: Android has the literals
#define POP_PED_CREATION_MIN_DIST 42.5f  // real name unknown
#define POP_PED_CREATION_MAX_DIST 50.5f  // real name unknown
#define POP_PED_CREATION_CLOSE_DIST 25.0f  // real name unknown
#define POP_GANG_EXTRA_DIST 30.0f  // real name unknown
// ManagePed: the distances past which a random ped goes (always, unless it's culled extra far away, and when off
// screen), and how long a ped seen on screen keeps the larger range. Real names unknown: Android has the literals
#define POP_PED_REMOVAL_FAR_DIST 65.0f  // real name unknown
#define POP_PED_REMOVAL_DIST 54.5f  // real name unknown
#define POP_PED_REMOVAL_OFFSCREEN_DIST 25.0f  // real name unknown
#define POP_COP_ONSCREEN_KEEP_TIME 10000  // real name unknown
#define POP_PED_ONSCREEN_KEEP_TIME 4000  // real name unknown
// how long a dead ped lies before it fades: normally, in a frenzy and in a gang war. Real names unknown: Android has
// the literals
#define POP_DEAD_PED_FADE_TIME 30000  // real name unknown
#define POP_DEAD_PED_FADE_TIME_FRENZY 15000  // real name unknown
#define POP_DEAD_PED_FADE_TIME_GANG_WAR 8000  // real name unknown
// ManageAllPopulation's batches of the object and dummy pools (one a frame), and the free ped slots below which
// RemovePedsIfThePoolGetsFull removes one. Real names unknown: Android has the literals
#define POP_NUM_MANAGE_BATCHES 32  // real name unknown
#define POP_MIN_FREE_PED_SLOTS 8  // real name unknown

class CLoadedCarGroup
{
public:
    Int16 aMembers[MAX_LOADED_CAR_GROUP_MEMBERS];
    void Clear();
    void AddMember(Int32 NewMember);
    void RemoveMember(Int32 OldMember);
    Int32 GetMember(Int32 Member);
    Int32 CountMembers();
    Int32 PickRandomCar(bool bNotTooMany, const bool bOnlyPickNormalCars);
    Int32 PickLeastUsedModel(Int32 MaxUsage);
    void SortBasedOnUsage();
};

class CPopulation
{
public:
    static Int32 ms_nNumEmergency;
    static Int32 ms_nTotalCarPassengerPeds;
    static Int32 ms_nTotalCivPeds;
    static Int32 ms_nTotalGangPeds;
    static Int32 ms_nTotalPeds;
    static Int32 ms_nTotalMissionPeds;
    static UInt8 m_CountDownToPedsAtStart;
    static bool m_bIsHospital;
    static bool m_bMoreCarsAndFewerPeds;
    static float PedDensityMultiplier;
    static CLoadedCarGroup m_LoadedGangCars[NUM_LOADED_GANG_CAR_GROUPS];
    static void Initialise();
    static Int32 FindPedRaceFromName(char *NameString);
    static void ManageAllPopulation();
    static void LoadPedGroups();
    static void LoadCarGroups();
    static float FindDummyDistForModel(Int32 ModelIndex);
    static float FindPedDensityMultiplierCullZone();
    static bool PedMICanBeCreatedAtAttractor(Int32 MI);
    static bool PedMICanBeCreatedInInterior(Int32 MI);
    static bool IsMale(const Int32 iOccupation);
    static bool IsFemale(const Int32 iOccupation);
    static bool IsSecurityGuard(const ePedType pedType);
    static bool IsSkateable(const CVector &vPos);
    static float PedCreationDistMultiplier();
    static bool IsSunbather(const Int32 iModelID);
    static bool CanSolicitPlayerOnFoot(const Int32 iModelID);
    static bool CanSolicitPlayerInCar(const Int32 iModelID);
    static bool CanJeerAtStripper(const Int32 iModelID);
    static void PlaceGangMembers(const ePedType eGangPedType, const int iNoOfGangMembers, const CVector &vCentrePos);
    static void PlaceMallPedsAsStationaryGroup(const CVector &vCentrePos, const Int32 iPedGroup);
    static void LoadSpecificDriverModelsForCar(Int32 CarMI);
    static Int32 FindSpecificDriverModelForCar_ToUse(Int32 CarMI);
    static void RemoveSpecificDriverModelsForCar(Int32 CarMI);
    static bool IsCorrectTimeOfDayForEffect(const C2dEffect *pEffect);
    static float FindCarMultiplierMotorway();
    static float FindPedMultiplierMotorway();
    static Int32 FindNumberOfPedsWeCanPlaceOnBenches();
    static void RemoveAllRandomPeds();
    static void ConvertAllObjectsToDummyObjects();
    static void ConvertToDummyObject(CObject *pObject);
    static void ConvertToRealObject(class CDummyObject *pDummyObject);
    static bool TestRoomForDummyObject(CObject *pObject);
    static void RemovePedsIfThePoolGetsFull();
    static void ManageDummy(class CDummy *pDummy, const CVector &vecCentre);
    static void ManagePed(CPed *pPed, const CVector &vecCentre);
    static void ManageObject(CObject *pObj, const CVector &vecCentre);
    static void UpdatePedCount(CPed *pPed, UInt8 AddOrSub);
    static bool TestSafeForRealObject(class CDummyObject *pDummy);
    static Int32 PickGangCar(Int32 Gang);
    static Int32 MaxNumberOfPedsInUse;
    static Int32 NumMiamiViceCops;
    static UInt16 m_PedGroups[NUM_PED_GROUPS][MAX_PEDS_IN_PED_GROUP];
private:
    static Int16 m_nNumPedsInGroup[NUM_PED_GROUPS];
public:
    static UInt32 m_TranslationArray[NUM_POP_PED_GROUPS][POP_WORLD_ZONES];
    static Int32 CurrentWorldZone;
    static Int32 m_AllRandomPedsThisType;
    static Int32 ms_nNumGang[NUM_GANGS];
    static Int32 ms_nNumDealers;
    static Int32 ms_nNumCop;
    static Int32 ms_nNumCivMale;
    static Int32 ms_nNumCivFemale;
    static Int32 NumberOfPedsInUseInterior;
    static bool bInPoliceStation;
    static bool m_bOnlyCreateRandomGangMembers;
    static bool m_bDontCreateRandomGangMembers;
    static bool m_bDontCreateRandomCops;
    static CPed *AddPed(ePedType PedType, UInt32 PedOcc, const CVector &vecPosition, bool bGiveDefaultTask);
    static CPed *AddPedInCar(CVehicle *pVehicle, bool bDriver, Int32 CarRating, int32 seat_num, bool bMustBeMale,
                             bool bCriminal);
    static void RemovePed(CPed *pPed);
    static void CreateWaitingCoppers(CVector SpawnCoors, float SpawnOrientation);
    static void PopulateInterior(Int32 NumPeds, CVector Coors);
    static Int32 ChoosePolicePedOccupation();
    static Int32 ChooseGangOccupation(int32 gang);
    static Int32 ChooseCivilianOccupation(bool bMustBeMale, bool bMustBeFemale, Int32 MustHaveAnimGroup,
                                          Int32 AvoidThisOccupation, Int32 compatibleWithThisPedStat, bool bOnlyOnFoots,
                                          bool bTestForUsedOccupations, bool bAtAttractor, char *pAttractorScriptName);
private:
    static UInt16 m_CarGroups[NUM_CAR_GROUPS][MAX_CARS_IN_CAR_GROUP];
    static Int16 m_nNumCarsInGroup[NUM_CAR_GROUPS];
public:
    static CLoadedCarGroup m_AppropriateLoadedCars;
    static CLoadedCarGroup m_InAppropriateLoadedCars;
    static CLoadedCarGroup m_LoadedBoats;
    // Android's four, declared as its population.h has them; nothing defines or reads them yet
    static CVector RegenerationPoint_a;
    static CVector RegenerationPoint_b;
    static CVector RegenerationFront;
    static bool bZoneChangeHasHappened;
    static void Shutdown();
    static void Update(bool bAddPeds);
    static bool AddToPopulation(float fMinRad, float fMaxRad, float fMinRadClose, float fMaxRadClose);
    static CPed *AddExistingPedInCar(CPed *pPed, CVehicle *pVehicle);
    static CPed *AddDeadPedInFrontOfCar(const CVector &vPedPos, CVehicle *pVehicle);
    static void GeneratePedsAtStartOfGame();
    static void ManagePopulation();
    static bool8 ArePedStatsCompatible(int32 pedStat1, int32 pedStat2);
    static bool PedMICanBeCreatedAtThisAttractor(Int32 MI, char *pBrain);
    static int32 ChooseCivilianOccupationForVehicle(bool bMustBeMale, CVehicle *pVeh);
    static void PlaceCouple(const ePedType malePedType, const Int32 iMaleOccupation, const ePedType femalePedType,
                            const Int32 iFemaleOccupation, const CVector vManPos);
    static void ChooseCivilianCoupleOccupations(Int32 &iPedMaleOccupation, Int32 &iPedFemaleOccupation);
    static void MoveCarsAndPedsOutOfAbandonedZones();
    // declared only, as the DWARF has them (population.h:122-124); libGTASA defines none of the three
    static void FindCollisionZoneForCoors(CVector *, Int32 *, eLevelName *);
    static bool IsPointInSafeZone(CVector *);
    static void FindClosestZoneForCoors(CVector *, Int32 *, eLevelName, eLevelName);
    static void DealWithZoneChange(eLevelName OldLevel, eLevelName NewLevel, bool bAtStart);
    static Int32 GeneratePedsAtAttractors(CVector Coors, float minRad, float maxRad, float minRadClose,
                                          float maxRadClose, int32 decisionMaker, Int32 NumToCreate);
    static bool8 AddPedAtAttractor(int32 pedModelIndex, C2dEffect *pEffect, CVector effectPos, class CEntity *pEntity,
                                   int32 decisionMaker);
    static float FindDistanceToNearestPedOfType(ePedType PedType, CVector TestCoors);
    static Int32 PickRiotRoadBlockCar();
    // The group accessors where libGTASA's DWARF declares them, last in the class (population.h:247-259), in its order.
    // The DWARF defines all of them after the class in that order (:278-353), as Android's text does. That order is the
    // original's copy order in streaming.cpp's run (GetPedGroupPed 406e80, GetPedGroupPedIsEmpty 406eb0, GetCarGroupCar
    // 406ee0, GetCarGroupCarIsEmpty 406f00, GetNumPedsInGroup 406f20, GetNumCarsInGroup 406f40, IsCarInCarGroup
    // 406f50). Here the first eleven bodies are in the class and the last two come after it (fitted, #4475): each body
    // out of the class is 2 more symbols for every later key of the header's readers, and this split keeps main's count.
    // The declaration place matters for carctrl's GenerateOneRandomCar (430050): with this block where the class's
    // other members are, it doesn't match. The first body that reads m_PedGroups comes before the first that reads
    // m_CarGroups, for Population.cpp's .bss to be the original's (the inlines here touch them before its definitions
    // do, docs/decompiling.md, "The order of a file's .bss")
    static Int32 GetPedGroupPed(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
    {
        Int32 Result = m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup];
        return Result;
    }
    static bool GetPedGroupPedIsEmpty(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
    {
        return m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup] == POP_GROUP_EMPTY_SLOT;
    }
    static void SetPedGroupPed(Int32 TotalPedGroup, Int32 PedWithinGroup, Int32 MI)
    {
        m_PedGroups[TotalPedGroup][PedWithinGroup] = MI;
    }
    static void SetPedGroupPedIsEmpty(Int32 TotalPedGroup, Int32 PedWithinGroup)
    {
        m_PedGroups[TotalPedGroup][PedWithinGroup] = POP_GROUP_EMPTY_SLOT;
    }
    static Int32 GetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup)
    {
        return m_CarGroups[CarGroup][CarWithinGroup];
    }
    static bool GetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
    {
        return m_CarGroups[CarGroup][CarWithinGroup] == POP_GROUP_EMPTY_SLOT;
    }
    static void SetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup, Int32 MI)
    {
        m_CarGroups[CarGroup][CarWithinGroup] = MI;
    }
    static void SetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
    {
        m_CarGroups[CarGroup][CarWithinGroup] = POP_GROUP_EMPTY_SLOT;
    }
    static Int32 GetNumPedsInGroup(Int32 PedGroup, Int32 WorldZone)
    {
        return m_nNumPedsInGroup[m_TranslationArray[PedGroup][WorldZone]];
    }
    static void SetNumPedsInGroup(Int32 TotalPedGroup, Int32 Num)
    {
        m_nNumPedsInGroup[TotalPedGroup] = Num;
    }
    static Int32 GetNumCarsInGroup(Int32 CarGroup)
    {
        return m_nNumCarsInGroup[CarGroup];
    }
    static void SetNumCarsInGroup(Int32 CarGroup, Int32 Num);
    static bool IsCarInCarGroup(Int32 CarGroup, Int32 MI);
};

inline void CPopulation::SetNumCarsInGroup(Int32 CarGroup, Int32 Num)
{
    m_nNumCarsInGroup[CarGroup] = Num;
}

inline bool CPopulation::IsCarInCarGroup(Int32 CarGroup, Int32 MI)
{
    for (Int32 C = 0; C < m_nNumCarsInGroup[CarGroup]; C++)
    {
        if (m_CarGroups[CarGroup][C] == MI)
            return true;
    }
    return false;
}
