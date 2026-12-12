#include "d3d9rendst.h"
#include "../common/barwtyp.h"
#include "d3d9raster.h"

#include <string.h>
#include <stdint.h>

/* The numbers left in this file: the colour bytes' 1/255 to a unit float and the border colour's opaque black
   (0xff000000) (#4452) */

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/d3d9/d3d9rendst.c#1 $";

/* The D3D9 driver's render state cache (the SDK's driver/d3d9/d3d9rendst.obj in rwcore.lib, stamped 48 build 9044, which
   has the game's bytes). Android's driver is OpenGL, so only RenderWare's names carry over: the names of functions and
   globals here are the SDK object's symbols, and the bodies come from the asm. The types of the caches have no name in
   the SDK, so theirs are ours, and the fields of _RwD3D9StateCache are named after the render state each one keeps */

/* The D3D states the caches keep: up to the last one of each kind in d3d9types.h */
#define MAX_RENDERSTATE_CACHED (D3DRS_BLENDOPALPHA + 1)
#define MAX_TEXTURESTAGESTATE_CACHED (D3DTSS_CONSTANT + 1)
#define MAX_SAMPLERSTATE_CACHED (D3DSAMP_DMAPOFFSET + 1)

/* The driver's own filter mode after rwplcore.h's RwTextureFilterMode: anisotropic filtering, which a texture whose
   anisotropy (the anisot plugin's) is above 1 is drawn with */
#define D3D9FILTERANISOTROPIC (rwFILTERLINEARMIPLINEAR + 1) /* real name unknown */

/* A float's bits, as D3D takes them in a DWORD render state */
#define FLOATASDWORD(f) (*(const RwUInt32 *)&(f))

/* A render state the cache knows has changed: it's sent at the next flush without comparing it with the cached one */
#define RENDERSTATESETCHANGED(state, newValue) \
    { \
        RenderStateCache[state].value = (newValue); \
        if (!RenderStateCache[state].changed) \
        { \
            RenderStateCache[state].changed = TRUE; \
            RenderStateChanges[NumRenderStateChanges++] = (state); \
        } \
    }

/* A sampler state sent at once, without comparing it with the cached one */
#define SAMPLERSTATESET(stage, type, newValue) \
    { \
        SamplerStageStateD3D[stage][type] = (newValue); \
        IDirect3DDevice9_SetSamplerState(_RwD3DDevice, (stage), (type), (newValue)); \
    }

typedef struct _rwD3D9StateCacheEntry _rwD3D9StateCacheEntry;

struct _rwD3D9StateCacheEntry
{
    RwUInt32 value;
    RwBool changed;
};

typedef struct _rwD3D9TextureStageStateChange _rwD3D9TextureStageStateChange;

struct _rwD3D9TextureStageStateChange
{
    RwUInt32 stage;
    RwUInt32 type;
};

/* RenderWare's state, as last set through RwRenderStateSet (unk_c9a4c0, 0x118 bytes) */
typedef struct _rwD3D9StageCache _rwD3D9StageCache;

struct _rwD3D9StageCache
{
    RwRaster *curTexRaster;
    RwTextureAddressMode texAddressU;
    RwTextureAddressMode texAddressV;
    RwTextureFilterMode filterMode;
    RwUInt32 borderColor;
    RwInt32 maxAnisotropy;
};

typedef struct _rwD3D9RenderStateCache _rwD3D9RenderStateCache;

struct _rwD3D9RenderStateCache
{
    RwBool zWriteEnable;
    RwBool zTestEnable;
    RwBool stencilEnable;
    RwStencilOperation stencilFail;
    RwStencilOperation stencilZFail;
    RwStencilOperation stencilPass;
    RwStencilFunction stencilFunction;
    RwInt32 stencilRef;
    RwInt32 stencilMask;
    RwInt32 stencilWriteMask;
    RwBool vertexAlphaBlendEnable;
    RwBool textureAlphaBlendEnable;
    RwCullMode cullMode;
    RwBool fogEnable;
    RwFogType fogType;
    RwReal fogDensity;
    RwUInt32 fogColor;
    RwShadeMode shadeMode;
    _rwD3D9StageCache stage[RWD3D9_MAX_TEXTURE_STAGES];
    RwBlendFunction srcBlend;
    RwBlendFunction dstBlend;
    RwAlphaTestFunction alphaTestFunction;
    RwBool alphaTestEnable;
};

/* RenderWare's values as D3D's */
static const D3DSHADEMODE _RwD3D9ShadeModeConvTable[] = {
    (D3DSHADEMODE)0, D3DSHADE_FLAT, D3DSHADE_GOURAUD,
};

static const D3DFOGMODE _RwD3D9FogConvTable[] = {
    D3DFOG_NONE, D3DFOG_LINEAR, D3DFOG_EXP, D3DFOG_EXP2,
};

static const D3DBLEND _RwD3D9BlendConvTable[] = {
    (D3DBLEND)0, D3DBLEND_ZERO, D3DBLEND_ONE, D3DBLEND_SRCCOLOR, D3DBLEND_INVSRCCOLOR, D3DBLEND_SRCALPHA,
    D3DBLEND_INVSRCALPHA, D3DBLEND_DESTALPHA, D3DBLEND_INVDESTALPHA, D3DBLEND_DESTCOLOR, D3DBLEND_INVDESTCOLOR,
    D3DBLEND_SRCALPHASAT,
};

static const D3DTEXTUREADDRESS _RwD3D9AddressConvTable[] = {
    (D3DTEXTUREADDRESS)0, D3DTADDRESS_WRAP, D3DTADDRESS_MIRROR, D3DTADDRESS_CLAMP, D3DTADDRESS_BORDER,
};

/* Per RwTextureFilterMode (and D3D9FILTERANISOTROPIC), the minification and magnification filter and the mipmap one */
static const struct
{
    D3DTEXTUREFILTERTYPE minmag;
    D3DTEXTUREFILTERTYPE mip;
} _RwD3D9FilterModeConvTable[] = {
    { D3DTEXF_NONE, D3DTEXF_NONE },
    { D3DTEXF_POINT, D3DTEXF_NONE },
    { D3DTEXF_LINEAR, D3DTEXF_NONE },
    { D3DTEXF_POINT, D3DTEXF_POINT },
    { D3DTEXF_LINEAR, D3DTEXF_POINT },
    { D3DTEXF_POINT, D3DTEXF_LINEAR },
    { D3DTEXF_LINEAR, D3DTEXF_LINEAR },
    { D3DTEXF_ANISOTROPIC, D3DTEXF_LINEAR },
};

static const D3DCULL _RwD3D9CullModeConvTable[] = {
    (D3DCULL)0, D3DCULL_NONE, D3DCULL_CW, D3DCULL_CCW,
};

static const D3DSTENCILOP _RwD3D9StencilOpConvTable[] = {
    (D3DSTENCILOP)0, D3DSTENCILOP_KEEP, D3DSTENCILOP_ZERO, D3DSTENCILOP_REPLACE, D3DSTENCILOP_INCRSAT,
    D3DSTENCILOP_DECRSAT, D3DSTENCILOP_INVERT, D3DSTENCILOP_INCR, D3DSTENCILOP_DECR,
};

static const D3DCMPFUNC _RwD3D9CmpFuncConvTable[] = {
    (D3DCMPFUNC)0, D3DCMP_NEVER, D3DCMP_LESS, D3DCMP_EQUAL, D3DCMP_LESSEQUAL, D3DCMP_GREATER, D3DCMP_NOTEQUAL,
    D3DCMP_GREATEREQUAL, D3DCMP_ALWAYS,
};

