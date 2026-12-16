#include "FileLoader.h"
#ifdef PLATFORM_PSP
#include "../../../port/psp/platform/psptune.h"
#endif
#include "FileMgr.h"
#include "KeyGen.h"
#include "ModelIndices.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Collision/CollisionPlugin.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/ColTriangle.h"
#include "../Maths/Quaternion.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Pipes/PC_PlantsMgr.h"
#include "../Renderer/glass.h"
#include "../RwStuff/ClumpLoad.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Vehicles/cargen.h"
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dcf0-84dd90, #383)
#include "../Vehicles/handlingMgr.h"

// Maths.h's RADTODEG: its parentheses are what LoadCarGenerator needs, and libGTASA's row 1703:16 puts the multiply
// and the divide in one column (was `(pFileCarGen->m_r) * 180.0f / PI`)

#include "../win/osw.h"
#include "../RwStuff/NodeNamePlugin.h"

// The numbers left bare in this file (#4452) are Android's literals too: the "_dam" and "_L0" name suffixes' lengths,
// the collision files' sizes (explained where they're used: the 28 bytes before a CColModelFile, the static_asserts'
// model sizes), name buffers (21 characters for an IDE name and its terminator), the quaternion's 0.05f tolerance for
// an unrotated object and the crossing barrier's 0.43f of PI; model 508 is explained where it's tested

typedef struct
{
    char tag[4];
    int32 size;
} ColTag;

char CFileLoader::ms_line[FILELOADER_LINE_LEN];

static int32 gpRelatedModelInfoIndex;

// CompressTranslationVector is an inline in CompressedFloat.h, as Android's: LoadCollisionModel has it inlined, and its
// out-of-line copy (536e90), which CAutomobile::UpdateMovingCollision calls, sits just before this file's functions

char *CFileLoader::LoadLine(s_native fid)
{
    int32 linePosn;
    char *pLineStart = ms_line;

    if (!CFileMgr::ReadLine(fid, ms_line, FILELOADER_LINE_LEN))
        return NULL;

    for (linePosn = 0; ms_line[linePosn] != '\0'; linePosn++)
    {
        if (ms_line[linePosn] < ' ' || ms_line[linePosn] == ',')
            ms_line[linePosn] = ' ';
    }

    while (*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

char *CFileLoader::LoadLine(uint8 **ppData, int32 &size)
{
    char *pLineStart = (char *)PC_Scratch;
    uint8 *pData = *ppData;

    if (size <= 0 || *pData == '\0')
        return NULL;

    while (size > 0 && *pData != '\n' && *pData != '\0')
    {
        if (*pData < ' ' || *pData == ',')
            *pLineStart = ' ';
        else
            *pLineStart = *pData;
        pLineStart++;
        pData++;
        size--;
    }
    pData++;
    *ppData = pData;
    *pLineStart = '\0';

    pLineStart = (char *)PC_Scratch;
    while (*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

RpClump *CFileLoader::LoadAtomicFile2Return(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump = NULL;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        pClump = RpClumpStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pClump;
}

void GetNameAndDamage(const char *pName, char *pObjName, bool &bIsDamageModel)
{
    const char *pChar = pName;  // unused: libGTASA's DWARF (240, pName's value throughout)
    const char *pExtension;  // unused: libGTASA's DWARF declares it here, with no location
    int32 len = (int32)strlen(pName);

    if (pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        strncpy(pObjName, pName, len - 4);
        pObjName[len - 4] = '\0';
    }
    else if (pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        bIsDamageModel = false;
        strncpy(pObjName, pName, len - 3);
        pObjName[len - 3] = '\0';
    }
    else
    {
        bIsDamageModel = false;
        strcpy(pObjName, pName);
    }
}

RpAtomic *CFileLoader::SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(gpRelatedModelInfoIndex)->AsAtomicModelInfoPtr();
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwFrame *pNewFrame;
    char objName[21];
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);

    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    if (bDamage)
    {
        CDamageAtomicModelInfo *pDamageInfo = pModelInfo->AsDamageAtomicModelInfoPtr();
        pDamageInfo->SetDamagedAtomic(pAtomic);
    }
    else
    {
        pModelInfo->SetAtomic(pAtomic);
    }

    RpClumpRemoveAtomic(pClump, pAtomic);
    pNewFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pNewFrame);

    CVisibilityPlugins::SetModelInfoIndex(pAtomic, gpRelatedModelInfoIndex);

    RpGeometry *pGeom;  // unused: libGTASA's DWARF declares it here, with no location

    return pAtomic;
}

bool CFileLoader::LoadAtomicFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(index)->AsAtomicModelInfoPtr();
    bool bIsUpgrade = false;

    if (pModelInfo && pModelInfo->GetIsUpgrade())
    {
        bIsUpgrade = true;
        CVehicleModelInfo::UseCommonVehicleTexDicationary();
    }

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);

        if (pClump)
        {
            gpRelatedModelInfoIndex = index;
            RpClumpForAllAtomics(pClump, SetRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
        else
        {
            if (bIsUpgrade)
                CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
            return false;
        }
    }

    if (pModelInfo->GetRwObject() == NULL)
        return false;

    if (bIsUpgrade)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    return true;
}

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClump *pClump = (RpClump *)pData;
    RpAtomic *newAtomic = RpAtomicClone(atomic);
    RwFrame *frame = RpAtomicGetFrame(atomic);

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(pClump, newAtomic);

    return atomic;
}

