#include <ctype.h>
#include <math.h>
#include <string.h>
#include "../RwStuff/setup.h"
#include "skeleton.h"
#include "platform.h"
#include "../RwStuff/MemoryMgr.h"

// The numbers left bare in this file (#4452) are Android's literals too: the path and name buffers (1024, 16, 64) and
// the camera angles' radians to degrees (180.0f / rwPI) and elevation from the vertical (90.0f)

// PC's tables are bytes (the code indexes them a byte at a time), each key code cut to its low byte
static RwUInt8 KeysNormal[256] = {
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, 13,     rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    ' ',    '!',     '"',    '#',    '$',    '%',    '&',
    '\'',   '(',      ')',    '*',    '+',     ',',       '-',    '.',     '/',    '0',    '1',    '2',    '3',
    '4',    '5',      '6',    '7',    '8',     '9',       ':',    ';',     '<',    '=',    '>',    '?',    '@',
    'A',    'B',      'C',    'D',    'E',     'F',       'G',    'H',     'I',    'J',    'K',    'L',    'M',
    'N',    'O',      'P',    'Q',    'R',     'S',       'T',    'U',     'V',    'W',    'X',    'Y',    'Z',
    '[',    '\\',     ']',    '^',    '_',     '`',       'a',    'b',     'c',    'd',    'e',    'f',    'g',
    'h',    'i',      'j',    'k',    'l',     'm',       'n',    'o',     'p',    'q',    'r',    's',    't',
    'u',    'v',      'w',    'x',    'y',     'z',       '{',    '|',     '}',    '~',    127,    27,     rsF1,
    rsF2,   rsF3,     rsF4,   rsF5,   rsF6,    rsF7,      rsF8,   rsF9,    rsF10,  rsF11,  rsF12,  rsINS,  127,
    rsHOME, rsEND,    rsPGUP, rsPGDN, rsUP,    rsDOWN,    rsLEFT, rsRIGHT, rsINS,  127,    rsHOME, rsEND,  rsPGUP,
    rsPGDN, rsUP,     rsDOWN, rsLEFT, rsRIGHT, rsNUMLOCK, '/',    '*',     '-',    '+',    13,     ' ',    8,
    9,      rsCAPSLK, 13,     rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL,
};

static RwUInt8 KeysShifted[256] = {
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, 13,     rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    ' ',    '!',     '"',    '#',    '$',    '%',    '&',
    '"',    '(',      ')',    '*',    '+',     '<',       '_',    '>',     '?',    ')',    '!',    '@',    '#',
    '$',    '%',      '^',    '&',    '*',     '(',       ':',    ':',     '<',    '+',    '>',    '?',    '@',
    'A',    'B',      'C',    'D',    'E',     'F',       'G',    'H',     'I',    'J',    'K',    'L',    'M',
    'N',    'O',      'P',    'Q',    'R',     'S',       'T',    'U',     'V',    'W',    'X',    'Y',    'Z',
    '{',    '|',      '}',    '^',    '_',     '~',       'A',    'B',     'C',    'D',    'E',    'F',    'G',
    'H',    'I',      'J',    'K',    'L',     'M',       'N',    'O',     'P',    'Q',    'R',    'S',    'T',
    'U',    'V',      'W',    'X',    'Y',     'Z',       '{',    '|',     '}',    '~',    127,    27,     rsF1,
    rsF2,   rsF3,     rsF4,   rsF5,   rsF6,    rsF7,      rsF8,   rsF9,    rsF10,  rsF11,  rsF12,  rsINS,  127,
    rsHOME, rsEND,    rsPGUP, rsPGDN, rsUP,    rsDOWN,    rsLEFT, rsRIGHT, rsINS,  127,    rsHOME, rsEND,  rsPGUP,
    rsPGDN, rsUP,     rsDOWN, rsLEFT, rsRIGHT, rsNUMLOCK, '/',    '*',     '-',    '+',    13,     ' ',    8,
    9,      rsCAPSLK, 13,     rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL, rsNULL, rsNULL, rsNULL, rsNULL,
    rsNULL, rsNULL,   rsNULL, rsNULL, rsNULL,  rsNULL,    rsNULL, rsNULL,  rsNULL,
};

// RsInitialize's window size and frame limit, before psInitialize and the video mode change them
#define RS_DEFAULT_MAX_FPS 30  // real name unknown

// the resource arena RsRwInitialize asks RwEngineInit for: 4 MB
#define RS_RESOURCE_ARENA_SIZE 0x400000  // real name unknown

