#include <new>
#include <string.h>
#include "entryexits.h"
// copies-only: the original's run has CPlaceable::SetHeading's copy (43e0c0) right after entryexits.h's (CEntryExit::
// GetCentre, 43e090) and ahead of Vector2D.h's precompiled ones (CVector2D(), 43e0e0), so this unit read Placeable.h
// here, not later through Camera.h (#4475, op)
#include "../Core/Placeable.h"
#include "gamelogic.h"
#include "garages.h"
#include "script.h"
#include "shopping.h"
#include "../Animation/CutsceneMgr.h"
#include "../Audio/audiozones.h"
#include "../Clothes/clothes.h"
#include "../Collision/ColStore.h"
#include "../Buildings/IplStore.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pad.h"
#include "../Core/Entity.h"
#include "../Core/PtrList.h"
#include "../Peds/PedIntelligence.h"
#include "../Core/QuadTree.h"
#include "../Core/TimeCycle.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../FrontEnd/hud.h"
#include "../Interiors/InteriorManager.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Maths/matrix.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/rubbish.h"
#include "../Task/Task.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskGoTo.h"

// Maths.h's DEGTORAD: its parentheses are what GenerateAmbientPeds needs (#1735). AddOne's prot conversion goes
// through it too: libGTASA's rows 548:25, 1355:24, 1363:29 and 1509:44 put the multiply and the divide in one column
// (was written out, `x * PI / 180.0f`)
#include "../Task/TaskSecondary.h"
#include "../Text/text.h"
#include "../Task/TaskSeekEntity.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Vehicles/handlingMgr.h"
#include "replay.h"
#include "../Renderer/specialfx.h"
#include "../Core/Renderer.h"

// PC_Scratch
#include "../win/osw.h"



// The numbers left bare in this file (#4452): the marker cone's yellow, as RGBA literals, and the static camera
// offsets' first values (named in place); PC_Scratch's 64 has its comment

// libGTASA's definition order (its .bss), with gpEntryExitCycle at its place there, ahead of GotoNextEntryExit (:780).
// The original's .bss follows from it (rule BSS-Z, real cl 13 boxes, #4475): under /Yu a unit lays out its uninitialised
// statics in reverse order of first use, then the ones defined with an initialiser, in definition order. This unit
// parses entryexits.h itself (build.ENTRYEXITS_PCH_UNITS), and the accessors in its class use ms_exitEnterState,
// ms_bDisabled and ms_entryExitStackPosn first. The five initialised definitions are fitted: they're the one set that
// gives the original's .bss with this order (96a720-96a7dc, then gpEntryExitCycle at 96a7e0)
CEntryExit *CEntryExit::ms_spawnPoint;
CEntity *CEntryExit::ms_pDoor;
bool CEntryExit::ms_bWarping;
CQuadTreeNode *CEntryExitManager::mp_QuadTree = NULL;
CEntryExit *CEntryExitManager::mp_Active = NULL;
CEntryExitPool *CEntryExitManager::mp_poolEntryExits = NULL;
CEntity *CEntryExitManager::ms_visibleEntityList[ENTRYEXIT_MAX_VISIBLE_ENTITIES];
int32 CEntryExitManager::ms_numVisibleEntities = 0;
int32 CEntryExitManager::ms_oldAreaCode;
int32 CEntryExitManager::ms_exitEnterState;
bool CEntryExitManager::ms_bDisabled;
bool CEntryExitManager::ms_bBurglaryHousesEnabled;
CEntryExit *CEntryExitManager::ms_entryExitStack[ENTRYEXIT_STACK_SIZE];
int32 CEntryExitManager::ms_entryExitStackPosn;

void CEntryExitManager::Init()
{
    CRect worldBB(-WORLD_HALF_SIZE, -WORLD_HALF_SIZE, WORLD_HALF_SIZE,
                  WORLD_HALF_SIZE);

    mp_QuadTree = new CQuadTreeNode(worldBB, ENTRYEXIT_QUADTREE_DEPTH);

    ms_exitEnterState = EE_DOING_NOTHING;
    ms_bDisabled = false;
    ms_entryExitStackPosn = 0;
    ms_bBurglaryHousesEnabled = false;

    mp_poolEntryExits = new CEntryExitPool(NUM_ENTRY_EXITS, "Entry Exits");
    mp_poolEntryExits->SetCanDealWithNoMemory(true);
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only
void CEntryExitManager::Shutdown()
{
    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE)
        {
            mp_QuadTree->DeleteItem(pEE);
        }
    }

    delete mp_poolEntryExits;
    mp_poolEntryExits = NULL;

    delete mp_QuadTree;
    mp_QuadTree = NULL;

    ms_entryExitStackPosn = 0;
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only, and its loop padding is three nops where cl has lea ecx, [ecx]
void CEntryExitManager::ShutdownForRestart()
{
    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE)
        {
            pEE->flags |= EEFLAG_ENABLED;
            if (pEE->flags & EEFLAG_DELETE_AFTER_USE)
                DeleteOne(i);
        }
    }

    EnableBurglaryHouses(false);

    if (mp_Active)
    {
        ResetAreaCodeForVisibleObjects();
        ms_exitEnterState = EE_DOING_NOTHING;
        mp_Active = NULL;
    }
    ms_bDisabled = false;

    ms_entryExitStackPosn = 0;
}