bool CFileLoader::LoadClumpFile(RwStream *pStream, uint32 index)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    RpClump *pClump;
    bool bIsVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;

    if (pModelInfo->GetHasComplexHierarchy())
    {
        RpClump *pRootClump = RpClumpCreate();
        RwFrame *pRootFrame = RwFrameCreate();

        RpClumpSetFrame(pRootClump, pRootFrame);

        while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        {
            pClump = RpClumpStreamRead(pStream);

            if (pClump == NULL)
                return false;

            RwFrame *pNewFrame = _rwFrameCloneAndLinkClones(RpClumpGetFrame(pClump));
            RwFrameAddChild(pRootFrame, pNewFrame);
            RpClumpForAllAtomics(pClump, ClumpAtomicCloneAndAttach, pRootClump);

            RpClumpDestroy(pClump);
        }

        pModelInfo->SetClump(pRootClump);
    }
    else
    {
        if (!RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
            return false;

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(pModelInfo);
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        }

        pClump = RpClumpStreamRead(pStream);

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(NULL);
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        }

        if (pClump)
        {
            pModelInfo->SetClump(pClump);

            // model 508, the Journey in vehicles.ide (model ids stay numbers for now)
            if (index == 508)
                ((CVehicleModelInfo *)pModelInfo)->SetNumberOfDoors(2);
        }
        else
            return false;
    }

    return true;
}

bool CFileLoader::StartLoadClumpFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    bool rt;
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        if (bIsVehicle)
            CVehicleModelInfo::UseCommonVehicleTexDicationary();

        rt = RpClumpGtaStreamRead1(pStream);

        if (bIsVehicle)
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

        return rt;
    }

    return false;
}

bool CFileLoader::FinishLoadClumpFile(RwStream *pStream, uint32 index)
{
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;
    RpClump *pClump;

    if (bIsVehicle)
        CVehicleModelInfo::UseCommonVehicleTexDicationary();

    pClump = RpClumpGtaStreamRead2(pStream);

    if (bIsVehicle)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    if (pClump)
    {
        CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
        pModel->SetClump(pClump);
        return true;
    }

    return false;
}

// iCollType below: the version of a collision file's record, from its tag
enum
{
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
    COLLTYPE4,
};

