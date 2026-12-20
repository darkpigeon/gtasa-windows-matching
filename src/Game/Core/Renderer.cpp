#include "Renderer.h"
#include "Camera.h"
#include "Clock.h"
#include "Entity.h"
#include "Game.h"
#include "General.h"
#include "Physical.h"
#include "PtrList.h"
#include "Sector.h"
#include "TimeCycle.h"
#include "World.h"
#include "player.h"
#include <rwcore.h>
#include <rpworld.h>
#include "../Maths/Maths.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Renderer/PostEffects.h"
#include "../Renderer/glass.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/specialfx.h"
#include "../Renderer/pointlights.h"
#include "../Renderer/worldscan.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/lights.h"
#include "../RwStuff/setup.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"
#include "ModelIds.h"
#include "../Control/replay.h"

// Renderer.cpp.h
struct EntityInfo
{
    CEntity *pEntity;
    float dist;
};

// PC_Scratch
#include "../win/osw.h"

// PC_Scratch holds ConstructPtrList's five lists, then the two LOD lists
#define LOD_RENDER_LIST_START 3
#define LOD_DONT_RENDER_LIST_START 1024
// PC's model fades over a fixed distance, where Android's has a setting. The name is ours.
#define LOD_FADE_LENGTH 20.0f
// A LOD sector's lower edge in world units. The original's line table has its int subtraction, conversion and multiply
// at one column, a macro's, with the `+ 100.0f` after it at a column of its own. Name ours, not the original's
// (unconfirmed).
#define LOD_SECTOR_TO_WORLD(n) (((n) - 15) * 200.0f)
// WORLD_TO_SECTOR and WORLD_TO_LOD_SECTOR, the frustum triangles' conversions, are in World.h.
// The frustum scans' points (Android has the literals): 0 is the camera, 1 to 4 the far plane's corners (top left, top
// right, bottom right, bottom left), 5, 6, 9 and 10 the same corners at SECTOR_SCAN_DIST, and 7, 8, 11 and 12 those
// at a fifth of the width and height (ScanWorld works them out, nothing reads them). frustumTri is the polygon
// CWorldScan::ScanWorld fills, given with its number of points: the camera and two or four corners.
#define NUM_FRUSTUM_POINTS 13  // real name unknown
// how far the sector scans reach: ScanWorld's near scan (its LOD sector scan covers the whole far plane), and the far
// clip RequestObjectsInFrustum and GetObjectsInFrustum set
#define SECTOR_SCAN_DIST 300.0f  // real name unknown
// ConstructPtrList's lists in PC_Scratch: the sector's buildings, the repeat sector's objects, vehicles and peds, and
// the sector's dummies
#define NUM_SCAN_LISTS 5  // real name unknown
// RequestObjectsInDirection's heading conversion is Maths.h's RADTODEG: libGTASA's row 2467:34 puts the multiply and
// the divide in one column, and the + 180.0f at a column of its own (was `heading * 180.0f / PI`)

CVector CRenderer::ms_vecCameraPosition;
static CEntity **gpEntityList;
bool CRenderer::ms_bInTheSky;
bool CRenderer::m_loadingPriority;
float CRenderer::ms_fCameraHeading;
float CRenderer::ms_fFarClipPlane;
int32 CRenderer::ms_nNoOfVisibleEntities;
int32 CRenderer::ms_nNoOfVisibleLods;
int32 CRenderer::ms_nNoOfInVisibleEntities;
int32 CRenderer::ms_nNoOfVisibleSuperLods;
CEntity *CRenderer::ms_aVisibleEntityPtrs[MAX_VISIBLE_ENTITY_PTRS];
CEntity *CRenderer::ms_aVisibleLodPtrs[MAX_VISIBLE_LOD_PTRS];
CEntity *CRenderer::ms_aVisibleSuperLodPtrs[MAX_VISIBLE_SUPERLOD_PTRS];
CEntity *CRenderer::ms_aInVisibleEntityPtrs[MAX_INVISIBLE_ENTITY_PTRS];
CEntity *CRenderer::m_pFirstPersonVehicle;
EntityInfo *CRenderer::ms_pLodRenderList;
EntityInfo *CRenderer::ms_pLodDontRenderList;
// Set when the camera hardly moved since the last ScanWorld, and read by nothing here (the name is ours)
static bool gbCameraStill;
#if defined(PLATFORM_PSP)
static float pspCamFwdX;
static float pspCamFwdY = 1.0f;
#endif
static int32 gStreamingFlags;
bool CRenderer::ms_bRenderOutsideTunnels;
bool CRenderer::ms_bRenderTunnels;
float CRenderer::ms_lodDistScale = 1.2f;
float CRenderer::ms_lowLodDistScale = 1.0f;
// the low LOD scale's range, as heights and a scale, which aren't folded so are variables
static float gfLowLodScaleMinHeight = 80.0f;
static float gfLowLodScaleMaxHeight = 250.0f;
static float gfLowLodScaleMax = 2.2f;
static float gfLodZShift = -100.0f;
// a const in .rdata, as 1.0f minus it isn't folded (the DWARF's name, Renderer.cpp:1018)
static const float TEST_BASE_LIGHTING_VAL = 0.05f;

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Renderer.cpp has 45 of their 48 values as literals too, and no name is
// known for them, so they stay numbers (#4452).

void CRenderer::Init()
{
}

void CRenderer::Shutdown()
{
}

void CRenderer::ConstructRenderList()
{
    Int32 TunnelAttrFlags = CCullZones::FindTunnelAttributesForCoors(TheCamera.GetPosition());

    ms_bRenderTunnels = (TunnelAttrFlags & (ATTRZONE_TUNNEL | ATTRZONE_TUNNELTRANSITION)) != 0;
    ms_bRenderOutsideTunnels = (TunnelAttrFlags & ATTRZONE_TUNNELTRANSITION) || !(TunnelAttrFlags & ATTRZONE_TUNNEL);

    ms_lowLodDistScale = 1.0f;
    ms_bInTheSky = false;

    // Fix from SilentPatch (MIT, by Silent): with a remote-controlled vehicle (Supply Lines' plane, the RC cars) the
    // camera follows it, not CJ, but the main map test for the camera height's LOD distance scale and the in-the-sky
    // test were CJ's: CJ's area and height, and FindPlayerVehicle without the remote vehicle. With CJ outside the main
    // map the scale stayed 1, so LODs were drawn from too near; the remote vehicle is taken in his place
    CEntity *pPlayer = FindPlayerPed();
    if (CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle)
        pPlayer = CWorld::Players[CWorld::PlayerInFocus].pRemoteVehicle;
    if (pPlayer && pPlayer->GetAreaCode() == AREA_MAIN_MAP)
    {
        float groundHeight = TheCamera.CalculateGroundHeight(0);
        float buildingHeight = TheCamera.CalculateGroundHeight(2);
        if (pPlayer->GetPosition().z - groundHeight > 50.0f && pPlayer->GetPosition().z - buildingHeight > 10.0f &&
            FindPlayerVehicle(-1, true))
            ms_bInTheSky = true;

        float height = TheCamera.GetPosition().z;

        if (height > gfLowLodScaleMinHeight)
        {
            float ratio = (height - gfLowLodScaleMinHeight) / (gfLowLodScaleMaxHeight - gfLowLodScaleMinHeight);
            if (ratio > 1.0f)
                ratio = 1.0f;

            ms_lowLodDistScale = ratio * (gfLowLodScaleMax - 1.0f) + 1.0f;
        }
    }

    ms_lowLodDistScale = CTimeCycle::GetLODMultiplier() * ms_lowLodDistScale;

    CMirrors::BeforeConstructRenderList();

    COcclusion::ProcessBeforeRendering();

    ms_nNoOfVisibleEntities = 0;
    ms_nNoOfVisibleLods = 0;
    ms_nNoOfInVisibleEntities = 0;

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fCameraHeading = TheCamera.GetHeading();
    ms_fFarClipPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);

    ResetLodRenderLists();

    ScanWorld();

    ProcessLodRenderLists();

    CStreaming::StartRenderEntities();
}