void CEntryExitManager::Update()
{
    bool bDisabled = CCutsceneMgr::IsCutsceneProcessing() || CPad::GetPad(0)->IsDisabled() ||
                     CGameLogic::IsCoopGameGoingOn() || CReplay::Mode == REPLAY_MODE_PLAYBACK || ms_bDisabled;

    if (ms_exitEnterState == EE_DOING_NOTHING)
    {
        CPtrListSingleLink Found;
        CRect rect(TheCamera.GetPosition() + ENTRYEXIT_MARKER_AHEAD_DIST * TheCamera.GetMatrix().GetForward(),
                   ENTRYEXIT_MARKER_SEARCH_RANGE);

        mp_QuadTree->GetAllMatching(rect, Found);

        CPtrNode *pLinkNode = Found.GetHeadPtr();
        CEntryExit *pEntryExit;
        bool bInEntryExit;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
            if ((pEntryExit->flags & EEFLAG_ENABLED) && ((pEntryExit->pLink && pEntryExit->areacode == CGame::currArea) ||
                                                 (pEntryExit->pLink == NULL && pEntryExit->areacode != CGame::currArea)))
            {
                CVector posn;
                pEntryExit->rect.GetCentre(posn.x, posn.y);
                posn.z = pEntryExit->pz;

                if (TheCamera.IsSphereVisible(posn, ENTRYEXIT_MARKER_VISIBLE_RADIUS) && !bDisabled &&
                    CClock::GetIsTimeInRange(pEntryExit->openTime, pEntryExit->shutTime))
                {
                    CVector camToEE = posn - TheCamera.GetPosition();
                    camToEE.z = 0.0f;
                    if (camToEE.MagnitudeSqr() < ENTRYEXIT_MARKER_RANGE * ENTRYEXIT_MARKER_RANGE)
                    {
                        posn.z += ENTRYEXIT_MARKER_Z_OFFSET;
                        C3dMarkers::PlaceMarkerCone((u_native)pEntryExit, posn, ENTRYEXIT_MARKER_SIZE, 255, 255, 0, 255,
                                                    ENTRYEXIT_MARKER_PERIOD, ENTRYEXIT_MARKER_PULSE_FRACTION,
                                                    ENTRYEXIT_MARKER_ROTATE_RATE, 0);
                    }
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }
    }

    CPed *pPlayerPed = FindPlayerPed();

    if (mp_Active)
    {
        if (mp_Active->TransitionFinished(pPlayerPed))
            mp_Active = NULL;
    }
    else
    {
        CPtrListSingleLink Found;
        CVector Pos3D;

        if (pPlayerPed->m_nPedFlags.bInVehicle)
            Pos3D = pPlayerPed->m_pMyVehicle->GetPosition();
        else
            Pos3D = pPlayerPed->GetPosition();

        mp_QuadTree->GetAllMatching(CVector2D(Pos3D), Found);

        CPtrNode *pLinkNode = Found.GetHeadPtr();
        CEntryExit *pEntryExit;
        bool bInEntryExit = false;

        while (pLinkNode)
        {
            pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
            if (pEntryExit->IsInArea(Pos3D) && (pEntryExit->flags & EEFLAG_ENABLED))
            {
                bInEntryExit = true;
                if (!bDisabled && pEntryExit->TransitionStarted(pPlayerPed))
                {
                    mp_Active = pEntryExit;
                    break;
                }
            }
            pLinkNode = pLinkNode->GetNextPtr();
        }

        if (!bInEntryExit)
        {
            // the rows can't tell whether this if/else's arms were braced (sel)
            if (ms_exitEnterState == EE_JUST_ENTERED)
                ms_exitEnterState = EE_JUST_ENTERED2;
            else
                ms_exitEnterState = EE_DOING_NOTHING;
        }
    }
}

void CEntryExitManager::SetEnabledByName(const char *p_cName, bool enabled)
{
    SetEntryExitFlag(p_cName, EEFLAG_ENABLED, enabled);
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only (docs/symptoms/2026-11-06-2348-pool-flag-reads-have-two-register-orders.md)
void CEntryExitManager::SetEntryExitFlag(const char *pName, uint32 flag, bool bSet)
{
    int32 iSize = mp_poolEntryExits->GetSize();

    for (int32 i = 0; i < iSize; i++)
    {
        if (!mp_poolEntryExits->GetIsFree(i))
        {
            CEntryExit *p_newEntryExit = mp_poolEntryExits->GetSlot(i);

            if (strnicmp(p_newEntryExit->cTitle, pName, ENTRYEXIT_TITLE_LENGTH) == 0)
            {
                if (bSet)
                    p_newEntryExit->flags |= flag;
                else
                    p_newEntryExit->flags &= ~flag;
            }
        }
    }
}

void CEntryExitManager::SetEnabled(int32 index, bool enabled)
{
    SetEntryExitFlagWithIndex(index, EEFLAG_ENABLED, enabled);
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only.
void CEntryExitManager::SetEntryExitFlagWithIndex(const int32 index, uint32 flag, bool bSet)
{
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3464).
    // contradicted: libGTASA's DWARF inlines CPool::GetSlot straight into this function (call_line
    // 473, Android's mp_poolEntryExits->GetSlot(index)) with no GetEntryExit frame. The call is here because it is
    // what makes cl emit GetEntryExit's out-of-line copy (43ef00, called from script11) in this object
    CEntryExit *p_newEntryExit = GetEntryExit(index);

    if (bSet)
        p_newEntryExit->flags |= flag;
    else
        p_newEntryExit->flags &= ~flag;
}

int32 CEntryExitManager::AddOne(float px, float py, float pz, float prot, float wx, float wy, float wz, float spawnx,
                                float spawny, float spawnz, float spawnrot, int32 areacode, int32 flags, int32 extracol,
                                int32 openTime, int32 shutTime, Int32 ArgNumRandomPedsToCreate, const char *p_cTitle)
{
    int i;

    CEntryExit *p_newEntryExit = mp_poolEntryExits->New();

    // A fix of PC's own (#4427, the wiki's Fixes page). PC returned 0 here, a valid index, when the pool was full, as
    // Android does. CEntity::CreateEffects tests for -1, so each refused add (burglary houses' doors streaming in, up
    // to 200 times in 95 game minutes of play) went on with entry 0, LSPD's front door, and switched it off if the
    // entry it links to (the station's inside) was off. The game's scripts switch both sides by name, so that never
    // happened in play; with only the inside switched off, the next refusal left the front door closed, in saves too.
    // A full pool gives no index now, and the callers skip their work on -1
    if (p_newEntryExit == NULL)
        return -1;

    if (flags & EEFLAG_BURGLARY_HOUSE)
    {
        openTime = 0;
        shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    }

    if (flags & EEFLAG_RANDOMLY_CLOSED)
    {
        if (CGeneral::GetRandomTrueFalse())
        {
            openTime = 0;
            shutTime = 0;
        }
    }

    if (ms_bBurglaryHousesEnabled || !(flags & EEFLAG_BURGLARY_HOUSE))
        flags |= EEFLAG_ENABLED;

    p_newEntryExit->rect.left = px - wx * 0.5f;
    p_newEntryExit->rect.bottom = py - wy * 0.5f;
    p_newEntryExit->rect.right = px + wx * 0.5f;
    p_newEntryExit->rect.top = py + wy * 0.5f;
    p_newEntryExit->pz = pz + ENTRYEXIT_RAISE_Z;
    p_newEntryExit->prot = DEGTORAD(prot);
    p_newEntryExit->spawnx = spawnx;
    p_newEntryExit->spawny = spawny;
    p_newEntryExit->spawnz = spawnz + ENTRYEXIT_RAISE_Z;
    p_newEntryExit->spawnrot = spawnrot;
    p_newEntryExit->areacode = areacode;
    p_newEntryExit->extracol = extracol;
    p_newEntryExit->openTime = openTime;
    p_newEntryExit->shutTime = shutTime;
    p_newEntryExit->flags = flags;
    p_newEntryExit->pLink = NULL;

    p_newEntryExit->NumRandomPedsToCreate = ArgNumRandomPedsToCreate;

    if (p_cTitle)
    {
        strncpy(p_newEntryExit->cTitle, p_cTitle, ENTRYEXIT_TITLE_LENGTH);
    }
    else
    {
        p_newEntryExit->cTitle[0] = '\0';
    }

    CVector vecRotated[2];
    vecRotated[0].x = wx * -0.5f;
    vecRotated[0].y = wy * -0.5f;
    vecRotated[0].z = 0.0f;
    vecRotated[1].x = wx * 0.5f;
    vecRotated[1].y = wy * 0.5f;
    vecRotated[1].z = 0.0f;

    CMatrix mat;
    mat.SetRotateZ(prot);

    for (i = 0; i < 2; i++)
    {
        vecRotated[i] = mat * vecRotated[i];
        vecRotated[i].x += px;
        vecRotated[i].y += py;
    }

    CRect actualDim;

    if (vecRotated[0].x < vecRotated[1].x)
    {
        actualDim.left = vecRotated[0].x;
        actualDim.right = vecRotated[1].x;
    }
    else
    {
        actualDim.left = vecRotated[1].x;
        actualDim.right = vecRotated[0].x;
    }

    if (vecRotated[0].y < vecRotated[1].y)
    {
        actualDim.bottom = vecRotated[0].y;
        actualDim.top = vecRotated[1].y;
    }
    else
    {
        actualDim.bottom = vecRotated[1].y;
        actualDim.top = vecRotated[0].y;
    }

    mp_QuadTree->AddItem(p_newEntryExit, actualDim);

    if (p_newEntryExit->flags & EEFLAG_LINK_TO_PAIR)
        LinkEntryExit(p_newEntryExit);

    return mp_poolEntryExits->GetJustIndex(p_newEntryExit);
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only
void CEntryExitManager::DeleteOne(int32 index)
{
    if (mp_poolEntryExits->GetIsFree(index))
        return;

    CEntryExit *pEntryExit = mp_poolEntryExits->GetSlot(index);

    mp_QuadTree->DeleteItem(pEntryExit);
    mp_poolEntryExits->Delete(pEntryExit);
}

int32 CEntryExitManager::GetEntryExitIndex(const char *pName, uint8 flagsSet, uint8 flagsClear)
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & flagsSet) == flagsSet && (pEE->flags & flagsClear) == 0 &&
            strnicmp(pEE->cTitle, pName, ENTRYEXIT_TITLE_LENGTH) == 0)
            return i;
    }

    return -1;
}

