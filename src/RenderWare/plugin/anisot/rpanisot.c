#include <rwcore.h>
#include <rpcriter.h>
#include <rpanisot.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/anisot/rpanisot.c#1 $";

/* The SDK's plugin/anisot/rpanisot.c (rpanisot.lib's rpanisot.obj has the game's bytes for all of it). Android has no
   anisotropy plugin, so the bodies come from the asm and the static names from the SDK object's symbols. */

/* Direct3D 9's caps (the Windows SDK's) */
#include <d3d9.h>

/* The D3D9 driver's render state cache, for _rwD3D9SetTextureAnisotropyOffset (not in the SDK's headers) */
#include "../../driver/d3d9/d3d9rendst.h"

/* the texture's maximum anisotropy, at the offset the plugin was registered with */
#define ANISOTEXTFROMTEXTURE(texture) (*RWPLUGINOFFSET(RwUInt8, texture, anisotTextureOffset))
#define ANISOTEXTFROMCONSTTEXTURE(texture) (*RWPLUGINOFFSETCONST(RwUInt8, texture, anisotTextureOffset))

static const RwInt8 anisotDefault = 1;

static RwModuleInfo anisotModule;
/* Set to 0: the original's .bss has the two after anisotModule, in this order (c92478, c9247c), which VC6 gives only
   to statics with an initialiser (symptom 2026-11-19-2241) */
static RwInt32 anisotTextureOffset = 0;
static RwInt32 anisotTextureStreamOffset = 0;

RwInt8 RpAnisotGetMaxSupportedMaxAnisotropy(void)
{
    return (RwInt8)((const D3DCAPS9 *)RwD3D9GetCaps())->MaxAnisotropy;
}

RwTexture *RpAnisotTextureSetMaxAnisotropy(RwTexture *tex, RwInt8 val)
{
    if (tex)
    {
        ANISOTEXTFROMTEXTURE(tex) = val;
        return tex;
    }

    return NULL;
}

RwInt8 RpAnisotTextureGetMaxAnisotropy(RwTexture *tex)
{
    if (tex)
    {
        return ANISOTEXTFROMTEXTURE(tex);
    }

    return 0;
}

static void *anisotOpen(void *instance, RwInt32 offset, RwInt32 size);
static void *anisotClose(void *instance, RwInt32 offset, RwInt32 size);
static void *anisotConstruct(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *anisotDestruct(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);
static void *anisotCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject);
static RwStream *anisotRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject);
static RwStream *anisotWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject);
static RwInt32 anisotGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject);

RwBool RpAnisotPluginAttach(void)
{
    if (RwEngineRegisterPlugin(0, rwID_ANISOTPLUGIN, anisotOpen, anisotClose) < 0)
    {
        return FALSE;
    }

    anisotTextureOffset = RwTextureRegisterPlugin(sizeof(RwInt8), rwID_ANISOTPLUGIN, anisotConstruct, anisotDestruct,
                                                  anisotCopy);
    if (anisotTextureOffset < 0)
    {
        return FALSE;
    }

    anisotTextureStreamOffset = RwTextureRegisterPluginStream(rwID_ANISOTPLUGIN, anisotRead, anisotWrite, anisotGetSize);
    if (anisotTextureStreamOffset < 0)
    {
        return FALSE;
    }

    _rwD3D9SetTextureAnisotropyOffset(anisotTextureOffset);

    return TRUE;
}

static void *anisotOpen(void *instance, RwInt32 offset, RwInt32 size)
{
    anisotModule.numInstances++;
    return instance;
}

static void *anisotClose(void *instance, RwInt32 offset, RwInt32 size)
{
    anisotModule.numInstances--;
    return instance;
}

static void *anisotConstruct(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    ANISOTEXTFROMTEXTURE(object) = anisotDefault;
    return object;
}

static void *anisotDestruct(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    return object;
}

static void *anisotCopy(void *dstObject, const void *srcObject, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    ANISOTEXTFROMTEXTURE(dstObject) = ANISOTEXTFROMCONSTTEXTURE(srcObject);
    return dstObject;
}

static RwStream *anisotRead(RwStream *stream, RwInt32 binaryLength, void *object, RwInt32 offsetInObject,
                            RwInt32 sizeInObject)
{
    RwInt32 val;

    if (binaryLength == sizeof(RwInt32) && object)
    {
        if (RwStreamReadInt32(stream, &val, sizeof(RwInt32)))
        {
            ANISOTEXTFROMTEXTURE(object) = (RwUInt8)val;
            return stream;
        }
    }

    return NULL;
}

static RwStream *anisotWrite(RwStream *stream, RwInt32 binaryLength, const void *object, RwInt32 offsetInObject,
                             RwInt32 sizeInObject)
{
    const RwTexture *tex = (const RwTexture *)object;
    RwInt32 val;

    if (tex && tex->raster)
    {
        val = ANISOTEXTFROMCONSTTEXTURE(tex);
        return RwStreamWriteInt32(stream, &val, sizeof(RwInt32)) ? stream : NULL;
    }

    return NULL;
}

static RwInt32 anisotGetSize(const void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    const RwTexture *tex = (const RwTexture *)object;

    /* only a texture with a raster and a value other than the default is written */
    if (tex && tex->raster && ANISOTEXTFROMCONSTTEXTURE(tex) != anisotDefault)
    {
        return sizeof(RwInt32);
    }

    return 0;
}