void CRenderer::PreRender()
{
    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
        ms_aVisibleLodPtrs[i]->PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
        ms_aVisibleEntityPtrs[i]->PreRender();

    for (int32 i = 0; i < ms_nNoOfVisibleSuperLods; i++)
        ms_aVisibleSuperLodPtrs[i]->PreRender();

    for (int32 i = 0; i < ms_nNoOfInVisibleEntities; i++)
        ms_aInVisibleEntityPtrs[i]->PreRender();

    CLink<CVisibilityPlugins::AlphaObjectInfo> *pLink;

    for (pLink = CVisibilityPlugins::GetAlphaList().GetFirst()->GetNext();
         pLink != CVisibilityPlugins::GetAlphaList().GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity *)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity *)pLink->item.pObj)->PreRender();
        }
    }

    for (pLink = CVisibilityPlugins::GetAlphaUnderwaterList().GetFirst()->GetNext();
         pLink != CVisibilityPlugins::GetAlphaUnderwaterList().GetLast(); pLink = pLink->GetNext())
    {
        if (pLink->item.RenderFn == CVisibilityPlugins::RenderEntity)
        {
            ((CEntity *)pLink->item.pObj)->m_nFlags.bOffscreen = false;
            ((CEntity *)pLink->item.pObj)->PreRender();
        }
    }

    CHeli::SpecialHeliPreRender();
    CShadows::RenderExtraPlayerShadows();
}

void CRenderer::RenderRoads()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    DeActivateDirectional();
    SetAmbientColours();

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeBuilding() &&
            ((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetWetRoadReflection())
            RenderOneRoad(pEntity);
    }
}

void CRenderer::RenderFadingInEntities()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    DeActivateDirectional();
    SetAmbientColours();

    CVisibilityPlugins::RenderFadingEntities();
}

void CRenderer::RenderFadingInUnderwaterEntities()
{
    DeActivateDirectional();
    SetAmbientColours();

    CVisibilityPlugins::RenderFadingUnderwaterEntities();
}

void CRenderer::RenderEverythingBarRoads()
{
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    // a stricter alpha test outdoors, and a looser one below with the micro uzi (one-off references, no names known)
    if (CGame::currArea == AREA_MAIN_MAP)
        RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)140);

    for (int32 i = 0; i < ms_nNoOfVisibleEntities; i++)
    {
        CEntity *pEntity = ms_aVisibleEntityPtrs[i];
        if (pEntity->GetIsTypeBuilding() &&
            ((CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex()))->GetWetRoadReflection())
            continue;

        if (pEntity->GetIsTypeVehicle() ||
            (pEntity->GetIsTypePed() &&
             CVisibilityPlugins::GetClumpAlpha((RpClump *)pEntity->GetRwObject()) != 255))
        {
            // Android assigns bUnderwater from the flag. The optimiser threads the test below only through constant stores
            // (`retarget known` from each one), and a copy of the flag leaves that path unthreaded with bUnderwater in a
            // stack slot, which the original hasn't, so the original stores only constants
            bool bUnderwater = false;
            if (pEntity->GetIsTypeVehicle())
            {
                if (((CVehicle *)pEntity)->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
                {
                    // not from the wheel camera, from first person looking to the side, or while the boat is faded
                    if (!(TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_WHEELCAM ||
                          (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_1STPERSON &&
                           TheCamera.GetLookDirection() != LOOKING_FORWARD &&
                           TheCamera.GetLookDirection() != LOOKING_BEHIND) ||
                          CVisibilityPlugins::GetClumpAlpha((RpClump *)pEntity->GetRwObject()) != 255))
                        bUnderwater = true;
                }
                else if (((CPhysical *)pEntity)->m_nPhysicalFlags.bForceFullWaterCheck)
                    bUnderwater = true;
            }

            if (bUnderwater)
            {
                if (CVisibilityPlugins::InsertEntityIntoUnderwaterList(
                        pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                    continue;
            }
            else
            {
                if (CVisibilityPlugins::InsertEntityIntoSortedList(
                        pEntity, (ms_vecCameraPosition - pEntity->GetPosition()).Magnitude()))
                    continue;
            }
        }

        RenderOneNonRoad(pEntity);
    }

    float oldZShift = Scene.camera->zShift;
    RwCameraEndUpdate(Scene.camera);
    Scene.camera->zShift += gfLodZShift;
    RwCameraBeginUpdate(Scene.camera);

    for (int32 i = 0; i < ms_nNoOfVisibleLods; i++)
        RenderOneNonRoad(ms_aVisibleLodPtrs[i]);

    RwCameraEndUpdate(Scene.camera);
    Scene.camera->zShift = oldZShift;
    RwCameraBeginUpdate(Scene.camera);
}

void CRenderer::RenderFirstPersonVehicle()
{
    if (m_pFirstPersonVehicle)
    {
        bool bDontDrawWindows = false;
        CPlayerPed *pPlayer = CWorld::Players[0].pPed;
        if (pPlayer->GetWeapon()->GetWeaponType() == WEAPONTYPE_MICRO_UZI)
        {
            bDontDrawWindows = true;
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)80);
        }

        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

        RenderOneNonRoad(m_pFirstPersonVehicle);

        RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);

        if (bDontDrawWindows == true)
            RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    }
}

void CRenderer::RenderOneRoad(CEntity *pEntity)
{
    if (CPostEffects::IsVisionFXActive())
    {
        CPostEffects::FilterFX_StoreAndSetDayNightBalance();
        pEntity->Render();
        CPostEffects::FilterFX_RestoreDayNightBalance();
    }
    else
    {
        pEntity->Render();
    }
}

void CRenderer::RenderOneNonRoad(CEntity *pEntity)
{
    bool ResetColours;

    if (pEntity->GetIsTypePed() && ((CPed *)pEntity)->GetPedState() == PED_DRIVING)
        return;

    ResetColours = pEntity->SetupLighting();

    if (pEntity->GetIsTypeVehicle())
    {
        CVisibilityPlugins::SetupVehicleVariables((RpClump *)pEntity->GetRwObject());
        CVisibilityPlugins::InitAlphaAtomicList();
        CVehicle *pVehicle = (CVehicle *)pEntity;
        pVehicle->RenderDriverAndPassengers();
        pVehicle->SetupRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    }

    if (CPostEffects::IsVisionFXActive())
    {
        if (CPostEffects::m_bNightVision)
            CPostEffects::NightVisionSetLights();
        if (CPostEffects::m_bInfraredVision)
            CPostEffects::InfraredVisionSetLightsForDefaultObjects();
        CPostEffects::FilterFX_StoreAndSetDayNightBalance();
        pEntity->Render();
        CPostEffects::FilterFX_RestoreDayNightBalance();
    }
    else
    {
        pEntity->Render();
    }

    if (pEntity->GetIsTypeVehicle())
    {
        pEntity->m_nFlags.bImBeingRendered = true;
        CVisibilityPlugins::RenderAlphaAtomics();
        pEntity->m_nFlags.bImBeingRendered = false;
        ((CVehicle *)pEntity)->ResetAfterRender();
    }
    else if (!pEntity->m_nFlags.bBackfaceCulled)
    {
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);
    }

    pEntity->RemoveLighting(ResetColours);
}

bool CEntity::SetupLighting()
{
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        // libGTASA's rows put the call alone on LightMult's line (1028:24) and the product in the argument (1029:49)
        float LightMult = CPointLights::GenerateLightsAffectingObject(&GetPosition(), NULL, this);
        SetLightColoursForPedsCarsAndObjects(LightMult * 0.5f);
        return true;
    }
    return false;
}

void CEntity::RemoveLighting(bool reset)
{
    if (reset)
    {
        SetAmbientColours();
        DeActivateDirectional();
        CPointLights::RemoveLightsAffectingObject();
    }
}

bool CObject::SetupLighting()
{
    if (m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return true;
    }
    if (m_nFlags.bLightObject)
    {
        ActivateDirectional();
        return CRenderer::SetupVehiclePedLights(this);
    }
    return false;
}

void CObject::RemoveLighting(bool reset)
{
    if (reset)
    {
        CRenderer::RemoveVehiclePedLights(this, reset);
        SetAmbientColours();
        DeActivateDirectional();
    }
}