bool CFileLoader::LoadCollisionFile(uint8 *pBuffer, uint32 size, uint8 level)
{
    ColTag tag;
    CBaseModelInfo *pModel = NULL;
    char colModelName[24];
    int32 index;
    int32 iCollType;

    while (size > 8)  // a ColTag (the tag and the record's size)
    {
        memcpy(&tag, pBuffer, sizeof(ColTag));
        pBuffer += sizeof(ColTag);
        size -= sizeof(ColTag);

        switch (*(uint32 *)tag.tag)
        {
        case COL_FILE_TAG_COLL:
            iCollType = COLLTYPE1;
            break;
        case COL_FILE_TAG_COL2:
            iCollType = COLLTYPE2;
            break;
        case COL_FILE_TAG_COL3:
            iCollType = COLLTYPE3;
            break;
        case COL_FILE_TAG_COL4:
            iCollType = COLLTYPE4;
            break;
        default:
            return true;
        }

        // after the tag: the model's name (22 bytes) and its index (a uint16), 24 bytes the tag's size counts
        memcpy(colModelName, pBuffer, COL_FILE_NAME_LENGTH);
        // libGTASA's DWARF has `uint16 index16` here (line 680, no location; Android's `uint16 index16 = *(uint16
        // *)(pBuffer + 22); pBuffer += 24;`, row 680:20) and leaves `index` (648) unused. PC's bytes rule it out
        // (RV): PC steps pBuffer by 22 and 2 around a movzx into an int and compares signed (jge); index16 gives a
        // 16-bit unsigned compare
        pBuffer += COL_FILE_NAME_LENGTH;
        index = *(uint16 *)pBuffer;
        pBuffer += 2;
        size -= COL_FILE_HEADER_SIZE;

        if (index < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
            pModel =
                CModelInfo::GetModelInfo(colModelName, CColStore::GetFirstModel(level), CColStore::GetLastModel(level));

        if (pModel)
        {
            if (pModel->DoesItOwnTheColModel())
            {
                CColModel *pColModel;
                if (!pModel->HasColModel())
                {
                    pColModel = new CColModel;
                    pModel->SetColModel(pColModel, true);
                }
                else
                    pColModel = &pModel->GetColModel();

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(pBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                case COLLTYPE4:
                    LoadCollisionModelVer4(pBuffer, tag.size - COL_FILE_HEADER_SIZE, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);

                if (pModel->GetModelType() == MI_TYPE_ATOMIC)
                    CPlantMgr::SetPlantFriendlyFlagInAtomicMI((CAtomicModelInfo *)pModel);
            }
        }

        pBuffer += tag.size - COL_FILE_HEADER_SIZE;
        size -= tag.size - COL_FILE_HEADER_SIZE;
    }

    return true;
}

void CFileLoader::LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox)
{
    boundingBox.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    boundingBox.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMax = *(CVector *)p;
}

// Android's static free function: as a static nothing takes the address of, cl passes cCol in ecx, as the original
// does. Android's early `return 0;` and `+ 1` on the return differ; the if around the loop matches
static uint32 GetNumOfShadTriangleVerts(const CCollisionData &cCol)
{
    uint32 nCompressedEntries = 0;

    if (cCol.m_nNoOfShadTriangles != 0)
    {
        for (int32 i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;
    }

    return nCompressedEntries;
}

// a pointer in a col file's model structure (CColModelFile): PC's 32-bit offset from the record's start. The ports
// (#4421) read it as the 32-bit value it is, as Android's arm64 build does
#define COLFILE_PTR(T) UInt32

void CFileLoader::LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(CollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        COLFILE_PTR(uint16) m_pShadEdges;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 92, "PC's col files have 92-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedShadVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(CollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 88, "PC's col files have 88-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedShadVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        CColModelFile() {}
    };

    static_assert(sizeof(CColModelFile) == 76, "PC's col files have 76-byte models");
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_pShadTriangleArray = NULL;

    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName)
{
    // the file's sphere, box and triangle records, declared here as libGTASA's DWARF has them (FileLoader.cpp:1425-1451)
    typedef struct
    {
        float radius;
        CVector centre;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColSphere;

    typedef struct
    {
        CVector min;
        CVector max;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColBox;

    typedef struct
    {
        int32 indices[3];
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColTriangle;

    int32 i;
    int32 index;
    int32 numDodgyTris = 0;  // numDodgyTris, numDodgyTris2 unused: libGTASA's DWARF (1455, 1456, const 0)
    int32 numDodgyTris2 = 0;

    // as in LoadBoundingBox
    colModel.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    colModel.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMax = *(CVector *)p;
    p += sizeof(CVector);

    CCollisionData *pColData = new CCollisionData;
    colModel.m_pColData = pColData;

    pColData->m_nNoOfSpheres = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfSpheres > 0)
    {
        pColData->m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(pColData->m_nNoOfSpheres * sizeof(CColSphere), 0);

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            FileColSphere *pSphere = (FileColSphere *)p;
            pColData->m_pSphereArray[i].Set(pSphere->radius, pSphere->centre, pSphere->surfaceType, pSphere->pieceType,
                                            pSphere->lighting);
            p += sizeof(FileColSphere);
        }
    }
    else
    {
        pColData->m_pSphereArray = NULL;
    }

    pColData->m_nNoOfLines = *(int32 *)p;
    p += sizeof(int32);
    // the lines (two CVectors each) are skipped: the game keeps none
    if (pColData->m_nNoOfLines > 0)
    {
        for (i = 0; i < pColData->m_nNoOfLines; i++)
            p += 2 * sizeof(CVector);
    }
    else
    {
        pColData->m_pLineArray = NULL;
    }
    pColData->m_nNoOfLines = 0;
    pColData->m_pLineArray = NULL;

    pColData->m_nNoOfBoxes = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfBoxes > 0)
    {
        pColData->m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(pColData->m_nNoOfBoxes * sizeof(CColBox), 0);

        for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        {
            FileColBox *pBox = (FileColBox *)p;
            pColData->m_pBoxArray[i].Set(pBox->min, pBox->max, pBox->surfaceType, pBox->pieceType, pBox->lighting);
            p += sizeof(FileColBox);
        }
    }
    else
    {
        pColData->m_pBoxArray = NULL;
    }

    int32 nNoOfTriangleVectors = *(int32 *)p;
    p += sizeof(int32);
    if (nNoOfTriangleVectors > 0)
    {
        pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)CMemoryMgr::Malloc(nNoOfTriangleVectors * sizeof(CompressedVector), 0);

        for (i = 0; i < nNoOfTriangleVectors; i++)
        {
            CompressTranslationVector(pColData->m_pTriCompressedVectorArray[i], *(CVector *)p);
            p += sizeof(CVector);
        }
    }
    else
    {
        pColData->m_pTriCompressedVectorArray = NULL;
    }

    pColData->m_nNoOfTriangles = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfTriangles > 0)
    {
        pColData->m_pTriangleArray =
            (CColTriangle *)CMemoryMgr::Malloc(pColData->m_nNoOfTriangles * sizeof(CColTriangle), 0);

        index = 0;
        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            FileColTriangle *pTri = (FileColTriangle *)p;
            pColData->m_pTriangleArray[index].Set(pTri->indices[0], pTri->indices[1], pTri->indices[2],
                                                  pTri->surfaceType, pTri->lighting);
            index++;
            p += sizeof(FileColTriangle);
        }
        pColData->m_nNoOfTriangles = index;
    }
    else
    {
        pColData->m_pTriangleArray = NULL;
    }

    pColData->m_hasShadowTris = false;
    pColData->m_pShadTriangleArray = NULL;
    pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    if (pColData->m_nNoOfSpheres != 0 || pColData->m_nNoOfBoxes != 0 || pColData->m_nNoOfTriangles != 0)
        colModel.m_hasCollisionVolumes = true;
}

