// FAKEMATCH (#4979): PedIntelligence.h is read here only for its IL: with Timer.h after tag.h in the one
// precompiled header (#4885) this unit's callers of CTimer's inlines would otherwise wait on them to the end of the unit
#include "../Peds/PedIntelligence.h"
#include "mblur.h"

// the original's file works out Camera.h's MIN_HORIZONTAL_ACCEL at startup (854ff0, #383)
#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

// .data 8d5d5c-8d5d63 in definition order (libGTASA's DIEs put BlurOn's definition ahead of drunkColor's). drunkColor
// is Android's `static CRGBA drunkColor(128, 128, 128, 255)` (libGTASA, mblur.cpp:83); PC has it as constant .data with
// no initialiser or atexit stub, which only a destructor-less aggregate gives under cl, so it's an RwRGBA here (RV:
// libGTASA's CRGBA is mobile's form; #3689). Nothing in this build reads either. The 0, 1, 2, 0, 2, 3 ahead of them
// (8d5d50) and the 1 after them (8d5d64) are the file's too: the same section, in definition order, with nothing
// between glass.cpp's .data and occlusion.cpp's. Nothing reads them, and libGTASA and Android have no name for them
// real name unknown: nothing reads it; a quad's two triangles, as specialfx.cpp's MirrorIndex, so named from its
// values and the file's compiled-out blur, which drew quads (was 8d5d50)
static RwImVertexIndex BlurIndices[6] = {0, 1, 2, 0, 2, 3};
bool CMBlur::BlurOn = true;
// Android's mblur.cpp:6-9, defined in the order the precompiled header lays out last first: the original's .bss has
// ms_bJustInitialised at c73c50, pFrontBuffer, Drunkness, then pBufVertCount at c73c5c (was unk_c73c5c) ahead of the
// header constants. Nothing on PC reads ms_bJustInitialised or pBufVertCount; their slots are where LINK 7.0 needs
// them (#3736)
int32 CMBlur::pBufVertCount;
float CMBlur::Drunkness;
RwRaster *CMBlur::pFrontBuffer;
bool CMBlur::ms_bJustInitialised;

static RwRGBA drunkColor = {128, 128, 128, 255};
// real name unknown: nothing reads it, and its type is only its size; named from its place after drunkColor (was
// 8d5d64)
static int32 mblurUnreadData = 1;

CMBlur::CMBlur()
{
    pFrontBuffer = NULL;
}

// it inlines MotionBlurClose, defined below, so cl puts it after the file's last function (71d7a0, a bare ret)
CMBlur::~CMBlur()
{
    MotionBlurClose();
}

// Motion blur is compiled out of this build too: these keep their signatures and do nothing
void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect)
{
}

void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect, RwIm2DVertex *vertex, RwRGBA col, float du,
                                     float dv, float dU, float dV, float ZValue, RwBool Mask)
{
}

void CMBlur::OverlayRender(RwCamera *camera, RwRaster *ras, RwRGBA col, int Type, int ExtraAlpha)
{
}

void CMBlur::OverlayRenderFx(RwCamera *camera, RwRaster *ras)
{
}

void CMBlur::MotionBlurRender(RwCamera *camera, RwUInt32 m_BlurRed, RwUInt32 m_BlurGreen, RwUInt32 m_BlurBlue,
                              RwUInt32 alpha, int BlurType, RwUInt32 AddAlpha)
{
}

RwBool CMBlur::MotionBlurOpen(RwCamera *camera)
{
    RwRect rect;

    return TRUE;
}

RwBool CMBlur::MotionBlurClose()
{
    return TRUE;
}

// value is clamped to [0, 1]: Android tests it with two ifs, and only MIN then MAX give this build's order of the tests
void CMBlur::SetDrunkBlur(float value)
{
    value = MIN(value, 1.0f);
    value = MAX(value, 0.0f);

    Drunkness = value;
}

void CMBlur::ClearDrunkBlur()
{
    CTimer::SetTimeScale(1.0f);
    Drunkness = 0.0f;
}
