#include "D3D9pipe.h"
#include "d3d9device.h"
#include "d3d9vertexshader.h"

#include <string.h>

/* D3DX's matrix types (D3DX's NuGet package), as d3d9device.h reaches d3d9.h */
#include <d3dx9math.h>

/* The D3D9 vertex shader cache and the default vertex shader pipeline callbacks (the SDK's
   world/pipe/p2/d3d9/d3d9vertexshader.c, rpworld.lib's d3d9vertexshader.obj, which has the game's bytes but for
   _rpD3D9VertexShaderUpdateFogData and _rpD3D9GenerateVertexShader, the latter only two fog range tests and register
   colouring off). Android's driver is OpenGL, so only RenderWare's names carry over: function and global names are
   the SDK object's symbols, and the bodies come from the asm */

/* The file's RCS id, as every SDK source has one ahead of its code (rpdbgerr.c's form); the exe holds this one at
   8751d8, right ahead of _rpD3D9GenerateVertexShader's constant statics, which line up with the exe's only after it */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/world/pipe/p2/d3d9/d3d9vertexshader.c#1 $";

/* How many vertex shaders the cache keeps */
#define VERTEXSHADERCACHESIZE 256

/* A vertex shader in the cache, kept sorted by its descriptor. The SDK's headers don't have it, so the type and field
   names are ours */
typedef struct _rpD3D9VertexShaderCacheEntry _rpD3D9VertexShaderCacheEntry;

struct _rpD3D9VertexShaderCacheEntry
{
    RwUInt32 desc; /* the _rpD3D9VertexShaderDescriptor, as one value to compare */
    RwUInt32 lastUsed; /* the render frame it was last asked for in */
    void *shader;
    _rpD3D9VertexShaderDispatchDescriptor dispatch;
};

/* The vertex shader version the driver writes its shaders for (D3D9UseVersion, 0 for none): vs_1_1, vs_2_0, and vs_2_x
   when the card has vs_3_0 or vs_2_0 with dynamic flow control */
#define D3D9VSVERSION_1_1 10 /* real name unknown */
#define D3D9VSVERSION_2_0 20 /* real name unknown */
#define D3D9VSVERSION_2_X 25 /* real name unknown */

/* The most vertex shader constants the driver uses, whatever the caps' MaxVertexShaderConst */
#define D3D9VSMAXCONSTANTS 256 /* real name unknown */

/* The constants each light takes: a directional light its direction and colour, a point light its position and
   colour, and a spot light its position, direction, cone and colour. The point and spot lights go in groups of four,
   each group after a constant of its own that holds their four inverse radii, one in each component */
#define D3D9VSDIRECTIONALLIGHTCONSTANTS 2 /* real name unknown */
#define D3D9VSPOINTLIGHTCONSTANTS 2 /* real name unknown */
#define D3D9VSSPOTLIGHTCONSTANTS 4 /* real name unknown */
#define D3D9VSLIGHTSPERGROUP 4 /* real name unknown */

/* The constants the effects take: the bump map's, the environment map's and the UV animation's two-row texture
   matrices, and the cube map's camera position and three-row matrix */
#define D3D9VSBUMPMATRIXCONSTANTS 2 /* real name unknown */
#define D3D9VSENVMATRIXCONSTANTS 2 /* real name unknown */
#define D3D9VSUVANIMMATRIXCONSTANTS 2 /* real name unknown */
#define D3D9VSCUBEMATRIXCONSTANTS 3 /* real name unknown */
#define D3D9VSCUBEMAPCONSTANTS (1 + D3D9VSCUBEMATRIXCONSTANTS) /* real name unknown */

/* A spot light's cone is taken as at least D3D9VSSPOTCONEMARGIN wide in 1 - cos(angle): from a cosine of
   D3D9VSSPOTCONEMAXCOS (1 - the margin) up */
#define D3D9VSSPOTCONEMARGIN 0.001f /* real name unknown */
#define D3D9VSSPOTCONEMAXCOS 0.999f /* real name unknown */

/* The exponential fogs' density is passed scaled by log2(e), as the shader's expp raises 2, not e, to its power */
#define D3D9VSLOG2E 1.442695f /* real name unknown */

/* The size of the text buffer the shaders are written into before they're assembled */
#define D3D9VSTEXTSIZE 4096 /* real name unknown */

/* The bare numbers left (#4452) are the shaders' own layout: the texture coordinates come in from v5 on (dcl_texcoord0
   v5), so set i's register is v(i + 5) and the last one's v(numTexCoords + 4); a spot light's colour is its fourth
   constant, after its group's constant of radii (offsetSpotLights + 1 + 3), and the cube map's three matrix rows follow
   its camera position (offset + 1 to + 3). The caps' vertex shader version has the major version in its high byte and
   the minor in its low one (0x300 is 3.0). Colours are scaled from 0-255 to 0-1, the three light lists are the
   directional, point and spot lights, and D3DX's matrices are 16-byte aligned for its SSE code */

/* The file's common, a global with no value, which the linker lays out after every file's .bss (c9b0c0) */
RwV4d _rxD3D9VertexShaderConstants[D3D9VSCONSTANTSBUFFERSIZE];

/* The file's .bss (c926f8-c94c08), with _rpD3D9GenerateVertexShader's TextArray between the cache and the constant
   counts. The last three are set to 0: the original's .bss has them after the others, in this order, which VC6 gives
   only to definitions with an initialiser (symptom 2026-11-19-2241) */
static _rpD3D9VertexShaderCacheEntry VertexShaderCache[VERTEXSHADERCACHESIZE];
static RwUInt32 D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_MAX];
static RwInt32 NumShadersInCache;
static _rpD3D9VertexShaderCacheEntry *LastVertexShaderDesc = NULL;
static RwUInt32 D3D9UseVersion = 0;
RwUInt32 _rwD3D9VertexShaderMaxConstants = 0;

void *_rpD3D9GenerateVertexShader(const _rpD3D9VertexShaderDescriptor *desc,
                                  _rpD3D9VertexShaderDispatchDescriptor *dispatch);

RwUInt32
_rpD3D9GetNumConstantsUsed(const _rpD3D9VertexShaderDescriptor *desc)
{
    RwUInt32 numConstants = RWD3D9VSCONST_LIGHTS_OFFSET;

    if (desc->numDirectionalLights)
    {
        numConstants += desc->numDirectionalLights * D3D9VSDIRECTIONALLIGHTCONSTANTS;
    }

    if (desc->numPointLights)
    {
        numConstants += (desc->numPointLights + (D3D9VSLIGHTSPERGROUP - 1)) / D3D9VSLIGHTSPERGROUP +
                        desc->numPointLights * D3D9VSPOINTLIGHTCONSTANTS;
    }

    if (desc->numSpotLights)
    {
        numConstants += (desc->numSpotLights + (D3D9VSLIGHTSPERGROUP - 1)) / D3D9VSLIGHTSPERGROUP +
                        desc->numSpotLights * D3D9VSSPOTLIGHTCONSTANTS;
    }

    if (desc->modulateMaterial)
    {
        numConstants++;
    }

    if (desc->fogMode > rwD3D9VERTEXSHADERFOG_NONE)
    {
        numConstants++;
    }

    if (desc->effect)
    {
        numConstants += D3D9NumConstantsEffect[desc->effect];
    }

    if (desc->morphing)
    {
        numConstants++;
    }

    return numConstants;
}

void
_rpD3D9VertexShaderCachePurge(void)
{
    RwInt32 n;

    for (n = 0; n < NumShadersInCache; n++)
    {
        if (VertexShaderCache[n].shader)
        {
            RwD3D9DeleteVertexShader(VertexShaderCache[n].shader);
            VertexShaderCache[n].shader = NULL;
        }
    }

    NumShadersInCache = 0;

    memset(&VertexShaderCache[0], 0xff, sizeof(_rpD3D9VertexShaderCacheEntry));

    LastVertexShaderDesc = &VertexShaderCache[0];
}

/* (rwcol, 2026-11-14) _rpD3D9GetVertexShader matches with the cache hit as an early return of its own, its three
   statements repeated in the found arm, where the draft had both arms fall into one tail under a test of index (index
   = 0 for a hit). VC6 allocates registers before it cross-jumps the two identical tails into one, so before the merge
   the found arm's block (`&VertexShaderCache[index]`) also holds the tail's LastVertexShaderDesc load (n 2 -> 3, +4):
   index rises from 72 to 76, above the search's low bound (74), is coloured first and takes esi as the original's
   does. The code after the merge is the old draft's apart from those registers. */
/* Where desc is in the cache, or -1 - where it would go */
static RwInt32
D3D9VertexShaderCacheFind(RwUInt32 desc)
{
    RwInt32 low, high, count;

    low = 0;
    count = NumShadersInCache;

    if (count > 0)
    {
        high = count - 1;

        do
        {
            if (count > 1)
            {
                const RwInt32 mid = low + count / 2 + (count & 1) - 1;
                const RwUInt32 midDesc = VertexShaderCache[mid].desc;

                if (desc == midDesc)
                {
                    return mid;
                }

                if (desc < midDesc)
                {
                    high = mid - 1;
                }
                else
                {
                    low = mid + 1;
                }

                count = high - low + 1;
            }
            else
            {
                const RwUInt32 lowDesc = VertexShaderCache[low].desc;

                if (desc == lowDesc)
                {
                    return low;
                }

                if (desc < lowDesc)
                {
                    return -1 - low;
                }

                return -1 - (low + 1);
            }
        }
        while (count > 0);
    }

    return -1 - low;
}