// a line of the preset views file, and the numbers a view's line starts with (position, elevation, azimuth and the
// near and far clip planes; a description may follow)
#define PRESET_VIEW_LINE_LENGTH 1024  // real name unknown
#define PRESET_VIEW_NUM_VALUES 7  // real name unknown

typedef struct PresetView PresetView;

struct PresetView
{
    RwV3d pos;  // 0x0
    RwReal el;  // 0xc
    RwReal az;  // 0x10
    RwReal nearClip;  // 0x14
    RwReal farClip;  // 0x18
    RwChar *description;  // 0x1c
    PresetView *next;  // 0x20
};

static RwV3d Xaxis = {1.0f, 0.0f, 0.0f};
static RwV3d Yaxis = {0.0f, 1.0f, 0.0f};
static RwV3d Zaxis = {0.0f, 0.0f, 1.0f};

static RwChar ViewsFileName[] = "./views.txt";

static PresetView *PresetViews = NULL;
static RwInt32 NumPresetViews = 0;
static RwInt32 CurrentPresetView = -1;

// PC only: the name is the asm's label. "-vms" on the command line clears it
RwBool DefaultVideoMode = TRUE;

RsGlobalType RsGlobal;
// Android's (its skeleton.cpp:92): under the precompiled header the plain globals come out last defined first, so
// Scene (c17038) is ahead of RsGlobal (c17040) in the file's .bss, as the original has it
GlobalScene Scene;

// PC-only stub with no name or use in any source (was FAKEMATCH #2923; closed as unimprovable, maintainer 2026-11-19)
// nullsub_415 is written as a free function with its placeholder name: nothing in
// the exe refers to it, so its class, name and parameters are unknown, and only its address puts it here.
void nullsub_415()
{
}

RwUInt8 RsKeyFromScanCode(RwUInt8 scan, RwBool shiftKeyDown)
{
    return shiftKeyDown ? KeysShifted[scan] : KeysNormal[scan];
}

RwUInt32 RsTimer()
{
    return psTimer();
}

void RsWindowSetText(const RwChar *text)
{
    psWindowSetText(text);
}

RwChar RsPathGetSeparator()
{
    return psPathGetSeparator();
}

void RsCameraShowRaster(RwCamera *camera)
{
    psCameraShowRaster(camera);
}

RwBool RsCameraBeginUpdate(RwCamera *camera)
{
    return psCameraBeginUpdate(camera);
}

RwBool RsAlwaysOnTop(RwBool alwaysOnTop)
{
    return psAlwaysOnTop(alwaysOnTop);
}

RwBool RsRegisterImageLoader()
{
    return TRUE;
}

static RwBool RsSetDebug()
{
    return TRUE;
}

void RsMouseSetVisibility(RwBool visible)
{
    psMouseSetVisibility(visible);
}

void RsMouseSetPos(RwV2d *pos)
{
    psMouseSetPos(pos);
}

RwBool RsSelectDevice()
{
    return psSelectDevice();
}

RwBool RsInputDeviceAttach(RsInputDeviceType inputDevice, RsInputEventHandler inputEventHandler)
{
    switch (inputDevice)
    {
    case rsKEYBOARD:
        RsGlobal.keyboard.inputEventHandler = inputEventHandler;
        RsGlobal.keyboard.used = TRUE;
        break;
    case rsMOUSE:
        RsGlobal.mouse.inputEventHandler = inputEventHandler;
        RsGlobal.mouse.used = TRUE;
        break;
    case rsPAD:
        RsGlobal.pad.inputEventHandler = inputEventHandler;
        RsGlobal.pad.used = TRUE;
        break;
    default:
        return FALSE;
    }

    return TRUE;
}

static RwBool rsCommandLine(RwChar *arg)
{
    RsEventHandler(rsFILELOAD, arg);

    return TRUE;
}

static RwBool rsPreInitCommandLine(RwChar *arg)
{
    if (!strcmp(arg, "-vms"))
    {
        DefaultVideoMode = FALSE;
        return TRUE;
    }

    return FALSE;
}

RsEventStatus RsKeyboardEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.keyboard.used)
        return RsGlobal.keyboard.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsMouseEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.mouse.used)
        return RsGlobal.mouse.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

RsEventStatus RsPadEventHandler(RsEvent event, void *param)
{
    if (RsGlobal.pad.used)
        return RsGlobal.pad.inputEventHandler(event, param);

    return rsEVENTNOTPROCESSED;
}

void RsPathnameDestroy(RwChar *buffer)
{
    psPathnameDestroy(buffer);
}

RwChar *RsPathnameCreate(const RwChar *srcBuffer)
{
    return psPathnameCreate(srcBuffer);
}

