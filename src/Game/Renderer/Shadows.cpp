#if defined(PLATFORM_PSP)
#include "../../../port/psp/platform/psptune.h"
#endif
#include "Shadows.h"

#include <rwcore.h>

#include "RealTimeShadow.h"
#include "Sprite.h"
#include "pointlights.h"
#include "specialfx.h"
#include "weather.h"
#include "../Animation/CutsceneMgr.h"
#include "../Core/Camera.h"
#include "../Core/Fire.h"
#include "../Core/Physical.h"
#include "../Core/PtrList.h"
// the collision headers after PtrList.h, ahead of TimeCycle.h: the original's copies of ColTriangle.h's GetNormalX and
// GetNormalY (706c30, 706c50) come between RealTimeShadow.h's (706c10, 706c20) and TimeCycle.h's (706c70, 706c80), in
// place; parsed earlier, they wait on the precompiled DecompressNormalFloat to the end of the unit
#include "../Collision/ColModel.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColTriangle.h"
#include "../Collision/Collision.h"
#include "../Core/TimeCycle.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"
#include "../Core/player.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Bike.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/WaterLevel.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../RwStuff/TxdStore.h"
#include "../Core/ModelIds.h"

// Android's (its Shadows.cpp:31; libGTASA's DWARF has it): nothing on PC reads it, the first of this file's .data (8d5220)
UInt32 Colours[8] = {0xffffffff, 0xff0000ff, 0x00ff00ff, 0x0000ffff, 0xffff00ff, 0xff00ffff, 0x00ffffff, 0x000000ff};

// defined last to first of the original's .bss (c403d8-c40418): the precompiled header lays out the last defined first
Int32 RenderBuffer::VerticesToBeStored;
Int32 RenderBuffer::IndicesToBeStored;
RwTexture *gpPostShadowTex;
RwTexture *gpCrackedGlassTex;
RwTexture *gpHandManTex;
RwTexture *gpBloodPoolTex;
RwTexture *gpShadowHeadLightsTex2;
RwTexture *gpShadowHeadLightsTex;
RwTexture *gpShadowExplosionTex;
RwTexture *gpShadowBaronTex;
RwTexture *gpShadowBikeTex;
RwTexture *gpShadowHeliTex;
RwTexture *gpShadowPedTex;
RwTexture *gpShadowCarTex;
UInt16 CShadows::ShadowsStoredToBeRendered;
CPolyBunch *CShadows::pEmptyBunchList;

CStoredShadow CShadows::asShadowsStored[MAX_STORED_SHADOWS];
#if defined(GTASA_PSP_LITE)
CPolyBunch *CShadows::aPolyBunches;
int32 CShadows::NumPolyBunches;
#else
CPolyBunch CShadows::aPolyBunches[MAX_POLYBUNCHES];
#endif
CStaticShadow CShadows::aStaticShadows[MAX_STATIC_SHADOWS];
CPermanentShadow CShadows::aPermanentShadows[MAX_PERMANENT_SHADOWS];

// Android's static (its Shadows.cpp:53), defined last, so the precompiled header puts it first: c403a8, ahead of
// pEmptyBunchList
static RwImVertexIndex ShadowIndexList[SHADOW_INDEX_LIST_SIZE];

// The float literals left bare in this file are tuning (forces, speeds, distances, times, scales) and arithmetic, most
// used once with no meaning beyond it. Android's Shadows.cpp has 79 of their 87 values as literals too, and no name is
// known for them, so they stay numbers (#4452).
// Its ints are Android's literals too: shadow intensities (128, two thirds of the strength), the render buffers' 6
// indices and 4 vertices a quad (and 3 indices a triangle of a fan), the four corners of a shadow's quad, a permanent
// shadow's fade over the last quarter of its duration, and the mission marker's 2048 ms pulse

void CShadows::Init()
{
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    gpShadowCarTex = RwTextureRead("shad_car", NULL);
    gpShadowPedTex = RwTextureRead("shad_ped", NULL);
    gpShadowHeliTex = RwTextureRead("shad_heli", NULL);
    gpShadowBikeTex = RwTextureRead("shad_bike", NULL);
    gpShadowBaronTex = RwTextureRead("shad_rcbaron", NULL);
    gpShadowExplosionTex = RwTextureRead("shad_exp", NULL);
    gpShadowHeadLightsTex = RwTextureRead("headlight", NULL);
    gpShadowHeadLightsTex2 = RwTextureRead("headlight1", NULL);
    gpBloodPoolTex = RwTextureRead("bloodpool_64", NULL);
    gpHandManTex = RwTextureRead("handman", NULL);
    gpCrackedGlassTex = RwTextureRead("wincrack_32", NULL);
    gpPostShadowTex = RwTextureRead("lamp_shad_64", NULL);

    CTxdStore::PopCurrentTxd();

    RwImVertexIndex *pIndex = ShadowIndexList;
    for (int32 C = 0; C < NUM_SHADOW_FAN_TRIANGLES; C++)
    {
        *pIndex++ = 0;
        *pIndex++ = C + 2;
        *pIndex++ = C + 1;
    }

    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        aStaticShadows[C].ID = 0;
        aStaticShadows[C].pFirstBunch = NULL;
    }

#if defined(GTASA_PSP_LITE)
    if (aPolyBunches == NULL)
    {
        NumPolyBunches = pspTune.shadows >= 1 ? MAX_POLYBUNCHES
                         : pspTune.bloodPools ? PSP_POLYBUNCHES_BLOOD_POOLS
                                              : PSP_POLYBUNCHES_NO_SHADOWS;
        aPolyBunches = new CPolyBunch[NumPolyBunches];
    }
    pEmptyBunchList = &aPolyBunches[0];
    for (int32 C = 0; C < NumPolyBunches - 1; C++)
        aPolyBunches[C].pNext = &aPolyBunches[C + 1];
    aPolyBunches[NumPolyBunches - 1].pNext = NULL;
#else
    pEmptyBunchList = &aPolyBunches[0];
    for (int32 C = 0; C < MAX_POLYBUNCHES - 1; C++)
        aPolyBunches[C].pNext = &aPolyBunches[C + 1];
    aPolyBunches[MAX_POLYBUNCHES - 1].pNext = NULL;
#endif

    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}

void CShadows::Shutdown()
{
    RwTextureDestroy(gpShadowCarTex);
    RwTextureDestroy(gpShadowPedTex);
    RwTextureDestroy(gpShadowHeliTex);
    RwTextureDestroy(gpShadowBikeTex);
    RwTextureDestroy(gpShadowBaronTex);
    RwTextureDestroy(gpShadowExplosionTex);
    RwTextureDestroy(gpShadowHeadLightsTex);
    RwTextureDestroy(gpShadowHeadLightsTex2);
    RwTextureDestroy(gpBloodPoolTex);
    RwTextureDestroy(gpHandManTex);
    RwTextureDestroy(gpCrackedGlassTex);
    RwTextureDestroy(gpPostShadowTex);
}

void CShadows::AddPermanentShadow(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                  float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                  float ShadowDepth, UInt32 Duration, float TextureScale)
{
#if defined(PLATFORM_PSP)
    // shadows 0: keep oil slicks so gunfire can still ignite them, skip cosmetic scorch ground decals; a dead ped's
    // pool of blood and the bloody footprints from it stay with blood_pools 1
    if (pspTune.shadows < 1 && Type != SHAD_TYPE_OIL && Type != SHAD_TYPE_SCRIPT_OIL &&
        !(pspTune.bloodPools && pTexture == gpBloodPoolTex))
        return;
#endif
    int32 C;
    for (C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_NONE)
            break;
    }

    if (C >= MAX_PERMANENT_SHADOWS)
    {
        UInt32 TimeOldestFootStep = 0xffffffff;
        for (Int32 TestC = 0; TestC < MAX_PERMANENT_SHADOWS; TestC++)
        {
            if (aPermanentShadows[TestC].ForwardX * aPermanentShadows[TestC].ForwardX +
                        aPermanentShadows[TestC].ForwardY * aPermanentShadows[TestC].ForwardY <
                    0.25f &&
                aPermanentShadows[TestC].SideX * aPermanentShadows[TestC].SideX +
                        aPermanentShadows[TestC].SideY * aPermanentShadows[TestC].SideY <
                    0.25f &&
                aPermanentShadows[TestC].StartTime < TimeOldestFootStep)
            {
                C = TestC;
                TimeOldestFootStep = aPermanentShadows[TestC].StartTime;
            }
        }
    }

    if (C < MAX_PERMANENT_SHADOWS)
    {
        aPermanentShadows[C].Type = Type;
        aPermanentShadows[C].pTex = pTexture;
        aPermanentShadows[C].Coors = *pCoors;
        aPermanentShadows[C].ForwardX = ForwardX;
        aPermanentShadows[C].ForwardY = ForwardY;
        aPermanentShadows[C].SideX = SideX;
        aPermanentShadows[C].SideY = SideY;
        aPermanentShadows[C].Brightness = Brightness;
        aPermanentShadows[C].Red = Red;
        aPermanentShadows[C].Green = Green;
        aPermanentShadows[C].Blue = Blue;
        aPermanentShadows[C].ShadowDepth = ShadowDepth;
        aPermanentShadows[C].Duration = Duration;
        aPermanentShadows[C].TextureScale = TextureScale;
        aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
    }
}

bool CShadows::StoreStaticShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                 float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green,
                                 UInt8 Blue, float ShadowDepth, float TextureScale, float MaxDist, bool bFromTree,
                                 float Margin)
{
#if defined(PLATFORM_PSP)
    // shadows 0: skip projecting static light pools and pole/car decals onto world collision triangles
    // (and blood pools with blood_pools 1, as AddPermanentShadow: a pool growing is one of these)
    if (pspTune.shadows < 1 && Type != SHAD_TYPE_OIL && Type != SHAD_TYPE_SCRIPT_OIL &&
        Type != SHAD_TYPE_OIL_BURNING && Type != SHAD_TYPE_OIL_DONE_BURNING &&
        !(pspTune.bloodPools && pTexture == gpBloodPoolTex))
        return true;
#endif
    Int16 ShadowNum;
    float DistSqr, Dist, ShadowStrength;

    DistSqr = (pCoors->x - TheCamera.GetPosition().x) * (pCoors->x - TheCamera.GetPosition().x) +
              (pCoors->y - TheCamera.GetPosition().y) * (pCoors->y - TheCamera.GetPosition().y);

    if (MaxDist * MaxDist > DistSqr || MaxDist == 0.0f)
    {
        if (MaxDist != 0.0f)
        {
            Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < MaxDist * 0.75f))
            {
                ShadowStrength = (1.0f - (Dist - MaxDist * 0.75f) * (4.0f / MaxDist));
                Brightness *= ShadowStrength;
                Red *= ShadowStrength;
                Green *= ShadowStrength;
                Blue *= ShadowStrength;
            }
        }

        ShadowNum = 0;
        while (ShadowNum < MAX_STATIC_SHADOWS &&
               (ID != aStaticShadows[ShadowNum].ID || aStaticShadows[ShadowNum].pFirstBunch == NULL))
        {
            ShadowNum++;
        }

        if (ShadowNum < MAX_STATIC_SHADOWS)
        {
            if ((CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < Margin &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < Margin) ||
                (CMaths::Abs(pCoors->x - aStaticShadows[ShadowNum].Coors.x) < 0.05f &&
                 CMaths::Abs(pCoors->y - aStaticShadows[ShadowNum].Coors.y) < 0.05f &&
                 CMaths::Abs(pCoors->z - aStaticShadows[ShadowNum].Coors.z) < 2.0f &&
                 ForwardX == aStaticShadows[ShadowNum].ForwardX && ForwardY == aStaticShadows[ShadowNum].ForwardY &&
                 SideX == aStaticShadows[ShadowNum].SideX && SideY == aStaticShadows[ShadowNum].SideY))
            {
                aStaticShadows[ShadowNum].UpdatedThisFrame = true;
                aStaticShadows[ShadowNum].Type = Type;
                aStaticShadows[ShadowNum].pTex = pTexture;
                aStaticShadows[ShadowNum].Brightness = Brightness;
                aStaticShadows[ShadowNum].Red = Red;
                aStaticShadows[ShadowNum].Green = Green;
                aStaticShadows[ShadowNum].Blue = Blue;
                aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
                aStaticShadows[ShadowNum].TextureScale = TextureScale;
                aStaticShadows[ShadowNum].bFromTree = bFromTree;
                aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
                return true;
            }
            aStaticShadows[ShadowNum].Free();
        }
        else
        {
            ShadowNum = 0;
            while (ShadowNum < MAX_STATIC_SHADOWS && aStaticShadows[ShadowNum].pFirstBunch)
            {
                ShadowNum++;
            }
            if (ShadowNum == MAX_STATIC_SHADOWS)
                return true;
        }

        {
            aStaticShadows[ShadowNum].ID = ID;
            aStaticShadows[ShadowNum].Type = Type;
            aStaticShadows[ShadowNum].pTex = pTexture;
            aStaticShadows[ShadowNum].Brightness = Brightness;
            aStaticShadows[ShadowNum].Red = Red;
            aStaticShadows[ShadowNum].Green = Green;
            aStaticShadows[ShadowNum].Blue = Blue;
            aStaticShadows[ShadowNum].ShadowDepth = ShadowDepth;
            aStaticShadows[ShadowNum].TextureScale = TextureScale;
            aStaticShadows[ShadowNum].Coors = *pCoors;
            aStaticShadows[ShadowNum].ForwardX = ForwardX;
            aStaticShadows[ShadowNum].ForwardY = ForwardY;
            aStaticShadows[ShadowNum].SideX = SideX;
            aStaticShadows[ShadowNum].SideY = SideY;
            aStaticShadows[ShadowNum].UpdatedThisFrame = true;
            aStaticShadows[ShadowNum].bFromTree = bFromTree;
            aStaticShadows[ShadowNum].TimeAdded = CTimer::GetTimeInMilliseconds();
            GeneratePolysForStaticShadow(ShadowNum);
            if (aStaticShadows[ShadowNum].pFirstBunch == NULL)
                return false;
        }
    }
    return true;
}