void *
_rpD3D9GetVertexShader(const _rpD3D9VertexShaderDescriptor *desc, _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwInt32 index;
    void *shader;

    if (LastVertexShaderDesc->desc == *(const RwUInt32 *)desc)
    {
        LastVertexShaderDesc->lastUsed = RWSRCGLOBAL(renderFrame);

        *dispatch = LastVertexShaderDesc->dispatch;

        return LastVertexShaderDesc->shader;
    }

    index = D3D9VertexShaderCacheFind(*(const RwUInt32 *)desc);

    if (index >= 0)
    {
        LastVertexShaderDesc = &VertexShaderCache[index];

        LastVertexShaderDesc->lastUsed = RWSRCGLOBAL(renderFrame);

        *dispatch = LastVertexShaderDesc->dispatch;

        return LastVertexShaderDesc->shader;
    }

    shader = _rpD3D9GenerateVertexShader(desc, dispatch);

    if (NumShadersInCache >= VERTEXSHADERCACHESIZE)
    {
        /* The cache is full: the shader takes the place of the one used longest ago */
        _rpD3D9VertexShaderCacheEntry *oldest = &VertexShaderCache[0];
        RwInt32 n;

        for (n = 1; n < NumShadersInCache; n++)
        {
            if (VertexShaderCache[n].lastUsed < oldest->lastUsed)
            {
                oldest = &VertexShaderCache[n];
            }
        }

        oldest->desc = *(const RwUInt32 *)desc;
        oldest->lastUsed = RWSRCGLOBAL(renderFrame);

        if (oldest->shader)
        {
            RwD3D9DeleteVertexShader(oldest->shader);
        }

        oldest->shader = shader;
        oldest->dispatch = *dispatch;

        LastVertexShaderDesc = oldest;
    }
    else
    {
        const RwInt32 position = -1 - index;

        if (position < NumShadersInCache)
        {
            memmove(&VertexShaderCache[position + 1], &VertexShaderCache[position],
                    (RwUInt8 *)&VertexShaderCache[NumShadersInCache] - (RwUInt8 *)&VertexShaderCache[position]);
        }

        LastVertexShaderDesc = &VertexShaderCache[position];
        LastVertexShaderDesc->desc = *(const RwUInt32 *)desc;
        LastVertexShaderDesc->lastUsed = RWSRCGLOBAL(renderFrame);
        LastVertexShaderDesc->shader = shader;
        LastVertexShaderDesc->dispatch = *dispatch;

        NumShadersInCache++;
    }

    return shader;
}

/* D3DX's shader assembler: D3DX9_43.dll's (the Microsoft.DXSDK.D3DX package's header, x86 and x64), whose flag bits
   moved up one after the DirectX 9.0b SDK PC was built with: its D3DXSHADER_SKIPVALIDATION is (1 << 1), and 9.0b's
   (1 << 2) is D3DXSHADER_SKIPOPTIMIZATION there, which D3DXAssembleShader refuses (x64c: with 9.0b's value no vertex
   shader assembled, and the skinned atomics, the peds and CJ, weren't drawn) */
#include <d3dx9shader.h>

/* Writes a vertex shader for the descriptor in assembly, works out where its constants go (dispatch) and assembles
   it. rpworld.lib's d3d9vertexshader.obj (an older build, two fog range tests and the colouring apart) guides the
   statements and the statics' names and sections: TextArray, elements, and the two pointer tables as const arrays
   in .rdata after the file's rcsid, as both the object and the exe have them. The parts no text backs were tagged
   under #3010 until the maintainer accepted them as class O on #3296 (2026-11-20), the last of them the texture
   coordinate switch's first case group written as three arms:
   VC6 colours before it merges the identical tests, so the two copies give desc the references in call-free blocks
   that keep it in eax from the prelit test into the switch, as in the exe (symptom 2026-11-13-1501). The drafts'
   notes on how that was found are in git history before this change. */