void CEntryExitManager::LinkEntryExit(CEntryExit *pEntryExit)
{
    int32 index = GetEntryExitIndex(pEntryExit->cTitle, EEFLAG_ENABLED, EEFLAG_LINK_TO_PAIR);
    CEntryExit *pOtherEE;

    if (index != -1)
    {
        pOtherEE = mp_poolEntryExits->GetSlot(index);
        pEntryExit->pLink = pOtherEE;

        if (pOtherEE->pLink == NULL)
            pOtherEE->pLink = pEntryExit;

        pOtherEE->openTime = 0;
        pOtherEE->shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    }
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only, and its loop padding is three nops where cl has lea ecx, [ecx]
void CEntryExitManager::PostEntryExitsCreation()
{
    int32 i = mp_poolEntryExits->GetSize();

    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & EEFLAG_LINK_TO_PAIR) && pEE->pLink == NULL)
            LinkEntryExit(pEE);
    }
}

void CEntryExitManager::GotoEntryExit(CEntryExit *pEE)
{
    static CEntryExit gDummyEE;

    if (mp_Active != NULL)
        return;

    ms_entryExitStackPosn = 0;

    CVector posn = FindPlayerCoors(0);
    CEntryExit::ms_spawnPoint = pEE;
    CEntryExit::ms_pDoor = NULL;
    CEntryExit::ms_bWarping = true;

    gDummyEE.areacode = CGame::currArea;
    gDummyEE.spawnx = posn.x;
    gDummyEE.spawny = posn.y;
    gDummyEE.spawnz = posn.z;

    gDummyEE.extracol = 0;
    strncpy(gDummyEE.cTitle, pEE->cTitle, ENTRYEXIT_TITLE_LENGTH - 1);
    gDummyEE.flags = EEFLAG_ENABLED | EEFLAG_SKIP_WALK_IN;
    if (pEE->flags & EEFLAG_SHOP)
        gDummyEE.flags |= EEFLAG_LEAVE_SHOP;

    pEE->pLink = &gDummyEE;
    gDummyEE.pLink = pEE;

    mp_Active = &gDummyEE;
}

