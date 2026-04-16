#include "uniremotelite_mirror.h"

#include <string.h>

/*
 * Evidence:
 * - DriverEntry:     0x14710
 * - DispDebugPrint:  0x11010
 * - DrvEnableDriver: 0x11050
 * - DrvNotify:       0x11A80
 * - DrvDeleteDeviceBitmap: 0x12700
 * - DrvAssertMode:   0x12720
 * - GsFailureBugCheck: 0x14790
 * - g_DrvFnTable:    0x18100
 * - g_DefaultDevInfoTemplate: 0x17130
 * - g_DebugPrintLevelThreshold: 0x182A0
 */

CHAR g_EngDebugPrefix[] = "";
ULONG g_DebugPrintLevelThreshold = 0;
extern ULONG_PTR __security_cookie;
extern ULONG_PTR __security_cookie_complement;

#define SYSTM_LOGFONT {16,7,0,0,700,0,0,0,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,VARIABLE_PITCH | FF_DONTCARE, L"System"}
#define HELVE_LOGFONT {12,9,0,0,400,0,0,0,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_STROKE_PRECIS,PROOF_QUALITY,VARIABLE_PITCH | FF_DONTCARE, L"MS Sans Serif"}
#define COURI_LOGFONT {12,9,0,0,400,0,0,0,ANSI_CHARSET,OUT_DEFAULT_PRECIS,CLIP_STROKE_PRECIS,PROOF_QUALITY,FIXED_PITCH | FF_DONTCARE, L"Courier"}

const DEVINFO g_DefaultDevInfoTemplate = {
    GCAPS_OPAQUERECT,
    SYSTM_LOGFONT,
    HELVE_LOGFONT,
    COURI_LOGFONT,
    0,
    0,
    8,
    8,
    0,
    0,
};

DRVFN g_DrvFnTable[25] = {
    { INDEX_DrvEnablePDEV,         (PFN)DrvEnablePDEV },
    { INDEX_DrvCompletePDEV,       (PFN)DrvCompletePDEV },
    { INDEX_DrvDisablePDEV,        (PFN)DrvDisablePDEV },
    { INDEX_DrvEnableSurface,      (PFN)DrvEnableSurface },
    { INDEX_DrvDisableSurface,     (PFN)DrvDisableSurface },
    { INDEX_DrvAssertMode,         (PFN)DrvAssertMode },
    { INDEX_DrvNotify,             (PFN)DrvNotify },
    { INDEX_DrvCreateDeviceBitmap, (PFN)DrvCreateDeviceBitmapStub },
    { INDEX_DrvDeleteDeviceBitmap, (PFN)DrvDeleteDeviceBitmap },
    { INDEX_DrvSetPalette,         (PFN)DrvSetPalette },
    { INDEX_DrvTextOut,            (PFN)DrvTextOut },
    { INDEX_DrvBitBlt,             (PFN)DrvBitBlt },
    { INDEX_DrvCopyBits,           (PFN)DrvCopyBits },
    { INDEX_DrvStrokePath,         (PFN)DrvStrokePath },
    { INDEX_DrvLineTo,             (PFN)DrvLineTo },
    { INDEX_DrvFillPath,           (PFN)DrvFillPath },
    { INDEX_DrvStrokeAndFillPath,  (PFN)DrvStrokeAndFillPath },
    { INDEX_DrvStretchBlt,         (PFN)DrvStretchBlt },
    { INDEX_DrvAlphaBlend,         (PFN)DrvAlphaBlend },
    { INDEX_DrvTransparentBlt,     (PFN)DrvTransparentBlt },
    { INDEX_DrvGradientFill,       (PFN)DrvGradientFill },
    { INDEX_DrvSetPointerShape,    (PFN)DrvSetPointerShape },
    { INDEX_DrvMovePointer,        (PFN)DrvMovePointer },
    { INDEX_DrvStretchBltROP,      (PFN)DrvStretchBltROP },
    { INDEX_DrvEscape,             (PFN)DrvEscape },
};

void DispDebugPrint(ULONG level, const CHAR *format, ...)
{
    va_list ap;

    va_start(ap, format);
    if (level <= g_DebugPrintLevelThreshold) {
        EngDebugPrint((CHAR *)g_EngDebugPrefix, (CHAR *)format, ap);
    }
    va_end(ap);
}

BOOL __stdcall DrvEnableDriver(ULONG iEngineVersion, ULONG cj, DRVENABLEDATA *pded)
{
    DispDebugPrint(0, "DrvEnableDriver:\n");

    if (pded) {
        if (cj >= sizeof(*pded)) {
            pded->pdrvfn = g_DrvFnTable;
        }
        if (cj >= (sizeof(ULONG) * 2)) {
            pded->c = sizeof(g_DrvFnTable) / sizeof(g_DrvFnTable[0]);
        }
        if (cj >= sizeof(ULONG)) {
            pded->iDriverVersion = UNIREMOTELITE_MIRROR_DDI_VERSION;
        }
    }
    (void)iEngineVersion;
    return TRUE;
}

void __stdcall DrvNotify(SURFOBJ *pso, ULONG iType, PVOID pvData)
{
    UNREFERENCED_PARAMETER(pso);

    if (iType == DN_DEVICE_ORIGIN && pvData) {
        LONG *origin = (LONG *)pvData;
        DispDebugPrint(0, "DrvNotify: DN_DEVICE_ORIGIN (%d,%d)\n", origin[0], origin[1]);
    } else if (iType == DN_DRAWING_BEGIN) {
        DispDebugPrint(0, "DrvNotify: DN_DRAWING_BEGIN\n");
    }
}

void __stdcall DrvDeleteDeviceBitmap(DHSURF dhsurf)
{
    (void)dhsurf;
    DispDebugPrint(1, "DeleteDeviceBitmap:\n");
}

/* 中文注释：镜像驱动不提供设备位图实现，保持标准 APIENTRY 原型并返回空句柄。 */
HBITMAP __stdcall DrvCreateDeviceBitmapStub(DHPDEV dhpdev, SIZEL sizl, ULONG iFormat)
{
    (void)dhpdev;
    (void)sizl;
    (void)iFormat;
    return 0;
}

BOOL __stdcall DrvAssertMode(DHPDEV dhpdev, BOOL bEnable)
{
    DispDebugPrint(0, "DrvAssertMode(%lx, %lx)\n", (ULONG)(ULONG_PTR)dhpdev, (ULONG)bEnable);
    return TRUE;
}

void __noreturn GsFailureBugCheck(ULONG_PTR cookie_value)
{
    EngBugCheckEx(0xF7u, cookie_value, __security_cookie, __security_cookie_complement, 0);
    for (;;) {
    }
}