void CShadows::StoreShadowToBeRendered(UInt8 Type, CVector *pCoors, float ForwardX, float ForwardY, float SideX,
                                       float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 1)
        return;
#endif
    switch (Type)
    {
    case 0:
        return;
    case SHADOWTEX_CAR:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_PED:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_EXPLOSION:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowExplosionTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_HELI:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowHeliTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_HEADLIGHTS:
        StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, gpShadowHeadLightsTex, pCoors, ForwardX, ForwardY, SideX, SideY,
                                Brightness, Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    case SHADOWTEX_BLOODPOOL:
        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpBloodPoolTex, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness,
                                Red, Green, Blue, SHADOW_DEFAULT_DEPTH, false, 1.0f, NULL, false);
        return;
    }
}

// libGTASA's braced form: its DWARF puts pStoredShadow in a block (564), and its declaration's row (564:35) and the
// count's (582:28) are one tab deeper, as an r15c splice of this form into Android's file gives them. The body starts
// two lines after the test (562), so no `return;` line sits between. The test's column (562:5) is an `if(` spelling
void CShadows::StoreShadowToBeRendered(UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX, float ForwardY,
                                       float SideX, float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                       float ShadowDepth, bool OnWater, float TextureScale,
                                       CRealTimeShadow *pRealTimeShadow, bool bIsPlayer)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 1)
        return;
#endif
    if (ShadowsStoredToBeRendered < MAX_STORED_SHADOWS)
    {
        CStoredShadow *pStoredShadow = &asShadowsStored[ShadowsStoredToBeRendered];
        pStoredShadow->Type = Type;
        pStoredShadow->pTex = pTexture;
        pStoredShadow->Coors = *pCoors;
        pStoredShadow->ForwardX = ForwardX;
        pStoredShadow->ForwardY = ForwardY;
        pStoredShadow->SideX = SideX;
        pStoredShadow->SideY = SideY;
        pStoredShadow->Brightness = Brightness;
        pStoredShadow->Red = Red;
        pStoredShadow->Green = Green;
        pStoredShadow->Blue = Blue;
        pStoredShadow->ShadowDepth = ShadowDepth;
        pStoredShadow->bIsPlayer = bIsPlayer;
        pStoredShadow->OnWater = OnWater;
        pStoredShadow->TextureScale = TextureScale;
        pStoredShadow->pRealTimeShadow = pRealTimeShadow;
        ShadowsStoredToBeRendered++;
    }
}

// AreStencilShadowsEnabled (70f9b0, filed under Sprite.cpp): true when the effects quality is at least 1 and the
// camera's raster has 32 bits or more. Its name is invented
#include "StencilShadows.h"

// PC starts with AreStencilShadowsEnabled, has no realtime shadows for cars, fades the shadow its own way and has a model -2 that
// Android doesn't. The model indices' names aren't in the headers. It only matches with StoreStaticShadow's body
// earlier in the file
// Also tried (nr2): both parentheses searches (call arguments and product terms too) and 1-3 levels of
// parentheses at each site.
void CShadows::StoreShadowForVehicle(CVehicle *pVehicle, VEH_SHD_TYPE VehicleShadowType)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 1)
        return;
#endif
    if (AreStencilShadowsEnabled())
        return;

    RwTexture *pShadowTexture = gpShadowCarTex;

    if (CTimeCycle::GetShadowStrength())
    {
        float ShadowDepth = VEHICLE_SHADOW_DEPTH;
        CVector ShadowPos = pVehicle->GetPosition();
        CVector CamPos = TheCamera.GetPosition();

        float DistSqr =
            (ShadowPos.x - CamPos.x) * (ShadowPos.x - CamPos.x) + (ShadowPos.y - CamPos.y) * (ShadowPos.y - CamPos.y);
        if (CCutsceneMgr::IsCutsceneRunning())
            DistSqr /= TheCamera.LODDistMultiplier * TheCamera.LODDistMultiplier * 4.0f;

        float fMAX_SHADOW_DISTANCE;
        bool bDrawShadow = false;
        switch (VehicleShadowType)
        {
        case VEHICLE_SHADOW_PLANE:
        case VEHICLE_SHADOW_RCBARON:
            if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
            break;
        case VEHICLE_SHADOW_HUGEPLANE:
            if (DistSqr < VEHICLE_SHADOW_HUGEPLANE_DIST * VEHICLE_SHADOW_HUGEPLANE_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_HUGEPLANE_DIST;
            break;
        case VEHICLE_SHADOW_HELI:
            if (DistSqr < VEHICLE_SHADOW_FLYING_DIST * VEHICLE_SHADOW_FLYING_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_FLYING_DIST;
            break;
        default:
            if (DistSqr < VEHICLE_SHADOW_DIST * VEHICLE_SHADOW_DIST)
                bDrawShadow = true;
            fMAX_SHADOW_DISTANCE = VEHICLE_SHADOW_DIST;
            break;
        }

        if (bDrawShadow)
        {
            const float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength;
            if (Dist < fMAX_SHADOW_DISTANCE * 0.75f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() *
                                 (1.0f - (Dist - fMAX_SHADOW_DISTANCE * 0.75f) / (fMAX_SHADOW_DISTANCE * 0.25f));

            const uint32 ModelIndex = pVehicle->GetModelIndex();
            CColModel *pColModel = &pVehicle->GetColModel();
            float ShadowLength = pColModel->GetBoundBoxMax().y - pColModel->GetBoundBoxMin().y;
            float ShadowWidth = pColModel->GetBoundBoxMax().x - pColModel->GetBoundBoxMin().x;
            float DisplaceScale = 1.0f;

            switch (ModelIndex)
            {
            case MODEL_RCRAIDER:
            case MODEL_RCGOBLIN:
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.0f;
                DisplaceScale = 0.2f;
                break;
            case MODEL_LEVIATHN:
            case MODEL_HUNTER:
            case MODEL_SEASPAR:
            case MODEL_SPARROW:
            case MODEL_MAVERICK:
            case MODEL_POLMAV:
                ShadowWidth *= 3.0f;
                ShadowLength *= 1.4f;
                DisplaceScale = 0.5f;
                break;
            case MODEL_PIZZABOY:
            case MODEL_PCJ600:
            case MODEL_FAGGIO:
            case MODEL_BMX:
            case MODEL_BIKE:
            case MODEL_MTBIKE:
            case MODEL_FCR900:
            case MODEL_NRG500:
                ShadowLength *= 1.2f;
                DisplaceScale = 0.05f;
                break;
            case MODEL_FREEWAY:
            case MODEL_SANCHEZ:
            case MODEL_COPBIKE:
                ShadowLength *= 1.5f;
                DisplaceScale = 0.03f;
                break;
            case (UInt32)-2:
                ShadowLength *= 0.9f;
                ShadowWidth *= 0.4f;
                break;
            case MODEL_VORTEX:
                return;
            }

            float Displace = (ShadowLength * 0.5f - pColModel->GetBoundBoxMax().y) * DisplaceScale;
            ShadowPos.x -= pVehicle->GetMatrix().GetForward().x * Displace;
            ShadowPos.y -= pVehicle->GetMatrix().GetForward().y * Displace;

            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
            {
                const float _1_8_rad = 16.0f / PI;
                CBike *pBike = (CBike *)pVehicle;
                float scale = 1.0f;
                scale += CMaths::Abs(pBike->RideAnimData.m_fLeanAngle) * _1_8_rad;
                // a bike left lying on its side: its shadow stretches with the tilt
                if (pVehicle->GetStatus() == STATUS_ABANDONED)
                {
                    float fZet = CMaths::Abs(pVehicle->GetMatrix().GetRight().z);
                    if (fZet > 0.6f)
                        scale = scale + fZet * 4.0f;
                }
                ShadowWidth *= scale;
                pShadowTexture = gpShadowBikeTex;
                break;
            }
            case VEHICLE_SHADOW_HELI:
                pShadowTexture = gpShadowHeliTex;
                if (pVehicle == FindPlayerVehicle())
                    ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                break;
            case VEHICLE_SHADOW_PLANE:
            case VEHICLE_SHADOW_HUGEPLANE:
                pShadowTexture = gpShadowBaronTex;
                ShadowStrength = CTimeCycle::GetShadowStrength();
                if (pVehicle == FindPlayerVehicle())
                    ShadowDepth = VEHICLE_SHADOW_PLAYER_FLYING_DEPTH;
                break;
            case VEHICLE_SHADOW_RCBARON:
                pShadowTexture = gpShadowBaronTex;
                ShadowLength *= 1.5f;
                ShadowWidth *= 2.2f;
                break;
            case VEHICLE_SHADOW_CAR:
                pShadowTexture = gpShadowCarTex;
                break;
            }

            CVector2D ParamL, ParamW;
            ParamL.x = pVehicle->GetMatrix().GetForward().x;
            ParamL.y = pVehicle->GetMatrix().GetForward().y;

            CVector worldUpVec(0.0f, 0.0f, 1.0f);
            CVector carRightVec = CrossProduct(pVehicle->GetMatrix().GetForward(), worldUpVec);

            ParamW.x = carRightVec.x;
            ParamW.y = carRightVec.y;

            float lengthParamW = CMaths::Sqrt(ParamW.x * ParamW.x + ParamW.y * ParamW.y);
            if (lengthParamW < 0.5f)
            {
                ParamW.x = ParamW.x / lengthParamW * 0.5f;
                ParamW.y = ParamW.y / lengthParamW * 0.5f;
            }
            if (pVehicle->GetMatrix().GetUp().z < 0.0f)
            {
                ParamW.x = -ParamW.x;
                ParamW.y = -ParamW.y;
            }

            switch (VehicleShadowType)
            {
            case VEHICLE_SHADOW_BIKE:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.6f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            case VEHICLE_SHADOW_HELI:
                if (CMaths::Abs(pVehicle->GetMatrix().GetRight().z) > 0.57f)
                {
                    ParamW.x = pVehicle->GetMatrix().GetUp().x;
                    ParamW.y = pVehicle->GetMatrix().GetUp().y;
                }
                if (CMaths::Abs(pVehicle->GetMatrix().GetForward().z) > 0.57f)
                {
                    ParamL.x = pVehicle->GetMatrix().GetUp().x;
                    ParamL.y = pVehicle->GetMatrix().GetUp().y;
                }
                break;
            default:
                break;
            }

            bool bIsPlayerVehicle = false;
            if (pVehicle->m_nVehicleFlags.bIsRCVehicle)
                bIsPlayerVehicle = true;
            else
                bIsPlayerVehicle = (pVehicle == FindPlayerVehicle());

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC caches the shadow
            // as a static one, kept until the car has gone 0.1 m from it, when it moves less than that in a frame:
            // below 2.5 m/s at 25 fps but below 30 m/s at 300, where moving cars' shadows trail them in steps. Here
            // the test is on a frame of PC's 25 fps (2.0 of time step), so at 25 fps nothing changes
            if (pVehicle->m_vecMoveSpeed.Magnitude() * SHADOW_MOVING_FRAME_TIME_STEP > 0.1f || bIsPlayerVehicle)
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f),
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
                else
                {
                    StoreShadowToBeRendered(SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                            ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                            -(ShadowWidth * 0.5f) * ParamW.x, -(ShadowWidth * 0.5f) * ParamW.y,
                                            ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, ShadowDepth,
                                            bIsPlayerVehicle, 1.0f, NULL, bIsPlayerVehicle);
                }
            }
            else
            {
                if (pVehicle->GetMatrix().GetUp().z > 0.0f)
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      ParamW.x * (ShadowWidth * 0.5f), ParamW.y * (ShadowWidth * 0.5f), ShadowStrength,
                                      ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f, false, 0.1f);
                }
                else
                {
                    StoreStaticShadow((u_native)pVehicle + 1, SHAD_TYPE_DARK, pShadowTexture, &ShadowPos,
                                      ParamL.x * (ShadowLength * 0.5f), ParamL.y * (ShadowLength * 0.5f),
                                      -(ShadowWidth * 0.5f) * ParamW.x, -(ShadowWidth * 0.5f) * ParamW.y,
                                      ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.5f, 1.0f, 0.0f,
                                      false, 0.1f);
                }
            }
        }
    }
}