static _rwD3D9StateCacheEntry TextureStageStateCache[RWD3D9_MAX_TEXTURE_STAGES][MAX_TEXTURESTAGESTATE_CACHED];
static RwUInt32 SamplerStageStateD3D[RWD3D9_MAX_TEXTURE_STAGES][MAX_SAMPLERSTATE_CACHED];
static D3DMATERIAL9 LastMaterial;
static D3DRENDERSTATETYPE RenderStateChanges[MAX_RENDERSTATE_CACHED];
static RwUInt32 RenderStateD3D[MAX_RENDERSTATE_CACHED];
static _rwD3D9StateCacheEntry RenderStateCache[MAX_RENDERSTATE_CACHED];
static RwUInt32 TextureStageStateD3D[RWD3D9_MAX_TEXTURE_STAGES][MAX_TEXTURESTAGESTATE_CACHED];
static _rwD3D9TextureStageStateChange
    TextureStageStateChanges[RWD3D9_MAX_TEXTURE_STAGES * MAX_TEXTURESTAGESTATE_CACHED];
static _rwD3D9RenderStateCache _RwD3D9StateCache;
static RwRGBAReal LastMaterialAmbientSaturated;
/* Set to 0: the original's .bss has these after the caches above, in this order (c9a5e8-c9a600), which VC6 gives
   only to statics with an initialiser (symptom 2026-11-19-2241) */
static RwInt32 D3D9AnisotTextureOffset = 0;
static RwUInt32 NumRenderStateChanges = 0;
static RwUInt32 NumTextureStageStateChanges = 0;
static RwUInt32 LastMaterialFlags = 0;
static RwUInt32 LastMaterialColor = 0;
static RwReal LastMaterialDiffuse = 0;
static RwReal LastMaterialAmbient = 0;

void
_rwD3D9RenderStateFlushCache(void)
{
    RwUInt32 n;

    if (NumRenderStateChanges)
    {
        n = 0;

        do
        {
            const D3DRENDERSTATETYPE state = RenderStateChanges[n];
            const RwUInt32 newValue = RenderStateCache[state].value;

            RenderStateCache[state].changed = FALSE;

            if (RenderStateD3D[state] != newValue)
            {
                RenderStateD3D[state] = newValue;

                IDirect3DDevice9_SetRenderState(_RwD3DDevice, state, newValue);
            }

            n++;
        }
        while (n < NumRenderStateChanges);

        NumRenderStateChanges = 0;
    }

    if (NumTextureStageStateChanges)
    {
        n = 0;

        do
        {
            const RwUInt32 stage = TextureStageStateChanges[n].stage;
            const RwUInt32 type = TextureStageStateChanges[n].type;
            const RwUInt32 newValue = TextureStageStateCache[stage][type].value;

            TextureStageStateCache[stage][type].changed = FALSE;

            if (TextureStageStateD3D[stage][type] != newValue)
            {
                TextureStageStateD3D[stage][type] = newValue;

                IDirect3DDevice9_SetTextureStageState(_RwD3DDevice, stage, type, newValue);
            }

            n++;
        }
        while (n < NumTextureStageStateChanges);

        NumTextureStageStateChanges = 0;
    }
}

void
RwD3D9SetRenderState(RwUInt32 state, RwUInt32 value)
{
    if (RenderStateCache[state].value != value)
    {
        RenderStateCache[state].value = value;

        if (!RenderStateCache[state].changed)
        {
            RenderStateCache[state].changed = TRUE;
            RenderStateChanges[NumRenderStateChanges++] = state;
        }
    }
}

void
RwD3D9GetRenderState(RwUInt32 state, void *value)
{
    *(RwUInt32 *)value = RenderStateCache[state].value;
}

void
RwD3D9SetTextureStageState(RwUInt32 stage, RwUInt32 type, RwUInt32 value)
{
    if (TextureStageStateCache[stage][type].value != value)
    {
        TextureStageStateCache[stage][type].value = value;

        if (!TextureStageStateCache[stage][type].changed)
        {
            TextureStageStateCache[stage][type].changed = TRUE;
            TextureStageStateChanges[NumTextureStageStateChanges].stage = stage;
            TextureStageStateChanges[NumTextureStageStateChanges].type = type;
            NumTextureStageStateChanges++;
        }
    }
}

void
RwD3D9GetTextureStageState(RwUInt32 stage, RwUInt32 type, void *value)
{
    *(RwUInt32 *)value = TextureStageStateCache[stage][type].value;
}

void
RwD3D9SetSamplerState(RwUInt32 stage, RwUInt32 type, RwUInt32 value)
{
    if (SamplerStageStateD3D[stage][type] != value)
    {
        SamplerStageStateD3D[stage][type] = value;

        IDirect3DDevice9_SetSamplerState(_RwD3DDevice, stage, type, value);
    }
}

void
RwD3D9GetSamplerState(RwUInt32 stage, RwUInt32 type, void *value)
{
    *(RwUInt32 *)value = SamplerStageStateD3D[stage][type];
}

RwBool
RwD3D9SetMaterial(const void *material)
{
    const RwUInt32 *current = (const RwUInt32 *)material;
    const RwUInt32 *last = (const RwUInt32 *)&LastMaterial;
    RwUInt32 n = sizeof(D3DMATERIAL9) / sizeof(RwUInt32);

    do
    {
        if (*last != *current)
        {
            LastMaterial = *(const D3DMATERIAL9 *)material;

            LastMaterialFlags = 0;

            return SUCCEEDED(IDirect3DDevice9_SetMaterial(_RwD3DDevice, (const D3DMATERIAL9 *)material));
        }

        current++;
        last++;
    }
    while (--n);

    return TRUE;
}

RwBool
RwD3D9SetClipPlane(RwUInt32 index, const RwV4d *plane)
{
    return SUCCEEDED(IDirect3DDevice9_SetClipPlane(_RwD3DDevice, index, (const float *)plane));
}

RwBool
RwD3D9SetSurfaceProperties(const RwSurfaceProperties *surfaceProps, const RwRGBA *color, RwUInt32 flags)
{
    static D3DMATERIAL9 material = {
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f, 1.0f },
        { 0.0f, 0.0f, 0.0f, 1.0f },
        0.0f
    };

    flags &= (rxGEOMETRY_PRELIT | rxGEOMETRY_MODULATE);

    if (FLOATASDWORD(LastMaterialDiffuse) == FLOATASDWORD(surfaceProps->diffuse) &&
        FLOATASDWORD(LastMaterialAmbient) == FLOATASDWORD(surfaceProps->ambient) &&
        LastMaterialColor == *(const RwUInt32 *)color &&
        LastMaterialFlags == flags &&
        FLOATASDWORD(LastMaterialAmbientSaturated.red) == FLOATASDWORD(AmbientSaturated.red) &&
        FLOATASDWORD(LastMaterialAmbientSaturated.green) == FLOATASDWORD(AmbientSaturated.green) &&
        FLOATASDWORD(LastMaterialAmbientSaturated.blue) == FLOATASDWORD(AmbientSaturated.blue))
    {
        return TRUE;
    }

    LastMaterialDiffuse = surfaceProps->diffuse;
    LastMaterialAmbient = surfaceProps->ambient;
    LastMaterialColor = *(const RwUInt32 *)color;
    LastMaterialAmbientSaturated.red = AmbientSaturated.red;
    LastMaterialAmbientSaturated.green = AmbientSaturated.green;
    LastMaterialFlags = flags;
    LastMaterialAmbientSaturated.blue = AmbientSaturated.blue;

    if ((flags & rxGEOMETRY_MODULATE) && *(const RwUInt32 *)color != 0xffffffff)
    {
        RwReal diffuse = surfaceProps->diffuse * (1.0f / 255.0f);
        RwReal ambient;

        material.Diffuse.r = color->red * diffuse;
        material.Diffuse.g = color->green * diffuse;
        material.Diffuse.b = color->blue * diffuse;
        material.Diffuse.a = color->alpha * (1.0f / 255.0f);

        ambient = surfaceProps->ambient * (1.0f / 255.0f);

        if (flags & rxGEOMETRY_PRELIT)
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT,
                                 D3DCOLOR_ARGB(color->alpha, color->red, color->green, color->blue));
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, TRUE);
            RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_COLOR1);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Ambient.r = 0.0f;
            material.Ambient.g = 0.0f;
            material.Ambient.b = 0.0f;

            material.Emissive.r = color->red * AmbientSaturated.red * ambient;
            material.Emissive.g = color->green * AmbientSaturated.green * ambient;
            material.Emissive.b = color->blue * AmbientSaturated.blue * ambient;
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_AMBIENT, 0xffffffff);
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, FALSE);
            RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Ambient.r = color->red * AmbientSaturated.red * ambient;
            material.Ambient.g = color->green * AmbientSaturated.green * ambient;
            material.Ambient.b = color->blue * AmbientSaturated.blue * ambient;

            material.Emissive.r = 0.0f;
            material.Emissive.g = 0.0f;
            material.Emissive.b = 0.0f;
        }
    }
    else
    {
        RwReal diffuse = surfaceProps->diffuse;

        material.Diffuse.r = diffuse;
        material.Diffuse.g = diffuse;
        material.Diffuse.b = diffuse;
        material.Diffuse.a = 1.0f;

        RwD3D9SetRenderState(D3DRS_AMBIENT, 0xffffffff);
        RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);

        if (flags & rxGEOMETRY_PRELIT)
        {
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, TRUE);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_COLOR1);
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_COLORVERTEX, FALSE);
            RwD3D9SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, D3DMCS_MATERIAL);

            material.Emissive.r = 0.0f;
            material.Emissive.g = 0.0f;
            material.Emissive.b = 0.0f;
        }

        if (surfaceProps->ambient != 1.0f)
        {
            material.Ambient.r = AmbientSaturated.red * surfaceProps->ambient;
            material.Ambient.g = AmbientSaturated.green * surfaceProps->ambient;
            material.Ambient.b = AmbientSaturated.blue * surfaceProps->ambient;
        }
        else
        {
            material.Ambient.r = AmbientSaturated.red;
            material.Ambient.g = AmbientSaturated.green;
            material.Ambient.b = AmbientSaturated.blue;
        }
    }

    LastMaterial = material;

    return SUCCEEDED(IDirect3DDevice9_SetMaterial(_RwD3DDevice, &material));
}