inline bool CRenderer::SetupVehiclePedLights(CPhysical *pEntity)
{
    float LightMult;

    CCarFXRenderer::SetFxEnvMapLightMult(1.0f);
    if (pEntity->m_nPhysicalFlags.bRenderScorched)
    {
        WorldReplaceNormalLightsWithScorched(Scene.world, 0.18f);
        return false;
    }
    else
    {
        CVector Temp = pEntity->GetPosition();
        pEntity->m_lightingFromPointLights = 0.0f;
        LightMult = CPointLights::GenerateLightsAffectingObject(&Temp, &pEntity->m_lightingFromPointLights, pEntity);
        LightMult = CMaths::MultNorm(LightMult, TEST_BASE_LIGHTING_VAL +
                                                    CMaths::MultNorm(pEntity->GetLightingFromCol(true),
                                                                     1.0f - TEST_BASE_LIGHTING_VAL));
    }

    CCarFXRenderer::SetFxEnvMapLightMult(LightMult);
    SetLightColoursForPedsCarsAndObjects(LightMult);
    return true;
}

void CRenderer::RemoveVehiclePedLights(CPhysical *pEntity, bool ResetColours)
{
    if (!pEntity->m_nPhysicalFlags.bRenderScorched)
        CPointLights::RemoveLightsAffectingObject();
}

bool CPed::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CPed::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

bool CVehicle::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CVehicle::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

bool CCutsceneObject::SetupLighting()
{
    ActivateDirectional();
    return CRenderer::SetupVehiclePedLights(this);
}

void CCutsceneObject::RemoveLighting(bool reset)
{
    CRenderer::RemoveVehiclePedLights(this, reset);
    SetAmbientColours();
    DeActivateDirectional();
}

float CalcNewDelta(RwV2d *pStartPoint, RwV2d *pEndPoint)
{
    return (pEndPoint->x - pStartPoint->x) / (pEndPoint->y - pStartPoint->y);
}

void LimitFrustumVector(CVector &vec, const CVector &origin, float minZ)
{
    float ratio = (minZ - origin.z) / (vec.z - origin.z);

    vec = origin + (vec - origin) * ratio;
}

// (tagacc, 2026-11-15) MATCHES with the gbCameraStill dot product written out as `(x + z) + y` (cl evaluates the
// bracketed pair first, z ahead of x by rank, then y), cast to float. Was FAKEMATCH #2661 (accepted, class B on
// #3296): PC-only code, and Steam goes
// against it: VC10 gives Steam's bytes from DotProduct's x, y, z text, and from this one only with the cast (the inline's
// float store and reload) and then still in this term order. Every other order or bracket placement differs.
// (cl2661, 2026-11-18) The logging compiler on DotProduct's text: oldCameraView's .y and .z are $62 and $61, the
// globals' first pool's last free numbers, so their products tie (8fb0) and keep y, z; the forward row's y, z and x are
// $1024, $1026 and $1027, the globals' overflow pool. With one data global fewer anywhere in the function (probes:
// `m_loadingPriority = false;` or `m_pFirstPersonVehicle = NULL;` left out, before or after the test) forward.y takes
// $63, z and x $1025 and $1026, and DotProduct sums z, x, y, the original's order; two fewer would too, three wouldn't.
// So the original's text has one or two fewer globals-class symbols with the same code. Constants and called functions
// aren't in that class (15.0f merged into 16.0f, ScanBigBuildingList into ScanSectorList: no change). Same count: farPlane
// and pFrame through TheCamera.m_pRwCamera, pVw through the operator, a CCamera &, CMatrix & or forward reference, the
// position by reference, a copy constructor in the view's store, the statics in one declaration, later or in the test's
// block; value locals for the position or forward row, and statics with constructor arguments, change the code.
// (steamdr, 2026-11-15) Steam's VC10 copy is 56b1d0 (by hand: the only close Steam function). VC10 compiles this text
// to it byte for byte, so Steam backs the text as it is; the DotProduct's term order left is cl 13's symbol numbering
// only, which VC10 doesn't share.
// (fresh3, 2026-11-15) The text now follows libGTASA's rows everywhere (line-diff: no hunk of ours alone, same code):
// pVw is `RwCameraGetViewWindow(TheCamera.m_pRwCamera)`, as row 1275's one column (a macro, W3) and the missing
// Camera.h row (no RwCamera * operator) show, and each frustumTri block with its ScanWorld call is in braces (one tab
// deeper, as lscan read). The gap is still only the gbCameraStill DotProduct's term order, which is PC-only code (no
// rows, no Android text), so nothing backs a form there. Exact requirement from the commute log: each product
// (mul TheCamera.forward.c oldCameraView.c) ranks 32a + 64b + 30h (a the camera member's number, b oldCameraView's), so
// in units of 32 ours has y 1024 + 2*62 = z 1026 + 2*61 > x 1027 + 2*48 and keeps y, z, x; the original's z, x, y
// needs b.y <= 49 < b.z (or a.x 28 above a.y). oldCameraView.x is 48 because the whole static is numbered in pass 1;
// its .y and .z are split later from the globals pool's free list (62, 61). Tried, no change: a reference or CVector
// local for the forward vector, the two old-camera stores turned round, the test as one assignment, the statics
// declared the other way round; TheCamera.GetForward() and `gbCameraStill = false; if (...) = true;` are far worse.
// (sched, 2026-11-15) Every code byte is the original's now: libGTASA's columns put each frustumTri line's whole
// right-hand side at one column (1362-1371, 1389-1398; GetObjectsInFrustum's 2641-2646 too), so the original used a
// macro there, and WORLD_TO_SECTOR/WORLD_TO_LOD_SECTOR in LOD_SECTOR_TO_WORLD's bracket style give the last block the
// 24 #615 nodes the scheduler regions below needed (single brackets: 52 bytes; double for 50 only: 22). Left: the
// gbCameraStill DotProduct's terms, z x y in the original and y z x here (+13f, +152, +160; the static's .bss lines
// follow from them), unchanged by the macros; swapped arguments, GetMatrix().GetForward() and a swapped subtraction
// don't turn them.
// (t34, 2026-11-13) Not a case for comparisons turned round over loops (missed-techniques T2): this function has no
// loop, and its only comparisons are gbCameraStill's two float tests, which already compile to the original's
// `fcomp; test ah, 5; jp` and `test ah, 41h; je`. The sector walks are CWorldScan::ScanWorld's. Unchanged.
// Everything matches up to the second CWorldScan::ScanWorld, whose three pushes the original schedules among the first
// few frustumTri stores, as it does before the first one. Here they stay after all ten, for the same statements.
// Also tried: parenthesis searches, valued-locals probes (no change), each block in its own scope with its own array, two
// arrays, * 0.005f, casts. Only extra IL nodes move the pushes: the product terms of the second block's first six lines in
// parentheses give 76 bytes, nested 3-6 deep 36, so the pushes follow the node count of those lines, not a natural form
// (solo47, 2026-11-14) The four `frustumPoints[n] = CVector(...)` lines are without the `*(CVector *)&` cast now, as
// libGTASA's columns have them (13 characters fewer ahead of the code); the same 147 bytes.
// (na13, 2026-11-12) Android's `frustumPoints[5] = CVector(...)` without the cast (any of the four) is the same code, and
// 1 to 5 stores to distinct globals after m_pFirstPersonVehicle leave the pushes after the seventh store (the original:
// the second). In a scratch copy of this function the pushes' place in the last block moved with statements well before
// the first call (the `*= 0.2f` lines, the copies of points 5, 6, 9 and 10), and not with 0 to 15 declarations ahead of
// the callback, so it isn't a symbol number (docs/symptoms/2026-11-12-1637)
// (rgn, 2026-11-13) The pushes' place is a scheduler region (symptom 2026-11-13-0353): the block from oldCameraPosn to
// the end is one block of 82+82+82+23 sched nodes, and the pushes can't issue before the last region, which starts at
// the second block's frustumTri[3].y here. The original's last region starts at frustumTri[0].y, so the block needs
// exactly 24 more nodes ahead of that point: 20 bracket pairs (each first-block line as `((p.x / 50.0f) + 60.0f)`) give
// 22 bytes, 22 give 15, 24 give the original's code throughout, but the extra temporaries' numbers turn two TheCamera
// operands round in the gbCameraStill test (+13f, +152). No natural source of 24 nodes found (Android's text has none).
// (rgn2, 2026-11-13) The 24 aren't in the four 300-unit lines' form: Android's plain assignment, the source through
// *(CVector *)&, built from its components, 300.0f * v, (v * 300.0f) / farPlane, * (1.0f / farPlane), a CVector(...)
// round the whole value, and Vector.h's operator*(v, f) written out (either operand order) or taking its vector by
// value all keep the 16 #615s these lines have. Nor in the 0.2f lines: points 7, 8, 11 and 12 copied through
// CVector(...) or *(CVector *)& change nothing, and built from the scaled members change the code (1112 bytes).
// (lscan, 2026-11-14) Android's line table: both frustumTri blocks and their CWorldScan::ScanWorld calls are one indent
// deeper than m_loadingPriority (frustumTri[0].x's `=` at column 19, the calls at 3), so each block is in braces of its
// own (no condition row). Braces round each block, with the function's array or one of its own: the same 147 bytes.
void CRenderer::ScanWorld()
{
    static CVector oldCameraPosn;
    static CVector oldCameraView;
    const RwV2d *pVw = RwCameraGetViewWindow(TheCamera.m_pRwCamera);
    float farPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);
    RwV3d frustumPoints[NUM_FRUSTUM_POINTS] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[5];
    RwFrame *pFrame = RwCameraGetFrame((RwCamera *)TheCamera);
    RwMatrix *pMatrix = RwFrameGetMatrix(pFrame);

    m_pFirstPersonVehicle = NULL;

    CVisibilityPlugins::InitAlphaEntityList();

    CWorld::AdvanceCurrentScanCode();

    if ((TheCamera.GetPosition() - oldCameraPosn).MagnitudeSqr() < 16.0f &&
        // Accepted as the original's (PC-only brackets, class B, #3296, maintainer 2026-11-20; was FAKEMATCH #2661).
        // DotProduct(TheCamera.m_cameraMatrix.GetForward(), oldCameraView) gives y, z, x; the original
        // has z, x, y
        (float)((TheCamera.m_cameraMatrix.GetForward().x * oldCameraView.x +
                 TheCamera.m_cameraMatrix.GetForward().z * oldCameraView.z) +
                TheCamera.m_cameraMatrix.GetForward().y * oldCameraView.y) > 0.98f)
        gbCameraStill = true;
    else
        gbCameraStill = false;

    oldCameraPosn = TheCamera.GetPosition();
    oldCameraView = TheCamera.m_cameraMatrix.GetForward();