void CEntryExitManager::GotoEntryExitVC(const char *pName)
{
    int32 index = GetEntryExitIndex(pName, 0, EEFLAG_LINK_TO_PAIR);

    if (index != -1)
    {
        GotoEntryExit(mp_poolEntryExits->GetSlot(index));
    }
}

// initialised as the .bss needs (fitted, see the definitions at the top)
static CEntryExit *gpEntryExitCycle = NULL;

void CEntryExitManager::GotoNextEntryExit()
{
    CEntryExit *pNext;
    int32 index;

    if (gpEntryExitCycle == NULL)
        index = 0;
    else
        index = mp_poolEntryExits->GetJustIndex(gpEntryExitCycle);

    do
    {
        index++;
        if (index == mp_poolEntryExits->GetSize())
            index = 0;
        pNext = mp_poolEntryExits->GetSlot(index);
    } while (pNext == NULL || !(pNext->flags & EEFLAG_LINK_TO_PAIR) || pNext->pLink == NULL);

    GotoEntryExit(pNext->pLink);

    gpEntryExitCycle = pNext;
}

void CEntryExitManager::GotoPreviousEntryExit()
{
    CEntryExit *pNext;
    int32 index;

    if (gpEntryExitCycle == NULL)
        index = 0;
    else
        index = mp_poolEntryExits->GetJustIndex(gpEntryExitCycle);

    do
    {
        index--;
        if (index == -1)
            index = mp_poolEntryExits->GetSize() - 1;
        pNext = mp_poolEntryExits->GetSlot(index);
    } while (pNext == NULL || !(pNext->flags & EEFLAG_LINK_TO_PAIR) || pNext->pLink == NULL);

    GotoEntryExit(pNext->pLink);

    gpEntryExitCycle = pNext;
}

bool CEntryExitManager::WeAreInInteriorTransition()
{
    if (ms_exitEnterState != EE_DOING_NOTHING)
        return true;
    return false;
}

void CEntryExitManager::AddEntryExitToStack(CEntryExit *pEE)
{
    CEntryExit *pSpawnEE = pEE;
    if (pEE->pLink)
        pSpawnEE = pEE->pLink;

    if (ms_entryExitStackPosn > 0 && ms_entryExitStack[ms_entryExitStackPosn - 1] == pSpawnEE)
    {
        ms_entryExitStackPosn--;
    }
    else if (pSpawnEE->areacode == AREA_MAIN_MAP)
    {
        ms_entryExitStackPosn = 0;
    }
    else
    {
        // A fix of PC's own write past an array (#4427, GTA_FIXES: the wiki's Fixes page). The stack has
        // ENTRYEXIT_STACK_SIZE (4) places and PC pushes with no test, so a fifth entry wrote ms_bBurglaryHousesEnabled
        // and the ones after it ms_oldAreaCode and ms_visibleEntityList (.bss from 0x96a730). Through doors it never
        // gets past 2 (Caligula's upper floor, a safehouse's wardrobe), but an interior left without a door, a restart
        // or SET_CHAR_AREA_VISIBLE 0 (a teleport) leaves its entry behind, and each such trip adds one. Here a fifth
        // isn't pushed and the oldest 4 stay. The door out to the main map then doesn't find its entry on top and
        // empties the stack, as from any depth; dropping the oldest instead would pop the newest there and leave the
        // older ones on the main map
        if (ms_entryExitStackPosn >= ENTRYEXIT_STACK_SIZE)
            return;
        ms_entryExitStack[ms_entryExitStackPosn++] = pEE;
    }
}

void CEntryExitManager::GetPositionRelativeToOutsideWorld(CVector &posn)
{
    int32 i = ms_entryExitStackPosn;
    while (i--)
        ms_entryExitStack[i]->GetPositionRelativeToOutsideWorld(posn);
}

// Equivalent: the original has this one read of the flags as [base + index] the other way round, in the SIB byte only
void CEntryExitManager::EnableBurglaryHouses(bool bEnable)
{
    ms_bBurglaryHousesEnabled = bEnable;

    int32 i = mp_poolEntryExits->GetSize();
    while (i--)
    {
        CEntryExit *pEE = mp_poolEntryExits->GetSlot(i);
        if (pEE && (pEE->flags & EEFLAG_BURGLARY_HOUSE))
        {
            if (bEnable)
                pEE->flags |= EEFLAG_ENABLED;
            else
                pEE->flags &= ~EEFLAG_ENABLED;
        }
    }
}

bool CEntryExit::IsInArea(const CVector &posn)
{
    if (prot == 0.0f)
    {
        if (rect.IsInside(CVector2D(posn)) && CMaths::Abs(posn.z - pz) < ENTRYEXIT_AREA_HEIGHT)
            return true;
    }
    else
    {
        CVector centre(rect.left + (rect.right - rect.left) * 0.5f, rect.bottom + (rect.top - rect.bottom) * 0.5f,
                       0.0f);
        CVector relpos = posn - centre;
        CMatrix mat;

        mat.SetRotateZ(prot);

        relpos = mat * relpos;
        relpos += centre;

        if (rect.IsInside(CVector2D(relpos)) && CMaths::Abs(posn.z - pz) < ENTRYEXIT_AREA_HEIGHT)
            return true;
    }

    return false;
}