/* The caches' clearing, which _rwD3D9RenderStateOpen and _rwD3D9RenderStateReset both start with, one function per
   cache, as d3d9device.c clears its own (D3D9ClearCacheShaders, D3D9ClearCacheMatrix). VC6 expands all four into both
   callers, so the SDK object has no copy of them: real names unknown, named after d3d9device.c's (was inlined_7fcac0,
   one __inline function). As plain statics under 175 they're offered for expansion at each call, and their sizes are
   what leaves Open the original's sixteen RwD3D9SetRenderState expansions: 100, 100, 24 (40 or less, so free) and 58,
   which take Open's budget from 1548 to 1290, inside the 1287 to 1291 the original's verdicts need (each
   RwD3D9SetRenderState is 76). The same split returning nothing is 1295 (1292 with a closing `return;`), one expansion
   too many (vch, 2026-11-25; docs/journal/2026-11-18-2151).
   Accepted as readable (maintainer, 2026-11-26, #3296 round 4; was FAKEMATCH #2167): how many functions the start
   was and what they return are chosen by that budget, not read from
   the original. The bytes show no boundary between the four (Open schedules them together, sharing ebx = -1 and
   edx = 0), and libGTASA has no D3D9 driver. The `return TRUE;`s are there only for their 3 nodes each: no caller
   reads them, and d3d9device.c's D3D9ClearCacheShaders (7f6b00) and D3D9ClearCacheMatrix (7f6b40), which the SDK
   object keeps, are void. Other mixes fit the same budget, e.g. only the render and texture stage states returning
   TRUE with Open's test bare (whole file 0 failed, aud58, 2026-11-25) */
static RwBool
D3D9ClearCacheRenderStates(void)
{
    RwUInt32 i;

    memset(RenderStateD3D, 0xffffffff, sizeof(RenderStateD3D));
    RenderStateD3D[D3DRS_FOGCOLOR] = 0;
    RenderStateD3D[D3DRS_AMBIENT] = 0;
    RenderStateD3D[D3DRS_STENCILMASK] = 0;
    RenderStateD3D[D3DRS_STENCILWRITEMASK] = 0;

    for (i = 0; i < MAX_RENDERSTATE_CACHED; i++)
    {
        RenderStateCache[i].value = RenderStateD3D[i];
        RenderStateCache[i].changed = FALSE;
    }

    NumRenderStateChanges = 0;

    return TRUE;
}

static RwBool
D3D9ClearCacheTextureStageStates(void)
{
    RwUInt32 i, stage;

    memset(TextureStageStateD3D, 0xffffffff, sizeof(TextureStageStateD3D));

    for (stage = 0; stage < RWD3D9_MAX_TEXTURE_STAGES; stage++)
    {
        for (i = 0; i < MAX_TEXTURESTAGESTATE_CACHED; i++)
        {
            TextureStageStateCache[stage][i].value = 0xffffffff;
            TextureStageStateCache[stage][i].changed = FALSE;
        }
    }

    NumTextureStageStateChanges = 0;

    return TRUE;
}

static RwBool
D3D9ClearCacheSamplerStates(void)
{
    memset(SamplerStageStateD3D, 0xffffffff, sizeof(SamplerStageStateD3D));

    return TRUE;
}

static RwBool
D3D9ClearCacheMaterial(void)
{
    memset(&LastMaterial, 0, sizeof(D3DMATERIAL9));
    LastMaterialDiffuse = 0.0f;
    LastMaterialAmbient = 0.0f;
    LastMaterialAmbientSaturated.red = 0.0f;
    LastMaterialAmbientSaturated.green = 0.0f;
    LastMaterialAmbientSaturated.blue = 0.0f;
    LastMaterialFlags = 0;
    LastMaterialColor = 0;

    return TRUE;
}