CEntity *CFileLoader::LoadObjectInstance(const char *pLine)
{
    char name[21];
    CFileObjectInstance objectInstance;

    sscanf(pLine, "%d %20s %d %f %f %f %f %f %f %f %d", &objectInstance.instanceIndex, name,
           &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy, &objectInstance.posz,
           &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw,
           &objectInstance.lodIndex);

    return LoadObjectInstance(&objectInstance, name);
}

void CFileLoader::LoadCarGenerator(CFileCarGenerator *pFileCarGen, int32 level)
{
    Int32 indexNew = CTheCarGenerators::CreateCarGenerator(
        pFileCarGen->m_x, pFileCarGen->m_y, pFileCarGen->m_z, RADTODEG(pFileCarGen->m_r), pFileCarGen->m_modelID,
        pFileCarGen->m_col1, pFileCarGen->m_col2, pFileCarGen->m_flagVal & 1, pFileCarGen->m_alarmChance,
        pFileCarGen->m_lockedChance, pFileCarGen->m_minDelay, pFileCarGen->m_maxDelay, level,
        pFileCarGen->m_flagVal & 2);

    if (indexNew >= 0)
    {
        CCarGenerator *p_cargen = CTheCarGenerators::GetCarGenerator(indexNew);
        p_cargen->SwitchOn();
    }
}