// PC's isn't Android's: it fades by distance itself, skips the camera test from the top-down cameras and in cutscenes,
// and a moving car or the player's gets its light stored to be rendered rather than as a static shadow
void CShadows::StoreCarLightShadow(CVehicle *pCar, s_native ID, RwTexture *pTexture, CVector *pShadowPos, float ForwardX,
                                   float ForwardY, float SideX, float SideY, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float Radius)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 1 || (pspTune.shadows == 1 && pCar != FindPlayerVehicle()))
        return;
#endif
    CVector CamPos = TheCamera.GetPosition();
    float DistSqr = (pShadowPos->x - CamPos.x) * (pShadowPos->x - CamPos.x) +
                    (pShadowPos->y - CamPos.y) * (pShadowPos->y - CamPos.y);
    bool bRenderAlways = TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOPDOWN ||
                       TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_TOP_DOWN_PED ||
                       CCutsceneMgr::IsCutsceneRunning();

    if (DistSqr < CAR_LIGHT_SHADOW_DIST * CAR_LIGHT_SHADOW_DIST || bRenderAlways)
    {
        if (bRenderAlways || (pShadowPos->x - TheCamera.GetPosition().x) * TheCamera.CamFrontXNorm +
                                   (pShadowPos->y - TheCamera.GetPosition().y) * TheCamera.CamFrontYNorm >
                               -Radius)
        {
            float Dist = CMaths::Sqrt(DistSqr);
            if (!(Dist < 27.0f * 0.75f) && !bRenderAlways)
            {
                float Strength = 1.0f - (Dist - 18.0f) * (1.0f / 9.0f);
                Red = Red * Strength;
                Green = Green * Strength;
                Blue = Blue * Strength;
            }

            // A fix of PC's own frame-rate dependence (#4956, GTA_FIXES: the wiki's Fixes page). PC caches the light's
            // pool as a static shadow, kept until the car has gone 0.4 m from it, when the car moves less than that in
            // a frame: below 10 m/s at 25 fps but below 56 m/s at 140 and 120 m/s at 300, so moving cars' headlight
            // pools trailed them by up to 0.4 m and moved in steps. Here the test is on a frame of PC's 25 fps (2.0 of
            // time step), so at 25 fps nothing changes
            if (pCar->m_vecMoveSpeed.Magnitude() * SHADOW_MOVING_FRAME_TIME_STEP > 0.4f || pCar == FindPlayerVehicle())
            {
                StoreShadowToBeRendered(SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY, SideX, SideY,
                                        128, Red, Green, Blue, 6.0f, false, 1.0f, NULL,
                                        pCar == FindPlayerVehicle());
            }
            else
            {
                StoreStaticShadow((u_native)pCar + ID, SHAD_TYPE_ADDITIVE, pTexture, pShadowPos, ForwardX, ForwardY,
                                  SideX, SideY, 128, Red, Green, Blue, 6.0f, 1.0f, 0.0f, false, 0.4f);
            }
        }
    }
}

float MAX_DISTANCE_PED_SHADOWS = 15.0f;
float MAX_DISTANCE_PED_SHADOWS_SQR = MAX_DISTANCE_PED_SHADOWS * MAX_DISTANCE_PED_SHADOWS;

void CShadows::StoreShadowForPedObject(CEntity *pPed, float ShadowDisplacementX, float ShadowDisplacementY,
                                       float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 1 || (pspTune.shadows == 1 && pPed != FindPlayerPed()))
        return;
#endif
    CVector ShadowPos;
    ((CPed *)pPed)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);
    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < MAX_DISTANCE_PED_SHADOWS_SQR)
    {
        CEntity *pPlayer = FindPlayerPed();
        bool bIsPlayer = pPlayer == pPed;
        // the original compares again here rather than testing bIsPlayer
        if (pPed == pPlayer || TheCamera.IsSphereVisible(pPed->GetPosition(), 2.0f))
        {
            float Dist = CMaths::Sqrt(DistSqr);
            Int16 ShadowStrength;
            if (Dist < MAX_DISTANCE_PED_SHADOWS * 0.5f)
                ShadowStrength = CTimeCycle::GetShadowStrength();
            else
                ShadowStrength = CTimeCycle::GetShadowStrength() *
                                 (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));

            ShadowPos.x += ShadowDisplacementX;
            ShadowPos.y += ShadowDisplacementY;

            StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowPedTex, &ShadowPos, ShadowFrontX, ShadowFrontY, ShadowSideX,
                                    ShadowSideY, ShadowStrength, ShadowStrength, ShadowStrength, ShadowStrength, 4.0f,
                                    false, 1.0f, NULL, bIsPlayer);
        }
    }
}

// libGTASA puts both operations of each of StoreRealTimeShadow's angle conversions (rows 1326:22, 1327:23) at one
// column, the right-hand side's start: Maths.h's RADTODEG (was its expansion, `((x) * 180.0f / PI)`, written out)

// PC's returns nothing (it never sets al), so it's void here. The angles go through RADTODEG's brackets, and with the
// parentheses round the first 2.5 product they give the scheduling round CalcPedShadowValues; the scale is a literal
// 1.5f on PC
void CShadows::StoreRealTimeShadow(CPhysical *pPhysical, float ShadowDisplacementX, float ShadowDisplacementY,
                                   float ShadowFrontX, float ShadowFrontY, float ShadowSideX, float ShadowSideY)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 2)
        return;
#endif
    CRealTimeShadow *pRealTimeShadow = pPhysical->m_pRealTimeShadow;
    if (!pRealTimeShadow)
        return;

    CVector ShadowPos = pPhysical->GetPosition();
    // ME (#3296): libGTASA's oldZ is mobile's clamp of the root bone's height and its 0.85 drop here (Android's text);
    // PC takes the bone position as it is (rvn2, 2026-11-21)
    if (pPhysical->GetIsTypePed())
        ((CPed *)pPhysical)->GetBonePosition(ShadowPos, BONETAG_ROOT, false);

    float DistSqr = (ShadowPos.x - TheCamera.GetPosition().x) * (ShadowPos.x - TheCamera.GetPosition().x) +
                    (ShadowPos.y - TheCamera.GetPosition().y) * (ShadowPos.y - TheCamera.GetPosition().y);
    if (DistSqr < MAX_DISTANCE_PED_SHADOWS_SQR &&
        (pPhysical == FindPlayerPed() || TheCamera.IsSphereVisible(ShadowPos, 2.0f)))
    {
        float Dist = CMaths::Sqrt(DistSqr);
        Int16 ShadowStrength;
        if (Dist < MAX_DISTANCE_PED_SHADOWS * 0.5f)
        {
            ShadowStrength = CTimeCycle::GetShadowStrength();
        }
        else
        {
            ShadowStrength = CTimeCycle::GetShadowStrength() *
                             (1.0f - (Dist - MAX_DISTANCE_PED_SHADOWS * 0.5f) / (MAX_DISTANCE_PED_SHADOWS * 0.5f));
        }
        ShadowStrength = ShadowStrength * (pRealTimeShadow->m_fadeVal * 0.01f);

        RwTexture *pTexture = pRealTimeShadow->GetShadowRwTexture();

        RwRGBA borderColor = {0, 0, 0, 255};
        pRealTimeShadow->DrawBorderAroundTexture(borderColor);

        CVector sunVec = -CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue];
        // ME (#3296): libGTASA's modLength is mobile's limit on the sun's elevation here (Android's text), which PC
        // doesn't have (rvn2, 2026-11-21)
        float azimuth = RADTODEG(CMaths::ATan2(sunVec.x, sunVec.y));
        float elevation = RADTODEG(CMaths::ATan2(sunVec.y, sunVec.z));
        RwFrame *pLightFrame = pRealTimeShadow->SetLightProperties(azimuth, -elevation, true);

        CVector dir(RwFrameGetMatrix(pLightFrame)->at);
        dir.Normalise();

        CalcPedShadowValues(dir, &ShadowFrontX, &ShadowFrontY, &ShadowSideX, &ShadowSideY,
                            &ShadowDisplacementX, &ShadowDisplacementY);
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
        // libGTASA's row 1336 has no bracket here (its multiply at 39, 23 columns after the `-=` at
        // 16, as on the y line's 1337, and as Android writes it); without it cl 13 gives 9 other bytes
        ShadowPos.x -= (ShadowDisplacementX * 2.5f);
        ShadowPos.y -= ShadowDisplacementY * 2.5f;

        // ME (#3296): libGTASA's SHADOW_SCALE_FACTOR is mobile's choice of 1.5 for peds and 2.25 for vehicles
        // (Android's text); PC scales every real-time shadow by 1.5 (rvn2, 2026-11-21)
        StoreShadowToBeRendered(SHAD_TYPE_MASKCOLOR, pTexture, &ShadowPos, ShadowFrontX * 1.5f, ShadowFrontY * 1.5f,
                                ShadowSideX * 1.5f, ShadowSideY * 1.5f, ShadowStrength, ShadowStrength,
                                ShadowStrength, ShadowStrength, 4.0f, false, 1.0f, pRealTimeShadow, false);
    }
}

void CShadows::StoreShadowForTree(CEntity *pTree)
{
}

// PC starts with AreStencilShadowsEnabled, which Android doesn't have, and the displacements' bracket closes after the half length
// (-(Length * 0.5f) * sun) where Android's goes round the whole product: with a bracket round the product cl has a
// bracket pseudo-instruction between each fmul and its fchs, which holds the x87 chain back in the scheduler and lets
// the intensity's division in ahead of it (45 bytes).
void CShadows::StoreShadowForPole(CEntity *pPole, float OffsetX, float OffsetY, float ShiftUp, float Length,
                                  float Width, UInt32 Number)
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 2)
        return;
#endif
    if (AreStencilShadowsEnabled())
        return;

    if (CTimeCycle::GetPoleShadowStrength() == 0)
        return;

    {
        CVector ShadowPos;
        float DisplacementX, DisplacementY;
        Int32 ShadowStrength;

        if (pPole->HasFullTransform() && pPole->GetMatrix().GetUp().z < 0.5f)
            return;

        ShadowStrength = CTimeCycle::GetPoleShadowStrength() * (pPole->GetMatrix().GetUp().z - 0.5f) * 2.0f;

        ShadowPos = pPole->GetPosition();

        ShadowPos.x += pPole->GetMatrix().GetForward().x * OffsetY + pPole->GetMatrix().GetRight().x * OffsetX;
        ShadowPos.y += pPole->GetMatrix().GetForward().y * OffsetY + pPole->GetMatrix().GetRight().y * OffsetX;
        ShadowPos.z += ShiftUp;

        DisplacementX = -(Length * 0.5f) * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].x;
        DisplacementY = -(Length * 0.5f) * CTimeCycle::m_VectorToSun[CTimeCycle::m_CurrentStoredValue].y;
        ShadowPos.x += DisplacementX;
        ShadowPos.y += DisplacementY;

        StoreStaticShadow((u_native)pPole + Number + POLE_SHADOW_ID_OFFSET, SHAD_TYPE_DARK, gpPostShadowTex, &ShadowPos,
                          DisplacementX,
                          DisplacementY, CTimeCycle::m_fShadowSideX[CTimeCycle::m_CurrentStoredValue] * Width,
                          CTimeCycle::m_fShadowSideY[CTimeCycle::m_CurrentStoredValue] * Width,
                          (Int16)(2 * ShadowStrength / 3), 0, 0, 0, 9.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false,
                          0.0f);
    }
}

void CShadows::SetRenderModeForShadowType(UInt8 ShadowType)
{
    switch (ShadowType)
    {
    case SHAD_TYPE_DARK:
    case SHAD_TYPE_OIL:
    case SHAD_TYPE_OIL_BURNING:
    case SHAD_TYPE_OIL_DONE_BURNING:
    case SHAD_TYPE_SCRIPT_OIL:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
        break;
    case SHAD_TYPE_ADDITIVE:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
        break;
    case SHAD_TYPE_MASKCOLOR:
        RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDZERO);
        RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCCOLOR);
        break;
    }
}

// One corner of a quad on the water: U and V are worked out first, each with its own copy of the corner's offset from
// the shadow's centre.
// Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2834).
// U's functional cast `float(... + 1.0f) * 0.5f` is invented. U needs no bracket node (#615) between
// its `+ 1.0f` and its `* 0.5f`, in all four corners: `(... + 1.0f) * 0.5f`, the C-style cast, a unary plus, U split in
// two statements or in a block, `/ 2.0f` and 288 bracket shapes of U all keep it. A by-value inline halving it leaves
// none either, but the original has no copy of one. The water pass is PC-only, so libGTASA has no rows for it either way.

#define WATER_SHADOW_VERTEX(N, VX, VY) \
    { \
        float U = float(DotProduct(CVector((float)(VX), (float)(VY), 0.0f) - asShadowsStored[ShadowNum].Coors, CVector(asShadowsStored[ShadowNum].SideX, asShadowsStored[ShadowNum].SideY, 0.0f)) * (1.0f / SideSqr) + 1.0f) * 0.5f; \
        float V = 0.5f - DotProduct(CVector((float)(VX), (float)(VY), 0.0f) - asShadowsStored[ShadowNum].Coors, CVector(asShadowsStored[ShadowNum].ForwardX, asShadowsStored[ShadowNum].ForwardY, 0.0f)) * (1.0f / ForwardSqr) * 0.5f; \
        RwIm3DVertexSetRGBA(&pVertex[N], asShadowsStored[ShadowNum].Red, asShadowsStored[ShadowNum].Green, \
                            asShadowsStored[ShadowNum].Blue, (UInt8)(asShadowsStored[ShadowNum].Brightness * 0.6f)); \
        RwIm3DVertexSetU(&pVertex[N], U); \
        RwIm3DVertexSetV(&pVertex[N], V); \
        RwIm3DVertexSetPos(&pVertex[N], (float)(VX), (float)(VY), Z + 0.06f); \
    }