void
_rwD3D9RenderStateOpen(void)
{
    RwInt32 stage;

    D3D9ClearCacheRenderStates();
    D3D9ClearCacheTextureStageStates();
    D3D9ClearCacheSamplerStates();
    D3D9ClearCacheMaterial();

    /* Fog */
    _RwD3D9StateCache.fogEnable = FALSE;
    _RwD3D9StateCache.fogType = rwFOGTYPELINEAR;
    _RwD3D9StateCache.fogDensity = 1.0f;
    _RwD3D9StateCache.fogColor = 0;

    RwD3D9SetRenderState(D3DRS_FOGENABLE, FALSE);

    if ((_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_FOGTABLE) &&
        (_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_WFOG))
    {
        RwD3D9SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
        RwD3D9SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
        RwD3D9SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    }

    RwD3D9SetRenderState(D3DRS_FOGCOLOR, 0);

    /* Shading */
    RwD3D9SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    _RwD3D9StateCache.shadeMode = rwSHADEMODEGOURAUD;

    /* Z buffer */
    RwD3D9SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    RwD3D9SetRenderState(D3DRS_ZENABLE, TRUE);
    _RwD3D9StateCache.zWriteEnable = TRUE;
    _RwD3D9StateCache.zTestEnable = TRUE;

    /* Stencil */
    RwD3D9SetRenderState(D3DRS_STENCILENABLE, FALSE);
    RwD3D9SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
    RwD3D9SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
    RwD3D9SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
    RwD3D9SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    RwD3D9SetRenderState(D3DRS_STENCILREF, 0);
    RwD3D9SetRenderState(D3DRS_STENCILMASK, 0xffffffff);
    RwD3D9SetRenderState(D3DRS_STENCILWRITEMASK, 0xffffffff);
    _RwD3D9StateCache.stencilFunction = rwSTENCILFUNCTIONALWAYS;
    _RwD3D9StateCache.stencilMask = 0xffffffff;
    _RwD3D9StateCache.stencilWriteMask = 0xffffffff;
    _RwD3D9StateCache.stencilEnable = FALSE;
    _RwD3D9StateCache.stencilFail = rwSTENCILOPERATIONKEEP;
    _RwD3D9StateCache.stencilZFail = rwSTENCILOPERATIONKEEP;
    _RwD3D9StateCache.stencilPass = rwSTENCILOPERATIONKEEP;
    _RwD3D9StateCache.stencilRef = 0;

    /* Texture stages */
    for (stage = 0; stage < RWD3D9_MAX_TEXTURE_STAGES; stage++)
    {
        IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, NULL);
        _RwD3D9StateCache.stage[stage].curTexRaster = NULL;

        if (_RwD3D9DeviceCaps.TextureFilterCaps & D3DPTFILTERCAPS_MINFLINEAR)
        {
            RwD3D9SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
            RwD3D9SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
            _RwD3D9StateCache.stage[stage].filterMode = rwFILTERLINEAR;
        }
        else
        {
            RwD3D9SetSamplerState(stage, D3DSAMP_MINFILTER, D3DTEXF_POINT);
            RwD3D9SetSamplerState(stage, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
            _RwD3D9StateCache.stage[stage].filterMode = rwFILTERNEAREST;
        }

        RwD3D9SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);

        RwD3D9SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
        RwD3D9SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
        _RwD3D9StateCache.stage[stage].texAddressU = rwTEXTUREADDRESSWRAP;
        _RwD3D9StateCache.stage[stage].texAddressV = rwTEXTUREADDRESSWRAP;

        RwD3D9SetSamplerState(stage, D3DSAMP_BORDERCOLOR, 0xff000000); /* opaque black */
        _RwD3D9StateCache.stage[stage].borderColor = 0xff000000;

        _RwD3D9StateCache.stage[stage].maxAnisotropy = 1;
        RwD3D9SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, 1);

        /* Accepted as the original's: classes O and T, maintainer 2026-11-20 on #3296 (was FAKEMATCH #2167): a plain
           part of the D3D9 driver read off the SDK object, with no SDK text or libGTASA rows for it. `!= 0` for the two
           units of inline budget it costs, one of several forms that do: with the bare test, Open's budget after the
           caches' clearing is 1286, one short of expanding the first sampler set (71) after its sixteen render state
           sets (vch). Reset's own test is bare: it keeps its 19 expansions at 865 (crH) */
        if (stage != 0)
        {
            RwD3D9SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RwD3D9SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    }

    /* Blending */
    RwD3D9SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
    RwD3D9SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
    _RwD3D9StateCache.srcBlend = rwBLENDSRCALPHA;
    _RwD3D9StateCache.dstBlend = rwBLENDINVSRCALPHA;

    /* Alpha test */
    RwD3D9SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATER);
    _RwD3D9StateCache.alphaTestFunction = rwALPHATESTFUNCTIONGREATER;
    _RwD3D9StateCache.alphaTestEnable = TRUE;
    RwD3D9SetRenderState(D3DRS_ALPHAREF, 0);

    /* Alpha blending */
    RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    _RwD3D9StateCache.vertexAlphaBlendEnable = FALSE;
    _RwD3D9StateCache.textureAlphaBlendEnable = FALSE;

    RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);

    /* Culling */
    RwD3D9SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
    _RwD3D9StateCache.cullMode = rwCULLMODECULLBACK;

    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

    RwD3D9SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
    RwD3D9SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
    RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);

    RwD3D9SetRenderState(D3DRS_DITHERENABLE, _RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_DITHER);
    RwD3D9SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    RwD3D9SetRenderState(D3DRS_LOCALVIEWER, FALSE);
    RwD3D9SetRenderState(D3DRS_AMBIENT, 0xffffffff);
    RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);

    _rwD3D9RenderStateFlushCache();
}

void
_rwD3D9RenderStateReset(void)
{
    RwInt32 stage;
    RwUInt32 fogStart = RenderStateCache[D3DRS_FOGSTART].value;
    RwUInt32 fogEnd = RenderStateCache[D3DRS_FOGEND].value;
    RwUInt32 alphaRef = RenderStateCache[D3DRS_ALPHAREF].value;

    D3D9ClearCacheRenderStates();
    D3D9ClearCacheTextureStageStates();
    D3D9ClearCacheSamplerStates();
    D3D9ClearCacheMaterial();

    /* Fog */
    RwD3D9SetRenderState(D3DRS_FOGDENSITY, FLOATASDWORD(_RwD3D9StateCache.fogDensity));
    RwD3D9SetRenderState(D3DRS_FOGENABLE, _RwD3D9StateCache.fogEnable);

    if ((_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_FOGTABLE) &&
        (_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_WFOG))
    {
        RwD3D9SetRenderState(D3DRS_FOGTABLEMODE, _RwD3D9FogConvTable[_RwD3D9StateCache.fogType]);
        RwD3D9SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
        RwD3D9SetRenderState(D3DRS_FOGVERTEXMODE, _RwD3D9FogConvTable[_RwD3D9StateCache.fogType]);
    }

    RwD3D9SetRenderState(D3DRS_FOGSTART, fogStart);
    RwD3D9SetRenderState(D3DRS_FOGEND, fogEnd);
    RwD3D9SetRenderState(D3DRS_FOGCOLOR, _RwD3D9StateCache.fogColor);

    /* Shading */
    RwD3D9SetRenderState(D3DRS_SHADEMODE, _RwD3D9ShadeModeConvTable[_RwD3D9StateCache.shadeMode]);

    /* Z buffer */
    RwD3D9SetRenderState(D3DRS_ZWRITEENABLE, _RwD3D9StateCache.zWriteEnable);

    if (_RwD3D9StateCache.zTestEnable)
    {
        RwD3D9SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
    }

    if (_RwD3D9StateCache.zTestEnable || _RwD3D9StateCache.zWriteEnable)
    {
        RwD3D9SetRenderState(D3DRS_ZENABLE, TRUE);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_ZENABLE, FALSE);
    }

    /* Stencil */
    RwD3D9SetRenderState(D3DRS_STENCILENABLE, _RwD3D9StateCache.stencilEnable);
    RwD3D9SetRenderState(D3DRS_STENCILFAIL, _RwD3D9StencilOpConvTable[_RwD3D9StateCache.stencilFail]);
    RwD3D9SetRenderState(D3DRS_STENCILZFAIL, _RwD3D9StencilOpConvTable[_RwD3D9StateCache.stencilZFail]);
    RwD3D9SetRenderState(D3DRS_STENCILPASS, _RwD3D9StencilOpConvTable[_RwD3D9StateCache.stencilPass]);
    RwD3D9SetRenderState(D3DRS_STENCILFUNC, _RwD3D9CmpFuncConvTable[_RwD3D9StateCache.stencilFunction]);
    RwD3D9SetRenderState(D3DRS_STENCILREF, _RwD3D9StateCache.stencilRef);
    RwD3D9SetRenderState(D3DRS_STENCILMASK, _RwD3D9StateCache.stencilMask);
    RwD3D9SetRenderState(D3DRS_STENCILWRITEMASK, _RwD3D9StateCache.stencilWriteMask);

    /* Texture stages */
    for (stage = 0; stage < RWD3D9_MAX_TEXTURE_STAGES; stage++)
    {
        IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, NULL);
        _RwD3D9StateCache.stage[stage].curTexRaster = NULL;

        RwD3D9SetSamplerState(stage, D3DSAMP_MINFILTER,
                              _RwD3D9FilterModeConvTable[_RwD3D9StateCache.stage[stage].filterMode].minmag);
        RwD3D9SetSamplerState(stage, D3DSAMP_MAGFILTER,
                              _RwD3D9FilterModeConvTable[_RwD3D9StateCache.stage[stage].filterMode].minmag);
        RwD3D9SetSamplerState(stage, D3DSAMP_MIPFILTER,
                              _RwD3D9FilterModeConvTable[_RwD3D9StateCache.stage[stage].filterMode].mip);

        RwD3D9SetSamplerState(stage, D3DSAMP_ADDRESSU,
                              _RwD3D9AddressConvTable[_RwD3D9StateCache.stage[stage].texAddressU]);
        RwD3D9SetSamplerState(stage, D3DSAMP_ADDRESSV,
                              _RwD3D9AddressConvTable[_RwD3D9StateCache.stage[stage].texAddressV]);

        RwD3D9SetSamplerState(stage, D3DSAMP_BORDERCOLOR, _RwD3D9StateCache.stage[stage].borderColor);
        RwD3D9SetSamplerState(stage, D3DSAMP_MAXANISOTROPY, _RwD3D9StateCache.stage[stage].maxAnisotropy);

        if (stage)
        {
            RwD3D9SetTextureStageState(stage, D3DTSS_COLOROP, D3DTOP_DISABLE);
            RwD3D9SetTextureStageState(stage, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
        }
    }

    /* Blending */
    RwD3D9SetRenderState(D3DRS_SRCBLEND, _RwD3D9BlendConvTable[_RwD3D9StateCache.srcBlend]);
    RwD3D9SetRenderState(D3DRS_DESTBLEND, _RwD3D9BlendConvTable[_RwD3D9StateCache.dstBlend]);

    /* Alpha test */
    RwD3D9SetRenderState(D3DRS_ALPHAFUNC, _RwD3D9CmpFuncConvTable[_RwD3D9StateCache.alphaTestFunction]);
    RwD3D9SetRenderState(D3DRS_ALPHAREF, alphaRef);

    /* Alpha blending */
    if (_RwD3D9StateCache.vertexAlphaBlendEnable)
    {
        RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
        RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, _RwD3D9StateCache.alphaTestEnable);
    }
    else
    {
        RwD3D9SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    }

    _RwD3D9StateCache.textureAlphaBlendEnable = FALSE;

    RwD3D9SetRenderState(D3DRS_LIGHTING, FALSE);

    /* Culling */
    RwD3D9SetRenderState(D3DRS_CULLMODE, _RwD3D9CullModeConvTable[_RwD3D9StateCache.cullMode]);

    RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
    RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
    RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

    RwD3D9SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_MATERIAL);
    RwD3D9SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
    RwD3D9SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, D3DMCS_MATERIAL);

    RwD3D9SetRenderState(D3DRS_DITHERENABLE, _RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_DITHER);
    RwD3D9SetRenderState(D3DRS_SPECULARENABLE, FALSE);
    RwD3D9SetRenderState(D3DRS_LOCALVIEWER, FALSE);
    RwD3D9SetRenderState(D3DRS_AMBIENT, 0xffffffff);
    RwD3D9SetRenderState(D3DRS_NORMALIZENORMALS, FALSE);

    _rwD3D9RenderStateFlushCache();
}