CEntity *CFileLoader::LoadObjectInstance(CFileObjectInstance *pObject, const char *pName)
{
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(pObject->instanceIndex);

    if (pModel == NULL)
        return NULL;

    CEntity *pEntity;

    if (pModel->IsDynamic())
    {
        pEntity = new CDummyObject;
#ifdef PLATFORM_PSP
        if (!pEntity)
            return NULL;
#endif
        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);
        if (CGlass::IsObjectGlass(pEntity) && !CGlass::GlassObjectKeepsOwnModel(pEntity))
            pEntity->m_nFlags.bIsVisible = false;
    }
    else
    {
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated())
            pEntity = new CAnimatedBuilding;
        else
            pEntity = new CBuilding;
#ifdef PLATFORM_PSP
        if (!pEntity)
            return NULL;
#endif

        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);

        if (pModel->GetDontCastShadowsOn())
            pEntity->m_nFlags.bDontCastShadowsOn = true;
        if (pModel->GetLodDistanceUnscaled() < 2.0f)
            pEntity->m_nFlags.bIsVisible = false;
    }

    if (CMaths::Abs(pObject->quatx) > 0.05f || CMaths::Abs(pObject->quaty) > 0.05f ||
        ((pObject->aaf.flags & CFileObjectInstance::FLAG_FULLMATRIX) && pObject->quatx != 0.0f &&
         pObject->quaty != 0.0f))
    {
        pObject->quatx = -pObject->quatx;
        pObject->quaty = -pObject->quaty;
        pObject->quatz = -pObject->quatz;
        pEntity->AllocateStaticMatrix();
        pEntity->GetMatrix().SetRotate(CQuaternion(pObject->quatx, pObject->quaty, pObject->quatz, pObject->quatw));
    }
    else
    {
        if (pObject->quatz < 0.0f)
            pEntity->SetHeading(2.0f * CMaths::ACos(pObject->quatw));
        else
            pEntity->SetHeading(-2.0f * CMaths::ACos(pObject->quatw));
    }

    pEntity->SetPosition(pObject->posx, pObject->posy, pObject->posz);

    if (pObject->aaf.flags & CFileObjectInstance::FLAG_UNDERWATER)
        pEntity->m_nFlags.bUnderwater = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNEL)
        pEntity->m_nFlags.bTunnel = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNELTRANSITION)
        pEntity->m_nFlags.bTunnelTransition = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_LOWPRIORITY)
        pEntity->SetIsUnimportantStream(true);

    pEntity->SetAreaCode(pObject->aaf.areacode);
    pEntity->SetLodIndex(pObject->lodIndex);
#ifdef PLATFORM_PSP
    // hide_wires: an overhead wire or cable is placed hidden, so it's neither streamed in nor drawn (streaming.cpp
    // and Renderer.cpp go by bIsVisible)
    if (pspIsWireModel(pObject->instanceIndex))
        pEntity->m_nFlags.bIsVisible = false;
#endif

    if (pObject->instanceIndex == MI_TRAINCROSSING)
    {
        pEntity->GetMatrix();
        pEntity->AllocateStaticMatrix();
        CObject::SetMatrixForTrainCrossing(&pEntity->GetMatrix(), PI * 0.43f);
    }

    if (CModelInfo::GetModelInfo(pEntity->GetModelIndex())->HasColModel())
    {
        CColModel &colModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        if (!colModel.m_hasCollisionVolumes)
            pEntity->SetUsesCollision(false);
        else if (colModel.GetLevel() != 0)
            CColStore::GetBoundingBox(colModel.GetLevel()) += pEntity->GetBoundRect();

        if (pEntity->GetPosition().z + pModel->GetBoundingBox().GetBoundBoxMin().z < 0.0f)
            pEntity->m_nFlags.bUnderwater = true;
    }

    return pEntity;
}