// Matches (a70, 2026-11-16) with the two parts s70 found (#2831), both tagged under #2834: U's functional cast in the
// water corners (an invented inline H round U until 2026-11-24), and MaxDeltaX/MaxDeltaY declared at function scope.
// Without them it was 750 bytes off, all of it order in the four corners: cl 13's scheduler cut corner 0's region a
// node early (U's inner #615), and corner 0's V dot product took its x term first (its y members' $T numbers came two
// locals-class symbols too high). The main pass is Android's.
// PC has no skipDraw or useFullAlpha and takes no argument (Android's renderAdditive; Main.cpp's calls push nothing):
// every shadow is drawn and the list is always emptied.
// It adds a pass that draws each shadow stored OnWater onto the water's waves, in 2 by 2 quads
void CShadows::RenderStoredShadows()
{
    CVector ShadowPos;
    CColPoint TestColPoint;
    UInt8 lightingMult;
    // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #2834).
    // libGTASA's DWARF declares MaxDeltaX and MaxDeltaY inside the RenderShadowNum block (lines
    // 1659/1660), and this contradicts it. Declared here they leave two locals-class symbols fewer ahead of the first
    // water corner, which gives its V dot product the original's term order. Dropping TestColPoint (DWARF line 1573,
    // function scope) does the same; that would remove a local the DWARF lists, so the scope move is kept.
    float MaxDeltaX, MaxDeltaY;

    RenderBuffer::ClearRenderBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
        asShadowsStored[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < ShadowsStoredToBeRendered; ShadowNum++)
    {
        if (asShadowsStored[ShadowNum].bRendered == false)
        {
            SetRenderModeForShadowType(asShadowsStored[ShadowNum].Type);

            RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(asShadowsStored[ShadowNum].pTex));

            for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < ShadowsStoredToBeRendered; RenderShadowNum++)
            {
                if (asShadowsStored[ShadowNum].Type == asShadowsStored[RenderShadowNum].Type &&
                    asShadowsStored[ShadowNum].pTex == asShadowsStored[RenderShadowNum].pTex)
                {
                    MaxDeltaX = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardX) +
                                CMaths::Abs(asShadowsStored[RenderShadowNum].SideX);
                    MaxDeltaY = CMaths::Abs(asShadowsStored[RenderShadowNum].ForwardY) +
                                CMaths::Abs(asShadowsStored[RenderShadowNum].SideY);

                    ShadowPos = asShadowsStored[RenderShadowNum].Coors;

                    float XMin = ShadowPos.x - MaxDeltaX;
                    float XMax = ShadowPos.x + MaxDeltaX;
                    float YMin = ShadowPos.y - MaxDeltaY;
                    float YMax = ShadowPos.y + MaxDeltaY;

                    int32 nLeft = MAX((Int32)SECTOR_FROM_COORD(XMin), 0);
                    int32 nBottom = MAX((Int32)SECTOR_FROM_COORD(YMin), 0);
                    int32 nRight = MIN((Int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
                    int32 nTop = MIN((Int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

                    CWorld::AdvanceCurrentScanCode();

                    CStoredShadow *pShadow = &asShadowsStored[RenderShadowNum];

                    for (int32 LoopY = nBottom; LoopY <= nTop; LoopY++)
                    {
                        for (int32 LoopX = nLeft; LoopX <= nRight; LoopX++)
                        {
                            CSector &sector = CWorld::GetSector(LoopX, LoopY);
                            if (pShadow->pRealTimeShadow)
                            {
                                CastRealTimeShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                             &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                             pShadow->SideX, pShadow->SideY, pShadow->Brightness,
                                                             pShadow->Red, pShadow->Green, pShadow->Blue,
                                                             pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                             pShadow->pRealTimeShadow, &lightingMult);
                            }
                            else if (pShadow->bIsPlayer)
                            {
                                CastPlayerShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                           &ShadowPos, pShadow->ForwardX, pShadow->ForwardY,
                                                           pShadow->SideX, pShadow->SideY, pShadow->Brightness,
                                                           pShadow->Red, pShadow->Green, pShadow->Blue,
                                                           pShadow->ShadowDepth, pShadow->TextureScale, NULL,
                                                           &lightingMult, asShadowsStored[ShadowNum].Type);
                            }
                            else
                            {
                                CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax,
                                                     &ShadowPos, pShadow->ForwardX, pShadow->ForwardY, pShadow->SideX,
                                                     pShadow->SideY, pShadow->Brightness, pShadow->Red,
                                                     pShadow->Green, pShadow->Blue, pShadow->ShadowDepth,
                                                     pShadow->TextureScale, NULL, &lightingMult,
                                                     asShadowsStored[ShadowNum].Type);
                            }
                        }
                    }
                    asShadowsStored[RenderShadowNum].bRendered = true;
                }
            }
            RenderBuffer::RenderStuffInBuffer();
        }

        if (asShadowsStored[ShadowNum].OnWater)
        {
            float WaterZ, BigWaves, SmallWaves;
            if (CWaterLevel::GetWaterLevelNoWaves(ShadowPos.x, ShadowPos.y, ShadowPos.z, &WaterZ, &BigWaves,
                                                  &SmallWaves) &&
                WaterZ < asShadowsStored[ShadowNum].Coors.z)
            {
                MaxDeltaX = CMaths::Abs(asShadowsStored[ShadowNum].ForwardX) +
                            CMaths::Abs(asShadowsStored[ShadowNum].SideX);
                MaxDeltaY = CMaths::Abs(asShadowsStored[ShadowNum].ForwardY) +
                            CMaths::Abs(asShadowsStored[ShadowNum].SideY);

                Int32 MinX = (Int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.x - MaxDeltaX) * 0.5f) * 2;
                Int32 MinY = (Int32)CMaths::Floor((asShadowsStored[ShadowNum].Coors.y - MaxDeltaY) * 0.5f) * 2;
                Int32 MaxX = (Int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.x + MaxDeltaX) * 0.5f) * 2;
                Int32 MaxY = (Int32)CMaths::Ceil((asShadowsStored[ShadowNum].Coors.y + MaxDeltaY) * 0.5f) * 2;

                float ForwardSqr = asShadowsStored[ShadowNum].ForwardX * asShadowsStored[ShadowNum].ForwardX +
                                   asShadowsStored[ShadowNum].ForwardY * asShadowsStored[ShadowNum].ForwardY;
                float SideSqr = asShadowsStored[ShadowNum].SideX * asShadowsStored[ShadowNum].SideX +
                                asShadowsStored[ShadowNum].SideY * asShadowsStored[ShadowNum].SideY;

                RenderBuffer::ClearRenderBuffer();

                for (Int32 X = MinX; X <= MaxX; X += 2)
                {
                    for (Int32 Y = MinY; Y <= MaxY; Y += 2)
                    {
                        RwImVertexIndex *pIndex;
                        RwIm3DVertex *pVertex;
                        RenderBuffer::StartStoring(6, 4, &pIndex, &pVertex);

                        float Z;
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(0, X, Y);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X + 2, Y, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(1, X + 2, Y);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X, Y + 2, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(2, X, Y + 2);
                        Z = WaterZ;
                        CWaterLevel::AddWaveToResult(X + 2, Y + 2, &Z, BigWaves, SmallWaves);
                        WATER_SHADOW_VERTEX(3, X + 2, Y + 2);

                        pIndex[0] = 0;
                        pIndex[1] = 1;
                        pIndex[2] = 2;
                        pIndex[3] = 1;
                        pIndex[4] = 3;
                        pIndex[5] = 2;

                        RenderBuffer::StopStoring();
                    }
                }
                RenderBuffer::RenderStuffInBuffer();
            }
        }
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
    RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLBACK);

    ShadowsStoredToBeRendered = 0;
}

#undef WATER_SHADOW_VERTEX

// PC has no skipDraw here and takes no argument (Android's renderAdditive; Main.cpp's calls push nothing): every shadow
// is drawn
void CShadows::RenderStaticShadows()
{
    RenderBuffer::ClearRenderBuffer();

    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEFOGENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEALPHATESTFUNCTIONREF, (void *)0);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
        aStaticShadows[ShadowNum].bRendered = false;

    for (int32 ShadowNum = 0; ShadowNum < MAX_STATIC_SHADOWS; ShadowNum++)
    {
        if (!aStaticShadows[ShadowNum].pFirstBunch || aStaticShadows[ShadowNum].bRendered)
            continue;

        SetRenderModeForShadowType(aStaticShadows[ShadowNum].Type);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, RwTextureGetRaster(aStaticShadows[ShadowNum].pTex));

        for (int32 RenderShadowNum = ShadowNum; RenderShadowNum < MAX_STATIC_SHADOWS; RenderShadowNum++)
        {
            if (!aStaticShadows[RenderShadowNum].pFirstBunch || aStaticShadows[ShadowNum].Type != aStaticShadows[RenderShadowNum].Type ||
                aStaticShadows[ShadowNum].pTex != aStaticShadows[RenderShadowNum].pTex)
                continue;

            for (CPolyBunch *pCurrentBunch = aStaticShadows[RenderShadowNum].pFirstBunch; pCurrentBunch; pCurrentBunch = pCurrentBunch->pNext)
            {
                uint8 colR, colG, colB;
                AffectColourWithLighting(aStaticShadows[RenderShadowNum].Type, aStaticShadows[RenderShadowNum].lightingMult,
                                         aStaticShadows[RenderShadowNum].Red, aStaticShadows[RenderShadowNum].Green, aStaticShadows[RenderShadowNum].Blue, &colR,
                                         &colG, &colB);

                RwIm3DVertex *pVertices;
                RwImVertexIndex *pIndices;
                RenderBuffer::StartStoring((pCurrentBunch->NumPoints - 2) * 3, pCurrentBunch->NumPoints, &pIndices, &pVertices);
                Int32 QuickAlpha = aStaticShadows[RenderShadowNum].Brightness * (1.0f - CWeather::Foggyness * 0.5f);

                for (int32 C = 0; C < pCurrentBunch->NumPoints; C++)
                {
                    RwIm3DVertexSetRGBA(&pVertices[C], colR, colG, colB, QuickAlpha);
                    RwIm3DVertexSetU(&pVertices[C], pCurrentBunch->nTextureX[C] * 0.005f);
                    RwIm3DVertexSetV(&pVertices[C], pCurrentBunch->nTextureY[C] * 0.005f);
                    RwIm3DVertexSetPos(&pVertices[C], pCurrentBunch->Coors[C].x, pCurrentBunch->Coors[C].y,
                                       pCurrentBunch->Coors[C].z + 0.06f);
                }
                for (int32 C = 0; C < (pCurrentBunch->NumPoints - 2) * 3; C++)
                    pIndices[C] = ShadowIndexList[C];

                RenderBuffer::StopStoring();
            }
            aStaticShadows[RenderShadowNum].bRendered = true;
        }
        RenderBuffer::RenderStuffInBuffer();
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
}

void CShadows::GeneratePolysForStaticShadow(Int16 ShadowNum)
{
    CVector ShadowPos;
    float MaxDeltaX, MaxDeltaY;
    Int32 nLeft, nRight, nTop, nBottom, LoopX, LoopY;
    float XMin, XMax, YMin, YMax;

    MaxDeltaX = CMaths::Abs(aStaticShadows[ShadowNum].ForwardX) + CMaths::Abs(aStaticShadows[ShadowNum].SideX);
    MaxDeltaY = CMaths::Abs(aStaticShadows[ShadowNum].ForwardY) + CMaths::Abs(aStaticShadows[ShadowNum].SideY);

    ShadowPos = aStaticShadows[ShadowNum].Coors;

    XMin = ShadowPos.x - MaxDeltaX;
    XMax = ShadowPos.x + MaxDeltaX;
    YMin = ShadowPos.y - MaxDeltaY;
    YMax = ShadowPos.y + MaxDeltaY;

    nLeft = MAX((Int32)SECTOR_FROM_COORD(XMin), 0);
    nBottom = MAX((Int32)SECTOR_FROM_COORD(YMin), 0);
    nRight = MIN((Int32)SECTOR_FROM_COORD(XMax), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)SECTOR_FROM_COORD(YMax), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CSector &sector = CWorld::GetSector(LoopX, LoopY);
            CastShadowSectorList(sector.GetOverlapBuildingPtrList(), XMin, YMin, XMax, YMax, &ShadowPos,
                                 aStaticShadows[ShadowNum].ForwardX, aStaticShadows[ShadowNum].ForwardY,
                                 aStaticShadows[ShadowNum].SideX, aStaticShadows[ShadowNum].SideY, 0, 0, 0, 0,
                                 aStaticShadows[ShadowNum].ShadowDepth, aStaticShadows[ShadowNum].TextureScale,
                                 &aStaticShadows[ShadowNum].pFirstBunch, &aStaticShadows[ShadowNum].lightingMult, 0);
        }
    }
}