#if defined(PLATFORM_PSP)
    pspCamFwdX = -CMaths::Sin(ms_fCameraHeading);
    pspCamFwdY = CMaths::Cos(ms_fCameraHeading);
    // Clamp near-sector scan radius to farPlane + 80 m (covers building bounding radii + 50 m streaming lookahead)
    // so lowered draw distances scan ~55% fewer sectors instead of always walking out to 300 m.
    float pspScanDist = CMaths::Min(SECTOR_SCAN_DIST, farPlane + 80.0f);
    float pspScanScale = pspScanDist / farPlane;
    frustumPoints[5] = CVector(frustumPoints[1]) * pspScanScale;
    frustumPoints[6] = CVector(frustumPoints[2]) * pspScanScale;
#else
    frustumPoints[5] = CVector(frustumPoints[1]) * SECTOR_SCAN_DIST / farPlane;
    frustumPoints[6] = CVector(frustumPoints[2]) * SECTOR_SCAN_DIST / farPlane;
#endif
    frustumPoints[7] = frustumPoints[5];
    frustumPoints[8] = frustumPoints[6];
    frustumPoints[7].x *= 0.2f;
    frustumPoints[8].x *= 0.2f;
    frustumPoints[7].y *= 0.2f;
    frustumPoints[8].y *= 0.2f;
#if defined(PLATFORM_PSP)
    frustumPoints[9] = CVector(frustumPoints[3]) * pspScanScale;
    frustumPoints[10] = CVector(frustumPoints[4]) * pspScanScale;
#else
    frustumPoints[9] = CVector(frustumPoints[3]) * SECTOR_SCAN_DIST / farPlane;
    frustumPoints[10] = CVector(frustumPoints[4]) * SECTOR_SCAN_DIST / farPlane;
#endif
    frustumPoints[11] = frustumPoints[9];
    frustumPoints[12] = frustumPoints[10];
    frustumPoints[11].x *= 0.2f;
    frustumPoints[12].x *= 0.2f;
    frustumPoints[11].y *= 0.2f;
    frustumPoints[12].y *= 0.2f;

    RwV3dTransformPoints(frustumPoints, frustumPoints, NUM_FRUSTUM_POINTS, pMatrix);

    m_loadingPriority = false;

    {
        frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[5].x);
        frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[5].y);
        frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[6].x);
        frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[6].y);
        frustumTri[3].x = WORLD_TO_SECTOR(frustumPoints[9].x);
        frustumTri[3].y = WORLD_TO_SECTOR(frustumPoints[9].y);
        frustumTri[4].x = WORLD_TO_SECTOR(frustumPoints[10].x);
        frustumTri[4].y = WORLD_TO_SECTOR(frustumPoints[10].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanSectorList);
    }

    {
        frustumTri[0].x = WORLD_TO_LOD_SECTOR(frustumPoints[0].x);
        frustumTri[0].y = WORLD_TO_LOD_SECTOR(frustumPoints[0].y);
        frustumTri[1].x = WORLD_TO_LOD_SECTOR(frustumPoints[1].x);
        frustumTri[1].y = WORLD_TO_LOD_SECTOR(frustumPoints[1].y);
        frustumTri[2].x = WORLD_TO_LOD_SECTOR(frustumPoints[2].x);
        frustumTri[2].y = WORLD_TO_LOD_SECTOR(frustumPoints[2].y);
        frustumTri[3].x = WORLD_TO_LOD_SECTOR(frustumPoints[3].x);
        frustumTri[3].y = WORLD_TO_LOD_SECTOR(frustumPoints[3].y);
        frustumTri[4].x = WORLD_TO_LOD_SECTOR(frustumPoints[4].x);
        frustumTri[4].y = WORLD_TO_LOD_SECTOR(frustumPoints[4].y);

        CWorldScan::ScanWorld(frustumTri, 5, ScanBigBuildingList);
    }
}

