#include "handlingMgr.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup after handlingMgr.h's constants (8543b0)
#include "../Core/Camera.h"
#include "../Maths/Maths.h"

#include <string.h>

// libGTASA puts both operations of each of ConvertBikeDataToWorldUnits' and ConvertBikeDataToGameUnits' conversions
// at one column, the right-hand side's or Sin's argument's start (rows 461-464, 469-472): Maths.h's one-column
// DEGTORAD and RADTODEG. cl folds them into PC's one multiply by 180 / PI or PI / 180 (was `x * (180.0f / PI)` and
// `x * (PI / 180.0f)`)


// real name unknown: nothing in the original refers to c2b9a8-c2b9ab, the start of the file's .bss, ahead of the
// header constants (was unk_c2b9a8)
int32 handlingMgrUnreferencedWord;

const char *HandlingFilename = "HANDLING.CFG";
char VehicleNames[VT_MAX][MAX_KEYWORD_LENGTH] = {
    "LANDSTAL", "BRAVURA",  "BUFFALO",  "LINERUN",   "PEREN",     "SENTINEL",  "DUMPER",    "FIRETRUK", "TRASH",
    "STRETCH",  "MANANA",   "INFERNUS", "VOODOO",    "PONY",      "MULE",      "CHEETAH",   "AMBULAN",  "MOONBEAM",
    "ESPERANT", "TAXI",     "WASHING",  "BOBCAT",    "MRWHOOP",   "BFINJECT",  "PREMIER",   "ENFORCER", "SECURICA",
    "BANSHEE",  "BUS",      "RHINO",    "BARRACKS",  "HOTKNIFE",  "ARTICT1",   "PREVION",   "COACH",    "CABBIE",
    "STALLION", "RUMPO",    "RCBANDIT", "ROMERO",    "PACKER",    "MONSTER",   "ADMIRAL",   "TRAM",     "AIRTRAIN",
    "ARTICT2",  "TURISMO",  "FLATBED",  "YANKEE",    "GOLFCART",  "SOLAIR",    "TOPFUN",    "GLENDALE", "OCEANIC",
    "PATRIOT",  "HERMES",   "SABRE",    "ZR350",     "WALTON",    "REGINA",    "COMET",     "BURRITO",  "CAMPER",
    "BAGGAGE",  "DOZER",    "RANCHER",  "FBIRANCH",  "VIRGO",     "GREENWOO",  "HOTRING",   "SANDKING", "BLISTAC",
    "BOXVILLE", "BENSON",   "MESA",     "BLOODRA",   "BLOODRB",   "SUPERGT",   "ELEGANT",   "JOURNEY",  "PETROL",
    "RDTRAIN",  "NEBULA",   "MAJESTIC", "BUCCANEE",  "CEMENT",    "TOWTRUCK",  "FORTUNE",   "CADRONA",  "FBITRUCK",
    "WILLARD",  "FORKLIFT", "TRACTOR",  "COMBINE",   "FELTZER",   "REMINGTN",  "SLAMVAN",   "BLADE",    "FREIGHT",
    "STREAK",   "VINCENT",  "BULLET",   "CLOVER",    "SADLER",    "RANGER",    "HUSTLER",   "INTRUDER", "PRIMO",
    "TAMPA",    "SUNRISE",  "MERIT",    "UTILITY",   "YOSEMITE",  "WINDSOR",   "MTRUCK_A",  "MTRUCK_B", "URANUS",
    "JESTER",   "SULTAN",   "STRATUM",  "ELEGY",     "RCTIGER",   "FLASH",     "TAHOMA",    "SAVANNA",  "BANDITO",
    "FREIFLAT", "CSTREAK",  "KART",     "MOWER",     "DUNE",      "SWEEPER",   "BROADWAY",  "TORNADO",  "DFT30",
    "HUNTLEY",  "STAFFORD", "NEWSVAN",  "TUG",       "PETROTR",   "EMPEROR",   "FLOAT",     "EUROS",    "HOTDOG",
    "CLUB",     "ARTICT3",  "RCCAM",    "POLICE_LA", "POLICE_SF", "POLICE_VG", "POLRANGER", "PICADOR",  "SWATVAN",
    "ALPHA",    "PHOENIX",  "BAGBOXA",  "BAGBOXB",   "STAIRS",    "BOXBURG",   "FARM_TR1",  "UTIL_TR1", "ROLLER",
    "BIKE",     "MOPED",    "DIRTBIKE", "FCR900",    "NRG500",    "HPV1000",   "BF400",     "WAYFARER", "QUADBIKE",
    "BMX",      "CHOPPERB", "MTB",      "FREEWAY",   "PREDATOR",  "SPEEDER",   "REEFER",    "RIO",      "SQUALO",
    "TROPIC",   "COASTGRD", "DINGHY",   "MARQUIS",   "CUPBOAT",   "LAUNCH",    "SEAPLANE",  "VORTEX",   "RUSTLER",
    "BEAGLE",   "CROPDUST", "STUNT",    "SHAMAL",    "HYDRA",     "NEVADA",    "AT400",     "ANDROM",   "DODO",
    "SPARROW",  "SEASPAR",  "MAVERICK", "COASTMAV",  "POLMAV",    "HUNTER",    "LEVIATHN",  "CARGOBOB", "RAINDANC",
    "RCBARON",  "RCGOBLIN", "RCRAIDER"};

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's handlingMgr.cpp has 16 of their 16 values as literals too, and no name
// is known for them, so they stay numbers (#4452).