RwBool
_rwD3D9RWGetRenderState(RwRenderState state, void *param)
{
    switch (state)
    {
    case rwRENDERSTATEFOGENABLE:
        *(RwBool *)param = _RwD3D9StateCache.fogEnable;
        return TRUE;

    case rwRENDERSTATEFOGTYPE:
        *(RwFogType *)param = _RwD3D9StateCache.fogType;
        return TRUE;

    case rwRENDERSTATEFOGCOLOR:
        *(RwUInt32 *)param = _RwD3D9StateCache.fogColor;
        return TRUE;

    case rwRENDERSTATEFOGDENSITY:
        *(RwReal *)param = _RwD3D9StateCache.fogDensity;
        return TRUE;

    case rwRENDERSTATETEXTUREADDRESS:
        if (_RwD3D9StateCache.stage[0].texAddressU == _RwD3D9StateCache.stage[0].texAddressV)
        {
            *(RwTextureAddressMode *)param = _RwD3D9StateCache.stage[0].texAddressU;
            return TRUE;
        }

        *(RwTextureAddressMode *)param = rwTEXTUREADDRESSNATEXTUREADDRESS;
        break;

    case rwRENDERSTATETEXTUREADDRESSU:
        *(RwTextureAddressMode *)param = _RwD3D9StateCache.stage[0].texAddressU;
        return TRUE;

    case rwRENDERSTATETEXTUREADDRESSV:
        *(RwTextureAddressMode *)param = _RwD3D9StateCache.stage[0].texAddressV;
        return TRUE;

    case rwRENDERSTATETEXTUREFILTER:
        *(RwTextureFilterMode *)param = _RwD3D9StateCache.stage[0].filterMode;
        return TRUE;

    case rwRENDERSTATETEXTURERASTER:
        *(RwRaster **)param = _RwD3D9StateCache.stage[0].curTexRaster;
        return TRUE;

    case rwRENDERSTATEZWRITEENABLE:
        *(RwBool *)param = _RwD3D9StateCache.zWriteEnable;
        return TRUE;

    case rwRENDERSTATEZTESTENABLE:
        *(RwBool *)param = _RwD3D9StateCache.zTestEnable;
        return TRUE;

    case rwRENDERSTATESRCBLEND:
        *(RwBlendFunction *)param = _RwD3D9StateCache.srcBlend;
        return TRUE;

    case rwRENDERSTATEDESTBLEND:
        *(RwBlendFunction *)param = _RwD3D9StateCache.dstBlend;
        return TRUE;

    case rwRENDERSTATESHADEMODE:
        *(RwShadeMode *)param = _RwD3D9StateCache.shadeMode;
        return TRUE;

    case rwRENDERSTATEVERTEXALPHAENABLE:
        *(RwBool *)param = _RwD3D9StateCache.vertexAlphaBlendEnable;
        return TRUE;

    case rwRENDERSTATEBORDERCOLOR:
        *(RwUInt32 *)param = _RwD3D9StateCache.stage[0].borderColor;
        return TRUE;

    case rwRENDERSTATECULLMODE:
        *(RwCullMode *)param = _RwD3D9StateCache.cullMode;
        return TRUE;

    case rwRENDERSTATESTENCILENABLE:
        *(RwBool *)param = _RwD3D9StateCache.stencilEnable;
        return TRUE;

    case rwRENDERSTATESTENCILFAIL:
        *(RwStencilOperation *)param = _RwD3D9StateCache.stencilFail;
        return TRUE;

    case rwRENDERSTATESTENCILZFAIL:
        *(RwStencilOperation *)param = _RwD3D9StateCache.stencilZFail;
        return TRUE;

    case rwRENDERSTATESTENCILPASS:
        *(RwStencilOperation *)param = _RwD3D9StateCache.stencilPass;
        return TRUE;

    case rwRENDERSTATESTENCILFUNCTION:
        *(RwStencilFunction *)param = _RwD3D9StateCache.stencilFunction;
        return TRUE;

    case rwRENDERSTATESTENCILFUNCTIONREF:
        *(RwInt32 *)param = _RwD3D9StateCache.stencilRef;
        return TRUE;

    case rwRENDERSTATESTENCILFUNCTIONMASK:
        *(RwInt32 *)param = _RwD3D9StateCache.stencilMask;
        return TRUE;

    case rwRENDERSTATESTENCILFUNCTIONWRITEMASK:
        *(RwInt32 *)param = _RwD3D9StateCache.stencilWriteMask;
        return TRUE;

    case rwRENDERSTATEALPHATESTFUNCTION:
        *(RwAlphaTestFunction *)param = _RwD3D9StateCache.alphaTestFunction;
        return TRUE;

    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        *(RwUInt32 *)param = RenderStateCache[D3DRS_ALPHAREF].value;
        return TRUE;

    default:
        break;
    }

    return FALSE;
}