void CRenderer::AddEntityToRenderList(CEntity *pEntity, float dist)
{
#ifdef PLATFORM_PSP
    CStreaming::PspMarkSeen(pEntity->GetModelIndex(), dist);
#endif
    CModelInfo::GetModelInfo(pEntity->GetModelIndex())->SetHasBeenPreRendered(false);

    if (pEntity->m_nFlags.bDistanceFade)
    {
        if (CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
            return;
    }
    else if (pEntity->m_nFlags.bDrawLast && CVisibilityPlugins::InsertEntityIntoSortedList(pEntity, dist))
    {
        pEntity->m_nFlags.bDistanceFade = false;
        return;
    }

    if (pEntity->GetNumLodChildren() > 0 && !pEntity->m_nFlags.bUnderwater)
    {
        ms_aVisibleLodPtrs[ms_nNoOfVisibleLods] = pEntity;
        ms_nNoOfVisibleLods++;
    }
    else
    {
        ms_aVisibleEntityPtrs[ms_nNoOfVisibleEntities] = pEntity;
        ms_nNoOfVisibleEntities++;
    }
}

CRenderer::VisibilityState CRenderer::SetupMapEntityVisibility(CEntity *pEntity, CBaseModelInfo *pModelInfo, float dist,
                                                               bool doStream)
{
    RwObject *pRwObject = pModelInfo->GetRwObject();
    CEntity *pLod = pEntity->GetLod();
    float fadeDist = LOD_FADE_LENGTH;
#if defined(PLATFORM_PSP)
    // A model with a LOD is measured from its LOD's centre (SetupEntityVisibility), so a big piece of ground or road,
    // whose LOD covers a wide stretch, was out of its own range with the camera on top of it once lod_scale was under
    // PC's (0.7: a hundred metres or so), and the LOD's flat, blurred ground was drawn under the player. The distance
    // is the nearer of that and the camera's to the model's own bounds
    if (pLod != NULL)
    {
        CVector own = pEntity->GetPosition() - ms_vecCameraPosition;
        float surface = own.Magnitude() - pModelInfo->GetColModel().GetBoundRadius();
        if (surface < dist)
            dist = surface > 0.0f ? surface : 0.0f;
    }
#endif
    float lodDist =
        CMaths::Min(pModelInfo->GetLodDistance(), ms_fFarClipPlane + pModelInfo->GetColModel().GetBoundRadius());
#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    // Buildings that have a low-poly LOD keep showing their LOD beyond 85 m instead of streaming ~100 extra
    // hi-detail DFF/TXD pairs that thrash the PSP-1000 streaming budget and evict nearby buildings.
    // The distance here is the LOD's (its centre, SetupEntityVisibility's), not the entity's own: a long road or a big
    // building whose LOD's centre was over 85 m away kept its LOD with the camera on top of it (a PSP-1000 report:
    // the road being driven on). Within 60 m of its own bounds, the entity has PC's distance
    if (pLod != NULL && lodDist > 85.0f)
    {
        CVector own = pEntity->GetPosition() - ms_vecCameraPosition;
        float reach = 60.0f + pModelInfo->GetColModel().GetBoundRadius();
        if (own.MagnitudeSqr() > reach * reach)
            lodDist = 85.0f;
    }
#endif

    if (!pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pLod == NULL)
    {
        float lodDistUnscaled = CMaths::Min(pModelInfo->GetLodDistanceUnscaled(), lodDist);
        if (lodDistUnscaled > 150.0f)
            fadeDist = (lodDistUnscaled / 15.0f) + 10.0f;
        if (pEntity->m_nFlags.bIsBIGBuilding)
            lodDist *= ms_lowLodDistScale;
    }

    if (pRwObject == NULL)
    {
        if (pLod && pLod->GetNumLodChildren() > 1 && dist + fadeDist - LOD_FADE_LENGTH < lodDist)
        {
            AddToLodRenderList(pEntity, dist);
            return ENTITY_STREAM_MODEL;
        }
    }
    else if (dist + fadeDist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
        {
            pEntity->CreateRwObject();
            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
        }
        if (!pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        if (pEntity->GetIsOnScreen() && !pEntity->IsEntityOccluded())
        {
#if defined(PLATFORM_PSP)
            // no 2-pass distance alpha fade on PSP (as reVC-psp): draw immediately opaque and suppress parent LOD
            pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
            pEntity->m_nFlags.bDistanceFade = false;
#else
            if (pModelInfo->GetAlpha() != MI_ALPHA_OPAQUE)
                pEntity->m_nFlags.bDistanceFade = true;
            else
                pEntity->m_nFlags.bDistanceFade = false;
#endif
            if (pLod)
            {
                if (pModelInfo->GetAlpha() == MI_ALPHA_OPAQUE)
                    pLod->AddLodChildRendered();
                if (pLod->GetNumLodChildren() > 1)
                {
                    AddToLodRenderList(pEntity, dist);
                    return ENTITY_INVISIBLE;
                }
            }
            return ENTITY_VISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_OFFSCREEN;
        }
    }

    if (pEntity->m_nFlags.bDontStream)
        return ENTITY_INVISIBLE;

#if !defined(PLATFORM_PSP)
    if (pRwObject && dist - LOD_FADE_LENGTH < lodDist)
    {
        if (pEntity->GetRwObject() == NULL)
        {
            pEntity->CreateRwObject();
            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
        }
        if (!pEntity->m_nFlags.bIsVisible)
            return ENTITY_INVISIBLE;
        else if (pEntity->GetIsOnScreen() && !pEntity->IsEntityOccluded())
        {
            pEntity->m_nFlags.bDistanceFade = true;
            if (pEntity->GetLod() && pEntity->GetLod()->GetNumLodChildren() > 1)
            {
                AddToLodRenderList(pEntity, dist);
                return ENTITY_INVISIBLE;
            }
            AddEntityToRenderList(pEntity, dist);
            return ENTITY_INVISIBLE;
        }
        else
        {
            if (!pModelInfo->GetHasBeenPreRendered())
                pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
            pModelInfo->SetHasBeenPreRendered(false);
            return ENTITY_INVISIBLE;
        }
    }
#endif

#if defined(PLATFORM_PSP) && defined(GTASA_PSP_LITE)
    if (dist - 15.0f < lodDist && doStream && pEntity->m_nFlags.bIsVisible)
#else
    if (dist - (LOD_FADE_LENGTH + (LOD_FADE_LENGTH + 10.0f)) < lodDist && doStream && pEntity->m_nFlags.bIsVisible)
#endif
    {
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    return ENTITY_INVISIBLE;
}

CRenderer::VisibilityState CRenderer::SetupEntityVisibility(CEntity *pEntity, float &dist)
{
    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
    int32 otherModel;
    bool doStream = true;

    if (pEntity->GetIsTypeVehicle() && !pEntity->m_nFlags.bTunnelTransition)
    {
        if (!ms_bRenderTunnels && pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
        if (!ms_bRenderOutsideTunnels && !pEntity->m_nFlags.bTunnel)
            return ENTITY_INVISIBLE;
    }

    if (pAtomicModelInfo == NULL)
    {
        if (pModelInfo->GetModelType() != MI_TYPE_CLUMP && pModelInfo->GetModelType() != MI_TYPE_WEAPON)
        {
            if (FindPlayerVehicle() == pEntity)
            {
                if (gbFirstPersonRunThisFrame && CReplay::Mode != REPLAY_MODE_PLAYBACK)
                {
                    int32 lastCam = TheCamera.Cams[TheCamera.ActiveCam].DirectionWasLooking;
                    if (FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_BIKE ||
                        !((CBike *)FindPlayerVehicle())->m_nBikeFlags.bWheelieForCamera)
                    {
                        if (lastCam == LOOKING_FORWARD)
                            return ENTITY_OFFSCREEN;
                        if (pEntity->GetModelIndex() == MODEL_RHINO || pEntity->GetModelIndex() == MODEL_COACH ||
                            TheCamera.m_bInATunnelAndABigVehicle)
                            return ENTITY_OFFSCREEN;
                        if (lastCam == LOOKING_BEHIND &&
                            (((CVehicle *)pEntity)->pHandling->mFlags & MF_NO_1STPERSON_LOOKBEHIND))
                            return ENTITY_OFFSCREEN;
                        if (lastCam != LOOKING_BEHIND || ((CVehicle *)pEntity)->GetBaseVehicleType() != VEHICLE_TYPE_BOAT ||
                            pEntity->GetModelIndex() == MODEL_REEFER || pEntity->GetModelIndex() == MODEL_TROPIC ||
                            pEntity->GetModelIndex() == MODEL_PREDATOR || pEntity->GetModelIndex() == MODEL_SKIMMER)
                        {
                            m_pFirstPersonVehicle = pEntity;
                            return ENTITY_OFFSCREEN;
                        }
                    }
                }
            }

            if (pEntity->GetRwObject() == NULL)
                return ENTITY_INVISIBLE;
            if (!pEntity->m_nFlags.bIsVisible &&
                !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
                return ENTITY_INVISIBLE;
            if (!pEntity->IsInCurrentArea() && pEntity->GetIsTypeVehicle())
                return ENTITY_INVISIBLE;
            if (!pEntity->GetIsOnScreen() || pEntity->IsEntityOccluded())
                return ENTITY_OFFSCREEN;
            if (pEntity->m_nFlags.bDrawLast)
            {
                pEntity->m_nFlags.bDistanceFade = false;
                AddEntityToRenderList(pEntity, (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
                return ENTITY_INVISIBLE;
            }
            return ENTITY_VISIBLE;
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
        }
    }
    else if (pEntity->m_nFlags.bDontStream)
    {
        if (pEntity->GetRwObject() == NULL)
            return ENTITY_INVISIBLE;
        if (!pEntity->m_nFlags.bIsVisible &&
            !(CMirrors::TypeOfMirror != CMirrors::MIRTYPE_NONE && pEntity->GetModelIndex() == 0))
            return ENTITY_INVISIBLE;
        if (!pEntity->GetIsOnScreen() || pEntity->IsEntityOccluded())
            return ENTITY_OFFSCREEN;
        if (pEntity->m_nFlags.bDrawLast)
        {
            CVisibilityPlugins::InsertEntityIntoSortedList(pEntity,
                                                           (pEntity->GetPosition() - ms_vecCameraPosition).Magnitude());
            pEntity->m_nFlags.bDistanceFade = false;
            return ENTITY_INVISIBLE;
        }
        return ENTITY_VISIBLE;
    }

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    CVector distV;
    CEntity *pLod = pEntity->GetLod();
    if (pLod)
        distV = pLod->GetPosition();
    else
        distV = pEntity->GetPosition();
    distV -= ms_vecCameraPosition;
#if defined(PLATFORM_PSP)
    float distSqr = distV.MagnitudeSqr();
    if (pLod == NULL && !pEntity->m_nFlags.bIsBIGBuilding)
    {
        float maxVis = CMaths::Min(pModelInfo->GetLodDistance(),
                                   ms_fFarClipPlane + pModelInfo->GetColModel().GetBoundRadius()) +
                       (LOD_FADE_LENGTH + LOD_FADE_LENGTH + 10.0f);
        if (distSqr >= maxVis * maxVis)
            return ENTITY_INVISIBLE;
    }
    dist = CMaths::Sqrt(distSqr);
#else
    dist = distV.Magnitude();
#endif

    if (dist > 300.0f)
    {
        float lodDist = pModelInfo->GetLodDistance();
        if (300.0f < lodDist && lodDist + LOD_FADE_LENGTH > dist)
            dist += lodDist - 300.0f;
    }

    return SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
}

CRenderer::VisibilityState CRenderer::SetupBigBuildingVisibility(CEntity *pEntity, float &dist)
{
    CLodAtomicModelInfo *pModelInfo = (CLodAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    int32 otherModel;
    bool doStream = true;

    if (!pEntity->IsInCurrentArea())
        return ENTITY_INVISIBLE;

    if (pModelInfo->GetModelType() == MI_TYPE_TIME)
    {
        CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
        otherModel = pTimeInfo->GetOtherTimeModel();
        if (!CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        {
            if (otherModel == -1 || CModelInfo::GetModelInfo(otherModel)->GetRwObject())
            {
                pEntity->DeleteRwObject();
                return ENTITY_INVISIBLE;
            }
            doStream = false;
        }
        else
        {
            if (otherModel != -1 && CModelInfo::GetModelInfo(otherModel)->GetRwObject())
                pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
        }
    }
    else if (pModelInfo->GetModelType() == MI_TYPE_VEHICLE)
    {
        if (pEntity->IsVisible() && !pEntity->IsEntityOccluded())
            return ENTITY_VISIBLE;
        return ENTITY_INVISIBLE;
    }

    CVector distV;
    CEntity *pLod = pEntity->GetLod();
    if (pLod)
        distV = pLod->GetPosition();
    else
        distV = pEntity->GetPosition();
    distV -= ms_vecCameraPosition;
    dist = distV.Magnitude();

    if (pEntity->HasLodChildBeenRendered())
    {
        if (pLod)
            pLod->AddLodChildRendered();
        if (pEntity->GetNumLodChildren() > 1)
            AddToLodRenderList(pEntity, dist);
        else
            pEntity->ResetLodRenderedCounter();
        if (pEntity->GetRwObject() == NULL)
            pEntity->CreateRwObject();
        return ENTITY_STREAM_MODEL;
    }

    VisibilityState rt = SetupMapEntityVisibility(pEntity, pModelInfo, dist, doStream);
    if (rt == ENTITY_VISIBLE && pEntity->GetNumLodChildren() > 1)
    {
        if (pLod && pModelInfo->GetAlpha() == MI_ALPHA_OPAQUE)
            pLod->AddLodChildRendered();
        AddToLodRenderList(pEntity, dist);
        return ENTITY_INVISIBLE;
    }
    return rt;
}

// libGTASA inlines this everywhere; its abstract DIE is flat, pSector declared first (1973) and pRSector next (1974),
// with GetRepeatSector inlined from 1976 and GetSector from 1989, inside the test's arm (1986:18, body rows 1990:16 one
// tab deeper). An r15c splice of this form into Android's file gives the same scopes and depths. ppPtrList's line is
// 1980; whether it is initialised there has no row
void CRenderer::ConstructPtrList(Int32 BlockX, Int32 BlockY)
{
    CSector *pSector;
    CRepeatSector *pRSector;

    pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);

    CPtrList **ppPtrList = (CPtrList **)PC_Scratch;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_SECTORS_X && BlockY < NUM_SECTORS_Y)
    {
        pSector = &CWorld::GetSector(BlockX, BlockY);
        ppPtrList[0] = &pSector->GetOverlapBuildingPtrList();
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = &pSector->GetOverlapDummyPtrList();
    }
    else
    {
        ppPtrList[0] = NULL;
        ppPtrList[1] = &pRSector->GetOverlapObjectPtrList();
        ppPtrList[2] = &pRSector->GetOverlapVehiclePtrList();
        ppPtrList[3] = &pRSector->GetOverlapPedPtrList();
        ppPtrList[4] = NULL;
    }
}

void CRenderer::ScanSectorList(Int32 BlockX, Int32 BlockY)
{
    int32 i = NUM_SCAN_LISTS;
    float DiffX, DiffY;
    VisibilityState visState;
    CPtrNode *pNode;
    float distance;
    bool bPrioritySector = false;

    // WORLD_TO_SECTOR backwards, and half a sector on: the sector's centre
    float sectorCentreX = (BlockX - 60) * 50.0f + 25.0f;
    float sectorCentreY = (BlockY - 60) * 50.0f + 25.0f;
    float diffX = sectorCentreX - ms_vecCameraPosition.x;
    float diffY = sectorCentreY - ms_vecCameraPosition.y;
    float distSqr = diffX * diffX + diffY * diffY;

    if (distSqr < 10000.0f)
        bPrioritySector = true;
    else
    {
#if defined(PLATFORM_PSP)
        // cos^2(0.36 rad) = 0.875902: exact cone check without atan2f
        float dot = diffX * pspCamFwdX + diffY * pspCamFwdY;
        if (dot > 0.0f && dot * dot > 0.875902f * distSqr)
            bPrioritySector = true;
#else
        float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
        if (CMaths::Abs(CGeneral::LimitRadianAngle(angle)) < 0.36f)
            bPrioritySector = true;
#endif
    }

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;
    while (i--)
    {
        if (*ppPtrListArray != NULL)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                    continue;
                pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                pEntity->m_nFlags.bOffscreen = false;

                visState = SetupEntityVisibility(pEntity, distance);
                switch (visState)
                {
                case ENTITY_STREAM_MODEL:
                    if (!CStreaming::IsStreamingDisabled() && pEntity->GetIsOnScreen() && !ms_bInTheSky)
                    {
                        bool bPriorityEntity = false;
                        if (CStreaming::HasModelLoaded(pEntity->GetModelIndex()))
                            bPriorityEntity = bPrioritySector;
                        else
                        {
                            if (pEntity->IsEntityOccluded() == false)
                                bPriorityEntity = bPrioritySector;
                            if (bPriorityEntity)
                                m_loadingPriority = true;
                        }
                        if (bPriorityEntity || !m_loadingPriority || CStreaming::GetNumberModelsRequested() < 1)
                            CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                    break;
                case ENTITY_VISIBLE:
                    AddEntityToRenderList(pEntity, distance);
                    break;
                case ENTITY_INVISIBLE:
                    if (!CGlass::IsObjectGlass(pEntity))
                        break;
                case ENTITY_OFFSCREEN:
                    pEntity->m_nFlags.bOffscreen = true;
                    if (pEntity->m_nFlags.bHasPreRenderEffects)
                    {
                        float DistNotVisible;
                        DiffX = ms_vecCameraPosition.x - pEntity->GetPosition().x;
                        DistNotVisible = 30.0f;
                        if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->m_nVehicleFlags.bAlwaysSkidMarks)
                            DistNotVisible = 200.0f;
                        if (DiffX > -DistNotVisible && DiffX < DistNotVisible)
                        {
                            DiffY = ms_vecCameraPosition.y - pEntity->GetPosition().y;
                            if (DiffY > -DistNotVisible && DiffY < DistNotVisible)
                            {
                                if (ms_nNoOfInVisibleEntities < MAX_INVISIBLE_ENTITY_PTRS - 1)
                                {
                                    ms_aInVisibleEntityPtrs[ms_nNoOfInVisibleEntities] = pEntity;
                                    ms_nNoOfInVisibleEntities++;
                                }
                            }
                        }
                    }
                    break;
                }
            }
        }
        ppPtrListArray++;
    }
}

void CRenderer::ScanBigBuildingList(Int32 BlockX, Int32 BlockY)
{
    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_LOD_SECTORS_X && BlockY < NUM_LOD_SECTORS_Y)
    {
        CPtrList *pList = &CWorld::GetLodPtrList(BlockX, BlockY);
        VisibilityState visState;
        CPtrNode *pNode = pList->GetHeadPtr();
        int32 time;  // unused: libGTASA's DWARF declares it here, with no location
        float distance;
        bool bPrioritySector = false;

        float sectorCentreX = LOD_SECTOR_TO_WORLD(BlockX) + 100.0f;
        float sectorCentreY = LOD_SECTOR_TO_WORLD(BlockY) + 100.0f;
        float diffX = sectorCentreX - ms_vecCameraPosition.x;
        float diffY = sectorCentreY - ms_vecCameraPosition.y;
        float distSqr = diffX * diffX + diffY * diffY;

        if (distSqr < 80000.0f)
            bPrioritySector = true;
        else
        {
#if defined(PLATFORM_PSP)
            // cos^2(0.70 rad) = 0.584983: exact cone check without atan2f
            float dot = diffX * pspCamFwdX + diffY * pspCamFwdY;
            if (dot > 0.0f && dot * dot >= 0.584983f * distSqr)
                bPrioritySector = true;
#else
            float angle = CMaths::ATan2(-diffX, diffY) - ms_fCameraHeading;
            if (CMaths::Abs(CGeneral::LimitRadianAngle(angle)) <= 0.7f)
                bPrioritySector = true;
#endif
        }

        for (; pNode; pNode = pNode->GetNextPtr())
        {
            CEntity *pEntity = (CEntity *)pNode->GetPtr();
            if (pEntity->GetScanCode() == CWorld::GetCurrentScanCode())
                continue;
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());

            visState = SetupBigBuildingVisibility(pEntity, distance);

            switch (visState)
            {
            case ENTITY_STREAM_MODEL:
                if (!CStreaming::IsStreamingDisabled() && bPrioritySector)
                {
                    bool bPriorityEntity;  // unused: libGTASA's DWARF declares it here, with no location
                    CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                }
                break;
            case ENTITY_VISIBLE:
                AddEntityToRenderList(pEntity, distance + 0.01f);
                pEntity->m_nFlags.bOffscreen = false;
                break;
            }
        }
    }
}

void CRenderer::ScanSectorList_RequestModels(Int32 BlockX, Int32 BlockY)
{
    CSector *pSector;
    CRepeatSector *pRSector;

    if (BlockX >= 0 && BlockY >= 0 && BlockX < NUM_SECTORS_X && BlockY < NUM_SECTORS_Y)
    {
        pRSector = &CWorld::GetRepeatSector(BlockX, BlockY);
        pSector = &CWorld::GetSector(BlockX, BlockY);

        ScanPtrList_RequestModels(pSector->GetOverlapBuildingPtrList());
        ScanPtrList_RequestModels(pSector->GetOverlapDummyPtrList());
        ScanPtrList_RequestModels(pRSector->GetOverlapObjectPtrList());
    }
}

void CRenderer::ScanPtrList_RequestModels(CPtrList &ptrList)
{
    CPtrNode *pNode = ptrList.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (ShouldModelBeStreamed(pEntity, ms_vecCameraPosition, ms_fFarClipPlane))
                CStreaming::RequestModel(pEntity->GetModelIndex(), gStreamingFlags);
        }
    }
}

void CRenderer::RequestObjectsInDirection(const CVector &posn, float heading, int32 flags)
{
    RwMatrix matrix;
    RwV3d xAxis = {1.0f, 0.0f, 0.0f};
    RwV3d zAxis = {0.0f, 0.0f, 1.0f};

    RwMatrixSetIdentityMacro(&matrix);
    RwMatrixRotate(&matrix, &xAxis, 90.0f, rwCOMBINEREPLACE);
    RwMatrixRotate(&matrix, &zAxis, RADTODEG(heading) + 180.0f, rwCOMBINEPOSTCONCAT);
    RwMatrixTranslate(&matrix, &posn, rwCOMBINEPOSTCONCAT);

    RequestObjectsInFrustum(&matrix, STRFLAG_LOADSCENE);
}

void CRenderer::RequestObjectsInFrustum(RwMatrix *pMatrix, int32 flags)
{
    const RwV2d *pVw = &TheCamera.m_pRwCamera->viewWindow;
    float farPlane = RwCameraGetFarClipPlane((RwCamera *)TheCamera);
    RwV3d frustumPoints[NUM_FRUSTUM_POINTS] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    if (pMatrix == NULL)
    {
        RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
        pMatrix = RwFrameGetMatrix(pFrame);
    }

    ms_vecCameraPosition = *(CVector *)&pMatrix->pos;
    ms_fFarClipPlane = SECTOR_SCAN_DIST;
    gStreamingFlags = flags;

    if (pMatrix->at.z <= 0.0f)
    {
        *(CVector *)&frustumPoints[5] = CVector(frustumPoints[1]) * SECTOR_SCAN_DIST / farPlane;
        *(CVector *)&frustumPoints[6] = CVector(frustumPoints[2]) * SECTOR_SCAN_DIST / farPlane;
    }
    else
    {
        *(CVector *)&frustumPoints[5] = CVector(frustumPoints[4]) * SECTOR_SCAN_DIST / farPlane;
        *(CVector *)&frustumPoints[6] = CVector(frustumPoints[3]) * SECTOR_SCAN_DIST / farPlane;
    }

    RwV3dTransformPoints(frustumPoints, frustumPoints, NUM_FRUSTUM_POINTS, pMatrix);

    uint32 camMode; // unused: libGTASA's DWARF declares it here (2513) with no location

    frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
    frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
    frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[5].x);
    frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[5].y);
    frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[6].x);
    frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[6].y);

    CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_RequestModels);
}