// The last test is `!bfound`: with `if (bfound) return index;` cl gives nWidth edx instead of ecx
// `strncmp(...) == 0`: libGTASA's compare is at the `==` (:39) and the call at :7, one column left of a `!` form's
int cHandlingDataMgr::FindExactWord(char *szLine, char *szArray, int nWidth, int nMaxCount)
{
    bool bfound = false;
    int index = 0, len = 0;
    char *ptrArray = szArray;
    char szKeyword[20];

    while (true)
    {
        len = (int)strlen(ptrArray);
        strncpy(szKeyword, ptrArray, len);

        if (strncmp(szLine, szKeyword, len) == 0)
            bfound = true;
        else
            index++;

        if (!bfound)
            ptrArray += nWidth;
        if (bfound)
            break;
        if (index >= nMaxCount)
            break;
    }

    if (!bfound)
        return nMaxCount;

    return index;
}

// Android's place (handlingMgr.cpp:64): tHandlingData's, tFlyingHandlingData's and tBoatHandlingData's implicit
// constructors come out here, at their first user, as the original's 6f4fa0-6f4fc0 do, and the constructor waits
cHandlingDataMgr::cHandlingDataMgr()
{
    memset(this, 0, sizeof(cHandlingDataMgr));
}

int32 cHandlingDataMgr::GetHandlingId(const char *pName)
{
    int32 i;

    for (i = 0; i < VT_MAX; i++)
    {
        if (!strncmp(pName, VehicleNames[i], MAX_KEYWORD_LENGTH))
            break;
    }

    return i;
}

void cHandlingDataMgr::ConvertDataToWorldUnits(tHandlingData *pHand)
{
    pHand->Transmission.m_fEngineAcceleration /= GAME_ACCELERATION_CONST;
    pHand->Transmission.m_fMaxVelocity /= GAME_VELOCITY_CONST;
    pHand->fBrakeDeceleration /= GAME_ACCELERATION_CONST;

    // the other way round from Android's test, as the original jumps to the four-wheel drive arm, here and below
    if (pHand->Transmission.m_nDriveType != '4')
        pHand->Transmission.m_fEngineAcceleration /= 0.5f;
    else
        pHand->Transmission.m_fEngineAcceleration /= 0.25f;

    pHand->fCollisionDamageMultiplier = pHand->fCollisionDamageMultiplier * pHand->fMass / HANDLING_COLLISION_DAMAGE_MASS;
}