void CShadows::CastShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                    float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness,
                                    UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale,
                                    CPolyBunch **ppBunch, UInt8 *lightingMult, Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea() &&
                pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z <
                            pShadowPos->z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastPlayerShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                          CVector *pShadowPos, float ForwardX, float ForwardY, float SideX, float SideY,
                                          Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue, float ShadowDepth,
                                          float TextureScale, CPolyBunch **ppBunch, UInt8 *lightingMult,
                                          Int32 ShadowType)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && pEntity->IsInCurrentArea() && pEntity->GetMatrix().GetUp().z > 0.97f)
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z <
                            pShadowPos->z)
                    {
                        CastShadowEntityXY(pEntity, XMin, YMin, XMax, YMax, pShadowPos, ForwardX, ForwardY, SideX,
                                           SideY, Brightness, Red, Green, Blue, ShadowDepth, TextureScale, ppBunch,
                                           lightingMult, ShadowType);
                    }
                }
            }
        }
    }
}

void CShadows::CastRealTimeShadowSectorList(CPtrList &list, float XMin, float YMin, float XMax, float YMax,
                                            CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                            float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                            float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                            CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    CPtrNode *pNode = list.GetHeadPtr();
    while (pNode)
    {
        CEntity *pEntity = (CEntity *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();

        if (pEntity->GetScanCode() != CWorld::GetCurrentScanCode())
        {
            pEntity->SetScanCode(CWorld::GetCurrentScanCode());
            if (pEntity->GetUsesCollision() && !pEntity->m_nFlags.bDontCastShadowsOn && pEntity->IsInCurrentArea())
            {
                CRect boundRect = pEntity->GetBoundRect();
                if (XMin < boundRect.right && XMax > boundRect.left && YMin < boundRect.top && YMax > boundRect.bottom)
                {
                    if (pShadowPos->z - ShadowDepth <
                            pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMax().z &&
                        pEntity->GetPosition().z +
                                CModelInfo::GetColModel(pEntity->GetModelIndex()).GetBoundBoxMin().z <
                            pShadowPos->z)
                    {
                        CastShadowEntityXYZ(pEntity, pShadowPos, ForwardX, ForwardY, SideX, SideY, Brightness, Red,
                                            Green, Blue, ShadowDepth, TextureScale, ppBunch, pRealTimeShadow,
                                            lightingMult);
                    }
                }
            }
        }
    }
}

// (last2, 2026-11-15) MATCHED, with ten redundant brackets that only set C2's late-temporary numbers (#2735: accepted
// as readable 2026-11-24; the plane-z loop's nest of four is single pairs since sch, 2026-11-26, see the loop;
// rank arithmetic of #2727, tvhook): ForwardTX's and SideTX's right-hand sides (+1 each to the function walk ahead of the
// plane read, so the plane's array pointer [tv+0] ranks above Tri*10's temp), the first product of the first two
// closing cuts' Distance (+1 each after it, so the edges' net shift stays 0 mod 4), four in the plane-z loop (52
// unroller temps each before the bunch loop, so C*12's temp passes pOurBunch's rank), and two in the second closing cut.
// That cut now stores x before y, as Android's does: the y-first order (orret) gave the same bytes with the members
// swapped, which only the relocations (masked by rank-drafts) show. wl12a's dead `pFromList[Point].z` read and bDebug
// local are no longer needed and are gone.
// (lev, 2026-11-21) Re-measured on main 2abe17a76: without the brackets round ForwardTX's, SideTX's and Points[0]'s
// right-hand sides (Android's text; libGTASA's columns for Points[0]) the function matches; either pair alone, or with
// any of the other six brackets also gone, still differs, so the four are gone and the other six stay tagged.
// (wl12a, 2026-11-15) 19 -> 2 masked instructions with two dead-read probes (since dropped, see above). The plane
// read's `movsx eax, [edx + eax + 4]` needs the array pointer ([tv3629+0], rank 4008h) ranked above Tri*10 (tv3632,
// 8c00h); the bunch copy's `lea ecx, [esi + ebx]` needs C*12's temp (tv8227, 08c0h) above pOurBunch ($477, 3ba0h).
// (num2, 2026-11-15) The triangle test is Android's `CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ())`
// now: the DWARF's Tri block declares only Tri and tri (no plane reference) and inlines CColTrianglePlane::GetNormalZ
// at its line 2674. It gives the same 19 masked instructions as nbix's plane reference did. line-diff pairs every line
// of the three edges and the closing cuts with Android's text at libGTASA's columns ('=' throughout), so no operand
// order or bracket in them has backing; the relative list x / list y shift the rank model below asks for is still
// without a backed source.
// (wl11, 2026-11-15) The tv shift is not enough. tvhook: each edge's loop pointers are strength-reduction temps
// (list x tv6203/6212, list y tv6193/6202, texture tv6186-6208; second edge tv6738-6765, third tv7283-7308), and
// (1 - Interp) is tv3705 (function VN). A list x sum turns round for a shift of 1 or 2 (mod 4) of its pair, but a
// whole-edge shift turns that edge's list y or texture sums too: one whole-right-hand-side bracket moves its edge's
// temps alike (+9 in its own edge, +3 or +11 in the others; +1 everywhere before the loops, +12 after them), and none
// of the 76 single brackets lowers the masked count (19). A rank model, checked against those logs,
// says the original needs, inside the first and third edges, the list x pair moved 1 or 2 past the list y pair (an
// extra strength-reduced temp between them), with the second edge's net shift 0 mod 4. No natural form found.
// (solo101, 2026-11-15) 41 -> 19 instructions (the frame's slots all the original's now): the world transform's x line
// reads pToList[C].x, not TempListX, as libGTASA's columns have it (3040: the first `*` 15 columns after the `=`, 12
// characters of operand, where 3041's y line has TempListX's), and as the original's asm does; TempListX's third
// reference was what put it a slot below EndTri and NumSect. Left: the four Point-first list x sums (708f23, 708fd8,
// 7094a5, 70955e) are C2's second commute of the sum, ranked by its two address temporaries (line 1391: the
// (1 - Interp) product over tv6203 at 103.fcb8 goes before Interp's over tv6212 at 103.3a20), so it's their numbers,
// not the text; the second edge's fxch pair, the plane's [edx + eax] and the bunch copy's lea are operand order too.
// (s24, 2026-11-13) S4 (macro vs CMaths::Min/Max) doesn't apply: the twelve CMaths::Min/Max calls are Android's and
// their code already matches; a sequence diff leaves only the slot pair, the plane's [eax + edx] and the world
// transform's fld st(1)/st(0) choice. Unchanged.
// (ch5, 2026-11-13) 1 to 32 dead locals at the top: none better than none (229 bytes at 1-5, 14 and 32; 2076 to 2570
// at 17-31), so it isn't the function's count of locals.
// (orret, 2026-11-12) 488 -> 229 bytes (28 -> 14 normalised instructions): the second of the three cut points that
// close an edge's loop (Points[] edges two and three) stores the list's y before its x, with the ++ on the x (meaning
// unchanged). y first at the other two, either order at all three, the list lines before the texture ones or the step
// on its own line are worse. Left: the slot pair (esp+48h/44h against 44h/40h), the [eax+edx] vs [edx+eax] order and
// the fld st(1)/st(0) choice in the world transform. Splitting `!pColData || ... == 0` into two returns, dropping
// returns, and gen.py's other generators (one greedy round from here) changed nothing else.
// Android's, but for the normal's compressed z, PointsOnToList zeroed before InOrOut, and Distance tested before InOrOut
// when closing each edge. 0x15 bytes short of the original (0x25 without the parentheses round Points[0]'s two sums), a
// local placed 4 bytes higher (esp+48h against 44h) from +4a8, and the x87 code that interpolates a cut point: in the
// first and third edges' cases the original works out the list's x as Point's term first (fld st(1) twice), where this
// and every texture line take Point - 1's first, and in the second edge it schedules one store pair earlier, with an
// fxch more; the loop paddings after them then differ. Writing the terms the other way round, either factor first, or
// the list lines before the texture ones changed nothing. With Android's InOrOut-first test in the third edge it comes
// out the original's size, but that block then sits after the loop instead of inside it.
// (nbix; num2 replaced the reference with Android's GetNormalZ read, same result) Reading the plane through a
// reference, as the triangle is, took it from 2084 bytes to 488 (the first and
// second edges' interpolation now match, and the size is the original's). Left: a local 4 bytes lower than the
// original's in several slots (TempListX at esp+40h against 4ch), the third edge's interpolation, the x line of the
// world transform (the original multiplies pToList[C].x read from memory, not TempListX), and two base/index orders:
// the plane's [Tri*10 + array] (original [array + Tri*10]) and the bunch loop's Coors[C] lea. Tried without effect:
// each loop's counter shared or block-scoped (one at a time and all), Tri/StartTri/EndTri at the top, a counter of its
// own for the sections loop, the plane as a pointer/const reference/pointer sum, GetNormal through the plane
// (2587 bytes), a NumIndices local for StartStoring (fixes the lea in its inlined test but 2084 bytes), TempListX and
// NormOffSet non-const or at the top, the bunch copy by component or written as pointer sums, valued-locals probes 1-5,
// and the parentheses search (its one keep, ((ShadowZXFormed - ShadowDepth)), is fewer bytes but more instructions)
void CShadows::CastShadowEntityXY(CEntity *pEntity, float XMin, float YMin, float XMax, float YMax, CVector *pShadowPos,
                                  float ForwardX, float ForwardY, float SideX, float SideY, Int16 Brightness, UInt8 Red,
                                  UInt8 Green, UInt8 Blue, float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                  UInt8 *lightingMult, Int32 ShadowType)
{
    static CVector List[2][SHADOW_CLIP_MAX_POINTS];
    static CVector Texture[2][SHADOW_CLIP_MAX_POINTS];
    static CVector Points[4];
    CVector *pToList, *pFromList, *pToTexture, *pFromTexture;
    CVector Vtx1, Vtx2, Vtx3;
    Int32 i, PointsOnToList, PointsOnFromList;
    float DeltaX, DeltaY, Distance, OldDistance, Interp;
    Int16 InOrOut, ToList, FromList;
    // InOrOut's values: the DWARF's anonymous enum, declared in this function (Shadows.cpp:2579)
    enum
    {
        INOROUT_FIRST,  // the polygon's first point
        INOROUT_IN,
        INOROUT_OUT,
    };

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();
    if (!pColData || pColData->m_nNoOfTriangles == 0)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    const float ForwardTX = ForwardX * pEntity->GetMatrix().GetRight().x + ForwardY * pEntity->GetMatrix().GetRight().y;
    const float ForwardTY =
        ForwardX * pEntity->GetMatrix().GetForward().x + ForwardY * pEntity->GetMatrix().GetForward().y;
    const float SideTX = SideX * pEntity->GetMatrix().GetRight().x + SideY * pEntity->GetMatrix().GetRight().y;
    const float SideTY = SideX * pEntity->GetMatrix().GetForward().x + SideY * pEntity->GetMatrix().GetForward().y;
    const float BaseX = pShadowPos->x - pEntity->GetPosition().x;
    const float BaseY = pShadowPos->y - pEntity->GetPosition().y;
    const float BaseTX = BaseX * pEntity->GetMatrix().GetRight().x + BaseY * pEntity->GetMatrix().GetRight().y;
    const float BaseTY = BaseX * pEntity->GetMatrix().GetForward().x + BaseY * pEntity->GetMatrix().GetForward().y;

    Points[0].x = BaseTX + ForwardTX - SideTX;
    Points[0].y = BaseTY + ForwardTY - SideTY;
    Points[1].x = BaseTX + ForwardTX + SideTX;
    Points[1].y = BaseTY + ForwardTY + SideTY;
    Points[2].x = BaseTX - ForwardTX + SideTX;
    Points[2].y = BaseTY - ForwardTY + SideTY;
    Points[3].x = BaseTX - ForwardTX - SideTX;
    Points[3].y = BaseTY - ForwardTY - SideTY;

    const float ShadowZXFormed = pShadowPos->z - pEntity->GetPosition().z;

    float MinTX, MaxTX, MinTY, MaxTY;

    MinTX = CMaths::Min(CMaths::Min(Points[0].x, Points[1].x), CMaths::Min(Points[2].x, Points[3].x));
    MaxTX = CMaths::Max(CMaths::Max(Points[0].x, Points[1].x), CMaths::Max(Points[2].x, Points[3].x));
    MinTY = CMaths::Min(CMaths::Min(Points[0].y, Points[1].y), CMaths::Min(Points[2].y, Points[3].y));
    MaxTY = CMaths::Max(CMaths::Max(Points[0].y, Points[1].y), CMaths::Max(Points[2].y, Points[3].y));

    Int32 NumSect = pColData->m_useColModelSections ? pColData->GetNoOfColModelSections() : 1;

    for (i = 0; i < NumSect; i++)
    {
        bool bDoThisSegment = true;
        Int32 StartTri, EndTri;
        if (pColData->m_useColModelSections)
        {
            const CColModelSection &section = pColData->GetColModelSection(i);
            if (MaxTX > section.bb.m_vecMin.x && MinTX < section.bb.m_vecMax.x && MaxTY > section.bb.m_vecMin.y &&
                MinTY < section.bb.m_vecMax.y)
            {
                StartTri = section.startIndex;
                EndTri = section.endIndex + 1;
            }
            else
                bDoThisSegment = false;
        }
        else
        {
            StartTri = 0;
            EndTri = pColData->m_nNoOfTriangles;
        }

        if (bDoThisSegment)
        {
            for (int32 Tri = StartTri; Tri < EndTri; Tri++)
            {
                if (CMaths::Abs(pColData->m_pTrianglePlaneArray[Tri].GetNormalZ()) > 0.1f)
                {
                    CColTriangle &tri = pColData->m_pTriangleArray[Tri];
                    pColData->GetTrianglePoint(Vtx1, tri.m_nIndex1);
                    pColData->GetTrianglePoint(Vtx2, tri.m_nIndex2);
                    pColData->GetTrianglePoint(Vtx3, tri.m_nIndex3);

                    if (Vtx1.x > MinTX || Vtx2.x > MinTX || Vtx3.x > MinTX)
                        if (Vtx1.x < MaxTX || Vtx2.x < MaxTX || Vtx3.x < MaxTX)
                            if (Vtx1.y > MinTY || Vtx2.y > MinTY || Vtx3.y > MinTY)
                                if (Vtx1.y < MaxTY || Vtx2.y < MaxTY || Vtx3.y < MaxTY)
                                    if (Vtx1.z < ShadowZXFormed || Vtx2.z < ShadowZXFormed || Vtx3.z < ShadowZXFormed)
                                        if (Vtx1.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx2.z > (ShadowZXFormed - ShadowDepth) ||
                                            Vtx3.z > (ShadowZXFormed - ShadowDepth))
                                        {
                                            List[0][0].x = Points[0].x;
                                            List[0][0].y = Points[0].y;
                                            List[0][1].x = Points[1].x;
                                            List[0][1].y = Points[1].y;
                                            List[0][2].x = Points[2].x;
                                            List[0][2].y = Points[2].y;
                                            List[0][3].x = Points[3].x;
                                            List[0][3].y = Points[3].y;
                                            Texture[0][0].x = 0.0f;
                                            Texture[0][0].y = 0.0f;
                                            Texture[0][1].x = 1.0f;
                                            Texture[0][1].y = 0.0f;
                                            Texture[0][2].x = 1.0f;
                                            Texture[0][2].y = 1.0f;
                                            Texture[0][3].x = 0.0f;
                                            Texture[0][3].y = 1.0f;

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            PointsOnFromList = 4;
                                            ToList = 1;
                                            FromList = 0;

                                            pToList = List[ToList];
                                            pFromList = List[FromList];
                                            pToTexture = Texture[ToList];
                                            pFromTexture = Texture[FromList];

                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx2.x - Vtx1.x;
                                                DeltaY = Vtx2.y - Vtx1.y;
                                                Distance = (pFromList[Point].x - Vtx1.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx1.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx1.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx1.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            // the brackets round the first product order the loads
                                            Distance =
                                                ((pFromList[0].x - Vtx1.x) * DeltaY) - (pFromList[0].y - Vtx1.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx1.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx1.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x =
                                                    pFromList[0].x * Interp +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx3.x - Vtx2.x;
                                                DeltaY = Vtx3.y - Vtx2.y;
                                                Distance = (pFromList[Point].x - Vtx2.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx2.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx2.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx2.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            // the brackets round the first product order the loads
                                            Distance =
                                                ((pFromList[0].x - Vtx2.x) * DeltaY) - (pFromList[0].y - Vtx2.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx2.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx2.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                // the brackets round the x line's first product and the y line's second order the loads
                                                pToList[PointsOnToList].x =
                                                    (pFromList[0].x * Interp) +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    (pFromList[PointsOnFromList - 1].y * (1.0f - Interp));
                                            }

                                            PointsOnFromList = PointsOnToList;
                                            FromList = ToList;
                                            ToList = 1 - ToList;
                                            pFromList = List[FromList];
                                            pToList = List[ToList];
                                            pFromTexture = Texture[FromList];
                                            pToTexture = Texture[ToList];

                                            PointsOnToList = 0;
                                            InOrOut = INOROUT_FIRST;
                                            for (int32 Point = 0; Point < PointsOnFromList; Point++)
                                            {
                                                DeltaX = Vtx1.x - Vtx3.x;
                                                DeltaY = Vtx1.y - Vtx3.y;
                                                Distance = (pFromList[Point].x - Vtx3.x) * DeltaY -
                                                           (pFromList[Point].y - Vtx3.y) * DeltaX;
                                                if (Distance > 0.0f)
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_FIRST:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_IN:
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    case INOROUT_OUT:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].x = pFromTexture[Point].x;
                                                        pToTexture[PointsOnToList].y = pFromTexture[Point].y;
                                                        pToList[PointsOnToList].x = pFromList[Point].x;
                                                        pToList[PointsOnToList++].y = pFromList[Point].y;
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_IN;
                                                }
                                                else
                                                {
                                                    switch (InOrOut)
                                                    {
                                                    case INOROUT_IN:
                                                        OldDistance = (pFromList[Point - 1].x - Vtx3.x) * DeltaY -
                                                                      (pFromList[Point - 1].y - Vtx3.y) * DeltaX;
                                                        Interp = CMaths::Abs(OldDistance) /
                                                                 (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                        pToTexture[PointsOnToList].x =
                                                            pFromTexture[Point].x * Interp +
                                                            pFromTexture[Point - 1].x * (1.0f - Interp);
                                                        pToTexture[PointsOnToList].y =
                                                            pFromTexture[Point].y * Interp +
                                                            pFromTexture[Point - 1].y * (1.0f - Interp);
                                                        pToList[PointsOnToList].x =
                                                            pFromList[Point].x * Interp +
                                                            pFromList[Point - 1].x * (1.0f - Interp);
                                                        pToList[PointsOnToList++].y =
                                                            pFromList[Point].y * Interp +
                                                            pFromList[Point - 1].y * (1.0f - Interp);
                                                        break;
                                                    }
                                                    InOrOut = INOROUT_OUT;
                                                }
                                            }
                                            Distance =
                                                (pFromList[0].x - Vtx3.x) * DeltaY - (pFromList[0].y - Vtx3.y) * DeltaX;
                                            if ((Distance > 0.0f && InOrOut == INOROUT_OUT) ||
                                                (Distance <= 0.0f && InOrOut == INOROUT_IN))
                                            {
                                                OldDistance = (pFromList[PointsOnFromList - 1].x - Vtx3.x) * DeltaY -
                                                              (pFromList[PointsOnFromList - 1].y - Vtx3.y) * DeltaX;
                                                Interp = CMaths::Abs(OldDistance) /
                                                         (CMaths::Abs(OldDistance) + CMaths::Abs(Distance));
                                                pToTexture[PointsOnToList].x =
                                                    pFromTexture[0].x * Interp +
                                                    pFromTexture[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToTexture[PointsOnToList].y =
                                                    pFromTexture[0].y * Interp +
                                                    pFromTexture[PointsOnFromList - 1].y * (1.0f - Interp);
                                                pToList[PointsOnToList].x =
                                                    pFromList[0].x * Interp +
                                                    pFromList[PointsOnFromList - 1].x * (1.0f - Interp);
                                                pToList[PointsOnToList++].y =
                                                    pFromList[0].y * Interp +
                                                    pFromList[PointsOnFromList - 1].y * (1.0f - Interp);
                                            }

                                            if (PointsOnToList >= 3)
                                            {
                                                CVector normal;
                                                pColData->m_pTrianglePlaneArray[Tri].GetNormal(normal);
                                                const float NormOffSet = DotProduct(normal, Vtx1);
                                                // The products' operands are the original's order, where Android has
                                                // normal's first: libGTASA's 3030-3031 put each `*` after pToList[C]'s
                                                // member (3030: `.x` at 42, `*` at 44, `+` at 55). The single bracket
                                                // pairs here and in the world transform below (each product, the
                                                // two-product sum and this whole right-hand side) aren't in libGTASA's
                                                // columns: cl 13 needs their paren nodes, copied five times by the
                                                // unroller here, for the bunch loop's C * 12 temporary to rank above
                                                // pOurBunch at +129a (tv8491; 8447 or more is needed). Without this
                                                // whole-RHS pair or without the transform's pairs it is 1 byte at
                                                // +129a; with none of them, 2076 bytes from +4e.
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C].z = (-(((pToList[C].x * normal.x) +
                                                                       (pToList[C].y * normal.y)) -
                                                                      NormOffSet) /
                                                                    normal.z);

                                                // Fix from SilentPatch (MIT, by Silent): the shadow's points go back
                                                // to the world through the entity's whole matrix. PC takes only the
                                                // right and forward vectors' x and y and adds the height unturned, so
                                                // on an object rotated about X or Y (a ramp, a tilted roof) the shadow
                                                // or light landed beside the surface or hung in the air
                                                for (int32 C = 0; C < PointsOnToList; C++)
                                                    pToList[C] = pEntity->GetMatrix() * pToList[C];

                                                *lightingMult = pColData->m_pTriangleArray[Tri].m_nLighting;

                                                if (ppBunch)
                                                {
                                                    if (pEmptyBunchList)
                                                    {
                                                        CPolyBunch *pOurBunch = pEmptyBunchList;
                                                        pEmptyBunchList = pEmptyBunchList->pNext;
                                                        pOurBunch->pNext = *ppBunch;
                                                        *ppBunch = pOurBunch;
                                                        pOurBunch->NumPoints = PointsOnToList;
                                                        for (int32 C = 0; C < PointsOnToList; C++)
                                                        {
                                                            pOurBunch->Coors[C] = pToList[C];
                                                            pOurBunch->nTextureX[C] = pToTexture[C].x * 200.0f;
                                                            pOurBunch->nTextureY[C] = pToTexture[C].y * 200.0f;
                                                        }
                                                    }
                                                }
                                                else
                                                {
                                                    RwIm3DVertex *pVertices;
                                                    RwImVertexIndex *pIndices;
                                                    RenderBuffer::StartStoring((PointsOnToList - 2) * 3, PointsOnToList,
                                                                               &pIndices, &pVertices);
                                                    uint8 colR, colG, colB;
                                                    AffectColourWithLighting(ShadowType, *lightingMult, Red, Green,
                                                                             Blue, &colR, &colG, &colB);
                                                    for (int32 C = 0; C < PointsOnToList; C++)
                                                    {
                                                        RwIm3DVertexSetRGBA(&pVertices[C], colR, colG, colB,
                                                                            Brightness);
                                                        RwIm3DVertexSetU(&pVertices[C], pToTexture[C].x * TextureScale);
                                                        RwIm3DVertexSetV(&pVertices[C], pToTexture[C].y * TextureScale);
                                                        RwIm3DVertexSetPos(&pVertices[C], pToList[C].x, pToList[C].y,
                                                                           pToList[C].z + 0.06f);
                                                    }
                                                    for (int32 C = 0; C < (PointsOnToList - 2) * 3; C++)
                                                        pIndices[C] = ShadowIndexList[C];
                                                    RenderBuffer::StopStoring();
                                                }
                                            }
                                        }
                }
            }
        }
    }
}

struct ProjectionParam
{
    RwV3d at;  // 0x0
    RwMatrix invShdMatrix;  // 0xc
    RwUInt8 shadowValue;  // 0x4c
    RwBool fade;  // 0x50
    RwUInt32 numIm3DBatch;  // 0x54
    RwMatrix AtomicLTM;  // 0x58
};

// sub_709cf0. PC's doesn't push the triangle out along its normal again before projecting it, and lifts each vertex by
// 0.06. Only CastShadowEntityXYZ calls it, so cl gives it the triangle in ebx, the normal in eax and the param in edi
static CVector *IntersectEntityRenderTriangleCB(CVector *collTriangle, CVector *collNormal, void *data)
{
    ProjectionParam *param = (ProjectionParam *)data;
    RwV3d collVerts[3];

    RwV3dTransformPoints(collVerts, collTriangle, 3, &param->AtomicLTM);

    if (DotProduct(*collNormal, CVector(param->at)) > 0.0f)
        return collTriangle;

    RwV3d vShad[3];
    RwV3dTransformPoints(vShad, collVerts, 3, &param->invShdMatrix);

    const float ZCLIP = 0.0f;
    if (vShad[0].z < ZCLIP && vShad[1].z < ZCLIP && vShad[2].z < ZCLIP)
        return collTriangle;
    if (vShad[0].x < 0.0f && vShad[1].x < 0.0f && vShad[2].x < 0.0f)
        return collTriangle;
    if (vShad[0].x > 1.0f && vShad[1].x > 1.0f && vShad[2].x > 1.0f)
        return collTriangle;
    if (vShad[0].y < 0.0f && vShad[1].y < 0.0f && vShad[2].y < 0.0f)
        return collTriangle;
    if (vShad[0].y > 1.0f && vShad[1].y > 1.0f && vShad[2].y > 1.0f)
        return collTriangle;

    {
        RwIm3DVertex *pVertices;
        RwImVertexIndex *pIndices;

        RenderBuffer::StartStoring(3, 3, &pIndices, &pVertices);
        RwIm3DVertex *imv = pVertices;

        RwIm3DVertexSetPos(&imv[0], collVerts[0].x, collVerts[0].y, collVerts[0].z + 0.06f);
        RwIm3DVertexSetPos(&imv[1], collVerts[1].x, collVerts[1].y, collVerts[1].z + 0.06f);
        RwIm3DVertexSetPos(&imv[2], collVerts[2].x, collVerts[2].y, collVerts[2].z + 0.06f);

        RwIm3DVertexSetU(&imv[0], vShad[0].x);
        RwIm3DVertexSetU(&imv[1], vShad[1].x);
        RwIm3DVertexSetU(&imv[2], vShad[2].x);

        RwIm3DVertexSetV(&imv[0], vShad[0].y);
        RwIm3DVertexSetV(&imv[1], vShad[1].y);
        RwIm3DVertexSetV(&imv[2], vShad[2].y);

        if (param->fade)
        {
            RwReal fadeVal = 1.0f - vShad[0].z * vShad[0].z;
            RwUInt8 val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[0], val, val, val, val);

            fadeVal = 1.0f - vShad[1].z * vShad[1].z;
            val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[1], val, val, val, val);

            fadeVal = 1.0f - vShad[2].z * vShad[2].z;
            val = (fadeVal < 0.0f) ? 0 : (RwUInt8)(fadeVal * param->shadowValue);
            RwIm3DVertexSetRGBA(&imv[2], val, val, val, val);
        }
        else
        {
            RwUInt8 val = param->shadowValue;
            RwIm3DVertexSetRGBA(&imv[0], val, val, val, val);
            RwIm3DVertexSetRGBA(&imv[1], val, val, val, val);
            RwIm3DVertexSetRGBA(&imv[2], val, val, val, val);
        }

        pIndices[0] = 0;
        pIndices[1] = 1;
        pIndices[2] = 2;

        RenderBuffer::StopStoring();
    }

    return collTriangle;
}

// PC tilts the shadow camera's matrix by -45 degrees about x first, scales x and y by 0.9 of the view window and z by
// 0.8 of it, translates by 0.5 in x only, and tests a sphere of 2 placed 1.1 times the shadow's forward vector back from
// the clump's centre and 0.5 down
void CShadows::CastShadowEntityXYZ(CEntity *pEntity, CVector *pShadowPos, float ForwardX, float ForwardY, float SideX,
                                   float SideY, Int16 Brightness, UInt8 Red, UInt8 Green, UInt8 Blue,
                                   float ShadowDepth, float TextureScale, CPolyBunch **ppBunch,
                                   CRealTimeShadow *pRealTimeShadow, UInt8 *lightingMult)
{
    if (!pRealTimeShadow)
        return;

    CShadowCamera *shadowCamera = pRealTimeShadow->GetShadowCamera();

    CColModel *pColModel = &CModelInfo::GetColModel(pEntity->GetModelIndex());
    CCollisionData *pColData = pColModel->GetCollisionData();

    if (!pColData)
        return;

    CCollision::CalculateTrianglePlanes(pColModel);

    RwMatrix shadowMatrix = *RwFrameGetMatrix(RwCameraGetFrame(shadowCamera->GetRwCamera()));

    // Accepted as the original's: RV, PC's own code excludes mobile's form
    // (maintainer, 2026-11-20, #3296; was FAKEMATCH #2933).
    // libGTASA's DWARF lists Xaxis (Shadows.cpp:3481, [no location], with a Yaxis and Zaxis PC
    // doesn't use) BEFORE the formal parameters, which makes the three function-local statics (#3549's rule; clang
    // r15c hoists a block's static to the function DIE, so the DWARF can't show its scope). As a static cl passes its
    // .rdata address, where PC builds it on the stack (try-func 70a040 differs), so PC's is a plain local and the DWARF
    // backs neither its scope nor its storage. At function level the frame changes (792 bytes, 6 masked instructions).
    // The block gives PC's frame: a local whose address goes to a call is live with everything in its scope (the frame
    // log's `live:` lists every variable without the block), and PC's Xaxis shares the slot center and collNormal use
    {
        const RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
        RwMatrixRotate(&shadowMatrix, &Xaxis, -45.0f, rwCOMBINEPRECONCAT);
    }

    ProjectionParam param;

    param.at = shadowMatrix.at;
    pEntity->GetMatrix().CopyToRwMatrix(&param.AtomicLTM);

    RwMatrixInvert(&param.invShdMatrix, &shadowMatrix);

    const float radius = shadowCamera->GetRwCamera()->viewWindow.x;

    RwV3d scl;
    scl.x = scl.y = -0.5f / (radius * 0.9f);
    scl.z = 1.0f / (radius * 0.8f);
    RwMatrixScale(&param.invShdMatrix, &scl, rwCOMBINEPOSTCONCAT);

    RwV3d tr;
    tr.x = 0.5f;
    tr.y = 0.0f;
    tr.z = 0.0f;
    RwMatrixTranslate(&param.invShdMatrix, &tr, rwCOMBINEPOSTCONCAT);

    param.fade = FALSE;
    param.shadowValue = Brightness;

    const float MAX_COLL_DIST = 2.0f;

    RwMatrix LTMmatrix;
    pEntity->GetMatrix().CopyToRwMatrix(&LTMmatrix);
    RwMatrix invLTMmatrix;
    RwMatrixInvert(&invLTMmatrix, &LTMmatrix);

    RwSphere collSphereObj;
    {
        RwSphere *pCollSphereWorld = pRealTimeShadow->GetClumpWorldBoundingSphere();

        CVector center = pCollSphereWorld->center;
        center += CVector(ForwardX * -1.1f, ForwardY * -1.1f, -0.5f);

        RwV3dTransformPoints(&collSphereObj.center, &center, 1, &invLTMmatrix);
        collSphereObj.radius = MAX_COLL_DIST;
    }

    CColSphere collSphereObj2;
    collSphereObj2.Set(collSphereObj.radius, CVector(collSphereObj.center), 0, 0, COL_LIGHTING_FULL);

    for (int32 Tri = 0; Tri < pColData->m_nNoOfTriangles; Tri++)
    {
        CVector collTriangle[3];

        const uint16 Index1 = pColData->m_pTriangleArray[Tri].m_nIndex1;
        const uint16 Index2 = pColData->m_pTriangleArray[Tri].m_nIndex2;
        const uint16 Index3 = pColData->m_pTriangleArray[Tri].m_nIndex3;

        pColData->GetTrianglePoint(collTriangle[0], Index1);
        pColData->GetTrianglePoint(collTriangle[1], Index2);
        pColData->GetTrianglePoint(collTriangle[2], Index3);

        if (CCollision::TestSphereTriangle(collSphereObj2, pColData->m_pTriCompressedVectorArray,
                                           pColData->m_pTriangleArray[Tri],
                                           pColData->m_pTrianglePlaneArray[Tri]))
        {
            const float NORMAL_SCALE = 0.028f;
            CVector collNormal;
            collNormal.x = pColData->m_pTrianglePlaneArray[Tri].GetNormalX();
            collNormal.y = pColData->m_pTrianglePlaneArray[Tri].GetNormalY();
            collNormal.z = pColData->m_pTrianglePlaneArray[Tri].GetNormalZ();

            CVector collNormalScaled = collNormal * NORMAL_SCALE;
            collTriangle[0] += collNormalScaled;
            collTriangle[1] += collNormalScaled;
            collTriangle[2] += collNormalScaled;

            if (IntersectEntityRenderTriangleCB(collTriangle, &collNormal, &param) == NULL)
                return;
        }
    }
}

void CShadows::UpdateStaticShadows()
{
    for (int32 C = 0; C < MAX_STATIC_SHADOWS; C++)
    {
        if (aStaticShadows[C].pFirstBunch && !aStaticShadows[C].UpdatedThisFrame &&
            (!aStaticShadows[C].bFromTree ||
             // PC: `m_snTimeInMilliseconds > TimeAdded + TREE_SHADOW_KEEP_TIME`, so a tree's shadow added before the
             // clock wrapped at 2^32 ms (49.7 days) kept its slot until it came back round (#4427, wrapA): the time
             // since (only ever the clock's time) is the unsigned difference, the same below the wrap
             CTimer::m_snTimeInMilliseconds - aStaticShadows[C].TimeAdded > TREE_SHADOW_KEEP_TIME))
        {
            aStaticShadows[C].Free();
        }
        aStaticShadows[C].UpdatedThisFrame = false;
    }
}

// PC has no texture reloading for Android's shadow setting
void CShadows::UpdatePermanentShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type != SHAD_TYPE_NONE)
        {
            uint32 UnderWay = CTimer::GetTimeInMilliseconds() - aPermanentShadows[C].StartTime;
            if (UnderWay >= aPermanentShadows[C].Duration)
            {
                aPermanentShadows[C].Type = SHAD_TYPE_NONE;
            }
            else if (UnderWay < aPermanentShadows[C].Duration * 3 / 4)
            {
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness,
                        aPermanentShadows[C].Red, aPermanentShadows[C].Green, aPermanentShadows[C].Blue,
                        aPermanentShadows[C].ShadowDepth, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
            else
            {
                const float Mult = 1.0f - (float)(UnderWay - aPermanentShadows[C].Duration * 3 / 4) /
                                              (float)(aPermanentShadows[C].Duration / 4);
                if (!StoreStaticShadow(
                        (u_native)&aPermanentShadows[C], aPermanentShadows[C].Type, aPermanentShadows[C].pTex,
                        &aPermanentShadows[C].Coors, aPermanentShadows[C].ForwardX, aPermanentShadows[C].ForwardY,
                        aPermanentShadows[C].SideX, aPermanentShadows[C].SideY, aPermanentShadows[C].Brightness * Mult,
                        aPermanentShadows[C].Red * Mult, aPermanentShadows[C].Green * Mult,
                        aPermanentShadows[C].Blue * Mult, aPermanentShadows[C].ShadowDepth, 1.0f,
                        STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f))
                {
                    if (aPermanentShadows[C].Type != SHAD_TYPE_SCRIPT_OIL)
                        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
                }
            }
        }
    }

    if (EVERY_N_FRAMES(4))
    {
        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type != SHAD_TYPE_OIL_BURNING)
                continue;

            aPermanentShadows[C].Type = SHAD_TYPE_OIL_DONE_BURNING;
            aPermanentShadows[C].StartTime = CTimer::GetTimeInMilliseconds();
            aPermanentShadows[C].Duration = OIL_DONE_BURNING_TIME;

            float ClosestDist = OIL_FIRE_SPREAD_DIST;
            Int32 ClosestFire = -1;
            for (int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
            {
                if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL || aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                {
                    float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                    if (Dist < ClosestDist)
                    {
                        ClosestDist = Dist;
                        ClosestFire = OtherFires;
                    }
                }
            }

            if (ClosestFire >= 0)
            {
                aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, OIL_FIRE_SIZE, false, NULL,
                                       OIL_FIRE_BURN_TIME, 0, true);

                float DirX = aPermanentShadows[ClosestFire].Coors.x - aPermanentShadows[C].Coors.x;
                float DirY = aPermanentShadows[ClosestFire].Coors.y - aPermanentShadows[C].Coors.y;
                ClosestDist = OIL_FIRE_SPREAD_DIST;
                ClosestFire = -1;
                for (Int32 OtherFires = 0; OtherFires < MAX_PERMANENT_SHADOWS; OtherFires++)
                {
                    if (aPermanentShadows[OtherFires].Type == SHAD_TYPE_OIL ||
                        aPermanentShadows[OtherFires].Type == SHAD_TYPE_SCRIPT_OIL)
                    {
                        float Dist = (aPermanentShadows[C].Coors - aPermanentShadows[OtherFires].Coors).Magnitude();
                        if (Dist < ClosestDist &&
                            (aPermanentShadows[OtherFires].Coors.x - aPermanentShadows[C].Coors.x) * DirX +
                                    (aPermanentShadows[OtherFires].Coors.y - aPermanentShadows[C].Coors.y) * DirY <
                                0.0f)
                        {
                            ClosestDist = Dist;
                            ClosestFire = OtherFires;
                        }
                    }
                }

                if (ClosestFire >= 0)
                {
                    aPermanentShadows[ClosestFire].Type = SHAD_TYPE_OIL_JUST_IGNITED;
                    gFireManager.StartFire(aPermanentShadows[ClosestFire].Coors, OIL_FIRE_SIZE, false, NULL,
                                           OIL_FIRE_BURN_TIME, 0, true);
                }
            }
        }

        for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        {
            if (aPermanentShadows[C].Type == SHAD_TYPE_OIL_JUST_IGNITED)
                aPermanentShadows[C].Type = SHAD_TYPE_OIL_BURNING;
        }
    }
}