void CRenderer::ScanSectorList_ListModels(Int32 BlockX, Int32 BlockY)
{
    int32 i = NUM_SCAN_LISTS;
    CPtrNode *pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;

    while (i--)
    {
        if (*ppPtrListArray)
        {
            for (pNode = (*ppPtrListArray)->GetHeadPtr(); pNode;)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();
                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea())
                    {
                        *gpEntityList = pEntity;
                        gpEntityList++;
                    }
                }
            }
        }
        ppPtrListArray++;
    }
}

void CRenderer::ScanSectorList_ListModelsVisible(Int32 BlockX, Int32 BlockY)
{
    int32 i = NUM_SCAN_LISTS;
    CPtrNode *pNode;

    ConstructPtrList(BlockX, BlockY);

    CPtrList **ppPtrListArray = (CPtrList **)PC_Scratch;

    while (i--)
    {
        if (*ppPtrListArray)
        {
            pNode = (*ppPtrListArray)->GetHeadPtr();
            ppPtrListArray++;

            while (pNode)
            {
                CEntity *pEntity = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
                {
                    pEntity->SetScanCode(CWorld::GetCurrentScanCode());
                    if (pEntity->IsInCurrentArea() && pEntity->IsVisible())
                    {
                        *gpEntityList = pEntity;
                        gpEntityList++;
                    }
                }
            }
        }
    }
}