bool CEntryExit::TransitionStarted(CPed *pPed)
{
    if (!(flags & EEFLAG_ENABLED) || CEntryExitManager::ms_exitEnterState != EE_DOING_NOTHING ||
        !CClock::GetIsTimeInRange(openTime, shutTime))
        return false;

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVehicle *pVehicle = pPed->m_pMyVehicle;

        if ((pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR &&
             pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE) ||
            (pVehicle->pHandling->mFlags & MF_IS_BIG))
            return false;

        if (!(flags & EEFLAG_CARS_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
            return false;

        if (!(flags & EEFLAG_BIKES_ALLOWED) && pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
            return false;
    }
    else if (flags & EEFLAG_VEHICLES_ONLY)
        return false;

    if (pLink)
    {
        ms_spawnPoint = pLink;
        pLink->pLink = this;
    }
    else
        ms_spawnPoint = this;

    const CVector posn((rect.left + rect.right) * 0.5f, (rect.bottom + rect.top) * 0.5f, pz);
    const CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CVector vec = spawn - posn;

    if (!((CPlayerPed *)pPed)->CanPlayerStartMission())
        return false;

    flags |= EEFLAG_IN_USE;
    ms_pDoor = NULL;
    pPed->m_nPedFlags.bCanExitCar = false;

    if (!(flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) && !pPed->m_nPedFlags.bInVehicle)
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
        else
            ms_bWarping = false;

        vec.Normalise();

        static float fUp = 1.0f;
        static float fInfront = 1.0f;
        static float fBehind = 3.0f;
        CVector Source;
        CVector LookAt;

        CEntity *pDoor = CEntryExitManager::FindNearestDoor(*this, ENTRYEXIT_DOOR_RANGE);

        if (pDoor)
        {
            CTask *pTask = new CTaskComplexGotoDoorAndOpen((CObject *)pDoor);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            ms_pDoor = pDoor;

            vec = pDoor->GetPosition() - posn;
            vec.z = 0.0f;
            vec.Normalise();
        }
        else if (!ms_bWarping)
        {
            CTask *pTask = new CTaskComplexGotoDoorAndOpen(posn, vec * ENTRYEXIT_WALK_IN_DIST + posn);
            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
            pPed->GetPedIntelligence()->AddEvent(event, false);
        }
        else
        {
            flags |= EEFLAG_SKIP_WALK_IN;
            return true;
        }

        Source = posn - vec * fBehind;
        Source.z += fUp;
        LookAt = posn + vec * fInfront;

        TheCamera.SetCamPositionForFixedMode(Source, CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(LookAt, CCamera::TRANS_JUMP_CUT, 1);
    }
    else
    {
        if (vec.Magnitude() > ENTRYEXIT_WARP_DIST)
            ms_bWarping = true;
    }

    CPad::GetPad(0)->DisableControlsPedCode();

    if (!pPed->m_nPedFlags.bInVehicle)
    {
        CTask *pTask = new CTaskSimpleUninterruptable();
        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
        pPed->GetPedIntelligence()->AddEvent(event, false);
    }

    return true;
}

bool CEntryExit::TransitionFinished(CPed *pPed)
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    CEntity *pHoldEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldEntity)
        pHoldEntity->SetAreaCode(ms_spawnPoint->areacode);

    if ((flags & (EEFLAG_SKIP_WALK_IN | EEFLAG_NO_TELEPORT)) || pPed->m_nPedFlags.bInVehicle)
    {
        switch (CEntryExitManager::ms_exitEnterState)
        {
        case EE_DOING_NOTHING:
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(ENTRYEXIT_QUICK_FADE_TIME, CCamera::FADE_OUT);
            CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup)
            {
                CEvent *pEventAreaCode = new CEventLeaderEntryExit(pPed);
                CEventGroupEvent eventGroupEvent(pPed, pEventAreaCode);
                const bool bAccepted = pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }

            CEntryExit *pNameEE = GetEntryExitToDisplayNameOf();
            if (pNameEE)
                CHud::SetZoneName(TheText.Get(pNameEE->cTitle), true);
            return false;
        }
        case EE_CAMERA_FADE:
            if (TheCamera.GetFading())
                return false;
            CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
            return false;
        default:
            CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;
            CEntryExitManager::ms_numVisibleEntities = 0;
            break;
        }
    }
    else
    {
        CColStore::AddCollisionNeededAtPosn(spawn);
        CIplStore::AddIplsNeededAtPosn(spawn);

        if (ms_bWarping)
        {
            CRenderer::SetIsLoadingPriority(false);
            CStreaming::AddModelsToRequestList(spawn, STRFLAG_LOADSCENE);
            ms_spawnPoint->RequestObjectsInFrustum();
            ThePaths.SetPathsNeededAtPosition(spawn);
        }

        switch (CEntryExitManager::ms_exitEnterState)
        {
        case EE_DOING_NOTHING:
        {
            CEntryExitManager::SetAreaCodeForVisibleObjects();
            CEntryExitManager::ms_exitEnterState = EE_ENTERING;
            CGame::currArea = (eVisibleArea)ms_spawnPoint->areacode;

            CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
            if (pPedGroup)
            {
                CEvent *pEventAreaCode = new CEventLeaderEntryExit(pPed);
                CEventGroupEvent eventGroupEvent(pPed, pEventAreaCode);
                const bool bAccepted = pPedGroup->GetGroupIntelligence()->AddEvent(eventGroupEvent);
            }
            return false;
        }
        case EE_ENTERING:
        {
            if (pPed->GetPedIntelligence()->GetTaskPrimary() == NULL ||
                pPed->GetPedIntelligence()->GetTaskPrimary()->GetTaskType() !=
                    CTaskTypes::TASK_COMPLEX_GOTO_DOOR_AND_OPEN)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(ENTRYEXIT_FADE_TIME, CCamera::FADE_OUT);
                CEntryExitManager::ms_exitEnterState = EE_CAMERA_FADE;
            }

            CEntryExit *pNameEE = GetEntryExitToDisplayNameOf();
            if (pNameEE)
                CHud::SetZoneName(TheText.Get(pNameEE->cTitle), true);
            return false;
        }
        case EE_CAMERA_FADE:
            if (TheCamera.GetFading())
                return false;
            CEntryExitManager::ms_exitEnterState = EE_JUST_ENTERED;
            break;
        default:
            break;
        }
    }

    pPed->SetAreaCode(CGame::currArea);
    if (pPed->m_pMyVehicle && pPed->m_nPedFlags.bInVehicle)
        pPed->m_pMyVehicle->SetAreaCode(CGame::currArea);

    if (CGame::currArea == AREA_MAIN_MAP)
        pPed->m_pLastEntryExit = NULL;
    else
        pPed->m_pLastEntryExit = this;

    CEntryExitManager::AddEntryExitToStack(this);

    pPed->m_nPedFlags.bCanExitCar = true;
    CPad::GetPad(0)->EnableControlsPedCode();

    CClothes::RebuildPlayerIfNeeded((CPlayerPed *)pPed);

    if (flags & EEFLAG_NO_TELEPORT)
    {
        ms_spawnPoint->flags &= ~EEFLAG_IN_USE;
        return true;
    }

    TheCamera.SetPosition(spawn);
    TheCamera.RestoreWithJumpCut();
    CAudioZones::Update(true, spawn);
    CWaterLevel::FindNearestWaterAndItsFlow();
    CGarages::CloseHideOutGaragesBeforeSave();
    CEntryExitManager::ResetAreaCodeForVisibleObjects();

    g_interiorMan.SetEntryExitPtr(this);

    CPopulation::RemoveAllRandomPeds();
    RequestAmbientPeds();

    CStreaming::LoadAllRequestedModels(false);

    CTimer::Suspend();

    if (CGame::currArea == AREA_MAIN_MAP)
    {
        float farClip = CTimeCycle::FindFarClipForCoors(spawn);
        RwCameraSetFarClipPlane(TheCamera, farClip);
    }

    ms_spawnPoint->RequestObjectsInFrustum();
    CStreaming::LoadScene(spawn);

    CStreaming::LoadAllRequestedModels(false);
    GenerateAmbientPeds(spawn);

    if (g_interiorMan.Update())
    {
        CStreaming::SetLoadVehiclesInLoadScene(false);
        CStreaming::LoadScene(spawn);
        CStreaming::SetLoadVehiclesInLoadScene(true);
    }

    CTimer::Resume();

    CStreaming::ClearFlagForAll(STRFLAG_LOADSCENE);

    if (ms_spawnPoint->extracol <= 0)
        CTimeCycle::StopExtraColour(false);
    else
        CTimeCycle::StartExtraColour(ms_spawnPoint->extracol - 1, false);

    CRubbish::SetVisibility(ms_spawnPoint->flags & EEFLAG_RUBBISH_VISIBLE);

    if (pPed->m_nPedFlags.bInVehicle)
    {
        CVector vehicleSpawn = spawn;
        CVehicle *pVehicle = pPed->m_pMyVehicle;

        vehicleSpawn.z -= ENTRYEXIT_RAISE_Z;
        vehicleSpawn.z += pVehicle->GetHeightAboveRoad();

        pVehicle->Teleport(vehicleSpawn, false);
        pVehicle->SetHeading(DEGTORAD(ms_spawnPoint->spawnrot));
    }
    else
    {
        ms_spawnPoint->FindValidTeleportPoint(spawn);

        pPed->Teleport(spawn, false);
        pPed->m_fCurrentHeading = DEGTORAD(ms_spawnPoint->spawnrot);
        pPed->m_fDesiredHeading = pPed->m_fCurrentHeading;
        pPed->SetHeading(pPed->m_fCurrentHeading);
    }

    TheCamera.Fade(ENTRYEXIT_FADE_TIME, CCamera::FADE_IN);

    CTheScripts::ClearSpaceForMissionEntity(pPed->GetPosition(), pPed);

    if (ms_spawnPoint->flags & EEFLAG_LEAVE_SHOP)
    {
        CShopping::RemoveLoadedShop();
    }
    else if (ms_spawnPoint->flags & EEFLAG_SHOP)
    {
        CShopping::LoadShop(cTitle);

        if (pLink)
            SetFlag(EEFLAG_LEAVE_SHOP);
    }

    CPopulation::ManageAllPopulation();

    CTheScripts::Process();

    if (ms_spawnPoint->flags & EEFLAG_WARP_GANG)
        WarpGangWithPlayer(pPed);

    ProcessStealableObjects(pPed);

    ms_spawnPoint->flags &= ~EEFLAG_IN_USE;

    if (ms_spawnPoint->flags & EEFLAG_DELETE_AFTER_USE)
    {
        int32 index = CEntryExitManager::mp_poolEntryExits->GetJustIndex(ms_spawnPoint);
        CEntryExitManager::DeleteOne(index);
    }

    ((CTaskComplexFacial *)pPed->GetPedIntelligence()->GetTaskSecondaryFacialComplex())->StopAll();

    CGame::TidyUpMemory(true, true);

    return true;
}