void *
_rpD3D9GenerateVertexShader(const _rpD3D9VertexShaderDescriptor *desc, _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    static RwChar TextArray[D3D9VSTEXTSIZE];
    static const RwChar elements[4] = {'x', 'y', 'z', 'w'};
    static const RwChar *const maskelements[4] = {"x", "xy", "xyz", "xyzw"};
    static const RwChar *const replicateelements[4] = {"xxx", "yyy", "zzz", "www"};

    RwBool useNormals = FALSE;
    RwBool useTangents = FALSE;
    const RwChar *normalReg = NULL;
    const RwChar *posReg;
    RwChar *pText;
    LPD3DXBUFFER code = NULL;
    void *shader = NULL;
    RwUInt32 numWeights, normalizeNormals, modulateMaterial, effect, fogMode;
    RwUInt32 offsetPointLights = (RwUInt32)-1;
    RwUInt32 offsetSpotLights = (RwUInt32)-1;
    RwUInt32 constant;
    RwUInt32 numLights, i;
    RwUInt32 offset;

    effect = desc->effect;
    numWeights = desc->numWeights;
    normalizeNormals = desc->normalizeNormals;
    modulateMaterial = desc->modulateMaterial;
    fogMode = desc->fogMode;

    /* Lighting and the effects that need normals */
    if (desc->numDirectionalLights || desc->numPointLights || desc->numSpotLights ||
        effect == rwD3D9VERTEXSHADEREFFECT_BUMPMAP || effect == rwD3D9VERTEXSHADEREFFECT_ENVMAP ||
        effect == rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP || effect == rwD3D9VERTEXSHADEREFFECT_NORMALMAP ||
        effect == rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP || effect == rwD3D9VERTEXSHADEREFFECT_CUBEMAP ||
        effect == rwD3D9VERTEXSHADEREFFECT_BUMPCUBEMAP)
    {
        if (desc->normals)
        {
            useNormals = TRUE;

            if (effect == rwD3D9VERTEXSHADEREFFECT_NORMALMAP || effect == rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP)
            {
                useTangents = TRUE;
            }
        }
    }

    /* Where the constants go */
    memset(dispatch, 0xFF, sizeof(_rpD3D9VertexShaderDispatchDescriptor));

    constant = RWD3D9VSCONST_LIGHTS_OFFSET;

    if (desc->numDirectionalLights)
    {
        constant = RWD3D9VSCONST_LIGHTS_OFFSET + desc->numDirectionalLights * D3D9VSDIRECTIONALLIGHTCONSTANTS;
    }

    if (desc->numPointLights)
    {
        offsetPointLights = constant;
        constant += ((RwInt32)(desc->numPointLights + (D3D9VSLIGHTSPERGROUP - 1))) / D3D9VSLIGHTSPERGROUP +
                    desc->numPointLights * D3D9VSPOINTLIGHTCONSTANTS;
    }

    if (desc->numSpotLights)
    {
        offsetSpotLights = constant;
        constant += ((RwInt32)(desc->numSpotLights + (D3D9VSLIGHTSPERGROUP - 1))) / D3D9VSLIGHTSPERGROUP +
                    desc->numSpotLights * D3D9VSSPOTLIGHTCONSTANTS;
    }

    if (modulateMaterial)
    {
        dispatch->offsetMaterialColor = (RwUInt8)constant;
        constant++;
    }

    if ((RwInt32)fogMode > rwD3D9VERTEXSHADERFOG_NONE)
    {
        dispatch->offsetFogRange = (RwUInt8)constant;
        constant++;
    }

    if (desc->morphing)
    {
        dispatch->offsetMorphingCoef = (RwUInt8)constant;
        constant++;
    }

    if (numWeights > 0)
    {
        dispatch->offsetBoneMatrices = (RwUInt8)constant;
    }

    if (effect != rwD3D9VERTEXSHADEREFFECT_NONE)
    {
        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
        /* A local the object's register shows across the byte store, name invented */
        const RwUInt32 numConstantsEffect = D3D9NumConstantsEffect[effect];

        if (numConstantsEffect != 0)
        {
            if (numWeights > 0)
            {
                dispatch->offsetEffect = (RwUInt8)(_rwD3D9VertexShaderMaxConstants - numConstantsEffect);
            }
            else
            {
                dispatch->offsetEffect = (RwUInt8)constant;
                constant += numConstantsEffect;
            }
        }
    }

    /* The version */
    switch (D3D9UseVersion)
    {
        case D3D9VSVERSION_1_1:
            pText = TextArray + rwsprintf(TextArray, "vs_1_1\n");
            break;

        case D3D9VSVERSION_2_0:
            pText = TextArray + rwsprintf(TextArray, "vs_2_0\n");
            break;

        case D3D9VSVERSION_2_X:
            pText = TextArray + rwsprintf(TextArray, "vs_2_x\n");
            break;

        default:
            return NULL;
    }

    /* The declarations */
    pText += rwsprintf(pText, "dcl_position0 v0\n");

    if (numWeights > 0)
    {
        if (numWeights > 1)
        {
            pText += rwsprintf(pText, "dcl_blendweight0 v1\n");
        }

        pText += rwsprintf(pText, "dcl_blendindices0 v2\n");
    }

    if (desc->prelit)
    {
        pText += rwsprintf(pText, "dcl_color0 v4\n");
    }

    if (useNormals)
    {
        pText += rwsprintf(pText, "dcl_normal0 v3\n");
    }

    if (useTangents)
    {
        pText += rwsprintf(pText, "dcl_tangent0 v13\n");
    }

    switch (effect)
    {
        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
        /* The first case group as three arms whose tests VC6 merges back into one (the exe's), so
           desc has two more references in call-free blocks and stays in eax from the prelit test to here */
        case rwD3D9VERTEXSHADEREFFECT_BUMPMAP:
            if (desc->numTexCoords <= 0)
            {
                break;
            }
            goto texcoord0;
        case rwD3D9VERTEXSHADEREFFECT_ENVMAP:
            if (desc->numTexCoords <= 0)
            {
                break;
            }
            goto texcoord0;
        case rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP:
        case rwD3D9VERTEXSHADEREFFECT_DUALREPLICATE:
        case rwD3D9VERTEXSHADEREFFECT_UVANIM:
        case rwD3D9VERTEXSHADEREFFECT_CUBEMAP:
        case rwD3D9VERTEXSHADEREFFECT_BUMPCUBEMAP:
            if (desc->numTexCoords > 0)
            {
            texcoord0:
                pText += rwsprintf(pText, "dcl_texcoord0 v5\n");
            }
            break;

        case rwD3D9VERTEXSHADEREFFECT_DUAL:
        case rwD3D9VERTEXSHADEREFFECT_DUALUVANIM:
            if (desc->numTexCoords > 1)
            {
                pText += rwsprintf(pText, "dcl_texcoord1 v6\n");
            }
            break;

        default:
            for (i = 0; i < desc->numTexCoords; i++)
            {
                pText += rwsprintf(pText, "dcl_texcoord%u v%u\n", i, i + 5);
            }
            break;
    }

    if (desc->morphing)
    {
        pText += rwsprintf(pText, "dcl_position1 v14\n");

        if (useNormals)
        {
            pText += rwsprintf(pText, "dcl_normal1 v15\n");
        }
    }

    /* The position (and normal): morphed, skinned, or as they are */
    posReg = "v0";

    if (useNormals)
    {
        normalReg = "v3";
    }

    if (!desc->morphing && numWeights == 0)
    {
        pText += rwsprintf(pText, "m4x4 oPos.xyzw, v0, c[0]\n");
    }
    else
    {
        if (desc->morphing)
        {
            offset = dispatch->offsetMorphingCoef;

            if (numWeights == 0)
            {
                pText += rwsprintf(pText, "mul r3, v0, c[%d].x\n", offset);
                pText += rwsprintf(pText, "mad r3, v14, c[%d].y, r3\n", offset);
                posReg = "r3";

                if (useNormals)
                {
                    pText += rwsprintf(pText, "mul r5, v3, c[%d].x\n", offset);
                    pText += rwsprintf(pText, "mad r5, v15, c[%d].y, r5\n", offset);
                    normalReg = "r5";
                }
            }
            else
            {
                pText += rwsprintf(pText, "mul r2, v0, c[%d].x\n", offset);
                pText += rwsprintf(pText, "mad r2, v14, c[%d].y, r2\n", offset);
                posReg = "r2";

                if (useNormals)
                {
                    pText += rwsprintf(pText, "mul r4, v3, c[%d].x\n", offset);
                    pText += rwsprintf(pText, "mad r4, v15, c[%d].y, r4\n", offset);
                    normalReg = "r4";
                }
            }
        }

        if (numWeights > 0)
        {
            if (numWeights == 1)
            {
                if (D3D9UseVersion == D3D9VSVERSION_1_1)
                {
                    pText += rwsprintf(pText, "mov a0.x, v2.x\n");
                }
                else
                {
                    pText += rwsprintf(pText, "mova a0.x, v2.x\n");
                }

                pText += rwsprintf(pText, "m4x3 r3.xyz, %s, c[a0.x + %d]\n", posReg, constant);

                if (useNormals)
                {
                    pText += rwsprintf(pText, "m3x3 r5.xyz, %s, c[a0.x + %d]\n", normalReg, constant);
                }
            }
            else if (useNormals)
            {
                /* Blend the bone matrices first, then transform both */
                if (D3D9UseVersion >= D3D9VSVERSION_2_0)
                {
                    pText += rwsprintf(pText, "mova a0.%s, v2\n", maskelements[numWeights - 1]);

                    for (i = 0; i < numWeights; i++)
                    {
                        if (i != 0)
                        {
                            pText += rwsprintf(pText, "mad r8, v1.%c, c[a0.%c + %d], r8\n", elements[i], elements[i],
                                               constant);
                            pText += rwsprintf(pText, "mad r9, v1.%c, c[a0.%c + %d], r9\n", elements[i], elements[i],
                                               constant + 1);
                            pText += rwsprintf(pText, "mad r10, v1.%c, c[a0.%c + %d], r10\n", elements[i],
                                               elements[i], constant + 2);
                        }
                        else
                        {
                            pText += rwsprintf(pText, "mul r8, v1.%c, c[a0.%c + %d]\n", elements[i], elements[i],
                                               constant);
                            pText += rwsprintf(pText, "mul r9, v1.%c, c[a0.%c + %d]\n", elements[i], elements[i],
                                               constant + 1);
                            pText += rwsprintf(pText, "mul r10, v1.%c, c[a0.%c + %d]\n", elements[i], elements[i],
                                               constant + 2);
                        }
                    }
                }
                else
                {
                    for (i = 0; i < numWeights; i++)
                    {
                        pText += rwsprintf(pText, "mov a0.x, v2.%c\n", elements[i]);

                        if (i != 0)
                        {
                            pText += rwsprintf(pText, "mad r8, v1.%c, c[a0.x + %d], r8\n", elements[i], constant);
                            pText += rwsprintf(pText, "mad r9, v1.%c, c[a0.x + %d], r9\n", elements[i], constant + 1);
                            pText += rwsprintf(pText, "mad r10, v1.%c, c[a0.x + %d], r10\n", elements[i],
                                               constant + 2);
                        }
                        else
                        {
                            pText += rwsprintf(pText, "mul r8, v1.%c, c[a0.x + %d]\n", elements[i], constant);
                            pText += rwsprintf(pText, "mul r9, v1.%c, c[a0.x + %d]\n", elements[i], constant + 1);
                            pText += rwsprintf(pText, "mul r10, v1.%c, c[a0.x + %d]\n", elements[i], constant + 2);
                        }
                    }
                }

                pText += rwsprintf(pText, "m4x3 r3.xyz, %s, r8\n", posReg);
                pText += rwsprintf(pText, "m3x3 r5.xyz, %s, r8\n", normalReg);
            }
            else
            {
                /* Transform by each bone and blend the results */
                if (D3D9UseVersion >= D3D9VSVERSION_2_0)
                {
                    pText += rwsprintf(pText, "mova a0.%s, v2\n", maskelements[numWeights - 1]);

                    for (i = 0; i < numWeights; i++)
                    {
                        pText += rwsprintf(pText, "m4x3 r5.xyz, %s, c[a0.%c + %d]\n", posReg, elements[i], constant);

                        if (i == 0)
                        {
                            pText += rwsprintf(pText, "mul r3.xyz, v1.%c, r5.xyz\n", elements[i]);
                        }
                        else
                        {
                            pText += rwsprintf(pText, "mad r3.xyz, v1.%c, r5.xyz, r3.xyz\n", elements[i]);
                        }
                    }
                }
                else
                {
                    for (i = 0; i < numWeights; i++)
                    {
                        pText += rwsprintf(pText, "mov a0.x, v2.%c\n", elements[i]);
                        pText += rwsprintf(pText, "m4x3 r5.xyz, %s, c[a0.x + %d]\n", posReg, constant);

                        if (i == 0)
                        {
                            pText += rwsprintf(pText, "mul r3.xyz, v1.%c, r5.xyz\n", elements[i]);
                        }
                        else
                        {
                            pText += rwsprintf(pText, "mad r3.xyz, v1.%c, r5.xyz, r3.xyz\n", elements[i]);
                        }
                    }
                }
            }

            posReg = "r3";

            if (useNormals)
            {
                normalReg = "r5";
            }
        }

        pText += rwsprintf(pText, "mov r3.w, v0.w\n");
        pText += rwsprintf(pText, "m4x4 oPos.xyzw, r3, c[0]\n");
    }

    /* Fog */
    if ((RwInt32)fogMode > rwD3D9VERTEXSHADERFOG_NONE)
    {
        offset = dispatch->offsetFogRange;

        pText += rwsprintf(pText, "dp4 r0.w, %s, c[3]\n", posReg);

        switch (fogMode)
        {
            case rwD3D9VERTEXSHADERFOG_LINEAR:
                pText += rwsprintf(pText, "mad oFog, r0.w, c[%d].x, c[%d].y\n", offset, offset);
                break;

            case rwD3D9VERTEXSHADERFOG_EXP:
                pText += rwsprintf(pText, "mul r0.w, r0.w, c[%d].x\n", offset);
                pText += rwsprintf(pText, "expp r0.w, r0.w\n");
                pText += rwsprintf(pText, "rcp oFog, r0.w\n");
                break;

            case rwD3D9VERTEXSHADERFOG_EXP2:
                pText += rwsprintf(pText, "mul r0.w, r0.w, c[%d].x\n", offset);
                pText += rwsprintf(pText, "mul r0.w, r0.w, r0.w\n");
                pText += rwsprintf(pText, "expp r0.w, r0.w\n");
                pText += rwsprintf(pText, "rcp oFog, r0.w\n");
                break;
        }
    }

    if (useNormals && normalizeNormals)
    {
        pText += rwsprintf(pText, "dp3 r5.w, %s, %s\n", normalReg, normalReg);
        pText += rwsprintf(pText, "rsq r5.w, r5.w\n");
        pText += rwsprintf(pText, "mul r5.xyz, %s, r5.w\n", normalReg);
        normalReg = "r5";
    }

    if (!useTangents)
    {
        /* Vertex lighting */
        numLights = desc->numDirectionalLights + desc->numPointLights + desc->numSpotLights;

        if (useNormals && numLights > 0)
        {
            if (desc->prelit)
            {
                pText += rwsprintf(pText, "add r11, v4, c[4]\n");
            }
            else
            {
                pText += rwsprintf(pText, "mov r11, c[4]\n");
            }

            /* Directional lights, four at a time */
            if (desc->numDirectionalLights)
            {
                /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
                /* The count, base and group declared in each light type's block (here and in the
                   point and spot blocks), as the exe's slot sharing shows: base is three variables, not one */
                RwUInt32 numLightsType, base, numLightsGroup;

                numLightsType = desc->numDirectionalLights;

                for (base = 0; base < numLightsType; base += D3D9VSLIGHTSPERGROUP)
                {
                    /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
                    /* The object sets the constant up after the loop's guard and steps it by 8
                       with base, as a strength-reduced base * 2 does */
                    constant = RWD3D9VSCONST_LIGHTS_OFFSET + 1 + base * D3D9VSDIRECTIONALLIGHTCONSTANTS;
                    numLightsGroup = D3D9VSLIGHTSPERGROUP;
                    if (numLightsType - base < D3D9VSLIGHTSPERGROUP)
                    {
                        numLightsGroup = numLightsType - base;
                    }

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        pText += rwsprintf(pText, "dp3 r6.%c, c[%d], %s\n", elements[i],
                                           constant - 1 + i * D3D9VSDIRECTIONALLIGHTCONSTANTS, normalReg);
                    }

                    pText += rwsprintf(pText, "max r6.%s, c[5].w, -r6.%s\n", maskelements[numLightsGroup - 1],
                                       maskelements[numLightsGroup - 1]);

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        if (numLights <= 1 && !modulateMaterial)
                        {
                            pText += rwsprintf(pText, "mad oD0, c[%d], r6.%c, r11\n",
                                               constant + i * D3D9VSDIRECTIONALLIGHTCONSTANTS, elements[i]);
                        }
                        else
                        {
                            pText += rwsprintf(pText, "mad r11.xyz, c[%d].xyz, r6.%s, r11.xyz\n",
                                               constant + i * D3D9VSDIRECTIONALLIGHTCONSTANTS, replicateelements[i]);
                        }

                        numLights--;
                    }
                }
            }

            /* Point lights, four at a time, each group with its ranges in a constant of its own */
            if (desc->numPointLights)
            {
                RwUInt32 numLightsType, base, numLightsGroup;

                numLightsType = desc->numPointLights;

                for (base = 0; base < numLightsType; base += D3D9VSLIGHTSPERGROUP)
                {
                    const RwChar *mask;

                    numLightsGroup = D3D9VSLIGHTSPERGROUP;
                    if (numLightsType - base < D3D9VSLIGHTSPERGROUP)
                    {
                        numLightsGroup = numLightsType - base;
                    }

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        pText += rwsprintf(pText, "add r7.xyz, -c[%d].xyz, %s.xyz\n",
                                           offsetPointLights + 1 + i * D3D9VSPOINTLIGHTCONSTANTS, posReg);
                        pText += rwsprintf(pText, "dp3 r1.%c, r7, r7\n", elements[i]);
                        pText += rwsprintf(pText, "rsq r1.%c, r1.%c\n", elements[i], elements[i]);
                        pText += rwsprintf(pText, "dp3 r6.%c, %s, r7\n", elements[i], normalReg);
                    }

                    mask = maskelements[numLightsGroup - 1];

                    pText += rwsprintf(pText, "max r8.%s, c[%d].%s, r1.%s\n", mask, offsetPointLights, mask, mask);
                    pText += rwsprintf(pText, "max r6.%s, c[%d].wwww, -r6.%s\n", mask, offsetPointLights + 1, mask);
                    pText += rwsprintf(pText, "add r8.%s, -c[%d].%s, r8.%s\n", mask, offsetPointLights, mask, mask);
                    pText += rwsprintf(pText, "mul r6.%s, r6.%s, r8.%s\n", mask, mask, mask);

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        if (numLights <= 1 && !modulateMaterial)
                        {
                            pText += rwsprintf(pText, "mad oD0, c[%d], r6.%c, r11\n",
                                               offsetPointLights + 2 + i * D3D9VSPOINTLIGHTCONSTANTS, elements[i]);
                        }
                        else
                        {
                            pText +=
                                rwsprintf(pText, "mad r11.xyz, c[%d].xyz, r6.%s, r11.xyz\n",
                                          offsetPointLights + 2 + i * D3D9VSPOINTLIGHTCONSTANTS, replicateelements[i]);
                        }

                        numLights--;
                    }

                    offsetPointLights += numLightsGroup * D3D9VSPOINTLIGHTCONSTANTS + 1;
                }
            }

            /* Spot lights, four at a time */
            if (desc->numSpotLights)
            {
                RwUInt32 numLightsType, base, numLightsGroup;

                numLightsType = desc->numSpotLights;

                for (base = 0; base < numLightsType; base += D3D9VSLIGHTSPERGROUP)
                {
                    const RwChar *mask;

                    numLightsGroup = D3D9VSLIGHTSPERGROUP;
                    if (numLightsType - base < D3D9VSLIGHTSPERGROUP)
                    {
                        numLightsGroup = numLightsType - base;
                    }

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
                        /* The light's first constant in offset, with the other two as offset + 1
                           and + 2, so VC6 has no "+ 2" temp to give ebx and keeps numLightsGroup there as the exe
                           does; the direct "offsetSpotLights + K + i * 4" spellings all leave it on the stack */
                        offset = offsetSpotLights + 1 + i * D3D9VSSPOTLIGHTCONSTANTS;
                        pText += rwsprintf(pText, "add r7.xyz, -c[%d].xyz, %s.xyz\n", offset,
                                           posReg);
                        pText += rwsprintf(pText, "dp3 r1.%c, r7, r7\n", elements[i]);
                        pText += rwsprintf(pText, "rsq r1.%c, r1.%c\n", elements[i], elements[i]);
                        pText += rwsprintf(pText, "dp3 r6.%c, %s, r7\n", elements[i], normalReg);
                        pText += rwsprintf(pText, "mul r7.xyz, r7.xyz, r1.%c\n", elements[i]);
                        pText += rwsprintf(pText, "dp3 r7.w, r7, c[%d]\n", offset + 1);
                        pText += rwsprintf(pText, "mad r9.%c, r7.w, c[%d].x, c[%d].y\n", elements[i],
                                           offset + 2, offset + 2);
                    }

                    mask = maskelements[numLightsGroup - 1];

                    pText += rwsprintf(pText, "max r8.%s, c[%d].%s, r1.%s\n", mask, offsetSpotLights, mask, mask);
                    pText += rwsprintf(pText, "max r9.%s, c[%d].wwww, r9.%s\n", mask, offsetSpotLights + 1, mask);
                    pText += rwsprintf(pText, "max r6.%s, c[%d].wwww, -r6.%s\n", mask, offsetSpotLights + 1, mask);
                    pText += rwsprintf(pText, "add r8.%s, -c[%d].%s, r8.%s\n", mask, offsetSpotLights, mask, mask);
                    pText += rwsprintf(pText, "mul r6.%s, r6.%s, r8.%s\n", mask, mask, mask);
                    pText += rwsprintf(pText, "mul r6.%s, r6.%s, r9.%s\n", mask, mask, mask);

                    for (i = 0; i < numLightsGroup; i++)
                    {
                        if (numLights <= 1 && !modulateMaterial)
                        {
                            pText += rwsprintf(pText, "mad oD0, c[%d], r6.%c, r11\n",
                                               offsetSpotLights + 4 + i * D3D9VSSPOTLIGHTCONSTANTS, elements[i]);
                        }
                        else
                        {
                            pText +=
                                rwsprintf(pText, "mad r11.xyz, c[%d].xyz, r6.%s, r11.xyz\n",
                                          offsetSpotLights + 4 + i * D3D9VSSPOTLIGHTCONSTANTS, replicateelements[i]);
                        }

                        numLights--;
                    }

                    offsetSpotLights += numLightsGroup * D3D9VSSPOTLIGHTCONSTANTS + 1;
                }
            }

            if (modulateMaterial)
            {
                pText += rwsprintf(pText, "mul oD0, r11, c[%d]\n", dispatch->offsetMaterialColor);
            }
        }
        else if (modulateMaterial)
        {
            if (desc->prelit)
            {
                pText += rwsprintf(pText, "add r11, v4, c[4]\n");
            }
            else
            {
                pText += rwsprintf(pText, "mov r11, c[4]\n");
            }

            pText += rwsprintf(pText, "mul oD0, r11, c[%d]\n", dispatch->offsetMaterialColor);
        }
        else if (desc->prelit)
        {
            pText += rwsprintf(pText, "add oD0, v4, c[4]\n");
        }
        else
        {
            pText += rwsprintf(pText, "mov oD0, c[4]\n");
        }
    }
    else
    {
        /* Normal maps: the light in tangent space, into a texture coordinate (or the colours) */
        if (numWeights > 0)
        {
            if (numWeights == 1)
            {
                pText += rwsprintf(pText, "m3x3 r4.xyz, v13, c[a0.x + %d]\n", constant);
            }
            else
            {
                pText += rwsprintf(pText, "m3x3 r4.xyz, v13, r8\n");
            }

            if (normalizeNormals)
            {
                pText += rwsprintf(pText, "dp3 r4.w, r4, r4\n");
                pText += rwsprintf(pText, "rsq r4.w, r4.w\n");
                pText += rwsprintf(pText, "mul r4.xyz, r4, r4.w\n");
            }

            pText += rwsprintf(pText, "slt r4.w, v13.w, v13.w\n");
        }
        else
        {
            pText += rwsprintf(pText, "mov r4, v13\n");
        }

        if (desc->morphing || numWeights > 0)
        {
            pText += rwsprintf(pText, "mov %s.w, v3.w\n", normalReg);
        }

        pText += rwsprintf(pText, "mul r2, r4.zxyw, %s.yzxw\n", normalReg);
        pText += rwsprintf(pText, "mad r2, r4.yzxw, %s.zxyw, -r2\n", normalReg);

        if (normalizeNormals)
        {
            pText += rwsprintf(pText, "dp3 r2.w, r2, r2\n");
            pText += rwsprintf(pText, "rsq r2.w, r2.w\n");
            pText += rwsprintf(pText, "mul r2.xyz, r2, r2.w\n");
        }

        if (desc->prelit)
        {
            pText += rwsprintf(pText, "mov oD0, v4\n");
        }

        if (desc->numDirectionalLights)
        {
            pText += rwsprintf(pText, "dp3 r1.x, c[5], r4\n");
            pText += rwsprintf(pText, "dp3 r1.y, c[5], r2\n");
            pText += rwsprintf(pText, "dp3 r1.z, c[5], %s\n", normalReg);
            pText += rwsprintf(pText, "dp3 r1.w, r1, r1\n");
            pText += rwsprintf(pText, "rsq r1.w, r1.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r1.w\n");

            if (effect != rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP)
            {
                pText += rwsprintf(pText, "mad oT2.xyz, r1, c[5].w, c[5].w\n");
            }
            else if (desc->prelit)
            {
                pText += rwsprintf(pText, "mad oD1.xyz, r1, c[5].w, c[5].w\n");
            }
            else
            {
                pText += rwsprintf(pText, "mad oD0.xyz, r1, c[5].w, c[5].w\n");
            }
        }
        else if (desc->numPointLights)
        {
            pText += rwsprintf(pText, "add r7.xyz, -c[1 + 5].xyz, %s.xyz\n", posReg);
            pText += rwsprintf(pText, "dp3 r7.w, r7, r7\n");
            pText += rwsprintf(pText, "rsq r7.w, r7.w\n");
            pText += rwsprintf(pText, "mul r7.xyz, r7, r7.w\n");
            pText += rwsprintf(pText, "rcp r7.w, r7.w\n");
            pText += rwsprintf(pText, "mad r7.w, r7.w, c[5].x, c[5].y\n");
            pText += rwsprintf(pText, "max r7.w, r7.w, c[5].w\n");
            pText += rwsprintf(pText, "dp3 r1.x, r7, r4\n");
            pText += rwsprintf(pText, "dp3 r1.y, r7, r2\n");
            pText += rwsprintf(pText, "dp3 r1.z, r7, %s\n", normalReg);
            pText += rwsprintf(pText, "dp3 r1.w, r1, r1\n");
            pText += rwsprintf(pText, "rsq r1.w, r1.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r1.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r7.w\n");

            if (effect != rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP)
            {
                pText += rwsprintf(pText, "mad oT2.xyz, r1, c[5].z, c[5].z\n");
            }
            else if (desc->prelit)
            {
                pText += rwsprintf(pText, "mad oD1.xyz, r1, c[5].z, c[5].z\n");
            }
            else
            {
                pText += rwsprintf(pText, "mad oD0.xyz, r1, c[5].z, c[5].z\n");
            }
        }
        else if (desc->numSpotLights)
        {
            pText += rwsprintf(pText, "add r7.xyz, -c[1 + 5].xyz, %s.xyz\n", posReg);
            pText += rwsprintf(pText, "dp3 r7.w, r7, r7\n");
            pText += rwsprintf(pText, "rsq r7.w, r7.w\n");
            pText += rwsprintf(pText, "mul r7.xyz, r7, r7.w\n");
            pText += rwsprintf(pText, "dp3 r9.w, r7, c[2 + 5]\n");
            pText += rwsprintf(pText, "mad r9.w, r9.w, c[3 + 5].x, c[3 + 5].y\n");
            pText += rwsprintf(pText, "rcp r7.w, r7.w\n");
            pText += rwsprintf(pText, "mad r7.w, r7.w, c[5].x, c[5].y\n");
            pText += rwsprintf(pText, "max r7.w, r7.w, c[5].w\n");
            pText += rwsprintf(pText, "max r9.w, r9.w, c[5].w\n");
            pText += rwsprintf(pText, "dp3 r1.x, r7, r4\n");
            pText += rwsprintf(pText, "dp3 r1.y, r7, r2\n");
            pText += rwsprintf(pText, "dp3 r1.z, r7, %s\n", normalReg);
            pText += rwsprintf(pText, "dp3 r1.w, r1, r1\n");
            pText += rwsprintf(pText, "rsq r1.w, r1.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r1.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r7.w\n");
            pText += rwsprintf(pText, "mul r1.xyz, r1, r9.w\n");

            if (effect != rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP)
            {
                pText += rwsprintf(pText, "mad oT2.xyz, r1, c[5].z, c[5].z\n");
            }
            else if (desc->prelit)
            {
                pText += rwsprintf(pText, "mad oD1.xyz, r1, c[5].z, c[5].z\n");
            }
            else
            {
                pText += rwsprintf(pText, "mad oD0.xyz, r1, c[5].z, c[5].z\n");
            }
        }

        if (effect == rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP)
        {
            offset = dispatch->offsetEffect;

            pText += rwsprintf(pText, "dp3 oT2.x, c[%d], r4\n", offset);
            pText += rwsprintf(pText, "dp3 oT2.y, c[%d], r2\n", offset);
            pText += rwsprintf(pText, "dp3 oT2.z, c[%d], %s\n", offset, normalReg);
            offset++;
            pText += rwsprintf(pText, "dp3 oT3.x, c[%d], r4\n", offset);
            pText += rwsprintf(pText, "dp3 oT3.y, c[%d], r2\n", offset);
            pText += rwsprintf(pText, "dp3 oT3.z, c[%d], %s\n", offset, normalReg);
        }

        pText += rwsprintf(pText, "mov oT0.xy, v%d\n", desc->numTexCoords + 4);
        pText += rwsprintf(pText, "mov oT1.xy, v5\n");
    }

    /* The texture coordinates for the effect */
    if (effect != rwD3D9VERTEXSHADEREFFECT_NONE)
    {
        offset = dispatch->offsetEffect;

        switch (effect)
        {
            case rwD3D9VERTEXSHADEREFFECT_ENVMAP:
                if (desc->numTexCoords > 0)
                {
                    pText += rwsprintf(pText, "mov oT0.xy, v5\n");
                    pText += rwsprintf(pText, "dp4 oT1.x, %s, c[%d]\n", normalReg, offset);
                    pText += rwsprintf(pText, "dp4 oT1.y, %s, c[%d]\n", normalReg, offset + 1);
                }
                else
                {
                    pText += rwsprintf(pText, "dp4 oT0.x, %s, c[%d]\n", normalReg, offset);
                    pText += rwsprintf(pText, "dp4 oT0.y, %s, c[%d]\n", normalReg, offset + 1);
                }
                break;

            case rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP:
                pText += rwsprintf(pText, "dp4 oT2.x, %s, c[%d]\n", normalReg, offset + D3D9VSBUMPMATRIXCONSTANTS);
                pText +=
                    rwsprintf(pText, "dp4 oT2.y, %s, c[%d]\n", normalReg, offset + (D3D9VSBUMPMATRIXCONSTANTS + 1));
                /* and the bump map's */

            case rwD3D9VERTEXSHADEREFFECT_BUMPMAP:
                pText += rwsprintf(pText, "dp3 r9.x, %s, c[%d]\n", normalReg, offset);
                pText += rwsprintf(pText, "dp3 r9.y, %s, c[%d]\n", normalReg, offset + 1);
                pText += rwsprintf(pText, "mov oT0.xy, v5\n");
                pText += rwsprintf(pText, "add oT1.xy, r9.xy, v5.xy\n");
                break;

            case rwD3D9VERTEXSHADEREFFECT_DUAL:
                pText += rwsprintf(pText, "mov oT0.xy, v6\n");
                break;

            case rwD3D9VERTEXSHADEREFFECT_DUALREPLICATE:
                pText += rwsprintf(pText, "mov oT0.xy, v5\n");
                pText += rwsprintf(pText, "mov oT1.xy, v5\n");
                break;

            case rwD3D9VERTEXSHADEREFFECT_UVANIM:
                pText += rwsprintf(pText, "dp4 oT0.x, v5, c[%d]\n", offset);
                pText += rwsprintf(pText, "dp4 oT0.y, v5, c[%d]\n", offset + 1);
                break;

            case rwD3D9VERTEXSHADEREFFECT_DUALUVANIM:
                pText += rwsprintf(pText, "dp4 oT0.x, v6, c[%d]\n", offset);
                pText += rwsprintf(pText, "dp4 oT0.y, v6, c[%d]\n", offset + 1);
                break;

            case rwD3D9VERTEXSHADEREFFECT_NORMALMAP:
            case rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP:
                break;

            case rwD3D9VERTEXSHADEREFFECT_CUBEMAP:
                pText += rwsprintf(pText, "add r7.xyz, c[%d].xyz, -%s.xyz\n", offset, posReg);
                pText += rwsprintf(pText, "dp3 r7.w, r7, r7\n");
                pText += rwsprintf(pText, "rsq r7.w, r7.w\n");
                pText += rwsprintf(pText, "mul r7.xyz, r7, r7.w\n");
                pText += rwsprintf(pText, "dp3 r7.w, r7, %s\n", normalReg);
                pText += rwsprintf(pText, "add r7.w, r7.w, r7.w\n");
                pText += rwsprintf(pText, "mad r7, r7.w, %s, -r7\n", normalReg);

                if (desc->numTexCoords > 0)
                {
                    pText += rwsprintf(pText, "mov oT0.xy, v5\n");
                    pText += rwsprintf(pText, "dp3 oT1.x, r7, c[%d]\n", offset + 1);
                    pText += rwsprintf(pText, "dp3 oT1.y, r7, c[%d]\n", offset + 2);
                    pText += rwsprintf(pText, "dp3 oT1.z, r7, c[%d]\n", offset + 3);
                }
                else
                {
                    pText += rwsprintf(pText, "dp3 oT0.x, r7, c[%d]\n", offset + 1);
                    pText += rwsprintf(pText, "dp3 oT0.y, r7, c[%d]\n", offset + 2);
                    pText += rwsprintf(pText, "dp3 oT0.z, r7, c[%d]\n", offset + 3);
                }
                break;

            case rwD3D9VERTEXSHADEREFFECT_BUMPCUBEMAP:
                pText += rwsprintf(pText, "dp3 r9.x, %s, c[%d]\n", normalReg, offset);
                pText += rwsprintf(pText, "dp3 r9.y, %s, c[%d]\n", normalReg, offset + 1);
                pText += rwsprintf(pText, "mov oT0.xy, v5\n");
                pText += rwsprintf(pText, "add oT1.xy, r9.xy, v5.xy\n");
                pText +=
                    rwsprintf(pText, "add r7.xyz, c[%d].xyz, -%s.xyz\n", offset + D3D9VSBUMPMATRIXCONSTANTS, posReg);
                pText += rwsprintf(pText, "dp3 r7.w, r7, r7\n");
                pText += rwsprintf(pText, "rsq r7.w, r7.w\n");
                pText += rwsprintf(pText, "mul r7.xyz, r7, r7.w\n");
                pText += rwsprintf(pText, "dp3 r7.w, r7, %s\n", normalReg);
                pText += rwsprintf(pText, "add r7.w, r7.w, r7.w\n");
                pText += rwsprintf(pText, "mad r7, r7.w, %s, -r7\n", normalReg);
                pText += rwsprintf(pText, "dp3 oT2.x, r7, c[%d]\n", offset + (D3D9VSBUMPMATRIXCONSTANTS + 1));
                pText += rwsprintf(pText, "dp3 oT2.y, r7, c[%d]\n", offset + (D3D9VSBUMPMATRIXCONSTANTS + 2));
                pText += rwsprintf(pText, "dp3 oT2.z, r7, c[%d]\n", offset + (D3D9VSBUMPMATRIXCONSTANTS + 3));
                break;

            default:
                for (i = 0; i < desc->numTexCoords; i++)
                {
                    pText += rwsprintf(pText, "mov oT%u.xy, v%u\n", i, i + 5);
                }
                break;
        }
    }
    else
    {
        for (i = 0; i < desc->numTexCoords; i++)
        {
            pText += rwsprintf(pText, "mov oT%u.xy, v%u\n", i, i + 5);
        }
    }

    /* Assemble it */
    if (SUCCEEDED(D3DXAssembleShader(TextArray, (UINT)(pText - TextArray), NULL, NULL, D3DXSHADER_SKIPVALIDATION, &code, NULL)))
    {
        /* Accepted as the original's (class O, #3296, maintainer 2026-11-20; was FAKEMATCH #3010). */
        /* A local for the call the object makes ahead of pushing &shader, name invented */
        const RwUInt32 *function = (const RwUInt32 *)code->lpVtbl->GetBufferPointer(code);

        RwD3D9CreateVertexShader(function, &shader);
    }

    if (code != NULL)
    {
        code->lpVtbl->Release(code);
    }

    return shader;
}