void RsRwTerminate()
{
    RwEngineStop();
    RwEngineClose();
    RwEngineTerm();
}

void RsTerminate()
{
    psTerminate();
}

RwBool RsInitialize()
{
    RwBool result;

    RsGlobal.appName = "GTA: San Andreas";
    RsGlobal.screenWidth = DEFAULT_SCREEN_WIDTH;
    RsGlobal.screenHeight = DEFAULT_SCREEN_HEIGHT;
    RsGlobal.maxFPS = RS_DEFAULT_MAX_FPS;

    RsGlobal.quit = FALSE;

    RsGlobal.keyboard.inputDeviceType = rsKEYBOARD;
    RsGlobal.keyboard.inputEventHandler = NULL;
    RsGlobal.keyboard.used = FALSE;

    RsGlobal.mouse.inputDeviceType = rsMOUSE;
    RsGlobal.mouse.inputEventHandler = NULL;
    RsGlobal.mouse.used = FALSE;

    RsGlobal.pad.inputDeviceType = rsPAD;
    RsGlobal.pad.inputEventHandler = NULL;
    RsGlobal.pad.used = FALSE;

    result = psInitialize();

    return result;
}

RwBool RsSetModelTexturePath(const RwChar *objectPathName)
{
    RwChar separator;
    RwChar imagePath[1024];
    RwChar texturesPath[1024];
    RwChar temp[16];
    RwInt32 i;

    separator = RsPathGetSeparator();
    rwstrcpy(imagePath, objectPathName);

    i = (Int32)rwstrlen(imagePath) - 1;

    for (; i >= 0; i--)
    {
        if (imagePath[i] == '.')
        {
            imagePath[i] = separator;
            imagePath[i + 1] = ';';
            imagePath[i + 2] = '\0';
            break;
        }
    }

    rwstrcpy(texturesPath, objectPathName);

    i = (Int32)rwstrlen(texturesPath) - 1;

    for (; i >= 0; i--)
    {
        if (texturesPath[i] == separator)
        {
            texturesPath[i + 1] = '\0';
            break;
        }
    }

    rwsprintf(temp, "textures%c", separator);

    rwstrcat(imagePath, texturesPath);
    rwstrcat(imagePath, temp);

    RwImageSetPath(imagePath);

    return TRUE;
}

RwBool RsSetPresetView(RwCamera *camera, RwInt32 viewNum)
{
    RwFrame *frame;
    RwMatrix *matrix;
    RwV3d *pos;
    PresetView *view;
    RwInt32 count;

    if (!camera || !NumPresetViews || viewNum >= NumPresetViews
        || viewNum < 0)
    {
        return FALSE;
    }

    CurrentPresetView = viewNum;

    frame = RwCameraGetFrame(camera);

    view = PresetViews;
    count = NumPresetViews - viewNum;
    while (--count > 0 && view)
        view = view->next;

    RwFrameSetIdentity(frame);
    RwFrameRotate(frame, &Xaxis, -view->el, rwCOMBINEREPLACE);
    RwFrameRotate(frame, &Yaxis, view->az, rwCOMBINEPOSTCONCAT);
    RwFrameTranslate(frame, &view->pos, rwCOMBINEPOSTCONCAT);
    RwFrameUpdateObjects(frame);

    RwCameraSetNearClipPlane(camera, view->nearClip);
    RwCameraSetFarClipPlane(camera, view->farClip);

    return TRUE;
}

RwBool RsSetNextPresetView(RwCamera *camera)
{
    if (!camera || !NumPresetViews)
    {
        return FALSE;
    }

    if (++CurrentPresetView >= NumPresetViews)
    {
        CurrentPresetView = 0;
    }

    if (!RsSetPresetView(camera, CurrentPresetView))
    {
        return FALSE;
    }

    return TRUE;
}

RwBool RsSetPreviousPresetView(RwCamera *camera)
{
    if (!camera || !NumPresetViews)
    {
        return FALSE;
    }

    if (--CurrentPresetView < 0)
    {
        CurrentPresetView = NumPresetViews - 1;
    }

    if (!RsSetPresetView(camera, CurrentPresetView))
    {
        return FALSE;
    }

    return TRUE;
}

RwBool RsDestroyPresetViews()
{
    PresetView *view, *ptr;

    // libGTASA loads PresetViews and tests it at 1046:9 (an if at depth 1), the loop's latch is at 1049:9 (depth 2) and
    // its body at depth 3, with the description's Free at depth 4 (1054:17)
    if (PresetViews)
    {
        view = PresetViews;
        while (view)
        {
            ptr = view->next;
            if (view->description)
            {
                CMemoryMgr::Free(view->description);
            }
            CMemoryMgr::Free(view);
            view = ptr;
        }
    }

    PresetViews = NULL;
    NumPresetViews = 0;

    return TRUE;
}