CEntryExit *CEntryExit::GetEntryExitToDisplayNameOf()
{
    if (ms_spawnPoint->areacode && cTitle[0])
    {
        if (areacode == AREA_MAIN_MAP)
            return this;

        if (CEntryExitManager::ms_entryExitStackPosn > 1 &&
            CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 1] == ms_spawnPoint)
            return CEntryExitManager::ms_entryExitStack[CEntryExitManager::ms_entryExitStackPosn - 2];

        return this;
    }

    return NULL;
}

void CEntryExit::RequestObjectsInFrustum()
{
    CVector spawn(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);
    CRenderer::RequestObjectsInDirection(spawn, spawnrot, STRFLAG_LOADSCENE);
}

void CEntryExit::RequestAmbientPeds()
{
    if (CGame::currArea == AREA_MAIN_MAP)
    {
        CStreaming::RemoveDodgyPedsFromRandomSlots();
        return;
    }

    if (!stricmp("bar1", cTitle))
    {
        Int32 Array[8] = {12, 56, 93, 101, 20, 22, 58, 60};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!stricmp("strip2", cTitle))
    {
        Int32 Array[8] = {256, 257, -1, -1, -1, -1, -1, -1};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!stricmp("LAstrip", cTitle))
    {
        Int32 Array[8] = {87, 244, 246, -1, -1, -1, -1, -1};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!stricmp("MAFCAS", cTitle))
    {
        Int32 Array[8] = {9, 40, 59, 98, 56, 82, 95, 14};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }

    if (!stricmp("TRICAS", cTitle))
    {
        Int32 Array[8] = {12, 20, 38, 43, 94, 91, 58, 83};
        CStreaming::StreamPedsIntoRandomSlots(Array);
    }
}