/* The version chain only picks D3D9UseVersion, and the constants' limit is set once after it, under a test of the
   version picked: VC6 threads the jumps (the 0 arm straight to the return, the others into the first arm's copy of
   the limit), which gives the original's layout and registers. With the limit written in each arm it's 64 bytes off. */
void
_rpD3D9VertexShaderCacheOpen(void)
{
    RwUInt32 vertexShaderVersion;

    memset(&VertexShaderCache[0], 0xff, sizeof(_rpD3D9VertexShaderCacheEntry));

    NumShadersInCache = 0;
    LastVertexShaderDesc = &VertexShaderCache[0];

    memset(D3D9NumConstantsEffect, 0, sizeof(D3D9NumConstantsEffect));
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_BUMPMAP] = D3D9VSBUMPMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_ENVMAP] = D3D9VSENVMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP] = D3D9VSBUMPMATRIXCONSTANTS + D3D9VSENVMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_UVANIM] = D3D9VSUVANIMMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_DUALUVANIM] = D3D9VSUVANIMMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_NORMALENVMAP] = D3D9VSENVMATRIXCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_CUBEMAP] = D3D9VSCUBEMAPCONSTANTS;
    D3D9NumConstantsEffect[rwD3D9VERTEXSHADEREFFECT_BUMPCUBEMAP] =
        D3D9VSBUMPMATRIXCONSTANTS + D3D9VSCUBEMAPCONSTANTS;

    vertexShaderVersion = _RwD3D9DeviceCaps.VertexShaderVersion & 0xffff;

    /* The version's low word: major in the high byte, minor in the low one (0x300 is 3.0) */
    if (vertexShaderVersion >= 0x300)
    {
        D3D9UseVersion = D3D9VSVERSION_2_X;
    }
    else if (vertexShaderVersion >= 0x200)
    {
        if (_RwD3D9DeviceCaps.VS20Caps.DynamicFlowControlDepth > 0)
        {
            D3D9UseVersion = D3D9VSVERSION_2_X;
        }
        else
        {
            D3D9UseVersion = D3D9VSVERSION_2_0;
        }
    }
    else if (vertexShaderVersion >= 0x100)
    {
        D3D9UseVersion = D3D9VSVERSION_1_1;

        _RwD3D9DeviceCaps.DeclTypes &= ~(D3DDTCAPS_UBYTE4N | D3DDTCAPS_SHORT2N | D3DDTCAPS_SHORT4N |
                                          D3DDTCAPS_USHORT2N | D3DDTCAPS_USHORT4N);
    }
    else
    {
        D3D9UseVersion = 0;
    }

    /* How many constants the vertex shaders can use, at most D3D9VSMAXCONSTANTS */
    if (D3D9UseVersion)
    {
        _rwD3D9VertexShaderMaxConstants = _RwD3D9DeviceCaps.MaxVertexShaderConst;
        if (_rwD3D9VertexShaderMaxConstants >= D3D9VSMAXCONSTANTS)
        {
            _rwD3D9VertexShaderMaxConstants = D3D9VSMAXCONSTANTS;
        }
    }
}

