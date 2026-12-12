#include "PedType.h"
#include "../Core/FileLoader.h"
#include "../Core/General.h"
#include "../Core/FileMgr.h"
#include <new>
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8516b0-851750, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

char *aPedTypeNames[PEDTYPE_LAST_PEDTYPE] = {
    "PLAYER1",  "PLAYER2",  "PLAYER_NETWORK", "PLAYER_UNUSED", "CIVMALE",  "CIVFEMALE", "COP",        "GANG1",
    "GANG2",    "GANG3",    "GANG4",          "GANG5",         "GANG6",    "GANG7",     "GANG8",      "GANG9",
    "GANG10",   "DEALER",   "MEDIC",          "FIREMAN",       "CRIMINAL", "BUM",       "PROSTITUTE", "SPECIAL",
    "MISSION1", "MISSION2", "MISSION3",       "MISSION4",      "MISSION5", "MISSION6",  "MISSION7",   "MISSION8",
};

CPedType *CPedType::ms_apPedTypes;
CPedStats *CPedStats::ms_apPedStats;

void CPedType::Initialise()
{
    ms_apPedTypes = new CPedType[PEDTYPE_LAST_PEDTYPE];

    for (int32 i = 0; i < PEDTYPE_LAST_PEDTYPE; i++)
        ms_apPedTypes[i].m_acquaintances.Initialise();

    LoadPedData();
}

void CPedType::Shutdown()
{
    delete[] ms_apPedTypes;
}

void CPedType::LoadPedData()
{
    s_native fid;
    char *pLine;
    char *pToken;
    char aString[32];  // #4452: one of ped.dat's words, Android's size
    char *seps = (char *)" ,\t";
    uint32 nHates = 0;
    uint32 nDislikes = 0;
    uint32 nLikes = 0;
    uint32 nRespects = 0;
    ePedType currentPed = PEDTYPE_LAST_PEDTYPE;

    fid = CFileMgr::OpenFile("DATA\\PED.DAT", "r");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        sscanf(pLine, "%31s", aString);

        if (!strcmp(aString, "Hate"))
        {
            nHates = 0;
            pToken = strtok(pLine, seps);
            while ((pToken = strtok(NULL, seps)) != NULL)
                nHates |= FindPedFlag(pToken);
            ms_apPedTypes[currentPed].m_acquaintances.SetAcquaintances(ACQUAINTANCE_TYPE_PED_HATE, nHates);
        }
        else if (!strcmp(aString, "Dislike"))
        {
            nDislikes = 0;
            pToken = strtok(pLine, seps);
            while ((pToken = strtok(NULL, seps)) != NULL)
                nDislikes |= FindPedFlag(pToken);
            ms_apPedTypes[currentPed].m_acquaintances.SetAcquaintances(ACQUAINTANCE_TYPE_PED_DISLIKE, nDislikes);
        }
        else if (!strcmp(aString, "Like"))
        {
            nLikes = 0;
            pToken = strtok(pLine, seps);
            while ((pToken = strtok(NULL, seps)) != NULL)
                nLikes |= FindPedFlag(pToken);
            ms_apPedTypes[currentPed].m_acquaintances.SetAcquaintances(ACQUAINTANCE_TYPE_PED_LIKE, nLikes);
        }
        else if (!strcmp(aString, "Respect"))
        {
            nRespects = 0;
            pToken = strtok(pLine, seps);
            while ((pToken = strtok(NULL, seps)) != NULL)
                nRespects |= FindPedFlag(pToken);
            ms_apPedTypes[currentPed].m_acquaintances.SetAcquaintances(ACQUAINTANCE_TYPE_PED_RESPECT, nRespects);
        }
        else
        {
            currentPed = FindPedType(aString);
        }
    }

    CFileMgr::CloseFile(fid);
}

ePedType CPedType::FindPedType(char *pString)
{
    for (int i = 0; i < PEDTYPE_LAST_PEDTYPE; i++)
    {
        if (!strcmp(pString, aPedTypeNames[i]))
            return (ePedType)i;
    }

    if (!strcmp(pString, "PLAYER_NETWORK"))
        return PEDTYPE_PLAYER_NETWORK;
    else if (!strcmp(pString, "PLAYER_UNUSED"))
        return PEDTYPE_PLAYER_UNUSED;

    return PEDTYPE_LAST_PEDTYPE;
}