void CShadows::RemoveOilInArea(float MinX, float MaxX, float MinY, float MaxY)
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if ((aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL || aPermanentShadows[C].Type == SHAD_TYPE_OIL) &&
            aPermanentShadows[C].Coors.x > MinX && aPermanentShadows[C].Coors.x < MaxX &&
            aPermanentShadows[C].Coors.y > MinY && aPermanentShadows[C].Coors.y < MaxY)
        {
            aPermanentShadows[C].Type = SHAD_TYPE_NONE;
        }
    }
}

void CShadows::GunShotSetsOilOnFire(const CVector *pShotStart, const CVector *pShotEnd)
{
    float SmallestDist = 1.0f;
    Int32 NearestOilSlick = -1;
    CVector ShotStart = *pShotStart;
    CVector ShotEnd = *pShotEnd;

    ShotStart.z *= 0.27f;
    ShotEnd.z *= 0.27f;

    for (Int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
    {
        if (aPermanentShadows[C].Type == SHAD_TYPE_OIL || aPermanentShadows[C].Type == SHAD_TYPE_SCRIPT_OIL)
        {
            CVector OilCoors = aPermanentShadows[C].Coors;
            OilCoors.z *= 0.27f;
            float Dist = CCollision::DistToLine(&ShotStart, &ShotEnd, &OilCoors);
            if (Dist < SmallestDist)
            {
                SmallestDist = Dist;
                NearestOilSlick = C;
            }
        }
    }

    if (NearestOilSlick >= 0)
    {
        aPermanentShadows[NearestOilSlick].Type = SHAD_TYPE_OIL_BURNING;
        gFireManager.StartFire(aPermanentShadows[NearestOilSlick].Coors, OIL_FIRE_SIZE, false, NULL,
                               OIL_FIRE_BURN_TIME, 0, true);
    }
}

void CStaticShadow::Free()
{
    CPolyBunch *pCurrentBunch, *pOldEmptyBunchList;

    if (pFirstBunch)
    {
        pOldEmptyBunchList = CShadows::pEmptyBunchList;
        CShadows::pEmptyBunchList = pFirstBunch;
        pCurrentBunch = pFirstBunch;
        while (pCurrentBunch->pNext)
            pCurrentBunch = pCurrentBunch->pNext;
        pCurrentBunch->pNext = pOldEmptyBunchList;
    }
    pFirstBunch = NULL;
    ID = 0;
}

void CShadows::PrintDebugPoly(CVector *pVect1, CVector *pVect2, CVector *pVect3)
{
}

void CShadows::CalcPedShadowValues(CVector UnitVecToLight, float *pShadowFrontX, float *pShadowFrontY,
                                   float *pShadowSideX, float *pShadowSideY, float *pShadowDisplacementX,
                                   float *pShadowDisplacementY)
{
    *pShadowFrontX = -UnitVecToLight.x;
    *pShadowFrontY = -UnitVecToLight.y;
    const float Length = CMaths::Sqrt(*pShadowFrontX * *pShadowFrontX + *pShadowFrontY * *pShadowFrontY);
    float Mult = (Length + 1.0f) / Length;
    *pShadowFrontX *= Mult;
    *pShadowFrontY *= Mult;
    *pShadowSideX = -UnitVecToLight.y / Length;
    *pShadowSideY = UnitVecToLight.x / Length;
    *pShadowDisplacementX = -UnitVecToLight.x;
    *pShadowDisplacementY = -UnitVecToLight.y;
    const float SHADOW_SCALE_FACTOR = 0.5f;
    *pShadowFrontX *= SHADOW_SCALE_FACTOR;
    *pShadowFrontY *= SHADOW_SCALE_FACTOR;
    *pShadowSideX *= SHADOW_SCALE_FACTOR;
    *pShadowSideY *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementX *= SHADOW_SCALE_FACTOR;
    *pShadowDisplacementY *= SHADOW_SCALE_FACTOR;
}

void CShadows::RenderExtraPlayerShadows()
{
#if defined(PLATFORM_PSP)
    if (pspTune.shadows < 2)
        return;
#endif
    if (CTimeCycle::GetLightShadowStrength() == 0)
        return;

    CVehicle *pVeh = FindPlayerVehicle();
    if (!pVeh || pVeh->GetModelIndex() == MODEL_RCBANDIT || pVeh->GetVehicleAppearance() == APR_BIKE)
        return;
    if (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_FAKE_PLANE ||
        pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        return;

    for (int32 Light = 0; Light < CPointLights::NumLights; Light++)
    {
        if (CPointLights::aLights[Light].Type == 0 && CPointLights::aLights[Light].bCastsShadowFromPlayerCarAndPed)
        {
            if (CPointLights::aLights[Light].Red != 0.0f || CPointLights::aLights[Light].Green != 0.0f ||
                CPointLights::aLights[Light].Blue != 0.0f)
            {
                CVector Diff = CPointLights::aLights[Light].Coors - FindPlayerCoors();
                const float Distance = Diff.Magnitude();
                // PC tests only the range: a light exactly at the player's car (HEIST2: the plane wrecked with the
                // player in it) has a Distance of 0, so Diff below became NaN and the shadow was stored at
                // NaN coordinates. RenderStoredShadows then converted those to sector numbers, which is undefined:
                // x86 gives INT_MIN and draws nothing, arm64 gives 0 and walked sector (0, 0) with NaN polygons
                // (#4427, msnSan: UBSan, HEIST2). Such a light casts no shadow of the car, as PC drew none
                if (Distance > 0.0f && Distance < CPointLights::aLights[Light].Range)
                {
                    Int16 Darkness;
                    if (Distance < CPointLights::aLights[Light].Range * 0.5f)
                        Darkness = 5 * CTimeCycle::GetLightShadowStrength() / 8;
                    else
                        Darkness = (1.0f - (Distance * 2.0f - CPointLights::aLights[Light].Range) /
                                               CPointLights::aLights[Light].Range) *
                                   (5 * CTimeCycle::GetLightShadowStrength() / 8);

                    Diff *= 1.0f / Distance;

                    CVector ShadowPos = FindPlayerVehicle()->GetPosition();
                    ShadowPos.x -= Diff.x * 1.2f;
                    ShadowPos.y -= Diff.y * 1.2f;

                    const float ShadowLength =
                        pVeh->GetColModel().GetBoundBoxMax().y - pVeh->GetColModel().GetBoundBoxMin().y;
                    const float ShadowWidth =
                        pVeh->GetColModel().GetBoundBoxMax().x - pVeh->GetColModel().GetBoundBoxMin().x;

                    const float Displace = ShadowLength * 0.5f - pVeh->GetColModel().GetBoundBoxMax().y;
                    ShadowPos.x -= pVeh->GetMatrix().GetForward().x * Displace;
                    ShadowPos.y -= pVeh->GetMatrix().GetForward().y * Displace;

                    if (pVeh->GetMatrix().GetUp().z > 0.0f)
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y,
                                                (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().x,
                                                (ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().y, Darkness, 0, 0, 0,
                                                4.5f, false, 1.0f, NULL, false);
                    }
                    else
                    {
                        StoreShadowToBeRendered(SHAD_TYPE_DARK, gpShadowCarTex, &ShadowPos,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().x,
                                                (ShadowLength * 0.5f) * pVeh->GetMatrix().GetForward().y,
                                                -(ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().x,
                                                -(ShadowWidth * 0.5f) * pVeh->GetMatrix().GetRight().y, Darkness, 0, 0,
                                                0, 4.5f, false, 1.0f, NULL, false);
                    }
                }
            }
        }
    }
}

void CShadows::TidyUpShadows()
{
    for (int32 C = 0; C < MAX_PERMANENT_SHADOWS; C++)
        aPermanentShadows[C].Type = SHAD_TYPE_NONE;
}


void RenderBuffer::ClearRenderBuffer()
{
    TempBufferIndicesStored = 0;
    TempBufferVerticesStored = 0;
}

void RenderBuffer::StartStoring(int32 IndicesWeNeed, int32 VerticesWeNeed, RwImVertexIndex **ppIndex,
                                RwIm3DVertex **ppVertex)
{
    if (IndicesWeNeed + TempBufferIndicesStored >= TEMPBUFFERINDEXSIZE)
        RenderStuffInBuffer();
    if (VerticesWeNeed + TempBufferVerticesStored >= TEMPBUFFERVERTSIZE)
        RenderStuffInBuffer();
    *ppIndex = &TempBufferRenderIndexList[TempBufferIndicesStored];
    *ppVertex = &TempVertexBuffer.m_3d[TempBufferVerticesStored];
    IndicesToBeStored = IndicesWeNeed;
    VerticesToBeStored = VerticesWeNeed;
}

void RenderBuffer::StopStoring()
{
    for (int32 C = TempBufferIndicesStored; C < TempBufferIndicesStored + IndicesToBeStored; C++)
        TempBufferRenderIndexList[C] += TempBufferVerticesStored;
    TempBufferIndicesStored += IndicesToBeStored;
    TempBufferVerticesStored += VerticesToBeStored;
}

void RenderBuffer::RenderStuffInBuffer()
{
    if (TempBufferVerticesStored)
    {
        if (RwIm3DTransform(TempVertexBuffer.m_3d, TempBufferVerticesStored, NULL, rwIM3D_VERTEXUV))
        {
            RwIm3DRenderIndexedPrimitive(rwPRIMTYPETRILIST, TempBufferRenderIndexList, TempBufferIndicesStored);
            RwIm3DEnd();
        }
    }
    ClearRenderBuffer();
}

// PC writes out MAX(ForwardX, -SideY) at each call, where Android keeps it in Size. libGTASA's DWARF keeps, at function
// scope: SpriteCoors (CVector, line 4383), GroundZ (float, 4384), DistX, DistY, Dist and ColourMult (floats, 4385), Red,
// Green and Blue (UInt8, 4386), and alpha (Int32, 4446, the constant 255). SpriteCoors is live: libGTASA's first row
// after the opening (4382) is 4444:14, `SpriteCoors = *pCoors`, the markers' position. The others have no location, and
// 4387-4443 have no rows
void CShadows::RenderIndicatorShadow(u_native ID, UInt8 Type, RwTexture *pTexture, CVector *pCoors, float ForwardX,
                                     float ForwardY, float SideX, float SideY, Int16 Brightness)
{
    CVector SpriteCoors;
    float GroundZ;
    float DistX, DistY, Dist, ColourMult;
    UInt8 Red, Green, Blue;

    // FAKEMATCH (#4216): a dead block that holds the function in cl's emission order (the bytes are the same without
    // it), whose text is partly inferred. Backed: the StoreStaticShadow call (the original's copy, 70ccb0, comes out
    // last, after UpdatePermanentShadows, in StoreStaticShadow's pass; with no call it comes out first, after
    // RenderStuffInBuffer, and a GeneratePolysForStaticShadow call puts it a pass short), whose first nine arguments
    // are this function's parameters, the same types in the same order, and whose colour arguments are the dead
    // locals: StoreStaticShadow's own parameters are UInt8 Red, Green and Blue in libGTASA's DWARF, as these are. A
    // distance (DistX, DistY, Dist) and a colour scale (ColourMult) feeding them follow CPickups::DoCollectableEffects,
    // the game's other StoreStaticShadow that fades with distance (its depth, scale and distance arguments are reused
    // here). Inferred: the `if (0)` (what compiled it out on both is unknown), the fade's formula, and GroundZ's use
    // (none is known: a ground height, by its name)
    if (0)
    {
        DistX = pCoors->x - TheCamera.GetPosition().x;
        DistY = pCoors->y - TheCamera.GetPosition().y;
        Dist = CMaths::Sqrt(DistX * DistX + DistY * DistY);
        ColourMult = (40.0f - Dist) / 40.0f;
        Red = (UInt8)(ColourMult * 255.0f);
        Green = (UInt8)(ColourMult * 255.0f);
        Blue = (UInt8)(ColourMult * 255.0f);
        StoreStaticShadow(ID, Type, pTexture, pCoors, ForwardX, ForwardY, SideX, SideY, Brightness, Red, Green, Blue,
                          4.0f, 1.0f, STATIC_SHADOW_DEFAULT_DRAW_DIST, false, 0.0f);
    }

    SpriteCoors = *pCoors;
    Int32 alpha = 255;
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.8f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY) * 0.9f, COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
    C3dMarkers::PlaceMarkerSet(ID, MARKER3D_CYLINDER2, SpriteCoors, MAX(ForwardX, -SideY), COLMISSIONMARKER.red,
                               COLMISSIONMARKER.green, COLMISSIONMARKER.blue, alpha, 2048, 0.2f, 0);
}

void CShadows::AffectColourWithLighting(uint8 shadowType, uint8 lightingMult, uint8 origR, uint8 origG, uint8 origB,
                                        uint8 *r, uint8 *g, uint8 *b)
{
    float colMult;
    if (shadowType == SHAD_TYPE_ADDITIVE)
        colMult = 1.0f;
    else
    {
        float dayNightLightingMult = 1.0f - cbrGetDayNightBalanceParam();
        dayNightLightingMult = 0.4f + dayNightLightingMult * 0.6f;
        float polyLightingMult = CColTriangle::CalculateLighting(lightingMult, 0.5f);
        polyLightingMult = 0.3f + polyLightingMult * 0.7f;
        colMult = MIN(dayNightLightingMult, polyLightingMult);
    }
    *r = origR * colMult;
    *g = origG * colMult;
    *b = origB * colMult;
}