/* Whether a vector's squared length (a float, compared by its bits) is outside [min, max] */
#define D3D9LENGTHSQOUTSIDE(v, minBits, maxBits)                                                                       \
    (*(const RwInt32 *)&(v) > (maxBits) || *(const RwInt32 *)&(v) < (minBits))

void
_rxD3D9VertexShaderDefaultBeginCallBack(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc)
{
    RwUInt32 fogEnabled;

    *(RwUInt32 *)desc = 0;

    if (type == rpATOMIC)
    {
        const RpAtomic *atomic = (const RpAtomic *)object;
        const RpGeometry *geometry = atomic->geometry;
        const RwUInt32 flags = geometry->flags;

        if (geometry->numMorphTargets != 1)
        {
            if (atomic->interpolator.startMorphTarget != atomic->interpolator.endMorphTarget)
            {
                if (atomic->interpolator.recipTime * atomic->interpolator.position != 0.0f)
                {
                    desc->morphing = 1;
                }
            }
        }

        desc->numTexCoords = geometry->numTexCoordSets;

        if (flags & rpGEOMETRYPRELIT)
        {
            desc->prelit = 1;
        }

        if (flags & rpGEOMETRYNORMALS)
        {
            const RwUInt32 usageFlags = RpD3D9GeometryGetUsageFlags(geometry);

            desc->normals = 1;

            if (usageFlags & rpD3D9GEOMETRYUSAGE_DYNAMICMASK)
            {
                desc->normalizeNormals = 1;
            }
            else
            {
                const RwMatrix *ltm = RwFrameGetLTM(RpAtomicGetFrame(atomic));

                if ((rwMatrixGetFlags(ltm) & (rwMATRIXTYPENORMAL | rwMATRIXINTERNALIDENTITY)) == 0)
                {
                    const RwReal max = 1.1f;
                    const RwReal min = 0.9f;
                    RwReal lengthSq;

                    lengthSq = RwV3dDotProduct(&ltm->right, &ltm->right);
                    if (D3D9LENGTHSQOUTSIDE(lengthSq, *(const RwInt32 *)&min, *(const RwInt32 *)&max))
                    {
                        desc->normalizeNormals = 1;
                    }
                    else
                    {
                        lengthSq = RwV3dDotProduct(&ltm->up, &ltm->up);
                        if (D3D9LENGTHSQOUTSIDE(lengthSq, *(const RwInt32 *)&min, *(const RwInt32 *)&max))
                        {
                            desc->normalizeNormals = 1;
                        }
                        else
                        {
                            lengthSq = RwV3dDotProduct(&ltm->at, &ltm->at);
                            if (D3D9LENGTHSQOUTSIDE(lengthSq, *(const RwInt32 *)&min, *(const RwInt32 *)&max))
                            {
                                desc->normalizeNormals = 1;
                            }
                        }
                    }
                }
            }
        }

        if (flags & rpGEOMETRYMODULATEMATERIALCOLOR)
        {
            desc->modulateMaterial = 1;
        }
    }
    else
    {
        const RwUInt32 flags = RpWorldGetFlags((const RpWorld *)RWSRCGLOBAL(curWorld));

        if (flags & rpWORLDTEXTURED2)
        {
            desc->numTexCoords = 2;
        }
        else if (flags & rpWORLDTEXTURED)
        {
            desc->numTexCoords = 1;
        }

        if (flags & rpWORLDPRELIT)
        {
            desc->prelit = 1;
        }

        if (flags & rpWORLDNORMALS)
        {
            desc->normals = 1;
        }

        if (flags & rpWORLDMODULATEMATERIALCOLOR)
        {
            desc->modulateMaterial = 1;
        }
    }

    RwD3D9GetRenderState(D3DRS_FOGENABLE, &fogEnabled);

    if (fogEnabled)
    {
        RwFogType fogType;

        RwRenderStateGet(rwRENDERSTATEFOGTYPE, (void *)&fogType);

        switch (fogType)
        {
        case rwFOGTYPELINEAR:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_LINEAR;
            break;

        case rwFOGTYPEEXPONENTIAL:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_EXP;
            break;

        case rwFOGTYPEEXPONENTIAL2:
            desc->fogMode = rwD3D9VERTEXSHADERFOG_EXP2;
            break;
        }
    }
}