RwBool
_rwD3D9RenderStateTextureAddress(RwTextureAddressMode addressMode)
{
    if (addressMode != _RwD3D9StateCache.stage[0].texAddressU)
    {
        _RwD3D9StateCache.stage[0].texAddressU = addressMode;

        SAMPLERSTATESET(0, D3DSAMP_ADDRESSU, _RwD3D9AddressConvTable[addressMode]);
    }

    if (addressMode != _RwD3D9StateCache.stage[0].texAddressV)
    {
        _RwD3D9StateCache.stage[0].texAddressV = addressMode;

        SAMPLERSTATESET(0, D3DSAMP_ADDRESSV, _RwD3D9AddressConvTable[addressMode]);
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateTextureAddressU(RwTextureAddressMode addressMode)
{
    if (addressMode != _RwD3D9StateCache.stage[0].texAddressU)
    {
        _RwD3D9StateCache.stage[0].texAddressU = addressMode;

        SAMPLERSTATESET(0, D3DSAMP_ADDRESSU, _RwD3D9AddressConvTable[addressMode]);
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateTextureAddressV(RwTextureAddressMode addressMode)
{
    if (addressMode != _RwD3D9StateCache.stage[0].texAddressV)
    {
        _RwD3D9StateCache.stage[0].texAddressV = addressMode;

        SAMPLERSTATESET(0, D3DSAMP_ADDRESSV, _RwD3D9AddressConvTable[addressMode]);
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateTextureFilter(RwTextureFilterMode filterMode)
{
    if (_RwD3D9StateCache.stage[0].maxAnisotropy > 1)
    {
        _RwD3D9StateCache.stage[0].maxAnisotropy = 1;

        SAMPLERSTATESET(0, D3DSAMP_MAXANISOTROPY, 1);
    }

    if (filterMode != _RwD3D9StateCache.stage[0].filterMode)
    {
        const D3DTEXTUREFILTERTYPE minmag = _RwD3D9FilterModeConvTable[filterMode].minmag;
        const D3DTEXTUREFILTERTYPE mip = _RwD3D9FilterModeConvTable[filterMode].mip;

        _RwD3D9StateCache.stage[0].filterMode = filterMode;

        SAMPLERSTATESET(0, D3DSAMP_MINFILTER, minmag);
        SAMPLERSTATESET(0, D3DSAMP_MAGFILTER, minmag);

        RwD3D9SetSamplerState(0, D3DSAMP_MIPFILTER, mip);
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateSrcBlend(RwBlendFunction srcBlend)
{
    if (srcBlend != _RwD3D9StateCache.srcBlend)
    {
        RENDERSTATESETCHANGED(D3DRS_SRCBLEND, _RwD3D9BlendConvTable[srcBlend]);

        _RwD3D9StateCache.srcBlend = srcBlend;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateDestBlend(RwBlendFunction dstBlend)
{
    if (dstBlend != _RwD3D9StateCache.dstBlend)
    {
        RENDERSTATESETCHANGED(D3DRS_DESTBLEND, _RwD3D9BlendConvTable[dstBlend]);

        _RwD3D9StateCache.dstBlend = dstBlend;
    }

    return TRUE;
}

RwBool
_rwD3D9RWSetRasterStage(RwRaster *raster, RwUInt32 stage)
{
    _rwD3D9RasterExt *rasExt;

    if (raster)
    {
        rasExt = RASTEREXTFROMRASTER(raster);
    }
    else
    {
        rasExt = NULL;
    }

    /* Only the first stage's raster decides the alpha blending */
    if (stage == 0)
    {
        if (raster && rasExt->alpha)
        {
            if (!_RwD3D9StateCache.textureAlphaBlendEnable)
            {
                _RwD3D9StateCache.textureAlphaBlendEnable = TRUE;

                if (!_RwD3D9StateCache.vertexAlphaBlendEnable)
                {
                    RENDERSTATESETCHANGED(D3DRS_ALPHABLENDENABLE, TRUE);
                    RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, _RwD3D9StateCache.alphaTestEnable);
                }
            }
        }
        else
        {
            if (_RwD3D9StateCache.textureAlphaBlendEnable)
            {
                _RwD3D9StateCache.textureAlphaBlendEnable = FALSE;

                if (!_RwD3D9StateCache.vertexAlphaBlendEnable)
                {
                    RENDERSTATESETCHANGED(D3DRS_ALPHABLENDENABLE, FALSE);
                    RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                }
            }
        }
    }

    if (raster != _RwD3D9StateCache.stage[stage].curTexRaster)
    {
        _RwD3D9StateCache.stage[stage].curTexRaster = raster;

        if (raster)
        {
            IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, (LPDIRECT3DBASETEXTURE9)rasExt->texture);

            if (rasExt->palette)
            {
                IDirect3DDevice9_SetCurrentTexturePalette(_RwD3DDevice, rasExt->palette->globalindex);
            }
        }
        else
        {
            IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, NULL);
        }
    }

    return TRUE;
}

RwRaster *
_rwD3D9RWGetRasterStage(RwUInt32 stage)
{
    return _RwD3D9StateCache.stage[stage].curTexRaster;
}

void
_rwD3D9SetTextureAnisotropyOffset(RwInt32 anisotTextureOffset)
{
    D3D9AnisotTextureOffset = anisotTextureOffset;
}

void
_rwD3D9RenderStateForgetTexture(RwUInt32 stage)
{
    _RwD3D9StateCache.stage[stage].curTexRaster = NULL;
    IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, NULL);
}

RwBool
RwD3D9SetTexture(RwTexture *texture, RwUInt32 stage)
{
    if (texture)
    {
        RwTextureAddressMode addressingU, addressingV;
        RwTextureFilterMode filterMode;

        addressingU = RwTextureGetAddressingU(texture);

        if (addressingU != _RwD3D9StateCache.stage[stage].texAddressU)
        {
            _RwD3D9StateCache.stage[stage].texAddressU = addressingU;

            SAMPLERSTATESET(stage, D3DSAMP_ADDRESSU, _RwD3D9AddressConvTable[addressingU]);
        }

        addressingV = RwTextureGetAddressingV(texture);

        if (addressingV != _RwD3D9StateCache.stage[stage].texAddressV)
        {
            _RwD3D9StateCache.stage[stage].texAddressV = addressingV;

            SAMPLERSTATESET(stage, D3DSAMP_ADDRESSV, _RwD3D9AddressConvTable[addressingV]);
        }

        filterMode = RwTextureGetFilterMode(texture);

        if (D3D9AnisotTextureOffset > 0)
        {
            const RwInt32 anisotropy = *RWPLUGINOFFSETCONST(RwUInt8, texture, D3D9AnisotTextureOffset);

            if (_RwD3D9StateCache.stage[stage].maxAnisotropy != anisotropy)
            {
                _RwD3D9StateCache.stage[stage].maxAnisotropy = anisotropy;

                /* the first stage's, whichever stage this is */
                SAMPLERSTATESET(0, D3DSAMP_MAXANISOTROPY, anisotropy);
            }

            if (anisotropy > 1)
            {
                filterMode = (RwTextureFilterMode)D3D9FILTERANISOTROPIC;
            }
        }

        if (_RwD3D9StateCache.stage[stage].filterMode != filterMode)
        {
            const D3DTEXTUREFILTERTYPE minmag = _RwD3D9FilterModeConvTable[filterMode].minmag;
            D3DTEXTUREFILTERTYPE mip;

            _RwD3D9StateCache.stage[stage].filterMode = filterMode;

            mip = _RwD3D9FilterModeConvTable[filterMode].mip;

            SAMPLERSTATESET(stage, D3DSAMP_MINFILTER, minmag);
            SAMPLERSTATESET(stage, D3DSAMP_MAGFILTER, minmag);
            SAMPLERSTATESET(stage, D3DSAMP_MIPFILTER, mip);
        }

        _rwD3D9RWSetRasterStage(texture->raster, stage);
    }
    else
    {
        if (stage == 0 && _RwD3D9StateCache.textureAlphaBlendEnable)
        {
            _RwD3D9StateCache.textureAlphaBlendEnable = FALSE;

            if (!_RwD3D9StateCache.vertexAlphaBlendEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ALPHABLENDENABLE, FALSE);
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            }
        }

        if (_RwD3D9StateCache.stage[stage].curTexRaster != NULL)
        {
            _RwD3D9StateCache.stage[stage].curTexRaster = NULL;

            IDirect3DDevice9_SetTexture(_RwD3DDevice, stage, NULL);
        }
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateVertexAlphaEnable(RwBool enable)
{
    if (enable)
    {
        if (!_RwD3D9StateCache.vertexAlphaBlendEnable)
        {
            _RwD3D9StateCache.vertexAlphaBlendEnable = TRUE;

            if (!_RwD3D9StateCache.textureAlphaBlendEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ALPHABLENDENABLE, TRUE);
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, _RwD3D9StateCache.alphaTestEnable);
            }
        }
    }
    else
    {
        if (_RwD3D9StateCache.vertexAlphaBlendEnable)
        {
            _RwD3D9StateCache.vertexAlphaBlendEnable = FALSE;

            if (!_RwD3D9StateCache.textureAlphaBlendEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ALPHABLENDENABLE, FALSE);
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
            }
        }
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateIsVertexAlphaEnable(void)
{
    return _RwD3D9StateCache.vertexAlphaBlendEnable;
}

RwBool
_rwD3D9RenderStateStencilEnable(RwBool enable)
{
    if (enable != _RwD3D9StateCache.stencilEnable)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILENABLE, enable);

        _RwD3D9StateCache.stencilEnable = enable;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilFail(RwStencilOperation operation)
{
    if (operation != _RwD3D9StateCache.stencilFail)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILFAIL, _RwD3D9StencilOpConvTable[operation]);

        _RwD3D9StateCache.stencilFail = operation;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilZFail(RwStencilOperation operation)
{
    if (operation != _RwD3D9StateCache.stencilZFail)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILZFAIL, _RwD3D9StencilOpConvTable[operation]);

        _RwD3D9StateCache.stencilZFail = operation;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilPass(RwStencilOperation operation)
{
    if (operation != _RwD3D9StateCache.stencilPass)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILPASS, _RwD3D9StencilOpConvTable[operation]);

        _RwD3D9StateCache.stencilPass = operation;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilFunction(RwStencilFunction function)
{
    if (function != _RwD3D9StateCache.stencilFunction)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILFUNC, _RwD3D9CmpFuncConvTable[function]);

        _RwD3D9StateCache.stencilFunction = function;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilFunctionRef(RwInt32 ref)
{
    if (ref != _RwD3D9StateCache.stencilRef)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILREF, ref);

        _RwD3D9StateCache.stencilRef = ref;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilFunctionMask(RwInt32 mask)
{
    if (mask != _RwD3D9StateCache.stencilMask)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILMASK, mask);

        _RwD3D9StateCache.stencilMask = mask;
    }

    return TRUE;
}

RwBool
_rwD3D9RenderStateStencilFunctionWriteMask(RwInt32 writeMask)
{
    if (writeMask != _RwD3D9StateCache.stencilWriteMask)
    {
        RENDERSTATESETCHANGED(D3DRS_STENCILWRITEMASK, writeMask);

        _RwD3D9StateCache.stencilWriteMask = writeMask;
    }

    return TRUE;
}

/* The five statics below are only called by _rwD3D9RWSetRenderState, so VC6 emits them after it, in the order it
   calls them (7fea70-7fed00) */
static RwBool
rwD3D9RenderStateZWriteEnable(RwBool enable)
{
    if (enable)
    {
        if (!_RwD3D9StateCache.zWriteEnable)
        {
            if (!_RwD3D9StateCache.zTestEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ZENABLE, TRUE);
            }

            RENDERSTATESETCHANGED(D3DRS_ZWRITEENABLE, TRUE);

            _RwD3D9StateCache.zWriteEnable = TRUE;
        }
    }
    else
    {
        if (_RwD3D9StateCache.zWriteEnable)
        {
            if (!_RwD3D9StateCache.zTestEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ZENABLE, FALSE);
            }

            RENDERSTATESETCHANGED(D3DRS_ZWRITEENABLE, FALSE);

            _RwD3D9StateCache.zWriteEnable = FALSE;
        }
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateZTestEnable(RwBool enable)
{
    if (enable)
    {
        if (!_RwD3D9StateCache.zTestEnable)
        {
            if (!_RwD3D9StateCache.zWriteEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ZENABLE, TRUE);
            }

            RENDERSTATESETCHANGED(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);

            _RwD3D9StateCache.zTestEnable = TRUE;
        }
    }
    else
    {
        if (_RwD3D9StateCache.zTestEnable)
        {
            if (!_RwD3D9StateCache.zWriteEnable)
            {
                RENDERSTATESETCHANGED(D3DRS_ZENABLE, FALSE);
            }

            RENDERSTATESETCHANGED(D3DRS_ZFUNC, D3DCMP_ALWAYS);

            _RwD3D9StateCache.zTestEnable = FALSE;
        }
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateShadeMode(RwShadeMode shadeMode)
{
    if (shadeMode != _RwD3D9StateCache.shadeMode)
    {
        RENDERSTATESETCHANGED(D3DRS_SHADEMODE, _RwD3D9ShadeModeConvTable[shadeMode]);

        _RwD3D9StateCache.shadeMode = shadeMode;
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateBorderColor(RwUInt32 borderColor)
{
    if (borderColor != _RwD3D9StateCache.stage[0].borderColor)
    {
        _RwD3D9StateCache.stage[0].borderColor = borderColor;

        SAMPLERSTATESET(0, D3DSAMP_BORDERCOLOR, borderColor);
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateCullMode(RwCullMode cullMode)
{
    if (cullMode != _RwD3D9StateCache.cullMode)
    {
        RENDERSTATESETCHANGED(D3DRS_CULLMODE, _RwD3D9CullModeConvTable[cullMode]);

        _RwD3D9StateCache.cullMode = cullMode;
    }

    return TRUE;
}

/* (rwinl) The fog cases' setters. libGTASA's driver is OpenGL, so nothing of theirs is in its line table; their shape
   comes from rwcore.lib's d3d9rendst.obj, which is this file's code (same VC6, rcsid #1), read two ways:
   - Its symbol numbers: VC6's front end numbers labels as it reads the file, so the jump table's case labels
     ($L52802...$L52832) show what each case holds. Every case takes exactly one number, the alpha test case four (its
     three ifs) and the switch's exit label is three below the first case. In ours an explicit cast in a case's argument
     takes one more, an if inside a case at least one more, and `default: break;` a late number of its own. So every case
     is a call taking `value` (or `param`) as it is, with no default: the fog enable, colour, type and density cases too,
     as statics of their own that VC6 inlines and doesn't emit. The `xor eax, eax` ahead of the switch is `result`.
   - The inliner (VC6's C2 read in IDA, an exact replay, #2450): this function is 492, so its
     budget is 1000. Fog enable 136, colour 72, type 206, density 79, TextureAddress 147, U and V 81 leave 178 (ZWrite and
     ZTest, 221, called); SrcBlend and DestBlend (77) are expanded and leave 24, under ShadeMode's 77, so it and every
     setter after it are called, as in the SDK object. But the fog type setter's four compare-and-set stores are expanded
     there too, and a callee's own calls only get the budget left divided by the calls left in the caller (here 178 / 23),
     so RwD3D9SetRenderState (76) can't be what it calls; written out as code instead, they make it 378 and SrcBlend is
     called. Only a __forceinline callee is both always expanded and free, so the fog type setter's sets go through one:
     its name is ours (it's expanded everywhere, so the SDK object has no symbol for it).
   Without the do/while in RENDERSTATESETCHANGED and SAMPLERSTATESET, as the alpha test case's four numbers show
   (a do/while takes three), the sizes above fit; this function is then the SDK object's, instruction for instruction.
   Two numbers still differ: from GetRenderState's first case to this function's switch, ours 322 against the SDK's 313,
   and between the two functions' jump tables (numbered when the back end compiles each) 209 against 177. */
/* FAKEMATCH (#2462): an invented __forceinline copy of RwD3D9SetRenderState's body, used only by the fog type setter,
   whose callees get 178 / 23 of VC6's budget: only one of 40 nodes or less is free (the smallest split is 47/48),
   and as a static or static __inline it's 872 bytes off from +4 (pfv, #2462 comment 7206564598). The name is ours */
static __forceinline void
rwD3D9SetRenderStateInline(RwUInt32 state, RwUInt32 value)
{
    if (RenderStateCache[state].value != value)
    {
        RenderStateCache[state].value = value;

        if (!RenderStateCache[state].changed)
        {
            RenderStateCache[state].changed = TRUE;
            RenderStateChanges[NumRenderStateChanges++] = state;
        }
    }
}

static RwBool
rwD3D9RenderStateFogEnable(RwBool enable)
{
    if (enable)
    {
        if (!_RwD3D9StateCache.fogEnable &&
            (_RwD3D9DeviceCaps.RasterCaps & (D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGTABLE)))
        {
            RENDERSTATESETCHANGED(D3DRS_FOGENABLE, TRUE);

            _RwD3D9StateCache.fogEnable = TRUE;
        }
    }
    else
    {
        if (_RwD3D9StateCache.fogEnable)
        {
            RENDERSTATESETCHANGED(D3DRS_FOGENABLE, FALSE);

            _RwD3D9StateCache.fogEnable = FALSE;
        }
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateFogColor(RwUInt32 fogColor)
{
    if (fogColor != _RwD3D9StateCache.fogColor)
    {
        RENDERSTATESETCHANGED(D3DRS_FOGCOLOR, fogColor);

        _RwD3D9StateCache.fogColor = fogColor;
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateFogType(RwFogType fogType)
{
    if (fogType != _RwD3D9StateCache.fogType)
    {
        if ((_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_FOGTABLE) &&
            (_RwD3D9DeviceCaps.RasterCaps & D3DPRASTERCAPS_WFOG))
        {
            RENDERSTATESETCHANGED(D3DRS_FOGTABLEMODE, _RwD3D9FogConvTable[fogType]);
            rwD3D9SetRenderStateInline(D3DRS_FOGVERTEXMODE, D3DFOG_NONE);
        }
        else
        {
            rwD3D9SetRenderStateInline(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
            RENDERSTATESETCHANGED(D3DRS_FOGVERTEXMODE, _RwD3D9FogConvTable[fogType]);
        }

        _RwD3D9StateCache.fogType = fogType;
    }

    if (fogType == rwFOGTYPELINEAR)
    {
        const RwReal fogStart = dgGGlobals.curCamera->fogPlane;
        const RwReal fogEnd = dgGGlobals.curCamera->farPlane;

        rwD3D9SetRenderStateInline(D3DRS_FOGSTART, FLOATASDWORD(fogStart));
        rwD3D9SetRenderStateInline(D3DRS_FOGEND, FLOATASDWORD(fogEnd));
    }

    return TRUE;
}

static RwBool
rwD3D9RenderStateFogDensity(const RwReal *fogDensityPtr)
{
    const RwReal fogDensity = *fogDensityPtr;

    if (fogDensity != _RwD3D9StateCache.fogDensity)
    {
        RENDERSTATESETCHANGED(D3DRS_FOGDENSITY, FLOATASDWORD(fogDensity));

        _RwD3D9StateCache.fogDensity = fogDensity;
    }

    return TRUE;
}

RwBool
_rwD3D9RWSetRenderState(RwRenderState state, void *param)
{
    /* the ports' (#4835): a render state's value passed as a pointer, back through a pointer-sized integer (the
       raster's, a real pointer, is param itself) */
    const RwUInt32 value = (RwUInt32)(uintptr_t)param;
    RwBool result = FALSE;

    switch (state)
    {
    case rwRENDERSTATEFOGENABLE:
        result = rwD3D9RenderStateFogEnable(value);
        break;

    case rwRENDERSTATEFOGCOLOR:
        result = rwD3D9RenderStateFogColor(value);
        break;

    case rwRENDERSTATEFOGTYPE:
        result = rwD3D9RenderStateFogType(value);
        break;

    case rwRENDERSTATEFOGDENSITY:
        result = rwD3D9RenderStateFogDensity(param);
        break;

    case rwRENDERSTATETEXTUREADDRESS:
        result = _rwD3D9RenderStateTextureAddress(value);
        break;

    case rwRENDERSTATETEXTUREADDRESSU:
        result = _rwD3D9RenderStateTextureAddressU(value);
        break;

    case rwRENDERSTATETEXTUREADDRESSV:
        result = _rwD3D9RenderStateTextureAddressV(value);
        break;

    case rwRENDERSTATETEXTUREFILTER:
        result = _rwD3D9RenderStateTextureFilter(value);
        break;

    case rwRENDERSTATETEXTURERASTER:
        result = _rwD3D9RWSetRasterStage(param, 0);
        break;

    case rwRENDERSTATEZWRITEENABLE:
        result = rwD3D9RenderStateZWriteEnable(value);
        break;

    case rwRENDERSTATEZTESTENABLE:
        result = rwD3D9RenderStateZTestEnable(value);
        break;

    case rwRENDERSTATESRCBLEND:
        result = _rwD3D9RenderStateSrcBlend(value);
        break;

    case rwRENDERSTATEDESTBLEND:
        result = _rwD3D9RenderStateDestBlend(value);
        break;

    case rwRENDERSTATESHADEMODE:
        result = rwD3D9RenderStateShadeMode(value);
        break;

    case rwRENDERSTATEVERTEXALPHAENABLE:
        result = _rwD3D9RenderStateVertexAlphaEnable(value);
        break;

    case rwRENDERSTATEBORDERCOLOR:
        result = rwD3D9RenderStateBorderColor(value);
        break;

    case rwRENDERSTATETEXTUREPERSPECTIVE:
        /* always on */
        result = (value != FALSE);
        break;

    case rwRENDERSTATECULLMODE:
        result = rwD3D9RenderStateCullMode(value);
        break;

    case rwRENDERSTATESTENCILENABLE:
        result = _rwD3D9RenderStateStencilEnable(value);
        break;

    case rwRENDERSTATESTENCILFAIL:
        result = _rwD3D9RenderStateStencilFail(value);
        break;

    case rwRENDERSTATESTENCILZFAIL:
        result = _rwD3D9RenderStateStencilZFail(value);
        break;

    case rwRENDERSTATESTENCILPASS:
        result = _rwD3D9RenderStateStencilPass(value);
        break;

    case rwRENDERSTATESTENCILFUNCTION:
        result = _rwD3D9RenderStateStencilFunction(value);
        break;

    case rwRENDERSTATESTENCILFUNCTIONREF:
        result = _rwD3D9RenderStateStencilFunctionRef(value);
        break;

    case rwRENDERSTATESTENCILFUNCTIONMASK:
        result = _rwD3D9RenderStateStencilFunctionMask(value);
        break;

    case rwRENDERSTATESTENCILFUNCTIONWRITEMASK:
        result = _rwD3D9RenderStateStencilFunctionWriteMask(value);
        break;

    case rwRENDERSTATEALPHATESTFUNCTION:
        if (value != _RwD3D9StateCache.alphaTestFunction)
        {
            _RwD3D9StateCache.alphaTestFunction = value;
            _RwD3D9StateCache.alphaTestEnable = (value != rwALPHATESTFUNCTIONALWAYS);

            if (RenderStateCache[D3DRS_ALPHABLENDENABLE].value)
            {
                RwD3D9SetRenderState(D3DRS_ALPHATESTENABLE, _RwD3D9StateCache.alphaTestEnable);
            }

            RENDERSTATESETCHANGED(D3DRS_ALPHAFUNC, _RwD3D9CmpFuncConvTable[value]);
        }
        result = TRUE;
        break;

    case rwRENDERSTATEALPHATESTFUNCTIONREF:
        RwD3D9SetRenderState(D3DRS_ALPHAREF, value);
        result = TRUE;
        break;

    }

    return result;
}