int32 CRenderer::GetObjectsInFrustum(CEntity **pEntityList, float farPlane, RwMatrix *pMatrix)
{
    const RwV2d *pVw = &TheCamera.m_pRwCamera->viewWindow;
    RwV3d frustumPoints[NUM_FRUSTUM_POINTS] = {
        {0.0f, 0.0f, 0.0f},
        {-pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, pVw->y * farPlane, farPlane},
        {pVw->x * farPlane, -pVw->y * farPlane, farPlane},
        {-pVw->x * farPlane, -pVw->y * farPlane, farPlane},
    };
    RwV2d frustumTri[4];

    CWorld::AdvanceCurrentScanCode();

    // libGTASA's pMatrix2 has no location before the test ([+d0,+d0) and [+10e,+132), r3): an r15c splice gives that
    // only with the copy in an else arm; Android's `RwMatrix *pMatrix2 = pMatrix;` adds [+a,+d0)
    RwMatrix *pMatrix2;

    if (pMatrix == NULL)
    {
        RwFrame *pFrame = RwCameraGetFrame(TheCamera.m_pRwCamera);
        pMatrix2 = RwFrameGetMatrix(pFrame);
    }
    else
        pMatrix2 = pMatrix;

    ms_vecCameraPosition = TheCamera.GetPosition();
    ms_fFarClipPlane = SECTOR_SCAN_DIST;

    if (pMatrix2->at.z > 0.0f)
    {
        frustumPoints[1] = frustumPoints[4];
        frustumPoints[2] = frustumPoints[3];
    }

    RwV3dTransformPoints(frustumPoints, frustumPoints, NUM_FRUSTUM_POINTS, pMatrix2);

    frustumTri[0].x = WORLD_TO_SECTOR(frustumPoints[0].x);
    frustumTri[0].y = WORLD_TO_SECTOR(frustumPoints[0].y);
    frustumTri[1].x = WORLD_TO_SECTOR(frustumPoints[1].x);
    frustumTri[1].y = WORLD_TO_SECTOR(frustumPoints[1].y);
    frustumTri[2].x = WORLD_TO_SECTOR(frustumPoints[2].x);
    frustumTri[2].y = WORLD_TO_SECTOR(frustumPoints[2].y);

    gpEntityList = pEntityList;

    if (pMatrix)
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModels);
    else
        CWorldScan::ScanWorld(frustumTri, 3, ScanSectorList_ListModelsVisible);

    return (int32)(gpEntityList - pEntityList);
}