void
_rxD3D9VertexShaderDefaultEndCallBack(void *object, RwUInt32 type, _rpD3D9VertexShaderDescriptor *desc)
{
}

void *
_rxD3D9VertexShaderDefaultGetMaterialShaderCallBack(const RpMaterial *material, _rpD3D9VertexShaderDescriptor *desc,
                                                    _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    return _rpD3D9GetVertexShader(desc, dispatch);
}

void
_rxD3D9VertexShaderDefaultMeshRenderCallBack(RxD3D9ResEntryHeader *resEntryHeader, RxD3D9InstanceData *instancedMesh,
                                             const _rpD3D9VertexShaderDescriptor *desc,
                                             const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    const RpMaterial *material;

    RwD3D9SetPixelShader(NULL);

    material = instancedMesh->material;
    if (material->texture)
    {
        RwD3D9SetTexture(material->texture, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);

        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }
    else
    {
        RwD3D9SetTexture(NULL, 0);

        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);

        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
    }

    RwD3D9SetVertexShader(instancedMesh->vertexShader);

    if (resEntryHeader->indexBuffer)
    {
        RwD3D9DrawIndexedPrimitive(resEntryHeader->primType, instancedMesh->baseIndex, 0, instancedMesh->numVertices,
                                   instancedMesh->startIndex, instancedMesh->numPrimitives);
    }
    else
    {
        RwD3D9DrawPrimitive(resEntryHeader->primType, instancedMesh->baseIndex, instancedMesh->numPrimitives);
    }
}

/* The most lights of each type the shader takes (our name) */
#define D3D9MAXLIGHTS 15

/* The lights of one type found for the shader (our name) */
typedef struct D3D9VSLightList
{
    RwUInt32 numLights;
    const RpLight *lights[D3D9MAXLIGHTS];
} D3D9VSLightList;

/* The lighting constants for the default vertex shader: the ambient, then each directional, point and spot light that
   lights the atomic (or world sector), with the counts in desc. Written from the asm, with nodeD3D9AtomicAllInOne.c's
   _rwD3D9AtomicDefaultLightingCallback for the light walks. rpworld.lib's d3d9vertexshader.obj has this function's
   bytes as the exe has them, so it was matched against that object; there's no SDK text for it. Where the text is
   ours rather than the object's (was FAKEMATCH #2975; the plain parts were accepted as class O on #3296, maintainer
   2026-11-20, and only the brackets round -cosAngle stay tagged):
   - the three light lists are one array, lists[3] (directional, point, spot). As three named structs VC6 makes each
     count a register candidate and the sector arm keeps counts in registers; an array element's count isn't one, as
     in the object, which reloads every count (symptom 2026-11-16-2330);
   - each arm keeps its own flag (lit), copied into lighting at its end (the object's `mov eax, ebx` / `mov eax, edi`);
   - pos and at hold each output call's vector, so RwFrameGetLTM is called before shaderConstantPtr is pushed, and the
     point count's bitfield store gets desc in eax and the count in cl (symptom 2026-11-17-0013);
   - the spot cone's products are written `(-cosAngle) * k` (the brackets stop VC6 folding the sign into 1/0.001f and
     give the fxch/fchs order), with z and w stored in each arm (VC6 then merges the arms' tails as the object has
     them);
   - `distance = light->radius; distance += sphere->radius;` (the object loads light->radius first; `a + b` in either
     order loads the sphere's first). */