void CEntryExit::GenerateAmbientPeds(const CVector &spawn)
{
    CPopulation::bInPoliceStation = false;
    if (CGame::currArea == AREA_MAIN_MAP)
    {
        CPopulation::NumberOfPedsInUseInterior = 0;
        CPopulation::CreateWaitingCoppers(spawn, DEGTORAD(ms_spawnPoint->spawnrot));
    }
    else
    {
        if (!stricmp("POLICE1", cTitle) || !stricmp("POLICE2", cTitle) || !stricmp("POLICE3", cTitle) ||
            !stricmp("POLICE4", cTitle))
            CPopulation::bInPoliceStation = true;

        Int32 PedsToSpawn = ENTRYEXIT_DEFAULT_PEDS_TO_SPAWN;

        if (pLink)
            PedsToSpawn = pLink->NumRandomPedsToCreate;
        else
            PedsToSpawn = NumRandomPedsToCreate;

        CPopulation::NumberOfPedsInUseInterior = PedsToSpawn;
        CPopulation::PopulateInterior(PedsToSpawn, spawn);
    }
}

void CEntryExit::ProcessStealableObjects(CPed *pPed)
{
    CEntity *pHoldEntity = pPed->GetEntityThatThisPedIsHolding();
    if (pHoldEntity && pHoldEntity->GetIsTypeObject())
    {
        if (((CObject *)pHoldEntity)->m_nObjectFlags.bIsStealable)
        {
            if (((CObject *)pHoldEntity)->ObjectCreatedBy != MISSION_OBJECT &&
                ((CObject *)pHoldEntity)->ObjectCreatedBy != MISSION_BRAIN_OBJECT)
            {
                if (ms_spawnPoint->areacode == AREA_MAIN_MAP)
                {
                    g_interiorMan.SetStealableObjectStolen(pHoldEntity, true);
                }
                else
                {
                    if (g_interiorMan.FindStealableObjectId(pHoldEntity) != -1)
                    {
                        g_interiorMan.SetStealableObjectStolen(pHoldEntity, false);
                    }
                }
            }

            pHoldEntity->SetAreaCode(ms_spawnPoint->areacode);
        }
    }
}

void CEntryExit::GetPositionRelativeToOutsideWorld(CVector &posn)
{
    CEntryExit *pSpawnEE = this;
    CVector centre;
    GetCentre(centre);
    if (pLink)
        pSpawnEE = pLink;

    if (pSpawnEE->areacode)
    {
        posn += centre;
        posn -= CVector(pSpawnEE->spawnx, pSpawnEE->spawny, pSpawnEE->spawnz);
    }
}

// the i-th of eight angles round a circle, as all four of FindValidTeleportPoint's Cos and Sin calls take it. Its own
// parentheses keep cl from folding the constants into PI / 4 (#746)
// real name unknown: named from its use in CEntryExit::FindValidTeleportPoint (was UNK_MACRO_43EAF0)
#define EIGHTH_TURN_ANGLE(i) (((i) * PI * 2.0f) / 8.0f)

bool IsTeleportPointValid(const CVector &initPosn, const CVector &posn)
{
    if (!CWorld::TestSphereAgainstWorld(posn, ENTRYEXIT_TELEPORT_TEST_RADIUS, NULL, true, true, true, true, true,
                                        false) &&
        CWorld::GetIsLineOfSightClear(initPosn, posn, true, true, false, true, true, false, false))
        return true;
    return false;
}