bool CRenderer::ShouldModelBeStreamed(CEntity *pEntity, const CVector &posn, float farPlane)
{
    if (!pEntity->IsInCurrentArea())
        return false;

    CAtomicModelInfo *pModelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pEntity->GetModelIndex());
    CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();
    if (pTimeInfo && !CClock::GetIsTimeInRange(pTimeInfo->GetTimeOn(), pTimeInfo->GetTimeOff()))
        return false;

    CVector distV = pEntity->GetPosition();
    float dist;

    distV -= posn;
    dist = distV.Magnitude();
    if (dist > farPlane + pEntity->GetBoundRadius())
        return false;
    if (pModelInfo->GetLodDistance() > dist)
        return true;
    return false;
}

EntityInfo *CRenderer::GetLodRenderListBase()
{
    return (EntityInfo *)PC_Scratch + LOD_RENDER_LIST_START;
}

EntityInfo *CRenderer::GetLodDontRenderListBase()
{
    return (EntityInfo *)PC_Scratch + LOD_DONT_RENDER_LIST_START;
}

void CRenderer::ResetLodRenderLists()
{
    ms_pLodRenderList = GetLodRenderListBase();
    ms_pLodDontRenderList = GetLodDontRenderListBase();
}

#if defined(PLATFORM_PSP)
// the log's (osw_psp.cpp): LOD groups that kept their LOD because a child near enough had no model, in these 10 s,
// and the last such child's model
unsigned int gPspLodHeld;
int gPspLodHeldModel = -1;
#endif

void CRenderer::AddToLodRenderList(CEntity *pEntity, float dist)
{
#if defined(PLATFORM_PSP)
    // a LOD group's child near enough to be drawn counts as seen, drawn or not: a group shows its children only when
    // every one of them near enough has its model, and until then they're hidden behind the LOD. Unseen, the children
    // already loaded were the first models let go to make room for the others (PspSeenRecently), so a group with the
    // budget full lost one child for each it gained and kept its LOD however near the camera came
    CStreaming::PspMarkSeen(pEntity->GetModelIndex(), dist);
#endif
    ms_pLodRenderList->pEntity = pEntity;
    ms_pLodRenderList->dist = dist;
    ms_pLodRenderList++;
}

void CRenderer::AddToLodDontRenderList(CEntity *pEntity, float dist)
{
    ms_pLodDontRenderList->pEntity = pEntity;
    ms_pLodDontRenderList->dist = dist;
    ms_pLodDontRenderList++;
}

void CRenderer::ProcessLodRenderLists()
{
    EntityInfo *pDoRenderList;
    CEntity *pEntity;
    CEntity *pLod;
    bool bAction;

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->m_nFlags.bIsVisible)
            {
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    do
    {
        bAction = false;
        pDoRenderList = GetLodRenderListBase();
        while (pDoRenderList != ms_pLodRenderList)
        {
            pEntity = pDoRenderList->pEntity;
            if (pEntity)
            {
                if (pEntity->GetNumLodChildren() > 0 &&
                    pEntity->GetNumLodChildrenRendered() == pEntity->GetNumLodChildren())
                {
                    pEntity->ResetLodRenderedCounter();
                    pDoRenderList->pEntity = NULL;
                    bAction = true;
                    pDoRenderList++;
                    continue;
                }

                pLod = pEntity->GetLod();
                if (pLod)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                    if (pModelInfo->GetAlpha() < MI_ALPHA_OPAQUE && pLod->CanLodChildRender() &&
                        pLod->m_nFlags.bDisplayedSuperLowLOD)
                        pLod->ResetLodRenderedCounter();
                    if (pEntity->GetRwObject() == NULL)
                    {
#if defined(PLATFORM_PSP)
                        if (pLod->m_nFlags.bDisplayedSuperLowLOD)
                        {
                            gPspLodHeld++;
                            gPspLodHeldModel = pEntity->GetModelIndex();
                        }
#endif
                        if (pLod->m_nFlags.bDisplayedSuperLowLOD)
                            pLod->SetLodChildCannotRender();
                        pDoRenderList->pEntity = NULL;
                        pEntity->ResetLodRenderedCounter();
                        CStreaming::RequestModel(pEntity->GetModelIndex(), 0);
                    }
                }
            }
            pDoRenderList++;
        }
    } while (bAction);

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (pEntity->GetNumLodChildrenRendered() > 0)
            {
                pEntity->m_nFlags.bDisplayedSuperLowLOD = false;
                pEntity->ResetLodRenderedCounter();
                pDoRenderList->pEntity = NULL;
            }
        }
        pDoRenderList++;
    }

    pDoRenderList = GetLodRenderListBase();
    while (pDoRenderList != ms_pLodRenderList)
    {
        pEntity = pDoRenderList->pEntity;
        if (pEntity)
        {
            if (!pEntity->CanLodChildRender() || pEntity->GetNumLodChildrenRendered() == 0)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                pEntity->m_nFlags.bDisplayedSuperLowLOD = true;
#if defined(PLATFORM_PSP)
                pModelInfo->SetAlpha(MI_ALPHA_OPAQUE);
                pEntity->m_nFlags.bDistanceFade = false;
#else
                if (pModelInfo->GetAlpha() != MI_ALPHA_OPAQUE)
                    pEntity->m_nFlags.bDistanceFade = true;
#endif
                AddEntityToRenderList(pEntity, pDoRenderList->dist);
            }
            pEntity->ResetLodRenderedCounter();
        }
        pDoRenderList++;
    }
}