static void CameraElAzPosFromLTM(RwCamera *camera, RwReal *elevation, RwReal *azimuth, RwV3d *pos)
{
    RwMatrix *matrix;
    RwV3d *at, projAt;
    RwReal dot;
    RwFrame *frame;

    frame = RwCameraGetFrame(camera);
    matrix = RwFrameGetLTM(frame);
    at = RwMatrixGetAt(matrix);

    *pos = *RwMatrixGetPos(matrix);

    dot = RwV3dDotProduct(at, &Yaxis);
    if (dot > 1.0f)
        dot = 1.0f;
    else if (dot < -1.0f)
        dot = -1.0f;

    // the product is a float one (fmul dword by 180 / pi), so acos's result is a float here
    *elevation = -(RwReal)acos(dot) * 180.0f / rwPI + 90.0f;

    RwV3dScale(&projAt, &Yaxis, dot);
    RwV3dSub(&projAt, at, &projAt);

    RwV3dNormalize(&projAt, &projAt);

    dot = RwV3dDotProduct(&projAt, &Zaxis);
    if (dot > 1.0f)
        dot = 1.0f;
    else if (dot < -1.0f)
        dot = -1.0f;

    *azimuth = (RwReal)acos(dot) * 180.0f / rwPI;
    if (RwV3dDotProduct(&projAt, &Xaxis) < 0.0f)
        *azimuth = -*azimuth;
}

RwChar *RsGetPresetViewDescription()
{
    PresetView *view;
    RwInt32 count;

    if (!NumPresetViews || CurrentPresetView == -1)
    {
        return NULL;
    }

    view = PresetViews;
    count = NumPresetViews - CurrentPresetView;

    while (--count > 0 && view)
    {
        view = view->next;
    }

    return view->description;
}

RwImage *RsGrabScreen(RwCamera *camera)
{
    return psGrabScreen(camera);
}

void RsErrorMessage(const RwChar *text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psErrorMessage(text);
}

void RsWarningMessage(const RwChar *text)
{
    RsKeyStatus ks;

    ks.keyCharCode = rsNULL;
    RsKeyboardEventHandler(rsKEYUP, &ks);

    psWarningMessage(text);
}

