#include "ModelInfoAccel.h"
#include "../Core/FileMgr.h"
#include <string.h>
// the original's file works out Camera.h's constants at startup (84bd10, #383)
#include "../Core/Camera.h"

CModelInfoAccelerator::CModelInfoAccelerator()
{
    Init();
}

CModelInfoAccelerator::~CModelInfoAccelerator()
{
}

void CModelInfoAccelerator::Init()
{
    m_nModelInfosAdded = 0;
    m_bFileFound = false;
    m_pArrayModelInfoIds = NULL;
    m_bHasRun = false;
    strcpy(m_FileName, "");
}

bool CModelInfoAccelerator::GetModelInfoIdFile()
{
    s_native fd = CFileMgr::OpenFile(m_FileName, "rb");

    m_bFileFound = (fd > 0);

    AllocModelInfoIds();

    if (m_bFileFound)
    {
        int32 sizeRead = NUM_MODEL_INFO_IDS * sizeof(uint16);  // libGTASA's DWARF (66, const 41100)
        CFileMgr::Read(fd, (char *)m_pArrayModelInfoIds, sizeRead);
        CFileMgr::CloseFile(fd);
    }

    return m_bFileFound;
}

void CModelInfoAccelerator::EndOfLoadPhase()
{
    if (!m_bFileFound)
    {
        s_native fd = CFileMgr::OpenFileForWriting(m_FileName);

        if (fd > 0)
        {
            int32 sizeWrite = NUM_MODEL_INFO_IDS * sizeof(uint16);  // libGTASA's DWARF (90, const 41100)
            CFileMgr::Write(fd, (char *)m_pArrayModelInfoIds, sizeWrite);
            CFileMgr::CloseFile(fd);
        }
    }

    FreeModelInfoIds();
}

void CModelInfoAccelerator::AddModelInfoId(uint16 id)
{
    m_pArrayModelInfoIds[m_nModelInfosAdded] = id;
    m_nModelInfosAdded++;
}

uint16 CModelInfoAccelerator::GetNextModelInfoId()
{
    uint16 id = m_pArrayModelInfoIds[m_nModelInfosAdded];
    m_nModelInfosAdded++;
    return id;
}

void CModelInfoAccelerator::AllocModelInfoIds()
{
    m_pArrayModelInfoIds = new uint16[NUM_MODEL_INFO_IDS];

    memset(m_pArrayModelInfoIds, 0, NUM_MODEL_INFO_IDS * sizeof(uint16));
}

void CModelInfoAccelerator::FreeModelInfoIds()
{
    delete[] m_pArrayModelInfoIds;
    m_pArrayModelInfoIds = NULL;
}

// empty here: Android's looks the model up, by the file's index or by name
void CModelInfoAccelerator::GetEntry(CBaseModelInfo **ppModelInfo, int32 *pIndex, char *pName)
{
}

void CModelInfoAccelerator::Begin(char *pFileName)
{
    strcpy(m_FileName, pFileName);

    if (!m_bHasRun)
        GetModelInfoIdFile();
}

// empty here: Android's writes the file once, through EndOfLoadPhase
void CModelInfoAccelerator::End(char *pFileName)
{
}