void CEntryExit::FindValidTeleportPoint(CVector &posn)
{
    posn = CVector(ms_spawnPoint->spawnx, ms_spawnPoint->spawny, ms_spawnPoint->spawnz);

    if (!CWorld::TestSphereAgainstWorld(posn, ENTRYEXIT_TELEPORT_TEST_RADIUS, NULL, true, true, true, true, true,
                                        false))
        return;

    for (int32 i = 0; i < ENTRYEXIT_TELEPORT_NUM_ANGLES; i++)
    {
        float x = CMaths::Cos(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_NEAR_RING;
        float y = CMaths::Sin(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_NEAR_RING;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn))
        {
            posn = newPosn;
            return;
        }
    }

    for (int32 i = 0; i < ENTRYEXIT_TELEPORT_NUM_ANGLES; i++)
    {
        float x = CMaths::Cos(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_FAR_RING;
        float y = CMaths::Sin(EIGHTH_TURN_ANGLE(i)) * ENTRYEXIT_TELEPORT_FAR_RING;
        CVector newPosn = posn;

        newPosn.x += x;
        newPosn.y += y;
        if (IsTeleportPointValid(posn, newPosn) == true)
        {
            posn = newPosn;
            return;
        }
    }
}

void CEntryExit::WarpGangWithPlayer(CPed *pPed)
{
    CPlayerPedData *pPlayerData = pPed->GetPlayerData();
    CPedGroup *pGroup = &CPedGroups::ms_groups[pPlayerData->m_PlayerGroup];
    CPedGroupMembership *pGroupMembership = pGroup->GetGroupMembership();

    if (!CPedGroups::ms_activeGroups[pPlayerData->m_PlayerGroup])
        return;

    if (!pGroupMembership->IsLeader(pPed))
        return;

    CVector posn;
    CVector2D vOffset;
    int iOffset = 0;

    for (int32 i = 0; i < CPedGroupMembership::LEADER; i++)
    {
        CPed *pMember = pGroupMembership->GetMember(i);

        if (pMember && pMember != pPed && iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
        {
            vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
            posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
            iOffset++;

            bool bCanWarp = false;
            if (IsTeleportPointValid(pPed->GetPosition(), posn))
            {
                bCanWarp = true;
            }
            else if (iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
            {
                vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
                posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
                iOffset++;
                if (IsTeleportPointValid(pPed->GetPosition(), posn))
                {
                    bCanWarp = true;
                }
                else if (iOffset < CFollowLeaderOffSets::MAX_NUM_OFFSETS)
                {
                    vOffset = CTaskComplexFollowLeaderInFormation::ms_offsets.GetOffSet(iOffset);
                    posn = pPed->GetPosition() + CVector(vOffset.x, vOffset.y, 0.0f);
                    iOffset++;
                    if (IsTeleportPointValid(pPed->GetPosition(), posn))
                        bCanWarp = true;
                }
            }

            if (!bCanWarp)
                break;
            else
            {
                CVector vDir;
                vDir.FromSubtract(pPed->GetPosition(), pMember->GetPosition());
                vDir.z = 0.0f;
                vDir.Normalise();
                float fDesiredHeading = CGeneral::GetRadianAngleBetweenPoints(vDir.x, vDir.y, 0.0f, 0.0f);
                fDesiredHeading = CGeneral::LimitRadianAngle(fDesiredHeading);

                pMember->Teleport(posn, false);
                pMember->GetPedIntelligence()->FlushImmediately(false);
                pMember->m_fCurrentHeading = fDesiredHeading;
                pMember->m_fDesiredHeading = fDesiredHeading;
                pMember->SetHeading(fDesiredHeading);
                pMember->SetAreaCode(pPed->GetAreaCode());
                pMember->m_pLastEntryExit = pPed->m_pLastEntryExit;
            }
        }
    }
}

int32 CEntryExitManager::FindNearestEntryExit(const CVector2D &pos, float range, int32 areaLeaving)
{
    CPtrListSingleLink Found;
    const CRect bb(pos, range);
    CVector2D diff, enexpos;
    float fDistance = range * 2.0f;
    float fNewDist;

    mp_QuadTree->GetAllMatching(bb, Found);

    CPtrNode *pLinkNode = Found.GetHeadPtr();
    CEntryExit *pEntryExit;
    CEntryExit *pClosest = NULL;

    while (pLinkNode)
    {
        pEntryExit = (CEntryExit *)pLinkNode->GetPtr();
        pLinkNode = pLinkNode->GetNextPtr();

        int32 areaCode = pEntryExit->areacode;
        if (pEntryExit->pLink)
            areaCode = pEntryExit->pLink->areacode;

        if (areaCode == areaLeaving)
            continue;

        pEntryExit->rect.GetCentre(enexpos.x, enexpos.y);
        diff = pos - enexpos;
        fNewDist = diff.Magnitude();

        if (fNewDist < fDistance)
        {
            pClosest = pEntryExit;
            fDistance = fNewDist;
        }
    }

    if (pClosest)
        return mp_poolEntryExits->GetJustIndex(pClosest);
    return -1;
}

CEntity *CEntryExitManager::FindNearestDoor(const CEntryExit &entryExit, float range)
{
    CEntity *pNearEntities[ENTRYEXIT_DOOR_SEARCH_SIZE];
    CEntity *pResult = NULL;
    int16 numNearEntities;
    float nearestDist = range;

    CVector centre;
    entryExit.rect.GetCentre(centre.x, centre.y);
    centre.z = entryExit.pz;

    CWorld::FindObjectsInRange(centre, range, false, &numNearEntities, ENTRYEXIT_DOOR_SEARCH_SIZE, pNearEntities, false,
                               false, false, true, false);

    while (numNearEntities--)
    {
        CEntity *pEntity = pNearEntities[numNearEntities];

        if (((CPhysical *)pEntity)->m_nPhysicalFlags.bDoorPhysics)
        {
            CVector diff = centre - pEntity->GetPosition();
            float distance = diff.Magnitude();

            if (distance < nearestDist)
            {
                pResult = pEntity;
                nearestDist = distance;
            }
        }
    }

    return pResult;
}

void CEntryExitManager::SetAreaCodeForVisibleObjects()
{
    // 256 bytes in on PC (c8e1c8), where Android's text has &PC_Scratch[256]
    CEntity **pSprEntities = (CEntity **)&PC_Scratch[64];
    int32 num = CRenderer::GetObjectsInFrustum(pSprEntities, ENTRYEXIT_VISIBLE_OBJECTS_RANGE, NULL);
    CEntity *pPlayer = FindPlayerPed();

    ms_numVisibleEntities = 0;
    while (num-- && ms_numVisibleEntities < ENTRYEXIT_MAX_VISIBLE_ENTITIES)
    {
        if ((*pSprEntities)->GetAreaCode() == CGame::currArea && *pSprEntities != pPlayer)
        {
            ms_visibleEntityList[ms_numVisibleEntities++] = *pSprEntities;
            (*pSprEntities)->SetAreaCode(AREA_EVERYWHERE);
        }
        pSprEntities++;
    }

    ms_oldAreaCode = CGame::currArea;
}

// Equivalent: the original's loop padding is a 3-byte lea esp, [esp] where cl has 7 bytes, and it has junk after its ret
void CEntryExitManager::ResetAreaCodeForVisibleObjects()
{
    while (ms_numVisibleEntities--)
        ms_visibleEntityList[ms_numVisibleEntities]->SetAreaCode(ms_oldAreaCode);
}