RwV4d *
_rxD3D9VertexShaderDefaultLightingCallBack(void *object, RwUInt32 type, RwV4d *shaderConstantPtr,
                                           _rpD3D9VertexShaderDescriptor *desc)
{
    const RpGeometry *geometry;
    RwUInt32 flags;
    RwBool lighting;

    desc->numDirectionalLights = 0;
    desc->numPointLights = 0;
    desc->numSpotLights = 0;

    if (type == rpATOMIC)
    {
        flags = RpGeometryGetFlags(RpAtomicGetGeometry((RpAtomic *)object));
    }
    else
    {
        flags = RpWorldGetFlags((const RpWorld *)RWSRCGLOBAL(curWorld));
    }

    /* The ambient */
    shaderConstantPtr->x = 0.0f;
    shaderConstantPtr->y = 0.0f;
    shaderConstantPtr->z = 0.0f;
    if (flags & rxGEOMETRY_PRELIT)
    {
        shaderConstantPtr->w = 0.0f;
    }
    else
    {
        shaderConstantPtr->w = 1.0f;
    }

    if ((flags & rxGEOMETRY_LIGHT) && (NULL != RWSRCGLOBAL(curWorld)))
    {
        const RpWorld *world = (const RpWorld *)RWSRCGLOBAL(curWorld);
        /* The three lists as one array (class O, #3296) */
        D3D9VSLightList lists[3];
        const RwLLLink *cur, *end;

        lists[0].numLights = 0;
        lists[1].numLights = 0;
        lists[2].numLights = 0;

        if (type == rpATOMIC)
        {
            RpAtomic *atomic = (RpAtomic *)object;
            const RwBool normals = (flags & rxGEOMETRY_NORMALS) != 0;
            /* The arm's own flag, copied into lighting at its end (class O, #3296) */
            RwBool lit = FALSE;

            /* Global lights */
            cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
            end = rwLinkListGetTerminator(&world->directionalLightList);
            while (cur != end)
            {
                const RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

                if (light && (rwObjectTestFlags(light, rpLIGHTLIGHTATOMICS)))
                {
                    switch (RpLightGetType(light))
                    {
                    case rpLIGHTDIRECTIONAL:
                        if (normals && lists[0].numLights < D3D9MAXLIGHTS)
                        {
                            lists[0].lights[lists[0].numLights++] = light;
                            lit = TRUE;
                        }
                        break;

                    case rpLIGHTAMBIENT:
                        shaderConstantPtr->x += light->color.red;
                        shaderConstantPtr->y += light->color.green;
                        shaderConstantPtr->z += light->color.blue;
                        break;
                    }
                }

                cur = rwLLLinkGetNext(cur);
            }

            /* Local lights */
            if (normals)
            {
                const RwLLLink *curSector, *endSector;

                RWSRCGLOBAL(lightFrame)++;

                curSector = rwLinkListGetFirstLLLink(&atomic->llWorldSectorsInAtomic);
                endSector = rwLinkListGetTerminator(&atomic->llWorldSectorsInAtomic);
                while (curSector != endSector)
                {
                    const RpTie *tie = rwLLLinkGetData(curSector, RpTie, lWorldSectorInAtomic);
                    const RwLLLink *curLight, *endLight;

                    curLight = rwLinkListGetFirstLLLink(&tie->worldSector->lightsInWorldSector);
                    endLight = rwLinkListGetTerminator(&tie->worldSector->lightsInWorldSector);
                    while (curLight != endLight)
                    {
                        const RpLightTie *lightTie = rwLLLinkGetData(curLight, RpLightTie, lightInWorldSector);
                        RpLight *light = lightTie->light;

                        if (light && (rwObjectTestFlags(light, rpLIGHTLIGHTATOMICS)) &&
                            light->lightFrame != RWSRCGLOBAL(lightFrame))
                        {
                            const RwV3d *pos;
                            const RwSphere *sphere;
                            RwV3d distanceVector;
                            RwReal distanceSquare;
                            RwReal distance;

                            light->lightFrame = RWSRCGLOBAL(lightFrame);

                            /* Does the light intersect the atomic's bounding sphere */
                            pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(light)));
                            sphere = RpAtomicGetWorldBoundingSphere(atomic);

                            RwV3dSub(&distanceVector, &(sphere->center), pos);

                            distanceSquare = RwV3dDotProduct(&distanceVector, &distanceVector);

                            /* The sum in two statements, light->radius first (class O, #3296) */
                            distance = light->radius;
                            distance += sphere->radius;

                            if (distanceSquare < distance * distance)
                            {
                                switch (RpLightGetType(light))
                                {
                                case rpLIGHTPOINT:
                                    if (lists[1].numLights < D3D9MAXLIGHTS)
                                    {
                                        lists[1].lights[lists[1].numLights++] = light;
                                        lit = TRUE;
                                    }
                                    break;

                                case rpLIGHTSPOT:
                                case rpLIGHTSPOTSOFT:
                                    if (lists[2].numLights < D3D9MAXLIGHTS)
                                    {
                                        lists[2].lights[lists[2].numLights++] = light;
                                        lit = TRUE;
                                    }
                                    break;
                                }
                            }
                        }

                        curLight = rwLLLinkGetNext(curLight);
                    }

                    curSector = rwLLLinkGetNext(curSector);
                }
            }

            lighting = lit;
        }
        else
        {
            const RpWorldSector *sector = (const RpWorldSector *)object;
            /* The arm's own flag, copied into lighting at its end (class O, #3296) */
            RwBool lit = FALSE;

            /* Global lights */
            cur = rwLinkListGetFirstLLLink(&world->directionalLightList);
            end = rwLinkListGetTerminator(&world->directionalLightList);
            while (cur != end)
            {
                const RpLight *light = rwLLLinkGetData(cur, RpLight, inWorld);

                if (light && (rwObjectTestFlags(light, rpLIGHTLIGHTWORLD)))
                {
                    switch (RpLightGetType(light))
                    {
                    case rpLIGHTDIRECTIONAL:
                        if (lists[0].numLights < D3D9MAXLIGHTS)
                        {
                            lists[0].lights[lists[0].numLights++] = light;
                            lit = TRUE;
                        }
                        break;

                    case rpLIGHTAMBIENT:
                        shaderConstantPtr->x += light->color.red;
                        shaderConstantPtr->y += light->color.green;
                        shaderConstantPtr->z += light->color.blue;
                        break;
                    }
                }

                cur = rwLLLinkGetNext(cur);
            }

            /* Local lights */
            RWSRCGLOBAL(lightFrame)++;

            cur = rwLinkListGetFirstLLLink(&sector->lightsInWorldSector);
            end = rwLinkListGetTerminator(&sector->lightsInWorldSector);
            while (cur != end)
            {
                const RpLightTie *lightTie = rwLLLinkGetData(cur, RpLightTie, lightInWorldSector);
                RpLight *light = lightTie->light;

                if (light && (rwObjectTestFlags(light, rpLIGHTLIGHTWORLD)) &&
                    light->lightFrame != RWSRCGLOBAL(lightFrame))
                {
                    light->lightFrame = RWSRCGLOBAL(lightFrame);

                    switch (RpLightGetType(light))
                    {
                    case rpLIGHTPOINT:
                        if (lists[1].numLights < D3D9MAXLIGHTS)
                        {
                            lists[1].lights[lists[1].numLights++] = light;
                            lit = TRUE;
                        }
                        break;

                    case rpLIGHTSPOT:
                    case rpLIGHTSPOTSOFT:
                        if (lists[2].numLights < D3D9MAXLIGHTS)
                        {
                            lists[2].lights[lists[2].numLights++] = light;
                            lit = TRUE;
                        }
                        break;
                    }
                }

                cur = rwLLLinkGetNext(cur);
            }

            lighting = lit;
        }

        shaderConstantPtr++;

        if (lighting)
        {
            RwUInt32 n;
            RwReal *radius;
            /* Locals for the output calls' vectors (class O, #3296) */
            const RwV3d *pos;
            const RwV3d *at;

            /* Directional lights: the direction, then the color */
            if (lists[0].numLights)
            {
                for (n = 0; n < lists[0].numLights; n++)
                {
                    const RpLight *light = lists[0].lights[n];

                    at = RwMatrixGetAt(RwFrameGetLTM(RpLightGetFrame(light)));
                    _rwD3D9VSGetNormalInLocalSpace(at, (RwV3d *)shaderConstantPtr);
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    shaderConstantPtr->x = light->color.red;
                    shaderConstantPtr->y = light->color.green;
                    shaderConstantPtr->z = light->color.blue;
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;
                }

                desc->numDirectionalLights = lists[0].numLights;
            }

            /* Point lights: a vector of four inverse radii for every four lights, then the position and the color */
            if (lists[1].numLights)
            {

                for (n = 0; n < lists[1].numLights; n++)
                {
                    const RpLight *light = lists[1].lights[n];

                    if ((n & (D3D9VSLIGHTSPERGROUP - 1)) == 0)
                    {
                        radius = (RwReal *)shaderConstantPtr;
                        shaderConstantPtr++;
                    }

                    pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(light)));
                    _rwD3D9VSGetPointInLocalSpace(pos, (RwV3d *)shaderConstantPtr);
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    shaderConstantPtr->x = light->color.red;
                    shaderConstantPtr->y = light->color.green;
                    shaderConstantPtr->z = light->color.blue;
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    _rwD3D9VSGetRadiusInLocalSpace(RpLightGetRadius(light), radius);
                    *radius = 1.0f / *radius;
                    radius++;
                }

                desc->numPointLights = lists[1].numLights;
            }

            /* Spot lights: the inverse radii, then the position, the direction, the cone and the color */
            if (lists[2].numLights)
            {
                RwUInt32 numRadius = 0;

                for (n = 0; n < lists[2].numLights; n++)
                {
                    const RpLight *light = lists[2].lights[n];
                    RwReal cosAngle;

                    if ((numRadius & (D3D9VSLIGHTSPERGROUP - 1)) == 0)
                    {
                        radius = (RwReal *)shaderConstantPtr;
                        shaderConstantPtr++;
                    }
                    numRadius++;

                    pos = RwMatrixGetPos(RwFrameGetLTM(RpLightGetFrame(light)));
                    _rwD3D9VSGetPointInLocalSpace(pos, (RwV3d *)shaderConstantPtr);
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    at = RwMatrixGetAt(RwFrameGetLTM(RpLightGetFrame(light)));
                    _rwD3D9VSGetNormalInLocalSpace(at, (RwV3d *)shaderConstantPtr);
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    cosAngle = (RwReal)RwCos(RpLightGetConeAngle(light));

                    /* The brackets round -cosAngle order the loads (was FAKEMATCH #2975, accepted as readable,
                       maintainer 2026-11-24) */
                    if (RpLightGetType(light) == rpLIGHTSPOT || cosAngle >= D3D9VSSPOTCONEMAXCOS)
                    {
                        shaderConstantPtr->x = 1.0f / D3D9VSSPOTCONEMARGIN;
                        shaderConstantPtr->y = (-cosAngle) * (1.0f / D3D9VSSPOTCONEMARGIN);
                        shaderConstantPtr->z = 0.5f;
                        shaderConstantPtr->w = 0.0f;
                    }
                    else
                    {
                        const RwReal invRange = 1.0f / (1.0f - cosAngle);

                        shaderConstantPtr->x = invRange;
                        shaderConstantPtr->y = (-cosAngle) * invRange;
                        shaderConstantPtr->z = 0.5f;
                        shaderConstantPtr->w = 0.0f;
                    }
                    shaderConstantPtr++;

                    shaderConstantPtr->x = light->color.red;
                    shaderConstantPtr->y = light->color.green;
                    shaderConstantPtr->z = light->color.blue;
                    shaderConstantPtr->w = 0.0f;
                    shaderConstantPtr++;

                    _rwD3D9VSGetRadiusInLocalSpace(RpLightGetRadius(light), radius);
                    *radius = 1.0f / *radius;
                    radius++;
                }

                desc->numSpotLights = lists[2].numLights;
            }
        }
    }
    else
    {
        shaderConstantPtr++;
    }

    return shaderConstantPtr;
}