RsEventStatus RsEventHandler(RsEvent event, void *param)
{
    RsEventStatus result;
    RsEventStatus es;

    es = AppEventHandler(event, param);

    if (event == rsQUITAPP)
        RsGlobal.quit = TRUE;

    if (es == rsEVENTNOTPROCESSED)
    {
        switch (event)
        {
        case rsSELECTDEVICE:
            result = (RsSelectDevice() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsCOMMANDLINE:
            result = (rsCommandLine((RwChar *)param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsPREINITCOMMANDLINE:
            result = (rsPreInitCommandLine((RwChar *)param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsINITDEBUG:
            result = (RsSetDebug() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsREGISTERIMAGELOADER:
            result = (RsRegisterImageLoader() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsRWTERMINATE:
            RsRwTerminate();
            result = rsEVENTPROCESSED;
            break;
        case rsRWINITIALIZE:
            result = (RsRwInitialize(param) ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        case rsTERMINATE:
            RsTerminate();
            result = rsEVENTPROCESSED;
            break;
        case rsINITIALIZE:
            result = (RsInitialize() ? rsEVENTPROCESSED : rsEVENTERROR);
            break;
        default:
            result = es;
            break;
        }
    }
    else
        result = es;

    return result;
}

RwBool RsRwInitialize(void *displayID)
{
    RwEngineOpenParams openParams;

#ifdef PLATFORM_PSP
    // the PSP's renderer keeps only its instances' headers in the arena (their vertices are in the heap): a fraction
    // of PC's 4 MB, the size rw_arena_kb in psp_settings.txt (the log's "RenderWare arena" lines give its use)
    extern unsigned int pspRwArenaBytes(void);
    if (!RwEngineInit(psGetMemoryFunctions(), 0, pspRwArenaBytes()))
        return FALSE;
#else
    if (!RwEngineInit(psGetMemoryFunctions(), 0, RS_RESOURCE_ARENA_SIZE))
        return FALSE;
#endif

    RsEventHandler(rsINITDEBUG, NULL);

    psInstallFileSystem();

    if (RsEventHandler(rsPLUGINATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    if (RsEventHandler(rsINPUTDEVICEATTACH, NULL) == rsEVENTERROR)
        return FALSE;

    openParams.displayID = displayID;

    if (!RwEngineOpen(&openParams))
    {
        RwEngineTerm();
        return FALSE;
    }

    if (RsEventHandler(rsSELECTDEVICE, displayID) == rsEVENTERROR)
    {
        RwEngineClose();
        RwEngineTerm();
        return FALSE;
    }

    if (!RwEngineStart())
    {
        RwEngineClose();
        RwEngineTerm();
        return FALSE;
    }

    RsEventHandler(rsREGISTERIMAGELOADER, NULL);

    psNativeTextureSupport();

    RwTextureSetMipmapping(TRUE);
    RwTextureSetAutoMipmapping(FALSE);

    return TRUE;
}

RwBool RsLoadPresetViews()
{
    RwChar *path;
    RwFileFunctions *fileFuncs;
    RwChar line[PRESET_VIEW_LINE_LENGTH];
    void *fp;
    RwReal el, az;
    RwV3d pos;
    RwReal farClip;
    RwReal nearClip;
    PresetView *view;
    RwChar description[64];
    RwInt32 result;
    RwInt32 length;

    RsDestroyPresetViews();

    CurrentPresetView = -1;

    fileFuncs = RwOsGetFileInterface();
    if (fileFuncs)
    {
        path = RsPathnameCreate(ViewsFileName);
        fp = fileFuncs->rwfopen(path, "r");
        RsPathnameDestroy(path);

        if (fp)
        {
            while (fileFuncs->rwfgets(line, PRESET_VIEW_LINE_LENGTH - 1, fp))
            {
                RwChar *dst, *src;

                length = (RwInt32)rwstrlen(line);

                src = dst = line;
                while (*src)
                {
                    if (isprint(*src))
                        *dst++ = *src;
                    src++;
                }
                *dst = '\0';

                result = rwsscanf(line, "%f%f%f%f%f%f%f %[^\0]", &pos.x, &pos.y, &pos.z, &el, &az, &nearClip, &farClip,
                                  description);
                if (result >= PRESET_VIEW_NUM_VALUES)
                {
                    if (result == PRESET_VIEW_NUM_VALUES)
                        rwsprintf(description, "%s%d", "View", NumPresetViews);

                    view = (PresetView *)CMemoryMgr::Malloc(sizeof(PresetView), 0);
                    if (!view)
                    {
                        RsErrorMessage("Out of memory - not all preset views loaded");
                        return FALSE;
                    }

                    view->pos = pos;
                    view->el = el;
                    view->az = az;
                    view->nearClip = nearClip;
                    view->farClip = farClip;

                    view->description = (RwChar *)CMemoryMgr::Malloc(rwstrlen(description) + 1, 0);
                    if (!view->description)
                    {
                        RsErrorMessage("Out of memory - not all preset views loaded");
                        CMemoryMgr::Free(view);
                        return FALSE;
                    }

                    rwstrcpy(view->description, description);

                    view->next = PresetViews;
                    PresetViews = view;
                    NumPresetViews++;
                }
            }

            fileFuncs->rwfclose(fp);
        }
    }

    return NumPresetViews != 0 ? TRUE : FALSE;
}

RwBool RsSavePresetView(RwCamera *camera)
{
    RwChar *path;
    RwFileFunctions *fileFuncs;
    RwChar line[PRESET_VIEW_LINE_LENGTH];
    void *fp;
    RwReal el, az;
    RwV3d pos;
    RwUInt32 length;
    RwBool result = FALSE;

    fileFuncs = RwOsGetFileInterface();
    if (fileFuncs)
    {
        path = RsPathnameCreate(ViewsFileName);
        fp = fileFuncs->rwfopen(path, "a");
        RsPathnameDestroy(path);

        if (fp)
        {
            CameraElAzPosFromLTM(camera, &el, &az, &pos);

            rwsprintf(line, "%0.6f %0.6f %0.6f  %0.6f %0.6f  %0.6f %0.6f %s%d\n", pos.x, pos.y, pos.z, el, az,
                      RwCameraGetNearClipPlane(camera), RwCameraGetFarClipPlane(camera), "View", NumPresetViews);

            length = (RwUInt32)rwstrlen(line);

            if (fileFuncs->rwfputs(line, fp) > 0)
            {
                result = RsLoadPresetViews();
                if (result)
                    RsSetPresetView(camera, NumPresetViews - 1);
            }
            else
            {
                // PC doesn't set result to FALSE again here, as Android does: the original reads it back from the stack
                RsErrorMessage("Cannot write to preset view file");
            }

            fileFuncs->rwfclose(fp);
        }
        else
            RsErrorMessage("Cannot open preset view file");
    }

    return result;
}