void cHandlingDataMgr::ConvertDataToGameUnits(tHandlingData *pHand)
{
    pHand->Transmission.m_fEngineAcceleration *= GAME_ACCELERATION_CONST;
    pHand->Transmission.m_fMaxVelocity *= GAME_VELOCITY_CONST;
    pHand->fBrakeDeceleration *= GAME_ACCELERATION_CONST;

    pHand->fOneOverMass = 1.0f / pHand->fMass;

    pHand->fBuoyancyConstant = pHand->fMass * 0.008f * 100.0f / pHand->nPercentSubmerged;

    pHand->fCollisionDamageMultiplier = pHand->fCollisionDamageMultiplier * HANDLING_COLLISION_DAMAGE_MASS / pHand->fMass;

    uint16 nCount = 0;  // unused: libGTASA's DWARF (397, const 0)

    // The original tests the speed on the way in and the thrust against the drag at the bottom, and works fThrust out on
    // every pass. Android's while (fSpeed > 0.0f && fDrag > fThrust), with fThrust 0 and fDrag 100 to begin with, tests
    // both on the way in, and a while with the second test at its bottom moves fThrust out of the loop
    float fSpeed = pHand->Transmission.m_fMaxVelocity;
    float fThrust;
    float fDrag;
    do
    {
        if (!(fSpeed > 0.0f))
            break;
        fSpeed -= 0.01;
        fThrust = pHand->Transmission.m_fEngineAcceleration * (1.0 - 5.0 / 6.0);

        if (pHand->fDragCoeff < 0.01f)
            fDrag = -fSpeed * (1.0f / (pHand->fDragCoeff * (fSpeed * fSpeed) + 1.0f) - 1.0f);
        else
            fDrag = fSpeed * fSpeed * (0.5f * pHand->fDragCoeff / GAME_AIR_RESISTANCE_MASS);
    } while (fThrust < fDrag);

    if (pHand->nVehicleID == VT_RCBANDIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity;
        pHand->Transmission.m_fMaxReverseVelocity = -pHand->Transmission.m_fMaxVelocity;
    }
    else if (pHand->hFlags & HF_USE_TOPSPEED_LIMIT)
    {
        pHand->Transmission.m_fMaxFlatVelocity = pHand->Transmission.m_fMaxVelocity / 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = MIN(-0.2f, pHand->Transmission.m_fMaxFlatVelocity * -0.25f);
    }
    // the original tests for a bike before setting the velocities, and against VT_FREEWAY where Android has VT_PREDATOR
    else if (pHand->nVehicleID >= VT_BIKE && pHand->nVehicleID <= VT_FREEWAY)
    {
        pHand->Transmission.m_fMaxFlatVelocity = fSpeed;
        pHand->Transmission.m_fMaxVelocity = fSpeed * 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = -0.05f;
    }
    else
    {
        pHand->Transmission.m_fMaxFlatVelocity = fSpeed;
        pHand->Transmission.m_fMaxVelocity = fSpeed * 1.2f;
        pHand->Transmission.m_fMaxReverseVelocity = MIN(-0.2f, pHand->Transmission.m_fMaxFlatVelocity * -0.3f);
    }

    if (pHand->Transmission.m_nDriveType != '4')
        pHand->Transmission.m_fEngineAcceleration *= 0.5f;
    else
        pHand->Transmission.m_fEngineAcceleration *= 0.25f;

    pHand->Transmission.InitGearRatios();
}

void cHandlingDataMgr::ConvertBikeDataToWorldUnits(tBikeHandlingData *pBikeHand)
{
    pBikeHand->fMaxBankAngle = RADTODEG(CMaths::ASin(pBikeHand->fMaxBankAngle));
    pBikeHand->fFullAnimAngle = RADTODEG(pBikeHand->fFullAnimAngle);
    pBikeHand->fWheelieBalancePoint = RADTODEG(CMaths::ASin(pBikeHand->fWheelieBalancePoint));
    pBikeHand->fStoppieBalancePoint = RADTODEG(CMaths::ASin(pBikeHand->fStoppieBalancePoint));
}

void cHandlingDataMgr::ConvertBikeDataToGameUnits(tBikeHandlingData *pBikeHand)
{
    pBikeHand->fMaxBankAngle = CMaths::Sin(DEGTORAD(pBikeHand->fMaxBankAngle));
    pBikeHand->fFullAnimAngle = DEGTORAD(pBikeHand->fFullAnimAngle);
    pBikeHand->fWheelieBalancePoint = CMaths::Sin(DEGTORAD(pBikeHand->fWheelieBalancePoint));
    pBikeHand->fStoppieBalancePoint = CMaths::Sin(DEGTORAD(pBikeHand->fStoppieBalancePoint));
}

// Equivalent: only the lea's registers are the other way round: the original has [ecx + eax + 7b24h], with this as the base, where
// this has [eax + ecx + 7b24h], as GetBoatPointer has in the original (1 byte). Indexing, pointer arithmetic in either
// order, casts, a local index, a ternary and 1 to 7 dead locals all give the same lea
tFlyingHandlingData *cHandlingDataMgr::GetFlyingPointer(uint8 plane)
{
    if (plane >= VT_SEAPLANE && plane <= VT_RCRAIDER)
        return &m_aFlyingHandlingData[plane - VT_SEAPLANE];

    return &m_aFlyingHandlingData[0];
}

tBoatHandlingData *cHandlingDataMgr::GetBoatPointer(uint8 boat)
{
    if (boat >= VT_PREDATOR && boat <= VT_SEAPLANE)
        return &m_aBoatHandlingData[boat - VT_PREDATOR];

    return &m_aBoatHandlingData[0];
}

cHandlingDataMgr mod_HandlingManager;