void
_rpD3D9VertexShaderUpdateLightsColors(RwV4d *shaderConstantPtr, const _rpD3D9VertexShaderDescriptor *desc,
                                      RwReal ambientCoef, RwReal diffuseCoef)
{
    RwV4d *const start = shaderConstantPtr;
    RwUInt32 numLights, n;

    /* The ambient */
    shaderConstantPtr->x *= ambientCoef;
    shaderConstantPtr->y *= ambientCoef;
    shaderConstantPtr->z *= ambientCoef;
    shaderConstantPtr++;

    /* The directional lights: a direction and a color each */
    for (n = desc->numDirectionalLights; n > 0; n--)
    {
        shaderConstantPtr++;

        shaderConstantPtr->x *= diffuseCoef;
        shaderConstantPtr->y *= diffuseCoef;
        shaderConstantPtr->z *= diffuseCoef;
        shaderConstantPtr++;
    }

    /* The point lights: a vector of four ranges every four, then a position and a color each */
    numLights = desc->numPointLights;
    for (n = 0; n < numLights; n++)
    {
        if ((n & (D3D9VSLIGHTSPERGROUP - 1)) == 0)
        {
            shaderConstantPtr++;
        }

        shaderConstantPtr++;

        shaderConstantPtr->x *= diffuseCoef;
        shaderConstantPtr->y *= diffuseCoef;
        shaderConstantPtr->z *= diffuseCoef;
        shaderConstantPtr++;
    }

    /* The spot lights: the ranges again, then three vectors and a color each */
    numLights = desc->numSpotLights;
    for (n = 0; n < numLights; n++)
    {
        if ((n & (D3D9VSLIGHTSPERGROUP - 1)) == 0)
        {
            shaderConstantPtr++;
        }

        shaderConstantPtr += D3D9VSSPOTLIGHTCONSTANTS - 1;

        shaderConstantPtr->x *= diffuseCoef;
        shaderConstantPtr->y *= diffuseCoef;
        shaderConstantPtr->z *= diffuseCoef;
        shaderConstantPtr++;
    }

    RwD3D9SetVertexShaderConstant(RWD3D9VSCONST_AMBIENT_OFFSET, start,
                                  (RwUInt32)((RwUInt8 *)shaderConstantPtr - (RwUInt8 *)start) / sizeof(RwV4d));
}

void
_rpD3D9VertexShaderUpdateMaterialColor(const RwRGBA *color, const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwV4d materialColor;

    materialColor.x = color->red * (1.0f / 255.0f);
    materialColor.y = color->green * (1.0f / 255.0f);
    materialColor.z = color->blue * (1.0f / 255.0f);
    materialColor.w = color->alpha * (1.0f / 255.0f);

    RwD3D9SetVertexShaderConstant(dispatch->offsetMaterialColor, &materialColor, 1);
}

/* Rockstar's: the SDK's tests the device's D3DPRASTERCAPS_FOGRANGE first, and works out the linear fog's terms with the
   other signs */
void
_rpD3D9VertexShaderUpdateFogData(const _rpD3D9VertexShaderDescriptor *desc,
                                 const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwV4d fogData;

    switch (desc->fogMode)
    {
    case rwD3D9VERTEXSHADERFOG_LINEAR:
    {
        const RwCamera *camera = (const RwCamera *)RWSRCGLOBAL(curCamera);

        const RwReal fogPlane = camera->fogPlane;

        fogData.x = 1.0f / (camera->farPlane - fogPlane);
        fogData.y = -(fogData.x * fogPlane);
        fogData.z = 0.0f;
        fogData.w = 1.0f;
        break;
    }

    case rwD3D9VERTEXSHADERFOG_EXP:
    case rwD3D9VERTEXSHADERFOG_EXP2:
    {
        RwReal fogDensity;

        RwD3D9GetRenderState(D3DRS_FOGDENSITY, &fogDensity);

        fogData.x = fogDensity * D3D9VSLOG2E;
        fogData.y = 0.0f;
        fogData.z = 0.0f;
        fogData.w = 1.0f;
        break;
    }
    }

    RwD3D9SetVertexShaderConstant(dispatch->offsetFogRange, &fogData, 1);
}

void
_rpD3D9VertexShaderUpdateMorphingCoef(RwReal morphingCoef, const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwV4d morphingCoefs;

    morphingCoefs.x = morphingCoef;
    morphingCoefs.y = 1.0f - morphingCoef;
    morphingCoefs.z = 1.0f;
    morphingCoefs.w = 0.0f;

    RwD3D9SetVertexShaderConstant(dispatch->offsetMorphingCoef, &morphingCoefs, 1);
}

void
_rpD3DVertexShaderSetUVAnimMatrix(RwMatrix *matrix, const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwV4d uvAnimMatrix[D3D9VSUVANIMMATRIXCONSTANTS];

    uvAnimMatrix[0].x = matrix->right.x;
    uvAnimMatrix[0].y = matrix->up.x;
    uvAnimMatrix[0].z = matrix->at.x;
    uvAnimMatrix[0].w = matrix->pos.x;

    uvAnimMatrix[1].x = matrix->right.y;
    uvAnimMatrix[1].y = matrix->up.y;
    uvAnimMatrix[1].z = matrix->at.y;
    uvAnimMatrix[1].w = matrix->pos.y;

    RwD3D9SetVertexShaderConstant(dispatch->offsetEffect, uvAnimMatrix, D3D9VSUVANIMMATRIXCONSTANTS);
}

void
_rpD3D9VertexShaderSetEnvMatrix(RwFrame *frame, const _rpD3D9VertexShaderDescriptor *desc,
                                const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    /* Takes a normal's x and y in camera space from [-1, 1] to texture coordinates */
    static const RwMatrix texMat = {
        {0.5f, 0.0f, 0.0f}, 0,
        {0.0f, -0.5f, 0.0f}, 0,
        {0.0f, 0.0f, 1.0f}, 0,
        {0.0f, 0.0f, 0.0f}, 0};

    const RwUInt32 effect = desc->effect;

    if (effect == rwD3D9VERTEXSHADEREFFECT_ENVMAP || effect == rwD3D9VERTEXSHADEREFFECT_BUMPENVMAP)
    {
        __declspec(align(16)) D3DXMATRIX result;

        if (frame)
        {
            RwMatrix invMtx;
            RwMatrix tmpMtx;

            RwMatrixInvert(&invMtx, RwFrameGetLTM(frame));
            RwMatrixMultiply(&tmpMtx, &invMtx, &texMat);

            _rwD3D9VSGetWorldNormalizedMultiplyTransposeMatrix(&result, &tmpMtx);
        }
        else
        {
            _rwD3D9VSGetWorldNormalizedViewMultiplyTransposeMatrix(&result, &texMat);
        }

        result._14 = 0.5f;
        result._24 = 0.5f;

        if (effect == rwD3D9VERTEXSHADEREFFECT_ENVMAP)
        {
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect, &result, D3D9VSENVMATRIXCONSTANTS);
        }
        else
        {
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect + D3D9VSBUMPMATRIXCONSTANTS, &result,
                                          D3D9VSENVMATRIXCONSTANTS);
        }
    }
    else
    {
        RwFrame *cameraFrame;
        const RwMatrix *cameraLTM;
        RwV3d cameraPosition;
        __declspec(align(16)) D3DXMATRIX result;

        cameraFrame = RwCameraGetFrame((RwCamera *)RWSRCGLOBAL(curCamera));
        cameraLTM = RwFrameGetLTM(cameraFrame);
        _rwD3D9VSGetPointInLocalSpace(RwMatrixGetPos(cameraLTM), &cameraPosition);

        _rwD3D9VSGetWorldNormalizedTransposeMatrix(&result);

        if (effect == rwD3D9VERTEXSHADEREFFECT_CUBEMAP)
        {
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect, &cameraPosition, 1);
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect + 1, &result, D3D9VSCUBEMATRIXCONSTANTS);
        }
        else
        {
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect + D3D9VSBUMPMATRIXCONSTANTS, &cameraPosition, 1);
            RwD3D9SetVertexShaderConstant(dispatch->offsetEffect + (D3D9VSBUMPMATRIXCONSTANTS + 1), &result,
                                          D3D9VSCUBEMATRIXCONSTANTS);
        }
    }
}

void
_rpD3D9VertexShaderSetBumpMatrix(RwFrame *frame, RwReal factor, const _rpD3D9VertexShaderDispatchDescriptor *dispatch)
{
    RwMatrix invMtx;
    __declspec(align(16)) D3DXMATRIX result;

    if (frame == NULL)
    {
        frame = RwCameraGetFrame(RWSRCGLOBAL(curCamera));
    }

    RwMatrixInvert(&invMtx, RwFrameGetLTM(frame));

    _rwD3D9VSGetWorldMultiplyTransposeMatrix(&result, &invMtx);

    result._11 *= factor;
    result._12 *= factor;
    result._13 *= factor;
    result._14 = 0.0f;

    result._21 *= factor;
    result._22 *= factor;
    result._23 *= factor;
    result._24 = 0.0f;

    RwD3D9SetVertexShaderConstant(dispatch->offsetEffect, &result, D3D9VSBUMPMATRIXCONSTANTS);
}