uint32 CPedType::GetPedFlag(int32 nPedType)
{
    if (nPedType < PEDTYPE_LAST_PEDTYPE)
        return 1 << nPedType;
    return 0;
}

void CPedStats::Shutdown()
{
    delete[] ms_apPedStats;
}

CPedStats *CPedStats::GetPedStatInfo(char *pString)
{
    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        if (CGeneral::faststrcmp(ms_apPedStats[i].m_sPedStatName, pString) == 0)
            return &ms_apPedStats[i];
    }

    return NULL;
}

ePedStats CPedStats::GetPedStatType(char *pString)
{
    for (uint16 i = 0; i < PEDSTAT_NUM; i++)
    {
        if (CGeneral::faststrcmp(ms_apPedStats[i].m_sPedStatName, pString) == 0)
            return (ePedStats)i;
    }

    return PEDSTAT_SENSIBLE_GUY;
}

Int32 CPedStats::FindIndexWithPedStat(CPedStats *pTestPointer)
{
    for (Int32 C = 0; C < PEDSTAT_NUM; C++)
    {
        if (pTestPointer == &ms_apPedStats[C])
            return C;
    }

    return 0;
}

void CAcquaintance::SetAcquaintances(int32 AcquaintanceType, uint32 acquaintances)
{
    m_nAcquaintances[AcquaintanceType] = acquaintances;
}

uint32 CAcquaintance::GetAcquaintances(int32 AcquaintanceType) const
{
    return m_nAcquaintances[AcquaintanceType];
}

void CAcquaintance::SetAsAcquaintance(int32 AcquaintanceType, uint32 AcquaintancePedTypeFlag)
{
    if (!(m_nAcquaintances[AcquaintanceType] & AcquaintancePedTypeFlag))
    {
        m_nAcquaintances[AcquaintanceType] |= AcquaintancePedTypeFlag;

        for (int32 i = 0; i < MAX_NUM_ACQUAINTANCE_TYPES; i++)
        {
            if (i != AcquaintanceType)
                ClearAsAcquaintance(i, AcquaintancePedTypeFlag);
        }
    }
}

void CAcquaintance::ClearAsAcquaintance(int32 AcquaintanceType, uint32 AcquaintancePedTypeFlag)
{
    if (m_nAcquaintances[AcquaintanceType] & AcquaintancePedTypeFlag)
        m_nAcquaintances[AcquaintanceType] &= ~AcquaintancePedTypeFlag;
}

void CAcquaintance::ClearAcquaintances(int32 AcquaintanceType)
{
    m_nAcquaintances[AcquaintanceType] = 0;
}

const CAcquaintance &CPedType::GetPedTypeAcquaintances(int32 PedType)
{
    return ms_apPedTypes[PedType].m_acquaintances;
}

uint32 CPedType::GetPedTypeAcquaintances(int32 AcquaintanceType, int32 PedType)
{
    return ms_apPedTypes[PedType].m_acquaintances.GetAcquaintances(AcquaintanceType);
}

void CPedType::SetPedTypeAsAcquaintance(int32 AcquaintanceType, int32 PedType, uint32 AcquaintancePedTypeFlag)
{
    ms_apPedTypes[PedType].m_acquaintances.SetAsAcquaintance(AcquaintanceType, AcquaintancePedTypeFlag);
}

void CPedType::ClearPedTypeAsAcquaintance(int32 AcquaintanceType, int32 PedType, uint32 AcquaintancePedTypeFlag)
{
    ms_apPedTypes[PedType].m_acquaintances.ClearAsAcquaintance(AcquaintanceType, AcquaintancePedTypeFlag);
}

void CPedType::ClearPedTypeAcquaintances(int32 AcquaintanceType, int32 PedType)
{
    ms_apPedTypes[PedType].m_acquaintances.ClearAcquaintances(AcquaintanceType);
}

bool CPedType::PoliceDontCareAboutCrimesAgainstPedType(Int32 PedType)
{
    return (PedType >= PEDTYPE_GANG1 && PedType <= PEDTYPE_GANG10) || PedType == PEDTYPE_CRIMINAL ||
           PedType == PEDTYPE_DEALER;
}
